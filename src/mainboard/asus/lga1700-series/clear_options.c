/* SPDX-License-Identifier: GPL-2.0-only */

#include <baseboard/clear_options.h>
#include <commonlib/helpers.h>
#include <commonlib/region.h>
#include <drivers/efi/efivars.h>
#include <smmstore.h>
#include <string.h>
#include <types.h>

#include <Uefi/UefiBaseType.h>
#include <Uefi/UefiMultiPhase.h>
#include <Pi/PiFirmwareVolume.h>
#include <Guid/VariableFormat.h>

/* Owner of the setup options in the UEFI variable store, see drivers/efi/option.c */
static const EFI_GUID coreboot_guid = {
	0xceae4c1d, 0x335b, 0x4685, { 0xa4, 0xa0, 0xfc, 0x4a, 0x94, 0xee, 0xa0, 0x85 } };

/* The format with room for signatures, the only one that edk2 and coreboot create */
static const EFI_GUID auth_store_guid = {
	0xaaf32c78, 0x947b, 0x439a, { 0xa1, 0x80, 0x2e, 0x14, 0x4e, 0xc3, 0x77, 0x92 } };

/*
 * Mark the setup options as deleted, the way edk2 does it: that only clears a bit in the
 * state of each variable. The variables of others, such as boot entries and Secure Boot
 * keys, stay. Returns the number of deleted variables, or -1 on errors.
 */
int clear_setup_options(void)
{
	struct region_device store;
	EFI_FIRMWARE_VOLUME_HEADER fv;
	VARIABLE_STORE_HEADER header;
	AUTHENTICATED_VARIABLE_HEADER var;
	size_t offset, end;
	uint32_t value, size = sizeof(value);
	int count = 0;

	if (smmstore_lookup_region(&store))
		return -1;

	/* No option has an empty name. Looking for it checks the headers and all variables. */
	if (efi_fv_get_option(&store, &coreboot_guid, "", &value, &size) !=
	    CB_EFI_OPTION_NOT_FOUND)
		return -1;

	if (rdev_readat(&store, &fv, 0, sizeof(fv)) != sizeof(fv) ||
	    rdev_readat(&store, &header, fv.HeaderLength, sizeof(header)) != sizeof(header) ||
	    memcmp(&header.Signature, &auth_store_guid, sizeof(auth_store_guid)))
		return -1;

	offset = fv.HeaderLength + sizeof(header);
	end = fv.HeaderLength + header.Size;

	while (offset + sizeof(var) <= end) {
		if (rdev_readat(&store, &var, offset, sizeof(var)) != sizeof(var))
			return -1;
		if (var.StartId != VARIABLE_DATA)
			break;

		if ((var.State == VAR_ADDED ||
		     var.State == (VAR_ADDED & VAR_IN_DELETED_TRANSITION)) &&
		    !memcmp(&var.VendorGuid, &coreboot_guid, sizeof(coreboot_guid))) {
			var.State &= VAR_DELETED;
			if (rdev_writeat(&store, &var.State, offset + offsetof(typeof(var), State),
					 sizeof(var.State)) != sizeof(var.State))
				return -1;
			count++;
		}

		offset += ALIGN_UP(sizeof(var) + var.NameSize + var.DataSize, HEADER_ALIGNMENT);
	}

	return count;
}
