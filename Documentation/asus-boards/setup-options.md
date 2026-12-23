# Setup options

[Back to the overview](../../README.md)

Open the setup of edk2 and choose the coreboot menu. Clearing CMOS puts all options back to their
defaults, and the board restarts by itself. Boot entries and Secure Boot keys stay, and so do the
settings in the other menus of edk2.

## PRIME N100I-D D4

| Menu | Option | Default |
|---|---|---|
| CPU | Turbo Boost | On |
| | Power Limit 1 / 2 | 6 W / 25 W, both up to 25 W |
| | Package power limit lock | On |
| | CPU temperature limit | 105 °C |
| | VT-d | On |
| Memory | Memory profile (JEDEC, XMP 1, XMP 2) | JEDEC |
| | Maximum memory speed | Auto |
| | Memory voltage (1.20, 1.25, 1.35, 1.40 V) | Auto |
| | Memory speed switching (SAGV) | On |
| | In-band ECC | Off |
| Fan | Fan type (auto, PWM, DC) | Auto |
| | Fan profile (Quiet, Normal, Full speed) | Normal |
| Devices | Graphics reserved memory | 64 MB |
| | HD Audio, Realtek LAN | On |
| | SATA hot plug (onboard connector) | Off |
| | Resizable BAR (up to 64 GiB, not tested) | On |
| | PCIe power saving (ASPM) | L1 |
| | PCIe clock power management | On |
| | PCIe L1 substates | L1.1 and L1.2 |
| | PCIe link speed | Auto |
| | Legacy IO low latency | Off |
| | Boot beep (one short beep on the speaker header) | Off |
| Power | Restore AC power after loss | Power off |
| | ErP Ready | On, for power off and hibernate |
| | Wake on LAN / PCIe, Turn on daily | Off, need ErP Ready to be disabled |
| Security | BIOS Lock | On |
| | Intel Management Engine | Enabled |
| | TPM device (Intel PTT or the SPI TPM header) | Intel PTT |

- The board has no fan from the factory. Raise Power Limit 1 only if it has airflow.
- **Memory voltage:** Auto is 1.20 V, or what the XMP profile asks for.
- **If the board hangs with changed memory options** (power LED keeps blinking fast): turn it off and on with the
  power button. It then starts with the default memory options, and keeps doing so until you change one of them or
  start once with the defaults. With the reset button this takes five tries. New, not tested on the board yet.
- The ME and PTT may restart the board a few times on the first boots.

## TUF GAMING B760M-PLUS D4

| Menu | Options |
|---|---|
| CPU | Power limits and their lock, Turbo Boost, Energy Efficient Turbo, Hyper-Threading, maximum ratios, active cores, temperature limit, package C-state limit, VT-d |
| Memory | JEDEC (default) or XMP profile 1 / 2, maximum speed (Auto), XMP gear (Auto), DRAM voltage (1.20 V, or that of the XMP profile), system agent voltage (default of the CPU), SAGV (off by default, Intel's default) |
| Voltages | None by default. With the build option "Voltage settings in the setup menu": CPU input, PLL termination, CPU 1.8 V, chipset |
| Fans | Profile for each header, with a manual curve, and pump speed |
| | Fan type: PWM by default for CPU_FAN, auto detect for the others |
| Onboard Devices | Audio, LAN, SATA, ASMedia USB, SATA hot plug, CPU graphics, primary display |
| PCI Express | Resizable BAR (on, up to 64 GiB), link speeds, ASPM for CPU and chipset slots, deep power saving (L1.1 and L1.2) for M.2_1 and the CPU x16 slot (both on) |
| Power | ErP Ready (on), wake on LAN / PCIe, daily start, power after AC loss |
| Security | BIOS Lock (on), Intel Management Engine (on), TPM device (Intel PTT) |

The ranges and defaults are on the
[page of the board](../mainboard/asus/tuf-b760m-plus-d4.md#setup-options).

## ROG STRIX B760-I GAMING WIFI

The same menus as on the TUF, with these differences:

| Menu | Options |
|---|---|
| Memory | JEDEC (default) or XMP profile 1 / 2, maximum speed (Auto), exact XMP timings, memory controller voltage (1.116 V, or that of the XMP profile), system agent voltage (default of the CPU), SAGV |
| Voltages | As on the TUF, not tested on the board |
| Fans | CPU_FAN, CHA_FAN and AIO_PUMP. Fan type: PWM by default for CPU_FAN, auto detect offered on all |
| Onboard Devices | Audio, Intel LAN, SATA, Wi-Fi, Bluetooth, SATA hot plug, CPU graphics, primary display |
| PCI Express | Also deep power saving (L1.1 and L1.2) for M.2_2 and the Intel LAN. All three, with M.2_1, are on by default |

More on the [page of the board](../mainboard/asus/rog-strix-b760-i.md#setup-options).

## ROG STRIX B760-G GAMING WIFI

The same menus as on the TUF, with these differences:

| Menu | Options |
|---|---|
| Memory | As on the ROG STRIX B760-I, but without XMP Auto is at most 4400 MT/s |
| Voltages | As on the TUF, not tested on the board |
| Fans | CPU_FAN, CHA_FAN1, CHA_FAN2 and AIO_PUMP. Fan type: PWM by default for CPU_FAN, auto detect offered on all |
| Onboard Devices | Audio, Intel LAN, SATA, Wi-Fi, Bluetooth, SATA hot plug, CPU graphics, primary display |
| PCI Express | Deep power saving (L1.1 and L1.2) for M.2_1, M.2_2, PCIEX16(G5), PCIEX16(G4), PCIEX1(G4)_1, PCIEX1(G4)_2 and the Intel LAN. All seven are on by default |

More on the [page of the board](../mainboard/asus/rog-strix-b760-g.md#setup-options).

## PRIME Z790M-PLUS

The same menus as on the TUF, with these differences:

| Menu | Options |
|---|---|
| CPU | Energy Efficient Turbo is on by default |
| Memory | As on the ROG STRIX B760-I, but without XMP Auto is at most 4400 MT/s. SAGV is on by default |
| Voltages | As on the TUF, with finer steps for the CPU 1.8 V and chipset voltages. Not tested on the board |
| Onboard Devices | Audio, Intel LAN, Wi-Fi, Bluetooth, SATA, SATA hot plug, CPU graphics, primary display |
| PCI Express | Also deep power saving for M.2_2, M.2_3 and the M.2 Wi-Fi slot. All four, with M.2_1, are on by default |

More on the [page of the board](../mainboard/asus/prime-z790m-plus.md#setup-options).

## ROG STRIX Z690-A GAMING WIFI D4

The same menus as on the TUF, with these differences:

| Menu | Options |
|---|---|
| Memory | As on the TUF |
| Voltages | As on the TUF, with finer steps for the CPU 1.8 V and chipset voltages, without PCH 1.8 V. Not tested on the board |
| Fans | CPU_FAN, CHA_FAN1 to 5 and AIO_PUMP. Fan type: PWM by default for CPU_FAN, auto detect offered on all |
| Onboard Devices | HDMI and DisplayPort audio, Intel LAN, SATA6G_1-4 controller, SATA6G_E controller, Wi-Fi, Bluetooth, SATA hot plug (SATA6G_1-4), CPU graphics, primary display |
| PCI Express | Deep power saving (L1.1 and L1.2) for M.2_1 to M.2_4, PCIEX16(G5), PCIEX16(G3), PCIEX1(G3) and the Intel LAN. All eight are on by default |

More on the [page of the board](../mainboard/asus/rog-strix-z690-a-d4.md#setup-options).

If the board stops booting with SAGV on, clear CMOS: it does not go back to the defaults by itself.
