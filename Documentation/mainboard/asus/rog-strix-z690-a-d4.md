# ASUS ROG STRIX Z690-A GAMING WIFI D4

This is an ATX LGA1700 (Alder Lake/Raptor Lake) motherboard with the Z690 chipset and DDR4
RAM. The port shares its code with the [ROG STRIX B760-I GAMING WIFI](rog-strix-b760-i.md) and
the [TUF GAMING B760M-PLUS D4](tuf-b760m-plus-d4.md).

```{warning}
This port is a work in progress. It boots Linux through the edk2 payload, and most onboard
devices work (see Status). Keep a full backup and an external programmer ready.
```

## Hardware

| Item | Value |
|---|---|
| PCH | Z690, driven with the Raptor Lake PCH-S code (`SOC_INTEL_RAPTORLAKE_PCH_S`) |
| Tested CPU | Core i7-12700K |
| Memory | DDR4, four DIMMs, SPD at 0x50 to 0x53 |
| Super I/O | Nuvoton NCT6798D at 0x2E, driven with the `nct6791d` driver |
| Audio | Onboard USB codec (0b05:1a16), and iGPU HDMI/DP audio |
| LAN | Intel I225-V 2.5GbE on PCH RP4 |
| Wi-Fi | CNVi |
| Slots on the CPU | PCIEX16(G5) (00:01.0), M.2_1 (00:06.0) |
| Slots on the chipset | PCIEX16(G3) x4 (RP5), PCIEX1(G3) (RP3), M.2_2 (RP21), M.2_3 (RP25), M.2_4 (RP13 or SATA) |
| SATA | SATA6G_1 to 4 are PCH ports 4 to 7. SATA6G_E is an ASMedia ASM1061/1062 on RP2 |
| Display | HDMI on DDI B and DP on DDI C (from the vendor VBT), the other way round than on the B760 boards |
| Flash | 32 MiB; BIOS region 0x700000-0x1FFFFFF. Chip and package not known yet |

## Flash layout and flashing

Only the top 16 MiB of the chip are mapped below 4 GiB, so the FMAP, the settings store and the
memory training cache must sit at 0x1000000 or above. The layout for flashrom:

```text
01000000:0100ffff mrc_cache
01010000:0108ffff settings
01090000:01090fff fmap
01190000:01191fff serial
011a0000:01ffffff coreboot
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
reading it back.
The vendor firmware protects the flash, so the first flash needs an external programmer. BIOS Lock is on by default, so turn it off in the setup menu before flashing
internally. The ASUS `.CAP` update file has a 0x1000-byte header in front of the image.

## Debugging

The vendor firmware lists a `COM_DEBUG` header, which should carry COM1 (0x3F8, 115200 8N1, 3.3 V).
coreboot can log there, but this has not been tried. `CONSOLE_SPI_FLASH` writes the log to the flash chip
instead.

## Status

### Working

- DDR4 at 3200 MT/s with four 16 GB DIMMs. The first boot takes about a minute to train the memory
- Booting Linux through edk2, and NVMe in M.2_1 and M.2_2
- LAN, Wi-Fi, Bluetooth, USB and sound
- HDMI and DisplayPort output
- Power-off, reboot and S3 suspend
- Fan control on CPU_FAN
- Intel PTT (firmware TPM 2.0), and the serial number and UUID from the vendor's block
- Booting and suspend with deep power saving on for every device. Which links reach L1.2 has not
  been measured
- Internal flashing from Linux, with BIOS Lock off

### Q-LED boot stages

As on the [TUF GAMING B760M-PLUS D4](tuf-b760m-plus-d4.md#q-led-boot-stages): if the boot hangs, the
LED that stays lit shows the stage.

### Setup options

Those of the [TUF](tuf-b760m-plus-d4.md#setup-options), with these differences:

- **Memory profile** and **Voltages:** none, the memory runs at JEDEC speed. This board sets the memory
  voltage through its embedded controller, which coreboot does not do yet.
- **SA GV:** off by default. If the board stops booting with it, clear CMOS.
- **Fans:** CPU_FAN, CHA_FAN1 to CHA_FAN5 and AIO_PUMP.
- **Onboard Devices:** HDMI and DisplayPort audio, Intel LAN, the SATA6G_1-4 controller (also for a SATA
  drive in M.2_4), the SATA6G_E controller, Wi-Fi and Bluetooth.
- **Deep power saving:** M.2_1 to M.2_4, PCIEX16(G5), PCIEX16(G3), PCIEX1(G3) and the Intel LAN, all on
  by default.
- **ErP Ready:** also cuts the standby power of the USB ports, with a pin of its own (GPP_C20).

### Untested

- M.2_3, M.2_4 and SATA drives
- The chassis fan and pump headers
- The blinking power LED in S3
- ErP Ready. If the power button does not turn the board on, disconnect it from mains power for a
  moment, then set the option to Disabled
