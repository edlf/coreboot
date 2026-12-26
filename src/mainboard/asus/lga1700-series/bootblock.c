/* SPDX-License-Identifier: GPL-2.0-only */

#include <baseboard/power_led.h>
#include <baseboard/qled.h>
#include <baseboard/variant.h>
#include <bootblock_common.h>
#include <bootmode.h>
#include <console/console.h>
#include <device/pnp_ops.h>
#include <superio/nuvoton/common/nuvoton.h>
#include <superio/nuvoton/nct6791d/nct6791d.h>
#include <types.h>

#define SIO_DEV		PNP_DEV(0x2e, 0)
#define SERIAL_DEV	PNP_DEV(0x2e, NCT6791D_SP1)

void bootblock_mainboard_early_init(void)
{
	uint8_t ldn = SIO_GLOBAL;

	/* First, so that it lights up as early as possible */
	if (CONFIG(BOARD_ASUS_LGA1700_SIO_POWER_LED))
		set_power_led(POWER_LED_STEADY);

	nuvoton_pnp_enter_conf_state(SIO_DEV);

	for (size_t i = 0; i < variant_sio_table_size; i++) {
		if (variant_sio_table[i].ldn != ldn) {
			ldn = variant_sio_table[i].ldn;
			pnp_write_config(SIO_DEV, 0x07, ldn);
		}
		pnp_unset_and_set_config(SIO_DEV, variant_sio_table[i].reg,
					 variant_sio_table[i].clear, variant_sio_table[i].set);
	}

	nuvoton_pnp_exit_conf_state(SIO_DEV);

	if (CONFIG(BOARD_ASUS_LGA1700_COM1) && CONFIG(CONSOLE_SERIAL))
		nuvoton_enable_serial(SERIAL_DEV, CONFIG_TTYS0_BASE);
}

void bootblock_mainboard_init(void)
{
	uint8_t id_hi, id_lo;

	/*
	 * smihandler.c keeps the CPU LED off through S3. If the pad was reset anyway, don't
	 * wait for the GPIO table: a resume shows no boot stages.
	 */
	if (CONFIG(BOARD_ASUS_LGA1700_QLED) && platform_is_resuming()) {
		const struct pad_config cpu_led_off = PAD_CFG_GPO(QLED_CPU, 0, PLTRST);

		gpio_configure_pads(&cpu_led_off, 1);
	}

	nuvoton_pnp_enter_conf_state(SIO_DEV);
	id_hi = pnp_read_config(SIO_DEV, 0x20);
	id_lo = pnp_read_config(SIO_DEV, 0x21);
	nuvoton_pnp_exit_conf_state(SIO_DEV);

	/* 0xd42b is an NCT6798D */
	printk(BIOS_INFO, "Super I/O chip ID: 0x%02x%02x\n", id_hi, id_lo);
}
