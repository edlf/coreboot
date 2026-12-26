/* SPDX-License-Identifier: GPL-2.0-only */

#include <baseboard/variant.h>

#include "gpio.h"

const struct mb_cfg variant_mem_config = {
	.type = MEM_TYPE_DDR4,
	/* 4 DIMM slots */
	.UserBd = BOARD_TYPE_DESKTOP_2DPC,
	/* The SoC code always writes these; the values are the FSP-M defaults */
	.ect = true,
	.LpDdrDqDqsReTraining = 1,

	.ddr_config = {
		.dq_pins_interleaved = true,
	},
};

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
