/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef VARIANT_BOARD_H
#define VARIANT_BOARD_H

/*
 * Chassis fan headers: setup option prefix, label, header, hardware monitor bank, then
 * the pin that selects PWM or DC: Super I/O logical device, its enable bit, direction
 * register, pin, and the PCH pad that is high if a PWM fan was detected.
 *
 * From the vendor Q-Fan module 1bde79a3-464c-49cb-b4e0-d9a3c537dff4 (channel table, BIOS
 * 4701), not yet checked on the board. CPU_FAN is pwm2, CHA_FAN1-5 are pwm1, pwm3, pwm4,
 * pwm5 and pwm6, and AIO_PUMP is pwm7, unlike on the B760 boards, where the pump is pwm6.
 */
#define CHASSIS_FANS(X)									\
	X(chassis_fan1, "Chassis fan 1", "CHA_FAN1", 1, 0x09, BIT(3), 0xf4, 0, GPP_C13)	\
	X(chassis_fan2, "Chassis fan 2", "CHA_FAN2", 3, 0x09, BIT(3), 0xf4, 4, GPP_C15)	\
	X(chassis_fan3, "Chassis fan 3", "CHA_FAN3", 8, 0x09, BIT(0), 0xe0, 6, GPP_H17)	\
	X(chassis_fan4, "Chassis fan 4", "CHA_FAN4", 9, 0x09, BIT(2), 0xf0, 4, GPP_C9)	\
	X(chassis_fan5, "Chassis fan 5", "CHA_FAN5", 0xa, 0x09, BIT(1), 0xe4, 4, GPP_B21)

#define BOARD_CPU_FAN_NAME		"CPU_FAN"
#define BOARD_CPU_FAN_HEADERS		"CPU_FAN header"
#define BOARD_CPU_FAN_CAN_DETECT	1
#define BOARD_CPU_FAN_SELECT		0x07, BIT(1), 0xe0, 1, GPP_B16

#define BOARD_AIO_PUMP_BANK		0xb
#define BOARD_AIO_PUMP_SELECT		0x09, BIT(1), 0xe4, 5, GPP_B15

/* Setup options for the onboard devices: name, label, help text */
#define ONBOARD_DEVICES(X)								\
	X(display_audio, "HDMI and DisplayPort audio",					\
	  "Sound over the display outputs of the CPU graphics.")			\
	X(onboard_lan, "Intel LAN",							\
	  "Intel I225-V, 2.5 Gbit.")							\
	X(onboard_sata_asmedia, "SATA6G_E controller",					\
	  "The SATA6G_E connectors.")							\
	X(onboard_wifi, "Wi-Fi",							\
	  "Bluetooth has its own option.")						\
	X(onboard_bluetooth, "Bluetooth",						\
	  NULL)

/* Names and texts of the setup menu */
#define BOARD_AUDIO_OPTION	"display_audio"
#define BOARD_X16_SLOT		"PCIEX16(G5)"
#define BOARD_SATA_DRIVES	"drives on SATA6G_1-4"
/* "For the ..." */
#define BOARD_PCH_SPEED_HELP								\
	"M.2_2, M.2_3, M.2_4, PCIEX16(G3) and PCIEX1(G3) slots."
#define BOARD_PCH_ASPM_HELP								\
	"M.2_2, M.2_3, M.2_4, PCIEX16(G3) and PCIEX1(G3) slots, and onboard devices."

#endif /* VARIANT_BOARD_H */
