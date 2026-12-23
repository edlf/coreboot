/* SPDX-License-Identifier: GPL-2.0-only */

#include <console/console.h>
#include <delay.h>
#include <device/mmio.h>
#include <fsp/api.h>
#include <option.h>
#include <soc/meminit.h>
#include <soc/pmc.h>
#include <soc/pm.h>
#include <soc/romstage.h>
#include <soc/soc_chip.h>

#include "gpio.h"
#include "memory_settings.h"
#include "power_led.h"

static const struct mb_cfg ddr4_mem_config = {
	.type = MEM_TYPE_DDR4,
	.ect = true,
	.UserBd = BOARD_TYPE_MOBILE,
	.LpDdrDqDqsReTraining = 1,
	.ddr_config = {
		.dq_pins_interleaved = false,
	},
};

/* One DDR4 slot */
static const struct mem_spd dimm_module_spd_info = {
	.topo = MEM_TOPO_DIMM_MODULE,
	.smbus[0] = { .addr_dimm[0] = 0x50, },
};

/*
 * DRAM voltage, as done by the vendor module ce7e8f88-9d27-46c9-b633-21f8b8712071:
 * 1.20 V with both pins as inputs (gpio.h), GPP_F16 high adds 0.05 V, GPP_F17 high
 * adds 0.15 V.
 */
#define DRAM_MV_DEFAULT		1200
#define DRAM_SETTLE_MS		10

static const struct {
	uint16_t mv;
	bool f16;
	bool f17;
} dram_voltages[] = {
	{ 1200, false, false },
	{ 1250, true,  false },
	{ 1350, false, true  },
	{ 1400, true,  true  },
};

/* XMP 2.0 data in the DDR4 SPD */
#define XMP_ID0			384	/* 0x0c */
#define XMP_ID1			385	/* 0x4a */
#define XMP_ENABLED		386	/* Bit 0: profile 1, bit 1: profile 2 */
#define XMP_PROFILE1_VDD	393	/* Bit 7: volts, bits 6:0: hundredths */
#define XMP_PROFILE_SIZE	47

/* FSP-M SpdProfileSelected values */
#define SPD_PROFILE_JEDEC	0
#define SPD_PROFILE_XMP1	2
#define SPD_PROFILE_XMP2	3

/* Voltage of an XMP profile in mV, 0 if the module does not have the profile */
static unsigned int xmp_dram_mv(const uint8_t *spd, unsigned int profile)
{
	const unsigned int index = profile - SPD_PROFILE_XMP1;
	uint8_t vdd;

	if (!spd || spd[XMP_ID0] != 0x0c || spd[XMP_ID1] != 0x4a ||
	    !(spd[XMP_ENABLED] & BIT(index)))
		return 0;

	vdd = spd[XMP_PROFILE1_VDD + index * XMP_PROFILE_SIZE];
	return (vdd >> 7) * 1000 + (vdd & 0x7f) * 10;
}

/* Set the lowest voltage the board has that is not below "mv" */
static bool set_dram_voltage(unsigned int mv)
{
	static const struct pad_config f16_high = PAD_CFG_GPO(GPP_F16, 1, PLTRST);
	static const struct pad_config f17_high = PAD_CFG_GPO(GPP_F17, 1, PLTRST);

	if (mv < DRAM_MV_DEFAULT)
		return false;

	for (size_t i = 0; i < ARRAY_SIZE(dram_voltages); i++) {
		if (dram_voltages[i].mv < mv)
			continue;

		printk(BIOS_INFO, "DRAM voltage: %u mV\n", dram_voltages[i].mv);
		if (dram_voltages[i].f16)
			gpio_configure_pads(&f16_high, 1);
		if (dram_voltages[i].f17)
			gpio_configure_pads(&f17_high, 1);
		if (i)
			mdelay(DRAM_SETTLE_MS);
		return true;
	}

	return false;
}

static void apply_memory_settings(FSPM_UPD *memupd, uint32_t settings)
{
	FSP_M_CONFIG *cfg = &memupd->FspmConfig;
	const unsigned int profile = MEMORY_PROFILE(settings);
	const unsigned int mv = MEMORY_MV(settings);

	/* The SoC code applied the stored option, which may not be used in this boot */
	cfg->Ibecc = MEMORY_IBECC(settings);
	if (cfg->Ibecc)
		cfg->IbeccOperationMode = IBECC_MODE_ALL;

	cfg->SpdProfileSelected = SPD_PROFILE_JEDEC;
	cfg->DdrFreqLimit = MEMORY_SPEED(settings);
	cfg->DdrSpeedControl = !!cfg->DdrFreqLimit;	/* 0: auto, 1: manual */
	/* Train several speeds and switch between them, or stay at the highest */
	cfg->SaGv = MEMORY_SAGV(settings) ? SaGv_Enabled : SaGv_FixedPoint3;

	if (profile == SPD_PROFILE_XMP1 || profile == SPD_PROFILE_XMP2) {
		const unsigned int xmp_mv =
			xmp_dram_mv((const uint8_t *)(uintptr_t)cfg->MemorySpdPtr000, profile);

		if (xmp_mv && set_dram_voltage(mv ? mv : xmp_mv)) {
			cfg->SpdProfileSelected = profile;
			return;
		}
		printk(BIOS_ERR, "XMP: no usable profile (%u mV), using JEDEC\n", xmp_mv);
	}

	if (mv && !set_dram_voltage(mv))
		printk(BIOS_ERR, "DRAM voltage: %u mV is not possible, using %u mV\n", mv,
		       DRAM_MV_DEFAULT);
}

void mainboard_memory_init_params(FSPM_UPD *memupd)
{
	/* Alder Lake-N has a single 64-bit memory controller */
	const bool half_populated = true;
	FSPM_ARCH_UPD *arch = &memupd->FspmArchUpd;
	/*
	 * Setup options live in SMMSTORE (flash), so a CMOS clear (CLRTC jumper or
	 * battery removal) does not reset them by itself: mainboard.c erases the whole
	 * store in ramstage and reboots. Until then, use the defaults of the memory
	 * options, which may not boot. Nothing is written here: romstage reads the
	 * flash through the cache, so it may not see its own writes.
	 */
	const bool cmos_cleared = read32(pmc_mmio_regs() + GEN_PMCON_B) & RTC_BATTERY_DEAD;
	const bool s3_resume = arch->BootMode == FSP_BOOT_ON_S3_RESUME;
	const uint32_t settings = select_memory_settings(s3_resume, cmos_cleared);

	if (cmos_cleared)
		printk(BIOS_WARNING, "RTC power lost: default memory options\n");

	memcfg_init(memupd, &ddr4_mem_config, &dimm_module_spd_info, half_populated);

	/* 64 MB like the vendor firmware; the SoC code defaults to 60 MB */
	if (memupd->FspmConfig.InternalGfx)
		memupd->FspmConfig.IgdDvmt50PreAlloc =
			get_uint_option("igd_dvmt_prealloc", IGD_SM_64MB);

	/* Block writes to the SPD of the memory module, like the vendor firmware */
	memupd->FspmConfig.SmbusSpdWriteDisable = 1;

	if (!get_uint_option("onboard_audio", 1))
		memupd->FspmConfig.PchHdaEnable = 0;

	gpio_configure_pads(gpio_table, ARRAY_SIZE(gpio_table));

	/* After the table, which puts the voltage pins at their default */
	apply_memory_settings(memupd, settings);

	/*
	 * After a CMOS clear the saved training data may be for other memory options,
	 * and the stored settings cannot tell: they still hold the old options.
	 */
	if (!s3_resume &&
	    (cmos_cleared || get_uint_option(TRAINED_MEMORY_MARKER, 0) != settings)) {
		printk(BIOS_INFO, "Memory settings changed: training again\n");
		arch->NvsBufferPtr = 0;
		arch->BootMode = FSP_BOOT_WITH_FULL_CONFIGURATION;
	}

	/*
	 * Too short to see with saved training data. mainboard.c makes the LED steady
	 * again, so it keeps blinking if memory init hangs.
	 */
	if (!s3_resume) {
		set_power_led(POWER_LED_MEMORY_INIT);
		start_memory_init(settings);
	}
}
