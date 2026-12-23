# ASUS PRIME Z790M-PLUS

This is a Micro-ATX LGA1700 (Alder Lake/Raptor Lake) motherboard with the Z790 chipset and DDR5
RAM. The port shares its code with the [ROG STRIX B760-I GAMING WIFI](rog-strix-b760-i.md).

```{warning}
This port is a work in progress. It boots Linux through the edk2 payload, but not everything has been
tested (see Status). Keep a full backup and an external programmer ready.
```

## Hardware

| Item | Value |
|---|---|
| PCH | Z790, Raptor Lake PCH-S (`SOC_INTEL_RAPTORLAKE_PCH_S`) |
| Tested CPU | Core i5-12400 |
| Memory | DDR5, four DIMMs, SPD at 0x50 to 0x53. Modules were seen at 0x51 and 0x53 |
| Super I/O | Nuvoton NCT6798D at 0x2E, driven with the `nct6791d` driver |
| Audio | Realtek ALC897 (subsystem 0x104387FB) and iGPU HDMI/DP audio |
| LAN | Intel I219-V 1GbE, the PCH's own controller (00:1f.6) |
| Slots on the CPU | PCIEX16(G5) (00:01.0), M.2_1 (00:06.0) |
| Slots on the chipset | PCIEX16(G4) x4 (RP21), PCIEX1(G4)_1 (RP5), PCIEX1(G4)_2 (RP6), M.2_2 (RP25), M.2_3 (RP13 or SATA port 0), M.2 Wi-Fi (RP4 or CNVi) |
| SATA | SATA6G_1 to 4 are ports 4 to 7 |
| Display | DP on DDI B and HDMI on DDI C (from the vendor VBT, the same file as on the ROG STRIX B760-I) |
| Flash | Two chips, 8 MiB and 16 MiB; the BIOS region 0x800000-0x17FFFFF is the whole second chip. Chips and packages not known yet |

## Flash layout and flashing

coreboot goes into the second flash chip only. An external programmer has to reach that one, and
sees flash address 0x800000 as its address 0.

The layout for flashrom:

```text
00800000:0080ffff mrc_cache
00810000:0088ffff settings
00890000:00890fff fmap
00a90000:00a90fff serial
00aa0000:017fffff coreboot
```

Coming from the vendor firmware, write `mrc_cache`, `settings`, `fmap` and `coreboot`. For
later updates, `fmap` and `coreboot` are enough, and the settings are kept:

```bash
flashrom -p internal -l layout.txt -i fmap -i coreboot -N -w coreboot.rom
```

`serial` holds the board's serial number and UUID, written by the vendor. coreboot reads them from
there (`DRIVERS_GENERIC_AMI_SMBIOS`). Writing the whole BIOS region erases them.

The build has no descriptor, GbE or ME region of its own, so only write inside the BIOS region.
**Never write the GbE region (0x1000-0x2FFF):** it holds the board's MAC address. The Device
Expansion 2 region (0x3DB000-0x7FFFFF) cannot be read by any master, and `-N` keeps flashrom from
reading it back. The vendor firmware protects the flash, so the first flash needs an external programmer. BIOS Lock is on by default, so turn it off in the setup menu before flashing
internally. The ASUS `.CAP` update file has a 0x1000-byte header in front of the image.

## Status

### Working

- DDR5 training, and booting Linux through edk2
- NVMe in M.2_1, M.2_2 and M.2_3
- Intel LAN
- Power-off, reboot and S3 suspend
- Intel PTT (firmware TPM 2.0), and the serial number and UUID from the vendor's block
- PCIe ASPM L1 and L1.2 on M.2_1, M.2_2, M.2_3 and a PCIe Wi-Fi card. The idle CPU package reaches C8

The board has no Q-LEDs. The power LED blinks fast during memory training. If that never stops, the
memory setup hangs: turn the board off and on.

### Setup options

Those of the [ROG STRIX B760-I](rog-strix-b760-i.md#setup-options), with these differences:

- **Maximum memory speed:** without XMP, Auto is at most 4400 MT/s, Intel's limit for boards with four
  slots, and less with four modules. A speed set by hand is used instead, up to what the modules are rated for.
- **Voltages:** only in builds with `CONFIG_BOARD_ASUS_LGA1700_VOLTAGE_OPTIONS`, as on the TUF. Steps of
  10 mV, within the vendor firmware's limits. Not tested on the board.
  - CPU Input: 1.500 to 2.100 V (default 1.800 V)
  - PLL Termination: 0.800 to 1.800 V (default 1.050 V)
  - CPU 1.8V Small Rail: 1.500 to 2.300 V (default 1.800 V)
  - PCH Core: 0.700 to 1.000 V (default 0.820 V)
  - PCH 1.05V Primary: 0.800 to 1.600 V (default 1.050 V)
  - PCH 1.8V: default, 1.900, 2.000 or 2.100 V
- **SA GV** and **Energy Efficient Turbo:** on by default.
- **Fans:** CPU_FAN, CHA_FAN1, CHA_FAN2, CHA_FAN3 and AIO_PUMP.
- **Onboard Devices:** SATA also covers a SATA drive in M.2_3.
- **Deep power saving:** M.2_1, PCIEX16(G5), M.2_2, M.2_3 and the M.2 Wi-Fi slot, all on by default.

### Untested

- Sound, SATA drives, the PCIe slots, and each display output on its own
- XMP, and fan control
- The serial console on the `COM_DEBUG` header
