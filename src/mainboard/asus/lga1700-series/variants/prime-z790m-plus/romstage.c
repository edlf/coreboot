/* SPDX-License-Identifier: GPL-2.0-only */

#include <baseboard/variant.h>

#include "gpio.h"

const struct mb_cfg variant_mem_config = {
	.type = MEM_TYPE_DDR5,
	/* Four DDR5 slots, DIMM_A1/A2 and DIMM_B1/B2: two per channel */
	.UserBd = BOARD_TYPE_DESKTOP_2DPC,

	/* The SoC code always writes these; the values are the FSP-M defaults */
	.ect = true,
	.LpDdrDqDqsReTraining = 1,

	.ddr_config = {
		.dq_pins_interleaved = true,
	},
};

/*
 * SPD hub addresses: with one module per channel, i2cdetect shows 0x51 and 0x53, the second
 * slot of each. 0x50 and 0x52 are the usual ones for the first slots, not seen with a module.
 */
const struct mem_spd variant_spd_info = {
	.topo = MEM_TOPO_DIMM_MODULE,
	.smbus = {
		[0] = {
			.addr_dimm[0] = 0x50,
			.addr_dimm[1] = 0x51,
		},
		[1] = {
			.addr_dimm[0] = 0x52,
			.addr_dimm[1] = 0x53,
		},
	},
};

void variant_memory_init_params(FSPM_UPD *memupd)
{
	memupd->FspmConfig.PchHdaSdiEnable[0] = 1;
}

void variant_configure_gpio_pads(void)
{
	gpio_configure_pads(gpio_table, ARRAY_SIZE(gpio_table));
}
