/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef VARIANT_BOARD_H
#define VARIANT_BOARD_H

/*
 * Chassis fan headers: setup option prefix, label, header, hardware monitor bank, then
 * the pin that selects PWM or DC: Super I/O logical device, its enable bit, direction
 * register, pin, and the PCH pad that is high if a PWM fan was detected.
 *
 * From the vendor Q-Fan module 1bde79a3-464c-49cb-b4e0-d9a3c537dff4 (channel table, BIOS
 * 1846) and PEIM 240c89d3 (select pins). CPU_FAN is pwm2, AIO_PUMP pwm6. CPU_OPT has no
 * channel in that table: it follows CPU_FAN, as on the TUF GAMING B760M-PLUS D4.
 */
#define CHASSIS_FANS(X)									\
	X(chassis_fan1, "Chassis fan 1", "CHA_FAN1", 1, 0x09, BIT(3), 0xf4, 0, GPP_C13)	\
	X(chassis_fan2, "Chassis fan 2", "CHA_FAN2", 8, 0x09, BIT(0), 0xe0, 6, GPP_H17)

#define BOARD_CPU_FAN_NAME		"CPU_FAN/CPU_OPT"
#define BOARD_CPU_FAN_HEADERS		"CPU_FAN and CPU_OPT headers"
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
 * A probe of the SRCCLKREQ# pads under the vendor firmware found SRCCLKREQ2# following
 * M.2_1, 4# the LAN and 11# M.2_2. 5# is PCIEX1(G4)_1, 9# PCIEX16(G4) and 13#
 * PCIEX1(G4)_2, found by pulling the pin low at the empty slots, not tested with a card.
 * That each device uses the clock output with the same number is an assumption, true on
 * the ROG STRIX B760-I and not tested here yet. The M.2 Wi-Fi slot holds a CNVi module,
 * no line is known for a PCIe card.
 *
 * M.2_1 is on a CPU root port and has its own option: M2_1_CLK is its clock and SRCCLKREQ#
 * number. X16_CLK is the same for PCIEX16(G5): SRCCLKREQ0# is native under the vendor
 * firmware with a card in the slot, a GPIO with the slot empty.
 */
#define PCIE_PM_DEVICES(X)								\
	X(pcie_pm_m2_2, "M.2_2", "Chipset slot.", 25, 11)				\
	X(pcie_pm_x16_g4, "PCIEX16(G4)", "Chipset slot.", 5, 9)				\
	X(pcie_pm_x1_g4_1, "PCIEX1(G4)_1", "Chipset slot.", 15, 5)			\
	X(pcie_pm_x1_g4_2, "PCIEX1(G4)_2", "Chipset slot.", 16, 13)			\
	X(pcie_pm_lan, "Intel LAN", "Onboard LAN.", 3, 4)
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
	"PCIEX16(G4), PCIEX1(G4)_1, PCIEX1(G4)_2, M.2_2 and M.2 Wi-Fi slots."
#define BOARD_PCH_ASPM_HELP								\
	"PCIEX16(G4), PCIEX1, M.2_2 and M.2 Wi-Fi slots, and the LAN."

#endif /* VARIANT_BOARD_H */
