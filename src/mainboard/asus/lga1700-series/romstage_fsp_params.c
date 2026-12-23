/* SPDX-License-Identifier: GPL-2.0-only */

#include <baseboard/cpu_options.h>
#include <baseboard/memory_profile.h>
#include <baseboard/power_led.h>
#include <baseboard/qled.h>
#include <baseboard/sa_voltage.h>
#include <baseboard/variant.h>
#include <baseboard/voltage.h>
#include <baseboard/xmp_ddr4.h>
#include <baseboard/xmp_ddr5.h>
#include <cbmem.h>
#include <console/console.h>
#include <device/mmio.h>
#include <device/smbus_host.h>
#include <fsp/api.h>
#include <intelblocks/pcie_rp.h>
#include <option.h>
#include <soc/pm.h>
#include <soc/pmc.h>
#include <soc/meminit.h>
#include <soc/romstage.h>
#include <soc/soc_chip.h>
#include <spd_bin.h>
#include <variant/board.h>

/*
 * The SPD hub of a DDR5 module keeps its page over a reset. Some hubs return 0 for their ID
 * unless page 0 is selected. The SPD code checks the ID first and would then read the module
 * like DDR4: only 256 bytes, which memory init hangs on. MemTest86+ can leave another page.
 */
static void select_spd_page_0(void)
{
	for (size_t ch = 0; ch < ARRAY_SIZE(variant_spd_info.smbus); ch++) {
		for (size_t slot = 0; slot < CONFIG_DIMMS_PER_CHANNEL; slot++) {
			const uint8_t addr = variant_spd_info.smbus[ch].addr_dimm[slot];
			int id;

			if (!addr)
				continue;
			id = smbus_read_byte(addr, SPD5_MEMREG_REG(SPD5_MR0));
			if (id < 0)
				continue;
			smbus_write_byte(addr, SPD5_MEMREG_REG(SPD5_MR11), 0);
			if (id != SPD5_MR0_SPD5_HUB_DEV)
				printk(BIOS_WARNING, "SPD 0x%02x: hub ID 0x%02x, 0x%02x after "
				       "selecting page 0\n", addr, id,
				       smbus_read_byte(addr, SPD5_MEMREG_REG(SPD5_MR0)));
		}
	}
}

/* Boards without Q-LEDs blink the power LED during memory init instead */
static bool power_led_shows_memory_init(void)
{
	return CONFIG(BOARD_ASUS_LGA1700_SIO_POWER_LED) && !CONFIG(BOARD_ASUS_LGA1700_QLED);
}

void mainboard_memory_init_params(FSPM_UPD *memupd)
{
	/* Manual voltage of the DRAM (DDR4) or the memory controller (DDR5), 0 for automatic */
	unsigned int manual_mv = 0;

	memupd->FspmConfig.DmiMaxLinkSpeed = 4; // Gen4 speed, undocumented
	/* DMI ASPM stays at the FSP default, L1 on the CPU side (PCH side: mainboard.c) */
	memupd->FspmConfig.SkipExtGfxScan = 0;

	/*
	 * CLKREQ# messaging lets the CPU root ports ask the PCH for their reference
	 * clock when leaving L1. The clocks are free-running with no CLKREQ# mapped,
	 * so keep it off, or the next access to a device in L1 hangs the CPU. The M.2_1
	 * and x16 setup options turn it on for their port (pcie_pm.c).
	 */
	for (size_t i = 0; i < ARRAY_SIZE(memupd->FspmConfig.CpuPcieRpClockReqMsgEnable); i++)
		memupd->FspmConfig.CpuPcieRpClockReqMsgEnable[i] = CONFIG(PCIEXP_CLK_PM);

	/* Setup options for the slots on the CPU: M.2_1 is root port 1, the x16 slot is 2 */
	memupd->FspmConfig.CpuPcieRpPcieSpeed[0] =
		pcie_speed_control_to_upd(get_uint_option("pcie_m2_1_speed", SPEED_AUTO));
	memupd->FspmConfig.CpuPcieRpPcieSpeed[1] =
		pcie_speed_control_to_upd(get_uint_option("pcie_x16_speed", SPEED_AUTO));
#ifdef BOARD_CPU_M2_GEN5_SLOT
	/* An M.2 slot on the second x16 root port (00:01.1) */
	memupd->FspmConfig.CpuPcieRpPcieSpeed[2] =
		pcie_speed_control_to_upd(get_uint_option("pcie_m2_gen5_speed", SPEED_AUTO));
#endif

	/* Audio setup option; mainboard.c drops the device to match */
	if (!get_uint_option(BOARD_AUDIO_OPTION, 1))
		memupd->FspmConfig.PchHdaEnable = 0;

	/* 64 MB unless set otherwise; the SoC code defaults to 60 MB */
	if (memupd->FspmConfig.InternalGfx)
		memupd->FspmConfig.IgdDvmt50PreAlloc =
			get_uint_option("igd_dvmt_prealloc", IGD_SM_64MB);

	memupd->FspmConfig.PrimaryDisplay = get_uint_option("primary_display",
							    PRIMARY_DISPLAY_AUTO);

	variant_memory_init_params(memupd);
	if (CONFIG(BOARD_ASUS_LGA1700_PCIE_PM))
		pcie_pm_memory_init(memupd);

	if (CONFIG(BOARD_ASUS_LGA1700_DDR5))
		select_spd_page_0();
	memcfg_init(memupd, &variant_mem_config, &variant_spd_info, false);

	/*
	 * Memory profile, setup option "memory_profile" (cfr.c). Default 0 is the
	 * JEDEC SPD profile; 2 and 3 are XMP profiles 1 and 2. XMP needs higher voltages, so
	 * it is only offered where setting them is known (xmp_ddr4.c, xmp_ddr5.c).
	 */
	memupd->FspmConfig.SpdProfileSelected = CONFIG(BOARD_ASUS_LGA1700_XMP) ?
						get_uint_option("memory_profile", 0) : 0;
	/* Setup option "sagv": 0 is off (FSP default), 5 lets the memory change speed */
	memupd->FspmConfig.SaGv = get_uint_option("sagv", SAGV_DEFAULT);
	memupd->FspmConfig.ActiveCoreCount = get_uint_option("active_pcores",
							     ACTIVE_CORES_ALL);
	memupd->FspmConfig.ActiveSmallCoreCount = get_uint_option("active_ecores",
								  ACTIVE_CORES_ALL);

	/*
	 * Setup options live in SMMSTORE (flash), so a CMOS clear (CLRTC jumper or
	 * battery removal) does not reset them by itself: mainboard.c deletes them in
	 * ramstage and reboots. Until then, use FSP's defaults instead of the memory, core
	 * count and voltage options, which may not boot. Nothing is written here: romstage
	 * reads the flash through the cache, so it may not see its own writes.
	 */
	const bool cmos_cleared = read32(pmc_mmio_regs() + GEN_PMCON_B) & RTC_BATTERY_DEAD;

	if (cmos_cleared) {
		printk(BIOS_WARNING, "RTC power lost: default memory and core options\n");
		memupd->FspmConfig.SpdProfileSelected = 0;
		memupd->FspmConfig.SaGv = SaGv_Disabled;
		memupd->FspmConfig.ActiveCoreCount = ACTIVE_CORES_ALL;
		memupd->FspmConfig.ActiveSmallCoreCount = ACTIVE_CORES_ALL;

		/* Erase memory training data on CMOS clear */
		if (memupd->FspmArchUpd.BootMode != FSP_BOOT_ON_S3_RESUME) {
			printk(BIOS_INFO, "CMOS clear: training memory again\n");
			memupd->FspmArchUpd.NvsBufferPtr = 0;
			memupd->FspmArchUpd.BootMode = FSP_BOOT_WITH_FULL_CONFIGURATION;
		}
	}

	/*
	 * An XMP profile, SA GV, a speed limit or a voltage that did not train last time goes
	 * back to the defaults. S3 resume keeps what the memory runs with.
	 */
	if (CONFIG(BOARD_ASUS_LGA1700_XMP))
		manual_mv = check_memory_profile(memupd, cmos_cleared);

	variant_configure_gpio_pads();
	if (CONFIG(BOARD_ASUS_LGA1700_PCIE_PM))
		pcie_pm_configure_pads();

	/* After the GPIO table, which puts the pin controlled rails at their default */
	if (CONFIG(BOARD_ASUS_LGA1700_VOLTAGES))
		mainboard_set_voltages(cmos_cleared);
	if (CONFIG(BOARD_ASUS_LGA1700_DDR4_XMP))
		mainboard_set_ddr4_profile(memupd, &manual_mv);
	if (CONFIG(BOARD_ASUS_LGA1700_DDR5_XMP))
		mainboard_set_ddr5_profile(memupd, &manual_mv);
	if (CONFIG(BOARD_ASUS_LGA1700_XMP)) {
		start_profile_training(memupd, manual_mv);
		mainboard_set_sa_voltage(memupd);
	}

	/* The table turned the CPU LED off; memory training comes next */
	if (CONFIG(BOARD_ASUS_LGA1700_QLED) &&
	    memupd->FspmArchUpd.BootMode != FSP_BOOT_ON_S3_RESUME)
		gpio_set(QLED_DRAM, 1);

	/* Steady again when memory works, so it keeps blinking if memory init hangs */
	if (power_led_shows_memory_init() &&
	    memupd->FspmArchUpd.BootMode != FSP_BOOT_ON_S3_RESUME)
		set_power_led(POWER_LED_MEMORY_INIT);
}

/* Also runs on S3 resume, where the LED is steady already: bootblock.c sets it */
static void memory_init_done(int unused)
{
	if (power_led_shows_memory_init())
		set_power_led(POWER_LED_STEADY);
}

CBMEM_CREATION_HOOK(memory_init_done);
