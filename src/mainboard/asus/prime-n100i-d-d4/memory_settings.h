/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef MAINBOARD_MEMORY_SETTINGS_H
#define MAINBOARD_MEMORY_SETTINGS_H

#include <option.h>
#include <types.h>

/*
 * Memory settings of the last successful training, stored in ramstage. Romstage
 * does not use the saved training data if they changed.
 */
#define TRAINED_MEMORY_MARKER	"trained_memory"

/* All setup options that change memory training, packed into 28 bits */
#define MEMORY_PROFILE(settings)	((settings) & 0x7)
#define MEMORY_SPEED(settings)		(((settings) >> 3) & 0xfff)
#define MEMORY_MV(settings)		(((settings) >> 15) & 0x7ff)
#define MEMORY_IBECC(settings)		(((settings) >> 26) & 1)
#define MEMORY_SAGV(settings)		(((settings) >> 27) & 1)
#define MEMORY_SETTINGS_MASK		0x0fffffff

/* JEDEC timings at any speed, 1.20 V, no in-band ECC, SAGV */
#define DEFAULT_MEMORY_SETTINGS		BIT(27)

/* Never equal to real settings, so the memory is trained again */
#define UNKNOWN_MEMORY_SETTINGS		0xffffffff

/* The settings chosen in setup */
static inline uint32_t memory_settings(void)
{
	return (get_uint_option("memory_profile", 0) & 0x7) |
	       (get_uint_option("memory_speed", 0) & 0xfff) << 3 |
	       (get_uint_option("dram_voltage", 0) & 0x7ff) << 15 |
	       !!get_uint_option("ibecc_enable", 0) << 26 |
	       !!get_uint_option("sagv", 1) << 27;
}

/*
 * Romstage: the settings to use in this boot. These are the defaults after a CMOS clear
 * or if memory init did not finish with the chosen ones, and those of the boot before
 * on S3 resume.
 */
uint32_t select_memory_settings(bool s3_resume, bool cmos_cleared);

/* Romstage: note that memory init starts with these settings. Not for S3 resume. */
void start_memory_init(uint32_t settings);

/* Ramstage: the settings memory init has used in this boot, unknown if the record is lost */
uint32_t used_memory_settings(void);

#endif
