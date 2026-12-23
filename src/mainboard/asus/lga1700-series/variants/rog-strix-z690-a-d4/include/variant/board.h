/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef VARIANT_BOARD_H
#define VARIANT_BOARD_H

/*
 * Chassis fan headers: setup option prefix, label, header, hardware monitor bank, then
 * the pin that selects PWM or DC: Super I/O logical device, its enable bit, direction
 * register, pin, and the PCH pad that is high if a PWM fan was detected.
 *
 * From the vendor Q-Fan module 1bde79a3-464c-49cb-b4e0-d9a3c537dff4 (channel table, BIOS
 * 4701). CPU_FAN is pwm2, CHA_FAN1-5 are pwm1, pwm3, pwm4, pwm5 and pwm6, and AIO_PUMP is
 * pwm7, unlike on the B760 boards, where the pump is pwm6. CPU_FAN works; the select pins of
 * all headers match the vendor firmware, but no fan was tried on the others.
 */
#define CHASSIS_FANS(X)									\
	X(chassis_fan1, "Chassis fan 1", "CHA_FAN1", 1, 0x09, BIT(3), 0xf4, 0, GPP_C13)	\
	X(chassis_fan2, "Chassis fan 2", "CHA_FAN2", 3, 0x09, BIT(3), 0xf4, 4, GPP_C15)	\
	X(chassis_fan3, "Chassis fan 3", "CHA_FAN3", 8, 0x09, BIT(0), 0xe0, 6, GPP_H17)	\
	X(chassis_fan4, "Chassis fan 4", "CHA_FAN4", 9, 0x09, BIT(2), 0xf0, 4, GPP_C9)	\
	X(chassis_fan5, "Chassis fan 5", "CHA_FAN5", 0xa, 0x09, BIT(1), 0xe4, 4, GPP_B21)

/*
 * High cuts the standby power of the USB ports. The vendor firmware drives it high for ErP
 * (SMM module d36ddd2d-1c66-4210-b77a-2fd9f920e51f).
 */
#define BOARD_USB_STANDBY_OFF_PIN	GPP_C20

#define BOARD_CPU_FAN_NAME		"CPU_FAN"
#define BOARD_CPU_FAN_HEADERS		"CPU_FAN header"
#define BOARD_CPU_FAN_CAN_DETECT	1
#define BOARD_CPU_FAN_SELECT		0x07, BIT(1), 0xe0, 1, GPP_B16

#define BOARD_AIO_PUMP_BANK		0xb
#define BOARD_AIO_PUMP_SELECT		0x09, BIT(1), 0xe4, 5, GPP_B15

/* Voltages, see voltage.h. From the vendor code of BIOS 4701. */
#define VOLTAGE_RAILS(X)								\
	X(cpu_input_voltage, "CPU Input", VOLTAGE_EC, VOLTAGE_EC_CPU_INPUT,		\
	  1800, 1500, 2100, 10)								\
	X(pll_term_voltage, "PLL Termination", VOLTAGE_EC, 1, 1050, 800, 1800, 10)	\
	X(cpu_1v8_voltage, "CPU 1.8V Small Rail", VOLTAGE_EC, 0, 1800, 1500, 2300, 10)	\
	X(pch_core_voltage, "PCH 0.82V", VOLTAGE_EC, 3, 820, 700, 1000, 10)		\
	X(pch_1v05_voltage, "PCH 1.05V", VOLTAGE_EC, 4, 1050, 800, 1600, 10)

/* Setup options for the onboard devices: name, label, help text */
#define ONBOARD_DEVICES(X)								\
	X(display_audio, "HDMI and DisplayPort audio",					\
	  "Sound over the display outputs of the CPU graphics.")			\
	X(onboard_lan, "Intel LAN",							\
	  "Intel I225-V, 2.5 Gbit.")							\
	X(onboard_sata, "SATA6G_1-4 controller",					\
	  "Also for a SATA drive in M.2_4.")						\
	X(onboard_sata_asmedia, "SATA6G_E controller",					\
	  "The SATA6G_E connectors. While on, the CPU does not reach deep sleep.")	\
	X(onboard_wifi, "Wi-Fi",							\
	  "Bluetooth has its own option.")						\
	X(onboard_bluetooth, "Bluetooth",						\
	  NULL)

/*
 * Clock power management and L1 substates per device (pcie_pm.c): setup option name, label,
 * help text, PCH root port (from 1), clock and SRCCLKREQ# number.
 *
 * A probe of the SRCCLKREQ# pads under the vendor firmware found 2# following M.2_1, 10#
 * M.2_2, 11# M.2_3 and 8# M.2_4. 5# is the LAN. Each device is assumed to use the clock
 * output with the same number: the board boots and suspends with all of these options on.
 *
 * M.2_1 is on a CPU root port and has its own option: M2_1_CLK is its clock and SRCCLKREQ#
 * number. The vendor firmware leaves L1 substates off on that port, as on the B760-I.
 *
 * X16_CLK is the same for PCIEX16(G5): SRCCLKREQ0#.
 *
 * 1# is PCIEX16(G3) and 12# PCIEX1(G3), both found at the slots, without a log. Not tested
 * with a card that uses the line.
 */
#define PCIE_PM_DEVICES(X)								\
	X(pcie_pm_m2_2, "M.2_2", "Chipset slot.", 21, 10)				\
	X(pcie_pm_m2_3, "M.2_3", "Chipset slot.", 25, 11)				\
	X(pcie_pm_m2_4, "M.2_4", "Chipset slot.", 13, 8)				\
	X(pcie_pm_x16_g3, "PCIEX16(G3)", "Chipset slot.", 5, 1)				\
	X(pcie_pm_x1_g3, "PCIEX1(G3)", "Chipset slot.", 3, 12)				\
	X(pcie_pm_lan, "Intel LAN", "Onboard LAN.", 4, 5)
#define BOARD_PCIE_PM_DEFAULT	true
#define M2_1_PM_OPTION		"pcie_pm_m2_1"
#define M2_1_CLK		2
#define X16_CLK			0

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
