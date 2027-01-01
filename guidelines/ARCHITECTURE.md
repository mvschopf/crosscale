# Architecture of CrosScale

## Modules

| Module | Files | Responsibility |
| --- | --- | --- |
| Screens | `module/tailscale_ui` | Show state and IP, offer on/off, connect, disconnect, the QR code to sign in, the relay region and the connection test. Know only the controller, the settings and `ServerCheck`. |
| Connection controller | `TailscaleConnection`, `ConnectionMachine` | The controller owns the worker task and the adapter. The state machine holds every rule and has no hardware code. |
| Settings and key | `TailscaleSettings`, `RelayRegion`, `AuthKey` | Saved flags and relay region, the list of regions, reading, checking and erasing the key file. Know nothing about networks. |
| Boot guard | `module/boot_guard` | Returns to the previous firmware after three crashes while starting. Knows nothing about Tailscale. |
| Updates | `module/updates` | `Release` knows the names and the order of versions. `VerifiedFetch` downloads over HTTPS and checks the server. CrossPoint's own update function does the rest. |
| Way to the server | `ServerGuard`, `ServerPlaces`, `ServerCheck`, `ServerAddress`, `TunnelRoute` | `ServerGuard` decides if a request to a sync server or a catalog may leave. `ServerPlaces` remembers which servers are in the tailnet. `ServerCheck` tries a connection for "Test connection". The others read URLs and ask lwIP whether the tunnel is in use. |
| Branding | `module/branding` | The logo and the name. `scripts/make_logo.py` generates `Logo.h` from `crosscale-icon.svg`. No behavior. |
| MicroLink adapter | `MicrolinkAdapter`, `PeerProbe`, `LinkState` | Starts, watches and stops MicroLink. `PeerProbe` tells when the peers can be reached. |
| Names | `NameResolver`, `NameRoutes`, `DnsMessage` | Look up names at the tailnet's DNS servers. Get the list of servers from the adapter. With it, the only code that includes `microlink.h`. |

All but the screens, the boot guard, the updates and the branding are in `module/tailscale_link/src` and run in host tests.

Dependencies go one way: screen → controller → settings and adapter → MicroLink. The screen never
uses MicroLink directly.

## Rules

- No C/C++ file of ours exceeds 500 lines. Split by responsibility.
- The connection is one state value (`ConnectionState`), never a set of booleans.
- No global variables, with two exceptions: `connection()`, because the tunnel must outlive the screen that starts it, and the list of
  name servers in `NameResolver.cpp`, because lwIP calls its extension point without any context.
- No magic numbers, duplicated code or circular dependencies.
- No abstraction without a real use.
- Our code stays in `module/`. Never copy CrossPoint or MicroLink code into it.
- Change the originals only where integration requires it, with one small documented patch per purpose.
- The interface is never blocked by network work.
- With Tailscale off, the reader behaves like the original CrossPoint. Protected files are the one exception (decision 28).

## Connection states

```
         WaitingForSignIn
                ^
                v
Off -> Connecting -> Connected <-> Reconnecting
          |              |             |
          +---- error or disconnect ---+--> Stopping --> Off, or Failed after an error
```

`WaitingForSignIn` exists only if the caller can show the address (decision 27). Otherwise the attempt ends with `KeyMissing` or
`RegistrationExpired`.

A lost link is not an error: MicroLink retries. A missing, invalid or refused key ends the attempt. So does the user leaving
the connection screen, or its time limit: the error is then `Cancelled`, which is not shown as a failure.

If MicroLink does not stop, the state is `Failed` with the error `StopFailed`. This is final: a new connection is refused
until the reader restarts, because a second MicroLink beside a stuck one is not safe.

## When the tunnel runs

CrossPoint restarts the reader when a network screen closes, so a tunnel cannot stay up between screens. Tailscale is
therefore a saved on/off setting:

1. A CrossPoint feature opens the Wi-Fi screen, which joins a network.
2. If Tailscale is on, our connection screen opens and waits up to 30 seconds, or 10 minutes while it shows the QR code to sign in.
   File Transfer and Calibre (decision 28) and "Check for Updates" do not open it. The user can skip it. A failure
   shows its reason and the feature continues without Tailscale, except requests to the tailnet (decision 24). Leaving the screen without a connection cancels the attempt.
3. The feature runs. When it closes, CrossPoint's own restart ends Wi-Fi and the tunnel.

On the way to sleep the wait is at most 30 seconds and no screen opens. It usually takes a few seconds; the limit covers
MicroLink's 15 second wait for its relay plus the peer probe's 8 seconds. No tunnel runs while reading, which saves battery.

## Ownership

`TailscaleConnection` creates one worker task for each connection. The worker creates the adapter, polls it five times a
second, stops it and ends. Screens only read `status()`, a copy that is safe between tasks.

`MicrolinkAdapter` owns the MicroLink handle and its copies of the key and device name. `stop()` releases all of
them, and the probe. If a MicroLink task does not finish in time, `stop()` returns false and frees nothing. It can block for
30 seconds, so only the worker calls it, at most twice. After that the worker calls `abandon()`: it wipes the key and leaves
the handle to MicroLink, which keeps the memory of a task that still runs. This loses memory until the restart, but nothing
uses memory that was freed.

The key has one owner at a time: the worker reads it, hands it to the adapter and wipes its own copy. `forgetKey()` wipes the
adapter's copy as soon as the device is registered.

Settings are in the internal storage namespace `tailscale`: the flags `enabled` and `registered`, and the number of the relay
`region`. Without a saved region, or with an unknown one, the default counts: 11 (Sao Paulo), `DEFAULT_RELAY_REGION`.

## Boot guard

`verifyRollbackLater()`, a hook that the Arduino core offers, runs it before `setup()`. `CrashCounter` holds the rule and
`AppImage` checks the other firmware; neither has hardware code beyond reading flash, and both run in host tests. `BootGuard`
connects them to the chip, and switches with CrossPoint's own `ota_boot::switchTo()`, as an SD card update does. The count is in
memory that survives a restart but not a power cut, so a user who switches off starts from zero.

## How the build works

`scripts/fetch.sh` downloads the originals at the versions in `versions.env` and applies `patches/`. CrossPoint loads an
optional `platformio.local.ini`, which we use to add the `x4pro-tailscale` environment. It extends
CrossPoint's X4 Pro release environment. `scripts/build.sh` copies `module/tailscale_ui` to CrossPoint's
`src/tailscale`, `module/boot_guard` to `src/boot_guard` `module/updates` to `src/updates` and `module/branding` to `src/branding`, because they use CrossPoint's internal headers; edit only the files in `module/`.
It also writes `CrosscaleVersion.h` there from `PROJECT_VERSION` in `versions.env`.
MicroLink normally gets its options
from ESP-IDF's menuconfig, which this prebuilt core does not offer;
`integration/microlink/microlink_config.h` sets them instead.

## Decisions

1. **MicroLink is compiled as a PlatformIO library.** CrossPoint's X4 Pro build uses the prebuilt
   Arduino core because USB Drive needs it. Rebuilding the core for MicroLink would put that at risk.
2. **MicroLink's update rollback is off.** The core enables bootloader rollback. With MicroLink's option
   on, an updated reader would restart into its old firmware whenever Tailscale failed to connect within 5 minutes.
3. **At most 16 peers are cached in flash.** The partition that stores settings is 20 KB in total, is shared
   with Wi-Fi and Bluetooth, and must not be resized.
4. **The adapter copies the key and the name.** MicroLink's documentation says that the configuration is
   copied, but `microlink_init()` copies only the pointers.
5. **The key file is overwritten and erased after the first successful connection.** From then on the device's own keys are enough. The
   file stays if the `registered` flag cannot be saved, so the next connection still works.
6. **Our connection has its own state machine.** MicroLink's states describe its protocol, not what the user needs
   to know, and it has no state for "stopping".
7. **The test firmware is a separate build** (`x4pro-tailscale-test`). It differs only in the address and public key of
   the control server, the address and certificate authority for updates, and in 24 KB of internal memory that `tests/firmware/ReservedMemory.cpp` takes at start. `scripts/verify.sh` checks that the release build does not contain the test address.
8. **"Connected" means that the peers answer.** MicroLink reports a connection before it has a session with any peer, and
   a request sent in that gap fails at once. `PeerProbe` sends one small datagram to each online peer, which also makes
   MicroLink start the session, and the adapter reports Connected when all of them went out. After 8 seconds it stops
   waiting, because a peer listed as online may be asleep.
9. **TLS memory comes from external RAM once Tailscale starts.** The prebuilt core gives mbedTLS internal memory only, and
   the relay's two 16 KB buffers no longer fit there. The adapter selects ESP-IDF's own alternative at run time. With
   Tailscale off nothing changes.
10. **The checksum of the MicroLink settings is a compiler flag.** The build tool does not notice changes in files added
    with `-include`, so a changed setting could otherwise be missing from the firmware.
11. **Leaving the connection screen cancels.** Before 0.2.2 the attempt went on unseen, and used memory that the feature needed.
12. **Waiting for MicroLink to stop has a limit.** Before 0.2.2 it could last forever. Two waits of 30 seconds cover every slow
    case seen, and the reader restarts when the network screen closes anyway.
13. **One MicroLink patch wipes secrets.** The copies are on its heap and stack, out of our module's reach.
14. **Three of MicroLink's four task stacks are in external memory** (since 0.3.0; before, all were internal). They were its
    largest use of internal memory. With them there, a real reader had less than the 40,000 bytes that CrossPoint asks for before a
    download, and refused every book. CrossPoint's limit protects against crashes in the middle of a transfer, so it stays as it is.
    - A task that writes to flash needs an internal stack. `ml_wg_mgr` saves peers, so it keeps one. `ml_coord` would write only with
      MicroLink's update rollback, which is off (decision 2). This was checked by following every direct call from the four tasks
      in the compiled firmware: only `ml_wg_mgr` reaches a flash write.
    - MicroLink's tasks delete themselves. ESP-IDF 5.5 frees such a stack with a short helper task, and restarts the reader if it
      cannot create it. It needs about 2 KB, and more than ten times that is free. `many_cycles` shows that nothing is lost.
15. **The boot guard counts crashes, not starts.** A count of starts could mistake a user who presses Reset several times for a
    broken firmware.
16. **The boot guard checks the other firmware itself.** CrossPoint found that ESP-IDF's own check refuses good firmware on some
    readers. The bootloader checks again at the start.
17. **The core's early confirmation of an update stays as it is.** Delaying it would use the bootloader's own rollback, which
    the reader's bootloader may not have, and which would undo an update after a single Reset.
18. **While the tunnel runs, `malloc()` prefers external memory for blocks over 128 bytes.** The core's limit is 4,096 bytes, so the
    texts of a page of 50 books stayed in the internal memory that the tunnel needs. The adapter changes the limit with ESP-IDF's
    `heap_caps_malloc_extmem_enable()` when it starts MicroLink and restores it after a stop. No CrossPoint code changes, and
    explicit requests for internal memory are not affected. With Tailscale off nothing changes.
19. **The user chooses the relay region, from a list in the firmware.** A choice disconnects an active tunnel, because MicroLink reads
    the region only when it starts. `microlink-02` adds the field to MicroLink's configuration. The automatic choice of the nearest
    region was left out: what counts is the region of the server, not of the reader.
20. **The test build has less internal memory than the emulator offers.** A download passed in the emulator with 44.5 KB free, and
    failed on a reader, whose radio needs more. The emulator alone could not show this kind of defect.
21. **Names go to the tailnet's own DNS servers through lwIP's extension point** `lwip_hook_netconn_external_resolve()`, which the
    prebuilt core leaves empty. lwIP itself can only ask the same servers for every name. The rules follow Tailscale's:
    - The longest matching domain wins, then the server for every name. The settings can change while connected.
    - A name of a domain with its own server is never asked elsewhere, because that would reveal it.
    - If the server for every name does not answer, the Wi-Fi's server is asked. Tailscale would fail instead, but then
      CrossPoint's internet functions would stop with it.
    - Names under `tailscale.com` never use the tunnel, because MicroLink needs them to bring it back. Written addresses, which lwIP
      also passes on, are left alone.
22. **"Check for Updates" looks for CrosScale, not CrossPoint** (since 0.5.0). An official update would remove Tailscale. The address of
    the releases is in `integration/platformio.local.ini`. CrossPoint's names per model stay, so one release can serve several models.
    - CrossPoint's downloads accept any certificate, so whoever controls the Wi-Fi could answer in GitHub's place with a false firmware.
      `VerifiedFetch` uses ESP-IDF's HTTPS client and its list of public authorities, which the firmware already had for the relay.
      CrossPoint's own TLS library was not an option: it is built without the P-384 and SHA-384 functions that some of GitHub's
      certificates need. The dates of certificates are not checked, because the prebuilt core leaves that out.
    - The update does not start the tunnel. GitHub needs none, and an update must work even if Tailscale does not.
    - TLS uses external memory, as in decision 9. With internal memory only, 15 KB were left in the emulator instead of 56.
    - The other application area is erased while the download arrives, not before. If GitHub cannot be reached, nothing is lost.
    - After an update, the area that the boot guard returns to holds the CrosScale version that made the update, not the official firmware.
23. **CrosScale shows its own version, but still presents itself to other software as CrossPoint 2.1.0** (since 0.6.0). The start screen,
    Settings, About, the crash report and the web page show the CrosScale version. The `version` field of `/api/status`, the User-Agent of
    requests and the version given to plugins stay CrossPoint's, because servers, apps and plugins use them to decide what the reader
    can do. The field `crosscaleVersion` in `/api/status` is new. About and the web page name both versions, and credit CrossPoint.
24. **Sync and catalogs wait for the tunnel** (sync since 0.7.0, catalogs since 0.8.0). With Tailscale on, a request that can carry a
    password goes to a server of the tailnet only through the tunnel. `ServerGuard` is asked before each request, because the tunnel
    can end in between.
    - The question goes to lwIP's routing and not to the connection state: when the last session with a peer ends, lwIP uses the Wi-Fi
      although the state may still be `Connected`.
    - An address in `100.64.0.0/10` belongs to the tailnet. For a name, only the tailnet's own DNS server can tell, and it cannot be
      asked without the tunnel. The reader therefore remembers where the last servers were. A name that it has never seen with the
      tunnel up waits too. A server outside the tailnet is not held back once it was reached with the tunnel up.
    - The guard is in the catalog's own code and not in CrossPoint's general download function: fonts and plugins use that one too, and
      a name that the reader does not know yet would stop them. The exception is a download that connects again by itself after a
      failure. There the general function stops only if the server is known to be in the tailnet and the tunnel has ended.
    - A redirect to another server is followed as before. It carries no password.
    - Plugins are not covered: CrossPoint contacts their servers as before.
25. **An expired registration has its own state** (since 0.7.0). Tailscale then answers a registration with `NodeKeyExpired` and otherwise
    like a success, which MicroLink did not notice. A new auth key is accepted only with a new device key, so the reader makes one, but
    only when it knows that the old one expired: a one-time key that was already used needs the same device key to work again. The machine
    key stays, so the reader keeps its entry and its address. Without a new key the reader first tries the old one, because the owner may have
    renewed the registration in the admin console. Since 0.8.0 it then asks the owner to sign in.
26. **"Test connection" opens a connection and sends nothing.** It uses the sync server, or the first catalog if sync is not set up. It
    does not check the path or the password; "Authenticate" does.
27. **Signing in with a QR code** (since 0.8.0). A reader without a registration and without a key file asks Tailscale for the address
    where its owner can sign in. MicroLink already did this part, and CrossPoint already draws QR codes, so there is no new patch.
    - The connect screen shows it, so it appears wherever CrossPoint uses the network, and not only in the settings. On the way to
      sleep and in "Test connection" there is no such screen, and the attempt ends as before.
    - MicroLink keeps its login state for a moment after the owner has signed in, but already without the address. An expired
      registration looks the same. `MicrolinkAdapter` tells them apart by whether there was an address before.
    - The key file remains, for tailnets with tagged keys and for readers that are set up without a phone.
28. **The reader's web page never runs beside the tunnel** (since 0.8.1). CrossPoint's page has no password, and with plugins on it
    sends requests to any address for whoever asks. Until 0.8.0 the Wi-Fi screen connected Tailscale before it too.
    - File Transfer and Calibre now decline the tunnel in the Wi-Fi screen. `CrossPointWebServer::begin()` also ends one that is still
      there, and does not start if it cannot: after a failed time sync for a borrowed book, CrossPoint does not restart.
    - Plugins being off was no protection, because the page accepted a new `settings.json`. CrossPoint leaves that file open on purpose
      and has a test for it; patch 11 changes both. The key file is closed too, as it now stays on the card while the page is open.
    - Both files stay closed with Tailscale off too, on purpose. Otherwise somebody on the same Wi-Fi could turn plugins on and install
      one while Tailscale is off, and wait for it to be turned on. What is lost is reading, copying or replacing `settings.json` in the
      browser; the SD card in a computer still works.
    - The page can no longer be opened from the tailnet. Nobody had asked for that, and it was never tested.

## Limits

- MicroLink connects to one relay region only, and also uses it to negotiate direct paths. Away from the
  home network, the reader may therefore reach only devices whose own relay is in the same region. `tailscale netcheck`
  on the device to be reached shows it as "Nearest DERP". The user chooses it in the "Relay region" row.
- The list of regions is part of the firmware (`RelayRegion.h`). A region that Tailscale adds later is missing until an update.
- MagicDNS names (`*.ts.net`) do not work: only a DNS server named in the tailnet's settings is asked, over IPv4 and UDP.
- An active tunnel uses about 30 KB of internal memory. The [reports](../reports/0.3.0.md) have the measurements.
