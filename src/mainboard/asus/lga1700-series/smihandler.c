/* SPDX-License-Identifier: GPL-2.0-only */

#include <acpi/acpi.h>
#include <arch/io.h>
#include <baseboard/erp_options.h>
#include <baseboard/pch_power_led.h>
#include <baseboard/power_led.h>
#include <baseboard/qled.h>
#include <commonlib/bsd/bcd.h>
#include <console/console.h>
#include <cpu/x86/smm.h>
#include <delay.h>
#include <device/mmio.h>
#include <device/pnp_ops.h>
#include <intelblocks/pmclib.h>
#include <option.h>
#include <pc80/mc146818rtc.h>
#include <soc/iomap.h>
#include <soc/pm.h>
#include <soc/pmc.h>
#include <superio/nuvoton/common/nuvoton.h>
#include <variant/board.h>

#define STANDBY_DEV	PNP_DEV(0x2e, 0x12)
#define ACPI_DEV	PNP_DEV(0x2e, 0x0a)
#define HWM_DEV		PNP_DEV(0x2e, 0x0b)
#define DEEP_SLEEP_DEV	PNP_DEV(0x2e, 0x16)

/*
 * ErP: let the Super I/O enter Deep S5, where it cuts the standby power and waits
 * for the power button. The registers and their order are from the vendor SMM module
 * d36ddd2d-1c66-4210-b77a-2fd9f920e51f, which does the same with "ErP Ready" on.
 * Most of them already have these values. bootblock.c turns deep sleep off again.
 */
static void enter_deep_sleep(u8 slp_typ)
{
#ifdef BOARD_USB_STANDBY_OFF_PIN
	/* First, and with the delay, as in the vendor module. gpio.h sets it back on each boot. */
	const struct pad_config usb_off = PAD_CFG_GPO(BOARD_USB_STANDBY_OFF_PIN, 1, RSMRST);

	gpio_configure_pads(&usb_off, 1);
	mdelay(1);
#endif

	nuvoton_pnp_enter_conf_state(DEEP_SLEEP_DEV);

	pnp_set_logical_device(STANDBY_DEV);
	pnp_unset_and_set_config(STANDBY_DEV, 0xe2, 0, BIT(3));

	/* Only done for S5 */
	if (slp_typ == ACPI_S5) {
		pnp_set_logical_device(HWM_DEV);
		pnp_unset_and_set_config(HWM_DEV, 0xf6, BIT(3), 0x07);
	}

	pnp_set_logical_device(ACPI_DEV);
	pnp_unset_and_set_config(ACPI_DEV, 0xf0, 0xe0, 0);

	pnp_set_logical_device(DEEP_SLEEP_DEV);
	pnp_unset_and_set_config(DEEP_SLEEP_DEV, 0x30, 0, BIT(0));	/* Deep S5 on */
	pnp_write_config(DEEP_SLEEP_DEV, 0xe2, 0x05);
	pnp_unset_and_set_config(DEEP_SLEEP_DEV, 0x30, BIT(1), 0);	/* Deep S3 off */

	pnp_set_logical_device(ACPI_DEV);
	pnp_unset_and_set_config(ACPI_DEV, 0xee, BIT(5), 0);

	nuvoton_pnp_exit_conf_state(DEEP_SLEEP_DEV);
}

static unsigned int erp_option(void)
{
	if (!CONFIG(BOARD_ASUS_LGA1700_ERP))
		return ERP_DISABLED;
	return get_uint_option("erp_ready", ERP_S4_S5);
}

/*
 * PLTRST# resets the pad of the CPU LED when the board wakes from S3, and the LED lights
 * up. With DEEP the pad stays low. Only for S3: after S4 and S5, the LED is the first boot
 * stage again. The GPIO table in romstage goes back to PLTRST.
 */
static void keep_cpu_led_off(void)
{
	const struct pad_config cpu_led_off = PAD_CFG_GPO(QLED_CPU, 0, DEEP);

	gpio_configure_pads(&cpu_led_off, 1);
}

void mainboard_smi_sleep(u8 slp_typ)
{
	unsigned int erp;

	if (CONFIG(BOARD_ASUS_LGA1700_QLED) && slp_typ == ACPI_S3)
		keep_cpu_led_off();

	if (CONFIG(BOARD_ASUS_LGA1700_PCH_POWER_LED)) {
		if (slp_typ == ACPI_S3)
			pch_power_led_blink();
		else if (slp_typ == ACPI_S4 || slp_typ == ACPI_S5)
			pch_power_led_off();
	}

	if (CONFIG(BOARD_ASUS_LGA1700_SIO_POWER_LED) && slp_typ == ACPI_S3)
		set_power_led(POWER_LED_S3);	/* bootblock.c makes it steady again */

	if (slp_typ != ACPI_S4 && slp_typ != ACPI_S5)
		return;

	erp = erp_option();
	if (erp == ERP_S4_S5 || (erp == ERP_S5 && slp_typ == ACPI_S5))
		enter_deep_sleep(slp_typ);
}

/* Status bits of GEN_PMCON_A that are cleared by writing 1; coreboot reads them on boot */
#define GEN_PMCON_A_STATUS	(GBL_RST_STS | MS4V | SUS_PWR_FLR | PWR_FLR | HOST_RST_STS)

/*
 * Wake by WAKE#, a PCIe PME message or the LAN, like "Power On By PCI-E" in the vendor
 * SMM module 3f78cb8d-72ee-414e-b023-daca003efcde. The Intel I219-V is a function of the
 * PCH and signals its PME as PME_B0, which the vendor module also unmasks in S5 on the
 * boards that have it (PME_B0_S5_DIS). The SoC code turned all GPEs off.
 */
static void wake_on_pcie(bool enable)
{
	const uint16_t pm1_en = pmc_read_pm1_enable();
	const bool gbe = CONFIG(BOARD_ASUS_LGA1700_PCH_GBE);

	if (!enable) {
		pmc_enable_pm1(pm1_en | PCIEXPWAK_DIS);
		pmc_disable_std_gpe(PCI_EXP_EN | PME_EN | (gbe ? PME_B0_EN : 0));
		if (gbe)
			clrsetbits32(pmc_mmio_regs() + GEN_PMCON_A, GEN_PMCON_A_STATUS,
				     PME_B0_S5_DIS);
		clrbits32(pmc_mmio_regs() + GEN_PMCON_B, WOL_EN_OVRD);
		return;
	}

	if (gbe)
		clrbits32(pmc_mmio_regs() + GEN_PMCON_A, GEN_PMCON_A_STATUS | PME_B0_S5_DIS);
	setbits32(pmc_mmio_regs() + GEN_PMCON_B, WOL_EN_OVRD);
	/* Old events would turn the board on again right away */
	outw(PCIEXPWAK_STS, ACPI_BASE_ADDRESS + PM1_STS);
	outl(PCI_EXP_STS | PME_STS | (gbe ? PME_B0_STS : 0),
	     ACPI_BASE_ADDRESS + GPE0_STS(GPE_STD));
	pmc_enable_std_gpe(PCI_EXP_EN | PME_EN | (gbe ? PME_B0_EN : 0));
	pmc_enable_pm1(pm1_en & ~PCIEXPWAK_DIS);
}

/* Set the RTC alarm to the same time every day */
static void wake_daily(unsigned int hour, unsigned int minute)
{
	const uint16_t pm1_en = pmc_read_pm1_enable();
	const uint8_t control = cmos_read(RTC_CONTROL);

	if ((pm1_en & RTC_EN) && (control & RTC_AIE)) {
		printk(BIOS_INFO, "RTC: keeping the wake time of the OS\n");
		return;
	}

	if (hour > 23 || minute > 59 || !(control & RTC_24H))
		return;

	if (!(control & RTC_DM_BINARY)) {
		hour = bin2bcd(hour);
		minute = bin2bcd(minute);
	}

	cmos_write(0, RTC_CLK_SECOND_ALARM);
	cmos_write(minute, RTC_CLK_MINUTE_ALARM);
	cmos_write(hour, RTC_CLK_HOUR_ALARM);
	/* Day of month 0 is every day; the other bits of this register are status */
	cmos_write(0, RTC_DATE_ALARM);

	/* Reading the flags clears an old alarm */
	cmos_read(RTC_INTR_FLAGS);
	cmos_write(control | RTC_AIE, RTC_CONTROL);
	outw(RTC_STS, ACPI_BASE_ADDRESS + PM1_STS);
	pmc_enable_pm1(pm1_en | RTC_EN);
}

/* The last step before the board powers off */
void mainboard_smi_sleep_finalize(u8 slp_typ)
{
	/* In S3 the OS decides. With ErP there is no standby power to wake up. */
	if ((slp_typ != ACPI_S4 && slp_typ != ACPI_S5) ||
	    erp_option() != ERP_DISABLED)
		return;

	wake_on_pcie(get_uint_option("wake_on_lan", 0));

	if (get_uint_option("wake_timer", 0))
		wake_daily(get_uint_option("wake_hour", 8), get_uint_option("wake_minute", 0));
}
