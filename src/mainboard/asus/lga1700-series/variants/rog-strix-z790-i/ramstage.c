/* SPDX-License-Identifier: GPL-2.0-only */

#include <baseboard/variant.h>
#include <device/device.h>
#include <option.h>
#include <soc/ramstage.h>
#include <static.h>
#include <string.h>

void variant_silicon_init_params(FSP_S_CONFIG *params)
{
	/* The part of the CNVi module in the PCH */
	if (!get_uint_option("onboard_bluetooth", 1))
		params->CnviBtCore = 0;

	/*
	 * PCH root port function swap stays at the FSP default (on): FSP removes empty
	 * root ports, and RP1 (1c.0) may be empty, so without the swap the LAN at 1c.1
	 * and the Thunderbolt controller at 1c.4 would have no function 0 and the OS
	 * would not find them. coreboot follows the moved ports
	 * (pcie_rp_update_devicetree).
	 */

	/* SATA6G_1 and SATA6G_2 are ports 4 and 5 */
	if (get_uint_option("sata_hot_plug", 0))
		memset(&params->SataPortsHotPlug[4], 1, 2);
}

/* With the CNVi device gone the SoC code sets FSP-S CnviMode (and CnviBtCore) off */
void variant_soc_devices(void)
{
	if (!get_uint_option("onboard_wifi", 1))
		DEV_PTR(cnvi_wifi)->enabled = 0;
}

/*
 * How the vendor firmware turns the Intel I226 off is not known; with the link down the
 * controller is gone for the OS.
 */
void variant_pcie_devices(void)
{
	if (!get_uint_option("onboard_lan", 1))
		disable_pcie_link(DEV_PTR(pcie_rp2), "Intel LAN");
}
