/* SPDX-License-Identifier: GPL-2.0-only */

#include <acpi/acpi.h>
#include <arch/io.h>
#include <commonlib/bsd/bcd.h>
#include <console/console.h>
#include <cpu/x86/smm.h>
#include <device/mmio.h>
#include <device/pnp_ops.h>
#include <intelblocks/pmclib.h>
#include <option.h>
#include <pc80/mc146818rtc.h>
#include <soc/iomap.h>
#include <soc/pm.h>
#include <soc/pmc.h>
#include <superio/nuvoton/common/nuvoton.h>

#include "options.h"
#include "power_led.h"

#define STANDBY_DEV	PNP_DEV(0x2e, 0x12)
#define ACPI_DEV	PNP_DEV(0x2e, 0x0a)
#define DEEP_SLEEP_DEV	PNP_DEV(0x2e, 0x16)

/*
 * ErP: let the Super I/O enter Deep S5, where it cuts the standby power and waits
 * for the power button. The registers and their order are from the vendor SMM module
 * d36ddd2d-1c66-4210-b77a-2fd9f920e51f, which does the same with "ErP Ready" on.
 * Most of them already have these values. sio_init.h turns deep sleep off again.
 */
static void enter_deep_sleep(void)
{
	nuvoton_pnp_enter_conf_state(DEEP_SLEEP_DEV);

	pnp_set_logical_device(STANDBY_DEV);
	pnp_unset_and_set_config(STANDBY_DEV, 0xe2, 0, BIT(3));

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

void mainboard_smi_sleep(u8 slp_typ)
{
	unsigned int erp;

	if (slp_typ == ACPI_S3) {
		set_power_led(POWER_LED_S3);
		return;
	}

	erp = get_uint_option("erp_ready", ERP_S4_S5);
	if ((slp_typ == ACPI_S4 && erp == ERP_S4_S5) ||
	    (slp_typ == ACPI_S5 && (erp == ERP_S4_S5 || erp == ERP_S5)))
		enter_deep_sleep();
}

/*
 * Wake by WAKE# or a PCIe PME message, like "Power On By PCI-E" in the vendor SMM
 * module 3f78cb8d-72ee-414e-b023-daca003efcde. The SoC code turned all GPEs off.
 */
static void wake_on_pcie(bool enable)
{
	const uint16_t pm1_en = pmc_read_pm1_enable();

	if (!enable) {
		pmc_enable_pm1(pm1_en | PCIEXPWAK_DIS);
		pmc_disable_std_gpe(PCI_EXP_EN | PME_EN);
		clrbits32(pmc_mmio_regs() + GEN_PMCON_B, WOL_EN_OVRD);
		return;
	}

	setbits32(pmc_mmio_regs() + GEN_PMCON_B, WOL_EN_OVRD);
	/* Old events would turn the board on again right away */
	outw(PCIEXPWAK_STS, ACPI_BASE_ADDRESS + PM1_STS);
	outl(PCI_EXP_STS | PME_STS, ACPI_BASE_ADDRESS + GPE0_STS(GPE_STD));
	pmc_enable_std_gpe(PCI_EXP_EN | PME_EN);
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
	    get_uint_option("erp_ready", ERP_S4_S5) != ERP_DISABLED)
		return;

	wake_on_pcie(get_uint_option("wake_on_lan", 0));

	if (get_uint_option("wake_timer", 0))
		wake_daily(get_uint_option("wake_hour", 8), get_uint_option("wake_minute", 0));
}
