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
 * DRAM voltage through the embedded controller (EC), as done by the vendor module
 * c654e340-2db5-4896-bbc4-6ea45cfeb434 (ROG STRIX Z690-A D4, BIOS 4701) right before memory
 * init. The EC is on the second eSPI chip select and speaks the ACPI EC protocol at I/O ports
 * 0x62 and 0x66. Register 0xff selects a bank of registers.
 *
 * The voltage registers read 0 after power-on: not set, the supply has its default. Registers
 * 0x51 and 0x52 are the voltage the EC stores for power-on. Never write those.
 */
#define EC_BANK			0xff
#define  EC_BANK_DEFAULT	0
#define  EC_BANK_ID		1
#define  EC_BANK_VOLTAGE	2

/* Bank 1 */
#define EC_ID			0xf8
#define  EC_ID_VALUE		0xec

/* Bank 2 */
#define EC_RAIL			0x50
#define  EC_RAIL_DRAM		0x13
#define EC_VOLTAGE_HI		0x53
#define EC_VOLTAGE_LO		0x54

/* In steps of 6.25 mV */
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

/* For the selectors: a write that got lost would send the next ones to other registers */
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

static bool ec_set_dram_voltage(unsigned int mv)
{
	const int val = MV_TO_EC(mv);
	int cur;

	if (!ec_select(EC_BANK, EC_BANK_ID) || ec_get(EC_ID) != EC_ID_VALUE) {
		printk(BIOS_ERR, "DRAM voltage: EC not found\n");
		return false;
	}

	if (!ec_select(EC_BANK, EC_BANK_VOLTAGE) || !ec_select(EC_RAIL, EC_RAIL_DRAM)) {
		printk(BIOS_ERR, "DRAM voltage: EC does not select the rail\n");
		return false;
	}

	/* The EC may keep its value over a reset, so check it on every boot */
	cur = ec_get_voltage();
	if (cur < 0)
		return false;
	if (cur == val || (cur == 0 && mv == DRAM_MV_DEFAULT))
		return true;

	printk(BIOS_INFO, "DRAM voltage: setting %u mV (0x%04x -> 0x%04x)\n", mv, cur, val);

	if (!ec_set(EC_VOLTAGE_HI, val >> 8) || !ec_set(EC_VOLTAGE_LO, val & 0xff) ||
	    ec_get_voltage() != val) {
		printk(BIOS_ERR, "DRAM voltage: write failed\n");
		return false;
	}

	mdelay(VOLTAGE_SETTLE_MS);
	return true;
}

bool set_dram_rail(unsigned int mv)
{
	bool ret;

	if (mv < DRAM_MV_MIN || mv > DRAM_MV_MAX) {
		printk(BIOS_ERR, "DRAM voltage: %u mV is out of range\n", mv);
		return false;
	}

	/* The ports are decoded since the bootblock, but go to the first chip select */
	pci_or_config16(PCH_DEV_LPC, LPC_ESPI_CS1_ROUTING, LPC_IOE_EC_62_66);
	ec_clear_out_queue();

	ret = ec_set_dram_voltage(mv);

	if (!ec_select(EC_BANK, EC_BANK_DEFAULT))
		printk(BIOS_ERR, "DRAM voltage: EC does not go back to bank 0\n");
	return ret;
}
