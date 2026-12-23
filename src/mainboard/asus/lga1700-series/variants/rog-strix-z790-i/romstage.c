/* SPDX-License-Identifier: GPL-2.0-only */

#include <baseboard/variant.h>

#include "gpio.h"

const struct mb_cfg variant_mem_config = {
	.type = MEM_TYPE_DDR5,
	/* Two DDR5 slots, DIMM_A1 and DIMM_B1: one per channel */
	.UserBd = BOARD_TYPE_DESKTOP_1DPC,

	/* The SoC code always writes these; the values are the FSP-M defaults */
	.ect = true,
	.LpDdrDqDqsReTraining = 1,

	.ddr_config = {
		.dq_pins_interleaved = true,
	},
};

/* SPD hub addresses as on the ROG STRIX B760-I (same slots); not yet seen on this board */
const struct mem_spd variant_spd_info = {
	.topo = MEM_TOPO_DIMM_MODULE,
	.smbus = {
		[0] = {
			.addr_dimm[0] = 0x50,
		},
		[1] = {
			.addr_dimm[0] = 0x52,
		},
	},
};

void variant_memory_init_params(FSPM_UPD *memupd)
{
}

void variant_configure_gpio_pads(void)
{
	gpio_configure_pads(gpio_table, ARRAY_SIZE(gpio_table));
}
