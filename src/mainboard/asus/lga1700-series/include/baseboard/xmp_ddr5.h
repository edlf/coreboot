/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef BASEBOARD_XMP_DDR5_H
#define BASEBOARD_XMP_DDR5_H

#include <fsp/api.h>

/*
 * Set the voltages for the memory profile in SpdProfileSelected. Call it right before
 * FSP-M, once the SPD pointers and SpdProfileSelected are set. An XMP profile that is
 * missing, damaged or out of the limits, or whose voltages cannot be set, is dropped:
 * SpdProfileSelected goes back to the JEDEC timings and all voltages to their defaults.
 * On S3 resume the board resets instead, as the memory can't change its profile then.
 */
void mainboard_set_ddr5_profile(FSPM_UPD *memupd);

/*
 * Replace the XMP profile in SpdProfileSelected with FSP's custom profile, and give it the
 * timings and voltages of the XMP profile. FSP chooses a higher CAS latency by itself. Call
 * it after mainboard_set_ddr5_profile(), with the speed limit in DdrFreqLimit.
 */
void use_exact_xmp_timings(FSPM_UPD *memupd);

#endif /* BASEBOARD_XMP_DDR5_H */
