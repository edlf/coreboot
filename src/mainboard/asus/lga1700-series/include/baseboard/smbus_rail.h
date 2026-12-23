/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef BASEBOARD_SMBUS_RAIL_H
#define BASEBOARD_SMBUS_RAIL_H

#include <types.h>

/* A rail of the voltage chip in smbus_rail.c; voltages in millivolts */
struct smbus_rail {
	const char *name;
	const char *option;
	uint8_t reg;
	uint16_t def;
	uint16_t min;
	uint16_t max;
	uint16_t step;
};

/* Returns true if the rail is at the requested voltage, or its default if out of range. */
bool set_smbus_rail(const struct smbus_rail *rail, unsigned int mv);

#endif /* BASEBOARD_SMBUS_RAIL_H */
