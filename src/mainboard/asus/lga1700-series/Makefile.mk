## SPDX-License-Identifier: GPL-2.0-only

CPPFLAGS_common += -I$(src)/mainboard/$(MAINBOARDDIR)/include
CPPFLAGS_common += -I$(src)/mainboard/$(MAINBOARDDIR)/variants/$(VARIANT_DIR)/include

bootblock-y += bootblock.c
bootblock-y += variants/$(VARIANT_DIR)/bootblock.c

romstage-y += romstage_fsp_params.c
romstage-y += variants/$(VARIANT_DIR)/romstage.c
romstage-$(CONFIG_BOARD_ASUS_LGA1700_PCIE_PM) += pcie_pm.c
romstage-$(CONFIG_BOARD_ASUS_LGA1700_XMP) += memory_profile.c
romstage-$(CONFIG_BOARD_ASUS_LGA1700_XMP_SA_VOLTAGE) += sa_voltage.c
romstage-$(CONFIG_BOARD_ASUS_LGA1700_EC_DRAM_VOLTAGE) += ec_voltage.c
romstage-$(CONFIG_BOARD_ASUS_LGA1700_VOLTAGES) += smbus_rail.c voltage.c
romstage-$(CONFIG_BOARD_ASUS_LGA1700_DDR4_XMP) += xmp_ddr4.c
romstage-$(CONFIG_BOARD_ASUS_LGA1700_DDR5_XMP) += smbus_rail.c xmp_ddr5.c

ramstage-y += mainboard.c
ramstage-y += variants/$(VARIANT_DIR)/hda_verb.c
ramstage-y += variants/$(VARIANT_DIR)/ramstage.c
ramstage-$(CONFIG_DRIVERS_OPTION_CFR) += cfr.c
ramstage-$(CONFIG_BOARD_ASUS_LGA1700_PCIE_PM) += pcie_pm.c
ramstage-$(CONFIG_BOARD_ASUS_LGA1700_XMP) += memory_profile.c

smm-y += smihandler.c
