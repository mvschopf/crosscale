# Installation and recovery

For the Xteink X4 Pro only. The firmware file replaces the application. It does not contain or change the bootloader or
the partition table.

## First: is the USB port locked?

Some units, mostly from third-party stores, leave the factory with USB flashing locked. To find out, connect the reader to a
computer with a data cable and wake it. In Chrome, open <https://crosspointreader.com/#flash-tools>, choose the X4 Pro and look
for the reader in the browser's list of devices. Then cancel, without writing anything.

| Result | Ways back if a firmware does not start |
| --- | --- |
| The reader appears | Automatic return, recovery mode, and USB |
| It never appears, with other cables and ports too: treat it as locked | Automatic return and recovery mode only |

**CrosScale can be installed on a locked reader** that already runs CrossPoint 2.1.0, because it installs from the SD card. It works
on one: the owner of the reader used to test this project reports that its USB is locked.

**The risk is higher there: a failure that neither of the two catches leaves no known way out.** They are listed below, under "What
the automatic return does not catch". CrossPoint's README warns that firmware other than CrossPoint and CrossInk may leave a
locked reader stuck. This project is CrossPoint with an addition, and keeps its update and recovery functions, but it is not the
official build, so the warning applies.

## Before installing

1. **The official CrossPoint 2.1.0 must be installed and working.** Settings shows the version. It is the firmware that the
   automatic return goes back to.
2. Have the official X4 Pro `.bin` of CrossPoint 2.1.0 on the SD card too, in its root, for recovery mode.
   [Release page](https://github.com/crosspoint-reader/crosspoint-reader/releases/tag/2.1.0).
3. With the reader asleep and unplugged, try recovery mode (below) once, and leave it without choosing a file. It must open.
4. Copy the card's `.crosspoint` folder to a computer.
5. Charge the battery.

## Install

1. Copy the Tailscale `.bin` to the root of the SD card.
2. On the reader: Settings > System > "SD Card Firmware Update", and select it.

The reader checks the file, writes it into the unused one of its two application areas, and only then switches to it. If this
is interrupted before the switch, the old firmware goes on working.

3. Let it start. If Settings > Connectivity shows "Tailscale", it is running. If the reader restarts by itself a few times and
   the row is missing, the automatic return brought the previous firmware back. Do not install it again, and report it.

Do not install this firmware twice in a row, or an update over it: that would overwrite the official firmware in the other area.
To update later, use "Check for Updates", or return to the official one first.

## Update from the reader

Since 0.5.0, with a published release:

1. Charge the battery, and keep the official 2.1.0 `.bin` on the SD card.
2. On the reader: Settings > System > "Check for Updates". It joins Wi-Fi, without Tailscale, and looks for a newer CrosScale.
3. If there is one, the screen shows both versions. Select "Update" and wait for the restart.

The first update of this kind **replaces the official firmware stored in the reader**. From then on the automatic return goes back to
the CrosScale version that made the update, which was working. Going back to the official one still works, with its `.bin`.

If the download fails, the reader goes on with the current version. Repeat the update soon: until one succeeds, the other area may be
incomplete, and then the automatic return has nothing to go back to.

## Update from the SD card

The only way for versions before 0.5.0.

1. Copy the official 2.1.0 `.bin` and the new CrosScale `.bin` to the SD card.
2. Install the **official** one and let it start. The "Tailscale" row disappears from Settings > Connectivity.
3. Install the new CrosScale once.

The official firmware is then in the other area again. The Tailscale registration and the settings stay, so there is no need to sign in again.

## Automatic return

If the firmware crashes three times in a row while starting, the reader goes back by itself to the firmware in the other
application area. It first checks that this one is complete and undamaged. A start that takes more than a minute counts as a
crash. Ten seconds of normal running set the count to zero. Switching off, Reset, waking up, an empty battery and CrossPoint's
own restarts do not count.

## Return, while the reader still works

Do the same with the official `.bin`. Settings, books and reading positions stay. The Tailscale keys also stay in the
reader's internal storage, unused: remove the reader in the Tailscale admin console.

## Recovery

Try these in order. Stop at the first one that works. The first three need no USB.

1. **Recovery mode.** Unplug the cable. With the reader asleep or off, hold the lower side button and Power together until the
   list of firmware files appears. Select the official `.bin`. If the reader restarts by itself all the time, press Reset
   while holding both: the code allows this, but only the start from sleep was tried, in the emulator.
2. **Home instead of the last book.** Press and release Reset, then hold Back and Power.
3. **Settings file.** Move only `/.crosspoint/settings.json` or `/.crosspoint/state.json` from the card to a computer.
   Do not delete the `.crosspoint` folder.
4. **USB, web page.** Open <https://crosspointreader.com/#flash-tools>, select the X4 Pro and the official release.
5. **USB, command line.** For someone used to a terminal. Install `esptool` (`pip install esptool`) and replace
   `PORT` and `official.bin`:

   ```sh
   esptool.py --chip esp32s3 --port PORT read_flash 0x0 0x1000000 backup.bin
   esptool.py --chip esp32s3 --port PORT write_flash 0x10000 official.bin
   esptool.py --chip esp32s3 --port PORT erase_region 0xe000 0x2000
   ```

   - The first command saves the whole flash. **`backup.bin` contains the Tailscale private keys.** Keep it
     private and delete it afterwards.
   - The second must end with "Hash of data verified". If it does not, repeat it and do not go on.
   - The third makes the reader start the first application area, where the second command put the official firmware.
     Without it, a reader that was running the other area goes on running it. Never run it before the second succeeds.
   - None of them writes to the bootloader (`0x0`), the partition table (`0x8000`) or the settings (`0x9000`).
   - Do not use `erase_flash`. It also deletes the bootloader and the internal settings, which include a secret that
     CrossPoint uses to protect the keys of some books.

   If the port does not stay, hold the upper side button while pressing Reset. CrossPoint's source says that this button is
   connected to GPIO0, which puts an ESP32-S3 in download mode. On a locked unit this may not help.

## What the automatic return does not catch

| Failure | What happens |
| --- | --- |
| A crash before the Arduino core starts, earlier than our check | The bootloader is expected to go back by itself. It did in the emulator, but the reader's own bootloader may differ. No code of ours runs that early |
| A crash or a freeze after ten seconds of running | The reader restarts or stays frozen. Recovery mode still opens |
| It starts, but the screen, touch or buttons do not work | Not noticed, because the firmware does not crash |
| The other area is empty or damaged | It stays where it is, because there is nothing better to start |
| A fault in the return itself, or damage to the flash memory | No protection |

After an update from the reader, both areas hold a CrosScale. If both fail in the same way, for example because of a file on the
SD card, the reader goes from one to the other every three crashes. Recovery mode still opens.

The official firmware does not have this protection. Once the reader is back there, it behaves as it always did.

The reports for [0.2.2](../reports/0.2.2-tests.md), [0.2.3](../reports/0.2.3.md), [0.3.0](../reports/0.3.0.md), [0.4.0](../reports/0.4.0.md),
[0.5.0](../reports/0.5.0.md), [0.6.0](../reports/0.6.0.md), [0.7.0](../reports/0.7.0.md),
[0.8.0](../reports/0.8.0.md) and [0.8.1](../reports/0.8.1.md) have the results. On a real reader, only the
installation of 0.2.2, 0.2.3, 0.3.0 and 0.4.0 from the SD card is confirmed, and that of 0.6.0 with "Check for Updates". 0.7.0, 0.8.0
and 0.8.1 also run there, but how they were installed was not reported. Recovery and the automatic return were tried only in the emulator.
