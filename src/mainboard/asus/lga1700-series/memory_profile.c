/* SPDX-License-Identifier: GPL-2.0-only */

#include <acpi/acpi.h>
#include <arch/io.h>
#include <baseboard/memory_profile.h>
#include <baseboard/sa_voltage.h>
#include <baseboard/voltage.h>
#include <baseboard/xmp_ddr5.h>
#include <bootstate.h>
#include <cbmem.h>
#include <console/console.h>
#include <intelblocks/pmclib.h>
#include <option.h>
#include <pc80/mc146818rtc.h>
#include <soc/iomap.h>
#include <soc/pm.h>
#include <soc/soc_chip.h>
#include <types.h>

/*
 * CMOS bytes that nothing else uses (coreboot keeps "ramtop" in 0x64-0x71). A CMOS clear
 * resets them. Bits 2:0 are the profile, as in FSP-M SpdProfileSelected, and bit 3 is set if
 * SA GV is on: it trains the memory at more than one speed. Each comes with a byte for the
 * speed limit in units of 100 MT/s, with bit 7 set for exact XMP timings on DDR5 or the gear
 * in bits 7:6 on DDR4. One more byte each is for the system agent voltage, and on boards with
 * an option for it another for the DRAM voltage: 0 for automatic, or the number of steps
 * above the minimum plus 1.
 *
 * TRAINED: the settings the saved training data belongs to. FSP may reuse the data after
 * they have changed, for example XMP speeds at JEDEC voltages, so train again when they
 * change. It is TRAINED_NOT_SAVED from the end of memory init until ramstage, as the
 * data is written to the flash in between.
 *
 * ATTEMPT: settings other than JEDEC timings without SA GV whose memory init has started
 * and not finished, with the number of tries in bits 7:4, or that failed.
 */
#define CMOS_TRAINED		0x60
#define  TRAINED_MAGIC		0xa0
#define  TRAINED_NOT_SAVED	0x50
#define CMOS_ATTEMPT		0x61
#define  ATTEMPT_TRY(n)		((0x8 + (n)) << 4)
#define  ATTEMPT_FAILED		0xf0
#define  MAX_TRIES		5
#define CMOS_TRAINED_SPEED	0x62
#define CMOS_ATTEMPT_SPEED	0x63
#define  SPEED_EXACT_TIMINGS	0x80
#define  SPEED_GEAR_SHIFT	6
#define  SPEED_MASK		(CONFIG(BOARD_ASUS_LGA1700_DDR4_XMP) ? 0x3f : 0x7f)
#define CMOS_TRAINED_VOLTAGE	0x72
#define CMOS_ATTEMPT_VOLTAGE	0x73
#define CMOS_TRAINED_SA		0x74
#define CMOS_ATTEMPT_SA		0x75

/* Set when the board was turned on with the power button, or off by holding it */
#define POWER_BUTTON_STS	(PWRBTN_STS | PRBTNOR_STS)

#define SETTINGS_MASK		0x0f
#define PROFILE_MASK		0x07
#define SETTINGS_SAGV		0x08
#define SPD_PROFILE_JEDEC	0
#define SPD_PROFILE_XMP1	2
#define SPD_PROFILE_XMP2	3

static uint8_t voltage_to_cmos(unsigned int mv)
{
	if (mv < DRAM_MV_MIN || mv > DRAM_MV_MAX)
		return 0;
	return (mv - DRAM_MV_MIN) / DRAM_MV_STEP + 1;
}

static uint8_t sa_to_cmos(unsigned int mv)
{
	if (mv < SA_MV_MIN || mv > SA_MV_MAX)
		return 0;
	return (mv - SA_MV_MIN) / SA_MV_STEP + 1;
}

#if ENV_RAMINIT
static uint8_t current_settings, current_speed, current_voltage, current_sa;
/*
 * What the options ask for. The board code may still drop the profile, but the next start looks
 * for a failed attempt with the options again, so that is what the attempt bytes must hold.
 */
static uint8_t wanted_settings, wanted_speed, wanted_voltage, wanted_sa;
static bool training;

static bool s3_resume(const FSPM_UPD *memupd)
{
	return memupd->FspmArchUpd.BootMode == FSP_BOOT_ON_S3_RESUME;
}

/*
 * On S3 resume the memory still runs with the settings of the last training. The options
 * may have changed since then, so they don't count.
 */
static bool resume_with_trained(const FSPM_UPD *memupd)
{
	return s3_resume(memupd) && (cmos_read(CMOS_TRAINED) & ~SETTINGS_MASK) == TRAINED_MAGIC;
}

/* The profile and SA GV as in the CMOS bytes */
static uint8_t get_settings(const FSPM_UPD *memupd)
{
	return (memupd->FspmConfig.SpdProfileSelected & PROFILE_MASK) |
	       (memupd->FspmConfig.SaGv == SaGv_Enabled ? SETTINGS_SAGV : 0);
}

static void set_settings(FSPM_UPD *memupd, uint8_t settings)
{
	memupd->FspmConfig.SpdProfileSelected = settings & PROFILE_MASK;
	memupd->FspmConfig.SaGv = (settings & SETTINGS_SAGV) ? SaGv_Enabled : SaGv_Disabled;
}

/*
 * The speed limit of an XMP profile in units of 100 MT/s, 0 for none. Exact timings and the
 * gear need their own training and get their own tries, just like another speed.
 */
static uint8_t speed_setting(const FSPM_UPD *memupd, uint8_t profile)
{
	unsigned int mts;
	uint8_t speed;

	if (profile == SPD_PROFILE_JEDEC)
		return 0;

	if (resume_with_trained(memupd))
		return cmos_read(CMOS_TRAINED_SPEED);

	mts = get_uint_option("xmp_max_speed", 0);

#define IS_XMP_MAX_SPEED(_mts)	|| mts == _mts
	speed = (0 XMP_MAX_SPEEDS(IS_XMP_MAX_SPEED)) ? mts / 100 : 0;
	if (CONFIG(BOARD_ASUS_LGA1700_DDR5_XMP) && get_uint_option("xmp_exact_timings", 0) == 1)
		speed |= SPEED_EXACT_TIMINGS;
	if (CONFIG(BOARD_ASUS_LGA1700_DDR4_XMP)) {
		const unsigned int gear = get_uint_option("xmp_gear", XMP_GEAR_AUTO);

		if (gear == XMP_GEAR_1 || gear == XMP_GEAR_2)
			speed |= gear << SPEED_GEAR_SHIFT;
	}
	return speed;
}

/* The speed limit in MT/s: DDR4 speeds are not multiples of 100 */
static unsigned int speed_limit(uint8_t speed)
{
#define SPEED_IN_MTS(_mts)	+ ((speed & SPEED_MASK) == (_mts) / 100 ? (_mts) : 0)
	return 0 XMP_MAX_SPEEDS(SPEED_IN_MTS);
}

static unsigned int voltage_from_cmos(uint8_t voltage)
{
	const unsigned int mv = DRAM_MV_MIN + (voltage - 1) * DRAM_MV_STEP;

	return (voltage && mv <= DRAM_MV_MAX) ? mv : 0;
}

/* The manual DRAM voltage as in the CMOS bytes. A voltage out of range is automatic. */
static uint8_t voltage_setting(const FSPM_UPD *memupd, bool cmos_cleared)
{
	if (!CONFIG(BOARD_ASUS_LGA1700_VOLTAGES))
		return 0;

	if (resume_with_trained(memupd))
		return cmos_read(CMOS_TRAINED_VOLTAGE);

	if (cmos_cleared || !CONFIG(BOARD_ASUS_LGA1700_VOLTAGE_OPTIONS))
		return 0;

	return voltage_to_cmos(get_uint_option("dram_voltage", 0));
}

/* The system agent voltage as in the CMOS bytes. A voltage out of range is the default. */
static uint8_t sa_setting(const FSPM_UPD *memupd, bool cmos_cleared)
{
	if (resume_with_trained(memupd))
		return cmos_read(CMOS_TRAINED_SA);

	return cmos_cleared ? 0 : sa_to_cmos(get_uint_option("sa_voltage", 0));
}

static void set_sa(FSPM_UPD *memupd, uint8_t sa)
{
	const unsigned int mv = SA_MV_MIN + (sa - 1) * SA_MV_STEP;
	const bool manual = sa && mv <= SA_MV_MAX;

	memupd->FspmConfig.SaVoltageMode = manual;
	memupd->FspmConfig.SaVoltageOverride = manual ? mv : 0;
}

static bool same_voltages(uint8_t voltage_addr, uint8_t voltage, uint8_t sa_addr, uint8_t sa)
{
	return (!CONFIG(BOARD_ASUS_LGA1700_VOLTAGES) || cmos_read(voltage_addr) == voltage) &&
	       cmos_read(sa_addr) == sa;
}

/* Bits 7:4 of the attempt byte for these settings, 0 if it was for others */
static uint8_t read_attempt(uint8_t settings, uint8_t speed, uint8_t voltage, uint8_t sa)
{
	const uint8_t attempt = cmos_read(CMOS_ATTEMPT);

	if ((attempt & SETTINGS_MASK) != settings || cmos_read(CMOS_ATTEMPT_SPEED) != speed ||
	    !same_voltages(CMOS_ATTEMPT_VOLTAGE, voltage, CMOS_ATTEMPT_SA, sa))
		return 0;
	return attempt & ~SETTINGS_MASK;
}

static void write_cmos_if_changed(uint8_t value, uint8_t addr)
{
	if (cmos_read(addr) != value)
		cmos_write(value, addr);
}

static unsigned int tries(uint8_t attempt)
{
	const unsigned int state = attempt >> 4;

	return (state > 0x8 && state <= 0x8 + MAX_TRIES) ? state - 0x8 : 0;
}

/*
 * FSP may ask for a reset during a training that goes well, so an unfinished one is not
 * a failure yet. A hang only ends when the board is turned off. If the power button was
 * used since, the settings have failed. After other resets, such as with the reset button,
 * give up after a few tries.
 */
static bool attempt_failed(uint8_t attempt)
{
	const struct chipset_power_state *ps = pmc_get_power_state();

	return tries(attempt) >= MAX_TRIES || (ps && (ps->pm1_sts & POWER_BUTTON_STS));
}

unsigned int check_memory_profile(FSPM_UPD *memupd, bool cmos_cleared)
{
	const uint8_t selected = memupd->FspmConfig.SpdProfileSelected;
	/* FSP has more profiles than the setup option */
	const uint8_t profile = (selected == SPD_PROFILE_XMP1 || selected == SPD_PROFILE_XMP2) ?
				selected : SPD_PROFILE_JEDEC;
	const uint8_t settings = profile | (get_settings(memupd) & SETTINGS_SAGV);
	const uint8_t voltage = voltage_setting(memupd, cmos_cleared);
	const uint8_t sa = sa_setting(memupd, cmos_cleared);
	const uint8_t speed = speed_setting(memupd, profile);
	const uint8_t attempt = read_attempt(settings, speed, voltage, sa);

	wanted_settings = settings;
	wanted_speed = speed;
	wanted_voltage = voltage;
	wanted_sa = sa;

	set_settings(memupd, settings);
	set_sa(memupd, sa);

	printk(BIOS_DEBUG, "Memory profile: %u, SA GV %s, trained 0x%02x/0x%02x, attempt 0x%02x/0x%02x\n",
	       profile, (settings & SETTINGS_SAGV) ? "on" : "off", cmos_read(CMOS_TRAINED),
	       cmos_read(CMOS_TRAINED_SPEED), cmos_read(CMOS_ATTEMPT),
	       cmos_read(CMOS_ATTEMPT_SPEED));
	if (CONFIG(BOARD_ASUS_LGA1700_VOLTAGES))
		printk(BIOS_DEBUG, "Manual DRAM voltage: %u mV, trained 0x%02x, attempt 0x%02x\n",
		       voltage_from_cmos(voltage), cmos_read(CMOS_TRAINED_VOLTAGE),
		       cmos_read(CMOS_ATTEMPT_VOLTAGE));
	printk(BIOS_DEBUG, "System agent voltage: %u mV, trained 0x%02x, attempt 0x%02x\n",
	       memupd->FspmConfig.SaVoltageOverride, cmos_read(CMOS_TRAINED_SA),
	       cmos_read(CMOS_ATTEMPT_SA));

	if (resume_with_trained(memupd)) {
		set_settings(memupd, cmos_read(CMOS_TRAINED));
		return voltage_from_cmos(voltage);
	}

	/* Choosing the defaults, or a CMOS clear, allows the next try */
	if (!settings && !voltage && !sa) {
		write_cmos_if_changed(0, CMOS_ATTEMPT);
		return 0;
	}

	if (tries(attempt) && !s3_resume(memupd) && attempt_failed(attempt))
		cmos_write(ATTEMPT_FAILED | settings, CMOS_ATTEMPT);
	else if (attempt != ATTEMPT_FAILED)
		return voltage_from_cmos(voltage);

	printk(BIOS_WARNING, "Memory training did not finish with the chosen memory options, using "
	       "JEDEC timings at the default voltages and no SA GV\n");
	set_settings(memupd, SPD_PROFILE_JEDEC);
	set_sa(memupd, 0);
	return 0;
}

/* JEDEC timings at the default voltages without SA GV: nothing to go back to */
static bool default_settings(void)
{
	return !current_settings && !current_voltage && !current_sa;
}

void start_profile_training(FSPM_UPD *memupd, unsigned int dram_mv)
{
	uint8_t attempt;

	current_settings = get_settings(memupd);
	current_speed = speed_setting(memupd, current_settings & PROFILE_MASK);
	current_voltage = voltage_to_cmos(dram_mv);
	current_sa = sa_to_cmos(memupd->FspmConfig.SaVoltageOverride);

	if (speed_limit(current_speed)) {
		memupd->FspmConfig.DdrFreqLimit = speed_limit(current_speed);
		printk(BIOS_INFO, "XMP: limited to %u MT/s\n", memupd->FspmConfig.DdrFreqLimit);
	}
	if (CONFIG(BOARD_ASUS_LGA1700_DDR4_XMP) && current_speed >> SPEED_GEAR_SHIFT) {
		memupd->FspmConfig.GearRatio = current_speed >> SPEED_GEAR_SHIFT;
		printk(BIOS_INFO, "XMP: gear %u\n", memupd->FspmConfig.GearRatio);
	}
	/* From here on SpdProfileSelected may be FSP's custom profile */
	if (CONFIG(BOARD_ASUS_LGA1700_DDR5_XMP) && (current_speed & SPEED_EXACT_TIMINGS))
		use_exact_xmp_timings(memupd);

	/* The memory keeps its contents and its training */
	if (s3_resume(memupd))
		return;

	training = true;

	if (!default_settings()) {
		attempt = read_attempt(wanted_settings, wanted_speed, wanted_voltage, wanted_sa);
		write_cmos_if_changed(wanted_speed, CMOS_ATTEMPT_SPEED);
		if (CONFIG(BOARD_ASUS_LGA1700_VOLTAGES))
			write_cmos_if_changed(wanted_voltage, CMOS_ATTEMPT_VOLTAGE);
		write_cmos_if_changed(wanted_sa, CMOS_ATTEMPT_SA);
		cmos_write(ATTEMPT_TRY(tries(attempt) + 1) | wanted_settings, CMOS_ATTEMPT);
		/*
		 * After a power loss nothing has cleared these yet, and they would still be
		 * set after a reset by FSP. pmc_get_power_state() keeps its copy.
		 */
		outw(POWER_BUTTON_STS, ACPI_BASE_ADDRESS + PM1_STS);
	}

	if (cmos_read(CMOS_TRAINED) == (TRAINED_MAGIC | current_settings) &&
	    cmos_read(CMOS_TRAINED_SPEED) == current_speed &&
	    same_voltages(CMOS_TRAINED_VOLTAGE, current_voltage, CMOS_TRAINED_SA, current_sa))
		return;

	cmos_write(0, CMOS_TRAINED);
	printk(BIOS_INFO, "Memory options changed: training memory again\n");
	memupd->FspmArchUpd.NvsBufferPtr = 0;
	memupd->FspmArchUpd.BootMode = FSP_BOOT_WITH_FULL_CONFIGURATION;
}

/* Runs right after memory init has succeeded */
static void profile_trained(int is_recovery)
{
	if (!training)
		return;
	if (cmos_read(CMOS_TRAINED) != (TRAINED_MAGIC | current_settings)) {
		cmos_write(current_speed, CMOS_TRAINED_SPEED);
		if (CONFIG(BOARD_ASUS_LGA1700_VOLTAGES))
			cmos_write(current_voltage, CMOS_TRAINED_VOLTAGE);
		cmos_write(current_sa, CMOS_TRAINED_SA);
		cmos_write(TRAINED_NOT_SAVED | current_settings, CMOS_TRAINED);
	}
	if (!default_settings())
		cmos_write(0, CMOS_ATTEMPT);
}

CBMEM_CREATION_HOOK(profile_trained);
#endif /* ENV_RAMINIT */

#if ENV_RAMSTAGE
/* Romstage has written the training data to the flash */
static void profile_saved(void *unused)
{
	const uint8_t trained = cmos_read(CMOS_TRAINED);

	if ((trained & ~SETTINGS_MASK) == TRAINED_NOT_SAVED)
		cmos_write(TRAINED_MAGIC | (trained & SETTINGS_MASK), CMOS_TRAINED);
}

BOOT_STATE_INIT_ENTRY(BS_PRE_DEVICE, BS_ON_ENTRY, profile_saved, NULL);

/*
 * If this start used JEDEC timings because the chosen settings failed, set the options back
 * as well. Setup then shows what is in use, and choosing the same settings again is a new
 * try. The speed limit, the gear and the exact timings stay: they have no effect without XMP.
 */
static void reset_failed_options(void *unused)
{
	const uint8_t attempt = cmos_read(CMOS_ATTEMPT);
	const uint8_t profile = attempt & PROFILE_MASK;
	const bool sagv = attempt & SETTINGS_SAGV;
	const uint8_t voltage = CONFIG(BOARD_ASUS_LGA1700_VOLTAGES) ?
				cmos_read(CMOS_ATTEMPT_VOLTAGE) : 0;
	const uint8_t sa = cmos_read(CMOS_ATTEMPT_SA);

	if (acpi_is_wakeup_s3() || (attempt & ~SETTINGS_MASK) != ATTEMPT_FAILED)
		return;

	/* Only if these are the settings that failed */
	if (get_uint_option("memory_profile", 0) != profile ||
	    (get_uint_option("sagv", SAGV_DEFAULT) == SaGv_Enabled) != sagv ||
	    sa_to_cmos(get_uint_option("sa_voltage", 0)) != sa ||
	    (CONFIG(BOARD_ASUS_LGA1700_VOLTAGE_OPTIONS) &&
	     voltage_to_cmos(get_uint_option("dram_voltage", 0)) != voltage))
		return;

	/* SA GV and manual voltages would also be used with the JEDEC timings: reset them too */
	if ((profile != SPD_PROFILE_JEDEC &&
	     set_uint_option("memory_profile", SPD_PROFILE_JEDEC) != CB_SUCCESS) ||
	    (sagv && set_uint_option("sagv", SaGv_Disabled) != CB_SUCCESS) ||
	    (sa && set_uint_option("sa_voltage", 0) != CB_SUCCESS) ||
	    (voltage && set_uint_option("dram_voltage", 0) != CB_SUCCESS)) {
		printk(BIOS_WARNING, "Could not reset the memory options that failed. To try them "
		       "again, start once with the defaults.\n");
		return;
	}

	cmos_write(0, CMOS_ATTEMPT);
	printk(BIOS_WARNING, "Memory training failed before, back to the defaults:%s%s%s%s. Choose the "
	       "options again for another try.\n", profile ? " memory profile" : "",
	       sagv ? " SA GV" : "", sa ? " system agent voltage" : "",
	       voltage ? " DRAM voltage" : "");
}

/* The payload has not read the options yet. After a CMOS clear, mainboard.c erases them. */
BOOT_STATE_INIT_ENTRY(BS_PRE_DEVICE, BS_ON_EXIT, reset_failed_options, NULL);
#endif
