/* SPDX-License-Identifier: GPL-2.0-only */

#include <acpi/acpi.h>
#include <arch/io.h>
#include <baseboard/cpu_options.h>
#include <baseboard/fan_options.h>
#include <baseboard/qled.h>
#include <baseboard/variant.h>
#include <bootstate.h>
#include <cf9_reset.h>
#include <commonlib/helpers.h>
#include <commonlib/region.h>
#include <console/console.h>
#include <cpu/intel/turbo.h>
#include <cpu/x86/msr.h>
#include <delay.h>
#include <device/device.h>
#include <device/pci_def.h>
#include <device/pci_ops.h>
#include <device/pciexp.h>
#include <gpio.h>
#include <intelblocks/aspm.h>
#include <intelblocks/cpulib.h>
#include <intelblocks/cse.h>
#include <intelblocks/msr.h>
#include <intelblocks/pcie_rp.h>
#include <intelblocks/pmclib.h>
#include <intelblocks/systemagent.h>
#include <lib.h>
#include <option.h>
#include <smmstore.h>
#include <soc/pm.h>
#include <soc/pmc.h>
#include <soc/ramstage.h>
#include <soc/systemagent.h>
#include <static.h>
#include <stdlib.h>
#include <string.h>
#include <superio/nuvoton/common/hwm.h>
#include <types.h>
#include <variant/board.h>

void mainboard_fill_fadt(acpi_fadt_t *fadt)
{
	fadt->preferred_pm_profile = PM_DESKTOP;
	fadt->iapc_boot_arch |= ACPI_FADT_LEGACY_DEVICES | ACPI_FADT_8042;
}

void mainboard_silicon_init_params(FSP_S_CONFIG *params)
{
	/*
	 * TPM device, setup option "tpm_device" (cfr.c): 0 = Intel PTT, 1 = module
	 * on the SPI_TPM header. The PCH sends 0xfed40000 to PTT while PTT is on,
	 * otherwise to the SPI TPM. Changing the ME state triggers a global reset;
	 * this runs before FSP-S so HECI is still up (End-of-Post comes later).
	 * With the ME set to disabled ("me_state") it is soft-disabled and can't
	 * take the request, and PTT doesn't run without it, so don't ask.
	 */
	if (cse_is_me_state_requested_enabled())
		cse_enable_ptt(get_uint_option("tpm_device", 0) == 0);

	params->TurboMode = get_uint_option("turbo_mode", 1);
	/* Setup options (cfr.c). Intel's defaults: C10 and off. */
	params->PkgCStateLimit = get_uint_option("pkg_cstate_limit", LIMIT_C10);
	params->EnergyEfficientTurbo = params->TurboMode &&
				       get_uint_option("energy_efficient_turbo",
						CONFIG(BOARD_ASUS_LGA1700_EE_TURBO_DEFAULT_ON));

	/*
	 * Keep FSP in line with coreboot's PCIe power management (Kconfig): no CLKREQ#
	 * based clock PM or L1 substates, as all clocks are free-running. Boards with
	 * known CLKREQ# lines turn them on for single root ports (pcie_pm.c). The SoC code also
	 * turns off CPU PCIe clock and power gating then, unlike the vendor firmware.
	 */
	const uint8_t l1ss = (CONFIG(PCIEXP_L1_SUB_STATE) && CONFIG(PCIEXP_CLK_PM)) ? 2 : 0;

	memset(params->PcieRpEnableCpm, CONFIG(PCIEXP_CLK_PM),
	       sizeof(params->PcieRpEnableCpm));
	memset(params->CpuPcieRpEnableCpm, CONFIG(PCIEXP_CLK_PM),
	       sizeof(params->CpuPcieRpEnableCpm));
	memset(params->PcieRpL1Substates, l1ss, sizeof(params->PcieRpL1Substates));
	memset(params->CpuPcieRpL1Substates, l1ss, sizeof(params->CpuPcieRpL1Substates));

	/* DMI ASPM (PCH side) and legacy IO latency stay at the FSP defaults: L1, off */
	params->SataLedEnable = 1;

	/* Root port function swap, "sata_hot_plug" and onboard devices */
	variant_silicon_init_params(params);
	if (CONFIG(BOARD_ASUS_LGA1700_PCIE_PM))
		pcie_pm_silicon_init(params);
}

/*
 * Setup options for the PCH root ports. The slots have their own speed option, as
 * the common one also changes the CPU root ports; onboard devices have none. Clock
 * power management and L1 substates are set above.
 */
void mainboard_get_pcie_pm_options(const struct pcie_rp_config *rp_cfg, unsigned int index,
				   bool is_cpu_rp, struct pcie_pm_option_names *names)
{
	names->aspm = is_cpu_rp ? "pciexp_aspm_cpu" : "pciexp_aspm";
	names->speed = (rp_cfg->flags & PCIE_RP_BUILT_IN) ? NULL : "pcie_pch_speed";
}

struct chip_operations mainboard_ops = {
};

/* HWM base address, set in devicetree.cb. */
#define HWM_IOBASE		0x290

/* Alder Lake desktop Tjmax in degrees Celsius. */
#define CPU_TJMAX		100

#define CPU_FAN_BANK		0x2

/*
 * The fan headers and their channels are in the variant's board.h. The pump runs at a
 * fixed speed, 100 % by default like the vendor firmware, unless the setup option
 * makes it follow the CPU fan. All boards use the same curves.
 */
#define FAN_CURVE(_name, _bank, t0, t1, t2, t3, d0, d1, d2, d3)	\
	{							\
		.name			= _name,		\
		.bank			= _bank,		\
		.source			= NUVOTON_FAN_SOURCE_PECI0, \
		.temp			= { t0, t1, t2, t3 },	\
		.duty			= {			\
			NUVOTON_PERCENT_TO_DUTY(d0),		\
			NUVOTON_PERCENT_TO_DUTY(d1),		\
			NUVOTON_PERCENT_TO_DUTY(d2),		\
			NUVOTON_PERCENT_TO_DUTY(d3),		\
		},						\
		.temp_tolerance		= 2,			\
		.crit_temp		= 95,			\
		.crit_duty_en		= 1,			\
		.crit_duty		= 255,			\
		.crit_temp_tolerance	= 2,			\
	}

#define CHASSIS_FAN_NORMAL(_fan, _label, _header, _bank, ...)	\
	FAN_CURVE(_header, _bank, 45, 60, 75, 90, 30, 40, 60, 100),
#define CHASSIS_FAN_QUIET(_fan, _label, _header, _bank, ...)	\
	FAN_CURVE(_header, _bank, 55, 70, 82, 92, 30, 35, 50, 100),

static const struct nuvoton_fan_curve fans_normal[] = {
	FAN_CURVE(BOARD_CPU_FAN_NAME, CPU_FAN_BANK, 45, 60, 72, 85, 25, 40, 65, 100),
	CHASSIS_FANS(CHASSIS_FAN_NORMAL)
};

/* Same order as fans_normal; the lowest duty is kept so that no fan stalls. */
static const struct nuvoton_fan_curve fans_quiet[] = {
	FAN_CURVE(BOARD_CPU_FAN_NAME, CPU_FAN_BANK, 55, 68, 80, 90, 25, 35, 55, 100),
	CHASSIS_FANS(CHASSIS_FAN_QUIET)
};

_Static_assert(ARRAY_SIZE(fans_quiet) == ARRAY_SIZE(fans_normal),
	       "Fan profiles must cover the same fans");

/*
 * Small built-in fans on heatsinks, on boards that have them: always the Normal curve of
 * the chassis fans. They have no pin to select PWM or DC.
 */
#ifndef HEATSINK_FANS
#define HEATSINK_FANS(X)
#endif
#define HEATSINK_FAN_CURVE(_name, _bank)	\
	FAN_CURVE(_name, _bank, 45, 60, 75, 90, 30, 40, 60, 100),

static const struct nuvoton_fan_curve heatsink_fans[] = {
	HEATSINK_FANS(HEATSINK_FAN_CURVE)
};

/* Manual mode with a fixed duty; the OS can still change it. */
static void hwm_fixed_duty(uint8_t bank, uint8_t percent)
{
	nuvoton_hwm_select_bank(HWM_IOBASE, bank);
	pnp_write_hwm5_index(HWM_IOBASE, NUVOTON_FAN_MODE_TEMP_TOLERANCE, 0x00);
	/* PWM output value */
	pnp_write_hwm5_index(HWM_IOBASE, 0x09, NUVOTON_PERCENT_TO_DUTY(percent));
}

/* Setup options of each fan, with the defaults of the manual profile's points */
struct fan_point {
	const char *temp_option;
	const char *duty_option;
	uint8_t temp;
	uint8_t duty;
};

struct fan_options {
	const char *profile_option;
	struct fan_point points[FAN_MANUAL_POINTS];
};

#define FAN_OPTION_POINT(_point, _temp, _duty, _fan)	\
	{ #_fan "_temp" #_point, #_fan "_duty" #_point, _temp, _duty },
#define CHASSIS_FAN_OPTIONS(_fan, ...)	\
	{ #_fan "_profile", { CHASSIS_FAN_POINTS(FAN_OPTION_POINT, _fan) } },

/* Same order as fans_normal */
static const struct fan_options fan_options[] = {
	{ "cpu_fan_profile", { CPU_FAN_POINTS(FAN_OPTION_POINT, cpu_fan) } },
	CHASSIS_FANS(CHASSIS_FAN_OPTIONS)
};

_Static_assert(ARRAY_SIZE(fan_options) == ARRAY_SIZE(fans_normal),
	       "Every fan needs its setup options");
_Static_assert(FAN_MANUAL_POINTS == NUVOTON_FAN_CURVE_NPOINTS,
	       "The manual profile must fill the whole curve");

/*
 * Replace the points of a curve with those of the manual profile. Leaves the curve
 * alone if they make no sense: temperatures must rise, speeds must not fall.
 */
static void hwm_manual_points(struct nuvoton_fan_curve *curve,
			      const struct fan_point *points)
{
	unsigned int temp[FAN_MANUAL_POINTS], duty[FAN_MANUAL_POINTS];

	for (size_t i = 0; i < FAN_MANUAL_POINTS; i++) {
		temp[i] = get_uint_option(points[i].temp_option, points[i].temp);
		duty[i] = get_uint_option(points[i].duty_option, points[i].duty);

		if (temp[i] > 100 || duty[i] > 100 ||
		    (i > 0 && (temp[i] <= temp[i - 1] || duty[i] < duty[i - 1]))) {
			printk(BIOS_WARNING, "%s: bad manual point %zu, using Normal\n",
			       curve->name, i + 1);
			return;
		}
	}

	for (size_t i = 0; i < FAN_MANUAL_POINTS; i++) {
		curve->temp[i] = temp[i];
		curve->duty[i] = NUVOTON_PERCENT_TO_DUTY(duty[i]);
	}
}

/* Program the selected profile of entry "fan" into the given fan bank. */
static void hwm_apply_profile(size_t fan, uint8_t bank)
{
	const unsigned int profile = get_uint_option(fan_options[fan].profile_option,
						     FAN_PROFILE_NORMAL);
	struct nuvoton_fan_curve curve;

	if (profile == FAN_PROFILE_FULL) {
		hwm_fixed_duty(bank, 100);
		return;
	}

	curve = (profile == FAN_PROFILE_QUIET) ? fans_quiet[fan] : fans_normal[fan];
	if (profile == FAN_PROFILE_MANUAL)
		hwm_manual_points(&curve, fan_options[fan].points);
	curve.bank = bank;
	nuvoton_hwm_configure_fan(HWM_IOBASE, &curve);
}

/*
 * PWM or DC control of the fan headers, as done by the vendor modules
 * 240c89d3-0136-45f4-a9eb-42fa03e785ff and 1bde79a3-464c-49cb-b4e0-d9a3c537dff4:
 * one GPIO of the Super I/O per header, high is PWM, low is DC. Pulling it low for a
 * moment makes the header detect the fan; a PCH pad then reads high for a PWM fan.
 * Not every CPU_FAN has such a pad.
 */
#define SIO_PORT		0x2e
#define FAN_DETECT_MS		10

struct fan_select {
	const char *name;
	const char *option;
	unsigned int default_type;
	/* Super I/O GPIO: logical device, its enable bit, direction register, pin */
	uint8_t ldn;
	uint8_t enable;
	uint8_t dir_reg;		/* The data register is the next one */
	uint8_t pin;
	/* High if the header detected a PWM fan; 0 if it cannot detect the fan */
	gpio_t sense;
};

#define CHASSIS_FAN_SELECT(_fan, _label, _header, _bank, ...)	\
	{ _header, #_fan "_type", FAN_TYPE_AUTO, __VA_ARGS__ },

static const struct fan_select fan_selects[] = {
	/* PWM is the default even with a sense pad: detection is untested on CPU_FAN */
	{ "CPU_FAN", "cpu_fan_type", FAN_TYPE_PWM, BOARD_CPU_FAN_SELECT },
	CHASSIS_FANS(CHASSIS_FAN_SELECT)
	{ "AIO_PUMP", "pump_fan_type", FAN_TYPE_AUTO, BOARD_AIO_PUMP_SELECT },
};

static void sio_update(uint8_t ldn, uint8_t reg, uint8_t clear, uint8_t set)
{
	uint8_t value;

	outb(0x87, SIO_PORT);
	outb(0x87, SIO_PORT);
	outb(0x07, SIO_PORT);
	outb(ldn, SIO_PORT + 1);
	outb(reg, SIO_PORT);
	value = inb(SIO_PORT + 1);
	outb((value & ~clear) | set, SIO_PORT + 1);
	outb(0xaa, SIO_PORT);
}

static void fan_select_drive(const struct fan_select *fan, bool pwm)
{
	sio_update(fan->ldn, 0x30, 0, fan->enable);
	sio_update(fan->ldn, fan->dir_reg + 1, BIT(fan->pin), pwm ? BIT(fan->pin) : 0);
	sio_update(fan->ldn, fan->dir_reg, BIT(fan->pin), 0);
}

static void fan_select_release(const struct fan_select *fan)
{
	sio_update(fan->ldn, fan->dir_reg, 0, BIT(fan->pin));
}

static unsigned int fan_type(const struct fan_select *fan)
{
	const unsigned int type = get_uint_option(fan->option, fan->default_type);

	/* The default also replaces Auto for a header that cannot detect the fan */
	if (type == FAN_TYPE_DC || type == FAN_TYPE_PWM ||
	    (type == FAN_TYPE_AUTO && fan->sense))
		return type;
	return fan->default_type;
}

static void set_fan_types(void)
{
	bool detect = false;

	for (size_t i = 0; i < ARRAY_SIZE(fan_selects); i++) {
		if (fan_type(&fan_selects[i]) == FAN_TYPE_AUTO) {
			fan_select_drive(&fan_selects[i], false);
			detect = true;
		}
	}

	if (detect) {
		mdelay(FAN_DETECT_MS);
		for (size_t i = 0; i < ARRAY_SIZE(fan_selects); i++)
			if (fan_type(&fan_selects[i]) == FAN_TYPE_AUTO)
				fan_select_release(&fan_selects[i]);
		mdelay(FAN_DETECT_MS);
	}

	for (size_t i = 0; i < ARRAY_SIZE(fan_selects); i++) {
		const struct fan_select *fan = &fan_selects[i];
		const unsigned int type = fan_type(fan);
		const bool pwm = (type == FAN_TYPE_AUTO) ? gpio_get(fan->sense) :
							   type == FAN_TYPE_PWM;

		printk(BIOS_INFO, "%s: %s control%s\n", fan->name, pwm ? "PWM" : "DC",
		       type == FAN_TYPE_AUTO ? " (detected)" : "");
		fan_select_drive(fan, pwm);
	}
}

/*
 * Limits of the voltage inputs in mV at the pin, for the OS to show. The chip starts with 0
 * as the highest value, so that every input raises an alarm. What the inputs without an
 * entry measure is not known or differs between the boards; they get the full range.
 */
static const struct voltage_limit {
	uint8_t input;
	uint16_t min;
	uint16_t max;
} voltage_limits[] = {
	{  0,    0, 1744 },	/* CPU core, the chip's own limits */
	{  1,  900, 1100 },	/* 5 V or 12 V, both are divided to 1.0 V */
	{  2, 2970, 3630 },	/* AVSB, 3.3 V */
	{  3, 2970, 3630 },	/* 3VCC */
	{  4,  900, 1100 },	/* 12 V or 5 V */
	{  7, 2970, 3630 },	/* 3VSB */
	{  8, 2700, 3600 },	/* CMOS battery */
#if CONFIG(BOARD_ASUS_LGA1700_DDR5)
	{ 10, 1000, 1350 },	/* Memory controller, 1.116 V and up to 1.306 V with XMP */
#else
	{ 10,  950, 1550 },	/* DRAM, 1.2 V and 1.0 to 1.5 V with the voltage option */
#endif
};

#define HWM_VOLTAGE_INPUTS	15

/* The maximum of each input, followed by the minimum: bank 0 for inputs 0-6, then bank 5 */
static void hwm_write_voltage_limits(unsigned int input, uint8_t min, uint8_t max)
{
	const uint8_t reg = input < 7 ? 0x2b + 2 * input : 0x54 + 2 * (input - 7);

	nuvoton_hwm_select_bank(HWM_IOBASE, input < 7 ? 0 : 5);
	pnp_write_hwm5_index(HWM_IOBASE, reg, max);
	pnp_write_hwm5_index(HWM_IOBASE, reg + 1, min);
}

static void hwm_set_voltage_limits(void)
{
	for (unsigned int i = 0; i < HWM_VOLTAGE_INPUTS; i++)
		hwm_write_voltage_limits(i, 0, 0xff);

	for (size_t i = 0; i < ARRAY_SIZE(voltage_limits); i++) {
		const struct voltage_limit *l = &voltage_limits[i];
		/* mV per step; the chip halves these inputs */
		const unsigned int step = (l->input == 2 || l->input == 3 ||
					   (l->input >= 7 && l->input <= 11)) ? 16 : 8;

		hwm_write_voltage_limits(l->input, DIV_ROUND_CLOSEST(l->min, step),
					 DIV_ROUND_CLOSEST(l->max, step));
	}
}

static void hwm_init(void *arg)
{
	unsigned int pump = get_uint_option("pump_speed", PUMP_SPEED_DEFAULT);

	/* SIO global CR2C keeps the vendor value (bootblock), which routes PECI. */
	nuvoton_hwm_enable_peci(HWM_IOBASE, CPU_TJMAX);
	nuvoton_hwm_enable_peci_calibration(HWM_IOBASE);

	set_fan_types();

	for (size_t i = 0; i < ARRAY_SIZE(fans_normal); i++) {
		hwm_apply_profile(i, fans_normal[i].bank);

		/* A normal fan on AIO_PUMP gets the same curve as the CPU fan. */
		if (fans_normal[i].bank == CPU_FAN_BANK && pump == PUMP_SPEED_LIKE_CPU_FAN)
			hwm_apply_profile(i, BOARD_AIO_PUMP_BANK);
	}

	for (size_t i = 0; i < ARRAY_SIZE(heatsink_fans); i++)
		nuvoton_hwm_configure_fan(HWM_IOBASE, &heatsink_fans[i]);

	if (pump != PUMP_SPEED_LIKE_CPU_FAN) {
		if (pump < PUMP_SPEED_MIN || pump > 100)
			pump = PUMP_SPEED_DEFAULT;
		hwm_fixed_duty(BOARD_AIO_PUMP_BANK, pump);
	}

	hwm_set_voltage_limits();

	nuvoton_hwm_select_bank(HWM_IOBASE, 0);
}

BOOT_STATE_INIT_ENTRY(BS_POST_DEVICE, BS_ON_EXIT, hwm_init, NULL);

/*
 * Q-LED stages after memory init: VGA until graphics init is done, then BOOT. They stay
 * off on S3 resume.
 */
static void qled_vga(void *unused)
{
	if (!CONFIG(BOARD_ASUS_LGA1700_QLED) || acpi_is_wakeup_s3())
		return;

	gpio_set(QLED_DRAM, 0);
	gpio_set(QLED_VGA, 1);
}

static void qled_boot(void *unused)
{
	if (!CONFIG(BOARD_ASUS_LGA1700_QLED) || acpi_is_wakeup_s3())
		return;

	gpio_set(QLED_VGA, 0);
	gpio_set(QLED_BOOT, 1);
}

static void qled_done(void *unused)
{
	if (!CONFIG(BOARD_ASUS_LGA1700_QLED))
		return;

	gpio_set(QLED_BOOT, 0);
}

BOOT_STATE_INIT_ENTRY(BS_PRE_DEVICE, BS_ON_ENTRY, qled_vga, NULL);
BOOT_STATE_INIT_ENTRY(BS_DEV_INIT, BS_ON_EXIT, qled_boot, NULL);
BOOT_STATE_INIT_ENTRY(BS_PAYLOAD_BOOT, BS_ON_ENTRY, qled_done, NULL);

/*
 * The SPI TPM and PTT drivers both name their ACPI device \_SB.PCI0.TPM. The
 * PTT one is written even when PTT is off, and the OS then rejects the SSDT with
 * AE_ALREADY_EXISTS. Drop PTT when a TPM was found on the SPI_TPM header.
 */
static void select_tpm(void *unused)
{
	if (is_dev_enabled(DEV_PTR(spi_tpm)))
		DEV_PTR(ptt_tpm)->enabled = 0;
}

BOOT_STATE_INIT_ENTRY(BS_WRITE_TABLES, BS_ON_ENTRY, select_tpm, NULL);

/* Before FSP-S. Audio: romstage told FSP to turn the controller off. */
static void onboard_soc_devices(void *unused)
{
	if (!get_uint_option(BOARD_AUDIO_OPTION, 1))
		DEV_PTR(hda)->enabled = 0;
	/* With the device gone the SoC code sets FSP-S SataEnable off */
	if (!get_uint_option("onboard_sata", 1))
		DEV_PTR(sata)->enabled = 0;
	variant_soc_devices();
}

BOOT_STATE_INIT_ENTRY(BS_PRE_DEVICE, BS_ON_ENTRY, onboard_soc_devices, NULL);

/*
 * Cut the PCIe link instead of turning the root port off: without function 0 of a slot
 * the OS would not look for the root ports at its other functions.
 */
void disable_pcie_link(struct device *rp, const char *name)
{
	u16 cap;

	if (!is_dev_enabled(rp))
		return;

	cap = pci_find_capability(rp, PCI_CAP_ID_PCIE);
	if (!cap)
		return;

	printk(BIOS_INFO, "%s: off by setup option, disabling PCIe link\n", name);
	pci_or_config16(rp, cap + PCI_EXP_LNKCTL, PCI_EXP_LNKCTL_LD);
}

static void onboard_pcie_devices(void *unused)
{
	variant_pcie_devices();
}

/* After FSP-S trained the links, before the devices are enumerated */
BOOT_STATE_INIT_ENTRY(BS_DEV_INIT_CHIPS, BS_ON_EXIT, onboard_pcie_devices, NULL);

/*
 * FSP gets the ASPM options too, but coreboot turns ASPM on for every link that
 * supports it. Turn it off again, first at the device, then at the root port.
 */
static void disable_aspm(const struct device *dev)
{
	const u16 cap = pci_find_capability(dev, PCI_CAP_ID_PCIE);

	if (cap)
		pci_and_config16(dev, cap + PCI_EXP_LNKCTL, (u16)~PCIE_ASPM_BOTH);
}

/* PCI_EXP_TYPE_*, or -1 for devices without PCIe capability */
static int pcie_type(const struct device *dev)
{
	const u16 cap = pci_find_capability(dev, PCI_CAP_ID_PCIE);

	return cap ? (pci_read_config16(dev, cap + PCI_EXP_FLAGS) & PCI_EXP_FLAGS_TYPE) >> 4 : -1;
}

/* Values of the L1 Acceptable Latency field, the others are 1 us, 2 us, 4 us ... 64 us */
#define L1_LATENCY_NO_LIMIT	7

/* Every switch on the way adds up to 1 us, so ask for more than the latency of the link */
static bool endpoints_accept_l1(const struct bus *bus, u32 latency)
{
	for (const struct device *dev = bus->children; dev; dev = dev->sibling) {
		int type;
		u32 limit;

		if (!is_dev_enabled(dev) || dev->path.type != DEVICE_PATH_PCI)
			continue;

		if (dev->downstream && !endpoints_accept_l1(dev->downstream, latency))
			return false;

		type = pcie_type(dev);
		if (type != PCI_EXP_TYPE_ENDPOINT && type != PCI_EXP_TYPE_LEG_END)
			continue;

		limit = (pci_read_config32(dev, pci_find_capability(dev, PCI_CAP_ID_PCIE) +
					   PCI_EXP_DEVCAP) & PCI_EXP_DEVCAP_L1) >> 9;
		if (limit != L1_LATENCY_NO_LIMIT && limit <= latency)
			return false;
	}

	return true;
}

/*
 * coreboot never turns on L1 for cards with their own PCIe switch, like Intel Arc: it
 * compares with the latency the switch accepts, but only endpoints have that field, and
 * it reads as 0. Without L1 there are no L1 substates either. Ask the endpoints instead.
 */
static void enable_switch_l1(const struct device *sw)
{
	const struct device *port = sw->upstream->dev;
	const u32 l1 = PCIE_ASPM_L1 << 10;	/* in the Link Capabilities */
	u16 sw_cap, port_cap;
	u32 sw_link, port_link;

	if (port->path.type != DEVICE_PATH_PCI || pcie_type(sw) != PCI_EXP_TYPE_UPSTREAM ||
	    !sw->downstream)
		return;

	sw_cap = pci_find_capability(sw, PCI_CAP_ID_PCIE);
	port_cap = pci_find_capability(port, PCI_CAP_ID_PCIE);
	if (!port_cap)
		return;

	sw_link = pci_read_config32(sw, sw_cap + PCI_EXP_LNKCAP);
	port_link = pci_read_config32(port, port_cap + PCI_EXP_LNKCAP);
	if (!(sw_link & port_link & l1) ||
	    !endpoints_accept_l1(sw->downstream, MAX(sw_link & PCI_EXP_LNKCAP_L1EL,
						     port_link & PCI_EXP_LNKCAP_L1EL) >> 15))
		return;

	/* The upstream end of the link first */
	pci_or_config16(port, port_cap + PCI_EXP_LNKCTL, PCIE_ASPM_L1);
	pci_or_config16(sw, sw_cap + PCI_EXP_LNKCTL, PCIE_ASPM_L1);
	printk(BIOS_INFO, "%s: ASPM L1 on for the PCIe switch\n", dev_path(sw));
}

static void aspm_options(void *unused)
{
	const bool cpu_off = get_uint_option("pciexp_aspm_cpu", ASPM_L0S_L1) == ASPM_DISABLE;
	const bool pch_off = get_uint_option("pciexp_aspm", ASPM_AUTO) == ASPM_DISABLE;

	for (const struct device *dev = all_devices; dev; dev = dev->next)
		if (is_dev_enabled(dev) && dev->path.type == DEVICE_PATH_PCI)
			enable_switch_l1(dev);

	for (const struct device *rp = all_devices; rp; rp = rp->next) {
		const bool on_cpu = rp == DEV_PTR(pcie5_0) || rp == DEV_PTR(pcie5_1) ||
				    rp == DEV_PTR(pcie4_0);

		if (!is_dev_enabled(rp) || rp->path.type != DEVICE_PATH_PCI ||
		    pcie_type(rp) != PCI_EXP_TYPE_ROOT_PORT || !(on_cpu ? cpu_off : pch_off))
			continue;

		if (rp->downstream) {
			for (const struct device *dev = rp->downstream->children; dev;
			     dev = dev->sibling)
				if (is_dev_enabled(dev) && dev->path.type == DEVICE_PATH_PCI)
					disable_aspm(dev);
		}
		disable_aspm(rp);
		printk(BIOS_INFO, "%s: ASPM off by setup option\n", dev_path(rp));
	}
}

/* Enumeration turned ASPM on where it could */
BOOT_STATE_INIT_ENTRY(BS_DEV_ENUMERATE, BS_ON_EXIT, aspm_options, NULL);

/*
 * coreboot allows only resizable BARs above 4 GiB. A single other prefetchable BAR of the
 * same card, like that of the PCIe switch on Intel Arc cards, then keeps the prefetchable
 * window of the root port below 4 GiB, where the large BAR does not fit, and the card gets
 * no video memory at all. Allow all 64-bit prefetchable BARs behind PCIe ports there.
 *
 * ALWAYS_ALLOW_ABOVE_4G_ALLOCATION would also move the chipset's own devices, which
 * 32-bit coreboot has to reach.
 */
struct card_ops {
	struct device_operations ops;
	void (*read_resources)(struct device *dev);
};

static void card_read_resources(struct device *dev)
{
	const unsigned long mask = IORESOURCE_MEM | IORESOURCE_PREFETCH | IORESOURCE_PCI64;

	container_of(dev->ops, struct card_ops, ops)->read_resources(dev);

	for (struct resource *res = dev->resource_list; res; res = res->next)
		if ((res->flags & mask) == mask && !(res->flags & IORESOURCE_BRIDGE))
			res->flags |= IORESOURCE_ABOVE_4G;
}

static void allow_cards_above_4g(void *unused)
{
	for (struct device *dev = all_devices; dev; dev = dev->next) {
		struct card_ops *card;

		if (!is_dev_enabled(dev) || dev->path.type != DEVICE_PATH_PCI ||
		    dev->upstream->dev->path.type != DEVICE_PATH_PCI ||
		    !dev->ops || !dev->ops->read_resources)
			continue;

		card = malloc(sizeof(*card));
		if (!card)
			return;

		card->ops = *dev->ops;
		card->read_resources = dev->ops->read_resources;
		card->ops.read_resources = card_read_resources;
		dev->ops = &card->ops;
	}
}

/* After the cards are found, before their BARs are read */
BOOT_STATE_INIT_ENTRY(BS_DEV_ENUMERATE, BS_ON_EXIT, allow_cards_above_4g, NULL);

/* BAR Size field of the Resizable BAR control register: 0 = 1 MiB, 1 = 2 MiB, ... */
#define REBAR_CTRL_BAR_SIZE_SHIFT	8
#define REBAR_CTRL_BAR_SIZE_MASK	(0x3f << REBAR_CTRL_BAR_SIZE_SHIFT)

static void set_bar_size(const struct device *dev, const struct resource *res)
{
	const unsigned int bar = (res->index - PCI_BASE_ADDRESS_0) / sizeof(u32);
	const unsigned int size = __fls64(res->size) - 20;
	unsigned int cap = pciexp_find_extended_cap(dev, PCIE_EXT_CAP_RESIZABLE_BAR, 0);
	unsigned int nbars;

	if (!cap)
		return;

	nbars = (pci_read_config32(dev, cap + PCI_REBAR_CTRL_OFFSET) &
		 PCI_REBAR_CTRL_NBARS_MASK) >> PCI_REBAR_CTRL_NBARS_SHIFT;

	for (unsigned int i = 0; i < nbars; i++, cap += sizeof(u64)) {
		const u32 ctrl = pci_read_config32(dev, cap + PCI_REBAR_CTRL_OFFSET);

		if ((ctrl & PCI_REBAR_CTRL_IDX_MASK) != bar)
			continue;

		/* Bit 4 of the capability register stands for 1 MiB */
		if (!(pci_read_config32(dev, cap + PCI_REBAR_CAP_OFFSET) & BIT(size + 4))) {
			printk(BIOS_WARNING, "%s: BAR %u does not support %u MiB\n",
			       dev_path(dev), bar, 1U << size);
			return;
		}

		printk(BIOS_INFO, "%s: BAR %u set to %u MiB\n", dev_path(dev), bar,
		       1U << size);
		pci_write_config32(dev, cap + PCI_REBAR_CTRL_OFFSET,
				   (ctrl & ~REBAR_CTRL_BAR_SIZE_MASK) |
				   size << REBAR_CTRL_BAR_SIZE_SHIFT);

		/* The address has to be written again after changing the size */
		pci_write_config32(dev, res->index, (u32)res->base);
		if (res->flags & IORESOURCE_PCI64)
			pci_write_config32(dev, res->index + 4, res->base >> 32);
		return;
	}
}

/*
 * coreboot reserves the address space for the large BARs, but writes their size to
 * the wrong bits of the control register, so the devices keep their default size.
 * Write it to the right ones, unless turned off by setup option.
 */
static void resizable_bars(void *unused)
{
	if (!get_uint_option("resizable_bar", 1))
		return;

	for (const struct device *dev = all_devices; dev; dev = dev->next) {
		if (dev->path.type != DEVICE_PATH_PCI || !dev->enabled)
			continue;

		for (const struct resource *res = dev->resource_list; res; res = res->next)
			if ((res->flags & IORESOURCE_PCIE_RESIZABLE_BAR) &&
			    (res->flags & IORESOURCE_ASSIGNED))
				set_bar_size(dev, res);
	}
}

/* After the addresses are assigned, before the devices are enabled */
BOOT_STATE_INIT_ENTRY(BS_DEV_RESOURCES, BS_ON_EXIT, resizable_bars, NULL);

/*
 * coreboot gives the legacy VGA range to a graphics card if there is one. Give it back
 * to the CPU graphics when the setup option says so, to match what FSP was told.
 */
static void primary_display(void *unused)
{
	extern struct device *vga_pri;	/* device.c */
	struct device *igpu = DEV_PTR(igpu);

	if (get_uint_option("primary_display", PRIMARY_DISPLAY_AUTO) != PRIMARY_DISPLAY_CPU ||
	    !is_dev_enabled(igpu) || !vga_pri || vga_pri == igpu)
		return;

	for (struct bus *bus = vga_pri->upstream; bus; bus = bus->dev->upstream) {
		bus->bridge_ctrl &= ~(PCI_BRIDGE_CTL_VGA | PCI_BRIDGE_CTL_VGA16);
		if (bus == bus->dev->upstream)
			break;
	}

	printk(BIOS_INFO, "Primary display: CPU graphics instead of %s\n", dev_path(vga_pri));
	igpu->command |= PCI_COMMAND_MEMORY | PCI_COMMAND_IO;
	vga_pri = igpu;
}

/* After coreboot made its choice, before the bridges are programmed */
BOOT_STATE_INIT_ENTRY(BS_DEV_RESOURCES, BS_ON_EXIT, primary_display, NULL);

#define TURBO_RATIO_LIMIT_PROGRAMMABLE	BIT(28)	/* MSR_PLATFORM_INFO */
#define TCC_OFFSET_PROGRAMMABLE		BIT(30)	/* MSR_PLATFORM_INFO */
#define TCC_OFFSET_SHIFT		24	/* MSR_TEMPERATURE_TARGET */
#define TCC_OFFSET_MASK			(0x3f << TCC_OFFSET_SHIFT)
#define TCC_OFFSET_LOCK			BIT(31)

#define RATIO_GROUPS			8	/* one byte each in the limit registers */

/*
 * Lower the turbo limits: byte n of the register is the limit with n + 1 active
 * cores. Take the overall limit and, if turned on, the limit for that core count,
 * then make sure no limit is above the one for fewer cores. Never raises one, and
 * never goes below the floor.
 */
static u64 cap_ratios(u64 ratios, unsigned int max, const unsigned int per_count[],
		      unsigned int floor)
{
	unsigned int prev = 0xff;

	for (unsigned int i = 0; i < RATIO_GROUPS; i++) {
		const unsigned int shift = i * 8;
		unsigned int ratio = (ratios >> shift) & 0xff;
		unsigned int limit = prev;

		if (!ratio)
			continue;
		if (max)
			limit = MIN(limit, max);
		if (per_count && per_count[i])
			limit = MIN(limit, per_count[i]);
		limit = MAX(limit, floor);

		if (ratio > limit) {
			ratio = limit;
			ratios = (ratios & ~(0xffULL << shift)) | (u64)ratio << shift;
		}
		prev = ratio;
	}
	return ratios;
}

/* The per-count options, or NULL if turned off or none is set */
static const unsigned int *ratio_options(const char *enable, const char *const names[],
					 unsigned int values[])
{
	bool any = false;

	if (!get_uint_option(enable, 0))
		return NULL;
	for (unsigned int i = 0; i < RATIO_GROUPS; i++) {
		values[i] = get_uint_option(names[i], 0);
		any |= values[i] != 0;
	}
	return any ? values : NULL;
}

static const char *const pcore_ratio_names[RATIO_GROUPS] = {
	"pcore_ratio1", "pcore_ratio2", "pcore_ratio3", "pcore_ratio4",
	"pcore_ratio5", "pcore_ratio6", "pcore_ratio7", "pcore_ratio8",
};

static const char *const ecore_ratio_names[RATIO_GROUPS] = {
	"ecore_ratio1", "ecore_ratio2", "ecore_ratio3", "ecore_ratio4",
	"ecore_ratio5", "ecore_ratio6", "ecore_ratio7", "ecore_ratio8",
};

/* Not in msr.h; the same layout as MSR_TURBO_RATIO_LIMIT, for the E-cores */
#define MSR_ATOM_TURBO_RATIO_LIMIT	0x650

static void limit_ratios(const char *name, unsigned int index, unsigned int max,
			 const unsigned int per_count[], unsigned int floor)
{
	msr_t msr = rdmsr(index);
	u64 old = (u64)msr.hi << 32 | msr.lo, ratios;

	printk(BIOS_INFO, "%s ratio: turbo limits %016llx\n", name, old);
	if (!max && !per_count)
		return;

	ratios = cap_ratios(old, max, per_count, floor);
	if (ratios == old)
		return;

	msr.lo = (u32)ratios;
	msr.hi = ratios >> 32;
	wrmsr(index, msr);
	msr = rdmsr(index);
	printk(BIOS_INFO, "%s ratio: turbo limits now %08x%08x\n", name, msr.hi, msr.lo);
}

static void limit_cpu_ratios(void)
{
	const msr_t info = rdmsr(MSR_PLATFORM_INFO);
	const unsigned int base = (info.lo >> 8) & 0xff;
	const bool hybrid = cpu_is_hybrid_supported();
	unsigned int pvalues[RATIO_GROUPS], evalues[RATIO_GROUPS];
	const unsigned int *pcount = ratio_options("pcore_ratio_per_count",
						   pcore_ratio_names, pvalues);
	const unsigned int *ecount = ratio_options("ecore_ratio_per_count",
						   ecore_ratio_names, evalues);
	const unsigned int pmax = get_uint_option("cpu_max_ratio", 0);
	const unsigned int emax = get_uint_option("cpu_max_ecore_ratio", 0);

	/* Always logged, to see what the CPU allows */
	printk(BIOS_INFO, "CPU ratio: base %u, %sprogrammable\n", base,
	       (info.lo & TURBO_RATIO_LIMIT_PROGRAMMABLE) ? "" : "not ");

	/* Writing the registers raises an exception if they are read-only */
	if (!(info.lo & TURBO_RATIO_LIMIT_PROGRAMMABLE)) {
		if (pmax || pcount || (hybrid && (emax || ecount)))
			printk(BIOS_WARNING, "CPU ratio: cannot be limited on this CPU\n");
		return;
	}

	limit_ratios("P-core", MSR_TURBO_RATIO_LIMIT, pmax, pcount, base + 1);

	/*
	 * Only CPUs with E-cores have this register. Their base speed is lower than
	 * that of the P-cores, so only keep them above the lowest ratio of the CPU.
	 */
	if (hybrid)
		limit_ratios("E-core", MSR_ATOM_TURBO_RATIO_LIMIT, emax, ecount,
			     (info.hi >> 8) & 0xff);
}

static void limit_cpu_temperature(unsigned int limit)
{
	msr_t msr = rdmsr(MSR_TEMPERATURE_TARGET);
	const unsigned int tjmax = (msr.lo >> 16) & 0xff;

	if (limit < 60 || limit >= tjmax)
		return;

	if (!(rdmsr(MSR_PLATFORM_INFO).lo & TCC_OFFSET_PROGRAMMABLE) ||
	    (msr.lo & TCC_OFFSET_LOCK)) {
		printk(BIOS_WARNING, "CPU temperature limit cannot be changed\n");
		return;
	}

	printk(BIOS_INFO, "CPU temperature limit: %u C instead of %u C\n", limit, tjmax);
	msr.lo &= ~TCC_OFFSET_MASK;
	msr.lo |= MIN(tjmax - limit, 0x3f) << TCC_OFFSET_SHIFT;
	wrmsr(MSR_TEMPERATURE_TARGET, msr);
}

static void cpu_options(void *unused)
{
	msr_t limit;

	limit_cpu_ratios();
	limit_cpu_temperature(get_uint_option("cpu_temp_limit", 100));

	/* The SoC code turns turbo on for every CPU, whatever FSP was told. */
	if (!get_uint_option("turbo_mode", 1))
		disable_turbo();

	/*
	 * The common power limit code leaves the limits unlocked if the option was
	 * never saved, for example after flashing. This board locks by default.
	 */
	if (!get_uint_option("pkg_power_limit_lock", 1))
		return;

	limit = rdmsr(MSR_PKG_POWER_LIMIT);
	if (limit.hi & PKG_POWER_LIMIT_LOCK)
		return;

	printk(BIOS_INFO, "Locking package power limits (board default)\n");
	limit.hi |= PKG_POWER_LIMIT_LOCK;
	wrmsr(MSR_PKG_POWER_LIMIT, limit);
	MCHBAR32(MCH_PKG_POWER_LIMIT_HI) |= PKG_POWER_LIMIT_LOCK;
}

/* After the system agent init, which sets the power limits; also runs on S3 resume */
BOOT_STATE_INIT_ENTRY(BS_DEV_INIT, BS_ON_EXIT, cpu_options, NULL);

/*
 * After a CMOS clear, erase the whole SMMSTORE: setup options, boot entries and Secure
 * Boot keys. Every option then reads as its default, and the payload formats the
 * store again. This also clears a store that coreboot can no longer parse. Some
 * options were already used in this boot, so reboot. Late enough for the memory
 * training data to be saved for the next boot.
 *
 * The RTC power loss is also taken from the power state romstage saved on entry,
 * before FSP-M: the status bit itself may no longer be set by now.
 */
static void erase_settings_on_cmos_clear(void *unused)
{
	const struct chipset_power_state *ps = pmc_get_power_state();
	struct region_device store;

	if (!(read32(pmc_mmio_regs() + GEN_PMCON_B) & RTC_BATTERY_DEAD) &&
	    !(ps && (ps->gen_pmcon_b & RTC_BATTERY_DEAD)))
		return;

	if (CONFIG(SMMSTORE)) {
		if (smmstore_lookup_region(&store) ||
		    rdev_eraseat(&store, 0, region_device_sz(&store)) !=
			    region_device_sz(&store)) {
			printk(BIOS_ERR, "CMOS clear: cannot erase the settings\n");
			clrbits8(pmc_mmio_regs() + GEN_PMCON_B, RTC_BATTERY_DEAD);
			return;
		}
		printk(BIOS_INFO, "CMOS clear: settings erased\n");
	}

	clrbits8(pmc_mmio_regs() + GEN_PMCON_B, RTC_BATTERY_DEAD);

	if (CONFIG(SMMSTORE)) {
		printk(BIOS_INFO, "CMOS clear: rebooting with default options\n");
		full_reset();
	}
}

BOOT_STATE_INIT_ENTRY(BS_DEV_RESOURCES, BS_ON_ENTRY, erase_settings_on_cmos_clear, NULL);
