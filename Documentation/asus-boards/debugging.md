# Debugging a boot that fails

[Back to the overview](../../README.md)

What the LEDs show is in [hardware.md](hardware.md#leds).

No board needs a serial adapter for this. With `CONFIG_CONSOLE_SPI_FLASH=y` in `.config`, coreboot
writes its log to the flash chip, in the `CONSOLE` region (`0x591000-0x5b0fff`, on the ROG STRIX boards from
`0x1091000`, on the PRIME Z790M-PLUS from `0x891000`). Read the chip with an external
programmer afterwards. BIOS write protection is off in such an image, as the log has to stay writable, and
the **BIOS Lock** option is hidden. The boot can stop early in ramstage when several CPU cores write to the
log, so use this only to look for errors.

When coreboot does boot, `sudo cbmem -c` prints the log (`util/cbmem`).

The log is not sent to the serial port, as that makes every boot several seconds longer. Remove the
`CONFIG_CONSOLE_SERIAL` line from `.config` to get it there, at 115200 baud on COM1.
