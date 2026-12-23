/* SPDX-License-Identifier: GPL-2.0-only */

#include <baseboard/voltage.h>
#include <baseboard/xmp_ddr4.h>
#include <cf9_reset.h>
#include <console/console.h>
#include <fsp/api.h>
#include <types.h>

/* XMP 2.0 data in the DDR4 SPD */
#define XMP_ID0			384	/* 0x0c */
#define XMP_ID1			385	/* 0x4a */
#define XMP_ENABLED		386	/* Bit 0: profile 1, bit 1: profile 2 */
#define XMP_PROFILE1_VDD	393	/* Bit 7: volts, bits 6:0: hundredths */
#define XMP_PROFILE_SIZE	47

/* FSP-M SpdProfileSelected values */
#define SPD_PROFILE_XMP1	2
#define SPD_PROFILE_XMP2	3

/* Voltage of an XMP profile in mV, 0 if this SPD does not have the profile. */
static unsigned int xmp_dram_mv(const uint8_t *spd, unsigned int profile)
{
	const unsigned int index = profile - SPD_PROFILE_XMP1;
	uint8_t vdd;

	if (spd[XMP_ID0] != 0x0c || spd[XMP_ID1] != 0x4a ||
	    !(spd[XMP_ENABLED] & BIT(index)))
		return 0;

	vdd = spd[XMP_PROFILE1_VDD + index * XMP_PROFILE_SIZE];
	return (vdd >> 7) * 1000 + (vdd & 0x7f) * 10;
}

/*
 * All DIMMs share one rail, so every one of them must have the profile, and they
 * get the highest voltage any of them asks for. Returns 0 if XMP cannot be used.
 */
static unsigned int xmp_highest_dram_mv(const FSP_M_CONFIG *cfg)
{
	const uint32_t spd_ptrs[] = {
		cfg->MemorySpdPtr000, cfg->MemorySpdPtr001,
		cfg->MemorySpdPtr010, cfg->MemorySpdPtr011,
		cfg->MemorySpdPtr020, cfg->MemorySpdPtr021,
		cfg->MemorySpdPtr030, cfg->MemorySpdPtr031,
		cfg->MemorySpdPtr100, cfg->MemorySpdPtr101,
		cfg->MemorySpdPtr110, cfg->MemorySpdPtr111,
		cfg->MemorySpdPtr120, cfg->MemorySpdPtr121,
		cfg->MemorySpdPtr130, cfg->MemorySpdPtr131,
	};
	unsigned int highest = 0;

	for (size_t i = 0; i < ARRAY_SIZE(spd_ptrs); i++) {
		unsigned int mv;

		if (!spd_ptrs[i])
			continue;

		mv = xmp_dram_mv((const uint8_t *)(uintptr_t)spd_ptrs[i],
				 cfg->SpdProfileSelected);
		if (!mv) {
			printk(BIOS_ERR, "XMP: not every DIMM has the profile\n");
			return 0;
		}
		highest = MAX(highest, mv);
	}

	return highest;
}

/* Returns false if the profile cannot be used. A manual voltage replaces that of the profile. */
static bool set_xmp(const FSP_M_CONFIG *cfg, unsigned int manual_mv)
{
	const unsigned int mv = xmp_highest_dram_mv(cfg);

	if (!mv)
		return false;
	if (manual_mv)
		return set_dram_rail(manual_mv);

	if (mv < DRAM_MV_DEFAULT || mv > DRAM_MV_MAX) {
		printk(BIOS_ERR, "XMP: the profile asks for %u mV\n", mv);
		return false;
	}
	return set_dram_rail(mv);
}

void mainboard_set_ddr4_profile(FSPM_UPD *memupd, unsigned int *dram_mv)
{
	FSP_M_CONFIG *cfg = &memupd->FspmConfig;
	const bool s3_resume = memupd->FspmArchUpd.BootMode == FSP_BOOT_ON_S3_RESUME;

	if (cfg->SpdProfileSelected == SPD_PROFILE_XMP1 ||
	    cfg->SpdProfileSelected == SPD_PROFILE_XMP2) {
		if (set_xmp(cfg, *dram_mv))
			return;
		/*
		 * The memory holds data and was trained with the profile. Lose the session
		 * rather than go on with memory that may return wrong data.
		 */
		if (s3_resume) {
			printk(BIOS_ERR, "XMP: DRAM voltage unknown on S3 resume, resetting\n");
			full_reset();
		}
		printk(BIOS_ERR, "XMP: not used, JEDEC timings instead\n");
		cfg->SpdProfileSelected = 0;
	}

	if (*dram_mv && !set_dram_rail(*dram_mv)) {
		/* As above: the memory was trained with this voltage */
		if (s3_resume) {
			printk(BIOS_ERR, "DRAM voltage unknown on S3 resume, resetting\n");
			full_reset();
		}
		*dram_mv = 0;
	}
	/* It may still be raised after a warm reset */
	if (!*dram_mv)
		set_dram_rail(DRAM_MV_DEFAULT);
}
