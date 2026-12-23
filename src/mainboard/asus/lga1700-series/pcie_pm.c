/* SPDX-License-Identifier: GPL-2.0-only */

#include <baseboard/variant.h>
#include <commonlib/helpers.h>
#include <console/console.h>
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

static bool pcie_pm_enabled(const struct pcie_pm_port *p)
{
	return get_uint_option(p->opt_name, BOARD_PCIE_PM_DEFAULT);
}

/*
 * M.2_1 is on a CPU root port (00:06.0, FSP's index 0), which has to ask the PCH for the
 * clock with CLKREQ# messages. Only on boards that name the clock and the CLKREQ# pad in
 * M2_1_CLK and M2_1_CLKREQ_PAD.
 *
 * The messages hung the TUF GAMING B760M-PLUS D4 and the ROG STRIX B760-I while the virtual
 * GPIOs that carry them did not have their virtual wire messages enabled, unlike under the
 * vendor firmware. With them enabled it works on both, and on the PRIME Z790M-PLUS.
 */
#ifdef M2_1_CLK
#define M2_1_CPU_RP	0

static bool m2_1_pm_enabled(void)
{
	return get_uint_option(M2_1_PM_OPTION, BOARD_PCIE_PM_DEFAULT);
}
#endif

#if ENV_RAMINIT
/*
 * Give the device its own clock, gated by its CLKREQ#, in place of the free-running
 * one. pcie_pm_silicon_init() enables clock PM and L1 substates for the same port.
 */
void pcie_pm_memory_init(FSPM_UPD *memupd)
{
	for (size_t i = 0; i < ARRAY_SIZE(pcie_pm_ports); i++) {
		const struct pcie_pm_port *p = &pcie_pm_ports[i];

		if (!pcie_pm_enabled(p))
			continue;
		/* FSP's clock usage code for a PCH root port is its index */
		memupd->FspmConfig.PcieClkSrcUsage[p->clk] = p->rp;
		memupd->FspmConfig.PcieClkSrcClkReq[p->clk] = p->clk;
		printk(BIOS_INFO, "PCIe PM: %s on, clock %u with CLKREQ# %u\n",
		       p->opt_name, p->clk, p->clk);
	}

#ifdef M2_1_CLK
	if (m2_1_pm_enabled()) {
		/* FSP's clock usage code for a CPU root port is 0x40 + index */
		memupd->FspmConfig.PcieClkSrcUsage[M2_1_CLK] = 0x40 + M2_1_CPU_RP;
		memupd->FspmConfig.PcieClkSrcClkReq[M2_1_CLK] = M2_1_CLK;
		memupd->FspmConfig.CpuPcieRpClockReqMsgEnable[M2_1_CPU_RP] = 1;
		printk(BIOS_INFO, "PCIe PM: " M2_1_PM_OPTION " on, clock %u with CLKREQ# %u, "
		       "CLKREQ# messages\n", M2_1_CLK, M2_1_CLK);
	}
#endif
}

/* After the GPIO table and before FSP-M, which sets up the CPU root ports */
void pcie_pm_configure_pads(void)
{
#ifdef M2_1_CLK
	/* As under the vendor firmware. VGPIO_PCIE_76-79 belong to 00:06.0. */
	static const struct pad_config m2_1_pads[] = {
		_PAD_CFG_STRUCT(M2_1_CLKREQ_PAD, PAD_FUNC(NF1) | PAD_RESET(DEEP) |
				PAD_TRIG(OFF) | PAD_BUF(TX_RX_DISABLE), 0),
		_PAD_CFG_STRUCT(VGPIO_PCIE_76, PAD_FUNC(NF1) | PAD_RESET(PLTRST) |
				PAD_CFG0_NAFVWE_ENABLE, 0),
		_PAD_CFG_STRUCT(VGPIO_PCIE_77, PAD_FUNC(NF1) | PAD_RESET(PLTRST) |
				PAD_CFG0_NAFVWE_ENABLE, 0),
		_PAD_CFG_STRUCT(VGPIO_PCIE_78, PAD_FUNC(NF1) | PAD_RESET(PLTRST) |
				PAD_CFG0_NAFVWE_ENABLE, 0),
		_PAD_CFG_STRUCT(VGPIO_PCIE_79, PAD_FUNC(NF1) | PAD_RESET(PLTRST) |
				PAD_CFG0_NAFVWE_ENABLE, 0),
	};

	if (m2_1_pm_enabled())
		gpio_configure_pads(m2_1_pads, ARRAY_SIZE(m2_1_pads));
#endif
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
 * unless the M.2_1 option gives that port its CLKREQ#.
 */
void pcie_pm_silicon_init(FSP_S_CONFIG *params)
{
	DEV_PTR(pcie5_0)->disable_pcie_l1ss = 1;
	DEV_PTR(pcie4_0)->disable_pcie_l1ss = 1;

#ifdef M2_1_CLK
	if (m2_1_pm_enabled()) {
		DEV_PTR(pcie4_0)->disable_pcie_l1ss = 0;
		params->CpuPcieRpEnableCpm[M2_1_CPU_RP] = 1;
		/*
		 * The SoC code turns these off without PCIEXP_CLK_PM. FSP's default and the
		 * vendor firmware have them on. With them off, the package never went below C3
		 * at idle on the PRIME Z790M-PLUS.
		 */
		params->CpuPcieClockGating[M2_1_CPU_RP] = 1;
		params->CpuPciePowerGating[M2_1_CPU_RP] = 1;
		params->CpuPcieRpL1Substates[M2_1_CPU_RP] = UPD_INDEX(L1_SS_L1_2);
	}
#endif

	for (size_t i = 0; i < ARRAY_SIZE(pcie_pm_ports); i++) {
		const struct pcie_pm_port *p = &pcie_pm_ports[i];

		if (!pcie_pm_enabled(p))
			continue;
		params->PcieRpEnableCpm[p->rp] = 1;
		params->PcieRpL1Substates[p->rp] = UPD_INDEX(L1_SS_L1_2);
		/* FSP undoes the L1 substates if the CLKREQ# is not low */
		if (CONFIG(BOARD_ASUS_LGA1700_CLKREQ_DETECT)) {
			params->PcieRpClkReqDetect[p->rp] = 1;
			printk(BIOS_INFO, "PCIe PM: %s, FSP checks CLKREQ# %u\n",
			       p->opt_name, p->clk);
		}
	}
}
#endif
