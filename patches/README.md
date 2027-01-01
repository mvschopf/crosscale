# Patches

Small changes to the originals, one file per purpose, named `<project>-<number>-<purpose>.patch`.
`scripts/fetch.sh` applies them in order and stops if one does not apply. They are written against the
versions in [guidelines/VERSIONS.md](../guidelines/VERSIONS.md).

| Patch | What it changes | Why it cannot live in our module |
| --- | --- | --- |
| `crosspoint-01-connect-after-wifi` | After the Wi-Fi screen joins a network, opens our connection screen if Tailscale is on. A feature that only uses the internet can decline it | Every CrossPoint network feature starts from this screen |
| `crosspoint-02-settings-row` | Adds the "Tailscale" row to Settings > Connectivity | The list is built in CrossPoint |
| `crosspoint-03-connect-before-sleep` | Connects before CrossPoint's network work on the way to sleep, if Tailscale is on | That work joins Wi-Fi without the Wi-Fi screen |
| `crosspoint-04-translations` | Adds our texts, also those of the update screen, in English and Brazilian Portuguese | CrossPoint generates its text tables from its own files; other languages show English |
| `crosspoint-05-return-after-crashes` | Tells the boot guard at every `loop()` that the reader works | Only CrossPoint's `loop()` knows |
| `crosspoint-06-crosscale-updates` | "Check for Updates" looks for CrosScale releases, compares CrosScale versions, verifies the server and explains what an update replaces | It is CrossPoint's own update function |
| `crosspoint-07-crosscale-identity` | Shows the CrosScale logo, name and version on the start and sleep screens, in Settings, in the crash report and on the web page, and the CrossPoint version beside it where there is room | They are CrossPoint's own screens and pages |
| `crosspoint-08-sync-needs-tunnel` | Asks our module before each sync request, and shows why one was not sent | The requests start inside CrossPoint's sync code |
| `crosspoint-09-catalogs-need-tunnel` | The same for lists, covers and books of catalogs, and stops a download that lost the tunnel | The requests start inside CrossPoint's catalog screen and download function |
| `crosspoint-10-web-page-without-tunnel` | File Transfer and Calibre do not connect Tailscale, and the web page does not start while a tunnel is there | Both screens and the page are CrossPoint's |
| `crosspoint-11-protect-settings-and-key` | Keeps `settings.json` and `tailscale-key.txt` out of reach of the web page and of plugins, also with Tailscale off | The list of protected files is CrossPoint's |
| `microlink-01-wipe-temporary-secrets` | Overwrites the buffers that held the auth key and one handshake value before they are released | They are private to MicroLink |
| `microlink-02-relay-region` | Lets the program choose the relay region when MicroLink starts, not only when it is compiled | MicroLink reads a compiled constant |
| `microlink-03-external-task-stacks` | Puts the stacks of three of MicroLink's four tasks, 34 KB, in external memory | MicroLink creates its own tasks |
| `microlink-04-name-servers` | Keeps the DNS servers from the tailnet's settings and hands them to the program | MicroLink receives them and drops them |
| `microlink-05-expired-registration` | Reports that the device key has expired, and can make a new one for a new auth key | MicroLink takes this answer for success |

`microlink-03` depends on `CONFIG_ML_OTA_ROLLBACK` being off, as it is in `integration/microlink/microlink_config.h`. Before
applying it to another MicroLink version, check again which tasks write to flash: decision 14 in
[ARCHITECTURE.md](../guidelines/ARCHITECTURE.md) tells how.

MicroLink's files use Windows line ends. Keep them when changing these patches.
