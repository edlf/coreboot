/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef BASEBOARD_XMP_DDR4_H
#define BASEBOARD_XMP_DDR4_H

#include <fsp/api.h>

/*
 * Set the DRAM voltage: "dram_mv" if it is not 0, else that of the XMP profile, or the
 * default. Call it before FSP-M, once the SPD pointers and SpdProfileSelected are set. If a
 * module does not have the XMP profile or the voltage cannot be set, the profile is dropped in
 * favour of JEDEC timings. "dram_mv" is set to 0 if the voltage cannot be set. On S3 resume the
 * board resets instead, as the memory was trained with both.
 */
void mainboard_set_ddr4_profile(FSPM_UPD *memupd, unsigned int *dram_mv);

#endif /* BASEBOARD_XMP_DDR4_H */
