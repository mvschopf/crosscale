# Crosscale

Tailscale for CrossPoint on the Xteink X4 Pro.

Crosscale is a minimal Tailscale client for [CrossPoint](https://github.com/crosspoint-reader/crosspoint-reader)
on the Xteink X4 Pro (ESP32-S3), based on [MicroLink](https://github.com/CamM2325/microlink).

Goal: connect, disconnect, show the state and the IP address, and let CrossPoint's existing network
features reach the owner's tailnet. Nothing else is in scope unless the owner asks for it.

**Status: stage 2 (0.6.0).** In the emulator it connects to a compatible test server, syncs reading progress with a CrossPoint
Sync server, opens a BookOrbit catalog and downloads its books. Earlier versions ran on one real reader: CrossPoint Sync (0.2.2) and
BookOrbit's lists (0.2.3) worked there. 0.3.0 corrected book downloads, and its owner reported that it works. The owner
then reported that 0.4.0 works too, and that syncing and downloading a book also work away
from home, through a phone's hotspot. 0.5.0, which finds new versions of Crosscale by itself, and
0.6.0, which has its own logo and shows its own version, were not tried on a reader yet.
[guidelines/VERSIONS.md](guidelines/VERSIONS.md) records what was built and tested.

This is an independent project. It is not affiliated with Tailscale Inc., Xteink, CrossPoint or MicroLink.

## Read first

1. [guidelines/ARCHITECTURE.md](guidelines/ARCHITECTURE.md): modules, limits and decisions
2. [guidelines/SECURITY.md](guidelines/SECURITY.md): keys, checks that must stay on, device safety
3. [guidelines/AI_DEVELOPMENT_RULES.md](guidelines/AI_DEVELOPMENT_RULES.md): how work is done and delivered
4. [guidelines/VERSIONS.md](guidelines/VERSIONS.md): exact versions and test results
5. [docs/RISKS.md](docs/RISKS.md): known risks and limitations

## Use

1. In the Tailscale admin console, create an auth key: not reusable, short expiry.
2. Save it as the only text in a file named `tailscale-key.txt` in the root of the SD card.
3. On the reader: Settings > Connectivity > Tailscale. Turn it on, then select "Connect now".

From then on, the tunnel starts whenever the reader joins Wi-Fi and ends with that network session. The key file
is overwritten and erased after the first successful connection. In CrossPoint, enter servers by their `100.x` address,
or by a name that the tailnet's own DNS server knows ("Nameservers" in the admin console). MagicDNS names (`*.ts.net`) do not work. With Tailscale off, the reader works like the original CrossPoint.

For CrossPoint Sync, open Settings > Connectivity > CrossPoint Sync and set the sync server URL to
`http://100.x.x.x:port`, with the user name and password of that server. "Authenticate" tests it. With a book open, the
menu's "Sync Progress" syncs by hand; "Sync On Sleep" does it whenever the reader sleeps.

The last row of the Tailscale screen, "Relay region", must show the region of the server you want to reach: "Nearest DERP" in the
output of `tailscale netcheck` on that server. It starts as Sao Paulo. The limits in
[guidelines/ARCHITECTURE.md](guidelines/ARCHITECTURE.md) explain why.

Settings > System > "Check for Updates" looks for new versions of Crosscale in this project's GitHub releases, and
[docs/PUBLISHING.md](docs/PUBLISHING.md) tells how to publish one. Installing an official CrossPoint `.bin` removes Tailscale from the reader.

## Install and return

This firmware is only for the X4 Pro and replaces the application, not the bootloader or the partition table.

1. Copy the `.bin` to the SD card and select it in Settings > System > "SD Card Firmware Update".
2. To return, do the same with the official `.bin` of CrossPoint 2.1.0 for the X4 Pro.

Read [docs/INSTALL_AND_RECOVERY.md](docs/INSTALL_AND_RECOVERY.md) first. It has a check to do before installing, and the way
out if the reader does not start.

## Layout

```
README.md
CHANGELOG.md              what changed in each version, for users
versions.env              exact upstream versions, read by the scripts
guidelines/               how the project works
install-instructions.txt  short installation guide, also delivered beside the zip
technical-overview.txt    summary for developers, also delivered beside the zip
docs/                     installation, recovery, risks, publishing
reports/                  changes, tests and comparison with the original, for each reviewed version
module/tailscale_link/    connection control, settings, key, and the MicroLink adapter
module/tailscale_ui/      the screens
module/boot_guard/        return to the previous firmware after repeated crashes
module/updates/           release names and versions, verified download of updates
module/branding/          the logo and the name shown on the screens
integration/              build settings added to the downloaded originals
patches/                  changes to CrossPoint and MicroLink, one file per purpose
tests/host/               tests that run on a computer
tests/emulator/           connection scenarios for the emulator
tests/network/            configuration of the private test network
tests/firmware/           code for the test build only: less free memory, as on a real reader
scripts/                  fetch, build, verify, emulate, connection tests, package
LICENSE                   license of this project
licenses/                 licenses of the code we build on
build/                    downloads and build output (not part of the project)
```

## Build and test

Linux, Python 3.10 or newer, git, a C++20 compiler and cppcheck. The connection tests also need Go, Rust,
Node.js 22.13 or newer, OpenSSL and root (MicroLink always uses port 80 for the control server).

```sh
scripts/fetch.sh                       # download the originals, apply the patches
scripts/verify.sh                      # all checks, including the X4 Pro build
scripts/setup_emulator.sh              # once: compile the emulator
scripts/emulate.sh                     # start the build in the emulator
scripts/setup_test_network.sh          # once: Headscale, a relay, a Tailscale client, a sync server
scripts/test_network.sh start          # "start relay": without a direct path
scripts/build.sh x4pro-tailscale-test  # firmware that uses the test server; never install it
scripts/test_connection.sh             # "slow": 25 connections in a row, and one hour connected
scripts/test_network.sh stop
```

`scripts/test_fixes.sh` removes each correction from a copy of the code and shows that a test notices.
`scripts/test_update.sh` checks for updates in the emulator, against an invented release.
`scripts/test_boot_guard.sh` installs firmwares that fail on purpose in the emulator.
`scripts/compare_original.py ORIGINAL_BUILD OUR_BUILD` compares two build directories object by object.

If the network blocks `api.registry.platformio.org`, use `scripts/fetch.sh --github-libs`.

## Credits and licenses

Crosscale's own code and documentation are under the MIT license: [LICENSE](LICENSE). It does not cover the projects below, which
keep their own licenses:

- CrossPoint Reader, MIT: [licenses/CrossPoint-MIT.txt](licenses/CrossPoint-MIT.txt)
- MicroLink by Cameron Malone, MIT: [licenses/MicroLink-MIT.txt](licenses/MicroLink-MIT.txt)
- wireguard-lwip, included in MicroLink, BSD-3-Clause:
  [licenses/wireguard-lwip-BSD-3-Clause.txt](licenses/wireguard-lwip-BSD-3-Clause.txt)
- eink-qemu, GPL-2.0, is used only as a test tool and is not part of the firmware

CrossPoint's other dependencies have their own licenses, listed in its `licenses/` directory. They include
wolfSSL, so the compiled firmware (`.bin`) as a whole is under GPLv3, as CrossPoint states. Whoever publishes it must
follow those terms, which include offering the complete source.
