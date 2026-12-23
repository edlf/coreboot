/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef MAINBOARD_VOLTAGE_H
#define MAINBOARD_VOLTAGE_H

/*
 * Limits, default and step of the DRAM voltage on DDR4, in millivolts. They are those of the
 * vendor setup menu, except for the maximum: the vendor allows 1800 mV or more, which can
 * damage DDR4. In all voltage options, 0 means default.
 */
#define DRAM_MV_DEFAULT		1200
#define DRAM_MV_MIN		1000
#define DRAM_MV_MAX		1500
#define DRAM_MV_STEP		5

/*
 * The other voltages of a board are lists in the variant's board.h, all from the vendor
 * module c654e340-2db5-4896-bbc4-6ea45cfeb434 and with the limits of its setup menu:
 *
 * VOLTAGE_RAILS(X): X(setup option, label, chip, register, default, minimum, maximum, step).
 *	The chip is an SMBus address (smbus_rail.c) or VOLTAGE_EC (ec_voltage.c).
 *
 * VOLTAGE_PINS(X): X(setup option, highest value of it, bit, pad). An input gives the default
 *	voltage (set up in gpio.h). The pad is driven high if the option has this bit set.
 *
 * VOLTAGE_PIN_OPTIONS(X): X(setup option, label, menu values).
 */
#define VOLTAGE_EC		0	/* The register is the rail number of the EC */
#define VOLTAGE_EC_CPU_INPUT	0xff	/* Not a rail number: the voltage regulator of the CPU */

/* TUF GAMING B760M-PLUS D4, ROG STRIX B760-I and B760-G: the same code in all three */
#define B760_VOLTAGE_RAILS(X)								\
	X(cpu_input_voltage, "CPU Input", 0x10, 1, 1800, 1500, 2100, 10)		\
	X(pll_term_voltage, "PLL Termination", 0x10, 2, 1050, 800, 1800, 10)

#define B760_VOLTAGE_PINS(X)								\
	X(cpu_1v8_voltage, 1, 0, GPP_I20)						\
	X(pch_core_voltage, 1, 0, GPP_I19)						\
	X(pch_1v05_voltage, 1, 0, GPP_I21)						\
	X(pch_1v8_voltage, 1, 0, GPP_D21)

#define B760_VOLTAGE_PIN_OPTIONS(X)							\
	X(cpu_1v8_voltage, "CPU 1.8V Small Rail",					\
	  { "Default (1.800 V)", 0 }, { "1.900 V", 1 })					\
	X(pch_core_voltage, "PCH Core Voltage",						\
	  { "Default (0.820 V)", 0 }, { "0.920 V", 1 })					\
	X(pch_1v05_voltage, "PCH 1.05V Primary Voltage",				\
	  { "Default (1.050 V)", 0 }, { "1.150 V", 1 })					\
	X(pch_1v8_voltage, "PCH 1.8V Primary Voltage",					\
	  { "Default (1.800 V)", 0 }, { "1.900 V", 1 })

#if ENV_SEPARATE_ROMSTAGE
#include <baseboard/smbus_rail.h>
#include <types.h>

/*
 * Set the DRAM voltage (voltage.c or ec_voltage.c). Returns true if the rail is at the
 * requested voltage.
 */
bool set_dram_rail(unsigned int mv);

/*
 * Set another rail through the embedded controller (ec_voltage.c). Returns true if it is at
 * the requested voltage.
 */
bool set_ec_rail(const struct smbus_rail *rail, unsigned int mv);

/*
 * Apply the setup options of the other voltages (voltage.c). Call it once the board's GPIO table
 * is set. With "defaults", for example after a CMOS clear, the options are ignored and each
 * rail is set to its default.
 */
void mainboard_set_voltages(bool defaults);
#endif

#endif
