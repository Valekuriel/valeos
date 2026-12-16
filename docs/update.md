# Updates and the release feed

ValeOS updates by hand: the image carries a checker, not an auto-installer. The
checker reads one JSON file, the release feed, and tells the user if a newer
release exists. The user decides whether to download it.

## One version, one place

`VERSION` in the repository root is the only place the version is typed. These
read it:

| Where | How |
| --- | --- |
| ISO file name | `build/build-iso.sh`, from `VERSION` |
| ISO volume id | `VALEOS_x_y_z`, from `VERSION` |
| `/etc/os-release` | `branding/os-release` is a template, the build fills `@VERSION@` |
| build plan, GRUB menu | from the same value |
| release feed | `release/make-feed.py`, which refuses a tag that is not `v<VERSION>` |
| website | `site/data/feed.json`, written by the same script |

Do not hard-code the version in any other source or config file. The generated
feed files `release/feed.json` and `site/data/feed.json` carry the version in
the repository until `make-feed.py` writes a new feed.

## The feed

The feed is one JSON object. It is written by `release/make-feed.py` from a
GitHub release, and the workflow attaches the file to that release.

```json
{
  "schema": 1,
  "project": "ValeOS",
  "version": "0.0.0",
  "generated": "2026-12-14T18:00:00Z",
  "releases": [
    {
      "version": "0.0.0",
      "tag": "v0.0.0",
      "date": "2026-12-14",
      "url": "https://github.com/Valekuriel/valeos/releases/tag/v0.0.0",
      "notes": "Release notes, plain text. A blank line starts a paragraph.",
      "iso": {
        "name": "valeos-0.0.0-amd64.iso",
        "url": "https://github.com/Valekuriel/valeos/releases/download/v0.0.0/valeos-0.0.0-amd64.iso",
        "size": 2147483648,
        "sha256": "0000000000000000000000000000000000000000000000000000000000000000"
      }
    }
  ]
}
```

| Field | Type | Meaning |
| --- | --- | --- |
| `schema` | number | always `1` for this format |
| `project` | string | project name, `ValeOS` |
| `version` | string | the version in `VERSION`, the version of the code in the repository |
| `generated` | string or null | UTC time the feed was written, `null` before the first release |
| `releases` | array | releases, newest first; an empty array means no release yet |
| `releases[].version` | string | normal semver, `MAJOR.MINOR.PATCH`, an optional `-pre` part allowed |
| `releases[].tag` | string | the Git tag, `v` and the version |
| `releases[].date` | string | release date, `YYYY-MM-DD` |
| `releases[].url` | string | the release page |
| `releases[].notes` | string | release notes as plain text |
| `releases[].iso.name` | string | the ISO file name in the release |
| `releases[].iso.url` | string | https link that downloads the ISO |
| `releases[].iso.size` | number | ISO size in bytes, from the release asset |
| `releases[].iso.sha256` | string | 64 lowercase hex digits, from the attached `.sha256` file |

The feed lists only what the release holds. `make-feed.py` stops if the tag is
not `v<VERSION>`, if the release does not hold exactly one ISO, if the ISO has
no `.iso.sha256` asset, or if the checksum file names another file.

A feed with an empty `releases` array is what the repository holds before the
first release. The website shows "no release yet" for it. The updater reports
it as a feed it cannot read, because there is no release to compare with; the
real feed always lists at least one release.

## How CI produces it

`.github/workflows/release-feed.yml` runs when a release is published (and by
hand, with a tag):

1. Check out the release tag.
2. `gh release view` for the release data and the asset list.
3. `gh release download --pattern '*.iso.sha256'` for the checksum file.
4. `release/make-feed.py` writes `release/feed.json` and the site copy
   `site/data/feed.json`.
5. `gh release upload` copies `release/feed.json` to `release/valeos-feed.json`
   and attaches `release/valeos-feed.json` to the release.

The stable feed URL is therefore:

```
https://github.com/Valekuriel/valeos/releases/latest/download/valeos-feed.json
```

The image uses this URL in `/etc/valeos/update.conf`.

Before the first release, write a feed with the version and no releases:

```sh
release/make-feed.py --no-release
```

## The updater

`/usr/bin/valeos-update` (source: `config/rootfs/usr/bin/valeos-update`) is a
Python 3 program that uses only the standard library.

| Command | What it does |
| --- | --- |
| `valeos-update` or `valeos-update --check` | compare the installed version with the feed |
| `valeos-update --status` | show the installed version, the feed URL, the cache and the last result, with no network access |
| `valeos-update --download DIR` | download the newest ISO into `DIR`, check its sha256, and print the `dd` command |
| `valeos-update --feed URL` | read another feed: `https://`, `file://` or a plain path |

Exit codes:

| Code | Meaning |
| --- | --- |
| `0` | up to date, or no newer release |
| `10` | a newer release is available |
| `20` | the feed cannot be read |
| `1` | a download failed, or its sha256 did not match and the file was deleted |

The program prints one of the three outcomes. It reads the version from
`/etc/os-release` and compares normal semver, so `0.10.0` is newer than
`0.9.0`, and `0.2.0-rc1` is older than `0.2.0`.

It never runs a downloaded file. `--download` saves the file, hashes it while
it writes, and only then renames it into place; a mismatch deletes the file.

### Offline use

Every successful read is copied to `/var/lib/valeos/update/feed.json`. If the
network fails, the updater reports from that cache and says so. With no cache
and no network, it reports that the feed cannot be read.

### The timer

`valeos-update.timer` runs `valeos-update --check` once a day with up to one
hour of delay, and catches up after a shutdown. The build enables it. Its
output goes to the journal:

```sh
systemctl list-timers valeos-update.timer
journalctl -u valeos-update.service
```

A release check that finds a newer release is not an error: the service lists
`10` in `SuccessExitStatus`.

## Point the updater at a test feed

Use a file and a separate state directory, so the real cache is untouched:

```sh
mkdir -p /tmp/valeos-test
valeos-update --feed /tmp/valeos-test/feed.json --check
VALEOS_UPDATE_STATE=/tmp/valeos-test/state valeos-update --feed /tmp/valeos-test/feed.json --status
```

Three environment variables exist for tests and for the build:

| Variable | Use |
| --- | --- |
| `VALEOS_UPDATE_FEED` | the feed URL or path, used when `--feed` is not given |
| `VALEOS_UPDATE_STATE` | the state directory, instead of `/var/lib/valeos/update` |
| `VALEOS_UPDATE_VERSION` | the installed version to compare, instead of `/etc/os-release` |

A feed with the installed version is the "up to date" case. Increase the
version in the feed for the "newer release" case. Break the JSON, remove a
field the schema needs, or point at a missing path for the "cannot be read"
case.

## Website

`site/` reads the same file at `site/data/feed.json`. The downloads page shows
the newest release, the changelog page shows every release in it, and the
version on every page comes from it. Nothing on the website holds a version of
its own. The feed workflow rewrites the site copy; publishing the site is
described in `site/README.md`.
