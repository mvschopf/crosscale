# Publishing a version

Readers with CrosScale 0.5.0 or newer look for updates in the releases of <https://github.com/mvschopf/crosscale>. Whatever is
published there as the latest release is offered to every reader, so publish a version only after trying it on a real one.

## Before the first release

- The repository must be public. A reader has no GitHub account, so it sees a private one as empty.
- Turn on two-factor authentication on the GitHub account. Whoever controls the account can publish a firmware.

## Each release

1. Send the source of that version to the repository first. The first line of the newest changelog entry serves as the commit's title,
   and the rest as its text. The license of the firmware (GPLv3) asks for the complete source.
2. On the repository's page, open **Releases**, then **Draft a new release**.
3. In the tag field, type only the version, such as `0.5.0`, and choose to create that tag. Use the same text as the title.
   A "v" in front, as in `v0.6.0`, works too: a program that publishes releases may add it.
4. Paste the newest entry of [CHANGELOG.md](../CHANGELOG.md) as the description, without its heading.
5. Attach the `.bin` as it was delivered, **without renaming it**. Wait until the upload ends.
6. Leave "Set as a pre-release" off and "Set as the latest release" on. Then publish.

## Names

| Part | Format | Example |
| --- | --- | --- |
| Tag | Three numbers, higher than the installed version, with or without a "v" in front | `0.5.0` |
| File | `crosscale-<version>-<model>.bin` | `crosscale-0.5.0-x4pro.bin` |

One release can hold a file for each reader model. Each reader takes only the file with its own model name, and also stops if the
firmware inside was built for another model. `<model>` is CrossPoint's own board name (`FirmwareBoardTag.cpp`); one file named
`x3-x4` serves both of those models. Only the X4 Pro is built and tested today.

## Mistakes and what the reader shows

| Situation | Reader |
| --- | --- |
| No release yet, or a private repository | "No version has been published yet." |
| The file is missing or has another name | "The latest release has no file for this reader." |
| Another kind of tag, such as `release-1` | The same: the names do not match |
| The same version or an older one | "No update available" |

Do not replace the file of a published version. Correct it, raise the number and publish again: readers that already installed the
first one would not notice a replacement. To stop offering a bad version, delete its release; the one before it becomes the latest.
