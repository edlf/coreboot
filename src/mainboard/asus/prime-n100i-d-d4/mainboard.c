/* SPDX-License-Identifier: GPL-2.0-only */

#include <acpi/acpi.h>
#include <arch/io.h>
#include <bootstate.h>
#include <cf9_reset.h>
#include <commonlib/helpers.h>
#include <console/console.h>
#include <cpu/intel/turbo.h>
#include <cpu/x86/msr.h>
#include <delay.h>
#include <device/device.h>
#include <device/mmio.h>
#include <device/pci_def.h>
#include <device/pci_ids.h>
#include <device/pci_ops.h>
#include <device/pciexp.h>
#include <device/pnp_ops.h>
#include <gpio.h>
#include <intelblocks/aspm.h>
#include <intelblocks/cse.h>
#include <intelblocks/msr.h>
#include <intelblocks/pcie_rp.h>
#include <intelblocks/pmclib.h>
#include <intelblocks/power_limit.h>
#include <intelblocks/systemagent.h>
#include <option.h>
#include <soc/pm.h>
#include <soc/pmc.h>
#include <soc/ramstage.h>
#include <static.h>
#include <string.h>
#include <superio/nuvoton/common/hwm.h>
#include <timer.h>
#include <types.h>

#include "clear_options.h"
#include "memory_settings.h"
#include "options.h"
#include "power_led.h"

void mainboard_fill_fadt(acpi_fadt_t *fadt)
{
	fadt->preferred_pm_profile = PM_DESKTOP;
	fadt->iapc_boot_arch |= ACPI_FADT_LEGACY_DEVICES | ACPI_FADT_8042;
	/*
	 * Like the vendor firmware: the OS keeps the ASPM settings made here. Otherwise
	 * Linux turns ASPM off for the LAN.
	 */
	if (get_uint_option("pciexp_aspm", ASPM_L1) != ASPM_DISABLE)
		fadt->iapc_boot_arch |= ACPI_FADT_NO_PCIE_ASPM_CONTROL;
}

/* CLKREQ# based clock power management does nothing without ASPM */
static bool clk_pm_enabled(void)
{
	return get_uint_option("pciexp_clk_pm", 1) &&
	       get_uint_option("pciexp_aspm", ASPM_L1) != ASPM_DISABLE;
}

/* FSP-S PcieRpL1Substates: 0 = off, 1 = L1.1, 2 = L1.1 and L1.2 */
static uint8_t l1_substates(void)
{
	const unsigned int l1ss = get_uint_option("pciexp_l1ss", 2);

	return (clk_pm_enabled() && l1ss <= 2) ? l1ss : 0;
}

void mainboard_silicon_init_params(FSP_S_CONFIG *params)
{
	/*
	 * Setup option "tpm_device": 0 = Intel PTT, 1 = module on the TPM header. The PCH
	 * sends 0xfed40000 to PTT while PTT is on, otherwise to the SPI TPM. This only does
	 * something if the state has to change; the CSE then resets the board.
	 * With the ME set to disabled ("me_state") it is soft-disabled and can't
	 * take the request, and PTT doesn't run without it, so don't ask.
	 */
	if (cse_is_me_state_requested_enabled())
		cse_enable_ptt(get_uint_option("tpm_device", 0) == 0);

	params->TurboMode = get_uint_option("turbo_mode", 1);

	memset(params->PcieRpEnableCpm, clk_pm_enabled(),
	       sizeof(params->PcieRpEnableCpm));
	memset(params->PcieRpL1Substates, l1_substates(), sizeof(params->PcieRpL1Substates));

	/* Like the vendor firmware; the SoC code allows C10 only with S0ix */
	params->PkgCStateLimit = LIMIT_AUTO;

	params->PcieRpFunctionSwap = 0;
	/* Setup option; off is the FSP default and the vendor firmware's */
	params->PchLegacyIoLowLatency = !!get_uint_option("legacy_io_low_latency", 0);
	/* GPP_B14 is SATA_LED# */
	params->SataLedEnable = 1;
	/* Port 1 is the M.2 slot */
	params->SataPortsHotPlug[0] = !!get_uint_option("sata_hot_plug", 0);
}

/* HWM base address, set in devicetree.cb */
#define HWM_IOBASE	0x290

#define FAN_CURVE(t0, t1, t2, t3, d0, d1, d2, d3)		\
	{							\
		.name			= "CHA_FAN",		\
		.bank			= FAN_BANK,		\
		.source			= NUVOTON_FAN_SOURCE_PECI0_CAL, \
		.temp			= { t0, t1, t2, t3 },	\
		.duty			= {			\
			NUVOTON_PERCENT_TO_DUTY(d0),		\
			NUVOTON_PERCENT_TO_DUTY(d1),		\
			NUVOTON_PERCENT_TO_DUTY(d2),		\
			NUVOTON_PERCENT_TO_DUTY(d3),		\
		},						\
		.crit_temp		= 125,			\
		.crit_duty_en		= 1,			\
		.crit_duty		= 255,			\
		.crit_temp_tolerance	= 2,			\
	}

/* The board has one fan header */
#define FAN_BANK	1

/* Vendor default curve */
static const struct nuvoton_fan_curve fan_normal =
	FAN_CURVE(20, 45, 65, 70, 20, 40, 70, 100);

static const struct nuvoton_fan_curve fan_quiet =
	FAN_CURVE(40, 60, 75, 85, 20, 35, 60, 100);

/*
 * PWM or DC control of the fan header, as done by the vendor modules
 * 240c89d3-0136-45f4-a9eb-42fa03e785ff and 1bde79a3-464c-49cb-b4e0-d9a3c537dff4:
 * GP50 of the Super I/O high is PWM, low is DC. Pulling it low for a moment makes the
 * header detect the fan.
 */
#define SIO_PORT		0x2e
#define FAN_DETECT_MS		10

struct fan_select {
	/* Super I/O GPIO: logical device, its enable bit, direction register, pin */
	uint8_t ldn;
	uint8_t enable;
	uint8_t dir_reg;		/* The data register is the next one */
	uint8_t pin;
	/* High if the header detected a PWM fan */
	gpio_t sense;
};

static const struct fan_select fan_header = { 0x09, BIT(3), 0xf4, 0, GPP_B8 };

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

static void set_fan_type(void)
{
	const unsigned int type = get_uint_option("fan_type", FAN_TYPE_AUTO);
	bool pwm = type != FAN_TYPE_DC;

	if (type == FAN_TYPE_AUTO) {
		fan_select_drive(&fan_header, false);
		mdelay(FAN_DETECT_MS);
		fan_select_release(&fan_header);
		mdelay(FAN_DETECT_MS);
		pwm = gpio_get(fan_header.sense);
	}

	printk(BIOS_INFO, "CHA_FAN: %s control%s\n", pwm ? "PWM" : "DC",
	       type == FAN_TYPE_AUTO ? " (detected)" : "");
	fan_select_drive(&fan_header, pwm);
}

/* Manual mode at full speed; the OS can still change it */
static void hwm_full_speed(uint8_t bank)
{
	nuvoton_hwm_select_bank(HWM_IOBASE, bank);
	pnp_write_hwm5_index(HWM_IOBASE, NUVOTON_FAN_MODE_TEMP_TOLERANCE, 0x00);
	/* PWM output value */
	pnp_write_hwm5_index(HWM_IOBASE, 0x09, 0xff);
}

static void hwm_init(void *unused)
{
	/* The PECI calibration follows CPUTIN, which is a thermistor like the others */
	for (int src = NUVOTON_TEMP_SRC_SYSTIN; src <= NUVOTON_TEMP_SRC_AUXTIN4; src++)
		nuvoton_hwm_set_sensor_type(HWM_IOBASE, src, NUVOTON_TEMP_SENSOR_THERMISTOR);

	nuvoton_hwm_enable_peci(HWM_IOBASE, CPU_TJMAX);
	nuvoton_hwm_enable_peci_calibration(HWM_IOBASE);

	set_fan_type();

	switch (get_uint_option("fan_profile", FAN_PROFILE_NORMAL)) {
	case FAN_PROFILE_FULL:
		hwm_full_speed(FAN_BANK);
		break;
	case FAN_PROFILE_QUIET:
		nuvoton_hwm_configure_fan(HWM_IOBASE, &fan_quiet);
		break;
	default:
		nuvoton_hwm_configure_fan(HWM_IOBASE, &fan_normal);
		break;
	}

	nuvoton_hwm_select_bank(HWM_IOBASE, 0);
}

BOOT_STATE_INIT_ENTRY(BS_POST_DEVICE, BS_ON_EXIT, hwm_init, NULL);

/*
 * The speaker header is on GP02 of the Super I/O, not on the PCH speaker output. The
 * vendor status code driver 61422d26-81ec-47ff-b6cf-939eaee73fba toggles the pin in the
 * same way. sio_init.h turns GPIO0 and the pin mux on.
 */
#define SPEAKER_LDN		0x08
#define SPEAKER_PIN		BIT(2)
#define SPEAKER_HALF_PERIOD_US	145
#define BOOT_BEEP_MS		200

static void boot_beep(void *unused)
{
	uint8_t low;

	if (!get_uint_option("boot_beep", 0))
		return;

	sio_update(0x0f, 0xe9, SPEAKER_PIN, 0);			/* Push-pull */
	sio_update(SPEAKER_LDN, 0xe4, SPEAKER_PIN, 0);		/* GPIO function */
	sio_update(SPEAKER_LDN, 0xe1, SPEAKER_PIN, 0);		/* Low */
	sio_update(SPEAKER_LDN, 0xe0, SPEAKER_PIN, 0);		/* Output */

	/* Keep the data register selected, so that each edge is a single write */
	outb(0x87, SIO_PORT);
	outb(0x87, SIO_PORT);
	outb(0x07, SIO_PORT);
	outb(SPEAKER_LDN, SIO_PORT + 1);
	outb(0xe1, SIO_PORT);
	low = inb(SIO_PORT + 1) & ~SPEAKER_PIN;
	for (int i = 0; i < BOOT_BEEP_MS * USECS_PER_MSEC / (2 * SPEAKER_HALF_PERIOD_US); i++) {
		outb(low | SPEAKER_PIN, SIO_PORT + 1);
		udelay(SPEAKER_HALF_PERIOD_US);
		outb(low, SIO_PORT + 1);
		udelay(SPEAKER_HALF_PERIOD_US);
	}
	outb(0xaa, SIO_PORT);

	sio_update(SPEAKER_LDN, 0xe0, 0, SPEAKER_PIN);		/* Input */
}

/* Not reached on S3 resume */
BOOT_STATE_INIT_ENTRY(BS_PAYLOAD_BOOT, BS_ON_ENTRY, boot_beep, NULL);

/* mainboard_silicon_init_params() sets clock power management and L1 substates */
void mainboard_get_pcie_pm_options(const struct pcie_rp_config *rp_cfg, unsigned int index,
				   bool is_cpu_rp, struct pcie_pm_option_names *names)
{
	names->aspm = "pciexp_aspm";
	names->speed = (rp_cfg->flags & PCIE_RP_BUILT_IN) ? NULL : "pciexp_speed";
}

/*
 * FSP gets the ASPM option too, but coreboot turns on everything that both ends of a
 * link support. Turn off what is not wanted, first at the device, then at the port.
 */
static void limit_aspm(const struct device *dev, u16 allowed)
{
	const u16 cap = pci_find_capability(dev, PCI_CAP_ID_PCIE);

	if (cap)
		pci_and_config16(dev, cap + PCI_EXP_LNKCTL, (u16)~(PCIE_ASPM_BOTH & ~allowed));
}

/* PCIEXP_CLK_PM is not set, so coreboot leaves this off at the devices */
static void allow_clk_pm(const struct device *dev)
{
	const u16 cap = pci_find_capability(dev, PCI_CAP_ID_PCIE);

	if (cap && (pci_read_config32(dev, cap + PCI_EXP_LNKCAP) & PCI_EXP_CLK_PM))
		pci_or_config16(dev, cap + PCI_EXP_LNKCTL, PCI_EXP_EN_CLK_PM);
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

static void aspm_option(void *unused)
{
	const u16 allowed = get_uint_option("pciexp_aspm", ASPM_L1) == ASPM_DISABLE ?
			    PCIE_ASPM_NONE : PCIE_ASPM_L1;
	struct device *const ports[] = {
		DEV_PTR(pcie_rp1), DEV_PTR(pcie_rp4), DEV_PTR(pcie_rp7),
		DEV_PTR(pcie_rp9), DEV_PTR(pcie_rp12),
	};

	for (const struct device *dev = all_devices; dev; dev = dev->next)
		if (is_dev_enabled(dev) && dev->path.type == DEVICE_PATH_PCI)
			enable_switch_l1(dev);

	for (size_t i = 0; i < ARRAY_SIZE(ports); i++) {
		if (!is_dev_enabled(ports[i]))
			continue;

		if (ports[i]->downstream)
			for (const struct device *dev = ports[i]->downstream->children; dev;
			     dev = dev->sibling)
				if (is_dev_enabled(dev) && dev->path.type == DEVICE_PATH_PCI) {
					if (clk_pm_enabled())
						allow_clk_pm(dev);
					limit_aspm(dev, allowed);
				}
		limit_aspm(ports[i], allowed);
	}
}

/* Enumeration turned ASPM on where it could */
BOOT_STATE_INIT_ENTRY(BS_DEV_ENUMERATE, BS_ON_EXIT, aspm_option, NULL);

/*
 * The SPI TPM and PTT drivers use the same ACPI device name, and the PTT one is written
 * even when PTT is off. Drop it when a TPM was found on the header.
 */
static void select_tpm(void *unused)
{
	if (is_dev_enabled(DEV_PTR(spi_tpm)))
		DEV_PTR(ptt_tpm)->enabled = 0;
}

BOOT_STATE_INIT_ENTRY(BS_WRITE_TABLES, BS_ON_ENTRY, select_tpm, NULL);

/*
 * Cut the PCIe link instead of turning the root port off, like the vendor firmware
 * does on other boards.
 */
static void disable_pcie_link(struct device *rp, const char *name)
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

/* Temporary addresses for the LAN controller */
#define LAN_TMP_BUS		5
#define LAN_TMP_IO_BASE		0xd000

/* RTL8111H PHY access register: busy/write flag, PHY register / 2, data */
#define RTL_GPHY_OCP		0xb8
#define  RTL_GPHY_OCP_FLAG	BIT(31)
#define RTL_PHY_BMCR		0xa400
#define  BMCR_ANENABLE		BIT(12)
#define  BMCR_PDOWN		BIT(11)

/*
 * Power down the PHY of the RTL8111H when the LAN is off, or the port keeps its link to the
 * switch. Runs before enumeration, so the controller is reached through temporary addresses,
 * which are undone afterwards.
 */
static void lan_phy_power_down(struct device *rp)
{
	const pci_devfn_t lan = PCI_DEV(LAN_TMP_BUS, 0, 0);
	const u32 id = (u32)PCI_DID_REALTEK_8168 << 16 | PCI_VID_REALTEK;

	if (!is_dev_enabled(rp))
		return;

	const u32 rp_buses = pci_read_config32(rp, PCI_PRIMARY_BUS);
	const u16 rp_io = pci_read_config16(rp, PCI_IO_BASE);
	const u16 rp_command = pci_read_config16(rp, PCI_COMMAND);

	pci_write_config32(rp, PCI_PRIMARY_BUS, LAN_TMP_BUS << 16 | LAN_TMP_BUS << 8);
	pci_write_config16(rp, PCI_IO_BASE, LAN_TMP_IO_BASE | LAN_TMP_IO_BASE >> 8);
	pci_write_config16(rp, PCI_COMMAND, rp_command | PCI_COMMAND_IO);

	if (wait_ms(100, pci_s_read_config32(lan, PCI_VENDOR_ID) == id)) {
		pci_s_write_config32(lan, PCI_BASE_ADDRESS_0,
				     LAN_TMP_IO_BASE | PCI_BASE_ADDRESS_SPACE_IO);
		pci_s_write_config16(lan, PCI_COMMAND, PCI_COMMAND_IO);

		outl(RTL_GPHY_OCP_FLAG | (RTL_PHY_BMCR / 2) << 16 |
		     BMCR_ANENABLE | BMCR_PDOWN, LAN_TMP_IO_BASE + RTL_GPHY_OCP);
		/* The flag clears once the PHY has taken the write */
		if (!wait_ms(1, !(inl(LAN_TMP_IO_BASE + RTL_GPHY_OCP) & RTL_GPHY_OCP_FLAG)))
			printk(BIOS_WARNING, "Realtek LAN: PHY power down timed out\n");

		pci_s_write_config16(lan, PCI_COMMAND, 0);
		pci_s_write_config32(lan, PCI_BASE_ADDRESS_0, 0);
	} else {
		printk(BIOS_WARNING, "Realtek LAN: not found, PHY left on\n");
	}

	pci_write_config16(rp, PCI_COMMAND, rp_command);
	pci_write_config16(rp, PCI_IO_BASE, rp_io);
	pci_write_config32(rp, PCI_PRIMARY_BUS, rp_buses);
}

static void onboard_lan(void *unused)
{
	if (get_uint_option("onboard_lan", 1))
		return;

	lan_phy_power_down(DEV_PTR(pcie_rp7));
	disable_pcie_link(DEV_PTR(pcie_rp7), "Realtek LAN");
}

/* After FSP-S trained the links, before the devices are enumerated */
BOOT_STATE_INIT_ENTRY(BS_DEV_INIT_CHIPS, BS_ON_EXIT, onboard_lan, NULL);

/* Romstage told FSP to turn the controller off */
static void onboard_audio(void *unused)
{
	if (!get_uint_option("onboard_audio", 1))
		DEV_PTR(hda)->enabled = 0;
}

BOOT_STATE_INIT_ENTRY(BS_PRE_DEVICE, BS_ON_ENTRY, onboard_audio, NULL);

/* Memory works, romstage made the LED blink */
static void power_led_steady(void *unused)
{
	set_power_led(POWER_LED_STEADY);
}

BOOT_STATE_INIT_ENTRY(BS_PRE_DEVICE, BS_ON_ENTRY, power_led_steady, NULL);

/* Memory training worked with these settings, so its results can be used again */
static void store_memory_settings(void *unused)
{
	const uint32_t settings = used_memory_settings();

	/* The memory was not trained in this boot */
	if (acpi_is_wakeup_s3())
		return;

	if (get_uint_option(TRAINED_MEMORY_MARKER, 0) != settings &&
	    set_uint_option(TRAINED_MEMORY_MARKER, settings) != CB_SUCCESS)
		printk(BIOS_WARNING, "Could not store the memory settings\n");
}

BOOT_STATE_INIT_ENTRY(BS_PRE_DEVICE, BS_ON_EXIT, store_memory_settings, NULL);

#define TCC_OFFSET_PROGRAMMABLE		BIT(30)	/* MSR_PLATFORM_INFO */
#define TCC_OFFSET_SHIFT		24	/* MSR_TEMPERATURE_TARGET */
#define TCC_OFFSET_MASK			(0x3f << TCC_OFFSET_SHIFT)
#define TCC_OFFSET_LOCK			BIT(31)

/*
 * The common power limit code leaves the limits unlocked if the option was never saved,
 * for example after flashing. This board locks by default.
 */
static void lock_power_limits(void)
{
	msr_t limit;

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

static void cpu_options(void *unused)
{
	const unsigned int limit = get_uint_option("cpu_temp_limit", CPU_TJMAX);
	msr_t msr;

	lock_power_limits();

	/* The SoC code turns turbo on, whatever FSP was told */
	if (!get_uint_option("turbo_mode", 1))
		disable_turbo();

	if (limit < 60 || limit >= CPU_TJMAX)
		return;

	msr = rdmsr(MSR_TEMPERATURE_TARGET);
	if (!(rdmsr(MSR_PLATFORM_INFO).lo & TCC_OFFSET_PROGRAMMABLE) ||
	    (msr.lo & TCC_OFFSET_LOCK)) {
		printk(BIOS_WARNING, "CPU temperature limit cannot be changed\n");
		return;
	}

	printk(BIOS_INFO, "CPU temperature limit: %u C\n", limit);
	msr.lo &= ~TCC_OFFSET_MASK;
	msr.lo |= (CPU_TJMAX - limit) << TCC_OFFSET_SHIFT;
	wrmsr(MSR_TEMPERATURE_TARGET, msr);
}

/* After the system agent init; also runs on S3 resume */
BOOT_STATE_INIT_ENTRY(BS_DEV_INIT, BS_ON_EXIT, cpu_options, NULL);

/*
 * After a CMOS clear, delete the setup options, so that each reads as its default. Boot
 * entries and Secure Boot keys stay: a flat battery looks the same as a CMOS clear. The
 * options of a store that coreboot can't parse already read as their defaults. Some
 * options were already used in this boot, so reboot. Before FSP-S and the devices,
 * so that a bad device option cannot prevent it. The memory training data of this
 * boot is not saved, but the next boot trains again anyway: the stored settings of
 * the last training (TRAINED_MEMORY_MARKER) are deleted too.
 *
 * The RTC power loss is also taken from the power state romstage saved on entry,
 * before FSP-M: the status bit itself may no longer be set by now.
 */
static void clear_options_on_cmos_clear(void *unused)
{
	const struct chipset_power_state *ps = pmc_get_power_state();
	int cleared = 0;

	if (!(read32(pmc_mmio_regs() + GEN_PMCON_B) & RTC_BATTERY_DEAD) &&
	    !(ps && (ps->gen_pmcon_b & RTC_BATTERY_DEAD)))
		return;

	if (CONFIG(USE_UEFI_VARIABLE_STORE))
		cleared = clear_setup_options();

	clrbits8(pmc_mmio_regs() + GEN_PMCON_B, RTC_BATTERY_DEAD);

	if (cleared < 0)
		printk(BIOS_ERR, "CMOS clear: cannot clear the setup options\n");

	if (cleared > 0) {
		printk(BIOS_INFO, "CMOS clear: %d setup options cleared, rebooting\n", cleared);
		full_reset();
	}
}

BOOT_STATE_INIT_ENTRY(BS_PRE_DEVICE, BS_ON_ENTRY, clear_options_on_cmos_clear, NULL);
