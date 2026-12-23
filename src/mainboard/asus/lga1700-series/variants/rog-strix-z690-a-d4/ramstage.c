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
	 * root ports, and nothing is known to be on RP1 (1c.0), so without the swap the
	 * LAN at 1c.3 would have no function 0 and the OS would not find it. The same
	 * goes for M.2_2 at 1b.4 and M.2_4 at 1d.4. coreboot follows the moved ports
	 * (pcie_rp_update_devicetree).
	 */

	/* SATA6G_1-4 are ports 4-7 */
	if (get_uint_option("sata_hot_plug", 0))
		memset(&params->SataPortsHotPlug[4], 1, 4);
}

/* With the CNVi device gone the SoC code sets FSP-S CnviMode (and CnviBtCore) off */
void variant_soc_devices(void)
{
	if (!get_uint_option("onboard_wifi", 1))
		DEV_PTR(cnvi_wifi)->enabled = 0;
}

/*
 * How the vendor firmware turns the Intel I225 off is not known; with the link down the
 * controller is gone for the OS.
 */
void variant_pcie_devices(void)
{
	if (!get_uint_option("onboard_lan", 1))
		disable_pcie_link(DEV_PTR(pcie_rp4), "Intel LAN");
	if (!get_uint_option("onboard_sata_asmedia", 1))
		disable_pcie_link(DEV_PTR(pcie_rp2), "SATA6G_E controller");
}
