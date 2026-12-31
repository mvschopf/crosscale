# Development rules

These rules apply to anyone, person or AI, who changes this project.

## Language

Everything written in the project is in English. Conversations with the owner avoid technical terms,
because the owner is not a programmer.

## Before changing code

1. Start from the latest version: the last `.zip` delivered, a newer one from the owner, or the GitHub repository
   if the owner names one. Without it, ask for it. Never rebuild the code from memory.
2. Read [README.md](../README.md) and the four documents in this directory.
3. Before touching CrossPoint, read its `AGENTS.md`, `SCOPE.md` and the rules in `.agents/rules/` for that area.
   Its `SCOPE.md` currently closes new network connectors, so this work is a separate build and is not
   proposed upstream.

## While working

- Work in small stages. Start the next one only when the current one is validated.
- Do not add features, or change CrossPoint's behavior or appearance, without a request from the owner.
- Handle every error, with a clear message on the screen.
- Say who creates and who releases each resource. Repeated connecting and disconnecting must not leak memory.
- Give every corrected error a test when possible, and add it to `scripts/test_fixes.sh`, which shows that the test fails
  without the correction.
- Our code compiles without warnings.
- When a file moves, update every link and directory tree that mentions it.

## Validation

`scripts/verify.sh` is the single check command: line limit, formatting, static analysis, secrets, changelog, originals
changed only by `patches/`, host tests and the X4 Pro build. Then `scripts/emulate.sh` starts the result in the emulator. As
features appear, extend the emulator run to the settings, connecting, disconnecting and failures.

## Updating CrossPoint or MicroLink

Only when the owner asks. Read the upstream changes, reapply the patches one at a time, understand each
conflict, and repeat the whole validation. Never force a patch or mix an update with new features. Record the
versions in [VERSIONS.md](VERSIONS.md) and `versions.env`, and keep the last version that worked.

## Reporting and delivery

- Every version has an entry in [CHANGELOG.md](../CHANGELOG.md), at the top, in English and in words that a user understands:
  the heading `## <version> - <YYYY-MM-DD>`, an empty line, **one line that sums it up**, and then a short list. Only what
  was delivered goes there. The entry becomes the text of the GitHub release, and its first line can become the title of a commit.
  `scripts/verify.sh` fails without it.
- State separately what was compiled, tested in the emulator, tested by the owner on the device, and not tested.
- Never say that something works if it was not tested. Report failed or skipped checks.
- Deliver the `.zip` with the same directory structure, without `build/`, downloads, keys, logs or temporary files.
- Deliver an installable `.bin` separately, with its version in the name.
- End with a short summary in simple language: what changed, what was tested, what the owner needs to do, and any
  new module or cleanup.
