/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef BASEBOARD_XMP_DDR4_H
#define BASEBOARD_XMP_DDR4_H

#include <fsp/api.h>

/*
 * Set the DRAM voltage: "dram_mv" if it is not 0, else that of the XMP profile, or the
 * default. Call it before FSP-M, once the SPD pointers and SpdProfileSelected are set. If the
 * voltage cannot be set, an XMP profile is dropped in favour of JEDEC timings and "dram_mv"
 * is set to 0. On S3 resume the board resets instead, as the memory can't change its profile
 * then.
 */
void mainboard_set_ddr4_profile(FSPM_UPD *memupd, unsigned int *dram_mv);

#endif /* BASEBOARD_XMP_DDR4_H */
