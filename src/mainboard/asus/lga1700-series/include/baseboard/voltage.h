/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef MAINBOARD_VOLTAGE_H
#define MAINBOARD_VOLTAGE_H

/*
 * Limits, defaults and steps of the adjustable rails, in millivolts. They are
 * those of the vendor setup menu, except for the DRAM maximum: the vendor allows
 * 1800 mV, which can damage DDR4. In the setup options, 0 means default.
 */
#define DRAM_MV_DEFAULT		1200
#define DRAM_MV_MIN		1000
#define DRAM_MV_MAX		1500
#define DRAM_MV_STEP		5

#define CPU_INPUT_MV_DEFAULT	1800
#define CPU_INPUT_MV_MIN	1500
#define CPU_INPUT_MV_MAX	2100
#define CPU_INPUT_MV_STEP	10

#define PLL_TERM_MV_DEFAULT	1050
#define PLL_TERM_MV_MIN		800
#define PLL_TERM_MV_MAX		1800
#define PLL_TERM_MV_STEP	10

#if ENV_SEPARATE_ROMSTAGE
#include <types.h>

/*
 * Set the DRAM voltage (voltage.c or ec_voltage.c). Returns true if the rail is at the
 * requested voltage.
 */
bool set_dram_rail(unsigned int mv);

/*
 * Apply the setup options of the other rails (voltage.c). Call it once the board's GPIO table
 * is set. With "defaults", for example after a CMOS clear, the options are ignored and each
 * rail is set to its default.
 */
void mainboard_set_voltages(bool defaults);
#endif

#endif
