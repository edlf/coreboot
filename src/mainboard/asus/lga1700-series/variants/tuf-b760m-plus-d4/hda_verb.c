/* SPDX-License-Identifier: GPL-2.0-only */

#include <device/azalia_device.h>

/* Pin defaults read from vendor firmware (/proc/asound/card0/codec#0) */
static const u32 realtek_alc897_verbs[] = {
	AZALIA_SUBVENDOR(0, 0x10438841),
	AZALIA_PIN_CFG(0, 0x11, 0x40370040),
	AZALIA_PIN_CFG(0, 0x12, AZALIA_PIN_CFG_NC(0)),
	AZALIA_PIN_CFG(0, 0x14, 0x01014010),	/* Rear line out (green) */
	AZALIA_PIN_CFG(0, 0x15, 0x01011012),	/* Rear line out */
	AZALIA_PIN_CFG(0, 0x16, 0x01016011),	/* Rear line out */
	AZALIA_PIN_CFG(0, 0x17, AZALIA_PIN_CFG_NC(0)),
	AZALIA_PIN_CFG(0, 0x18, 0x01a19030),	/* Rear mic */
	AZALIA_PIN_CFG(0, 0x19, 0x02a19040),	/* Front mic */
	AZALIA_PIN_CFG(0, 0x1a, 0x0181303f),	/* Rear line in */
	AZALIA_PIN_CFG(0, 0x1b, 0x02214020),	/* Front headphone */
	AZALIA_PIN_CFG(0, 0x1c, AZALIA_PIN_CFG_NC(0)),
	AZALIA_PIN_CFG(0, 0x1d, 0x4025d601),
	AZALIA_PIN_CFG(0, 0x1e, 0x01456150),	/* S/PDIF out */
	AZALIA_PIN_CFG(0, 0x1f, AZALIA_PIN_CFG_NC(0)),
};

static const u32 intel_display_audio_verbs[] = {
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

struct azalia_codec mainboard_azalia_codecs[] = {
	{
		.name         = "Realtek ALC897",
		.vendor_id    = 0x10ec0897,
		.subsystem_id = 0x10438841,
		.address      = 0,
		.verbs        = realtek_alc897_verbs,
		.verb_count   = ARRAY_SIZE(realtek_alc897_verbs),
	},
	{
		.name         = "Intel Display Audio (HDMI/DP)",
		.vendor_id    = 0x80862815,
		.subsystem_id = 0x80860101,
		.address      = 2,
		.verbs        = intel_display_audio_verbs,
		.verb_count   = ARRAY_SIZE(intel_display_audio_verbs),
	},
};

AZALIA_ARRAY_SIZES;
