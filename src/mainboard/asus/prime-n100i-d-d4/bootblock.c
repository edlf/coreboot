/* SPDX-License-Identifier: GPL-2.0-only */

#include <bootblock_common.h>
#include <commonlib/helpers.h>
#include <device/pnp_ops.h>
#include <superio/nuvoton/common/nuvoton.h>

/* The board has an NCT6798D; the NCT6791D is register compatible here. */
#include <superio/nuvoton/nct6791d/nct6791d.h>

#include "sio_init.h"

#define SERIAL_DEV	PNP_DEV(0x2e, NCT6791D_SP1)

void bootblock_mainboard_early_init(void)
{
	nuvoton_pnp_enter_conf_state(SERIAL_DEV);
	for (size_t i = 0; i < ARRAY_SIZE(sio_init); i++)
		pnp_unset_and_set_config(SERIAL_DEV, sio_init[i].reg,
					 (uint8_t)~sio_init[i].keep, sio_init[i].set);
	nuvoton_pnp_exit_conf_state(SERIAL_DEV);

	/* COM1 */
	if (CONFIG(CONSOLE_SERIAL))
		nuvoton_enable_serial(SERIAL_DEV, CONFIG_TTYS0_BASE);
}
