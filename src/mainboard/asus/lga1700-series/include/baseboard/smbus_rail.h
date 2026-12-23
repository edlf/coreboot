/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef BASEBOARD_SMBUS_RAIL_H
#define BASEBOARD_SMBUS_RAIL_H

#include <types.h>

#define VOLTAGE_CHIP_ADDR	0x10	/* On all boards with such a chip */

/* A rail of a voltage chip on the SMBus; voltages in millivolts */
struct smbus_rail {
	const char *name;
	const char *option;
	uint8_t chip;
	uint8_t reg;
	uint16_t def;
	uint16_t min;
	uint16_t max;
	uint16_t step;
};

#define VOLTAGE_OFFSET_DOWN	0x80

/* A voltage as the number of steps above or below the default */
static inline uint8_t rail_offset(const struct smbus_rail *rail, unsigned int mv)
{
	if (mv >= rail->def)
		return (mv - rail->def) / rail->step;
	return VOLTAGE_OFFSET_DOWN | ((rail->def - mv) / rail->step);
}

/* Returns true if the rail is at the requested voltage, or its default if out of range. */
bool set_smbus_rail(const struct smbus_rail *rail, unsigned int mv);

#endif /* BASEBOARD_SMBUS_RAIL_H */
