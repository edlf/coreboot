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
 * Speed limits in MT/s: X(speed). No two may be the same in units of 100 MT/s (rounded
 * down), as memory_profile.c stores them that way.
 *
 * The setup option limits an XMP profile or the JEDEC speed. 0 leaves it to FSP-M: the full
 * speed of an XMP profile, or with JEDEC timings what the modules and the CPU are rated for
 * (DDR4: 3200). FSP-M goes no faster than that with a higher limit either.
 *
 * With DDR5 and JEDEC timings, 0 means at most 4400 on boards with four slots, and less with
 * two modules per channel. FSP-M skips these limits if it is given one.
 */
#if CONFIG(BOARD_ASUS_LGA1700_DDR5)
#define MEMORY_SPEED_OPTION	"memory_speed"
#define MEMORY_SPEEDS(X)	X(4000) X(4400) X(4800) X(5200) X(5600) X(6000) X(6400)
#else
#define MEMORY_SPEED_OPTION	"xmp_max_speed"
#define MEMORY_SPEEDS(X)	X(2133) X(2400) X(2667) X(2933) X(3200) X(3600) X(4000)
#endif

/* Values of the setup option "xmp_gear" (DDR4), as in FSP-M GearRatio */
#define XMP_GEAR_AUTO	0
#define XMP_GEAR_1	1
#define XMP_GEAR_2	2

/*
 * Go back to the defaults if memory init did not finish before with the same
 * SpdProfileSelected, SaGv, speed limit, gear and voltages. On S3 resume, use what the
 * memory was trained with. Call it once both are set, before the voltages are. It also sets
 * SaVoltageMode and SaVoltageOverride from the setup option "sa_voltage" (sa_voltage.h).
 *
 * Returns the manual voltage to use in mV, 0 for automatic. This is the setup option
 * "dram_voltage" (DDR4) or "memctrl_voltage" (DDR5), unless memory init did not finish with
 * it, the CMOS was cleared or the board resumes from S3: then the one it was trained with.
 */
unsigned int check_memory_profile(FSPM_UPD *memupd, bool cmos_cleared);

/*
 * Set the speed limit and the gear. Train the memory again if the profile, SA GV, one of
 * these, the system agent voltage or the manual voltage from above (0 for automatic) is not
 * that of the saved training data, and note that memory init has started. Call it right
 * before FSP-M, only mainboard_set_sa_voltage() comes later.
 */
void start_profile_training(FSPM_UPD *memupd, unsigned int manual_mv);

#endif /* BASEBOARD_MEMORY_PROFILE_H */
