# coreboot

This tree adds [coreboot](https://coreboot.org) support, with an edk2 (UEFI) payload and a setup menu,
for:

| | PRIME N100I-D D4 | TUF GAMING B760M-PLUS D4 | ROG STRIX B760-I GAMING WIFI | PRIME Z790M-PLUS | ROG STRIX Z690-A GAMING WIFI D4 |
|---|---|---|---|---|---|
| Board directory (`src/mainboard/asus/`) | `prime-n100i-d-d4` | `lga1700-series`, variant `tuf-b760m-plus-d4` | `lga1700-series`, variant `rog-strix-b760-i` | `lga1700-series`, variant `prime-z790m-plus` | `lga1700-series`, variant `rog-strix-z690-a-d4` |
| CPU | Intel N100, soldered (Alder Lake-N) | LGA1700 | LGA1700 | LGA1700 | LGA1700 |
| Memory | DDR4 SO-DIMM, one slot | DDR4 DIMM, four slots | DDR5 DIMM, two slots | DDR5 DIMM, four slots | DDR4 DIMM, four slots |
| Vendor BIOS used as reference | 0405 | 1846 | 1840 and 1846 | 1846 | 4601 and 4701 |
| State | Boots Linux, in testing | Boots Linux, in testing | Boots Linux, in testing | Boots Linux, in testing | Boots Linux, in testing |

The upstream README is in [README_coreboot.md](README_coreboot.md). The LGA1700 boards also have pages
with more detail: [TUF GAMING B760M-PLUS D4](Documentation/mainboard/asus/tuf-b760m-plus-d4.md),
[ROG STRIX B760-I](Documentation/mainboard/asus/rog-strix-b760-i.md),
[PRIME Z790M-PLUS](Documentation/mainboard/asus/prime-z790m-plus.md) and
[ROG STRIX Z690-A](Documentation/mainboard/asus/rog-strix-z690-a-d4.md).

The LGA1700 boards share their code in `src/mainboard/asus/lga1700-series`. What differs is in
`variants/<board>/`: the fan headers, onboard devices and menu texts (`include/variant/board.h`), pads,
device tree, memory slots, Super I/O setup and flash map. The directory also has drafts for the
[ROG STRIX B760-G GAMING WIFI](Documentation/mainboard/asus/rog-strix-b760-g.md) and
[ROG STRIX Z790-I GAMING WIFI](Documentation/mainboard/asus/rog-strix-z790-i.md), which have never been booted.

> **Before you flash:** read the whole chip with an external programmer and keep that file. It holds
> the serial number, the UUID and the Intel ME data of your board, and nothing else does. A bad
> image can only be repaired with an external programmer.

## Hardware

| | PRIME N100I-D D4 | TUF GAMING B760M-PLUS D4 | ROG STRIX B760-I GAMING WIFI | PRIME Z790M-PLUS | ROG STRIX Z690-A GAMING WIFI D4 |
|---|---|---|---|---|---|
| Flash chip | GigaDevice GD25B128ESIG, 16 MiB, 3.3 V, SOIC-8 (208 mil), soldered | GigaDevice GD25B128ESIG | XMC XM25QH256C, 32 MiB, 3.3 V, WSON-8, soldered (a clip does not fit: use a WSON-8 probe) | Two chips, 8 MiB and 16 MiB. The BIOS region is the whole 16 MiB one | One chip, 32 MiB |
| Super I/O | Nuvoton NCT6798D | Nuvoton NCT6798D | Nuvoton NCT6798D | Nuvoton NCT6798D | Nuvoton NCT6798D |
| Audio | Realtek ALC897 | Realtek ALC897 | Realtek ALC1168 | Realtek ALC897 | USB codec |
| LAN | Realtek RTL8111H, 1 Gb/s | Realtek RTL8125, 2.5 Gb/s | Intel I226-V, 2.5 Gb/s | Intel I219-V, 1 Gb/s | Intel I225-V, 2.5 Gb/s |
| M.2 | One SSD slot (PCIe 3.0 x2 or SATA), one Wi-Fi slot | PCIe SSD slots | M.2_1 (CPU) and M.2_2 (chipset) SSD slots, one Wi-Fi slot (PCIe or CNVi) | M.2_1 (CPU), M.2_2 and M.2_3 (chipset; M.2_3 also SATA) SSD slots, one Wi-Fi slot (PCIe or CNVi) | M.2_1 (CPU), M.2_2, M.2_3 and M.2_4 (chipset; M.2_4 also SATA) SSD slots. Wi-Fi is CNVi |
| Fan headers | One, CHA_FAN | CPU_FAN, CHA_FAN1 to 3, AIO_PUMP | CPU_FAN, CHA_FAN, AIO_PUMP | CPU_FAN, CHA_FAN1 to 3, AIO_PUMP | CPU_FAN, CHA_FAN1 to 5, AIO_PUMP |
| Display | HDMI, DisplayPort, VGA | HDMI, DisplayPort | HDMI, DisplayPort | HDMI, DisplayPort | HDMI, DisplayPort |

## Building

The usual [coreboot build tools](https://doc.coreboot.org/tutorial/part1.html) are needed. Once per
checkout:

```bash
git submodule update --init --checkout
make crossgcc-i386 CPUS=$(nproc)
```

Configuration for the PRIME N100I-D D4:

```bash
cat > .config <<EOF
CONFIG_VENDOR_ASUS=y
CONFIG_BOARD_ASUS_PRIME_N100I_D_D4=y
CONFIG_PAYLOAD_EDK2=y
# CONFIG_CONSOLE_SERIAL is not set
EOF
```

Configuration for the TUF GAMING B760M-PLUS D4:

```bash
cat > .config <<EOF
CONFIG_VENDOR_ASUS=y
CONFIG_BOARD_ASUS_TUF_B760M_PLUS_D4=y
CONFIG_PAYLOAD_EDK2=y
# CONFIG_CONSOLE_SERIAL is not set
EOF
```

Configuration for the ROG STRIX B760-I GAMING WIFI:

```bash
cat > .config <<EOF
CONFIG_VENDOR_ASUS=y
CONFIG_BOARD_ASUS_ROG_STRIX_B760_I_GAMING_WIFI=y
CONFIG_PAYLOAD_EDK2=y
# CONFIG_CONSOLE_SERIAL is not set
EOF
```

Configuration for the PRIME Z790M-PLUS:

```bash
cat > .config <<EOF
CONFIG_VENDOR_ASUS=y
CONFIG_BOARD_ASUS_PRIME_Z790M_PLUS=y
CONFIG_PAYLOAD_EDK2=y
# CONFIG_CONSOLE_SERIAL is not set
EOF
```

Configuration for the ROG STRIX Z690-A GAMING WIFI D4:

```bash
cat > .config <<EOF
CONFIG_VENDOR_ASUS=y
CONFIG_BOARD_ASUS_ROG_STRIX_Z690_A_GAMING_WIFI_D4=y
CONFIG_PAYLOAD_EDK2=y
# CONFIG_CONSOLE_SERIAL is not set
EOF
```

Then, for any board:

```bash
make olddefconfig
make -j$(nproc)
```

The result is `build/coreboot.rom`. Only its BIOS region has content: there is no flash descriptor or
ME firmware in it, so never write the whole file to the chip.

Start from these short files, not from an older full `.config`. An older one can still select the
default flash layout, which overwrites the serial number block. On the ROG STRIX Z690-A it can also keep
the PCIe L1 substates off.

A full `.config` from before the LGA1700 boards were merged also holds the old paths of the flash map
and the video BIOS table. Delete its `CONFIG_FMDFILE` and `CONFIG_INTEL_GMA_VBT_FILE` lines, then run
`make olddefconfig`.

## Flash layout

All boards use the descriptor of the vendor firmware. The BIOS region is `0x500000-0xffffff` on the
PRIME N100I-D and the TUF, `0x700000-0x1ffffff` on both ROG STRIX boards and `0x800000-0x17fffff` on the
PRIME Z790M-PLUS:

| Region | PRIME N100I-D D4 | TUF GAMING B760M-PLUS D4 | ROG STRIX B760-I GAMING WIFI | PRIME Z790M-PLUS | ROG STRIX Z690-A GAMING WIFI D4 | Content |
|---|---|---|---|---|---|---|
| `RW_MRC_CACHE` | `0x500000-0x50ffff` | the same | `0x1000000-0x100ffff` | `0x800000-0x80ffff` | `0x1000000-0x100ffff` | Memory training results |
| `SMMSTORE` | `0x510000-0x58ffff` | the same | `0x1010000-0x108ffff` | `0x810000-0x88ffff` | `0x1010000-0x108ffff` | Setup options, boot entries, Secure Boot keys |
| `FMAP` | `0x590000-0x590fff` | the same | `0x1090000-0x1090fff` | `0x890000-0x890fff` | `0x1090000-0x1090fff` | Map of the regions |
| `VENDOR_DMI` | `0x680000-0x680fff` | `0x6a0000-0x6a0fff` | `0x1290000-0x1291fff` | `0xa90000-0xa90fff` | `0x1190000-0x1191fff` | Serial number and UUID, written by ASUS |
| `COREBOOT` | `0x690000-0xffffff` | `0x6b0000-0xffffff` | `0x12a0000-0x1ffffff` | `0xaa0000-0x17fffff` | `0x11a0000-0x1ffffff` | coreboot and the payload |

The ROG STRIX boards have a 32 MiB chip, but only its top 16 MiB (from `0x1000000`) can be read when the board
starts. Everything coreboot reads has to be there: on the B760-I, an image with the map of the regions below
`0x1000000` stops with the CPU Q-LED lit. The vendor firmware also keeps what it needs at boot in the top 16 MiB.
`0x700000-0xffffff` is left unused.

On the PRIME Z790M-PLUS the addresses count through both chips. The first 8 MiB, with the descriptor, the
MAC address of the LAN and the ME, are the smaller chip. An external programmer on the 16 MiB chip sees the
BIOS region from address 0, so take `0x800000` off all addresses there.

### Serial number and UUID

ASUS stores both in one block: 8 KiB on the ROG STRIX boards, 4 KiB on the others. coreboot leaves the
block where it is and reads the values from it (`src/drivers/generic/ami_smbios`), so the images you build
hold no data of your board.

If the block is empty, the serial number shows as `123456789` and the UUID as zeros. You can check with
`sudo dmidecode -t system -t baseboard`.

## Flashing

Save the layout of your board as `layout.txt`. PRIME N100I-D D4:

```text
00500000:0050ffff mrc_cache
00510000:0058ffff settings
00590000:00590fff fmap
00680000:00680fff serial
00690000:00ffffff coreboot
```

TUF GAMING B760M-PLUS D4:

```text
00500000:0050ffff mrc_cache
00510000:0058ffff settings
00590000:00590fff fmap
006a0000:006a0fff serial
006b0000:00ffffff coreboot
```

ROG STRIX B760-I GAMING WIFI:

```text
01000000:0100ffff mrc_cache
01010000:0108ffff settings
01090000:01090fff fmap
01290000:01291fff serial
012a0000:01ffffff coreboot
```

PRIME Z790M-PLUS, for `-p internal`:

```text
00800000:0080ffff mrc_cache
00810000:0088ffff settings
00890000:00890fff fmap
00a90000:00a90fff serial
00aa0000:017fffff coreboot
```

ROG STRIX Z690-A GAMING WIFI D4:

```text
01000000:0100ffff mrc_cache
01010000:0108ffff settings
01090000:01090fff fmap
01190000:01191fff serial
011a0000:01ffffff coreboot
```

Replace `PROGRAMMER` below with your flashrom programmer, for example `ch341a_spi`.

### From the vendor firmware

The areas for the settings and the memory training still hold vendor data, so write them too. This keeps
the serial number block:

```bash
flashrom -p PROGRAMMER -l layout.txt -i mrc_cache -i settings -i fmap -i coreboot -N -w build/coreboot.rom
```

The vendor firmware of the ROG STRIX Z690-A has the flash write protection on, so the first flash needs an
external programmer (3.3 V).

The first boot trains the memory without saved results. On the ROG STRIX Z690-A with 64 GB that took about a
minute. Later boots are much faster.

### Updating coreboot

This keeps the serial number block and the settings:

```bash
flashrom -p PROGRAMMER -l layout.txt -i fmap -i coreboot -N -w build/coreboot.rom
```

Settings that were saved before stay as they are, even if a new version has other defaults.

### Updating without a programmer

An image can be built to accept signed update files (UEFI capsules). It checks the signature and writes
the update during a restart, even with **BIOS Lock** on. Only the `COREBOOT` region is replaced, so the settings and
the serial number block stay. This has not worked on the boards so far.

> There is no second copy of the firmware on the chip. If the power fails during the update, or the new
> version does not boot, you need the external programmer.

**Signing key.** Make your own chain of three certificates as described in
`BaseTools/Source/Python/Pkcs7Sign/Readme.md` of the edk2 tree, in a folder `keys` next to this
one. Do not use the default ones: they are public, so anybody could sign an update for your board. Keep the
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

### Restoring the serial number block

Flashing the whole BIOS region (`--ifd -i bios`) erases the block. That includes a restore of the plain
vendor BIOS, and coreboot images from before the block was reserved. To put it back, copy it from the
backup you made of the same board:

```bash
flashrom -p PROGRAMMER -l layout.txt -i serial -N -w backup.rom
```

### Going back to the vendor firmware

Write only the BIOS region of your own backup:

```bash
flashrom -p PROGRAMMER --ifd -i bios -N -w backup.rom
```

- Without a backup, use the ASUS update file. Remove its header first with
  `tail -c +4097 FILE.CAP > vendor.rom`. It has no serial number or UUID.
- Do not write the ME region of an update file: it lacks the data of your board.

### Flashing from Linux

`-p internal` works on the TUF and both ROG STRIX boards for the BIOS region. It has not been tried on the
PRIME N100I-D. **BIOS Lock** is on by default and blocks this, so
turn it off in the setup menu first and back on afterwards. To build an image with it off by default, add
`# CONFIG_BOOTMEDIA_SMM_BWP is not set` to `.config`, before `make olddefconfig`. The kernel may also need the `iomem=relaxed` parameter. An external programmer works either way.

## Setup options

Open the setup of edk2 and choose the coreboot menu. Clearing CMOS puts all options back to their
defaults, and the board restarts by itself. The clear erases the whole settings store, so the
boot entries and Secure Boot keys go too.

### PRIME N100I-D D4

| Menu | Option | Default |
|---|---|---|
| CPU | Turbo Boost | On |
| | Power Limit 1 / 2 | 6 W / 25 W, both up to 25 W |
| | Package power limit lock | On |
| | CPU temperature limit | 105 °C |
| | VT-d | On |
| Memory | Memory profile (JEDEC, XMP 1, XMP 2) | JEDEC |
| | Maximum memory speed | Auto |
| | Memory voltage (1.20, 1.25, 1.35, 1.40 V) | Auto |
| | Memory speed switching (SAGV) | On |
| | In-band ECC | Off |
| Fan | Fan type (auto, PWM, DC) | Auto |
| | Fan profile (Quiet, Normal, Full speed) | Normal |
| Devices | Graphics reserved memory | 64 MB |
| | HD Audio, Realtek LAN | On |
| | SATA hot plug (onboard connector) | Off |
| | Resizable BAR (up to 64 GiB, not tested) | On |
| | PCIe power saving (ASPM) | L1 |
| | PCIe clock power management | On |
| | PCIe L1 substates | L1.1 and L1.2 |
| | PCIe link speed | Auto |
| | Legacy IO low latency | Off |
| Power | Restore AC power after loss | Power off |
| | ErP Ready | On, for power off and hibernate |
| | Wake on LAN / PCIe, Turn on daily | Off, need ErP Ready to be disabled |
| Security | BIOS Lock | On |
| | Intel Management Engine | Enabled |
| | TPM device (Intel PTT or the SPI TPM header) | Intel PTT |

- The board has no fan from the factory. Raise Power Limit 1 only if it has airflow.
- **Memory voltage:** Auto is 1.20 V, or what the XMP profile asks for.
- **If the board hangs with changed memory options** (power LED keeps blinking fast): turn it off and on with the
  power button. It then starts with the default memory options, and keeps doing so until you change one of them or
  start once with the defaults. With the reset button this takes five tries. New, not tested on the board yet.
- The ME and PTT may restart the board a few times on the first boots.

### TUF GAMING B760M-PLUS D4

| Menu | Options |
|---|---|
| CPU | Power limits and their lock, Turbo Boost, Energy Efficient Turbo, Hyper-Threading, maximum ratios, active cores, temperature limit, package C-state limit, VT-d |
| Memory | JEDEC (default) or XMP profile 1 / 2 with a speed limit, SAGV (off by default, Intel's default) |
| Voltages | None by default. With the build option "Voltage settings in the setup menu": DRAM, CPU input, PLL termination, CPU 1.8 V, chipset |
| Fans | Profile for each header, with a manual curve, and pump speed |
| | Fan type: PWM by default for CPU_FAN, auto detect for the others |
| Onboard Devices | Audio, LAN, SATA, ASMedia USB, SATA hot plug, CPU graphics, primary display |
| PCI Express | Resizable BAR (on, up to 64 GiB), link speeds, ASPM for CPU and chipset slots, deep power saving (L1.1 and L1.2) for M.2_1 and the CPU x16 slot (both on) |
| Power | ErP Ready (on), wake on LAN / PCIe, daily start, power after AC loss |
| Security | BIOS Lock (on), Intel Management Engine (on), TPM device (Intel PTT) |

The ranges and defaults are on the
[page of the board](Documentation/mainboard/asus/tuf-b760m-plus-d4.md#setup-options).

### ROG STRIX B760-I GAMING WIFI

The same menus as on the TUF, with these differences:

| Menu | Options |
|---|---|
| Memory | JEDEC (default) or XMP profile 1 / 2 with a speed limit and exact timings, SAGV |
| Voltages | None |
| Fans | CPU_FAN, CHA_FAN and AIO_PUMP. Fan type: PWM by default for CPU_FAN, auto detect offered on all |
| Onboard Devices | Audio, Intel LAN, SATA, Wi-Fi, Bluetooth, SATA hot plug, CPU graphics, primary display |
| PCI Express | Also deep power saving (L1.1 and L1.2) for M.2_2 and the Intel LAN. All three, with M.2_1, are on by default |

More on the [page of the board](Documentation/mainboard/asus/rog-strix-b760-i.md#setup-options).

### PRIME Z790M-PLUS

The same menus as on the TUF, with these differences:

| Menu | Options |
|---|---|
| CPU | Energy Efficient Turbo is on by default |
| Memory | JEDEC (default) or XMP profile 1 / 2 with a speed limit and exact timings, SAGV (on by default) |
| Voltages | None |
| Onboard Devices | Audio, Intel LAN, Wi-Fi, Bluetooth, SATA, SATA hot plug, CPU graphics, primary display |
| PCI Express | Also deep power saving for M.2_2, M.2_3 and the M.2 Wi-Fi slot. All four, with M.2_1, are on by default |

More on the [page of the board](Documentation/mainboard/asus/prime-z790m-plus.md#setup-options).

### ROG STRIX Z690-A GAMING WIFI D4

The same menus as on the TUF, with these differences:

| Menu | Options |
|---|---|
| Memory | SAGV only (off by default). No XMP: the memory runs at JEDEC speed |
| Voltages | None |
| Fans | CPU_FAN, CHA_FAN1 to 5 and AIO_PUMP. Fan type: PWM by default for CPU_FAN, auto detect offered on all |
| Onboard Devices | HDMI and DisplayPort audio, Intel LAN, SATA6G_1-4 controller, SATA6G_E controller, Wi-Fi, Bluetooth, SATA hot plug (SATA6G_1-4), CPU graphics, primary display |
| PCI Express | Deep power saving (L1.1 and L1.2) for M.2_1 to M.2_4, PCIEX16(G5), PCIEX16(G3), PCIEX1(G3) and the Intel LAN. All eight are on by default |

More on the [page of the board](Documentation/mainboard/asus/rog-strix-z690-a-d4.md#setup-options).

If the board stops booting with SAGV on, clear CMOS: it does not go back to the defaults by itself.

## LEDs

| Board | LED | Meaning |
|---|---|---|
| All | Power LED, slow blink | Asleep (S3) |
| PRIME N100I-D D4, PRIME Z790M-PLUS | Power LED, fast blink | Memory training. If it never stops, the memory setup hangs: turn the board off and on |
| TUF GAMING B760M-PLUS D4, ROG STRIX B760-I GAMING WIFI, ROG STRIX Z690-A GAMING WIFI D4 | Q-LED CPU, DRAM, VGA, BOOT | Boot stage. The one that stays lit shows where the boot stopped. Off when waking from sleep |

## Status

| | PRIME N100I-D D4 | TUF GAMING B760M-PLUS D4 | ROG STRIX B760-I GAMING WIFI | PRIME Z790M-PLUS | ROG STRIX Z690-A GAMING WIFI D4 |
|---|---|---|---|---|---|
| Boot to Linux through edk2 | Works | Works | Works | Works | Works |
| Picture in the edk2 menu | Works | Works | Works | Works | Not confirmed |
| Suspend (S3) | Works | Works | Works | Works | Works |
| NVMe, LAN, Wi-Fi | Work | Work | Work: M.2_1, M.2_2, Intel LAN, Wi-Fi card in the M.2 slot | Work: M.2_1, M.2_2, M.2_3, Intel LAN. Wi-Fi card in the M.2 slot found, connection not tested | Work: M.2_1, M.2_2, Intel LAN, onboard Wi-Fi and Bluetooth. M.2_3 and M.2_4 not tested |
| PCIe x16 slot | - | Works | Works | Not tested | Card found in PCIEX16(G5) and PCIEX16(G3), not tested further |
| HDMI / DisplayPort | One digital output works, the other is unconfirmed | Both work | Both work | Not tested one by one | Both work |
| VGA | Not tested | - | - | - | - |
| SATA | Controller found, no drive tested | Works | Works | Controller found, no drive tested | Both controllers found, SATA6G_E in AHCI mode. No drive tested on SATA6G_1-4 or SATA6G_E |
| Audio | Codec found, sound not tested | Works | Works | Controller found, sound not tested | Works |
| USB | Keyboard and USB 3 drive work, not every port tested | Not every port tested | Works | Not every port tested | Works |
| XMP | Boots with it; the voltage has not been measured | Option present, see the board's page | Works at 5200 and 5600 MT/s with an i3-12100, voltages checked. 6000 hung in training, see below | Option present, not tested | Not available. 4x 16 GB work at 3200 MT/s (JEDEC) |
| Intel PTT (TPM 2.0) | Works | Works | Works | Works | Works |
| Serial number and UUID | Work | Work | Work | Work | Work |
| Fan control | Fan detected and running | Under load not tested | Works, the fans follow the load | Not tested, used without fans | Works on CPU_FAN, the other headers are not tested |
| ASPM L1, clock PM, L1 substates | Active on the SSD, LAN and Wi-Fi | L1 works on the CPU slots, L1.2 is enabled on M.2_1. The CLKREQ# lines of the chipset slots are not known | L1 works. L1.1 and L1.2 work on M.2_1, M.2_2 and the LAN (Linux's igc driver keeps L1.2 off on the LAN) | L1 and L1.2 work on M.2_1, M.2_2, M.2_3 and the Wi-Fi card. The idle CPU package reaches C8 (88 % of the time), as with the vendor firmware | L1 is on. The board works with deep power saving on, also after suspend. Whether each link reaches L1.2 has not been measured |

### Known issues and open points

- **PRIME N100I-D D4:** the CPU package sleeps no deeper than C3 when idle (2.3 to 2.7 W measured). The
  cause is not known yet.
- **PRIME N100I-D D4:** in-band ECC is untested. If the board hangs with it, turn it off and on; clear CMOS if
  that does not help.
- **PRIME N100I-D D4:** SAGV together with XMP is untested.
- **All:** update files (UEFI capsules) have not worked on the boards so far.
- **TUF GAMING B760M-PLUS D4:** the fan type options have not been tried yet.
- **ROG STRIX B760-I GAMING WIFI:** the CNVi Wi-Fi module has not been tried yet.
- **TUF GAMING B760M-PLUS D4, ROG STRIX B760-I GAMING WIFI, PRIME Z790M-PLUS:** deep power saving for M.2_1 and the CPU x16 slot is new.
  If the board does not start with a drive or card there, take it out and turn the option off. Clearing CMOS turns it on again.
  The x16 slot was tested on the ROG STRIX B760-I only, with an Arc B580 and a USB card.
- **ROG STRIX B760-I GAMING WIFI:** XMP was tested with one kit (2x 32 GB, DDR5-6600) and an i3-12100. Its 6000
  profile hung in memory training at full speed, and boots at 5200 and 5600. If yours hangs, lower the maximum XMP speed. Intel's memory code picks a
  higher CAS latency than the profile asks for; the option XMP timings: Exact fixes that. There are no manual voltage options.
  Kits that ask for more than 1.435 V run at JEDEC speed.
- **TUF GAMING B760M-PLUS D4, ROG STRIX B760-I GAMING WIFI:** if memory training hangs with XMP or SAGV, turn the
  board off and on again. It then starts at JEDEC speed without SAGV. Both options go back to their defaults, on a
  TUF built with the voltage settings also a manual DRAM voltage. New, not tested on the boards yet.
- **TUF GAMING B760M-PLUS D4:** the maximum XMP speed has not been tried yet. Intel documents limits up to 2933 MT/s only.
- **ROG STRIX Z690-A GAMING WIFI D4:** deep power saving is new. If the board
  does not start with a drive in M.2_1 or a card in PCIEX16(G5), take it out and turn the option off. Clearing CMOS
  turns it on again. A device that does not use its CLKREQ# line is left without it.
- **ROG STRIX Z690-A GAMING WIFI D4:** XMP and voltage options are not available. This board sets the memory
  voltage in another way than the others, which has not been tried yet.
- **ROG STRIX Z690-A GAMING WIFI D4:** ErP Ready is new and has not been tried yet. If the power button does not turn
  the board on, disconnect it from mains power for a moment, then set the option to Disabled.

## Debugging a boot that fails

No board needs a serial adapter for this. With `CONFIG_CONSOLE_SPI_FLASH=y` in `.config`, coreboot
writes its log to the flash chip, in the `CONSOLE` region (`0x591000-0x5b0fff`, on the ROG STRIX boards from
`0x1091000`, on the PRIME Z790M-PLUS from `0x891000`). Read the chip with an external
programmer afterwards. BIOS write protection is off in such an image, as the log has to stay writable, and
the **BIOS Lock** option is hidden. The boot can stop early in ramstage when several CPU cores write to the
log, so use this only to look for errors.

When coreboot does boot, `sudo cbmem -c` prints the log (`util/cbmem`).

The log is not sent to the serial port, as that makes every boot several seconds longer. Remove the
`CONFIG_CONSOLE_SERIAL` line from `.config` to get it there, at 115200 baud on COM1.
