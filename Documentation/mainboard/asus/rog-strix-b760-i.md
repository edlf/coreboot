# ASUS ROG STRIX B760-I GAMING WIFI

This is a Mini-ITX LGA1700 (Alder Lake/Raptor Lake) motherboard with the B760 chipset and DDR5
RAM. The port is based on the [TUF GAMING B760M-PLUS D4](tuf-b760m-plus-d4.md): both boards
run the same vendor firmware code, with the same board ID and Super I/O.

```{warning}
This port is a work in progress. It boots Linux through the edk2 payload, and most onboard
devices work (see Status). Keep a full backup and an external programmer ready.
```

## Hardware

| Item | Value |
|---|---|
| PCH | B760 (8086:7a06), Raptor Lake PCH-S (`SOC_INTEL_RAPTORLAKE_PCH_S`) |
| Tested CPU | Core i3-12100 |
| Memory | DDR5, two DIMMs. SPD of DIMM_A1 at 0x50, DIMM_B1 at 0x52 |
| Super I/O | Nuvoton NCT6798D at 0x2E, driven with the `nct6791d` driver |
| Audio | Realtek ALC1168 (subsystem 0x104387C5) and iGPU HDMI/DP audio |
| LAN | Intel I226-V 2.5GbE on PCH RP3 |
| Wi-Fi | M.2 E-key slot on PCH RP4, for a PCIe card or a CNVi module |
| Storage | M.2_1 on the CPU (00:06.0), M.2_2 on PCH RP25, SATA6G_1 to 4 (ports 4 to 7) |
| Display | DP on DDI B and HDMI on DDI C (from the vendor VBT, the same file as on the TUF) |
| Flash | XMC XM25QH256C, 32 MiB, WSON-8; BIOS region 0x700000-0x1FFFFFF |

## Flash layout and flashing

The chip has no room for a clip, so an external programmer needs a WSON-8 probe adapter, or wires
soldered to the chip. The board has no BIOS FlashBack button.

Only the top 16 MiB of the chip are mapped below 4 GiB, so the FMAP, the settings store and the
memory training cache must sit at 0x1000000 or above. Below that, the BIOS region keeps old vendor
data that coreboot doesn't read. The layout for flashrom:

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
internally. The ASUS `.CAP` update file has a 0x1000-byte header in front of the 32 MiB image.

## Status

### Working

- DDR5 training (one DIMM tested) and the memory training cache
- Booting the edk2 payload, and Linux from NVMe in M.2_1 and M.2_2
- PCIEX16(G5) slot, SATA
- Intel LAN (I226-V) and a PCIe Wi-Fi card (BE200) in the M.2 Wi-Fi slot
- Power-off, reboot and S3 suspend
- HDMI and DisplayPort output, and a picture in the edk2 menu
- Audio (ALC1168), USB
- Fan control and the hardware monitor
- Intel PTT (firmware TPM 2.0)
- The serial number and UUID from the vendor's block
- PCIe ASPM L1. L1.1 and L1.2 on M.2_1, M.2_2 and the LAN
  (Linux's `igc` driver keeps L1.2 off on the LAN itself)

### Q-LED boot stages

If the boot hangs, the LED that stays lit shows the stage, as on the TUF:

- **CPU** (GPP_E19): bootblock or early romstage. This LED is lit by default at power-on.
- **DRAM** (GPP_C6): memory training
- **VGA** (GPP_B20): early ramstage, chipset, PCIe and graphics init
- **BOOT** (GPP_B22): late ramstage

All of them are off once the payload starts. They stay off when the board wakes from sleep.

### Setup options

With edk2 and SMMSTORE, the coreboot setup menu offers the options below. Clearing CMOS
(CLRTC jumper or removing the battery) sets them all back to their defaults. Boot entries and
Secure Boot keys stay. The board trains the memory again and restarts once by itself while doing
so.

The options are those of the [TUF](tuf-b760m-plus-d4.md#setup-options), with these differences:

- **Memory profile:** Default (JEDEC), XMP profile 1 or XMP profile 2.
  XMP sets the voltages the profile asks for: VDD and VDDQ in the power management IC of each DIMM, and
  the supply of the CPU's memory controller on the board. All DIMMs must have the profile, with at most
  1.435 V and a memory controller voltage of at most 1.400 V. Otherwise, or if a voltage can't be set,
  the memory runs at JEDEC speed; the boot log says why (`cbmem -c | grep -E "XMP|PMIC"`). If the
  board hangs in memory training with XMP, SA GV, a speed limit or a voltage set by hand, turn it off
  and on again: it then starts with the defaults, and these options go back to them. Choosing them
  again is a new try. If it trains the memory but crashes later, clear CMOS.
- **Maximum memory speed:** 4000 to 6400 MT/s, or Auto (default). Auto is the full speed of the XMP
  profile. Without XMP it is the JEDEC speed, within Intel's limits for the board and the CPU. The
  memory never runs faster than the modules or the profile are rated for, and the voltages stay the same.
  With an i3-12100 and a 2x 32 GB DDR5-6600
  kit, XMP profile 2 (6000) hung in memory training at full speed, and boots at 5200 and 5600.
- **XMP timings:** Auto (default) lets Intel's memory init code choose. It used CAS 40 at 5200 where the
  profile allows 28. Exact uses CAS latency, tRCD, tRP and tRAS of the profile, up to the highest speed in
  the JEDEC part of the SPD. With Exact, MemTest86+ shows CAS 28.
- **Memory controller voltage:** 1120 to 1400 mV in steps of 10; the board sets 4 mV less. By default
  1.116 V, or what the XMP profile asks for. A value set by hand is used instead of that of the
  profile. coreboot never raises it because of the speed, as the vendor firmware does. Too high can
  damage the CPU. New, not tested yet.
- **System agent voltage:** 900 to 1350 mV in steps of 10, K CPUs only. By default that of the CPU.
- **SA GV:** as on the TUF.
- **Voltages:** as on the TUF, only in builds with the same build option. The vendor firmware uses the
  same code on both boards. Not tested on this board.
- **Fans:** CPU fan, one chassis fan (CHA_FAN) and the AIO pump. Fan type: PWM by default for
  CPU_FAN, automatic detection for the other two.
- **Onboard Devices:** audio, the Intel LAN, SATA, and Wi-Fi and Bluetooth of the M.2 Wi-Fi slot.
  Wi-Fi off removes a CNVi module, or cuts the PCIe link of a card.
  Bluetooth off turns off the CNVi Bluetooth core and USB2 port HS14, which a card uses for it.
- **PCI Express:** link speed for the PCIEX16(G5) slot, M.2_1 and the chipset slots, and ASPM
  for the CPU slots and the chipset devices.
- **M.2_1**, **M.2_2** and **Intel LAN deep power saving:** L1.1 and L1.2, on by
  default. A device that does not pull CLKREQ# low at power-on, for example behind an adapter
  that does not connect it, is left without them. Turn one off if its device goes missing or stops
  working. The vendor
  firmware does not use this on M.2_1. If the board does not start with a drive in M.2_1, take the
  drive out and turn the option off: clearing CMOS turns it on again.
- **PCIEX16(G5) deep power saving:** the same for the x16 slot, on by default. Tested with an Intel
  Arc B580, and with a USB card that does not use CLKREQ#. If the board does not start with a card,
  take it out and turn the option off: clearing CMOS turns it on again.

### Known issues

- L1 substates are off for the M.2 Wi-Fi slot, and its PCIe clock always runs: no CLKREQ# line
  was found for it.

### Untested

- The CNVi Wi-Fi module
- The automatic fan type detection
- With XMP: the return to JEDEC speed after a hang, suspend (S3), and long memory tests
