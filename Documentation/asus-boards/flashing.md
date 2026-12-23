# Flashing

[Back to the overview](../../README.md)

> **Before you flash:** read the whole chip with an external programmer and keep that file. See the warning in the
> [overview](../../README.md).

## Flash layout

All boards use the descriptor of the vendor firmware. The BIOS region is `0x500000-0xffffff` on the
PRIME N100I-D and the TUF, `0x700000-0x1ffffff` on the ROG STRIX boards and `0x800000-0x17fffff` on the
PRIME Z790M-PLUS:

| Region | PRIME N100I-D D4 | TUF GAMING B760M-PLUS D4 | ROG STRIX B760-I GAMING WIFI | ROG STRIX B760-G GAMING WIFI | PRIME Z790M-PLUS | ROG STRIX Z690-A GAMING WIFI D4 | Content |
|---|---|---|---|---|---|---|---|
| `RW_MRC_CACHE` | `0x500000-0x50ffff` | the same | `0x1000000-0x100ffff` | the same as the B760-I | `0x800000-0x80ffff` | `0x1000000-0x100ffff` | Memory training results |
| `SMMSTORE` | `0x510000-0x58ffff` | the same | `0x1010000-0x108ffff` | the same as the B760-I | `0x810000-0x88ffff` | `0x1010000-0x108ffff` | Setup options, boot entries, Secure Boot keys |
| `FMAP` | `0x590000-0x590fff` | the same | `0x1090000-0x1090fff` | the same as the B760-I | `0x890000-0x890fff` | `0x1090000-0x1090fff` | Map of the regions |
| `VENDOR_DMI` | `0x680000-0x680fff` | `0x6a0000-0x6a0fff` | `0x1290000-0x1291fff` | the same as the B760-I | `0xa90000-0xa90fff` | `0x1190000-0x1191fff` | Serial number and UUID, written by ASUS |
| `COREBOOT` | `0x690000-0xffffff` | `0x6b0000-0xffffff` | `0x12a0000-0x1ffffff` | the same as the B760-I | `0xaa0000-0x17fffff` | `0x11a0000-0x1ffffff` | coreboot and the payload |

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

## Layout files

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

ROG STRIX B760-I GAMING WIFI and ROG STRIX B760-G GAMING WIFI:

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

## From the vendor firmware

The areas for the settings and the memory training still hold vendor data, so write them too. This keeps
the serial number block:

```bash
flashrom -p PROGRAMMER -l layout.txt -i mrc_cache -i settings -i fmap -i coreboot -N -w build/coreboot.rom
```

The vendor firmware of the ROG STRIX B760-G and Z690-A has the flash write protection on, so the first flash
needs an external programmer (3.3 V).

The first boot trains the memory without saved results. On the ROG STRIX Z690-A with 64 GB that took about a
minute. Later boots are much faster.

## Updating coreboot

This keeps the serial number block and the settings:

```bash
flashrom -p PROGRAMMER -l layout.txt -i fmap -i coreboot -N -w build/coreboot.rom
```

Settings that were saved before stay as they are, even if a new version has other defaults.

## Restoring the serial number block

Flashing the whole BIOS region (`--ifd -i bios`) erases the block. That includes a restore of the plain
vendor BIOS, and coreboot images from before the block was reserved. To put it back, copy it from the
backup you made of the same board:

```bash
flashrom -p PROGRAMMER -l layout.txt -i serial -N -w backup.rom
```

## Going back to the vendor firmware

See [stock-bios.md](stock-bios.md).

## Flashing from Linux

`-p internal` works on the TUF, the ROG STRIX B760-I and the ROG STRIX Z690-A for the BIOS region. It is not
confirmed on the ROG STRIX B760-G and has not been tried on the PRIME N100I-D. **BIOS Lock** is on by default and blocks this, so
turn it off in the setup menu first and back on afterwards. To build an image with it off by default, add
`# CONFIG_BOOTMEDIA_SMM_BWP is not set` to `.config`, before `make olddefconfig`. The kernel may also need the `iomem=relaxed` parameter. An external programmer works either way.
