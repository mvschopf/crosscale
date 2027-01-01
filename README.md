<p align="center">
  <img src="module/branding/crosscale-icon.svg" alt="CrosScale logo: an open book with scales on its right page" width="160">
</p>

<h1 align="center">CrosScale</h1>

<p align="center">
Your own book server on your e-reader, wherever there is Wi-Fi.<br>
<a href="https://github.com/crosspoint-reader/crosspoint-reader">CrossPoint</a> with
<a href="https://tailscale.com/">Tailscale</a> inside, for the Xteink X4 Pro.
</p>

<p align="center">
  <img src="docs/images/sign-in.png" alt="Sign in to Tailscale: a QR code to scan with a phone" width="24%">
  <img src="docs/images/test-connection.png" alt="Test connection screen: Wi-Fi, Tailscale, address and server are OK" width="24%">
  <img src="docs/images/catalog.png" alt="A book catalog opened through Tailscale" width="24%">
  <img src="docs/images/sleep.png" alt="Sleep screen with the CrosScale logo" width="24%">
</p>
<p align="center"><sub>Pictures from an emulator, with invented servers and addresses.</sub></p>

## What it does

Tailscale is a private network between your own devices. With it on the reader, CrossPoint's network features reach a
server at home from any Wi-Fi, without opening it to the internet:

- **No typing:** scan a QR code with your phone, and approve the reader in your Tailscale account.
- **Reading progress:** CrossPoint Sync or a KOReader sync server, by hand or whenever the reader sleeps.
- **Books:** OPDS catalogs such as BookOrbit's, with downloads.
- **Only when needed:** the connection starts with Wi-Fi and ends with it. Nothing runs while you read.
- **Updates:** Settings > System > "Check for Updates" finds new versions here.

With Tailscale off, the reader works like the original CrossPoint, with one exception on purpose: its web page never opens or
replaces the settings file, `settings.json`. [Known risks](docs/RISKS.md) says why.

## Credits

CrosScale exists thanks to these two projects. It downloads them and adds its own code and small patches:

- [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader), the firmware that CrosScale is built on
  ([MIT license](licenses/CrossPoint-MIT.txt))
- [MicroLink](https://github.com/CamM2325/microlink) by Cameron Malone, the Tailscale client for the ESP32
  ([MIT license](licenses/MicroLink-MIT.txt))

[Licenses](#licenses) has the others.

## Get started

You need an **Xteink X4 Pro** with the official CrossPoint 2.1.0, a Tailscale account, and your server already in Tailscale.

1. **Read [the installation guide](docs/INSTALL_AND_RECOVERY.md).** It has a check to do before installing, and the way back.
   **A reader with locked USB**, as some units from third-party stores have, works too if it already runs CrossPoint 2.1.0, because
   CrosScale installs from the SD card. Its owner reports that the reader used to test this project is locked. The risk is higher,
   though: you cannot recover it over USB, so a rare failure could have no way out.
2. **Download** `crosscale-<version>-x4pro.bin` from the [latest release](https://github.com/mvschopf/crosscale/releases/latest)
   and the official X4 Pro `.bin` from [CrossPoint 2.1.0](https://github.com/crosspoint-reader/crosspoint-reader/releases/tag/2.1.0),
   which is your way back. Copy both to the SD card.
3. **Install** it on the reader: Settings > System > "SD Card Firmware Update".
4. **Connect:** Settings > Connectivity > Tailscale. Turn it on and select "Connect now".
5. **Sign in:** scan the QR code on the screen with your phone, and approve the reader in your Tailscale account.
6. **Add your server** in CrossPoint, by its `100.x` address or by a name that your own DNS server knows.
7. **Try it:** "Test connection", on the same Tailscale screen, goes the way to your server and shows where it stops.

To stay registered, open the reader's "..." menu [in the admin console](https://login.tailscale.com/admin/machines) and select
"Disable key expiry". Otherwise you have to sign in again after some months. If you lose the reader, remove it there at once.

To return to the original, install the official `.bin` in the same way.

## Good to know

- **Sync:** open Settings > Connectivity > CrossPoint Sync and set the sync server URL to `http://100.x.x.x:port`, with the user
  name and password of that server. "Authenticate" tests it. With a book open, "Sync Progress" in the menu syncs by hand.
- **Without a connection, nothing is sent.** If Tailscale is on but not connected, sync and catalogs in your Tailscale network
  wait, and the screen says why. A public catalog still opens, if the reader has opened it once with Tailscale connected.
- **A key instead of the QR code:** create an auth key in the
  [admin console](https://login.tailscale.com/admin/settings/keys), not reusable and with a short expiry. Save it as the only text
  in `tailscale-key.txt` in the root of the SD card, then select "Connect now". The reader erases the file after it connects.
- **Relay region:** this row must show the region of your server: "Nearest DERP" in the output of `tailscale netcheck` there.
  It starts as Sao Paulo. The limits in [ARCHITECTURE.md](guidelines/ARCHITECTURE.md) explain why.
- **Names:** a DNS server under "Nameservers" in the admin console must know them. MagicDNS names (`*.ts.net`) do not work.
- **Known risks** are in [docs/RISKS.md](docs/RISKS.md), and what changed in each version in [CHANGELOG.md](CHANGELOG.md).

## Status

Version 0.8.1 fixes a security problem of all earlier versions, described in [CHANGELOG.md](CHANGELOG.md). It works on one
real X4 Pro, as its owner reported: File Transfer, sync and a BookOrbit catalog. With 0.8.0 the owner also tried
signing in with the QR code and a real Tailscale account, "Test connection" and book downloads. The failure cases, such as an expired registration or a catalog held back without
the tunnel, were tested in an emulator only. 0.6.0 was installed on that reader by "Check for Updates", and 0.4.0 also worked
there away from home. Other readers are not supported yet.
[guidelines/VERSIONS.md](guidelines/VERSIONS.md) records what was built and tested.

This is an independent project. It is not affiliated with Tailscale Inc., Xteink, CrossPoint or MicroLink.

## For developers

The goal is a minimal client: connect, disconnect, show the state and the IP address, and let CrossPoint's existing network
features reach the owner's tailnet. Nothing else is in scope unless the owner asks for it.

1. [guidelines/ARCHITECTURE.md](guidelines/ARCHITECTURE.md): modules, limits and decisions
2. [guidelines/SECURITY.md](guidelines/SECURITY.md): keys, checks that must stay on, device safety
3. [guidelines/AI_DEVELOPMENT_RULES.md](guidelines/AI_DEVELOPMENT_RULES.md): how work is done and delivered
4. [guidelines/VERSIONS.md](guidelines/VERSIONS.md): exact versions and test results
5. [docs/PUBLISHING.md](docs/PUBLISHING.md): how to publish a version

## Layout

```
README.md
CHANGELOG.md              what changed in each version, for users
versions.env              exact upstream versions, read by the scripts
guidelines/               how the project works
install-instructions.txt  short installation guide, also delivered beside the zip
technical-overview.txt    summary for developers, also delivered beside the zip
docs/                     installation, recovery, risks, publishing, pictures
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

## Licenses

CrosScale's own code and documentation are under the MIT license: [LICENSE](LICENSE). It does not cover the projects below, which
keep their own licenses:

- CrossPoint Reader, MIT: [licenses/CrossPoint-MIT.txt](licenses/CrossPoint-MIT.txt)
- MicroLink by Cameron Malone, MIT: [licenses/MicroLink-MIT.txt](licenses/MicroLink-MIT.txt)
- wireguard-lwip, included in MicroLink, BSD-3-Clause:
  [licenses/wireguard-lwip-BSD-3-Clause.txt](licenses/wireguard-lwip-BSD-3-Clause.txt)
- eink-qemu, GPL-2.0, is used only as a test tool and is not part of the firmware

CrossPoint's other dependencies have their own licenses, listed in its `licenses/` directory. They include
wolfSSL, so the compiled firmware (`.bin`) as a whole is under GPLv3, as CrossPoint states. Whoever publishes it must
follow those terms, which include offering the complete source.
