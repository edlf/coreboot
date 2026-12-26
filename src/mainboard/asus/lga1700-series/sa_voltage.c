/* SPDX-License-Identifier: GPL-2.0-only */

#include <baseboard/sa_voltage.h>
#include <cbmem.h>
#include <console/console.h>
#include <cpu/x86/msr.h>
#include <fsp/api.h>
#include <intelblocks/oc_wdt.h>
#include <timer.h>
#include <types.h>

/*
 * What the vendor firmware uses for DDR4-3600 in gear 2 on the ROG STRIX Z690-A D4. FSP picks
 * gear 2 above 3200 MT/s. Without this it stays at the default of the CPU with XMP too.
 */
#define XMP_SA_MV		1100

/* The overclocking mailbox of the CPU: data in the low half, command in the high half */
#define MSR_OC_MAILBOX		0x150
#define  OC_BUSY		BIT(31)
#define  OC_STATUS_MASK		0xff
#define  OC_DOMAIN_SA		(4 << 8)
#define  OC_GET_CAPABILITIES	(0x01 | OC_DOMAIN_SA)
#define   OC_CAN_SET_VOLTAGE	BIT(9)
#define  OC_READ_VOLTAGE	(0x10 | OC_DOMAIN_SA)
#define  OC_WRITE_VOLTAGE	(0x11 | OC_DOMAIN_SA)
#define   OC_FIXED_VOLTAGE	BIT(20)
#define   OC_VOLTAGE(_mv)	(DIV_ROUND_CLOSEST((_mv) * 1024, 1000) << 8)
#define   OC_RATIO_MASK		0xff
#define OC_TIMEOUT_US		1000

static bool oc_mailbox_idle(void)
{
	return wait_us(OC_TIMEOUT_US, !(rdmsr(MSR_OC_MAILBOX).hi & OC_BUSY)) > 0;
}

static bool oc_mailbox(uint32_t command, uint32_t *data)
{
	msr_t msr = { .lo = *data, .hi = command | OC_BUSY };

	if (!oc_mailbox_idle())
		return false;
	wrmsr(MSR_OC_MAILBOX, msr);
	if (!oc_mailbox_idle())
		return false;

	msr = rdmsr(MSR_OC_MAILBOX);
	*data = msr.lo;
	return !(msr.hi & OC_STATUS_MASK);
}

static bool read_sa_voltage(uint32_t *data)
{
	*data = 0;
	return oc_mailbox(OC_READ_VOLTAGE, data);
}

/* A fixed voltage in mV, or 0 for the default of the CPU */
static bool set_sa_voltage(unsigned int mv)
{
	const uint32_t val = mv ? OC_FIXED_VOLTAGE | OC_VOLTAGE(mv) : 0;
	uint32_t data = 0, cur;

	if (!oc_mailbox(OC_GET_CAPABILITIES, &data) || !(data & OC_CAN_SET_VOLTAGE) ||
	    !read_sa_voltage(&cur))
		return false;

	if ((cur & ~OC_RATIO_MASK) == val)
		return true;

	data = val;
	if (!oc_mailbox(OC_WRITE_VOLTAGE, &data) || !read_sa_voltage(&data))
		return false;

	printk(BIOS_INFO, "System agent voltage: %u mV (0x%08x -> 0x%08x)\n", mv, cur, data);
	return (data & ~OC_RATIO_MASK) == val;
}

void mainboard_set_sa_voltage(FSPM_UPD *memupd)
{
	FSP_M_CONFIG *cfg = &memupd->FspmConfig;

	/* The CPU may keep the voltage over a reset, so put it back without XMP */
	if (!cfg->SpdProfileSelected) {
		set_sa_voltage(0);
		return;
	}

	if (!set_sa_voltage(XMP_SA_MV)) {
		printk(BIOS_WARNING, "System agent voltage not set, XMP uses the default\n");
		return;
	}

	/*
	 * FSP-M compares the voltage with these and only writes if they differ. It starts the
	 * overclocking watchdog of the PCH with 60 seconds when it does, which is less than
	 * memory training can take. That is why the voltage is set here and not left to FSP-M.
	 * SaOcSupport stays off, as it also turns on the overclocking code for the cores.
	 */
	cfg->SaVoltageMode = 1;
	cfg->SaVoltageOverride = XMP_SA_MV;
}

/* In case FSP-M has started the watchdog after all: nothing would reload it */
static void stop_oc_watchdog(int unused)
{
	setup_oc_wdt();
}

CBMEM_CREATION_HOOK(stop_oc_watchdog);
