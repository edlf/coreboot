/* SPDX-License-Identifier: GPL-2.0-only */

#include <baseboard/smbus_rail.h>
#include <baseboard/voltage.h>
#include <console/console.h>
#include <gpio.h>
#include <option.h>
#include <types.h>
#include <variant/board.h>

/*
 * Voltage control, as done by the vendor module
 * c654e340-2db5-4896-bbc4-6ea45cfeb434 right before memory init. The variant's board.h
 * lists the voltages, see voltage.h.
 */
#define RAIL(_option, _name, _chip, _reg, _def, _min, _max, _step)	\
	{ _name, #_option, _chip, _reg, _def, _min, _max, _step },
static const struct smbus_rail rails[] = {
	VOLTAGE_RAILS(RAIL)
};

struct gpio_rail {
	const char *option;
	unsigned int max;
	unsigned int bit;
	struct pad_config raised;
};

#define PIN(_option, _max, _bit, _pad)	{ #_option, _max, BIT(_bit), PAD_CFG_GPO(_pad, 1, RSMRST) },
static const struct gpio_rail gpio_rails[] = {
#ifdef VOLTAGE_PINS
	VOLTAGE_PINS(PIN)
#endif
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

#if !CONFIG(BOARD_ASUS_LGA1700_EC_VOLTAGES)
static const struct smbus_rail dram_rail = {
	"DRAM", NULL, VOLTAGE_CHIP_ADDR, 3,	/* set by xmp_ddr4.c */
	DRAM_MV_DEFAULT, DRAM_MV_MIN, DRAM_MV_MAX, DRAM_MV_STEP
};

bool set_dram_rail(unsigned int mv)
{
	return set_smbus_rail(&dram_rail, mv);
}
#endif

void mainboard_set_voltages(bool defaults)
{
	/* The chips may keep a voltage over a reset, so put back the default too */
	for (size_t i = 0; i < ARRAY_SIZE(rails); i++) {
		unsigned int mv = voltage_option(rails[i].option, defaults);

		if (!mv)
			mv = rails[i].def;
		if (CONFIG(BOARD_ASUS_LGA1700_EC_VOLTAGES))
			set_ec_rail(&rails[i], mv);
		else
			set_smbus_rail(&rails[i], mv);
	}

	for (size_t i = 0; i < ARRAY_SIZE(gpio_rails); i++) {
		const unsigned int value = voltage_option(gpio_rails[i].option, defaults);

		if (value > gpio_rails[i].max || !(value & gpio_rails[i].bit))
			continue;
		printk(BIOS_INFO, "%s: raised (%u)\n", gpio_rails[i].option, value);
		gpio_configure_pads(&gpio_rails[i].raised, 1);
	}
}
