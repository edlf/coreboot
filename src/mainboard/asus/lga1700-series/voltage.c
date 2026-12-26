/* SPDX-License-Identifier: GPL-2.0-only */

#include <baseboard/smbus_rail.h>
#include <baseboard/voltage.h>
#include <console/console.h>
#include <gpio.h>
#include <option.h>
#include <types.h>

/*
 * Voltage control, as done by the vendor module
 * c654e340-2db5-4896-bbc4-6ea45cfeb434 right before memory init. Three rails are set by
 * the chip in smbus_rail.c.
 */
static const struct smbus_rail dram_rail = {
	"DRAM", NULL, 3,	/* memory_profile.c reads the option */
	DRAM_MV_DEFAULT, DRAM_MV_MIN, DRAM_MV_MAX, DRAM_MV_STEP
};

static const struct smbus_rail cpu_input_rail = {
	"CPU input", "cpu_input_voltage", 1,
	CPU_INPUT_MV_DEFAULT, CPU_INPUT_MV_MIN, CPU_INPUT_MV_MAX, CPU_INPUT_MV_STEP
};

static const struct smbus_rail pll_term_rail = {
	"PLL termination", "pll_term_voltage", 2,
	PLL_TERM_MV_DEFAULT, PLL_TERM_MV_MIN, PLL_TERM_MV_MAX, PLL_TERM_MV_STEP
};

/*
 * Four more rails have one pin each: an input gives the default voltage (set up
 * in gpio.h), driving it high adds 0.1 V.
 */
struct gpio_rail {
	const char *name;
	const char *option;
	struct pad_config raised;
};

static const struct gpio_rail gpio_rails[] = {
	{ "PCH core",		"pch_core_voltage",	PAD_CFG_GPO(GPP_I19, 1, RSMRST) },
	{ "CPU 1.8V small rail", "cpu_1v8_voltage",	PAD_CFG_GPO(GPP_I20, 1, RSMRST) },
	{ "PCH 1.05V",		"pch_1v05_voltage",	PAD_CFG_GPO(GPP_I21, 1, RSMRST) },
	{ "PCH 1.8V",		"pch_1v8_voltage",	PAD_CFG_GPO(GPP_D21, 1, RSMRST) },
};

/*
 * A voltage option, 0 (default) when the options are not to be used. Without the menu, one
 * stored by an earlier build must not stay in use.
 */
static unsigned int voltage_option(const char *option, bool defaults)
{
	if (defaults || !CONFIG(BOARD_ASUS_LGA1700_VOLTAGE_OPTIONS))
		return 0;
	return get_uint_option(option, 0);
}

bool set_dram_rail(unsigned int mv)
{
	return set_smbus_rail(&dram_rail, mv);
}

void mainboard_set_voltages(bool defaults)
{
	unsigned int mv;

	mv = voltage_option(cpu_input_rail.option, defaults);
	set_smbus_rail(&cpu_input_rail, mv ? mv : CPU_INPUT_MV_DEFAULT);

	mv = voltage_option(pll_term_rail.option, defaults);
	set_smbus_rail(&pll_term_rail, mv ? mv : PLL_TERM_MV_DEFAULT);

	for (size_t i = 0; i < ARRAY_SIZE(gpio_rails); i++) {
		if (voltage_option(gpio_rails[i].option, defaults) != 1)
			continue;
		printk(BIOS_INFO, "%s voltage: raising by 100 mV\n", gpio_rails[i].name);
		gpio_configure_pads(&gpio_rails[i].raised, 1);
	}
}
