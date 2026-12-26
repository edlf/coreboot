/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef VARIANT_BOARD_H
#define VARIANT_BOARD_H

/*
 * Chassis fan headers: setup option prefix, label, header, hardware monitor bank, then
 * the pin that selects PWM or DC: Super I/O logical device, its enable bit, direction
 * register, pin, and the PCH pad that is high if a PWM fan was detected.
 *
 * From the vendor Q-Fan module 1bde79a3-464c-49cb-b4e0-d9a3c537dff4 (channel table and
 * detection code, BIOS 3301), not yet checked on the board. CPU_FAN is pwm2, CHA_FAN pwm1
 * and AIO_PUMP pwm7, unlike on the B760 boards, where the pump is pwm6.
 */
#define CHASSIS_FANS(X)									\
	X(chassis_fan, "Chassis fan", "CHA_FAN", 1, 0x09, BIT(3), 0xf4, 0, GPP_C13)

/*
 * High cuts the standby power of the USB ports. Same code in the vendor SMM module
 * d36ddd2d-1c66-4210-b77a-2fd9f920e51f as on the ROG STRIX Z690-A. Not tested here.
 */
#define BOARD_USB_STANDBY_OFF_PIN	GPP_C20

#define BOARD_CPU_FAN_NAME		"CPU_FAN"
#define BOARD_CPU_FAN_HEADERS		"CPU_FAN header"
#define BOARD_CPU_FAN_CAN_DETECT	1
#define BOARD_CPU_FAN_SELECT		0x07, BIT(1), 0xe0, 1, GPP_B16

#define BOARD_AIO_PUMP_BANK		0xb
#define BOARD_AIO_PUMP_SELECT		0x09, BIT(1), 0xe4, 5, GPP_B15

/*
 * Small built-in fans: name, hardware monitor bank. The vendor code has no pin to select
 * PWM or DC and no detection for them; its setup defaults to PWM.
 */
#define HEATSINK_FANS(X)								\
	X("VRM heatsink fan", 3)							\
	X("Chipset fan", 0xa)

/* Setup options for the onboard devices: name, label, help text */
#define ONBOARD_DEVICES(X)								\
	X(display_audio, "HDMI and DisplayPort audio",					\
	  "Sound over the display outputs of the CPU graphics.")			\
	X(onboard_lan, "Intel LAN",							\
	  "Intel I226-V, 2.5 Gbit.")							\
	X(onboard_sata, "SATA",								\
	  "SATA6G connectors.")								\
	X(onboard_wifi, "Wi-Fi",							\
	  "Bluetooth has its own option.")						\
	X(onboard_bluetooth, "Bluetooth",						\
	  NULL)

/* Names and texts of the setup menu */
#define BOARD_AUDIO_OPTION	"display_audio"
#define BOARD_X16_SLOT		"PCIEX16(G5)"
#define BOARD_CPU_M2_SLOT	"M.2_2"	/* 00:06.0; M.2_1 on the other boards */
#define BOARD_CPU_M2_GEN5_SLOT	"M.2_1"	/* 00:01.1, or on the chipset */
#define BOARD_SATA_DRIVES	"drives on SATA6G_1 and SATA6G_2"
/* "For the ..." */
#define BOARD_PCH_SPEED_HELP								\
	"M.2_1 slot while it is connected to the chipset."
#define BOARD_PCH_ASPM_HELP								\
	"M.2_1 (if connected to the chipset), Thunderbolt controller and LAN."

#endif /* VARIANT_BOARD_H */
