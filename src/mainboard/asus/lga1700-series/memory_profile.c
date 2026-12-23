/* SPDX-License-Identifier: GPL-2.0-only */

#include <acpi/acpi.h>
#include <arch/io.h>
#include <baseboard/memory_profile.h>
#include <baseboard/sa_voltage.h>
#include <baseboard/voltage.h>
#include <baseboard/xmp_ddr5.h>
#include <bootstate.h>
#include <cbmem.h>
#include <commonlib/bsd/ipchksum.h>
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
 * in bits 7:6 on DDR4. One more byte each is for the system agent voltage, and another for the
 * manual voltage of the DRAM (DDR4) or the memory controller (DDR5): 0 for automatic, or the
 * number of steps above the minimum plus 1.
 *
 * TRAINED: the settings the saved training data belongs to. FSP may reuse the data after
 * they have changed, for example XMP speeds at JEDEC voltages, so train again when they
 * change. It is TRAINED_NOT_SAVED from the end of memory init until ramstage, as the
 * data is written to the flash in between. DDR5 has another TRAINED_MAGIC, as older images had
 * an option for the JEDEC speed that is not in these bytes.
 *
 * ATTEMPT: settings other than the defaults whose memory init has started and not finished,
 * with the number of tries in bits 7:4, or that failed.
 *
 * Both have a 16-bit checksum, low byte first. If it is wrong, the record counts as empty.
 */
#define CMOS_TRAINED		0x60
#define  TRAINED_MAGIC		(CONFIG(BOARD_ASUS_LGA1700_DDR5_XMP) ? 0xb0 : 0xa0)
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
#define CMOS_TRAINED_CHECKSUM	0x76
#define CMOS_ATTEMPT_CHECKSUM	0x78

/* Set when the board was turned on with the power button, or off by holding it */
#define POWER_BUTTON_STS	(PWRBTN_STS | PRBTNOR_STS)

#define SETTINGS_MASK		0x0f
#define PROFILE_MASK		0x07
#define SETTINGS_SAGV		0x08
#define SPD_PROFILE_JEDEC	0
#define SPD_PROFILE_XMP1	2
#define SPD_PROFILE_XMP2	3

/* The rail with a manual voltage: DRAM (xmp_ddr4.c) or memory controller (xmp_ddr5.c) */
#if CONFIG(BOARD_ASUS_LGA1700_DDR5_XMP)
#define MANUAL_RAIL		"memory controller"
#define MANUAL_OPTION		"memctrl_voltage"
#define MANUAL_MV_MIN		MEMCTRL_MV_MIN
#define MANUAL_MV_MAX		MEMCTRL_MV_MAX
#define MANUAL_MV_STEP		MEMCTRL_MV_STEP
#else
#define MANUAL_RAIL		"DRAM"
#define MANUAL_OPTION		"dram_voltage"
#define MANUAL_MV_MIN		DRAM_MV_MIN
#define MANUAL_MV_MAX		DRAM_MV_MAX
#define MANUAL_MV_STEP		DRAM_MV_STEP
#endif

struct cmos_record {
	uint8_t state;		/* Address of the byte with the state, the profile and SA GV */
	uint8_t settings[3];	/* Addresses of the other bytes */
	uint8_t checksum;
};

static const struct cmos_record trained_record = {
	.state = CMOS_TRAINED,
	.settings = { CMOS_TRAINED_SPEED, CMOS_TRAINED_VOLTAGE, CMOS_TRAINED_SA },
	.checksum = CMOS_TRAINED_CHECKSUM,
};

static const struct cmos_record attempt_record = {
	.state = CMOS_ATTEMPT,
	.settings = { CMOS_ATTEMPT_SPEED, CMOS_ATTEMPT_VOLTAGE, CMOS_ATTEMPT_SA },
	.checksum = CMOS_ATTEMPT_CHECKSUM,
};

/* Never equal to the stored bytes if the CMOS is all 0x00 or all 0xff */
static uint16_t record_checksum(const struct cmos_record *record)
{
	const uint8_t data[] = {
		cmos_read(record->state),
		cmos_read(record->settings[0]),
		cmos_read(record->settings[1]),
		cmos_read(record->settings[2]),
	};

	return ipchksum(data, sizeof(data));
}

static bool record_valid(const struct cmos_record *record)
{
	return record_checksum(record) == (cmos_read(record->checksum) |
					   cmos_read(record->checksum + 1) << 8);
}

static void write_cmos_if_changed(uint8_t value, uint8_t addr)
{
	if (cmos_read(addr) != value)
		cmos_write(value, addr);
}

/* Write the state and the checksum. Call it last, after the other bytes of the record. */
static void write_state(const struct cmos_record *record, uint8_t value)
{
	uint16_t checksum;

	write_cmos_if_changed(value, record->state);
	checksum = record_checksum(record);
	write_cmos_if_changed(checksum & 0xff, record->checksum);
	write_cmos_if_changed(checksum >> 8, record->checksum + 1);
}

static uint8_t voltage_to_cmos(unsigned int mv)
{
	if (mv < MANUAL_MV_MIN || mv > MANUAL_MV_MAX)
		return 0;
	return (mv - MANUAL_MV_MIN) / MANUAL_MV_STEP + 1;
}

static uint8_t sa_to_cmos(unsigned int mv)
{
	if (mv < SA_MV_MIN || mv > SA_MV_MAX)
		return 0;
	return (mv - SA_MV_MIN) / SA_MV_STEP + 1;
}

/*
 * The speed limit in units of 100 MT/s, 0 for none. With XMP also exact timings and the gear:
 * they need their own training and get their own tries, just like another speed.
 */
static uint8_t speed_option(uint8_t profile)
{
	const unsigned int mts = get_uint_option(MEMORY_SPEED_OPTION, 0);
	uint8_t speed;

#define IS_MEMORY_SPEED(_mts)	|| mts == _mts
	speed = (0 MEMORY_SPEEDS(IS_MEMORY_SPEED)) ? mts / 100 : 0;
	if (profile == SPD_PROFILE_JEDEC)
		return speed;

	if (CONFIG(BOARD_ASUS_LGA1700_DDR5_XMP) && get_uint_option("xmp_exact_timings", 0) == 1)
		speed |= SPEED_EXACT_TIMINGS;
	if (CONFIG(BOARD_ASUS_LGA1700_DDR4_XMP)) {
		const unsigned int gear = get_uint_option("xmp_gear", XMP_GEAR_AUTO);

		if (gear == XMP_GEAR_1 || gear == XMP_GEAR_2)
			speed |= gear << SPEED_GEAR_SHIFT;
	}
	return speed;
}

#if ENV_RAMINIT
static uint8_t current_settings, current_speed, current_voltage, current_sa;
/*
 * What the options ask for. The board code may still drop the profile, but the next start looks
 * for a failed attempt with the options again, so that is what the attempt bytes must hold.
 */
static uint8_t wanted_settings, wanted_speed, wanted_voltage, wanted_sa;
static bool training;
static bool no_speed_limit;	/* CMOS cleared or back to the defaults: ignore the option */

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

/* The speed limit as in the CMOS bytes */
static uint8_t speed_setting(const FSPM_UPD *memupd, uint8_t profile)
{
	if (resume_with_trained(memupd))
		return cmos_read(CMOS_TRAINED_SPEED);

	return no_speed_limit ? 0 : speed_option(profile);
}

/* The speed limit in MT/s: DDR4 speeds are not multiples of 100 */
static unsigned int speed_limit(uint8_t speed)
{
#define SPEED_IN_MTS(_mts)	+ ((speed & SPEED_MASK) == (_mts) / 100 ? (_mts) : 0)
	return 0 MEMORY_SPEEDS(SPEED_IN_MTS);
}

static unsigned int voltage_from_cmos(uint8_t voltage)
{
	const unsigned int mv = MANUAL_MV_MIN + (voltage - 1) * MANUAL_MV_STEP;

	return (voltage && mv <= MANUAL_MV_MAX) ? mv : 0;
}

/* The manual voltage as in the CMOS bytes. A voltage out of range is automatic. */
static uint8_t voltage_setting(const FSPM_UPD *memupd, bool cmos_cleared)
{
	if (resume_with_trained(memupd))
		return cmos_read(CMOS_TRAINED_VOLTAGE);

	return cmos_cleared ? 0 : voltage_to_cmos(get_uint_option(MANUAL_OPTION, 0));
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
	return cmos_read(voltage_addr) == voltage && cmos_read(sa_addr) == sa;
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

/* Empty a record with a wrong checksum: train again, or forget the attempt */
static void check_record(const struct cmos_record *record, const char *name)
{
	if (record_valid(record))
		return;

	printk(BIOS_NOTICE, "Memory profile: no valid record of the %s settings in CMOS\n", name);
	write_state(record, 0);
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
	uint8_t voltage, sa, speed, attempt;

	check_record(&trained_record, "trained");
	check_record(&attempt_record, "attempted");

	no_speed_limit = cmos_cleared;
	voltage = voltage_setting(memupd, cmos_cleared);
	sa = sa_setting(memupd, cmos_cleared);
	speed = speed_setting(memupd, profile);
	attempt = read_attempt(settings, speed, voltage, sa);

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
	printk(BIOS_DEBUG, "Manual " MANUAL_RAIL " voltage: %u mV, trained 0x%02x, attempt 0x%02x\n",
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
	if (!settings && !speed && !voltage && !sa) {
		write_state(&attempt_record, 0);
		return 0;
	}

	if (tries(attempt) && !s3_resume(memupd) && attempt_failed(attempt))
		write_state(&attempt_record, ATTEMPT_FAILED | settings);
	else if (attempt != ATTEMPT_FAILED)
		return voltage_from_cmos(voltage);

	printk(BIOS_WARNING, "Memory training did not finish with the chosen memory options, using "
	       "JEDEC timings at the default voltages and no SA GV\n");
	no_speed_limit = true;
	set_settings(memupd, SPD_PROFILE_JEDEC);
	set_sa(memupd, 0);
	return 0;
}

/* JEDEC timings at the default speed and voltages without SA GV: nothing to go back to */
static bool default_settings(void)
{
	return !current_settings && !current_speed && !current_voltage && !current_sa;
}

void start_profile_training(FSPM_UPD *memupd, unsigned int manual_mv)
{
	uint8_t attempt;

	current_settings = get_settings(memupd);
	/* The limit was meant for the profile, if the board code has dropped that */
	if ((wanted_settings & PROFILE_MASK) != (current_settings & PROFILE_MASK))
		no_speed_limit = true;
	current_speed = speed_setting(memupd, current_settings & PROFILE_MASK);
	current_voltage = voltage_to_cmos(manual_mv);
	current_sa = sa_to_cmos(memupd->FspmConfig.SaVoltageOverride);

	if (speed_limit(current_speed)) {
		memupd->FspmConfig.DdrFreqLimit = speed_limit(current_speed);
		printk(BIOS_INFO, "%s: limited to %u MT/s\n",
		       (current_settings & PROFILE_MASK) ? "XMP" : "JEDEC",
		       memupd->FspmConfig.DdrFreqLimit);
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
		write_cmos_if_changed(wanted_voltage, CMOS_ATTEMPT_VOLTAGE);
		write_cmos_if_changed(wanted_sa, CMOS_ATTEMPT_SA);
		write_state(&attempt_record, ATTEMPT_TRY(tries(attempt) + 1) | wanted_settings);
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

	write_state(&trained_record, 0);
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
		cmos_write(current_voltage, CMOS_TRAINED_VOLTAGE);
		cmos_write(current_sa, CMOS_TRAINED_SA);
		write_state(&trained_record, TRAINED_NOT_SAVED | current_settings);
	}
	if (!default_settings())
		write_state(&attempt_record, 0);
}

CBMEM_CREATION_HOOK(profile_trained);
#endif /* ENV_RAMINIT */

#if ENV_RAMSTAGE
/* Romstage has written the training data to the flash */
static void profile_saved(void *unused)
{
	const uint8_t trained = cmos_read(CMOS_TRAINED);

	if (record_valid(&trained_record) && (trained & ~SETTINGS_MASK) == TRAINED_NOT_SAVED)
		write_state(&trained_record, TRAINED_MAGIC | (trained & SETTINGS_MASK));
}

BOOT_STATE_INIT_ENTRY(BS_PRE_DEVICE, BS_ON_ENTRY, profile_saved, NULL);

/*
 * If this start used JEDEC timings because the chosen settings failed, set the options back
 * as well. Setup then shows what is in use, and choosing the same settings again is a new
 * try. The gear and the exact timings stay: they have no effect without XMP.
 */
static void reset_failed_options(void *unused)
{
	const uint8_t attempt = cmos_read(CMOS_ATTEMPT);
	const uint8_t profile = attempt & PROFILE_MASK;
	const bool sagv = attempt & SETTINGS_SAGV;
	const uint8_t speed = cmos_read(CMOS_ATTEMPT_SPEED);
	const uint8_t voltage = cmos_read(CMOS_ATTEMPT_VOLTAGE);
	const uint8_t sa = cmos_read(CMOS_ATTEMPT_SA);

	if (acpi_is_wakeup_s3() || !record_valid(&attempt_record) ||
	    (attempt & ~SETTINGS_MASK) != ATTEMPT_FAILED)
		return;

	/* Only if these are the settings that failed */
	if (get_uint_option("memory_profile", 0) != profile ||
	    (get_uint_option("sagv", SAGV_DEFAULT) == SaGv_Enabled) != sagv ||
	    sa_to_cmos(get_uint_option("sa_voltage", 0)) != sa ||
	    speed_option(profile) != speed ||
	    voltage_to_cmos(get_uint_option(MANUAL_OPTION, 0)) != voltage)
		return;

	/*
	 * SA GV, manual voltages and the speed would also be used with the JEDEC timings:
	 * reset them too
	 */
	if ((profile != SPD_PROFILE_JEDEC &&
	     set_uint_option("memory_profile", SPD_PROFILE_JEDEC) != CB_SUCCESS) ||
	    (sagv && set_uint_option("sagv", SaGv_Disabled) != CB_SUCCESS) ||
	    (sa && set_uint_option("sa_voltage", 0) != CB_SUCCESS) ||
	    ((speed & SPEED_MASK) && set_uint_option(MEMORY_SPEED_OPTION, 0) != CB_SUCCESS) ||
	    (voltage && set_uint_option(MANUAL_OPTION, 0) != CB_SUCCESS)) {
		printk(BIOS_WARNING, "Could not reset the memory options that failed. To try them "
		       "again, start once with the defaults.\n");
		return;
	}

	write_state(&attempt_record, 0);
	printk(BIOS_WARNING, "Memory training failed before, back to the defaults:%s%s%s%s%s. "
	       "Choose the options again for another try.\n", profile ? " memory profile" : "",
	       sagv ? " SA GV" : "", sa ? " system agent voltage" : "",
	       (speed & SPEED_MASK) ? " memory speed" : "",
	       voltage ? " " MANUAL_RAIL " voltage" : "");
}

/* The payload has not read the options yet. After a CMOS clear, mainboard.c deletes them. */
BOOT_STATE_INIT_ENTRY(BS_PRE_DEVICE, BS_ON_EXIT, reset_failed_options, NULL);
#endif
