# ASUS ROG STRIX B760-G GAMING WIFI

This is a Micro-ATX LGA1700 (Alder Lake/Raptor Lake) motherboard with the B760 chipset and DDR5
RAM. The port is based on the [ROG STRIX B760-I GAMING WIFI](rog-strix-b760-i.md).

```{warning}
This port boots. 64 GB of memory, display, sound, LAN, Wi-Fi, Bluetooth, USB, suspend, power off, fan
control and an Intel Arc B580 work. SATA and DisplayPort have not been tried. The board data comes
from the vendor BIOS image (1846) and was compared with a board running it. Have a full backup and a
tested external programmer ready.
```

## Hardware

| Item | Value |
|---|---|
| PCH | B760, Raptor Lake PCH-S (`SOC_INTEL_RAPTORLAKE_PCH_S`) |
| Memory | DDR5, four DIMMs. SPD addresses 0x51 and 0x53 seen with two DIMMs, 0x50 and 0x52 assumed |
| Super I/O | Nuvoton NCT6798D at 0x2E, driven with the `nct6791d` driver |
| Audio | Realtek ALC1168 (subsystem 0x104387C5) and iGPU HDMI/DP audio |
| LAN | Intel I226-V 2.5GbE on PCH RP3 |
| Slots on the CPU | PCIEX16(G5) (00:01.0), M.2_1 (00:06.0) |
| Slots on the chipset | PCIEX16(G4) x4 (RP5), PCIEX1(G4)_1 (RP15), PCIEX1(G4)_2 (RP16), M.2_2 (RP25), M.2 Wi-Fi (RP4 or CNVi) |
| SATA | SATA6G_1 to 4 are ports 4 to 7 |
| Display | DP on DDI B and HDMI on DDI C (from the vendor VBT) |
| Flash | 32 MiB; BIOS region 0x700000-0x1FFFFFF. Macronix MX25L25673G, WSON-8 8x6 mm (no legs) |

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

- The vendor firmware blocks writes from Linux, so the first flash needs the external programmer.
- Check the SPD addresses with the vendor firmware (`i2cdetect`). If they are wrong, the board finds no
  memory and does not boot.
- Check in the backup that the `BSA_` header is at 0x1290FFC. If not, the layout above is wrong.
- Start with one DIMM, a monitor on HDMI or DisplayPort, and no cards.

## Debugging

The `COM_DEBUG` header should carry COM1 (0x3F8, 115200 8N1, 3.3 V). Its pinout is not confirmed.
`CONSOLE_SPI_FLASH` writes the log to the flash chip instead.

### Q-LED boot stages

As on the [TUF GAMING B760M-PLUS D4](tuf-b760m-plus-d4.md#q-led-boot-stages): if the boot hangs, the
LED that stays lit shows the stage.

### Setup options

Those of the [ROG STRIX B760-I](rog-strix-b760-i.md#setup-options), with these differences:

- **Memory profile:** XMP is new on this board and not tested yet.
- **Maximum memory speed:** without XMP, Auto is at most 4400 MT/s, Intel's limit for boards with four
  slots, and less with four modules. A speed set by hand is used instead, up to what the modules are rated
  for. 5600 MT/s boots and suspends with 2x 32 GB at the default voltages, no long memory test yet.
  The vendor firmware runs these modules at 5600 with 1.35 V for the memory controller and 1.25 V for the
  system agent.
- **Fans:** CPU_FAN with CPU_OPT, CHA_FAN1, CHA_FAN2 and AIO_PUMP.
- **Deep power saving:** M.2_1, M.2_2, PCIEX16(G5), PCIEX16(G4), PCIEX1(G4)_1, PCIEX1(G4)_2 and the
  Intel LAN, all on by default. A device that does not use its CLKREQ# line is left without it. If the
  board does not start with a drive in M.2_1 or a card in PCIEX16(G5), take it out and turn the option
  off. Clearing CMOS turns it on again. The three chipset slots have not been tried with a card.

## Status

Working: 64 GB of DDR5 (2x 32 GB) at 4400 MT/s, display, sound, LAN, Wi-Fi, Bluetooth, USB, suspend,
power off, fan control, two NVMe drives, an Intel Arc B580 and capsule updates. The same memory also
boots and suspends at 5600 MT/s. Linux and Windows boot.

L1.1 and L1.2 are enabled on M.2_1, M.2_2 and PCIEX16(G5), also after suspend. On the LAN, Linux's igc
driver keeps ASPM L1.2 off. How deep the idle CPU package sleeps has not been measured.

Not tested: SATA, DisplayPort, the chipset PCIe slots, XMP, the memory controller and system agent
voltage options, and a long memory test at 5600 MT/s.
