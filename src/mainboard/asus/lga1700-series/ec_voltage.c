/* SPDX-License-Identifier: GPL-2.0-only */

#include <baseboard/voltage.h>
#include <console/console.h>
#include <delay.h>
#include <device/pci_ops.h>
#include <ec/acpi/ec.h>
#include <intelblocks/lpc_lib.h>
#include <soc/intel/common/block/lpc/lpc_def.h>
#include <soc/pci_devs.h>
#include <types.h>

/*
 * Voltages through the embedded controller (EC), as done by the vendor module
 * c654e340-2db5-4896-bbc4-6ea45cfeb434 (ROG STRIX Z690-A D4, BIOS 4701) right before memory
 * init. The EC is on the second eSPI chip select and speaks the ACPI EC protocol at I/O ports
 * 0x62 and 0x66. Register 0xff selects a bank of registers.
 *
 * The voltage registers read 0 after power-on: not set, the supply has its default. Registers
 * 0x51 and 0x52 are the voltage the EC stores for power-on. Never write those.
 *
 * DRAM is an absolute value. The other rails are an offset from their default, with the sign
 * in bit 7 (1 = lower). The CPU input voltage is in bank 4 instead, with the registers of the
 * CPU's voltage regulator.
 */
#define EC_BANK			0xff
#define  EC_BANK_DEFAULT	0
#define  EC_BANK_ID		1
#define  EC_BANK_VOLTAGE	2
#define  EC_BANK_REGULATOR	4

/* Bank 1 */
#define EC_ID			0xf8
#define  EC_ID_VALUE		0xec

/* Bank 2 */
#define EC_RAIL			0x50
#define  EC_RAIL_DRAM		0x13
#define EC_VOLTAGE_HI		0x53
#define EC_VOLTAGE_LO		0x54

/* Bank 4 */
#define EC_REG_RAIL		0x02
#define  EC_REG_RAIL_CPU_INPUT	3
#define EC_REG_MODE		0x03
#define  EC_REG_MODE_MASK	(BIT(1) | BIT(0))
#define  EC_REG_MODE_MANUAL	1
#define  EC_REG_MODE_AUTO	3
#define EC_REG_HI		0x07
#define EC_REG_LO		0x08
#define EC_REG_LIMIT_HI		0x11
#define EC_REG_LIMIT_LO		0x12
#define CPU_INPUT_LIMIT		(2100 * 4)	/* In steps of 0.25 mV */
#define CPU_INPUT_VID(_mv)	((_mv) / 10 - 19)	/* 10 mV steps, 1 is 0.2 V */

/* DRAM, in steps of 6.25 mV */
#define MV_TO_EC(_mv)		DIV_ROUND_CLOSEST((_mv) * 4, 25)
#define VOLTAGE_SETTLE_MS	10
#define EC_TAKEN_TIMEOUT_US	20000

static int ec_get(uint8_t reg)
{
	if (send_ec_command(RD_EC) || send_ec_data(reg))
		return -1;
	return recv_ec_data();
}

static bool ec_set(uint8_t reg, uint8_t val)
{
	/* Wait until the EC has taken the last byte too */
	return !send_ec_command(WR_EC) && !send_ec_data(reg) && !send_ec_data(val) &&
	       ec_ready_send(EC_TAKEN_TIMEOUT_US);
}

/*
 * With a check that the write arrived. If one to a selector got lost, the next ones would go to
 * other registers.
 */
static bool ec_select(uint8_t reg, uint8_t val)
{
	return ec_set(reg, val) && ec_get(reg) == val;
}

static int ec_get_voltage(void)
{
	const int hi = ec_get(EC_VOLTAGE_HI);
	const int lo = ec_get(EC_VOLTAGE_LO);

	return (hi < 0 || lo < 0) ? -1 : hi << 8 | lo;
}

static bool ec_found(const char *name)
{
	if (ec_select(EC_BANK, EC_BANK_ID) && ec_get(EC_ID) == EC_ID_VALUE)
		return true;

	printk(BIOS_ERR, "%s voltage: EC not found\n", name);
	return false;
}

/* "def" is the value for the default voltage */
static bool ec_set_voltage(const char *name, uint8_t rail, unsigned int mv, int val, int def)
{
	int cur;

	if (!ec_found(name))
		return false;

	if (!ec_select(EC_BANK, EC_BANK_VOLTAGE) || !ec_select(EC_RAIL, rail)) {
		printk(BIOS_ERR, "%s voltage: EC does not select the rail\n", name);
		return false;
	}

	/* The EC may keep its value over a reset, so check it on every boot */
	cur = ec_get_voltage();
	if (cur < 0)
		return false;
	if (cur == val || (cur == 0 && val == def))
		return true;

	printk(BIOS_INFO, "%s voltage: setting %u mV (0x%04x -> 0x%04x)\n", name, mv, cur, val);

	if (!ec_set(EC_VOLTAGE_HI, val >> 8) || !ec_set(EC_VOLTAGE_LO, val & 0xff) ||
	    ec_get_voltage() != val) {
		printk(BIOS_ERR, "%s voltage: write failed\n", name);
		return false;
	}

	mdelay(VOLTAGE_SETTLE_MS);
	return true;
}

/*
 * The CPU input voltage is only touched if the option was changed, or to go back from that:
 * the mode of the regulator after power-on is not known. The other bits of the mode register
 * are handled as in the vendor code.
 */
static bool ec_set_cpu_input(const struct smbus_rail *rail, unsigned int mv)
{
	const uint8_t vid = CPU_INPUT_VID(mv);
	uint8_t automatic, manual;
	int mode;

	/* This part of the EC was not tried on the board yet, so leave it alone in normal builds */
	if (!CONFIG(BOARD_ASUS_LGA1700_VOLTAGE_OPTIONS))
		return true;

	if (!ec_found(rail->name))
		return false;

	if (!ec_select(EC_BANK, EC_BANK_REGULATOR) ||
	    !ec_select(EC_REG_RAIL, EC_REG_RAIL_CPU_INPUT)) {
		printk(BIOS_ERR, "%s voltage: EC does not select the rail\n", rail->name);
		return false;
	}

	mode = ec_get(EC_REG_MODE);
	if (mode < 0)
		return false;
	automatic = (mode & 0xf0) | EC_REG_MODE_AUTO;
	manual = (mode & 0xf0) | EC_REG_MODE_MANUAL;

	if (mv == rail->def) {
		if ((mode & EC_REG_MODE_MASK) != EC_REG_MODE_MANUAL)
			return true;
		printk(BIOS_INFO, "%s voltage: back to automatic\n", rail->name);
		if (!ec_select(EC_REG_MODE, automatic))
			return false;
		mdelay(VOLTAGE_SETTLE_MS);
		return true;
	}

	if ((mode & EC_REG_MODE_MASK) == EC_REG_MODE_MANUAL &&
	    ec_get(EC_REG_HI) == 0 && ec_get(EC_REG_LO) == vid)
		return true;

	printk(BIOS_INFO, "%s voltage: setting %u mV (mode 0x%02x, 0x%02x)\n", rail->name, mv,
	       mode, vid);

	/* These only count in manual mode, so check each of them before */
	if (!ec_select(EC_REG_LIMIT_HI, CPU_INPUT_LIMIT >> 8) ||
	    !ec_select(EC_REG_LIMIT_LO, CPU_INPUT_LIMIT & 0xff) ||
	    !ec_select(EC_REG_HI, 0) || !ec_select(EC_REG_LO, vid) ||
	    !ec_select(EC_REG_MODE, manual)) {
		printk(BIOS_ERR, "%s voltage: write failed, using automatic\n", rail->name);
		ec_set(EC_REG_MODE, automatic);
		return false;
	}

	mdelay(VOLTAGE_SETTLE_MS);
	return true;
}

static void ec_open(void)
{
	/* The ports are decoded since the bootblock, but go to the first chip select */
	pci_or_config16(PCH_DEV_LPC, LPC_ESPI_CS1_ROUTING, LPC_IOE_EC_62_66);
	ec_clear_out_queue();
}

static void ec_close(void)
{
	if (!ec_select(EC_BANK, EC_BANK_DEFAULT))
		printk(BIOS_ERR, "Voltages: EC does not go back to bank 0\n");
}

bool set_dram_rail(unsigned int mv)
{
	bool ret;

	if (mv < DRAM_MV_MIN || mv > DRAM_MV_MAX) {
		printk(BIOS_ERR, "DRAM voltage: %u mV is out of range\n", mv);
		return false;
	}

	ec_open();
	ret = ec_set_voltage("DRAM", EC_RAIL_DRAM, mv, MV_TO_EC(mv), MV_TO_EC(DRAM_MV_DEFAULT));
	ec_close();
	return ret;
}

bool set_ec_rail(const struct smbus_rail *rail, unsigned int mv)
{
	bool ret;

	if (mv < rail->min || mv > rail->max) {
		printk(BIOS_ERR, "%s voltage: %u mV is out of range, using %u mV\n",
		       rail->name, mv, rail->def);
		mv = rail->def;
	}

	ec_open();
	if (rail->reg == VOLTAGE_EC_CPU_INPUT)
		ret = ec_set_cpu_input(rail, mv);
	else
		ret = ec_set_voltage(rail->name, rail->reg, mv, rail_offset(rail, mv), 0);
	ec_close();
	return ret;
}
