/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef MAINBOARD_QLED_H
#define MAINBOARD_QLED_H

#include <gpio.h>

/*
 * Q-LED boot stage LEDs, active high. Pins and stages are from the vendor
 * modules 19f00f81-d020-457a-aeb2-bacb2064dc35 (CPU, DRAM) and
 * 2ba68b61-a814-4b89-87d1-66ffc5abd564 (VGA, BOOT). The pads are set up in
 * gpio.h. The CPU LED is lit by default until its pad is driven low there. On S3 resume
 * all of them stay off: see smihandler.c and bootblock.c for the CPU LED.
 */
#define QLED_CPU	GPP_E19
#define QLED_DRAM	GPP_C6
#define QLED_VGA	GPP_B20
#define QLED_BOOT	GPP_B22

#endif
