/* SPDX-License-Identifier: GPL-2.0-only */

#include <baseboard/cpu_options.h>
#include <baseboard/erp_options.h>
#include <baseboard/fan_options.h>
#include <baseboard/memory_profile.h>
#include <baseboard/sa_voltage.h>
#include <baseboard/variant.h>
#include <baseboard/voltage.h>
#include <baseboard/xmp_ddr5.h>
#include <boot/coreboot_tables.h>
#include <cf9_reset.h>
#include <console/console.h>
#include <drivers/option/cfr_frontend.h>
#include <intelblocks/cfr.h>
#include <intelblocks/cpulib.h>
#include <intelblocks/pcie_rp.h>
#include <option.h>
#include <soc/cfr.h>
#include <soc/soc_chip.h>
#include <string.h>
#include <variant/board.h>

#if CONFIG(BOARD_ASUS_LGA1700_XMP)
/* Values are FSP-M SpdProfileSelected. */
static const struct sm_object memory_profile = SM_DECLARE_ENUM({
	.opt_name	= "memory_profile",
	.ui_name	= "Memory profile",
	.ui_helptext	= "XMP also sets the voltage of the profile. If training hangs, turn the"
			  " board off and on: it goes back to Default. If unstable, clear CMOS.",
	.default_value	= 0,
	.values		= (const struct sm_enum_value[]) {
				{ "Default (JEDEC)",	0 },
				{ "XMP profile 1",	2 },
				{ "XMP profile 2",	3 },
				SM_ENUM_VALUE_END	},
});
#endif

/* Applied by memory_profile.c */
#define MEMORY_SPEED_VALUE(_mts)	{ #_mts " MT/s", _mts },

#if CONFIG(BOARD_ASUS_LGA1700_DDR5)
#define MEMORY_SPEED_HELP	"Auto: full speed with XMP. With JEDEC, Intel's limit: 4400 at most on" \
				" boards with four slots."
#else
#define MEMORY_SPEED_HELP	"Auto: full speed with XMP, at most 3200 with JEDEC."
#endif

#if CONFIG(BOARD_ASUS_LGA1700_XMP)
static const struct sm_object memory_speed = SM_DECLARE_ENUM({
	.opt_name	= MEMORY_SPEED_OPTION,
	.ui_name	= "Maximum memory speed",
	.ui_helptext	= MEMORY_SPEED_HELP " If training hangs, turn the board off and on.",
	.default_value	= 0,
	.values		= (const struct sm_enum_value[]) {
				{ "Auto", 0 },
				MEMORY_SPEEDS(MEMORY_SPEED_VALUE)
				SM_ENUM_VALUE_END	},
});
#endif

#if CONFIG(BOARD_ASUS_LGA1700_DDR5_XMP)
/* Applied by memory_profile.c and xmp_ddr5.c */
static const struct sm_object memctrl_voltage = SM_DECLARE_NUMBER({
	.opt_name	= "memctrl_voltage",
	.ui_name	= "Memory controller voltage (mV)",
	.ui_helptext	= "1120 to 1400 in steps of 10, anything else: 1116 or as in the XMP"
			  " profile. Too high can damage the CPU. If training hangs, turn the"
			  " board off and on. If it crashes later, clear CMOS.",
	.default_value	= 0,
	.min		= 0,
	.max		= MEMCTRL_MV_MAX,
	.step		= MEMCTRL_MV_STEP,
	.display_flags	= 0,
});
#endif

#if CONFIG(BOARD_ASUS_LGA1700_DDR4_XMP)
/* Applied by memory_profile.c */
static const struct sm_object xmp_gear = SM_DECLARE_ENUM({
	.opt_name	= "xmp_gear",
	.ui_name	= "XMP gear",
	.ui_helptext	= "Auto: Intel's choice. Gear 1: less latency. Gear 2: easier to train.",
	.default_value	= XMP_GEAR_AUTO,
	.values		= (const struct sm_enum_value[]) {
				{ "Auto",	XMP_GEAR_AUTO	},
				{ "Gear 1",	XMP_GEAR_1	},
				{ "Gear 2",	XMP_GEAR_2	},
				SM_ENUM_VALUE_END		},
}, WITH_DEP_VALUES(&memory_profile, 2, 3));

/* Applied by memory_profile.c and xmp_ddr4.c */
static const struct sm_object dram_voltage = SM_DECLARE_NUMBER({
	.opt_name	= "dram_voltage",
	.ui_name	= "DRAM voltage (mV)",
	.ui_helptext	= "1000 to 1500 in steps of 5, anything else: 1200 or as in the XMP profile."
			  " Too high can damage the memory and the CPU. If training hangs, turn the"
			  " board off and on. If it crashes later, clear CMOS.",
	.default_value	= 0,
	.min		= 0,
	.max		= DRAM_MV_MAX,
	.step		= DRAM_MV_STEP,
	.display_flags	= 0,
});
#endif

#if CONFIG(BOARD_ASUS_LGA1700_XMP)
/* Applied by memory_profile.c and sa_voltage.c */
static const struct sm_object sa_voltage = SM_DECLARE_NUMBER({
	.opt_name	= "sa_voltage",
	.ui_name	= "System agent voltage (mV)",
	.ui_helptext	= "Memory controller inside the CPU, K CPUs only. 900 to 1350 in steps of 10, anything"
			  " else: CPU default. Too high can damage the CPU. If training hangs,"
			  " turn the board off and on. If it crashes later, clear CMOS.",
	.default_value	= 0,
	.min		= 0,
	.max		= SA_MV_MAX,
	.step		= SA_MV_STEP,
	.display_flags	= 0,
});
#endif

#if CONFIG(BOARD_ASUS_LGA1700_DDR5_XMP)
static const struct sm_object xmp_exact_timings = SM_DECLARE_ENUM({
	.opt_name	= "xmp_exact_timings",
	.ui_name	= "XMP timings",
	.ui_helptext	= "Auto: chosen by Intel's memory code, CAS latency may be higher."
			  " Exact: CL, tRCD, tRP and tRAS of the profile, up to the highest JEDEC"
			  " speed of the memory.",
	.default_value	= 0,
	.values		= (const struct sm_enum_value[]) {
				{ "Auto",			0 },
				{ "Exact, as in the profile",	1 },
				SM_ENUM_VALUE_END		},
}, WITH_DEP_VALUES(&memory_profile, 2, 3));
#endif

#if CONFIG(BOARD_ASUS_LGA1700_XMP)
#define SAGV_HELP	" If training hangs, turn the board off and on: it goes back to Disabled."
#else
#define SAGV_HELP	" If the board stops booting, clear CMOS."
#endif

/* Values are FSP-M SaGv. */
static const struct sm_object sagv = SM_DECLARE_ENUM({
	.opt_name	= "sagv",
	.ui_name	= "SA GV",
	.ui_helptext	= "Lowers memory speed and system agent voltage at light load." SAGV_HELP,
	.default_value	= SAGV_DEFAULT,
	.values		= (const struct sm_enum_value[]) {
				{ "Disabled",	SaGv_Disabled	},
				{ "Enabled",	SaGv_Enabled	},
				SM_ENUM_VALUE_END		},
});

/* Read by soc/intel/common/block/power_limit; 0 keeps the CPU's own defaults. */
static const struct sm_object tdp_pl1_override = SM_DECLARE_NUMBER({
	.opt_name	= "tdp_pl1_override",
	.ui_name	= "CPU Power Limit 1 (W)",
	.ui_helptext	= "Long-duration package limit. 0: CPU default (TDP).",
	.default_value	= 0,
	.min		= 0,
	.max		= 400,
	.step		= 1,
	.display_flags	= 0,
});

static const struct sm_object tdp_pl2_override = SM_DECLARE_NUMBER({
	.opt_name	= "tdp_pl2_override",
	.ui_name	= "CPU Power Limit 2 (W)",
	.ui_helptext	= "Short-duration package limit, never below PL1. 0: board default.",
	.default_value	= 0,
	.min		= 0,
	.max		= 500,
	.step		= 1,
	.display_flags	= 0,
});

/* Read by mainboard.c */
static const struct sm_object turbo_mode = SM_DECLARE_BOOL({
	.opt_name	= "turbo_mode",
	.ui_name	= "Turbo Boost",
	.default_value	= true,
});

static const struct sm_object cpu_max_ratio = SM_DECLARE_NUMBER({
	.opt_name	= "cpu_max_ratio",
	.ui_name	= "Maximum P-core CPU ratio",
	.ui_helptext	= "In steps of 100 MHz, can only be lowered. 0: CPU default.",
	.default_value	= 0,
	.min		= 0,
	.max		= 60,
	.step		= 1,
	.display_flags	= 0,
}, WITH_DEP_VALUES(&turbo_mode, true));

/*
 * Limits by the number of active cores, like "By Core Usage" in the vendor setup.
 * Applied by mainboard.c together with the overall limit; 0 leaves one alone.
 */
static const struct sm_object pcore_ratio_per_count = SM_DECLARE_BOOL({
	.opt_name	= "pcore_ratio_per_count",
	.ui_name	= "P-core ratio by active cores",
	.ui_helptext	= "Separate limit for each number of active P-cores.",
	.default_value	= false,
}, WITH_DEP_VALUES(&turbo_mode, true));

#define RATIO_PER_COUNT(_prefix, _label, _dep, _n, ...)				\
static const struct sm_object _prefix##_n = SM_DECLARE_NUMBER({			\
	.opt_name	= #_prefix #_n,						\
	.ui_name	= _label " ratio, " #_n " active",			\
	.default_value	= 0,							\
	.min		= 0,							\
	.max		= 60,							\
	.step		= 1,							\
	.display_flags	= 0,							\
}, WITH_DEP_VALUES(&_dep, true), ##__VA_ARGS__)

RATIO_PER_COUNT(pcore_ratio, "P-core", pcore_ratio_per_count, 1);
RATIO_PER_COUNT(pcore_ratio, "P-core", pcore_ratio_per_count, 2);
RATIO_PER_COUNT(pcore_ratio, "P-core", pcore_ratio_per_count, 3);
RATIO_PER_COUNT(pcore_ratio, "P-core", pcore_ratio_per_count, 4);
RATIO_PER_COUNT(pcore_ratio, "P-core", pcore_ratio_per_count, 5);
RATIO_PER_COUNT(pcore_ratio, "P-core", pcore_ratio_per_count, 6);
RATIO_PER_COUNT(pcore_ratio, "P-core", pcore_ratio_per_count, 7);
RATIO_PER_COUNT(pcore_ratio, "P-core", pcore_ratio_per_count, 8);

/*
 * Hide the E-core options on a CPU without E-cores. One with all of them turned off
 * may look the same, so keep showing them while any is in use.
 */
static void update_ecore_option(struct sm_object *new)
{
	if (!cpu_is_hybrid_supported() &&
	    get_uint_option("active_ecores", ACTIVE_CORES_ALL) == ACTIVE_CORES_ALL &&
	    get_uint_option("cpu_max_ecore_ratio", 0) == 0 &&
	    !get_uint_option("ecore_ratio_per_count", 0)) {
		if (new->kind == SM_OBJ_ENUM)
			new->sm_enum.flags |= CFR_OPTFLAG_SUPPRESS;
		else
			new->sm_number.flags |= CFR_OPTFLAG_SUPPRESS;
	}
}

static const struct sm_object cpu_max_ecore_ratio = SM_DECLARE_NUMBER({
	.opt_name	= "cpu_max_ecore_ratio",
	.ui_name	= "Maximum E-core ratio",
	.ui_helptext	= "In steps of 100 MHz, can only be lowered. 0: CPU default.",
	.default_value	= 0,
	.min		= 0,
	.max		= 60,
	.step		= 1,
	.display_flags	= 0,
}, WITH_DEP_VALUES(&turbo_mode, true), WITH_CALLBACK(update_ecore_option));

static const struct sm_object ecore_ratio_per_count = SM_DECLARE_BOOL({
	.opt_name	= "ecore_ratio_per_count",
	.ui_name	= "E-core ratio by active cores",
	.ui_helptext	= "Separate limit for each number of active E-cores.",
	.default_value	= false,
}, WITH_DEP_VALUES(&turbo_mode, true), WITH_CALLBACK(update_ecore_option));

RATIO_PER_COUNT(ecore_ratio, "E-core", ecore_ratio_per_count, 1, WITH_CALLBACK(update_ecore_option));
RATIO_PER_COUNT(ecore_ratio, "E-core", ecore_ratio_per_count, 2, WITH_CALLBACK(update_ecore_option));
RATIO_PER_COUNT(ecore_ratio, "E-core", ecore_ratio_per_count, 3, WITH_CALLBACK(update_ecore_option));
RATIO_PER_COUNT(ecore_ratio, "E-core", ecore_ratio_per_count, 4, WITH_CALLBACK(update_ecore_option));
RATIO_PER_COUNT(ecore_ratio, "E-core", ecore_ratio_per_count, 5, WITH_CALLBACK(update_ecore_option));
RATIO_PER_COUNT(ecore_ratio, "E-core", ecore_ratio_per_count, 6, WITH_CALLBACK(update_ecore_option));
RATIO_PER_COUNT(ecore_ratio, "E-core", ecore_ratio_per_count, 7, WITH_CALLBACK(update_ecore_option));
RATIO_PER_COUNT(ecore_ratio, "E-core", ecore_ratio_per_count, 8, WITH_CALLBACK(update_ecore_option));

/* Values are FSP-M ActiveCoreCount and ActiveSmallCoreCount. */
static const struct sm_object active_pcores = SM_DECLARE_ENUM({
	.opt_name	= "active_pcores",
	.ui_name	= "Active performance cores",
	.ui_helptext	= "If the board stops booting, clear CMOS.",
	.default_value	= ACTIVE_CORES_ALL,
	.values		= (const struct sm_enum_value[]) {
				{ "All",	ACTIVE_CORES_ALL },
				{ "1",		1 },
				{ "2",		2 },
				{ "3",		3 },
				{ "4",		4 },
				{ "5",		5 },
				{ "6",		6 },
				{ "7",		7 },
				SM_ENUM_VALUE_END },
});

static const struct sm_object active_ecores = SM_DECLARE_ENUM({
	.opt_name	= "active_ecores",
	.ui_name	= "Active efficient cores",
	.ui_helptext	= "If the board stops booting, clear CMOS.",
	.default_value	= ACTIVE_CORES_ALL,
	.values		= (const struct sm_enum_value[]) {
				{ "All",	ACTIVE_CORES_ALL },
				{ "None",	0 },
				{ "4",		4 },
				{ "8",		8 },
				{ "12",		12 },
				SM_ENUM_VALUE_END },
}, WITH_CALLBACK(update_ecore_option));

static const struct sm_object cpu_temp_limit = SM_DECLARE_NUMBER({
	.opt_name	= "cpu_temp_limit",
	.ui_name	= "CPU temperature limit (C)",
	.ui_helptext	= "Temperature where throttling starts. 100: the CPU's own limit.",
	.default_value	= 100,
	.min		= 60,
	.max		= 100,
	.step		= 1,
	.display_flags	= 0,
});

/* Values are FSP-S PkgCStateLimit; coreboot's SoC code alone would pick C8 */
static const struct sm_object pkg_cstate_limit = SM_DECLARE_ENUM({
	.opt_name	= "pkg_cstate_limit",
	.ui_name	= "Package C-state limit",
	.ui_helptext	= "Deepest package sleep state. Intel default: C10.",
	.default_value	= LIMIT_C10,
	.values		= (const struct sm_enum_value[]) {
				{ "C1",		LIMIT_C0_C1	},
				{ "C3",		LIMIT_C3	},
				{ "C6",		LIMIT_C6	},
				{ "C8",		LIMIT_C8	},
				{ "C10",	LIMIT_C10	},
				SM_ENUM_VALUE_END		},
});

static const struct sm_object energy_efficient_turbo = SM_DECLARE_BOOL({
	.opt_name	= "energy_efficient_turbo",
	.ui_name	= "Energy Efficient Turbo",
	.ui_helptext	= "Holds back turbo when it gains little. Intel default: off.",
	.default_value	= CONFIG(BOARD_ASUS_LGA1700_EE_TURBO_DEFAULT_ON),
});

static struct sm_obj_form cpu = {
	.ui_name = "CPU",
	.obj_list = (const struct sm_object *[]) {
		&active_pcores,
		&active_ecores,
		&hyper_threading,
		&turbo_mode,
		&energy_efficient_turbo,
		&cpu_max_ratio,
		&pcore_ratio_per_count,
		&pcore_ratio1, &pcore_ratio2, &pcore_ratio3, &pcore_ratio4,
		&pcore_ratio5, &pcore_ratio6, &pcore_ratio7, &pcore_ratio8,
		&cpu_max_ecore_ratio,
		&ecore_ratio_per_count,
		&ecore_ratio1, &ecore_ratio2, &ecore_ratio3, &ecore_ratio4,
		&ecore_ratio5, &ecore_ratio6, &ecore_ratio7, &ecore_ratio8,
		&tdp_pl1_override,
		&tdp_pl2_override,
		&pkg_power_limit_lock,
		&cpu_temp_limit,
		&pkg_cstate_limit,
		&vtd,
		NULL
	},
};

static const struct sm_object tpm_device = SM_DECLARE_ENUM({
	.opt_name	= "tpm_device",
	.ui_name	= "TPM device",
	.ui_helptext	= "The header needs a TPM module and turns PTT off. Keys sealed to one"
			  " TPM are not available on the other.",
	.default_value	= 0,
	.values		= (const struct sm_enum_value[]) {
				{ "Firmware TPM (Intel PTT)",	0 },
				{ "SPI TPM header",		1 },
				SM_ENUM_VALUE_END		},
});

static struct sm_obj_form security = {
	.ui_name = "Security",
	.obj_list = (const struct sm_object *[]) {
		&bios_lock,
		&me_state,
		&me_state_counter,
		&tpm_device,
		NULL
	},
};

static struct sm_obj_form memory = {
	.ui_name = "Memory",
	.obj_list = (const struct sm_object *[]) {
#if CONFIG(BOARD_ASUS_LGA1700_XMP)
		&memory_profile,
		&memory_speed,
#endif
#if CONFIG(BOARD_ASUS_LGA1700_DDR5_XMP)
		&xmp_exact_timings,
		&memctrl_voltage,
#endif
#if CONFIG(BOARD_ASUS_LGA1700_DDR4_XMP)
		&xmp_gear,
		&dram_voltage,
#endif
#if CONFIG(BOARD_ASUS_LGA1700_XMP)
		&sa_voltage,
#endif
		&sagv,
		NULL
	},
};

#if CONFIG(BOARD_ASUS_LGA1700_ERP)
/* Applied by smihandler.c when powering off */
static const struct sm_object erp_ready = SM_DECLARE_ENUM({
	.opt_name	= "erp_ready",
	.ui_name	= "ErP Ready",
	.ui_helptext	= "Cuts standby power when off. Only the power button turns the board on.",
	.default_value	= ERP_S4_S5,
	.values		= (const struct sm_enum_value[]) {
				{ "Disabled",			ERP_DISABLED	},
				{ "Power off and hibernate",	ERP_S4_S5	},
				{ "Power off only",		ERP_S5		},
				SM_ENUM_VALUE_END		},
});

/* The wake options need standby power, so ErP must be off */
#define WAKE_ERP_HELP	" Needs ErP Ready disabled."
#define WAKE_ERP_DEP	, WITH_DEP_VALUES(&erp_ready, ERP_DISABLED)
#else
#define WAKE_ERP_HELP	""
#define WAKE_ERP_DEP
#endif

/* Applied by smihandler.c when powering off */
static const struct sm_object wake_on_lan = SM_DECLARE_BOOL({
	.opt_name	= "wake_on_lan",
	.ui_name	= "Wake on LAN / PCIe",
	.ui_helptext	= "Also needs to be enabled in the OS." WAKE_ERP_HELP,
	.default_value	= false,
} WAKE_ERP_DEP);

static const struct sm_object wake_timer = SM_DECLARE_BOOL({
	.opt_name	= "wake_timer",
	.ui_name	= "Turn on daily",
	.ui_helptext	= "A wake time set by the OS takes priority." WAKE_ERP_HELP,
	.default_value	= false,
} WAKE_ERP_DEP);

static const struct sm_object wake_hour = SM_DECLARE_NUMBER({
	.opt_name	= "wake_hour",
	.ui_name	= "Turn on at: hour",
	.ui_helptext	= "Hardware clock: usually UTC with Linux, local time with Windows.",
	.default_value	= 8,
	.min		= 0,
	.max		= 23,
	.step		= 1,
	.display_flags	= 0,
}, WITH_DEP_VALUES(&wake_timer, true));

static const struct sm_object wake_minute = SM_DECLARE_NUMBER({
	.opt_name	= "wake_minute",
	.ui_name	= "Turn on at: minute",
	.default_value	= 0,
	.min		= 0,
	.max		= 59,
	.step		= 1,
	.display_flags	= 0,
}, WITH_DEP_VALUES(&wake_timer, true));

static struct sm_obj_form power = {
	.ui_name = "Power",
	.obj_list = (const struct sm_object *[]) {
		&power_on_after_fail,
#if CONFIG(BOARD_ASUS_LGA1700_ERP)
		&erp_ready,
#endif
		&wake_on_lan,
		&wake_timer,
		&wake_hour,
		&wake_minute,
		NULL
	},
};

static const struct sm_object cpu_fan_profile = SM_DECLARE_ENUM({
	.opt_name	= "cpu_fan_profile",
	.ui_name	= "CPU fan profile",
	.ui_helptext	= "For the " BOARD_CPU_FAN_HEADERS ", by CPU temperature.",
	.default_value	= FAN_PROFILE_NORMAL,
	.values		= (const struct sm_enum_value[]) {
				{ "Quiet",	FAN_PROFILE_QUIET	},
				{ "Normal",	FAN_PROFILE_NORMAL	},
				{ "Full speed",	FAN_PROFILE_FULL	},
				{ "Manual",	FAN_PROFILE_MANUAL	},
				SM_ENUM_VALUE_END			},
});

#define CHASSIS_FAN_PROFILE(_fan, _label, _header, ...)				\
static const struct sm_object _fan##_profile = SM_DECLARE_ENUM({		\
	.opt_name	= #_fan "_profile",					\
	.ui_name	= _label " profile",					\
	.ui_helptext	= "For the " _header " header, by CPU temperature.",	\
	.default_value	= FAN_PROFILE_NORMAL,					\
	.values		= (const struct sm_enum_value[]) {			\
				{ "Quiet",	FAN_PROFILE_QUIET	},	\
				{ "Normal",	FAN_PROFILE_NORMAL	},	\
				{ "Full speed",	FAN_PROFILE_FULL	},	\
				{ "Manual",	FAN_PROFILE_MANUAL	},	\
				SM_ENUM_VALUE_END			},	\
});

CHASSIS_FANS(CHASSIS_FAN_PROFILE)

/* Trip points of the manual profiles, shown only while Manual is selected */
#define FAN_POINT(_point, _def_temp, _def_duty, _fan, _label)			\
static const struct sm_object _fan##_temp##_point = SM_DECLARE_NUMBER({		\
	.opt_name	= #_fan "_temp" #_point,				\
	.ui_name	= _label " point " #_point " temperature (C)",		\
	.default_value	= (_def_temp),						\
	.min		= 0,							\
	.max		= 100,							\
	.step		= 1,							\
	.display_flags	= 0,							\
}, WITH_DEP_VALUES(&_fan##_profile, FAN_PROFILE_MANUAL));			\
static const struct sm_object _fan##_duty##_point = SM_DECLARE_NUMBER({		\
	.opt_name	= #_fan "_duty" #_point,				\
	.ui_name	= _label " point " #_point " speed (%)",		\
	.default_value	= (_def_duty),						\
	.min		= 0,							\
	.max		= 100,							\
	.step		= 1,							\
	.display_flags	= 0,							\
}, WITH_DEP_VALUES(&_fan##_profile, FAN_PROFILE_MANUAL));

#define CHASSIS_FAN_POINT_OPTIONS(_fan, _label, ...)	\
	CHASSIS_FAN_POINTS(FAN_POINT, _fan, _label)

CPU_FAN_POINTS(FAN_POINT, cpu_fan, "CPU fan")
CHASSIS_FANS(CHASSIS_FAN_POINT_OPTIONS)

static const struct sm_object pump_speed = SM_DECLARE_ENUM({
	.opt_name	= "pump_speed",
	.ui_name	= "AIO pump speed",
	.ui_helptext	= "Like CPU fan can slow down or stop the pump.",
	.default_value	= PUMP_SPEED_DEFAULT,
	.values		= (const struct sm_enum_value[]) {
				{ "100%",	100	},
				{ "90%",	90	},
				{ "80%",	80	},
				{ "70%",	70	},
				{ "60%",	PUMP_SPEED_MIN	},
				{ "Like CPU fan", PUMP_SPEED_LIKE_CPU_FAN },
				SM_ENUM_VALUE_END		},
});

#define FAN_TYPE_HELP	"3-pin fans run at full speed with PWM."

/* Where the header can detect the fan, that is untested: PWM stays the default */
static const struct sm_object cpu_fan_type = SM_DECLARE_ENUM({
	.opt_name	= "cpu_fan_type",
	.ui_name	= "CPU fan type",
	.ui_helptext	= FAN_TYPE_HELP,
	.default_value	= FAN_TYPE_PWM,
	.values		= (const struct sm_enum_value[]) {
#if BOARD_CPU_FAN_CAN_DETECT
				{ "Auto detect",	FAN_TYPE_AUTO	},
#endif
				{ "4-pin (PWM)",	FAN_TYPE_PWM	},
				{ "3-pin (DC)",		FAN_TYPE_DC	},
				SM_ENUM_VALUE_END			},
});

#define CHASSIS_FAN_TYPE(_fan, _label, ...)					\
static const struct sm_object _fan##_type = SM_DECLARE_ENUM({			\
	.opt_name	= #_fan "_type",					\
	.ui_name	= _label " type",					\
	.ui_helptext	= FAN_TYPE_HELP,					\
	.default_value	= FAN_TYPE_AUTO,					\
	.values		= (const struct sm_enum_value[]) {			\
				{ "Auto detect",	FAN_TYPE_AUTO	},	\
				{ "4-pin (PWM)",	FAN_TYPE_PWM	},	\
				{ "3-pin (DC)",		FAN_TYPE_DC	},	\
				SM_ENUM_VALUE_END			},	\
});

CHASSIS_FANS(CHASSIS_FAN_TYPE)

static const struct sm_object pump_fan_type = SM_DECLARE_ENUM({
	.opt_name	= "pump_fan_type",
	.ui_name	= "AIO pump type",
	.ui_helptext	= FAN_TYPE_HELP,
	.default_value	= FAN_TYPE_AUTO,
	.values		= (const struct sm_enum_value[]) {
				{ "Auto detect",	FAN_TYPE_AUTO	},
				{ "4-pin (PWM)",	FAN_TYPE_PWM	},
				{ "3-pin (DC)",		FAN_TYPE_DC	},
				SM_ENUM_VALUE_END			},
});

#define FAN_OBJECTS(_fan, ...)				\
		&_fan##_type, &_fan##_profile,		\
		&_fan##_temp1, &_fan##_duty1,		\
		&_fan##_temp2, &_fan##_duty2,		\
		&_fan##_temp3, &_fan##_duty3,		\
		&_fan##_temp4, &_fan##_duty4,

static const struct sm_object fan_curve_rules = SM_DECLARE_COMMENT({
	.ui_name	= "Manual: temperatures must rise and speeds must not fall, else Normal is"
			  " used. 100% from 95 C.",
});

static struct sm_obj_form fan_control = {
	.ui_name = "Fans",
	.obj_list = (const struct sm_object *[]) {
		&fan_curve_rules,
		FAN_OBJECTS(cpu_fan)
		CHASSIS_FANS(FAN_OBJECTS)
		&pump_fan_type,
		&pump_speed,
		NULL
	},
};

#if CONFIG(BOARD_ASUS_LGA1700_VOLTAGE_OPTIONS)
/* The variant's board.h lists the voltages, see voltage.h. Applied by voltage.c. */
#define VOLTAGE_NUMBER(_name, _label, _chip, _reg, _def, _min, _max, _step)	\
static const struct sm_object _name = SM_DECLARE_NUMBER({			\
	.opt_name	= #_name,						\
	.ui_name	= _label " Voltage (mV)",				\
	.ui_helptext	= #_min " to " #_max " in steps of " #_step ". 0: default, " #_def ".", \
	.default_value	= 0,							\
	.min		= 0,							\
	.max		= _max,							\
	.step		= _step,						\
	.display_flags	= 0,							\
});
VOLTAGE_RAILS(VOLTAGE_NUMBER)

#define VOLTAGE_ENUM(_name, _label, ...)					\
static const struct sm_object _name = SM_DECLARE_ENUM({				\
	.opt_name	= #_name,						\
	.ui_name	= _label,						\
	.default_value	= 0,							\
	.values		= (const struct sm_enum_value[]) {			\
				__VA_ARGS__,					\
				SM_ENUM_VALUE_END	},			\
});
#ifdef VOLTAGE_PIN_OPTIONS
VOLTAGE_PIN_OPTIONS(VOLTAGE_ENUM)
#endif

static const struct sm_object voltage_warning = SM_DECLARE_COMMENT({
	.ui_name	= "Too high can damage the hardware. If the board stops booting, clear CMOS.",
});

#define VOLTAGE_POINTER(_name, ...)	&_name,

static struct sm_obj_form voltages = {
	.ui_name = "Voltages",
	.obj_list = (const struct sm_object *[]) {
		&voltage_warning,
		VOLTAGE_RAILS(VOLTAGE_POINTER)
#ifdef VOLTAGE_PIN_OPTIONS
		VOLTAGE_PIN_OPTIONS(VOLTAGE_POINTER)
#endif
		NULL
	},
};

#endif /* BOARD_ASUS_LGA1700_VOLTAGE_OPTIONS */

/*
 * The devices that can be turned off, from the variant's board.h. Audio is applied by
 * romstage_fsp_params.c, SATA by mainboard.c, the others by the variant.
 */
#define ONBOARD_DEVICE(_name, _label, _help)			\
static const struct sm_object _name = SM_DECLARE_BOOL({		\
	.opt_name	= #_name,				\
	.ui_name	= _label,				\
	.ui_helptext	= _help,				\
	.default_value	= true,					\
});
#define OBJECT_POINTER(_name, ...)	&_name,

ONBOARD_DEVICES(ONBOARD_DEVICE)

/* Applied by the variant */
static const struct sm_object sata_hot_plug = SM_DECLARE_BOOL({
	.opt_name	= "sata_hot_plug",
	.ui_name	= "SATA hot plug",
	.ui_helptext	= "For " BOARD_SATA_DRIVES ". Can cost some power saving.",
	.default_value	= false,
});

/*
 * Read by the SoC code. Its own objects do not warn about the black screen, and
 * default to 60 MB; romstage_fsp_params.c applies the default of this board.
 */
static const struct sm_object cpu_graphics = SM_DECLARE_BOOL({
	.opt_name	= "igd_enabled",
	.ui_name	= "CPU graphics",
	.ui_helptext	= "Off needs a graphics card: the board's display outputs stop working."
			  " Clear CMOS to turn it back on.",
	.default_value	= true,
});

static const struct sm_object cpu_graphics_memory = SM_DECLARE_ENUM({
	.opt_name	= "igd_dvmt_prealloc",
	.ui_name	= "CPU graphics reserved memory",
	.ui_helptext	= "Set aside at boot; the driver takes more when needed.",
	.default_value	= IGD_SM_64MB,
	.values		= (const struct sm_enum_value[]) {
				{ "32 MB",	IGD_SM_32MB	},
				{ "64 MB",	IGD_SM_64MB	},
				{ "96 MB",	IGD_SM_96MB	},
				{ "128 MB",	IGD_SM_128MB	},
				{ "160 MB",	IGD_SM_160MB	},
				SM_ENUM_VALUE_END		},
}, WITH_DEP_VALUES(&cpu_graphics, true));

/* Values are FSP-M PrimaryDisplay; mainboard.c does the coreboot part. */
static const struct sm_object primary_display = SM_DECLARE_ENUM({
	.opt_name	= "primary_display",
	.ui_name	= "Primary display",
	.ui_helptext	= "Auto prefers a graphics card.",
	.default_value	= PRIMARY_DISPLAY_AUTO,
	.values		= (const struct sm_enum_value[]) {
				{ "Auto",		PRIMARY_DISPLAY_AUTO	},
				{ "CPU graphics",	PRIMARY_DISPLAY_CPU	},
				SM_ENUM_VALUE_END				},
}, WITH_DEP_VALUES(&cpu_graphics, true));

static struct sm_obj_form onboard_devices = {
	.ui_name = "Onboard Devices",
	.obj_list = (const struct sm_object *[]) {
		&cpu_graphics,
		&cpu_graphics_memory,
		&primary_display,
		ONBOARD_DEVICES(OBJECT_POINTER)
		&sata_hot_plug,
		NULL
	},
};

/* Applied by mainboard.c */
static const struct sm_object resizable_bar = SM_DECLARE_BOOL({
	.opt_name	= "resizable_bar",
	.ui_name	= "Resizable BAR",
	.ui_helptext	= "Off: the card starts with its own default, usually 256 MB.",
	.default_value	= true,
});

#define PCIE_SPEED_VALUES				\
	(const struct sm_enum_value[]) {		\
		{ "Auto",	SPEED_AUTO },		\
		{ "Gen1",	SPEED_GEN1 },		\
		{ "Gen2",	SPEED_GEN2 },		\
		{ "Gen3",	SPEED_GEN3 },		\
		{ "Gen4",	SPEED_GEN4 },		\
		SM_ENUM_VALUE_END			\
	}

/* Read by romstage_fsp_params.c, the one of the chipset slots through mainboard.c */
static const struct sm_object pcie_x16_speed = SM_DECLARE_ENUM({
	.opt_name	= "pcie_x16_speed",
	.ui_name	= BOARD_X16_SLOT " slot speed",
	.ui_helptext	= "Lower it for riser cables or cards that are not detected.",
	.default_value	= SPEED_AUTO,
	.values		= PCIE_SPEED_VALUES,
});

/* The M.2 slot on the CPU's Gen4 root port (00:06.0) */
#ifndef BOARD_CPU_M2_SLOT
#define BOARD_CPU_M2_SLOT	"M.2_1"
#endif
static const struct sm_object pcie_m2_1_speed = SM_DECLARE_ENUM({
	.opt_name	= "pcie_m2_1_speed",
	.ui_name	= BOARD_CPU_M2_SLOT " slot speed",
	.default_value	= SPEED_AUTO,
	.values		= PCIE_SPEED_VALUES,
});

/* The M.2 slot on the CPU's second Gen5 root port (00:01.1), on boards that have one */
#ifdef BOARD_CPU_M2_GEN5_SLOT
#define BOARD_CPU_SLOTS	BOARD_X16_SLOT ", " BOARD_CPU_M2_GEN5_SLOT " and " BOARD_CPU_M2_SLOT
static const struct sm_object pcie_m2_gen5_speed = SM_DECLARE_ENUM({
	.opt_name	= "pcie_m2_gen5_speed",
	.ui_name	= BOARD_CPU_M2_GEN5_SLOT " slot speed",
	.ui_helptext	= "While it is connected to the CPU.",
	.default_value	= SPEED_AUTO,
	.values		= PCIE_SPEED_VALUES,
});
#else
#define BOARD_CPU_SLOTS	BOARD_X16_SLOT " and " BOARD_CPU_M2_SLOT
#endif

static const struct sm_object pcie_pch_speed = SM_DECLARE_ENUM({
	.opt_name	= "pcie_pch_speed",
	.ui_name	= "Chipset slots speed",
	.ui_helptext	= "For the " BOARD_PCH_SPEED_HELP,
	.default_value	= SPEED_AUTO,
	.values		= PCIE_SPEED_VALUES,
});

/* Read by the SoC code, and by mainboard.c when disabled */
static const struct sm_object pcie_aspm_cpu = SM_DECLARE_ENUM({
	.opt_name	= "pciexp_aspm_cpu",
	.ui_name	= "CPU slots power saving (ASPM)",
	.ui_helptext	= "For " BOARD_CPU_SLOTS ". Disable it if a card drops out.",
	.default_value	= ASPM_L0S_L1,
	.values		= (const struct sm_enum_value[]) {
				{ "Enabled",	ASPM_L0S_L1	},
				{ "Disabled",	ASPM_DISABLE	},
				SM_ENUM_VALUE_END		},
});

static const struct sm_object pcie_aspm_pch = SM_DECLARE_ENUM({
	.opt_name	= "pciexp_aspm",
	.ui_name	= "Chipset devices power saving (ASPM)",
	.ui_helptext	= "For the " BOARD_PCH_ASPM_HELP,
	.default_value	= ASPM_AUTO,
	.values		= (const struct sm_enum_value[]) {
				{ "Enabled",	ASPM_AUTO	},
				{ "Disabled",	ASPM_DISABLE	},
				SM_ENUM_VALUE_END		},
});

/* Clock PM and L1 substates of single devices, applied by pcie_pm.c */
#if CONFIG(BOARD_ASUS_LGA1700_PCIE_PM)
#define PCIE_PM_HELP	" L1.1 and L1.2. Turn it off if the device fails or is missing."
#define PCIE_PM_DEVICE(_name, _label, _help, ...)		\
static const struct sm_object _name = SM_DECLARE_BOOL({		\
	.opt_name	= #_name,				\
	.ui_name	= _label " deep power saving",		\
	.ui_helptext	= _help PCIE_PM_HELP,			\
	.default_value	= BOARD_PCIE_PM_DEFAULT,		\
});

PCIE_PM_DEVICES(PCIE_PM_DEVICE)

#define PCIE_PM_CPU_HELP(_part)	"CPU slot." PCIE_PM_HELP \
	" If the board does not start, remove the " _part " and turn this off."

static const struct sm_object pcie_pm_m2_1 = SM_DECLARE_BOOL({
	.opt_name	= M2_1_PM_OPTION,
	.ui_name	= "M.2_1 deep power saving",
	.ui_helptext	= PCIE_PM_CPU_HELP("drive"),
	.default_value	= BOARD_PCIE_PM_DEFAULT,
});

static const struct sm_object pcie_pm_x16 = SM_DECLARE_BOOL({
	.opt_name	= X16_PM_OPTION,
	.ui_name	= BOARD_X16_SLOT " deep power saving",
	.ui_helptext	= PCIE_PM_CPU_HELP("card"),
	.default_value	= X16_PM_DEFAULT,
});
#endif

static struct sm_obj_form pci_express = {
	.ui_name = "PCI Express",
	.obj_list = (const struct sm_object *[]) {
		&resizable_bar,
		&pcie_x16_speed,
#ifdef BOARD_CPU_M2_GEN5_SLOT
		&pcie_m2_gen5_speed,
#endif
		&pcie_m2_1_speed,
		&pcie_pch_speed,
		&pcie_aspm_cpu,
		&pcie_aspm_pch,
#if CONFIG(BOARD_ASUS_LGA1700_PCIE_PM)
		&pcie_pm_x16,
		&pcie_pm_m2_1,
		PCIE_PM_DEVICES(OBJECT_POINTER)
#endif
		NULL
	},
};

static struct sm_obj_form *sm_root[] = {
	&cpu,
	&memory,
#if CONFIG(BOARD_ASUS_LGA1700_VOLTAGE_OPTIONS)
	&voltages,
#endif
	&fan_control,
	&onboard_devices,
	&pci_express,
	&power,
	&security,
	NULL
};

/* mainboard.c applies the same default when the option was never saved. */
static const struct cfr_default_override mb_cfr_overrides[] = {
	CFR_OVERRIDE_BOOL("pkg_power_limit_lock", true),
	CFR_OVERRIDE_END
};

void mb_cfr_setup_menu(struct lb_cfr *cfr_root)
{
	cfr_register_overrides(mb_cfr_overrides);
	cfr_write_setup_menu(cfr_root, sm_root);
}
