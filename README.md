# coreboot

This tree adds [coreboot](https://coreboot.org) support, with an edk2 (UEFI) payload and a setup menu,
for:

| | PRIME N100I-D D4 | TUF GAMING B760M-PLUS D4 | ROG STRIX B760-I GAMING WIFI | ROG STRIX B760-G GAMING WIFI | PRIME Z790M-PLUS | ROG STRIX Z690-A GAMING WIFI D4 |
|---|---|---|---|---|---|---|
| Board directory (`src/mainboard/asus/`) | `prime-n100i-d-d4` | `lga1700-series`, variant `tuf-b760m-plus-d4` | `lga1700-series`, variant `rog-strix-b760-i` | `lga1700-series`, variant `rog-strix-b760-g` | `lga1700-series`, variant `prime-z790m-plus` | `lga1700-series`, variant `rog-strix-z690-a-d4` |
| CPU | Intel N100, soldered (Alder Lake-N) | LGA1700 | LGA1700 | LGA1700 | LGA1700 | LGA1700 |
| Memory | DDR4 SO-DIMM, one slot | DDR4 DIMM, four slots | DDR5 DIMM, two slots | DDR5 DIMM, four slots | DDR5 DIMM, four slots | DDR4 DIMM, four slots |
| Vendor BIOS used as reference | 0405 | 1846 | 1840 and 1846 | 1846 | 1846 | 4601 and 4701 |
| State | Boots Linux, in testing | Boots Linux, in testing | Boots Linux, in testing | Boots Linux and Windows, in testing | Boots Linux, in testing | Boots Linux, in testing |

The upstream README is in [README_coreboot.md](README_coreboot.md). The boards also have pages
with more detail: [PRIME N100I-D D4](Documentation/mainboard/asus/prime-n100i-d-d4.md),
[TUF GAMING B760M-PLUS D4](Documentation/mainboard/asus/tuf-b760m-plus-d4.md),
[ROG STRIX B760-I](Documentation/mainboard/asus/rog-strix-b760-i.md),
[ROG STRIX B760-G](Documentation/mainboard/asus/rog-strix-b760-g.md),
[PRIME Z790M-PLUS](Documentation/mainboard/asus/prime-z790m-plus.md) and
[ROG STRIX Z690-A](Documentation/mainboard/asus/rog-strix-z690-a-d4.md).

The LGA1700 boards share their code in `src/mainboard/asus/lga1700-series`. What differs is in
`variants/<board>/`: the fan headers, onboard devices and menu texts (`include/variant/board.h`), pads,
device tree, memory slots, Super I/O setup and flash map. The directory also has a draft for the
[ROG STRIX Z790-I GAMING WIFI](Documentation/mainboard/asus/rog-strix-z790-i.md), which has never been booted.

> **Before you flash:** read the whole chip with an external programmer and keep that file. It holds
> the serial number, the UUID and the Intel ME data of your board, and nothing else does. A bad
> image can only be repaired with an external programmer.

## Building

With the coreboot build tools installed, for example for the ROG STRIX B760-G:

```bash
git submodule update --init --checkout
make crossgcc-i386 CPUS=$(nproc)
cat > .config <<EOF
CONFIG_VENDOR_ASUS=y
CONFIG_BOARD_ASUS_ROG_STRIX_B760_G_GAMING_WIFI=y
CONFIG_PAYLOAD_EDK2=y
# CONFIG_CONSOLE_SERIAL is not set
EOF
make olddefconfig
make -j$(nproc)
```

The result is `build/coreboot.rom`. Only its BIOS region has content, so never write the whole file to the
chip. The configuration for the other boards is on the [building page](Documentation/asus-boards/building.md),
and how to install the image on the [flashing page](Documentation/asus-boards/flashing.md).

## Documentation

| Page | Content |
|---|---|
| [Hardware](Documentation/asus-boards/hardware.md) | Flash chips, Super I/O, LAN, slots, fan headers, and what the LEDs mean |
| [Building](Documentation/asus-boards/building.md) | Tools and the configuration for each board |
| [Flashing](Documentation/asus-boards/flashing.md) | Flash layout, first flash, updates, the serial number block |
| [Going back to the ASUS BIOS](Documentation/asus-boards/stock-bios.md) | With the ASUS `.CAP` file or with your backup |
| [Updating without a programmer](Documentation/asus-boards/capsule-update.md) | Signed update files (UEFI capsules) |
| [Setup options](Documentation/asus-boards/setup-options.md) | Menus and defaults of each board |
| [Status](Documentation/asus-boards/status.md) | What works, known issues and open points |
| [Debugging](Documentation/asus-boards/debugging.md) | Getting a log from a boot that fails |
