/* SPDX-License-Identifier: GPL-2.0-only */

#include <baseboard/smbus_rail.h>
#include <baseboard/voltage.h>
#include <cf9_reset.h>
#include <console/console.h>
#include <fsp/api.h>
#include <gpio.h>
#include <option.h>
#include <types.h>


/*
 * Voltage control, as done by the vendor module
 * c654e340-2db5-4896-bbc4-6ea45cfeb434 right before memory init. Three rails are set by
 * the chip in smbus_rail.c.
 */
static const struct smbus_rail dram_rail = {
	"DRAM", NULL, 3,	/* memory_profile.c reads the option */
	DRAM_MV_DEFAULT, DRAM_MV_MIN, DRAM_MV_MAX, DRAM_MV_STEP
};

static const struct smbus_rail cpu_input_rail = {
	"CPU input", "cpu_input_voltage", 1,
	CPU_INPUT_MV_DEFAULT, CPU_INPUT_MV_MIN, CPU_INPUT_MV_MAX, CPU_INPUT_MV_STEP
};

static const struct smbus_rail pll_term_rail = {
	"PLL termination", "pll_term_voltage", 2,
	PLL_TERM_MV_DEFAULT, PLL_TERM_MV_MIN, PLL_TERM_MV_MAX, PLL_TERM_MV_STEP
};

/*
 * Four more rails have one pin each: an input gives the default voltage (set up
 * in gpio.h), driving it high adds 0.1 V.
 */
struct gpio_rail {
	const char *name;
	const char *option;
	struct pad_config raised;
};

static const struct gpio_rail gpio_rails[] = {
	{ "PCH core",		"pch_core_voltage",	PAD_CFG_GPO(GPP_I19, 1, RSMRST) },
	{ "CPU 1.8V small rail", "cpu_1v8_voltage",	PAD_CFG_GPO(GPP_I20, 1, RSMRST) },
	{ "PCH 1.05V",		"pch_1v05_voltage",	PAD_CFG_GPO(GPP_I21, 1, RSMRST) },
	{ "PCH 1.8V",		"pch_1v8_voltage",	PAD_CFG_GPO(GPP_D21, 1, RSMRST) },
};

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
		if (mv < DRAM_MV_DEFAULT || mv > DRAM_MV_MAX) {
			printk(BIOS_ERR, "XMP: no usable profile on every DIMM (%u mV)\n", mv);
			return 0;
		}
		highest = MAX(highest, mv);
	}

	return highest;
}

/*
 * A voltage option, 0 (default) when the options are not to be used. Without the menu, one
 * stored by an earlier build must not stay in use.
 */
static unsigned int voltage_option(const char *option, bool defaults)
{
	if (defaults || !CONFIG(BOARD_ASUS_LGA1700_VOLTAGE_OPTIONS))
		return 0;
	return get_uint_option(option, 0);
}

static void set_dram_voltage(FSPM_UPD *memupd, unsigned int *dram_mv)
{
	FSP_M_CONFIG *cfg = &memupd->FspmConfig;
	const bool xmp = cfg->SpdProfileSelected == SPD_PROFILE_XMP1 ||
			 cfg->SpdProfileSelected == SPD_PROFILE_XMP2;
	const bool s3_resume = memupd->FspmArchUpd.BootMode == FSP_BOOT_ON_S3_RESUME;
	unsigned int mv = *dram_mv;

	if (!mv)
		mv = xmp ? xmp_highest_dram_mv(cfg) : DRAM_MV_DEFAULT;

	if (mv && set_smbus_rail(&dram_rail, mv))
		return;

	/*
	 * The memory holds data and was trained with the profile. Lose the session rather
	 * than go on with memory that may return wrong data.
	 */
	if (s3_resume && xmp) {
		printk(BIOS_ERR, "XMP: DRAM voltage unknown on S3 resume, resetting\n");
		full_reset();
	}

	if (s3_resume || (!xmp && !*dram_mv))
		return;

	printk(BIOS_ERR, "DRAM voltage not set, using JEDEC timings at %u mV\n", DRAM_MV_DEFAULT);
	cfg->SpdProfileSelected = 0;
	*dram_mv = 0;
	set_smbus_rail(&dram_rail, DRAM_MV_DEFAULT);
}

void mainboard_set_voltages(FSPM_UPD *memupd, bool defaults, unsigned int *dram_mv)
{
	unsigned int mv;

	mv = voltage_option(cpu_input_rail.option, defaults);
	set_smbus_rail(&cpu_input_rail, mv ? mv : CPU_INPUT_MV_DEFAULT);

	mv = voltage_option(pll_term_rail.option, defaults);
	set_smbus_rail(&pll_term_rail, mv ? mv : PLL_TERM_MV_DEFAULT);

	for (size_t i = 0; i < ARRAY_SIZE(gpio_rails); i++) {
		if (voltage_option(gpio_rails[i].option, defaults) != 1)
			continue;
		printk(BIOS_INFO, "%s voltage: raising by 100 mV\n", gpio_rails[i].name);
		gpio_configure_pads(&gpio_rails[i].raised, 1);
	}

	set_dram_voltage(memupd, dram_mv);
}
