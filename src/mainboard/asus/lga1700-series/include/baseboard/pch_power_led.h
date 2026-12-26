/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef BASEBOARD_PCH_POWER_LED_H
#define BASEBOARD_PCH_POWER_LED_H

#include <gpio.h>
#include <intelblocks/pcr.h>
#include <soc/pcr_ids.h>

/*
 * The power LED is on GPP_E14 of the PCH. The pin is pulled up on the board: as an input
 * the LED is steady on, which is how gpio.h leaves it on every boot and on S3 resume. Pin,
 * register and values are from the vendor SMM module 3f78cb8d-72ee-414e-b023-daca003efcde:
 * in S3 the pin gets its blink function, about 1 Hz at 50 %, and in S4 and S5 it is low.
 */
#define PCH_POWER_LED		GPP_E14
#define PCH_BLINK_PORT		PID_GPIOCOM4
#define PCH_BLINK_CTL		0x304
#define  PCH_BLINK_ENABLE	BIT(31)
#define  PCH_BLINK_UPDATE	BIT(30)
#define  PCH_BLINK_1HZ_50	0x8080

/* The pad is reset by RSMRST# only, so it keeps its setting while the board sleeps */
static inline void pch_power_led_blink(void)
{
	const struct pad_config blink = PAD_CFG_NF(PCH_POWER_LED, NONE, RSMRST, NF4);

	pcr_write32(PCH_BLINK_PORT, PCH_BLINK_CTL, PCH_BLINK_UPDATE | PCH_BLINK_1HZ_50);
	pcr_write32(PCH_BLINK_PORT, PCH_BLINK_CTL,
		    PCH_BLINK_ENABLE | PCH_BLINK_UPDATE | PCH_BLINK_1HZ_50);
	gpio_configure_pads(&blink, 1);
}

static inline void pch_power_led_off(void)
{
	const struct pad_config off = PAD_CFG_GPO(PCH_POWER_LED, 0, RSMRST);

	gpio_configure_pads(&off, 1);
}

#endif /* BASEBOARD_PCH_POWER_LED_H */
