# Updating without a programmer

[Back to the overview](../../README.md)

An image can be built to accept signed update files (UEFI capsules). It checks the signature and writes
the update during a restart, even with **BIOS Lock** on. Only the `COREBOOT` region is replaced, so the settings and
the serial number block stay.

This works on all boards that run coreboot: PRIME N100I-D D4, TUF GAMING B760M-PLUS D4, ROG STRIX B760-I, ROG STRIX B760-G,
PRIME Z790M-PLUS and ROG STRIX Z690-A. The ROG STRIX Z790-I has never been booted.

> There is no second copy of the firmware on the chip. If the power fails during the update, or the new
> version does not boot, you need the external programmer.

**Signing key.** Make your own chain of three certificates as described in
`BaseTools/Source/Python/Pkcs7Sign/Readme.md` of the edk2 tree, in a folder `keys` next to the
coreboot tree. Do not use the default ones: they are public, so anybody could sign an update for your board. Keep the
`.key` and `signer.pem` files private and backed up. Without them you need the programmer again to
switch to new ones.

**Build.** Add this to `.config`, before `make olddefconfig`:

```text
CONFIG_DRIVERS_EFI_FW_INFO=y
CONFIG_DRIVERS_EFI_MAIN_FW_VERSION=0x14
CONFIG_DRIVERS_EFI_MAIN_FW_LSV=0x1
CONFIG_DRIVERS_EFI_UPDATE_CAPSULES=y
CONFIG_DRIVERS_EFI_GENERATE_CAPSULE=y
CONFIG_DRIVERS_EFI_CAPSULE_SIGNER_PRIVATE_CERT="../../../../../../keys/signer.pem"
CONFIG_DRIVERS_EFI_CAPSULE_OTHER_PUBLIC_CERT="../../../../../../keys/sub.pub.pem"
CONFIG_DRIVERS_EFI_CAPSULE_TRUSTED_PUBLIC_CERT="../../../../../../keys/root.pub.pem"
```

Raise `CONFIG_DRIVERS_EFI_MAIN_FW_VERSION` for every new version. If there is no `python` command, build
with `PYTHON_COMMAND=python3 make`. The update file is `build/coreboot.cap`. The first image with
this support has to be flashed with a programmer.

**From a USB drive.** Use a FAT32 drive with the `.cap` file and `CapsuleApp.efi` from edk2
(`MdeModulePkg/Application/CapsuleApp`). Start the UEFI shell from the boot menu, then, if the drive is
`fs0:` (`map -r` lists them):

```text
fs0:
CapsuleApp.efi coreboot.cap
```

With Secure Boot on, the shell and CapsuleApp do not start unless they are signed with a key you
enrolled.

**From Linux:**

```bash
sudo modprobe capsule-loader
sudo sh -c 'cat build/coreboot.cap > /dev/efi_capsule_loader'
sudo reboot
```

**Never change the flash layout this way.** If the regions of the update differ from those on the chip, the
whole BIOS region is replaced, including the settings and the serial number block. Use a
programmer for that.
