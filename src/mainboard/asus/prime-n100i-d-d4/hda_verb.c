/* SPDX-License-Identifier: GPL-2.0-only */

#include <device/azalia_device.h>

/* From the vendor firmware (BIOS 0405, PEIM ce19678f-3f08-4e81-a1f3-1886ca13ada7) */
static const u32 realtek_alc897_verbs[] = {
	AZALIA_SUBVENDOR(0, 0x104387fb),
	AZALIA_PIN_CFG(0, 0x11, 0x90460150),
	AZALIA_PIN_CFG(0, 0x12, 0x4037c000),
	AZALIA_PIN_CFG(0, 0x14, 0x01014010),	/* Rear line out */
	AZALIA_PIN_CFG(0, 0x15, AZALIA_PIN_CFG_NC(0)),
	AZALIA_PIN_CFG(0, 0x16, AZALIA_PIN_CFG_NC(0)),
	AZALIA_PIN_CFG(0, 0x17, AZALIA_PIN_CFG_NC(0)),
	AZALIA_PIN_CFG(0, 0x18, 0x01a19030),	/* Rear mic */
	AZALIA_PIN_CFG(0, 0x19, 0x02a19040),	/* Front mic */
	AZALIA_PIN_CFG(0, 0x1a, 0x0181303f),	/* Rear line in */
	AZALIA_PIN_CFG(0, 0x1b, 0x02214020),	/* Front headphone */
	AZALIA_PIN_CFG(0, 0x1c, AZALIA_PIN_CFG_NC(0)),
	AZALIA_PIN_CFG(0, 0x1d, 0x4044c601),
	AZALIA_PIN_CFG(0, 0x1e, AZALIA_PIN_CFG_NC(0)),
	AZALIA_PIN_CFG(0, 0x1f, AZALIA_PIN_CFG_NC(0)),

	/* Vendor coefficients: index, value */
	0x0205003b, 0x02040080,
	0x02050039, 0x02044031,
	0x02050013, 0x02040053,
	0x02050030, 0x020492d1,
	0x02050021, 0x02040000,
	0x02050023, 0x02040000,
	0x02050025, 0x02040000,
	0x02050027, 0x02040000,
	0x02050029, 0x02040000,
	0x0205002a, 0x02041640,
	0x0205002b, 0x02041640,
	0x02050021, 0x02040c00,
	0x02050023, 0x02040c00,
	0x02050025, 0x02040c00,
	0x02050027, 0x02040c00,
	0x02050029, 0x02040c00,
	0x0205002a, 0x02041641,
	0x0205002b, 0x02041641,
	0x02050030, 0x02049251,
	0x0205002a, 0x02041649,
	0x0205002b, 0x02041649,
	0x0205000c, 0x02043f06,
};

static const u32 intel_display_audio_verbs[] = {
	AZALIA_VERB_12B(2, 0x02, 0x781, 3),
	AZALIA_VERB_12B(2, 0x00, 0xf00, 0),
	AZALIA_VERB_12B(2, 0x00, 0xf00, 0),
	AZALIA_VERB_12B(2, 0x00, 0xf00, 0),
	AZALIA_SUBVENDOR(2, 0x80860101),
	AZALIA_PIN_CFG(2, 0x04, 0x18560010),
	AZALIA_PIN_CFG(2, 0x06, 0x18560010),
	AZALIA_PIN_CFG(2, 0x08, 0x18560010),
	AZALIA_PIN_CFG(2, 0x0a, 0x18560010),
	AZALIA_PIN_CFG(2, 0x0b, 0x18560010),
	AZALIA_PIN_CFG(2, 0x0c, 0x18560010),
	AZALIA_PIN_CFG(2, 0x0d, 0x18560010),
	AZALIA_PIN_CFG(2, 0x0e, 0x18560010),
	AZALIA_PIN_CFG(2, 0x0f, 0x18560010),
};

const u32 pc_beep_verbs[] = {};

static struct azalia_codec mainboard_azalia_codecs[] = {
	{
		.name         = "Realtek ALC897",
		.vendor_id    = 0x10ec0897,
		.subsystem_id = 0x104387fb,
		.address      = 0,
		.verbs        = realtek_alc897_verbs,
		.verb_count   = ARRAY_SIZE(realtek_alc897_verbs),
	},
	{
		.name         = "Intel Display Audio (HDMI/DP)",
		.vendor_id    = 0x8086281c,
		.subsystem_id = 0x80860101,
		.address      = 2,
		.verbs        = intel_display_audio_verbs,
		.verb_count   = ARRAY_SIZE(intel_display_audio_verbs),
	},
};

AZALIA_ARRAY_SIZES;
