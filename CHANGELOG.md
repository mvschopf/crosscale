# Changelog

What changed in each version, for the people who use it. The newest is first, and the list starts with 0.6.0.
The [reports](reports/) have the earlier versions, the tests and the technical details.

## 0.8.1 - 2026-12-31

Security fix: File Transfer no longer connects to your Tailscale network. Please update.

- Fixed in all earlier versions: with Tailscale on, opening File Transfer or Calibre also connected the reader to Tailscale. The
  page has no password, so somebody on the same Wi-Fi could turn plugins on and use the reader to reach servers in your
  Tailscale network.
- Until you update, turn Tailscale off before you open File Transfer or Calibre. Keeping plugins off is not enough.
- The settings file and the Tailscale key file can no longer be read or changed over Wi-Fi. This also applies with Tailscale off.
  To copy or replace the settings file, put the SD card in a computer.
- Sending books over the same Wi-Fi works as before. The page can no longer be opened from elsewhere through Tailscale.
- With plugins on, somebody on the same Wi-Fi can still install one while File Transfer is open. Use only Wi-Fi that you trust.

## 0.8.0 - 2026-12-31

Sign in to Tailscale by scanning a QR code, and safer book catalogs.

- New: "Connect now" shows a QR code. Scan it with your phone and approve the reader in your Tailscale account. No key and no
  file on the SD card are needed. The key file still works.
- When the reader's registration in Tailscale has expired, a new QR code brings the same reader back.
- With Tailscale on but not connected, nothing is sent to a book catalog in your Tailscale network, and the screen says why.
  Public catalogs still open, once the reader has opened them with Tailscale connected.

## 0.7.0 - 2026-12-31

Safer sync, a clear message when the reader's registration ends, and a connection test.

- With Tailscale on but not connected, reading progress is no longer sent over the ordinary Wi-Fi. The screen says why.
- When the reader's registration in Tailscale expires, the screen says so and tells what to do. A new key now works afterwards.
- New: Settings > Connectivity > Tailscale > "Test connection" goes the way to your server and shows where it stops.
- The project's page has pictures, a short guide for new users and credits.
- The name is now written CrosScale.

## 0.6.0 - 2026-12-31

CrosScale has its own logo, and shows its own version number.

- The start screen, the default sleep screen and the page that the reader opens in a browser show the CrosScale logo and name.
- The start screen and Settings show the CrosScale version. Settings > System > About also shows the CrossPoint version it is based on.
- This list of changes is now part of the project.
