# ASUS ROG STRIX Z790-I GAMING WIFI

This is a Mini-ITX LGA1700 (Alder Lake/Raptor Lake) motherboard with the Z790 chipset, DDR5
RAM and a Thunderbolt 4 controller. The port shares its code with the
[ROG STRIX B760-I GAMING WIFI](rog-strix-b760-i.md).

```{warning}
This port has never been booted. All board data comes from the vendor BIOS image (3301) and from the
other boards. Have a full backup and a tested external programmer ready.
```

## Hardware

| Item | Value |
|---|---|
| PCH | Z790, Raptor Lake PCH-S (`SOC_INTEL_RAPTORLAKE_PCH_S`) |
| Memory | DDR5, two DIMMs. SPD addresses 0x50 and 0x52 are assumed |
| Super I/O | Nuvoton NCT6798D at 0x2E, driven with the `nct6791d` driver. Its serial port is off |
| Audio | iGPU HDMI/DP audio; the onboard codec is probably on USB |
| LAN | Intel I226-V 2.5GbE on PCH RP2 |
| Thunderbolt | Onboard controller on PCH RP5 |
| Slots on the CPU | PCIEX16(G5) (00:01.0), M.2_2 (00:06.0) |
| M.2_1 | On the CPU (00:01.1, Gen5 x4, PCIEX16(G5) then runs at x8) or on the chipset (RP25, Gen4 x4) |
| SATA | SATA6G_1 and SATA6G_2 are ports 4 and 5, on the ROG FPS-II card |
| Display | HDMI on DDI B, DP on DDI D and E to the Thunderbolt controller (from the vendor VBT) |
| Flash | 32 MiB; BIOS region 0x700000-0x1FFFFFF. Chip and package not known yet |

The vendor firmware connects M.2_1 to the CPU or the chipset with Super I/O pin GP93. coreboot does
not drive it, so the slot stays as it was. Both root ports are on, and it should work either way.

## Flash layout and flashing

Only the top 16 MiB of the chip are mapped below 4 GiB, so the FMAP, the settings store and the
memory training cache must sit at 0x1000000 or above. The layout for flashrom:

```text
01000000:0100ffff mrc_cache
01010000:0108ffff settings
01090000:01090fff fmap
01290000:01291fff serial
012a0000:01ffffff coreboot
```

Coming from the vendor firmware, write `mrc_cache`, `settings`, `fmap` and `coreboot`. For
later updates, `fmap` and `coreboot` are enough, and the settings are kept:

```bash
flashrom -p internal -l layout.txt -i fmap -i coreboot -N -w coreboot.rom
```

`serial` holds the board's serial number and UUID, written by the vendor. coreboot reads them from
there (`DRIVERS_GENERIC_AMI_SMBIOS`). Writing the whole BIOS region erases them.

The build has no descriptor or ME of its own, so only write inside the BIOS region. The Device
Expansion 2 region (0x3D9000-0x6FFFFF) cannot be read by any master, and `-N` keeps flashrom from
reading it back. BIOS Lock is on by default, so turn it off in the setup menu before flashing
internally. The ASUS `.CAP` update file has a 0x1000-byte header in front of the image.

## Before the first flash

- Check the SPD addresses with the vendor firmware (`i2cdetect`). If they are wrong, the board finds no
  memory and does not boot.
- Check in the backup that the `BSA_` header is at 0x1290FFC. If not, the layout above is wrong.
- Start with one DIMM in DIMM_A1, a monitor on HDMI, a drive in M.2_2 and nothing in M.2_1.
- Watch the fans and the pump: the pump is on another channel than on the B760 boards.

## Debugging

There is no serial console. Use `CONSOLE_SPI_FLASH`, which writes the log to the flash chip. The
board has no Q-LEDs either. The power LED only blinks in S3, not during memory training.

## Setup options

Those of the [ROG STRIX B760-I](rog-strix-b760-i.md#setup-options), with these differences:

- **Memory profile:** none, the memory runs at JEDEC speed.
- **Fans:** CPU_FAN, CHA_FAN and AIO_PUMP. The two small heatsink fans follow the CPU temperature.
- **PCI Express:** link speed for PCIEX16(G5), M.2_1 while it is on the CPU, M.2_2 and the chipset slots.
  The vendor firmware sets up four chips that may condition the Gen5 signals, and coreboot does not. If
  a Gen5 card or drive is unstable, choose Gen4.
- **Deep power saving:** none, because the CLKREQ# lines of this board are not known. All PCIe clocks
  always run.
- **ErP Ready:** also cuts the standby power of the USB ports, as on the
  [ROG STRIX Z690-A](rog-strix-z690-a-d4.md). If the power button does not turn the board on, disconnect
  it from mains power for a moment, then set the option to Disabled.

## Status

Everything is untested.
