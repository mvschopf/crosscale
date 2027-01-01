# Versions and results

The project is called CrosScale since 0.2.2. Files of earlier versions are named `tailscale-x4pro`.

`versions.env` holds the same upstream versions for the scripts. Change both together.

## Upstream

| Project | Version | Commit |
| --- | --- | --- |
| CrossPoint | 2.1.0 (2026-12-15) | `67cd59b8ee37008f0d766fd36ee4be4cebf0fb50` |
| FreeInk SDK | Pinned by CrossPoint as a submodule | `f588436f25c226d4d9e9de53ab042d1871a885ac` |
| MicroLink | 2.3.0 plus later documentation and CI commits (2026-11-26) | `ebfd26ac770422f84492756efc298a11363d0f30` |
| eink-qemu | 0.12.2 (2026-12-24) | `841a6622e5ce070e90ac19a948fce59999be62d4` |

CrossPoint 2.1.0 selects the rest: pioarduino platform 55.03.311, Arduino core 3.3.11 and its libraries.
Checks use PlatformIO Core 6.1.19 (pioarduino) and clang-format 21.1.8. Connection tests use Headscale 0.29.7,
Tailscale 1.104.7 with its relay `derper`, and CrossPoint Sync 0.5.1
(`796643e11456a16ef72bea0f283c1e36c48da91a`).

## Last working firmware

0.8.1, on the owner's X4 Pro (reported on 2026-12-31). Asked to send a book by File Transfer, sync and open BookOrbit, the owner
answered that everything worked. 0.8.0 before it: sync, book downloads, and signing in with the QR code and a real Tailscale
account. The owner has not seen the failure cases there. 0.6.0 was installed on it by "Check for Updates" from the real release on
GitHub. The ways to update are in
[INSTALL_AND_RECOVERY.md](../docs/INSTALL_AND_RECOVERY.md).

## File Transfer without the tunnel: 0.8.1 (2026-12-31)

A security fix for all earlier versions. Upstream versions did not change; there are two new patches for CrossPoint.

- [Changes and tests](../reports/0.8.1.md)

## Sign-in with a QR code, safer catalogs: 0.8.0 (2026-12-31)

Upstream versions did not change; there is one new patch for CrossPoint.

- [Changes and tests](../reports/0.8.0.md)

## Safer sync, expired registration, connection test: 0.7.0 (2026-12-31)

Upstream versions did not change; there is one new patch for CrossPoint and one for MicroLink. The name is now written CrosScale.

- [Changes and tests](../reports/0.7.0.md)

## Logo and version of its own: 0.6.0 (2026-12-31)

The screens show the CrosScale logo, name and version. Upstream versions did not change; there is one new CrossPoint patch. From this
version on, [CHANGELOG.md](../CHANGELOG.md) lists the changes for users.

- [Changes and tests](../reports/0.6.0.md)

## Updates from GitHub: 0.5.0 (2026-12-31)

"Check for Updates" looks for CrosScale releases, over a connection that verifies the server. The `.bin` is now named
`crosscale-<version>-<model>.bin`, the name that readers look for. Upstream versions did not change; there is one new CrossPoint patch.

- [Changes and tests](../reports/0.5.0.md)

## Servers by name: 0.4.0 (2026-12-31)

Names work if the tailnet's DNS settings name a server that knows them. Upstream versions did not change; there is one new
MicroLink patch.

- [Changes and tests](../reports/0.4.0.md)

## Book downloads and choice of relay region: 0.3.0 (2026-12-31)

On a real reader, 0.2.3 answered "Download failed" at once for every book of a BookOrbit catalog while connected. CrossPoint asks for
40,000 bytes of free internal memory before a download. 0.3.0 puts 34 KB of MicroLink's task stacks in external memory. The relay
region is now chosen on the reader. Upstream versions did not change; there are two new MicroLink patches.

- [Changes and tests](../reports/0.3.0.md)

## Long catalog pages: 0.2.3 (2026-12-31)

On a real reader, 0.2.2 showed "Failed to parse feed" for BookOrbit's book lists while connected. Internal memory ran out. 0.2.3
puts small blocks in external memory while the tunnel runs. Upstream versions and patches did not change.

- [Changes and tests](../reports/0.2.3.md)

## Stage 2, after a security review: 0.2.2 (2026-12-31)

An outside audit of 0.2.0 was checked point by point. 0.2.2 wipes the auth key from the card and from memory, cancels when the
user leaves the connection screen, and limits the wait for MicroLink to stop. Upstream versions did not change.

- [Changes, and the verdict on each point](../reports/0.2.2-changes.md)
- [Tests](../reports/0.2.2-tests.md): compiled, simulated, not tested. **Tested on the device,** by the owner after delivery: see 0.2.3.
- [Comparison with the original](../reports/0.2.2-comparison.md)

## Stage 2, corrected: 0.2.1 (2026-12-31)

Replaced by 0.2.2.

Testing CrossPoint Sync through the tunnel found two defects in 0.2.0:

1. Connections through a relay never worked, because the relay's TLS buffers did not fit in internal memory. Every
   connection also took about 15 seconds longer. TLS now uses external memory.
2. The reader said "Connected" before any device could be reached, so the first request could fail. It now waits
   until the online devices answer, for up to 8 seconds.

The relay region changed from 9 (Dallas) to 11 (Sao Paulo), and the wait before sleep from 15 to 30 seconds. Both defects
have host tests. `firmware.bin` has 5,630,768 bytes (85.8% of the program space).

**Compiled for the X4 Pro:** the release build, with every check in `scripts/verify.sh`. Bootloader and partition table are
identical to the original.

**Tested in the emulator, release build:** with Tailscale off, the same screenshots as the original firmware; missing key;
invalid key; installation from the SD card over the original firmware, and the return to the original the same way.

**Tested in the emulator, test build** with Headscale, a relay and a real CrossPoint Sync server, reached only through the
tunnel:

- "Authenticate" in CrossPoint's sync settings.
- "Sync Progress" sends the reader's position, and applies a newer position from another device (chapter 5).
- "Sync On Sleep" sends the position.
- Sending, receiving and sync on sleep also with no direct path, through the relay alone.
- Connection, disconnection, a refused key (English and Portuguese), and HTTP and HTTPS catalogs with a book download.
- Five connections in a row: external memory returns exactly to its initial level. Internal memory has 97,032 bytes free
  once closed network connections expire, 96,644 before. About 30,000 bytes are free while connected; the lowest value
  seen was 19,216 bytes.

**Tested on the device:** nothing.

**Not tested:**

- Tailscale's own servers and relays, which the build machine's network blocks.
- A device whose relay is in another region. MicroLink's code shows that the reader cannot reach it through the relay.
- KOReader's own sync server, file transfer through the tunnel, Bluetooth together with the tunnel, battery use, long
  sessions.
- `scripts/fetch.sh` without `--github-libs`.

## Stage 2: on/off setting and first connections, 0.2.0 (2026-12-30)

Replaced by 0.2.1, which corrects two defects. Do not install 0.2.0.

| | Original CrossPoint 2.1.0 | With Tailscale | Difference |
| --- | --- | --- | --- |
| `firmware.bin` | 5,360,752 bytes | 5,627,216 bytes | +266,464 bytes |
| Program space (6,553,600 bytes) | 81.7% | 85.8% | 931,706 bytes left |
| Free internal memory, home screen | 171,312 bytes | 162,936 bytes | -8,376 bytes |

**Compiled for the X4 Pro:** the release build, with every check in `scripts/verify.sh`. Bootloader and partition table are
identical to the original. Our code has no warnings; MicroLink has the one known from stage 1.

**Tested in the emulator, release build:**

- Tailscale off: home, settings and a local catalog give the same screenshots as the original firmware.
- Installation from the SD card over the original firmware, and the return to the original the same way.
- Missing key and invalid key: the message appears and the feature can continue without Tailscale.

**Tested in the emulator, test build with a private Headscale server** (same code; only the control server's address and
key differ):

- First connection with a one-time key, the IP address on screen, disconnection, and a new connection without a key.
- The key file is erased after the first connection.
- A refused key shows its message.
- OPDS catalogs over HTTP and HTTPS open through the tunnel, and a 1 MB book downloads.
- Five connections in a row: memory returns to its initial level (97,688 bytes free, 97,212 before) once closed network
  connections expire. While connected, about 30,000 bytes of internal memory are free; the lowest value seen was
  16,656 bytes. The worker task uses about 2 KB of its 6 KB stack.

**Tested on a computer:** state machine, key parsing, adapter and controller with a simulated MicroLink, with memory
and thread error detection.

**Tested on the device:** nothing.

**Not tested:**

- Tailscale's own servers, which the build machine's network blocks.
- Connections through a relay. The test network has none, so only direct connections were covered.
- The connection on the way to sleep (patch 03), which needs a configured sync account.
- File transfer, sync and other features through the tunnel, apart from catalogs.
- Bluetooth page turners together with an active tunnel, battery use, and long sessions.
- `scripts/fetch.sh` without `--github-libs`.

## Stage 1: feasibility (2026-12-30)

| | Original CrossPoint 2.1.0 | With MicroLink and the adapter | Difference |
| --- | --- | --- | --- |
| `firmware.bin` | 5,360,752 bytes | 5,616,416 bytes | +255,664 bytes |
| Program space (6,553,600 bytes) | 81.7% | 85.6% | 942,506 bytes left |
| Static internal RAM | 113,628 bytes | 121,460 bytes | +7,832 bytes |
| Free heap on the home screen (emulator) | 171,576 bytes | 163,488 bytes | -8,088 bytes |

**Compiled for the X4 Pro:** both columns above. The bootloader and partition table are identical in both builds.
Our code has no warnings. MicroLink has one, in `x25519.c`; MicroLink documents it as a false positive.

**Tested in the emulator:** both builds start without a crash or restart and draw the home screen, and the
selection moves with a key. The two screenshots taken of each build are identical between the builds.

**Tested on a computer:** the adapter's state mapping, 100 start and stop cycles, and failures, with a simulated
MicroLink and memory error detection.

**Tested on the device:** nothing.

**Not tested:**

- Any Tailscale connection. MicroLink is in the firmware, but nothing calls it yet, so its own code did not run.
- Memory, battery and stability with the tunnel active.
- `scripts/fetch.sh` without `--github-libs`, because the build machine blocked the PlatformIO registry. The
  seven libraries concerned came from their official GitHub repositories at the same versions.

This build has no use on a reader and must not be installed.
