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
	 * PCH root port function swap stays at the FSP default (on), as on the ROG STRIX
	 * B760-I: FSP removes empty root ports, so without the swap a device behind
	 * another function of the same slot could lack a function 0, and the OS would not
	 * find it. coreboot follows the moved ports (pcie_rp_update_devicetree).
	 */

	/* SATA6G_1-4 are ports 4-7 */
	if (get_uint_option("sata_hot_plug", 0))
		memset(params->SataPortsHotPlug, 1, sizeof(params->SataPortsHotPlug));
}

/*
 * LAN and SATA: functions of the PCH; with the device gone the SoC code sets FSP-S
 * PchLanEnable or SataEnable off. Wi-Fi: the same with CnviMode (and CnviBtCore), for a
 * CNVi module in the M.2 Wi-Fi slot; a PCIe card there is handled below.
 */
void variant_soc_devices(void)
{
	if (!get_uint_option("onboard_lan", 1))
		DEV_PTR(gbe)->enabled = 0;
	if (!get_uint_option("onboard_sata", 1))
		DEV_PTR(sata)->enabled = 0;
	if (!get_uint_option("onboard_wifi", 1))
		DEV_PTR(cnvi_wifi)->enabled = 0;
}

void variant_pcie_devices(void)
{
	/* A PCIe Wi-Fi card in the M.2 Wi-Fi slot */
	if (!get_uint_option("onboard_wifi", 1))
		disable_pcie_link(DEV_PTR(pcie_rp4), "M.2 Wi-Fi slot");
}
