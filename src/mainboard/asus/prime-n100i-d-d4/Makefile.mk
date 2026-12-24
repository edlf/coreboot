## SPDX-License-Identifier: GPL-2.0-only

bootblock-y += bootblock.c
romstage-y += memory_settings.c
romstage-y += romstage_fsp_params.c
ramstage-y += memory_settings.c
ramstage-y += mainboard.c
ramstage-y += resizable_bar.c
ramstage-$(CONFIG_DRIVERS_OPTION_CFR) += cfr.c
smm-y += smihandler.c
