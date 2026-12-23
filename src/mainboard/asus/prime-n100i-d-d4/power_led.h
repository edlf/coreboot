/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef MAINBOARD_POWER_LED_H
#define MAINBOARD_POWER_LED_H

#include <arch/io.h>
#include <types.h>

/*
 * The Super I/O drives the power LED; sio_init.h routes the pin and makes it steady at
 * every boot. LDN 0x12 CR E4 bits 3:0 select the pattern: 0 is steady, 1 the fastest
 * blink, higher values are slower. The vendor firmware uses 2 during memory init (PEIM
 * 9ac72249-234e-4ca9-a372-35c8184c44c5, option "Q-LED Core") and 4 in S3 (SMM module
 * 3f78cb8d-72ee-414e-b023-daca003efcde).
 *
 * S3 deliberately uses 5 here, for a slightly slower blink than the vendor's. This is only
 * a matter of looks: the hardware takes either value.
 */
enum power_led_pattern {
	POWER_LED_STEADY	= 0,
	POWER_LED_MEMORY_INIT	= 2,
	POWER_LED_S3		= 5,
};

static inline void set_power_led(enum power_led_pattern pattern)
{
	uint8_t value;

	outb(0x87, 0x2e);
	outb(0x87, 0x2e);
	outb(0x07, 0x2e);
	outb(0x12, 0x2f);
	outb(0xe4, 0x2e);
	value = inb(0x2f);
	outb((value & 0xf0) | pattern, 0x2f);
	outb(0xaa, 0x2e);
}

#endif
