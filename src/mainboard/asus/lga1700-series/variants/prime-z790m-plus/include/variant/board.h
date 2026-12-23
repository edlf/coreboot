/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef VARIANT_BOARD_H
#define VARIANT_BOARD_H

/*
 * Chassis fan headers: setup option prefix, label, header, hardware monitor bank, then
 * the pin that selects PWM or DC: Super I/O logical device, its enable bit, direction
 * register, pin, and the PCH pad that is high if a PWM fan was detected.
 *
 * From the vendor Q-Fan module 1bde79a3-464c-49cb-b4e0-d9a3c537dff4 (channel table, BIOS
 * 1846) and PEIM 240c89d3 (select pins), the same channels as on the TUF GAMING
 * B760M-PLUS D4. CPU_FAN is pwm2, AIO_PUMP pwm6.
 */
#define CHASSIS_FANS(X)									\
	X(chassis_fan1, "Chassis fan 1", "CHA_FAN1", 1, 0x09, BIT(3), 0xf4, 0, GPP_C13)	\
	X(chassis_fan2, "Chassis fan 2", "CHA_FAN2", 8, 0x09, BIT(0), 0xe0, 6, GPP_H17)	\
	X(chassis_fan3, "Chassis fan 3", "CHA_FAN3", 9, 0x09, BIT(2), 0xf0, 4, GPP_C9)

#define BOARD_CPU_FAN_NAME		"CPU_FAN"
#define BOARD_CPU_FAN_HEADERS		"CPU_FAN header"
#define BOARD_CPU_FAN_CAN_DETECT	1
#define BOARD_CPU_FAN_SELECT		0x07, BIT(1), 0xe0, 1, GPP_B16

#define BOARD_AIO_PUMP_BANK		0xa
#define BOARD_AIO_PUMP_SELECT		0x09, BIT(1), 0xe4, 4, GPP_B21

/* Voltages, see voltage.h. The vendor code (BIOS 1846) uses a second chip at 0x15. */
#define VOLTAGE_RAILS(X)								\
	X(cpu_input_voltage, "CPU Input", 0x10, 1, 1800, 1500, 2100, 10)		\
	X(pll_term_voltage, "PLL Termination", 0x10, 2, 1050, 800, 1800, 10)		\
	X(cpu_1v8_voltage, "CPU 1.8V Small Rail", 0x15, 1, 1800, 1500, 2300, 10)	\
	X(pch_core_voltage, "PCH Core", 0x15, 2, 820, 700, 1000, 10)			\
	X(pch_1v05_voltage, "PCH 1.05V Primary", 0x15, 3, 1050, 800, 1600, 10)

/* GPP_D21 adds 0.1 V, GPP_E7 0.2 V */
#define VOLTAGE_PINS(X)									\
	X(pch_1v8_voltage, 3, 0, GPP_D21)						\
	X(pch_1v8_voltage, 3, 1, GPP_E7)

#define VOLTAGE_PIN_OPTIONS(X)								\
	X(pch_1v8_voltage, "PCH 1.8V Primary Voltage",					\
	  { "Default (1.800 V)", 0 }, { "1.900 V", 1 }, { "2.000 V", 2 }, { "2.100 V", 3 })

/* Setup options for the onboard devices: name, label, help text */
#define ONBOARD_DEVICES(X)								\
	X(onboard_audio, "HD Audio",							\
	  "Off: no HDMI and DisplayPort sound from the CPU graphics either.")	\
	X(onboard_lan, "Intel LAN",							\
	  "Intel I219-V, 1 Gbit.")							\
	X(onboard_sata, "SATA",								\
	  "SATA6G connectors and a SATA drive in M.2_3.")				\
	X(onboard_wifi, "Wi-Fi",							\
	  "Bluetooth has its own option.")						\
	X(onboard_bluetooth, "Bluetooth",						\
	  NULL)

/*
 * Devices with clock power management and L1 substates (pcie_pm.c): setup option, label,
 * help text, PCH root port, clock.
 *
 * A probe of the SRCCLKREQ# pads under the vendor firmware found SRCCLKREQ2# following
 * M.2_1, 15# M.2_2, 11# M.2_3 and 12# the M.2 Wi-Fi slot. 4# is always low, its device is
 * not known. No line reacted to the cards tried in the chipset PCIe slots. That each device uses
 * the clock output with the same number is an assumption, true on the ROG STRIX B760-I
 * and not tested here yet.
 *
 * M.2_1 is on a CPU root port and has its own option: M2_1_CLK is its clock and SRCCLKREQ#
 * number. The vendor firmware uses L1.2 there too. With the option on the idle package
 * reaches C8, without it C3.
 *
 * X16_CLK is the same for PCIEX16(G5): SRCCLKREQ0# is low with a card that pulls CLKREQ#
 * low, and high with the slot empty.
 */
#define PCIE_PM_DEVICES(X)								\
	X(pcie_pm_m2_2, "M.2_2", "Chipset slot.", 25, 15)				\
	X(pcie_pm_m2_3, "M.2_3", "Chipset slot.", 13, 11)				\
	X(pcie_pm_wifi, "M.2 Wi-Fi", "For a PCIe card.", 4, 12)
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
	"PCIEX16(G4), PCIEX1(G4)_1, PCIEX1(G4)_2, M.2_2, M.2_3 and M.2 Wi-Fi slots."
#define BOARD_PCH_ASPM_HELP								\
	"PCIEX16(G4), PCIEX1, M.2_2, M.2_3 and M.2 Wi-Fi slots."

#endif /* VARIANT_BOARD_H */
