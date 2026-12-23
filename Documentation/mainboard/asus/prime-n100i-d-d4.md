# ASUS PRIME N100I-D D4

This is a Mini-ITX motherboard with a soldered Intel N100 (Alder Lake-N) and DDR4 RAM. It has no fan
from the factory.

```{warning}
This port is a work in progress. It boots Linux through the edk2 payload, but not everything has been
tested (see Status). Keep a full backup and an external programmer ready.
```

## Hardware

| Item | Value |
|---|---|
| SoC | Intel N100, Alder Lake-N (`SOC_INTEL_ALDERLAKE_PCH_N`) |
| Memory | DDR4, one SO-DIMM, SPD at 0x50 |
| Super I/O | Nuvoton NCT6798D at 0x2E (chip ID 0xd42b), driven with the `nct6791d` driver |
| Audio | Realtek ALC897 (subsystem 0x104387FB) and iGPU HDMI/DP audio |
| LAN | Realtek RTL8111H 1GbE on RP7 |
| USB | xHCI of the SoC, with an ASMedia ASM1074 hub for the U32G1_E1 to E4 ports |
| Slots | PCIEX1(G3) (RP4), M.2 (RP9, PCIe 3.0 x2, or SATA port 1), M.2(WIFI) (RP12 or CNVi) |
| SATA | The onboard connector is port 0 |
| Display | HDMI on DDI B, DisplayPort on DDI A, and a DisplayPort output on TC1 that probably feeds the VGA connector (from the vendor VBT) |
| Flash | GigaDevice GD25B128ESIG, 16 MiB, SOIC-8 (208 mil), soldered; BIOS region 0x500000-0xFFFFFF |

## Flash layout and flashing

The layout for flashrom:

```text
00500000:0050ffff mrc_cache
00510000:0058ffff settings
00590000:00590fff fmap
00680000:00680fff serial
00690000:00ffffff coreboot
```

Coming from the vendor firmware, write `mrc_cache`, `settings`, `fmap` and `coreboot`. For
later updates, `fmap` and `coreboot` are enough, and the settings are kept:

```bash
flashrom -p PROGRAMMER -l layout.txt -i fmap -i coreboot -N -w coreboot.rom
```

`PROGRAMMER` is the external programmer, for example `ch341a_spi`. Flashing from Linux with
`-p internal` has not been tried on this board.

`serial` holds the board's serial number and UUID, written by the vendor. coreboot reads them from
there (`DRIVERS_GENERIC_AMI_SMBIOS`). Writing the whole BIOS region erases them.

The build has no descriptor or ME region of its own, so only write inside the BIOS region.

## Status

### Working

- DDR4 training, and booting Linux through edk2
- NVMe in the M.2 slot, LAN, and a PCIe Wi-Fi card with Bluetooth
- One digital display output, also in the edk2 menu
- S3 suspend
- Intel PTT (firmware TPM 2.0), and the serial number and UUID from the vendor's block
- PCIe ASPM L1, clock power management and L1 substates on the SSD, the LAN and the Wi-Fi card
- Updates with a capsule (`.cap`)

The power LED blinks fast during memory training. If that never stops, the memory setup hangs: turn
the board off and on.

### Setup options

With edk2 and SMMSTORE, edk2 shows a coreboot setup menu. The options and their defaults are listed in
[Setup options](../../asus-boards/setup-options.md#prime-n100i-d-d4). Clearing CMOS sets them all back
to their defaults; the board restarts once by itself while doing so. Boot entries and Secure Boot keys
stay.

### Untested

- Sound, SATA drives, the PCIe x1 slot and a CNVi Wi-Fi module
- VGA, and the second digital display output
- In-band ECC, and SAGV together with XMP. The board boots with XMP, but the memory voltage has not
  been measured
- Resizable BAR
