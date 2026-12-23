/* SPDX-License-Identifier: GPL-2.0-only */

#include <arch/io.h>
#include <baseboard/variant.h>
#include <console/console.h>
#include <device/device.h>
#include <device/pci_def.h>
#include <device/pci_ids.h>
#include <device/pci_ops.h>
#include <option.h>
#include <soc/ramstage.h>
#include <static.h>
#include <string.h>
#include <timer.h>

/*
 * No clock PM or L1 substates: the slots' CLKREQ# lines are not wired to the PCH. On a
 * B760 board of the same family the series resistors between the M.2 and PCIe slots and
 * the PCH CLKREQ# pins are not fitted, no SRCCLKREQ# pad changes state here, and mapping
 * SRC11 to M.2_1 froze.
 */
void variant_silicon_init_params(FSP_S_CONFIG *params)
{
	/* Vendor firmware had function swap on (RP15 showed up at 1d.0) */
	params->PcieRpFunctionSwap = 0;
	params->CpuPcieRpFunctionSwap = 0;

	/* Only ports 4-7 exist */
	if (get_uint_option("sata_hot_plug", 0))
		memset(&params->SataPortsHotPlug[4], 1, 4);
}

void variant_soc_devices(void)
{
}

/* Temporary addresses for the LAN controller, the same as in the vendor firmware */
#define LAN_TMP_BUS		5
#define LAN_TMP_IO_BASE		0xd000

/* RTL8125 PHY access register: busy/write flag, PHY register / 2, data */
#define RTL_GPHY_OCP		0xb8
#define  RTL_GPHY_OCP_FLAG	BIT(31)
#define RTL_PHY_BMCR		0xa400
#define  BMCR_ANENABLE		BIT(12)
#define  BMCR_PDOWN		BIT(11)

/*
 * Power down the PHY of the RTL8125, like the vendor firmware does when the LAN is
 * off, or the port keeps its link to the switch. Runs before enumeration, so the
 * controller is reached through temporary addresses, which are undone afterwards.
 */
static void lan_phy_power_down(struct device *rp)
{
	const pci_devfn_t lan = PCI_DEV(LAN_TMP_BUS, 0, 0);
	const u32 id = (u32)PCI_DID_REALTEK_8125 << 16 | PCI_VID_REALTEK;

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

/*
 * The vendor firmware cuts the link of the LAN too. The ASMedia controller is behind
 * function 0 of 1c, and without it the OS would not look for the LAN at function 2.
 */
void variant_pcie_devices(void)
{
	if (!get_uint_option("onboard_lan", 1)) {
		lan_phy_power_down(DEV_PTR(pcie_rp3));
		disable_pcie_link(DEV_PTR(pcie_rp3), "Realtek LAN");
	}
	if (!get_uint_option("onboard_asmedia_usb", 1))
		disable_pcie_link(DEV_PTR(pcie_rp1), "ASMedia USB");
}
