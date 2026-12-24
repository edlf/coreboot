/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef BASEBOARD_VARIANT_H
#define BASEBOARD_VARIANT_H

#include <rules.h>
#include <types.h>

/*
 * What each variant provides. The fan headers, onboard devices and names used by the
 * setup menu are in its include/variant/board.h.
 */

/* pcie_pm.c and cfr.c. Off by default: L1.2 is not tested on the x16 slot yet. */
#define X16_PM_OPTION	"pcie_pm_x16"
#define X16_PM_DEFAULT	false

/* bootblock.c: Super I/O setup, bits to clear and to set, in this order */
#define SIO_GLOBAL	0xff	/* Global registers, no logical device */

struct sio_reg {
	uint8_t ldn;
	uint8_t reg;
	uint8_t clear;
	uint8_t set;
};

extern const struct sio_reg variant_sio_table[];
extern const size_t variant_sio_table_size;

#if ENV_RAMINIT
#include <soc/meminit.h>
#include <soc/romstage.h>

/* romstage.c */
extern const struct mb_cfg variant_mem_config;
extern const struct mem_spd variant_spd_info;

/* FSP-M settings only this board needs; runs before memcfg_init() */
void variant_memory_init_params(FSPM_UPD *memupd);
void variant_configure_gpio_pads(void);

/* pcie_pm.c */
void pcie_pm_memory_init(FSPM_UPD *memupd);
void pcie_pm_configure_pads(void);
#endif

#if ENV_RAMSTAGE
#include <device/device.h>
#include <soc/ramstage.h>

/* ramstage.c */
void variant_silicon_init_params(FSP_S_CONFIG *params);
/* Turn off devices of the SoC by setup option, before FSP-S */
void variant_soc_devices(void);
/* Turn off PCIe devices by setup option, after FSP-S and before enumeration */
void variant_pcie_devices(void);

/* pcie_pm.c */
void pcie_pm_silicon_init(FSP_S_CONFIG *params);

/* mainboard.c */
void disable_pcie_link(struct device *rp, const char *name);
#endif

#endif /* BASEBOARD_VARIANT_H */
