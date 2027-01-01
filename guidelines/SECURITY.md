# Security

## Keys and private data

- Never put keys, passwords, Wi-Fi names or tailnet details in code, firmware, logs, packages or GitHub.
  Examples use invented values.
- Never ask the owner to paste a key into a chat.
- Prefer a one-time key (not reusable) with a short expiry, and tailnet access rules that let the reader
  reach only the devices and ports it needs.
- Never write the key to a log. Error messages name the problem, not the value.
- The reader reads the key from `tailscale-key.txt` on the SD card. After the first successful connection it overwrites the
  file with spaces and deletes it. Until then, anyone who has the card can read it. The card's controller may keep old
  copies out of reach of ordinary programs, which is one more reason to use a one-time key.
- In memory, every copy of the key is overwritten: ours as soon as the device is registered, or when the connection ends,
  and MicroLink's as soon as the request is sent (`patches/microlink-01-wipe-temporary-secrets.patch`).
- MicroLink keeps the device's own private keys in flash, without encryption. If the reader is lost, remove it in the
  Tailscale admin console. [docs/RISKS.md](../docs/RISKS.md) says why the flash is not encrypted.
- Never enable flash encryption, NVS encryption or secure boot. They burn the chip's fuses, which cannot be undone.
- MicroLink's build-time options for a key and Wi-Fi credentials must never be used: they would end up in
  the firmware file. `scripts/verify.sh` rejects anything that looks like an auth key.

- Signing in with the QR code needs no key at all. Whoever opens the address on the screen can add the reader to an account of
  their own, so do not show it to others. It is never written to the log, and is forgotten when the connection ends.
- With Tailscale on, sync and catalog requests to a server in the tailnet leave only through the tunnel (sync since 0.7.0, catalogs
  since 0.8.0, decision 24 in [ARCHITECTURE.md](ARCHITECTURE.md)). They can include a password, or a hash that is enough to sign in.
- The reader's own web page (File Transfer and Calibre) has no password, so it never runs beside the tunnel (since 0.8.1, decision 28).
  Every new screen that serves the network must go through `CrossPointWebServer::begin()` or call `endTunnel()` itself.
- `settings.json` and `tailscale-key.txt` cannot be read or written through that page or by a plugin, also with Tailscale off. Do not
  make this depend on the Tailscale setting: a plugin installed while it is off would wait for it to be turned on.
- A plugin can still use the tunnel while sync or a catalog has it open. Keep plugins off unless they are needed.
- The guard for sync and catalogs does not cover plugins, nor anything while Tailscale is off. Use passwords for these servers that are not used anywhere else.

## When the registration expires

Tailscale ends a device's registration after some months, 180 days unless changed. The owner can turn this off for the reader: "Disable
key expiry" in its menu in the admin console. In exchange, a lost reader keeps its access until it is removed there.

## Limit what the reader can reach

By default, a device in the tailnet may reach every other one. A tag and a rule limit the reader to one server and port,
so that a stolen key gives little. In the tailnet policy file, with an invented address and port:

```json
{
  "tagOwners": { "tag:reader": ["autogroup:admin"] },
  "grants": [
    { "src": ["tag:reader"], "dst": ["100.64.0.10"], "ip": ["tcp:3000"] }
  ]
}
```

Create the reader's auth key with the tag `tag:reader`. After a sign-in with the QR code, give the reader this tag in the admin console
instead; until then it can reach whatever its owner can. This has effect only if no other rule covers the reader: the default
rule, which allows everything from `*` to `*`, must first be replaced by rules for the owner's other devices. Tailscale's
[grants reference](https://tailscale.com/docs/reference/syntax/grants) explains the format. These rules were not
tried here with Tailscale's own servers.

## Checks that stay on

- Certificate and server name verification of update downloads (`module/updates/VerifiedFetch.cpp`)
- Relay certificate verification (`CONFIG_ML_DERP_VERIFY_CERT`)
- The question to `ServerGuard` before each sync and catalog request (`patches/crosspoint-08-sync-needs-tunnel.patch` and
  `patches/crosspoint-09-catalogs-need-tunnel.patch`)
- Enforcement of the tailnet access rules (`CONFIG_ML_PACKET_FILTER_ENFORCE`)
- The control server's built-in public key. The connection uses port 80, but is encrypted and
  authenticated with that key (Tailscale's Noise protocol).

Never turn off a security check to make something work. MicroLink's web configuration page, its remote update
feature, subnet router and exit node stay out of the build.

## Updates

A reader installs what the latest release of the project's GitHub repository offers, after the user confirms. The connection is
verified, but the file has no signature of its own: whoever controls the GitHub account controls the updates. Keep two-factor
authentication on. [docs/PUBLISHING.md](../docs/PUBLISHING.md) has the steps for a release.

## Device safety

- Do not change the bootloader, the partition table or the recovery mechanism. If a change seems necessary,
  stop and explain the risks to the owner first.
- Never install the `x4pro-tailscale-test` build: it trusts a test server and an invented certificate authority.
- Every `.bin` is only for the X4 Pro and comes with instructions to install it and to return to the
  last version that worked.
- The boot guard may only switch between the two application areas, and only to a firmware that it has checked.
- A `.bin` that failed a check, or was not checked, is never presented as ready to install.
