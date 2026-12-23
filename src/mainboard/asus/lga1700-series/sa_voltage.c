/* SPDX-License-Identifier: GPL-2.0-only */

#include <baseboard/sa_voltage.h>
#include <cbmem.h>
#include <console/console.h>
#include <cpu/x86/msr.h>
#include <fsp/api.h>
#include <intelblocks/oc_wdt.h>
#include <timer.h>
#include <types.h>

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

/*
 * A fixed voltage in mV, or 0 for the default of the CPU. Only for romstage: FSP-S locks
 * overclocking, and the CPU may not take mailbox commands after that.
 */
static bool set_sa_voltage(unsigned int mv)
{
	const uint32_t val = mv ? OC_FIXED_VOLTAGE | OC_VOLTAGE(mv) : 0;
	uint32_t data = 0, cur;

	/* CPUs that are not made for overclocking may not let the voltage be changed */
	if (!oc_mailbox(OC_GET_CAPABILITIES, &data) || !(data & OC_CAN_SET_VOLTAGE))
		return false;

	if (read_sa_voltage(&cur) && (cur & ~OC_RATIO_MASK) == val)
		return true;

	data = val;
	if (oc_mailbox(OC_WRITE_VOLTAGE, &data) && read_sa_voltage(&data) &&
	    (data & ~OC_RATIO_MASK) == val) {
		printk(BIOS_INFO, "System agent voltage: %u mV (0x%08x -> 0x%08x)\n", mv, cur,
		       data);
		return true;
	}

	printk(BIOS_WARNING, "System agent voltage: could not set %u mV\n", mv);
	return false;
}

void mainboard_set_sa_voltage(FSPM_UPD *memupd)
{
	FSP_M_CONFIG *cfg = &memupd->FspmConfig;
	const unsigned int mv = cfg->SaVoltageMode ? cfg->SaVoltageOverride : 0;

	/*
	 * FSP-M compares the voltage with SaVoltageMode and SaVoltageOverride and only writes if
	 * they differ. It starts the overclocking watchdog of the PCH with 60 seconds when it
	 * does, which is less than memory training can take. That is why the voltage is set here
	 * and not left to FSP-M. SaOcSupport stays off, as it also turns on the overclocking code
	 * for the cores. The CPU may keep the voltage over a reset, so put the default back too.
	 */
	if (set_sa_voltage(mv) || !mv)
		return;

	printk(BIOS_WARNING, "System agent voltage not set, using the default\n");
	cfg->SaVoltageMode = 0;
	cfg->SaVoltageOverride = 0;
	/* The CPU may have taken the voltage even though it could not be confirmed */
	set_sa_voltage(0);
}

/* In case FSP-M has started the watchdog after all: nothing would reload it */
static void stop_oc_watchdog(int unused)
{
	setup_oc_wdt();
}

CBMEM_CREATION_HOOK(stop_oc_watchdog);
