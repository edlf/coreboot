# ASUS TUF GAMING B760M-PLUS D4

This is a Micro-ATX LGA1700 (Alder Lake/Raptor Lake) motherboard with the B760 chipset and DDR4
RAM. The port is based on the [PRIME H610i-PLUS D4](h610i-plus-d4.md) and uses the same Nuvoton
Super I/O family.

```{warning}
This port is a work in progress. It boots to the edk2 payload, but most features have not been
tested yet (see Status). Keep a full backup and an external programmer ready.
```

## Variants

- *TUF GAMING B760M-PLUS D4*: DDR4, this port
- *TUF GAMING B760M-PLUS* (no "D4"): DDR5, not supported

## Hardware

| Item | Value |
|---|---|
| PCH | B760 (8086:7a06), Raptor Lake PCH-S (`SOC_INTEL_RAPTORLAKE_PCH_S`) |
| Tested CPU | Core i5-12400 (CPUID 0x90675) |
| Super I/O | Nuvoton NCT6798D at 0x2E (chip ID 0xd42b), driven with the `nct6791d` driver |
| Audio | Realtek ALC897 (subsystem 0x10438841) and iGPU HDMI/DP audio |
| LAN | Realtek RTL8125 2.5GbE on PCH RP3 |
| USB | PCH xHCI plus an ASMedia ASM2142 on PCH RP1 |
| Slots on the CPU | PCIEX16(G5) (00:01.0), M.2_1 (00:06.0) |
| Slots on the chipset | PCIEX16(G4) x4 (RP5), PCIEX1(G4) (RP15), M.2_2 (RP25) |
| SATA | SATA6G_1 to 4 are ports 4 to 7 |
| Display | DP on DDI B and HDMI on DDI C (from the vendor VBT) |
| Flash | GigaDevice GD25B128ESIG, 16 MiB, SOIC-8 (208 mil); BIOS region 0x500000-0xFFFFFF |

## Flash layout and flashing

The vendor descriptor gives the host CPU read access to the descriptor, ME and BIOS regions,
and write access to the BIOS region only. The Device Expansion 2 region
(0x3D9000-0x4FFFFF) cannot be read or written by any master, so
`flashrom -p internal` fails at 0x3D9000 when it reads the whole chip. Read and write by region:

```bash
flashrom -p internal --ifd -i fd -i me -i bios -r backup.rom
printf '00590000:00590fff fmap\n006b0000:00ffffff coreboot\n' > layout.txt
flashrom -p internal -l layout.txt -i fmap -i coreboot -N -w coreboot.rom
```

This is for updating coreboot, and keeps the settings and the board's serial number and UUID, which
the vendor firmware stores at 0x6A0000-0x6A0FFF. Coming from the vendor firmware, also write
0x500000-0x58FFFF. Writing the whole BIOS region (`--ifd -i bios`) erases the serial number and UUID.

The build has no descriptor or ME of its own (`HAVE_IFD_BIN`/`HAVE_ME_BIN` stay off), so only
write inside the BIOS region. `-N` limits the verification to the written region; without it the
verify step reads the whole chip and fails at 0x3D9000. The same arguments work with an external programmer.

The ASUS `.CAP` update file has a 0x1000-byte header in front of the 16 MiB image.

## Debugging

- `COM_DEBUG` header: 3.3 V TTL. `O_COM1_TXD1` should carry COM1 (0x3F8, 115200 8N1) and
  `SOUTC_P80` should carry port 80 POST codes as UART bytes. The pinout comes from another ASUS
  board and has not been confirmed on this board. No output was seen during the first tests.
- `CONSOLE_SPI_FLASH` works. It writes the console into an FMAP `CONSOLE` region, which can be
  read back with an external programmer after a failed boot.

## Status

### Working

- Bootblock, romstage and DDR4 training (4 DIMMs)
- Ramstage: MP init, SMM, FSP-S, PCI enumeration and resource allocation
- Booting the edk2 payload, and Linux from NVMe
- Ethernet (RTL8125) and Wi-Fi (AX210 in the x16 slot)
- Power-off, reboot and S3 suspend (power LED blinks)
- PCIe ASPM L1 on the CPU root ports (x16 slot and M.2_1), with L1.1 and L1.2 enabled on both
- DMI (CPU to chipset link) ASPM L1, the FSP default. Not yet tested under coreboot; it worked
  under the vendor firmware.
- Audio (ALC897) and SATA
- HDMI and DisplayPort output
- Intel PTT (firmware TPM 2.0)

### Q-LED boot stages

If the boot hangs, the LED that stays lit shows the stage:

- **CPU** (GPP_E19): bootblock or early romstage. This LED is lit by default at power-on.
- **DRAM** (GPP_C6): memory training
- **VGA** (GPP_B20): early ramstage, chipset, PCIe and graphics init
- **BOOT** (GPP_B22): late ramstage

All of them are off once the payload starts. They stay off when the board wakes from sleep.

### Setup options

With edk2 and SMMSTORE, the coreboot setup menu offers the options below. Clearing CMOS
(CLRTC jumper or removing the battery) sets them all back to their defaults; the board
restarts once by itself while doing so. Boot entries and Secure Boot keys stay.

- **Memory profile:** Default (JEDEC), XMP profile 1 or XMP profile 2. XMP is off by default. If the
  board hangs in memory training with XMP, SA GV, a speed limit or a voltage set by hand, turn it off
  and on again: it then starts with the defaults, and these options go back to them.
  Choosing the same settings again is a new try. If it trains the memory but crashes later, clear CMOS.
- **Maximum memory speed:** 2133 to 4000 MT/s, or Auto (default). Auto is the full speed of the XMP
  profile, or without XMP what the modules are rated for, at most 3200 MT/s. The memory never runs faster
  than that, and the voltage stays the same.
- **DRAM voltage:** 1000 to 1500 mV in steps of 5. By default 1.200 V, or what the XMP profile asks for. A
  value set by hand is used instead of that of the profile. This supply also feeds the memory controller:
  too high can damage the memory and the CPU. New in normal builds, not tested on the board yet.
- **XMP gear:** Auto (default, Intel's choice), 1 or 2. Only with XMP.
- **System agent voltage:** 900 to 1350 mV in steps of 10, K CPUs only. By default that of the CPU.
- **SA GV:** lets the memory and system agent drop speed and voltage at light load. Off by
  default, as in Intel's FSP and the vendor firmware. A CMOS clear turns it off again.
- **Voltages:** only in builds with `CONFIG_BOARD_ASUS_LGA1700_VOLTAGE_OPTIONS` ("Voltage settings in
  the setup menu", off by default). Without it these voltages are at their defaults. Within the vendor
  firmware's limits.
  - CPU Input: 1.500 to 2.100 V (default 1.800 V)
  - PLL Termination: 0.800 to 1.800 V (default 1.050 V)
  - CPU 1.8V Small Rail, PCH Core, PCH 1.05V and PCH 1.8V: default or +0.1 V
- **Onboard Devices:** turn the audio, LAN, SATA or ASMedia USB controller off. All are on by default.
- **Resizable BAR:** on by default, up to 64 GiB. Lets the CPU reach all the memory of a graphics
  card at once.
- **VT-d:** the IOMMU, on by default.
- **Maximum P-core CPU ratio:** lowers the turbo limit of the performance cores, on CPUs that allow
  it. A separate limit can be set for each number of active cores. CPUs with efficient cores have
  the same settings for those.
- **Active cores:** how many performance and efficient cores to use.
- **CPU temperature limit:** 60 to 100 °C, 100 by default.
- **Package C-state limit:** C1, C3, C6, C8 or C10, C10 by default (Intel's default; coreboot's
  SoC code alone would use C8).
- **Energy Efficient Turbo:** off by default, as Intel documents it. Only applies with Turbo Boost on.
- **CPU graphics:** on/off and the memory reserved for it. Without a graphics card, turning it off
  leaves no picture; clear CMOS to get it back.
- **Primary display:** automatic (prefers a graphics card) or the CPU graphics.
- **PCIe link speed and power saving (ASPM):** separate settings for the slots on the CPU and those on
  the chipset.
- **M.2_1 deep power saving:** L1.1 and L1.2, on by default. If the board does not start with a
  drive in M.2_1, take the drive out and turn the option off: clearing CMOS turns it on again.
- **PCIEX16(G5) deep power saving:** the same for the x16 slot, on by default, not yet tested on this
  board. A card that does not pull CLKREQ# low at power-on is left without it.
- **SATA hot plug:** off by default.
- **ErP Ready:** on by default. Cuts most of the standby power when the board is off or hibernating;
  only the power button can then turn it on, not the network, USB or a timer.
- **Wake on LAN / PCIe** and **Turn on daily:** off by default, and only available with ErP Ready
  disabled. The daily time follows the hardware clock.
- **CPU Power Limit 1 / 2:** package power limits in watts; 0 keeps the defaults
  (65 W / 117 W on an i5-12400). They are locked by default, so the OS cannot change them;
  turn off **Package power limit lock** to allow that.
- **Hyper-Threading** and **Turbo Boost:** both on by default.
- **CPU fan profile** and **Chassis fan 1 / 2 / 3 profile:** Quiet, Normal (default), Full speed
  or Manual. Manual has four points, each a CPU temperature and a fan speed.
- **Fan type:** 4-pin (PWM) or 3-pin (DC) for each header. The chassis fan and pump headers default
  to automatic detection. CPU_FAN has none and defaults to PWM.
- **AIO pump speed:** fixed, 60 to 100% (default 100%), or **Like CPU fan** when a normal fan
  is connected to AIO_PUMP. It then follows the CPU fan profile, down to 25%.
- **BIOS Lock:** on by default. The flash can then only be written from SMM, so internal
  flashing from the OS fails until it is turned off again.
- **Intel Management Engine:** Enabled (default) or Disabled (HECI soft disable).
  Intel PTT needs the ME, so use the SPI TPM header when the ME is disabled.
- **TPM device:** Intel PTT (default) or a TPM module on the SPI TPM header. The header's
  pins are not populated from the factory; with pins fitted, a module works under the vendor firmware.
  Switching resets the board once.
- **Restore AC power after loss:** defaults to power off, like the vendor firmware.

### Known issues

- With `CONSOLE_SPI_FLASH`, the boot stops when the APs write to the flash console during the
  ramstage MTRR update. Use another console, or keep the APs from writing to flash.
- L1.1 and L1.2 are only available for M.2_1 and PCIEX16(G5). They need CLKREQ#, and which lines the
  chipset slots and the LAN use, if any, is not known.

### Untested

- PCIEX16(G4), PCIEX1(G4) and M.2_2
- The maximum memory speed, the DRAM voltage option, and the return to JEDEC speed after a hang
- USB ports
- Fan curves under load (PECI-driven, set up in ramstage)
