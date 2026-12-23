# Hardware

[Back to the overview](../../README.md)

| | PRIME N100I-D D4 | TUF GAMING B760M-PLUS D4 | ROG STRIX B760-I GAMING WIFI | ROG STRIX B760-G GAMING WIFI | PRIME Z790M-PLUS | ROG STRIX Z690-A GAMING WIFI D4 |
|---|---|---|---|---|---|---|
| Flash chip | GigaDevice GD25B128ESIG, 16 MiB, 3.3 V, SOIC-8 (208 mil), soldered | GigaDevice GD25B128ESIG | XMC XM25QH256C, 32 MiB, 3.3 V, WSON-8, soldered (a clip does not fit: use a WSON-8 probe) | Macronix MX25L25673G, 32 MiB, 3.3 V, WSON-8 (use a WSON-8 probe) | Two chips, 8 MiB and 16 MiB. The BIOS region is the whole 16 MiB one | Macronix MX25L25673GZ4I-08G, 32 MiB, 3.3 V, WSON-8 (use a WSON-8 probe) |
| Super I/O | Nuvoton NCT6798D | Nuvoton NCT6798D | Nuvoton NCT6798D | Nuvoton NCT6798D | Nuvoton NCT6798D | Nuvoton NCT6798D |
| Audio | Realtek ALC897 | Realtek ALC897 | Realtek ALC1168 | Realtek ALC1168 | Realtek ALC897 | USB codec |
| LAN | Realtek RTL8111H, 1 Gb/s | Realtek RTL8125, 2.5 Gb/s | Intel I226-V, 2.5 Gb/s | Intel I226-V, 2.5 Gb/s | Intel I219-V, 1 Gb/s | Intel I225-V, 2.5 Gb/s |
| M.2 | One SSD slot (PCIe 3.0 x2 or SATA), one Wi-Fi slot | PCIe SSD slots | M.2_1 (CPU) and M.2_2 (chipset) SSD slots, one Wi-Fi slot (PCIe or CNVi) | M.2_1 (CPU) and M.2_2 (chipset) SSD slots, one Wi-Fi slot (PCIe or CNVi) | M.2_1 (CPU), M.2_2 and M.2_3 (chipset; M.2_3 also SATA) SSD slots, one Wi-Fi slot (PCIe or CNVi) | M.2_1 (CPU), M.2_2, M.2_3 and M.2_4 (chipset; M.2_4 also SATA) SSD slots. Wi-Fi is CNVi |
| Fan headers | One, CHA_FAN | CPU_FAN, CHA_FAN1 to 3, AIO_PUMP | CPU_FAN, CHA_FAN, AIO_PUMP | CPU_FAN, CHA_FAN1 and 2, AIO_PUMP | CPU_FAN, CHA_FAN1 to 3, AIO_PUMP | CPU_FAN, CHA_FAN1 to 5, AIO_PUMP |
| Display | HDMI, DisplayPort, VGA | HDMI, DisplayPort | HDMI, DisplayPort | HDMI, DisplayPort | HDMI, DisplayPort | HDMI, DisplayPort |

## LEDs

| Board | LED | Meaning |
|---|---|---|
| All | Power LED, slow blink | Asleep (S3) |
| PRIME N100I-D D4, PRIME Z790M-PLUS | Power LED, fast blink | Memory training. If it never stops, the memory setup hangs: turn the board off and on |
| TUF GAMING B760M-PLUS D4, ROG STRIX B760-I GAMING WIFI, ROG STRIX B760-G GAMING WIFI, ROG STRIX Z690-A GAMING WIFI D4 | Q-LED CPU, DRAM, VGA, BOOT | Boot stage. The one that stays lit shows where the boot stopped. Off when waking from sleep |
