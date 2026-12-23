/* SPDX-License-Identifier: GPL-2.0-only */

#include <commonlib/bsd/helpers.h>
#include <commonlib/region.h>
#include <console/console.h>
#include <fmap.h>
#include <smbios.h>
#include <string.h>
#include <types.h>
#include <uuid.h>

/*
 * The store is a file in a firmware volume: a signature, the store size and then
 * one record for each SMBIOS field that replaces the default of the firmware. The
 * rest of the sector is erased. On most boards the store fits in one 4 KiB sector;
 * on some it starts at the end of one sector and its records follow in the next, so
 * the whole VENDOR_DMI region is read, up to the size of the buffer.
 */
#define STORE_REGION		"VENDOR_DMI"
#define STORE_SIGNATURE		"BSA_"
#define STORE_HEADER_SIZE	8

struct store_record {
	uint8_t type;		/* SMBIOS structure type */
	uint8_t offset;		/* Field offset in the structure */
	uint16_t flags;
	uint8_t header_size;
	uint16_t data_size;
	uint16_t handle;
	uint8_t data[];
} __packed;

#define RECORD_VALID		0x8000

#define TYPE1_SERIAL_NUMBER	0x07
#define TYPE1_UUID		0x08
#define TYPE2_SERIAL_NUMBER	0x07

#define MAX_SERIAL_LENGTH	64

static uint8_t store[8 * KiB];
static size_t store_size;	/* Bytes read into the buffer */

/* Returns the first record, or NULL if there is no store */
static const uint8_t *load_store(void)
{
	static const uint8_t *records;
	static bool loaded;
	struct region_device rdev;
	size_t size;

	if (loaded)
		return records;
	loaded = true;

	if (fmap_locate_area_as_rdev(STORE_REGION, &rdev) < 0) {
		printk(BIOS_ERR, "AMI SMBIOS store: no %s region\n", STORE_REGION);
		return NULL;
	}

	size = MIN(region_device_sz(&rdev), sizeof(store));
	if (rdev_readat(&rdev, store, 0, size) != size) {
		printk(BIOS_ERR, "AMI SMBIOS store: cannot read %s\n", STORE_REGION);
		return NULL;
	}
	store_size = size;

	for (size_t i = 0; i + STORE_HEADER_SIZE <= store_size; i += 4) {
		if (!memcmp(&store[i], STORE_SIGNATURE, strlen(STORE_SIGNATURE))) {
			records = &store[i + STORE_HEADER_SIZE];
			return records;
		}
	}

	printk(BIOS_WARNING, "AMI SMBIOS store: not found\n");
	return NULL;
}

/* A later record replaces an earlier one for the same field */
static const struct store_record *find_record(uint8_t type, uint8_t offset)
{
	const uint8_t *p = load_store();
	const uint8_t *const end = store + store_size;
	const struct store_record *found = NULL;

	while (p && (size_t)(end - p) >= sizeof(struct store_record)) {
		const struct store_record *rec = (const struct store_record *)p;

		if (rec->header_size != sizeof(*rec) ||
		    rec->data_size > (size_t)(end - rec->data))
			break;
		if (rec->type == type && rec->offset == offset && rec->flags == RECORD_VALID)
			found = rec;
		p = rec->data + rec->data_size;
	}

	return found;
}

const char *smbios_mainboard_serial_number(void)
{
	static char serial[MAX_SERIAL_LENGTH + 1];
	const struct store_record *rec;
	size_t i;

	if (serial[0])
		return serial;

	/* Boards have either of them */
	rec = find_record(SMBIOS_BOARD_INFORMATION, TYPE2_SERIAL_NUMBER);
	if (!rec)
		rec = find_record(SMBIOS_SYSTEM_INFORMATION, TYPE1_SERIAL_NUMBER);
	if (!rec)
		return CONFIG_MAINBOARD_SERIAL_NUMBER;

	for (i = 0; i < MIN(rec->data_size, MAX_SERIAL_LENGTH); i++) {
		if (rec->data[i] < 0x20 || rec->data[i] > 0x7e)
			break;
		serial[i] = rec->data[i];
	}
	serial[i] = '\0';

	return serial[0] ? serial : CONFIG_MAINBOARD_SERIAL_NUMBER;
}

void smbios_system_set_uuid(u8 *uuid)
{
	const struct store_record *rec = find_record(SMBIOS_SYSTEM_INFORMATION, TYPE1_UUID);

	/* It is in SMBIOS byte order already */
	if (rec && rec->data_size == UUID_LEN)
		memcpy(uuid, rec->data, UUID_LEN);
}
