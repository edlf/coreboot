/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef BASEBOARD_MEMORY_PROFILE_H
#define BASEBOARD_MEMORY_PROFILE_H

#include <fsp/api.h>
#include <soc/soc_chip.h>
#include <types.h>

/* Default of the setup option "sagv" */
#define SAGV_DEFAULT	(CONFIG(BOARD_ASUS_LGA1700_SAGV_DEFAULT_ON) ? SaGv_Enabled : SaGv_Disabled)
_Static_assert(!CONFIG(BOARD_ASUS_LGA1700_SAGV_DEFAULT_ON) || CONFIG(BOARD_ASUS_LGA1700_XMP),
	       "SA GV on by default needs memory_profile.c");

/*
 * Values of the setup option "xmp_max_speed" in MT/s: X(speed). It limits the speed of
 * an XMP profile, with the voltages of the profile. 0 is the full speed. No two may be the
 * same in units of 100 MT/s (rounded down), as memory_profile.c stores them that way.
 */
#if CONFIG(BOARD_ASUS_LGA1700_DDR5)
#define XMP_MAX_SPEEDS(X)	X(4800) X(5200) X(5600) X(6000) X(6400)
#else
#define XMP_MAX_SPEEDS(X)	X(2133) X(2400) X(2667) X(2933) X(3200) X(3600) X(4000)
#endif

/*
 * Go back to the JEDEC timings without SA GV if memory init did not finish before with the
 * same SpdProfileSelected, SaGv, speed limit and DRAM voltage. On S3 resume, use what the
 * memory was trained with. Call it once both are set, before the voltages are.
 *
 * Returns the manual DRAM voltage to use in mV, 0 for automatic. This is the setup option
 * "dram_voltage", unless memory init did not finish with it, the CMOS was cleared or the
 * board resumes from S3. Always 0 on boards without that option.
 */
unsigned int check_memory_profile(FSPM_UPD *memupd, bool cmos_cleared);

/*
 * Set the speed limit of an XMP profile. Train the memory again if the profile, SA GV, the
 * limit or the manual DRAM voltage (0 for automatic) is not that of the saved training data, and
 * note that memory init has started. Call it last, right before FSP-M.
 */
void start_profile_training(FSPM_UPD *memupd, unsigned int dram_mv);

#endif /* BASEBOARD_MEMORY_PROFILE_H */
