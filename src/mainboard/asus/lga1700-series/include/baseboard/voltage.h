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
#include <fsp/api.h>
#include <types.h>

/*
 * Apply the voltage setup options. Call it before FSP-M, once SpdProfileSelected,
 * the SPD pointers and the board's GPIO table are set. If the DRAM voltage cannot
 * be set, an XMP profile is dropped in favour of JEDEC timings. On S3 resume the
 * board resets instead, as the memory can't change its profile then.
 *
 * "dram_mv" is the manual DRAM voltage, 0 for automatic. It is set to 0 if that
 * voltage is not used. With "defaults", for example after a CMOS clear, the options
 * for the other rails are ignored and each is set to its default.
 */
void mainboard_set_voltages(FSPM_UPD *memupd, bool defaults, unsigned int *dram_mv);
#endif

#endif
