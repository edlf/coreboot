/* SPDX-License-Identifier: GPL-2.0-only */

#include <bootstate.h>
#include <commonlib/helpers.h>
#include <console/console.h>
#include <device/device.h>
#include <device/pci_def.h>
#include <device/pci_ops.h>
#include <device/pciexp.h>
#include <lib.h>
#include <option.h>
#include <stdlib.h>
#include <types.h>

/*
 * coreboot allows only resizable BARs above 4 GiB. A single other prefetchable BAR of the
 * same card, like that of the PCIe switch on Intel Arc cards, then keeps the prefetchable
 * window of the root port below 4 GiB, where the large BAR does not fit, and the card gets
 * no video memory at all. Allow all 64-bit prefetchable BARs behind PCIe ports there.
 *
 * ALWAYS_ALLOW_ABOVE_4G_ALLOCATION would also move the chipset's own devices, which
 * 32-bit coreboot has to reach.
 */
struct card_ops {
	struct device_operations ops;
	void (*read_resources)(struct device *dev);
};

static void card_read_resources(struct device *dev)
{
	const unsigned long mask = IORESOURCE_MEM | IORESOURCE_PREFETCH | IORESOURCE_PCI64;

	container_of(dev->ops, struct card_ops, ops)->read_resources(dev);

	for (struct resource *res = dev->resource_list; res; res = res->next)
		if ((res->flags & mask) == mask && !(res->flags & IORESOURCE_BRIDGE))
			res->flags |= IORESOURCE_ABOVE_4G;
}

static void allow_cards_above_4g(void *unused)
{
	for (struct device *dev = all_devices; dev; dev = dev->next) {
		struct card_ops *card;

		if (!is_dev_enabled(dev) || dev->path.type != DEVICE_PATH_PCI ||
		    dev->upstream->dev->path.type != DEVICE_PATH_PCI ||
		    !dev->ops || !dev->ops->read_resources)
			continue;

		card = malloc(sizeof(*card));
		if (!card)
			return;

		card->ops = *dev->ops;
		card->read_resources = dev->ops->read_resources;
		card->ops.read_resources = card_read_resources;
		dev->ops = &card->ops;
	}
}

/* After the cards are found, before their BARs are read */
BOOT_STATE_INIT_ENTRY(BS_DEV_ENUMERATE, BS_ON_EXIT, allow_cards_above_4g, NULL);

/* BAR Size field of the Resizable BAR control register: 0 = 1 MiB, 1 = 2 MiB, ... */
#define REBAR_CTRL_BAR_SIZE_SHIFT	8
#define REBAR_CTRL_BAR_SIZE_MASK	(0x3f << REBAR_CTRL_BAR_SIZE_SHIFT)

static void set_bar_size(const struct device *dev, const struct resource *res)
{
	const unsigned int bar = (res->index - PCI_BASE_ADDRESS_0) / sizeof(u32);
	const unsigned int size = __fls64(res->size) - 20;
	unsigned int cap = pciexp_find_extended_cap(dev, PCIE_EXT_CAP_RESIZABLE_BAR, 0);
	unsigned int nbars;

	if (!cap)
		return;

	nbars = (pci_read_config32(dev, cap + PCI_REBAR_CTRL_OFFSET) &
		 PCI_REBAR_CTRL_NBARS_MASK) >> PCI_REBAR_CTRL_NBARS_SHIFT;

	for (unsigned int i = 0; i < nbars; i++, cap += sizeof(u64)) {
		const u32 ctrl = pci_read_config32(dev, cap + PCI_REBAR_CTRL_OFFSET);

		if ((ctrl & PCI_REBAR_CTRL_IDX_MASK) != bar)
			continue;

		/* Bit 4 of the capability register stands for 1 MiB */
		if (!(pci_read_config32(dev, cap + PCI_REBAR_CAP_OFFSET) & BIT(size + 4))) {
			printk(BIOS_WARNING, "%s: BAR %u does not support %u MiB\n",
			       dev_path(dev), bar, 1U << size);
			return;
		}

		printk(BIOS_INFO, "%s: BAR %u set to %u MiB\n", dev_path(dev), bar,
		       1U << size);
		pci_write_config32(dev, cap + PCI_REBAR_CTRL_OFFSET,
				   (ctrl & ~REBAR_CTRL_BAR_SIZE_MASK) |
				   size << REBAR_CTRL_BAR_SIZE_SHIFT);

		/* The address has to be written again after changing the size */
		pci_write_config32(dev, res->index, (u32)res->base);
		if (res->flags & IORESOURCE_PCI64)
			pci_write_config32(dev, res->index + 4, res->base >> 32);
		return;
	}
}

/*
 * coreboot reserves the address space for the large BARs, but writes their size to
 * the wrong bits of the control register, so the devices keep their default size.
 * Write it to the right ones, unless turned off by setup option.
 */
static void resizable_bars(void *unused)
{
	if (!get_uint_option("resizable_bar", 1))
		return;

	for (const struct device *dev = all_devices; dev; dev = dev->next) {
		if (dev->path.type != DEVICE_PATH_PCI || !dev->enabled)
			continue;

		for (const struct resource *res = dev->resource_list; res; res = res->next)
			if ((res->flags & IORESOURCE_PCIE_RESIZABLE_BAR) &&
			    (res->flags & IORESOURCE_ASSIGNED))
				set_bar_size(dev, res);
	}
}

/* After the addresses are assigned, before the devices are enabled */
BOOT_STATE_INIT_ENTRY(BS_DEV_RESOURCES, BS_ON_EXIT, resizable_bars, NULL);
