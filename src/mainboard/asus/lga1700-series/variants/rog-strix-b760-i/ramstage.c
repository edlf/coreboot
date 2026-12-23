/* SPDX-License-Identifier: GPL-2.0-only */

#include <baseboard/variant.h>
#include <device/device.h>
#include <option.h>
#include <soc/ramstage.h>
#include <static.h>
#include <string.h>

void variant_silicon_init_params(FSP_S_CONFIG *params)
{
	/*
	 * Bluetooth of the M.2 Wi-Fi slot. A CNVi module has it in the PCH (CNVi BT core);
	 * a PCIe card puts it on USB2 port HS14 (usb2_ports[13]).
	 */
	if (!get_uint_option("onboard_bluetooth", 1)) {
		params->CnviBtCore = 0;
		params->PortUsb20Enable[13] = 0;
	}

	/*
	 * PCH root port function swap stays at the FSP default (on), as in the vendor
	 * firmware: FSP removes empty root ports, and RP1 (1c.0) is empty here, so
	 * without the swap the LAN at 1c.2 would have no function 0 and the OS would
	 * not find it. coreboot follows the moved ports (pcie_rp_update_devicetree).
	 */

	/* Which of the 8 ports are wired is not known yet */
	if (get_uint_option("sata_hot_plug", 0))
		memset(params->SataPortsHotPlug, 1, sizeof(params->SataPortsHotPlug));
}

/*
 * With the CNVi device gone the SoC code sets FSP-S CnviMode (and CnviBtCore) off, for
 * a CNVi module in the M.2 Wi-Fi slot; a PCIe card there is handled below.
 */
void variant_soc_devices(void)
{
	if (!get_uint_option("onboard_wifi", 1))
		DEV_PTR(cnvi_wifi)->enabled = 0;
}

/*
 * How the vendor firmware turns the Intel I226 off is only partly known (it cuts the link
 * too); with the link down the controller is gone for the OS.
 */
void variant_pcie_devices(void)
{
	if (!get_uint_option("onboard_lan", 1))
		disable_pcie_link(DEV_PTR(pcie_rp3), "Intel LAN");
	/* A PCIe Wi-Fi card in the M.2 Wi-Fi slot */
	if (!get_uint_option("onboard_wifi", 1))
		disable_pcie_link(DEV_PTR(pcie_rp4), "M.2 Wi-Fi slot");
}
