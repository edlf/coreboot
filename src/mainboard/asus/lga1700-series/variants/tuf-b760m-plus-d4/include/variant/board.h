/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef VARIANT_BOARD_H
#define VARIANT_BOARD_H

/*
 * Chassis fan headers: setup option prefix, label, header, hardware monitor bank, then
 * the pin that selects PWM or DC: Super I/O logical device, its enable bit, direction
 * register, pin, and the PCH pad that is high if a PWM fan was detected.
 *
 * The channels are those of the vendor firmware (stock Q-Fan S3 save table and Q-Fan
 * module 1bde79a3-464c-49cb-b4e0-d9a3c537dff4). CPU_OPT has only a tach input (fan3)
 * and follows CPU_FAN (pwm2), whose fan type cannot be detected. AIO_PUMP is pwm6.
 */
#define CHASSIS_FANS(X)									\
	X(chassis_fan1, "Chassis fan 1", "CHA_FAN1", 1, 0x09, BIT(3), 0xf4, 0, GPP_C13)	\
	X(chassis_fan2, "Chassis fan 2", "CHA_FAN2", 8, 0x09, BIT(0), 0xe0, 6, GPP_H17)	\
	X(chassis_fan3, "Chassis fan 3", "CHA_FAN3", 9, 0x09, BIT(2), 0xf0, 4, GPP_C9)

#define BOARD_CPU_FAN_NAME		"CPU_FAN/CPU_OPT"
#define BOARD_CPU_FAN_HEADERS		"CPU_FAN and CPU_OPT headers"
#define BOARD_CPU_FAN_CAN_DETECT	0
#define BOARD_CPU_FAN_SELECT		0x07, BIT(1), 0xe0, 1, 0

#define BOARD_AIO_PUMP_BANK		0xa
#define BOARD_AIO_PUMP_SELECT		0x09, BIT(1), 0xe4, 4, GPP_B21

#define VOLTAGE_RAILS		B760_VOLTAGE_RAILS
#define VOLTAGE_PINS		B760_VOLTAGE_PINS
#define VOLTAGE_PIN_OPTIONS	B760_VOLTAGE_PIN_OPTIONS

/* Setup options for the onboard devices: name, label, help text */
#define ONBOARD_DEVICES(X)								\
	X(onboard_audio, "HD Audio",							\
	  "Off: no HDMI and DisplayPort sound from the CPU graphics either.")	\
	X(onboard_lan, "Realtek LAN",							\
	  "2.5 Gbit.")									\
	X(onboard_sata, "SATA",								\
	  "SATA6G connectors.")								\
	X(onboard_asmedia_usb, "ASMedia USB 3.2 controller",				\
	  "Off: its USB ports stop working, also for a keyboard used here.")

/*
 * Clock power management and L1 substates for M.2_1 and PCIEX16(G5), on CPU root ports
 * (pcie_pm.c): M2_1_CLK and X16_CLK are their clock and SRCCLKREQ# numbers. The other
 * devices keep a free-running clock.
 *
 * The vendor firmware uses L1.2 on M.2_1 and has GPP_D2 (SRCCLKREQ2#) in native mode, high
 * while the drive was idle. That is its line, as on the ROG STRIX B760-I and the
 * PRIME Z790M-PLUS: with it Linux runs with L1.2 enabled on this link, and S3 works.
 * SRCCLKREQ11# from the shared table of board ID 0x39 hung.
 *
 * SRCCLKREQ0# is low with a card in PCIEX16(G5) that pulls CLKREQ# low, and high with the
 * slot empty. Clock output 0 is taken from the same number.
 */
#define PCIE_PM_DEVICES(X)
#define BOARD_PCIE_PM_DEFAULT	true
#define M2_1_PM_OPTION		"pcie_pm_m2_1"
#define M2_1_CLK		2
#define X16_CLK			0

/* Names and texts of the setup menu */
#define BOARD_AUDIO_OPTION	"onboard_audio"
#define BOARD_X16_SLOT		"PCIEX16(G5)"
#define BOARD_SATA_DRIVES	"SATA drives"
/* "For the ..." */
#define BOARD_PCH_SPEED_HELP								\
	"PCIe and M.2 slots of the chipset."
#define BOARD_PCH_ASPM_HELP								\
	"PCIe and M.2 slots, LAN and USB controllers of the chipset."

#endif /* VARIANT_BOARD_H */
