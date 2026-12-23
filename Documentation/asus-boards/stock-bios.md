# Going back to the ASUS BIOS

[Back to the overview](../../README.md)

There are two sources for the original BIOS:

- **The ASUS update file (`.CAP`).** It is the same for every board of a model and has no serial number or UUID. The
  steps below leave the block with those values on the chip alone, so the board keeps them.
- **Your own backup** of the chip. It also brings back your BIOS settings. See
  [With your own backup](#with-your-own-backup).

| Situation | Way |
|---|---|
| coreboot starts Linux, **BIOS Lock** can be turned off | [Write the `.CAP` file with flashrom](#with-the-cap-file-and-flashrom), from Linux |
| The board does not start | The same with an external programmer (3.3 V) |
| The board does not start, no programmer | [BIOS FlashBack](#with-bios-flashback), if the board has it. Not tested with coreboot on the chip |
| The ASUS BIOS is still installed | [EZ Flash](#with-ez-flash) |

EZ Flash is part of the ASUS BIOS, so it is gone once coreboot is on the chip. The `.CAP` file also does not work with
the UEFI capsule update of coreboot. Do not try it with `CapsuleApp.efi`.

## The files

Get the BIOS from the support page of your exact model on the ASUS site and unpack it. DDR4 and DDR5 versions of a
board have different files.

| Board | Version checked | Size of the `.CAP` | Name for FlashBack |
|---|---|---|---|
| PRIME N100I-D D4 | 0405 | 16781312 | no FlashBack |
| TUF GAMING B760M-PLUS D4 | 1846 | 16781312 | no FlashBack |
| ROG STRIX B760-I GAMING WIFI | 1846 | 33558528 | no FlashBack |
| PRIME Z790M-PLUS | 1846 | 25169920 | no FlashBack |
| ROG STRIX Z690-A GAMING WIFI D4 | 4701 | 33558528 | `SZ690AD4.CAP` |
| ROG STRIX B760-G GAMING WIFI | 1846 | 33558528 | `SB760G.CAP`, if the board has the button |
| ROG STRIX Z790-I GAMING WIFI | 3301 | 33558528 | `SZ790I.CAP` |

A `.CAP` file is a 4096-byte header followed by an image of the whole flash chip: descriptor, ME and BIOS region.

## With the .CAP file and flashrom

> Write only the BIOS region, never the whole file. The ME region in it lacks the data of your board, and on the
> PRIME Z790M-PLUS the file would also replace the MAC address of the LAN.

**1. Read the chip** and keep the file, even if it has coreboot on it. It holds the serial number block:

```bash
flashrom -p PROGRAMMER --ifd -i bios -r before.rom
```

`PROGRAMMER` is your flashrom programmer, for example `ch341a_spi`, or `internal` from Linux.

**2. Remove the header:**

```bash
tail -c +4097 FILE.CAP > vendor.rom
```

The result has to be exactly as large as the flash: 16777216 bytes on the PRIME N100I-D and the TUF, 25165824 on the
PRIME Z790M-PLUS, 33554432 on the ROG STRIX boards.

**3. Save the layout** of your board as `stock-layout.txt`. It is the BIOS region without the serial number block.

PRIME N100I-D D4:

```text
00500000:0067ffff low
00681000:00ffffff high
```

TUF GAMING B760M-PLUS D4:

```text
00500000:0069ffff low
006a1000:00ffffff high
```

ROG STRIX B760-I, B760-G and Z790-I GAMING WIFI:

```text
00700000:0128ffff low
01292000:01ffffff high
```

ROG STRIX Z690-A GAMING WIFI D4:

```text
00700000:0118ffff low
01192000:01ffffff high
```

PRIME Z790M-PLUS, for `-p internal` (for a programmer see [below](#prime-z790m-plus-with-an-external-programmer)):

```text
00800000:00a8ffff low
00a91000:017fffff high
```

With another BIOS version than the one in the table, check first that the block is still in the same place. This
has to show `_FVH`:

```bash
xxd -s ADDRESS -l 4 vendor.rom
```

`ADDRESS` is `0x680028` for the PRIME N100I-D, `0x6a0028` for the TUF, `0x1190028` for the ROG STRIX Z690-A, `0x1290028`
for the other ROG STRIX boards and `0xa90028` for the PRIME Z790M-PLUS. If it shows something else, do not use the layout.

**4. Write it.** With an external programmer, turn the power supply off first:

```bash
flashrom -p PROGRAMMER -l stock-layout.txt -i low -i high -N -w vendor.rom
```

From Linux on the board itself:

1. Turn **BIOS Lock** off in the setup menu of coreboot.
2. Start Linux with the kernel parameters `iomem=relaxed efi=noruntime`. The second one keeps Linux from saving UEFI
   variables, which coreboot would write into the new BIOS.
3. Run the command with `-p internal`. Go on only if flashrom reports `VERIFIED`. If it fails, do not restart: run it
   again, as the board may not start any more.

[Flashing from Linux](flashing.md#flashing-from-linux) lists the boards where this works.

**5. First start.** Shut down, disconnect the power, clear CMOS, and turn the board on. The memory is trained again, so
the first start takes longer. Then load the defaults in the BIOS setup and set your options again.

### PRIME Z790M-PLUS with an external programmer

The BIOS region is the whole 16 MiB chip, which the programmer sees from address 0. Use the last 16 MiB of the file:

```bash
tail -c 16777216 FILE.CAP > vendor.rom
```

The layout is then:

```text
00000000:0028ffff low
00291000:00ffffff high
```

This chip has no descriptor, so read it in step 1 without `--ifd -i bios`. The address for the check is `0x290028`. Do not
touch the 8 MiB chip.

## With BIOS FlashBack

FlashBack writes the BIOS from a USB drive, without a working BIOS. According to the ASUS pages, the ROG STRIX Z690-A
has the button on the back panel, and the ROG STRIX Z790-I has it on the ROG STRIX HIVE. The PRIME N100I-D, the TUF, the
ROG STRIX B760-I and the PRIME Z790M-PLUS do not have it. For the ROG STRIX B760-G, look at the back panel.

> **Not tested** on a chip with coreboot, and it is not known whether it keeps the serial number block. Have your backup at
> hand before you use it.

1. Format a USB drive with FAT32 (MBR, one partition).
2. Copy the `.CAP` file to its top folder, with the name from [the table](#the-files). `BIOSRenamer` in the ASUS download
   gives it the same name. Leave the header in place here.
3. Shut the board down, but leave the power supply on. Plug the drive into the port marked for FlashBack.
4. Hold the FlashBack button for three seconds, until its LED has blinked three times.
5. Wait until the LED goes out. This takes up to about 8 minutes. Until then, do not remove the drive, cut the power,
   turn the board on or clear CMOS.

If the LED blinks for five seconds and then stays lit, FlashBack did not start: check the format of the drive and the
file name. The ASUS instructions are [here](https://www.asus.com/support/faq/1038568/).

## With EZ Flash

Only while the ASUS BIOS is installed, for example to change its version before the first coreboot flash:

1. Copy the `.CAP` file to a FAT32 USB drive.
2. Press Del or F2 at the start, then F7 for the advanced mode.
3. Open **Tool**, then **ASUS EZ Flash 3 Utility**, and choose the drive and the file.
4. Do not turn the board off until it is done.

## With your own backup

Write only its BIOS region. This includes the serial number block and your old BIOS settings:

```bash
flashrom -p PROGRAMMER --ifd -i bios -N -w backup.rom
```

Never write a backup back whole if it was made from Linux: a part of the chip cannot be read there, and the file has
filler in its place.

For the PRIME Z790M-PLUS with an external programmer, write a backup of the 16 MiB chip as it is. From a 24 MiB backup, take
the last 16 MiB first: `tail -c 16777216 backup.rom > bios-chip.rom`.

## Afterwards

- Check the serial number and UUID with `sudo dmidecode -t system -t baseboard`. If they are gone, see
  [Restoring the serial number block](flashing.md#restoring-the-serial-number-block). That works with the ASUS BIOS too.
- The settings, boot entries and Secure Boot keys of coreboot are gone. Boot entries may have to be made again.
- Disks that are unlocked by the TPM (BitLocker, or LUKS with a TPM key) ask for their recovery key. Have it ready before
  you flash.
- The ASUS BIOS may block writes from Linux, so going to coreboot again can need the programmer.

## What has been tested

- On the PRIME N100I-D D4, the BIOS region of the 0405 file was written with the header removed, and the board started.
  That was the whole region, without keeping the serial number block.
- The layouts that keep the block were only checked on files: against the ASUS files of all boards, and for the ROG STRIX B760-I,
  the ROG STRIX Z690-A and the PRIME Z790M-PLUS also against a backup of a real board. In those three, all data of the
  board is inside the block that is kept.
