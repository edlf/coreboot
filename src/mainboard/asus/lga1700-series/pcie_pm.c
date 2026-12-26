/* SPDX-License-Identifier: GPL-2.0-only */

#include <baseboard/variant.h>
#include <cbmem.h>
#include <commonlib/helpers.h>
#include <console/console.h>
#include <delay.h>
#include <gpio.h>
#include <intelblocks/pcie_rp.h>
#include <option.h>
#include <static.h>
#include <types.h>
#include <variant/board.h>

/*
 * PCIe clock power management and L1 substates, with one setup option per device
 * (cfr.c). The variant lists the devices with their PCH root port and clock in
 * PCIE_PM_DEVICES; all others keep a free-running clock.
 *
 * Each entry uses the clock output with the same number as its CLKREQ# (SRCn with
 * SRCCLKREQn#).
 *
 * A device that does not pull its CLKREQ# low would lose its clock, for example behind an
 * adapter that does not connect the signal. So romstage checks the line first, and leaves
 * everything as with the option off if it is high. The vendor's FSP-S has the same check,
 * but by then FSP-M has already tied the clock to CLKREQ#.
 */
struct pcie_pm_port {
	const char *opt_name;	/* Bool setup option, default BOARD_PCIE_PM_DEFAULT */
	uint8_t rp;		/* PCH root port index, from 0 */
	uint8_t clk;		/* Clock output and SRCCLKREQ# number */
};

#define PCIE_PM_PORT(_name, _label, _help, _rp, _clk)	{ #_name, (_rp) - 1, _clk },

static const struct pcie_pm_port pcie_pm_ports[] = {
	PCIE_PM_DEVICES(PCIE_PM_PORT)
};

/*
 * M.2_1 and the x16 slot are on CPU root ports, which have to ask the PCH for the clock
 * with CLKREQ# messages.
 *
 * The messages hung the TUF GAMING B760M-PLUS D4 and the ROG STRIX B760-I while the virtual
 * GPIOs that carry them did not have their virtual wire messages enabled, unlike under the
 * vendor firmware. With them enabled M.2_1 works on both, and on the PRIME Z790M-PLUS. The
 * x16 slot was tested with a card on the ROG STRIX B760-I.
 */
struct cpu_pcie_pm_port {
	const char *opt_name;	/* Bool setup option */
	bool opt_default;
	uint8_t rp;		/* FSP's CPU root port index */
	uint8_t clk;		/* Clock output and SRCCLKREQ# number */
	gpio_t vgpio;		/* First of the port's four virtual GPIOs */
};

#define M2_1_CPU_RP	0	/* 00:06.0 */
#define X16_CPU_RP	1	/* 00:01.0 */

static const struct cpu_pcie_pm_port cpu_pcie_pm_ports[] = {
	{ M2_1_PM_OPTION, BOARD_PCIE_PM_DEFAULT, M2_1_CPU_RP, M2_1_CLK, VGPIO_PCIE_76 },
	{ X16_PM_OPTION, X16_PM_DEFAULT, X16_CPU_RP, X16_CLK, VGPIO_PCIE_64 },
};

/* Clocks gated by their CLKREQ#, one bit each: found by romstage, used by ramstage */
#define CBMEM_ID_PCIE_PM_CLOCKS	0x50504d43

#if ENV_RAMINIT
/* By SRCCLKREQ# number */
static const gpio_t clkreq_pads[] = {
	GPP_D0, GPP_D1, GPP_D2, GPP_D3, GPP_D11, GPP_D12, GPP_D13, GPP_D14,
	GPP_H2, GPP_H3, GPP_H4, GPP_H5, GPP_H6, GPP_H7, GPP_H8, GPP_H9,
	GPP_J8, GPP_J9,
};

static uint32_t gated_clocks;

static void save_gated_clocks(int unused)
{
	uint32_t *clocks = cbmem_add(CBMEM_ID_PCIE_PM_CLOCKS, sizeof(*clocks));

	if (clocks)
		*clocks = gated_clocks;
}

CBMEM_CREATION_HOOK(save_gated_clocks);

/*
 * Devices hold CLKREQ# low from reset until clock PM or L1 substates are turned on. An
 * empty slot reads high. Changes the pad, so this has to run before the GPIO table.
 */
static bool clkreq_is_low(const char *name, unsigned int clk)
{
	gpio_input_pullup(clkreq_pads[clk]);
	udelay(10);
	if (!gpio_get(clkreq_pads[clk]))
		return true;

	printk(BIOS_NOTICE, "PCIe PM: %s: CLKREQ# %u is not low, the clock stays on\n",
	       name, clk);
	return false;
}

static bool pcie_pm_enabled(const struct pcie_pm_port *p)
{
	return get_uint_option(p->opt_name, BOARD_PCIE_PM_DEFAULT);
}

/*
 * Give the device its own clock, gated by its CLKREQ#, in place of the free-running
 * one. pcie_pm_silicon_init() enables clock PM and L1 substates for the same port.
 */
void pcie_pm_memory_init(FSPM_UPD *memupd)
{
	for (size_t i = 0; i < ARRAY_SIZE(pcie_pm_ports); i++) {
		const struct pcie_pm_port *p = &pcie_pm_ports[i];

		if (!pcie_pm_enabled(p) || !clkreq_is_low(p->opt_name, p->clk))
			continue;
		gated_clocks |= BIT(p->clk);
		/* FSP's clock usage code for a PCH root port is its index */
		memupd->FspmConfig.PcieClkSrcUsage[p->clk] = p->rp;
		memupd->FspmConfig.PcieClkSrcClkReq[p->clk] = p->clk;
		printk(BIOS_INFO, "PCIe PM: %s on, clock %u with CLKREQ# %u\n",
		       p->opt_name, p->clk, p->clk);
	}

	for (size_t i = 0; i < ARRAY_SIZE(cpu_pcie_pm_ports); i++) {
		const struct cpu_pcie_pm_port *p = &cpu_pcie_pm_ports[i];

		if (!get_uint_option(p->opt_name, p->opt_default) ||
		    !clkreq_is_low(p->opt_name, p->clk))
			continue;
		gated_clocks |= BIT(p->clk);
		/* FSP's clock usage code for a CPU root port is 0x40 + index */
		memupd->FspmConfig.PcieClkSrcUsage[p->clk] = 0x40 + p->rp;
		memupd->FspmConfig.PcieClkSrcClkReq[p->clk] = p->clk;
		memupd->FspmConfig.CpuPcieRpClockReqMsgEnable[p->rp] = 1;
		printk(BIOS_INFO, "PCIe PM: %s on, clock %u with CLKREQ# %u, CLKREQ# messages\n",
		       p->opt_name, p->clk, p->clk);
	}
}

/* After the GPIO table and before FSP-M, which sets up the CPU root ports */
void pcie_pm_configure_pads(void)
{
	/* As under the vendor firmware */
	for (size_t i = 0; i < ARRAY_SIZE(cpu_pcie_pm_ports); i++) {
		const struct cpu_pcie_pm_port *p = &cpu_pcie_pm_ports[i];
		const struct pad_config clkreq_pad =
			_PAD_CFG_STRUCT(clkreq_pads[p->clk], PAD_FUNC(NF1) | PAD_RESET(DEEP) |
					PAD_TRIG(OFF) | PAD_BUF(TX_RX_DISABLE), 0);

		if (!(gated_clocks & BIT(p->clk)))
			continue;
		gpio_configure_pads(&clkreq_pad, 1);

		for (unsigned int n = 0; n < 4; n++) {
			const struct pad_config vgpio_pad =
				_PAD_CFG_STRUCT(p->vgpio + n, PAD_FUNC(NF1) | PAD_RESET(PLTRST) |
						PAD_CFG0_NAFVWE_ENABLE, 0);

			gpio_configure_pads(&vgpio_pad, 1);
		}
	}
}
#endif

#if ENV_RAMSTAGE
/*
 * Clock PM and L1.1/L1.2 for these PCH root ports only. PCIEXP_L1_SUB_STATE (Kconfig)
 * turns the substates on at both ends of those links: FSP hides the capability of the
 * PCH root ports where they stay disabled.
 *
 * That is not known for the CPU root ports, and the one of M.2_1 has the capability on
 * the PRIME Z790M-PLUS. Their clocks are free-running, so keep coreboot from using it
 * unless romstage gave that port its CLKREQ#.
 */
void pcie_pm_silicon_init(FSP_S_CONFIG *params)
{
	const uint32_t *clocks = cbmem_find(CBMEM_ID_PCIE_PM_CLOCKS);
	const uint32_t gated_clocks = clocks ? *clocks : 0;

	struct device *const cpu_ports[] = {
		[M2_1_CPU_RP]	= DEV_PTR(pcie4_0),
		[X16_CPU_RP]	= DEV_PTR(pcie5_0),
	};

	for (size_t i = 0; i < ARRAY_SIZE(cpu_pcie_pm_ports); i++) {
		const struct cpu_pcie_pm_port *p = &cpu_pcie_pm_ports[i];
		const bool gated = gated_clocks & BIT(p->clk);

		cpu_ports[p->rp]->disable_pcie_l1ss = !gated;
		if (!gated)
			continue;
		params->CpuPcieRpEnableCpm[p->rp] = 1;
		/*
		 * The SoC code turns these off without PCIEXP_CLK_PM. FSP's default and the
		 * vendor firmware have them on. With them off, the package never went below C3
		 * at idle on the PRIME Z790M-PLUS.
		 */
		params->CpuPcieClockGating[p->rp] = 1;
		params->CpuPciePowerGating[p->rp] = 1;
		params->CpuPcieRpL1Substates[p->rp] = UPD_INDEX(L1_SS_L1_2);
	}

	for (size_t i = 0; i < ARRAY_SIZE(pcie_pm_ports); i++) {
		const struct pcie_pm_port *p = &pcie_pm_ports[i];

		if (!(gated_clocks & BIT(p->clk)))
			continue;
		params->PcieRpEnableCpm[p->rp] = 1;
		params->PcieRpL1Substates[p->rp] = UPD_INDEX(L1_SS_L1_2);
	}
}
#endif
