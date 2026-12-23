# Building

[Back to the overview](../../README.md)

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

Configuration for the ROG STRIX B760-G GAMING WIFI:

```bash
cat > .config <<EOF
CONFIG_VENDOR_ASUS=y
CONFIG_BOARD_ASUS_ROG_STRIX_B760_G_GAMING_WIFI=y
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
