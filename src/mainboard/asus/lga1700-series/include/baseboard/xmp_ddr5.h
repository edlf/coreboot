/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef BASEBOARD_XMP_DDR5_H
#define BASEBOARD_XMP_DDR5_H

#include <fsp/api.h>

/*
 * Setup option "memctrl_voltage", the board's supply of the memory controller in mV. 0, or a
 * value out of range, is the default of 1116 mV, or what the XMP profile asks for. The rail
 * goes from 1116 mV in steps of 10, so it ends up 4 mV below the option. The maximum is the
 * board code's own and also applies to XMP profiles, the vendor allows 2006.
 */
#define MEMCTRL_MV_DEFAULT	1116
#define MEMCTRL_MV_MIN		1120
#define MEMCTRL_MV_MAX		1400
#define MEMCTRL_MV_STEP		10

/*
 * Set the voltages for the memory profile in SpdProfileSelected. Call it right before
 * FSP-M, once the SPD pointers and SpdProfileSelected are set. An XMP profile that is
 * missing, damaged or out of the limits, or whose voltages cannot be set, is dropped:
 * SpdProfileSelected goes back to the JEDEC timings and the voltages to their defaults.
 * On S3 resume the board resets instead, as the memory can't change its profile then.
 *
 * memctrl_mv is the manual memory controller voltage, 0 for automatic. It replaces the one of
 * the profile, and becomes 0 if it cannot be set.
 */
void mainboard_set_ddr5_profile(FSPM_UPD *memupd, unsigned int *memctrl_mv);

/*
 * Replace the XMP profile in SpdProfileSelected with FSP's custom profile, and give it the
 * timings and voltages of the XMP profile. FSP chooses a higher CAS latency by itself. Call
 * it after mainboard_set_ddr5_profile(), with the speed limit in DdrFreqLimit.
 */
void use_exact_xmp_timings(FSPM_UPD *memupd);

#endif /* BASEBOARD_XMP_DDR5_H */
