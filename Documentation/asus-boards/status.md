# Status

[Back to the overview](../../README.md)

| | PRIME N100I-D D4 | TUF GAMING B760M-PLUS D4 | ROG STRIX B760-I GAMING WIFI | ROG STRIX B760-G GAMING WIFI | PRIME Z790M-PLUS | ROG STRIX Z690-A GAMING WIFI D4 |
|---|---|---|---|---|---|---|
| Boot to Linux through edk2 | Works | Works | Works | Works, Windows too | Works | Works |
| Picture in the edk2 menu | Works | Works | Works | Works | Works | Not confirmed |
| Suspend (S3) | Works | Works | Works | Works | Works | Works |
| NVMe, LAN, Wi-Fi | Work | Work | Work: M.2_1, M.2_2, Intel LAN, Wi-Fi card in the M.2 slot | Work: M.2_1, M.2_2, Intel LAN, CNVi Wi-Fi (AX211) and Bluetooth | Work: M.2_1, M.2_2, M.2_3, Intel LAN. Wi-Fi card in the M.2 slot found, connection not tested | Work: M.2_1, M.2_2, Intel LAN, onboard Wi-Fi and Bluetooth. M.2_3 and M.2_4 not tested |
| PCIe x16 slot | - | Works | Works | PCIEX16(G5) works, tested with an Arc B580. The chipset slots are not tested with a card | Not tested | Card found in PCIEX16(G5) and PCIEX16(G3), not tested further |
| HDMI / DisplayPort | One digital output works, the other is unconfirmed | Both work | Both work | HDMI works, DisplayPort not tested | Not tested one by one | Both work |
| VGA | Not tested | - | - | - | - | - |
| SATA | Controller found, no drive tested | Works | Works | Controller found, no drive tested | Controller found, no drive tested | Both controllers found, SATA6G_E in AHCI mode. No drive tested on SATA6G_1-4 or SATA6G_E |
| Audio | Codec found, sound not tested | Works | Works | Works | Controller found, sound not tested | Works |
| USB | Keyboard and USB 3 drive work, not every port tested | Not every port tested | Works | Works | Not every port tested | Works |
| XMP | Boots with it; the voltage has not been measured | Option present, see the board's page | Works at 5200 and 5600 MT/s with an i3-12100, voltages checked. 6000 hung in training, see below | Option present, not tested. Without XMP, 2x 32 GB run at 4400 MT/s, or at 5600 when set by hand, see below | Option present, not tested | XMP 1 works at 3600 MT/s with 4x 16 GB and an i7-12700K, only with the system agent voltage at 1100 mV, see below. Without XMP they run at 3200 MT/s |
| Intel PTT (TPM 2.0) | Works | Works | Works | Works | Works | Works |
| Serial number and UUID | Work | Work | Work | Work | Work | Work |
| Capsule update (`.cap`) | Works | Works | Works | Works | Works | Works |
| Fan control | Fan detected and running | Under load not tested | Works, the fans follow the load | Works, the fans follow the load | Not tested, used without fans | Works on CPU_FAN, the other headers are not tested |
| ASPM L1, clock PM, L1 substates | Active on the SSD, LAN and Wi-Fi | L1 works on the CPU slots, L1.2 is enabled on M.2_1. The CLKREQ# lines of the chipset slots are not known | L1 works. L1.1 and L1.2 work on M.2_1, M.2_2 and the LAN (Linux's igc driver keeps L1.2 off on the LAN) | L1 works. L1.1 and L1.2 are enabled on M.2_1, M.2_2 and PCIEX16(G5), also after suspend (Linux's igc driver keeps L1.2 off on the LAN). The idle CPU package state has not been measured | L1 and L1.2 work on M.2_1, M.2_2, M.2_3 and the Wi-Fi card. The idle CPU package reaches C8 (88 % of the time), as with the vendor firmware | L1 is on. The board works with deep power saving on, also after suspend. Whether each link reaches L1.2 has not been measured |

## Known issues and open points

- **PRIME N100I-D D4:** the idle CPU package reaches C10 (94 % of the time, 0.22 W measured) without USB devices
  attached and with Linux power saving on. With a keyboard or wireless receiver attached it stays at C3.
- **PRIME N100I-D D4:** in-band ECC is untested. If the board hangs with it, turn it off and on; clear CMOS if
  that does not help.
- **PRIME N100I-D D4:** SAGV together with XMP is untested.
- **TUF GAMING B760M-PLUS D4:** the fan type options have not been tried yet.
- **ROG STRIX B760-I GAMING WIFI:** the CNVi Wi-Fi module has not been tried yet.
- **TUF GAMING B760M-PLUS D4, ROG STRIX B760-I GAMING WIFI, ROG STRIX B760-G GAMING WIFI, PRIME Z790M-PLUS:** deep power saving for M.2_1 and the CPU x16 slot is new.
  If the board does not start with a drive or card there, take it out and turn the option off. Clearing CMOS turns it on again.
  The x16 slot was tested on the ROG STRIX B760-I with an Arc B580 and a USB card, and on the ROG STRIX B760-G with an Arc B580.
- **ROG STRIX B760-I GAMING WIFI:** XMP was tested with one kit (2x 32 GB, DDR5-6600) and an i3-12100. Its 6000
  profile hung in memory training at full speed, and boots at 5200 and 5600. If yours hangs, lower the maximum memory speed. Intel's memory code picks a
  higher CAS latency than the profile asks for; the option XMP timings: Exact fixes that. The memory controller voltage option is new and not tested yet.
  Kits that ask for more than 1.435 V run at JEDEC speed.
- **ROG STRIX B760-G GAMING WIFI, PRIME Z790M-PLUS:** without XMP, memory runs at 4400 MT/s at most, which is Intel's limit for
  boards with four DDR5 slots. A higher speed can be set by hand (Memory menu). On the ROG STRIX B760-G, 5600 MT/s boots and suspends with 2x 32 GB and an
  i5-14600K at the default voltages. No long memory test has been done at that speed. coreboot does not raise any voltage by itself.
- **ROG STRIX B760-G GAMING WIFI, PRIME Z790M-PLUS:** XMP and the memory controller voltage option are not tested on the boards yet.
- **ROG STRIX B760-G GAMING WIFI:** tested with two modules only, not with four.
- **TUF GAMING B760M-PLUS D4, ROG STRIX B760-I GAMING WIFI, ROG STRIX B760-G GAMING WIFI, PRIME Z790M-PLUS:** if memory training hangs with XMP or SAGV, turn the
  board off and on again. It then starts at JEDEC speed without SAGV. These options go back to their defaults, and so
  do a speed limit and voltages set by hand. New, not tested on the boards yet.
- **TUF GAMING B760M-PLUS D4, ROG STRIX Z690-A GAMING WIFI D4:** the DRAM voltage option and a speed limit without XMP
  are new and not tested on the boards yet.
- **All boards except the TUF:** the voltage menu (a build option, off by default) is new and not tested on the boards.
- **TUF GAMING B760M-PLUS D4:** the maximum memory speed has not been tried yet. Intel documents limits up to 2933 MT/s only.
- **ROG STRIX Z690-A GAMING WIFI D4:** deep power saving is new. If the board
  does not start with a drive in M.2_1 or a card in PCIEX16(G5), take it out and turn the option off. Clearing CMOS
  turns it on again. A device that does not use its CLKREQ# line is left without it.
- **ROG STRIX Z690-A GAMING WIFI D4:** XMP was tested with one kit (4x 16 GB, DDR4-3600) and an i7-12700K.
  Its 3600 profile hung in memory training at the default system agent voltage, and works with **System agent voltage** at
  1100 mV (Memory menu, K CPUs only). coreboot does not raise it by itself. If training hangs, turn the board off and on
  again: it goes back to JEDEC speed, which was tested. Long memory tests, cold starts and suspend with XMP are not
  confirmed yet.
