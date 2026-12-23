/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef BASEBOARD_POWER_LED_H
#define BASEBOARD_POWER_LED_H

#include <device/pnp_ops.h>
#include <superio/nuvoton/common/nuvoton.h>
#include <types.h>

/*
 * The power LED is on GP73 of the NCT6798D, in the pin's multi-function mode. LDN 0x12
 * CR E4 selects the pattern: 0 is steady on, 1 the fastest blink, higher values are
 * slower. The vendor firmware uses 0 at boot (PEIM aeb3be1a-b3ee-4e01-814c-73fd43505e28)
 * and 4 in S3 (SMM module 3f78cb8d-72ee-414e-b023-daca003efcde). On the PRIME Z790M-PLUS it
 * uses 2 during memory init (PEIM 9ac72249-234e-4ca9-a372-35c8184c44c5, option "Q-LED Core").
 *
 * S3 deliberately uses 5 here, for a slightly slower blink than the vendor's. This is only
 * a matter of looks: the hardware takes either value.
 */
enum power_led_pattern {
	POWER_LED_STEADY	= 0,
	POWER_LED_MEMORY_INIT	= 2,
	POWER_LED_S3		= 5,
};

#define POWER_LED_GPIO_DEV	PNP_DEV(0x2e, 0x07)
#define POWER_LED_PATTERN_DEV	PNP_DEV(0x2e, 0x12)
#define POWER_LED_PIN		BIT(3)

/* The order is the one of the vendor PEIM: the pin is switched over last */
static inline void set_power_led(enum power_led_pattern pattern)
{
	nuvoton_pnp_enter_conf_state(POWER_LED_GPIO_DEV);

	pnp_set_logical_device(POWER_LED_GPIO_DEV);
	pnp_unset_and_set_config(POWER_LED_GPIO_DEV, 0x30, 0, BIT(0));	/* GPIO group on */
	pnp_unset_and_set_config(POWER_LED_GPIO_DEV, 0xf5, POWER_LED_PIN, 0);	/* data */
	pnp_unset_and_set_config(POWER_LED_GPIO_DEV, 0xf4, POWER_LED_PIN, 0);	/* output */

	pnp_set_logical_device(POWER_LED_PATTERN_DEV);
	pnp_unset_and_set_config(POWER_LED_PATTERN_DEV, 0xe4, 0x0f, pattern);

	pnp_set_logical_device(POWER_LED_GPIO_DEV);
	pnp_unset_and_set_config(POWER_LED_GPIO_DEV, 0xf8, 0, POWER_LED_PIN);	/* multi-function */

	nuvoton_pnp_exit_conf_state(POWER_LED_GPIO_DEV);
}

#endif /* BASEBOARD_POWER_LED_H */
