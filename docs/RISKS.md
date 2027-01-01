# Known risks and limitations

State of 0.8.1. It runs on one real reader, but nothing here was measured on it.

## The reader itself

| Risk | Situation | What to do |
| --- | --- | --- |
| The reader does not start after an update | Small. 0.8.1 and earlier versions started on one real X4 Pro, but other units may differ. After three crashes the reader returns to the previous firmware by itself. Some failures escape this, and with locked USB they leave no known way out | Follow [INSTALL_AND_RECOVERY.md](INSTALL_AND_RECOVERY.md), with the official firmware installed first. It also installs on a locked reader that already runs CrossPoint 2.1.0, and the owner reports that the one real reader it works on is locked. The safest choice for a locked reader is still to wait until someone has tried this version on an unlocked one |
| Damage to the bootloader or partition table | The installation does not write there, and both are identical to the original's | Never use `erase_flash` or the `firmware.factory.bin` of a build |
| An update from GitHub is bad | "Check for Updates" replaces the firmware in the other area. The one that made the update stays, and the reader returns to it after three crashes. The official firmware is no longer stored in the reader | Keep the official `.bin` on the SD card: recovery mode installs it |
| An update stops halfway | The running firmware goes on working, but the other area is incomplete until an update succeeds. Until then there is nothing to return to | Repeat the update soon, on a good Wi-Fi |
| Someone takes over the GitHub account | They could publish a firmware for every reader | Two-factor authentication, see [PUBLISHING.md](PUBLISHING.md) |

## Credentials

| Risk | Situation | What to do |
| --- | --- | --- |
| Someone with the reader in hand reads its flash by USB | The Tailscale private keys are stored there without encryption. With them, another computer can act as this reader in the tailnet | If the reader is lost, remove it in the Tailscale admin console at once |
| Someone with the SD card reads the other passwords | CrossPoint keeps the Wi-Fi and sync passwords on the card, only disguised with the reader's network address (MAC), which is not a secret. The original does the same, and this project did not change it | If the card is lost, change those passwords |
| Someone takes the SD card before the first connection | The auth key is plain text until then | Use a key that is not reusable and expires in a day. Create the file just before connecting |
| Traces of the auth key on the card | The file is overwritten and then deleted. The card's own controller may keep old copies that a computer cannot normally see. If the card refuses the write, only the log says so, and the next connection tries again | The one-time key is worthless after its first use |
| The reader gives access to the home network | It can reach whatever the tailnet's rules allow | Limit it to the server and port it needs, as in [SECURITY.md](../guidelines/SECURITY.md) |
| Someone else scans the QR code | They could add the reader to their own Tailscale account. The reader would then not reach the owner's servers | Do not show the code to others. "Disconnect", and check that the reader is in the admin console |
| Before 0.8.1: a stranger on the same Wi-Fi reaches the tailnet | With Tailscale on, File Transfer and Calibre also opened the tunnel. Their page has no password. Somebody on the Wi-Fi could upload a settings file that turns plugins on, and then send requests through the reader to any server it reaches. This was reproduced in the emulator with 0.8.0 | Update. Until then turn Tailscale off before opening these screens. Keeping plugins off is not enough |
| The settings file is closed to the web page and to plugins, also with Tailscale off | The one exception to "with Tailscale off, the reader works like the original CrossPoint". Otherwise somebody on the same Wi-Fi could turn plugins on and install one while Tailscale is off, and wait for it to be turned on | To copy or replace `/.crosspoint/settings.json`, put the SD card in a computer |
| A plugin that somebody else installed | With plugins on, anybody on the same Wi-Fi can install one while File Transfer is open, because the page has no password. It can act later, while sync or a catalog uses the tunnel | Keep plugins off. If you use them, open File Transfer only on a Wi-Fi that you trust |
| A plugin's server without the tunnel | If Tailscale fails or is skipped, CrossPoint still contacts it over the ordinary network. Sync and catalogs do not do this | Use a password found nowhere else |
| A public catalog without the tunnel | Its name waits for Tailscale if the reader never saw it while connected | Open it once with Tailscale connected, or turn Tailscale off |
| The registration in Tailscale expires | After some months the reader cannot connect, and the screen asks to sign in again | "Disable key expiry" for the reader in the admin console |

### Why the flash is not encrypted

The ESP32-S3 can encrypt its flash, or only its settings. Both need a secret burned into the chip's fuses, which can never
be undone. This was evaluated and rejected:

- Flash encryption needs a bootloader built for it, which this project must not change. A power cut during the first
  encryption leaves the flash unusable until it is written again by USB.
- The official CrossPoint `.bin` could no longer be written by USB in the usual way, so recovery would become harder.
- The original CrossPoint could not read encrypted internal settings: returning to it would lose what it keeps there,
  including the Bluetooth pairing and the secret it uses to protect the keys of some books.
- Encrypting with a key kept in the firmware or derived from the chip's serial number would only hide the
  data: whoever can read the flash can also read that key.

Espressif's documentation: [flash encryption](https://docs.espressif.com/projects/esp-idf/en/v5.5.3/esp32s3/security/flash-encryption.html),
[NVS encryption](https://docs.espressif.com/projects/esp-idf/en/v5.5.2/esp32s3/api-reference/storage/nvs_encryption.html).

## Stability

- **Internal memory while connected.** 0.3.0 frees 34 KB of it. The figures are in [the test report](../reports/0.3.0.md). A real
  Wi-Fi radio uses more memory than the emulator shows. The tests take that into account with an estimate, not with a measurement.
- **Task stacks in external memory while connected** (since 0.3.0). Such a task must not write to flash. The compiled firmware was
  checked for this, see decision 14 in [ARCHITECTURE.md](../guidelines/ARCHITECTURE.md). A mistake would appear as a crash
  while connected, and a restart ends it.
- **Small blocks in external memory while connected** (since 0.2.3). `malloc()` could already return external memory, so code that
  cannot use it was already at fault, but such a fault would now show more often. It would appear as a crash while connected, and
  a restart ends it.
- **If MicroLink does not stop**, the reader gives up after two attempts of up to 30 seconds, gives up that memory, and
  refuses a new connection until it restarts. CrossPoint restarts whenever a network screen closes, so this lasts little.
- **Lost Wi-Fi is noticed late**, after about a minute in the emulator. Requests fail in the meantime.
- **The automatic return can also act on a firmware that worked before**, if it crashes three times in a row within ten seconds of
  starting. Then the older firmware starts, with the same card and settings.
- **Cancelling in the instant between registration and "Connected"** leaves the already used key on the card. The next
  connection should succeed with the reader's own keys and then erase it. This exact instant was not tested.

## MicroLink

MicroLink is beta software by one author and has had no independent security audit that we know of. Our review is in
[the change report](../reports/0.2.2-changes.md). It found no hole that lets an outsider in, but it was a reading by one AI,
not an audit by a specialist. Points left as they are, because fixing them means changing MicroLink itself:

- If the flash refuses to store new keys, it goes on with temporary ones, and the reader registers again each time.
- WireGuard's extra protection against floods of handshakes (cookies) is never activated.
- A copy of a key shared with a peer, used only to find direct paths, is not wiped from the stack.

## Functions

- Servers are reached by their `100.x` address, or by a name that a DNS server named in the tailnet's settings knows. MagicDNS names
  (`*.ts.net`) do not work.
- With "Override DNS servers" on, that DNS server answers for every name while connected, as on other Tailscale devices. If it is off,
  each lookup takes 6 seconds longer, and then the Wi-Fi's own server is asked.
- Only one relay region is used, the one chosen on the Tailscale screen. See the limits in
  [ARCHITECTURE.md](../guidelines/ARCHITECTURE.md).
- CrossPoint turns Bluetooth off while Wi-Fi is on, and runs one network function at a time. This is how the original works.
- CrossPoint accepts any certificate for HTTPS catalogs and sync. This project did not change that. Inside the tunnel, WireGuard
  already proves which device answers. A private authority, such as Caddy's, therefore works without installing its certificate.
- "Check for Updates" finds only CrosScale versions. Installing an official CrossPoint `.bin` from the SD card removes Tailscale.
