/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef VARIANT_BOARD_H
#define VARIANT_BOARD_H

/*
 * Chassis fan headers: setup option prefix, label, header, hardware monitor bank, then
 * the pin that selects PWM or DC: Super I/O logical device, its enable bit, direction
 * register, pin, and the PCH pad that is high if a PWM fan was detected.
 *
 * From the vendor Q-Fan module 1bde79a3-464c-49cb-b4e0-d9a3c537dff4 (channel table) and
 * checked against the stock sensors. CPU_FAN is pwm2, AIO_PUMP pwm6. The stock firmware
 * leaves the three select pins as outputs. CPU_FAN can detect its fan too (sense pad
 * GPP_B16, PEIM 240c89d3).
 */
#define CHASSIS_FANS(X)									\
	X(chassis_fan, "Chassis fan", "CHA_FAN", 1, 0x09, BIT(3), 0xf4, 0, GPP_C13)

#define BOARD_CPU_FAN_NAME		"CPU_FAN"
#define BOARD_CPU_FAN_HEADERS		"CPU_FAN header"
#define BOARD_CPU_FAN_CAN_DETECT	1
#define BOARD_CPU_FAN_SELECT		0x07, BIT(1), 0xe0, 1, GPP_B16

#define BOARD_AIO_PUMP_BANK		0xa
#define BOARD_AIO_PUMP_SELECT		0x09, BIT(1), 0xe4, 4, GPP_B21

#define VOLTAGE_RAILS		B760_VOLTAGE_RAILS
#define VOLTAGE_PINS		B760_VOLTAGE_PINS
#define VOLTAGE_PIN_OPTIONS	B760_VOLTAGE_PIN_OPTIONS

/* Setup options for the onboard devices: name, label, help text */
#define ONBOARD_DEVICES(X)								\
	X(onboard_audio, "HD Audio",							\
	  "Off: no HDMI and DisplayPort sound from the CPU graphics either.")	\
	X(onboard_lan, "Intel LAN",							\
	  "Intel I226-V, 2.5 Gbit.")							\
	X(onboard_sata, "SATA",								\
	  "SATA6G connectors.")								\
	X(onboard_wifi, "Wi-Fi",							\
	  "Bluetooth has its own option.")						\
	X(onboard_bluetooth, "Bluetooth",						\
	  NULL)

/*
 * Devices with clock power management and L1 substates (pcie_pm.c): setup option, label,
 * help text, PCH root port, clock.
 *
 * Only these devices have their CLKREQ# wired to the PCH: a probe of the SRCCLKREQ# pads
 * under the vendor firmware found SRCCLKREQ2# following M.2_1, 4# the LAN and 11# M.2_2.
 * The M.2 Wi-Fi slot has none and always keeps a free-running clock. The LAN and M.2_2
 * work with it, so their options are on by default.
 *
 * M.2_1 is on a CPU root port and has its own option: M2_1_CLK is its clock and SRCCLKREQ#
 * number. It works here, although the vendor firmware leaves L1 substates off on that
 * port. It needs the CLKREQ# messages: without
 * them the port had no L1 substates capability and the drives never released the clock.
 * When off, M.2_1 keeps a free-running clock.
 *
 * X16_CLK is the same for the PCIEX16 slot: SRCCLKREQ0# is low with a card that pulls
 * CLKREQ# low and high with the slot empty. Clock output 0 is taken from the same number.
 */
#define PCIE_PM_DEVICES(X)								\
	X(pcie_pm_m2_2, "M.2_2", "Chipset slot.", 25, 11)				\
	X(pcie_pm_lan, "Intel LAN", "Onboard LAN.", 3, 4)
#define BOARD_PCIE_PM_DEFAULT	true
#define M2_1_PM_OPTION		"pcie_pm_m2_1_cpu"
#define M2_1_CLK		2
#define X16_CLK			0

/* Names and texts of the setup menu */
#define BOARD_AUDIO_OPTION	"onboard_audio"
#define BOARD_X16_SLOT		"PCIEX16(G5)"
#define BOARD_SATA_DRIVES	"SATA drives"
/* "For the ..." */
#define BOARD_PCH_SPEED_HELP								\
	"M.2_2 and M.2 Wi-Fi slots."
#define BOARD_PCH_ASPM_HELP								\
	"M.2_2 and M.2 Wi-Fi slots, and the LAN."

#endif /* VARIANT_BOARD_H */
