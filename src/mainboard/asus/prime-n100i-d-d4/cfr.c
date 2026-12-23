/* SPDX-License-Identifier: GPL-2.0-only */

#include <boot/coreboot_tables.h>
#include <cf9_reset.h>
#include <console/console.h>
#include <drivers/option/cfr_frontend.h>
#include <intelblocks/cfr.h>
#include <intelblocks/pcie_rp.h>
#include <soc/cfr.h>
#include <string.h>

#include "options.h"

/*
 * Read by soc/intel/common/block/power_limit. The defaults are those of the vendor
 * firmware.
 */
static const struct sm_object tdp_pl1_override = SM_DECLARE_NUMBER({
	.opt_name	= "tdp_pl1_override",
	.ui_name	= "CPU Power Limit 1 (W)",
	.ui_helptext	= "Long-duration package power limit in watts. Default 6 W, the TDP of"
			  " the N100. The board is fanless: higher values need airflow.",
	.default_value	= 6,
	.min		= 3,
	.max		= 25,
	.step		= 1,
	.display_flags	= 0,
});

static const struct sm_object tdp_pl2_override = SM_DECLARE_NUMBER({
	.opt_name	= "tdp_pl2_override",
	.ui_name	= "CPU Power Limit 2 (W)",
	.ui_helptext	= "Short-duration package power limit in watts. Default 25 W. Lower"
			  " values keep the board cooler in short bursts of load. It is never"
			  " set below Power Limit 1.",
	.default_value	= 25,
	.min		= 3,
	.max		= 25,
	.step		= 1,
	.display_flags	= 0,
});

static const struct sm_object turbo_mode = SM_DECLARE_BOOL({
	.opt_name	= "turbo_mode",
	.ui_name	= "Turbo Boost",
	.ui_helptext	= "Let the CPU run above its base frequency. Turning it off lowers"
			  " heat, but also performance.",
	.default_value	= true,
});

static const struct sm_object cpu_temp_limit = SM_DECLARE_NUMBER({
	.opt_name	= "cpu_temp_limit",
	.ui_name	= "CPU temperature limit (C)",
	.ui_helptext	= "Temperature at which the CPU starts to slow itself down. 105 is"
			  " the normal limit of the N100.",
	.default_value	= CPU_TJMAX,
	.min		= 60,
	.max		= CPU_TJMAX,
	.step		= 1,
	.display_flags	= 0,
});

static struct sm_obj_form cpu = {
	.ui_name = "CPU",
	.obj_list = (const struct sm_object *[]) {
		&turbo_mode,
		&tdp_pl1_override,
		&tdp_pl2_override,
		&pkg_power_limit_lock,
		&cpu_temp_limit,
		&vtd,
		NULL
	},
};

/* Values are FSP-M SpdProfileSelected */
static const struct sm_object memory_profile = SM_DECLARE_ENUM({
	.opt_name	= "memory_profile",
	.ui_name	= "Memory profile",
	.ui_helptext	= "XMP uses the faster timings of the module, at the voltage they need."
			  " It has no effect on modules without XMP. The memory controller of"
			  " the N100 is made for up to 3200 MT/s. If the computer hangs with the"
			  " power LED blinking, turn it off and on with the power button. It then"
			  " ignores the options of this menu that change memory training, until"
			  " you change one of them or start once with the defaults.",
	.default_value	= 0,
	.values		= (const struct sm_enum_value[]) {
				{ "Default (JEDEC)",	0 },
				{ "XMP profile 1",	2 },
				{ "XMP profile 2",	3 },
				SM_ENUM_VALUE_END	},
});

/* Values are FSP-M DdrFreqLimit */
static const struct sm_object memory_speed = SM_DECLARE_ENUM({
	.opt_name	= "memory_speed",
	.ui_name	= "Maximum memory speed (MT/s)",
	.ui_helptext	= "Auto uses the highest speed the module and the CPU support.",
	.default_value	= 0,
	.values		= (const struct sm_enum_value[]) {
				{ "Auto",	0	},
				{ "2133",	2133	},
				{ "2400",	2400	},
				{ "2667",	2667	},
				{ "2933",	2933	},
				SM_ENUM_VALUE_END	},
});

/* The board has no other steps, see romstage_fsp_params.c */
static const struct sm_object dram_voltage = SM_DECLARE_ENUM({
	.opt_name	= "dram_voltage",
	.ui_name	= "Memory voltage",
	.ui_helptext	= "Auto is 1.20 V, or what the XMP profile asks for. Higher voltages can"
			  " damage modules that are not made for them.",
	.default_value	= 0,
	.values		= (const struct sm_enum_value[]) {
				{ "Auto",	0	},
				{ "1.20 V",	1200	},
				{ "1.25 V",	1250	},
				{ "1.35 V",	1350	},
				{ "1.40 V",	1400	},
				SM_ENUM_VALUE_END	},
});

static const struct sm_object sagv = SM_DECLARE_BOOL({
	.opt_name	= "sagv",
	.ui_name	= "Memory speed switching (SAGV)",
	.ui_helptext	= "Trains the memory at several speeds, so that it can run slower when"
			  " idle to save power. The next boot takes longer. The vendor firmware"
			  " leaves this off and always uses the highest speed.",
	.default_value	= true,
});

static const struct sm_object ibecc_enable = SM_DECLARE_BOOL({
	.opt_name	= "ibecc_enable",
	.ui_name	= "In-band ECC",
	.ui_helptext	= "Detects and corrects memory errors with normal modules. Uses a small"
			  " part of the memory for this and makes it slower.",
	.default_value	= false,
});

static struct sm_obj_form memory = {
	.ui_name = "Memory",
	.obj_list = (const struct sm_object *[]) {
		&memory_profile,
		&memory_speed,
		&dram_voltage,
		&sagv,
		&ibecc_enable,
		NULL
	},
};

static const struct sm_object fan_profile = SM_DECLARE_ENUM({
	.opt_name	= "fan_profile",
	.ui_name	= "Fan profile",
	.ui_helptext	= "Fan speed based on the CPU temperature. Normal is the curve of the"
			  " vendor firmware, Quiet speeds up later.",
	.default_value	= FAN_PROFILE_NORMAL,
	.values		= (const struct sm_enum_value[]) {
				{ "Quiet",	FAN_PROFILE_QUIET	},
				{ "Normal",	FAN_PROFILE_NORMAL	},
				{ "Full speed",	FAN_PROFILE_FULL	},
				SM_ENUM_VALUE_END			},
});

static const struct sm_object fan_type = SM_DECLARE_ENUM({
	.opt_name	= "fan_type",
	.ui_name	= "Fan type",
	.ui_helptext	= "How the speed of the fan is controlled. A 3-pin fan always runs at"
			  " full speed on the PWM setting.",
	.default_value	= FAN_TYPE_AUTO,
	.values		= (const struct sm_enum_value[]) {
				{ "Auto detect",	FAN_TYPE_AUTO	},
				{ "4-pin (PWM)",	FAN_TYPE_PWM	},
				{ "3-pin (DC)",		FAN_TYPE_DC	},
				SM_ENUM_VALUE_END			},
});

static struct sm_obj_form fan_control = {
	.ui_name = "Fan",
	.obj_list = (const struct sm_object *[]) {
		&fan_type,
		&fan_profile,
		NULL
	},
};

static const struct sm_object onboard_audio = SM_DECLARE_BOOL({
	.opt_name	= "onboard_audio",
	.ui_name	= "HD Audio",
	.ui_helptext	= "Audio jacks and sound over HDMI and DisplayPort.",
	.default_value	= true,
});

/* The common option defaults to 60 MB; romstage applies the default of this board */
static const struct sm_object graphics_memory = SM_DECLARE_ENUM({
	.opt_name	= "igd_dvmt_prealloc",
	.ui_name	= "Graphics reserved memory",
	.ui_helptext	= "RAM set aside for the graphics at boot. The driver takes more when it"
			  " needs it, so the default is enough for most uses.",
	.default_value	= IGD_SM_64MB,
	.values		= (const struct sm_enum_value[]) {
				{ "32 MB",	IGD_SM_32MB	},
				{ "64 MB",	IGD_SM_64MB	},
				{ "96 MB",	IGD_SM_96MB	},
				{ "128 MB",	IGD_SM_128MB	},
				{ "160 MB",	IGD_SM_160MB	},
				SM_ENUM_VALUE_END		},
});

/* Applied by resizable_bar.c */
static const struct sm_object resizable_bar = SM_DECLARE_BOOL({
	.opt_name	= "resizable_bar",
	.ui_name	= "Resizable BAR",
	.ui_helptext	= "Off: the card starts with its own default, usually 256 MB.",
	.default_value	= true,
});

/* The common option offers L0s too, which the vendor firmware does not use */
static const struct sm_object pcie_aspm = SM_DECLARE_ENUM({
	.opt_name	= "pciexp_aspm",
	.ui_name	= "PCIe power saving (ASPM)",
	.ui_helptext	= "Lets idle PCIe links sleep. L1 is the setting of the vendor firmware."
			  " Disable it if a device misbehaves.",
	.default_value	= ASPM_L1,
	.values		= (const struct sm_enum_value[]) {
				{ "Disabled",	ASPM_DISABLE	},
				{ "L1",		ASPM_L1		},
				SM_ENUM_VALUE_END		},
});

static const struct sm_object onboard_lan = SM_DECLARE_BOOL({
	.opt_name	= "onboard_lan",
	.ui_name	= "Realtek LAN",
	.ui_helptext	= "The onboard network port. When off, the OS does not"
			  " see it.",
	.default_value	= true,
});

static const struct sm_object sata_hot_plug = SM_DECLARE_BOOL({
	.opt_name	= "sata_hot_plug",
	.ui_name	= "SATA hot plug",
	.ui_helptext	= "Allow a drive on the SATA connector to be connected and removed while"
			  " the computer is on. The OS may then save less power.",
	.default_value	= false,
});

static const struct sm_object legacy_io_low_latency = SM_DECLARE_BOOL({
	.opt_name	= "legacy_io_low_latency",
	.ui_name	= "Legacy IO low latency",
	.ui_helptext	= "Faster responses for legacy IO, such as the Super I/O, at the cost of"
			  " power. Off is Intel's default and the vendor firmware's.",
	.default_value	= false,
});

/* Not the common option: that one is on by default */
static const struct sm_object pcie_clk_pm = SM_DECLARE_BOOL({
	.opt_name	= "pciexp_clk_pm",
	.ui_name	= "PCIe clock power management",
	.ui_helptext	= "Lets idle PCIe devices stop their clock. Saves a little power. Needs"
			  " PCIe power saving. Turn it off if a device misbehaves.",
	.default_value	= true,
});

/* Values are FSP-S PcieRpL1Substates */
static const struct sm_object pcie_l1ss = SM_DECLARE_ENUM({
	.opt_name	= "pciexp_l1ss",
	.ui_name	= "PCIe L1 substates",
	.ui_helptext	= "Deeper sleep for idle PCIe links, on top of PCIe power saving. The"
			  " vendor firmware leaves this off. Turn it off if a device misbehaves.",
	.default_value	= 2,
	.values		= (const struct sm_enum_value[]) {
				{ "Disabled",		0 },
				{ "L1.1",		1 },
				{ "L1.1 and L1.2",	2 },
				SM_ENUM_VALUE_END	},
}, WITH_DEP_VALUES(&pcie_clk_pm, true));

static const struct sm_object boot_beep = SM_DECLARE_BOOL({
	.opt_name	= "boot_beep",
	.ui_name	= "Boot beep",
	.ui_helptext	= "One short beep on the speaker header at every start.",
	.default_value	= false,
});

static struct sm_obj_form devices = {
	.ui_name = "Devices",
	.obj_list = (const struct sm_object *[]) {
		&graphics_memory,
		&onboard_audio,
		&onboard_lan,
		&sata_hot_plug,
		&resizable_bar,
		&pcie_aspm,
		&pcie_clk_pm,
		&pcie_l1ss,
		&pciexp_speed,
		&legacy_io_low_latency,
		&boot_beep,
		NULL
	},
};

/* Applied by smihandler.c when powering off */
static const struct sm_object erp_ready = SM_DECLARE_ENUM({
	.opt_name	= "erp_ready",
	.ui_name	= "ErP Ready",
	.ui_helptext	= "Cut most of the standby power when the computer is off. It can then"
			  " only be turned on with the power button: not by the network, USB"
			  " or a timer.",
	.default_value	= ERP_S4_S5,
	.values		= (const struct sm_enum_value[]) {
				{ "Disabled",			ERP_DISABLED	},
				{ "Power off and hibernate",	ERP_S4_S5	},
				{ "Power off only",		ERP_S5		},
				SM_ENUM_VALUE_END		},
});

/* The wake options need standby power, so ErP must be off. Applied by smihandler.c. */
static const struct sm_object wake_on_lan = SM_DECLARE_BOOL({
	.opt_name	= "wake_on_lan",
	.ui_name	= "Wake on LAN / PCIe",
	.ui_helptext	= "Let the network port and PCIe cards turn the computer on. The"
			  " operating system must also enable wake on the device. Needs ErP"
			  " Ready to be disabled.",
	.default_value	= false,
}, WITH_DEP_VALUES(&erp_ready, ERP_DISABLED));

static const struct sm_object wake_timer = SM_DECLARE_BOOL({
	.opt_name	= "wake_timer",
	.ui_name	= "Turn on daily",
	.ui_helptext	= "Turn the computer on every day at the time below, if it is off or"
			  " hibernating. A wake time set by the operating system is used"
			  " instead if there is one. Needs ErP Ready to be disabled.",
	.default_value	= false,
}, WITH_DEP_VALUES(&erp_ready, ERP_DISABLED));

static const struct sm_object wake_hour = SM_DECLARE_NUMBER({
	.opt_name	= "wake_hour",
	.ui_name	= "Turn on at: hour",
	.ui_helptext	= "Uses the hardware clock, which is in UTC with most Linux systems"
			  " and in local time with Windows.",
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
		&erp_ready,
		&wake_on_lan,
		&wake_timer,
		&wake_hour,
		&wake_minute,
		NULL
	},
};

static const struct sm_object tpm_device = SM_DECLARE_ENUM({
	.opt_name	= "tpm_device",
	.ui_name	= "TPM device",
	.ui_helptext	= "Intel PTT is the firmware TPM inside the chipset. Choose the SPI"
			  " TPM header to use a plugged-in TPM module instead; PTT is then"
			  " turned off. PTT needs the Intel Management Engine."
			  " Changing this resets the board once. Keys sealed to"
			  " one TPM are not available on the other.",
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

static struct sm_obj_form *sm_root[] = {
	&cpu,
	&memory,
	&fan_control,
	&devices,
	&power,
	&security,
	NULL
};

/* mainboard.c applies the same default when the option was never saved */
static const struct cfr_default_override mb_cfr_overrides[] = {
	CFR_OVERRIDE_BOOL("pkg_power_limit_lock", true),
	CFR_OVERRIDE_END
};

void mb_cfr_setup_menu(struct lb_cfr *cfr_root)
{
	cfr_register_overrides(mb_cfr_overrides);
	cfr_write_setup_menu(cfr_root, sm_root);
}
