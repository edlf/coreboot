/* SPDX-License-Identifier: GPL-2.0-only */

#include <baseboard/smbus_rail.h>
#include <console/console.h>
#include <delay.h>
#include <device/smbus_host.h>
#include <types.h>

/*
 * An unidentified chip on the PCH SMBus sets some rails of the board. The PRIME Z790M-PLUS
 * has a second one for three more rails. Each register holds an offset from the rail's
 * default: bit 7 is the sign (1 = lower), bits 6:0 the number of steps. The chip may keep its
 * value over a warm reset, so every register is checked on every boot.
 */
#define VOLTAGE_SETTLE_MS	10

bool set_smbus_rail(const struct smbus_rail *rail, unsigned int mv)
{
	uint8_t val;
	int cur;

	if (mv < rail->min || mv > rail->max) {
		printk(BIOS_ERR, "%s voltage: %u mV is out of range, using %u mV\n",
		       rail->name, mv, rail->def);
		mv = rail->def;
	}

	val = rail_offset(rail, mv);

	cur = smbus_read_byte(rail->chip, rail->reg);
	if (cur < 0) {
		printk(BIOS_ERR, "%s voltage: chip does not answer\n", rail->name);
		return false;
	}
	if (cur == val)
		return true;

	printk(BIOS_INFO, "%s voltage: setting %u mV (0x%02x -> 0x%02x)\n",
	       rail->name, mv, cur, val);

	if (smbus_write_byte(rail->chip, rail->reg, val) < 0 ||
	    smbus_read_byte(rail->chip, rail->reg) != val) {
		printk(BIOS_ERR, "%s voltage: write failed\n", rail->name);
		return false;
	}

	mdelay(VOLTAGE_SETTLE_MS);
	return true;
}
