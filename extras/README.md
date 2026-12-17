# Extras client

ValeOS keeps the ISO small. Tools that are not needed on day one come from
GitHub releases through `valeos-extras`, a small command-line client with no
dependencies beyond the Python 3 stdlib that the image already has.

## What it does

- Reads a JSON manifest (schema 1) that lists the extras: name, version,
  description, URL, file size, sha256 and licence.
- `list` shows the available extras and whether each one is installed or has
  an update.
- `install NAME` downloads the asset to the user's own directory
  `~/.local/share/valeos/extras/<name>/`, writes it as an executable, checks
  the size and the sha256 before keeping it, and creates a desktop launcher
  when the manifest defines one.
- `installed` lists installed extras; `remove NAME` deletes the files and the
  launcher.
- Extras are single files: static binaries or AppImages. The client does not
  unpack archives, does not run apt and does not open a listening socket.

## Commands

```sh
valeos-extras list
valeos-extras info example-tool
valeos-extras install example-tool
valeos-extras installed
valeos-extras remove example-tool
```

The manifest URL comes from `--manifest URL_OR_PATH`, then the environment
variable `VALEOS_EXTRAS_MANIFEST`, then `/etc/valeos/extras.conf`
(`MANIFEST_URL=...`). The default is the manifest bundled in the ISO at
`/usr/share/valeos/extras/valeos-extras.json`, so `valeos-extras list` and
`valeos-extras install` work without a public release and without `--manifest`.
A local manifest file or `file://` URL works too:

```sh
valeos-extras list --manifest ./valeos-extras.json
```

The ISO currently bundles one extra, `valeos-system-info`, a small system
information window. Its file lives in the ISO and its manifest URL uses
`file:///usr/share/valeos/extras/files/valeos-system-info`.

## Manifest format

```json
{
  "schema": 1,
  "extras": [
    {
      "name": "example-tool",
      "version": "1.0.0",
      "description": "What it does in one line.",
      "license": "MIT",
      "url": "https://github.com/Valekuriel/valeos/releases/download/extras-v1.0.0/example-tool-linux-amd64",
      "sha256": "0000000000000000000000000000000000000000000000000000000000000000",
      "size": 12345678,
      "exec": "example-tool",
      "desktop": {
        "name": "Example Tool",
        "exec": "example-tool",
        "icon": "applications-utilities",
        "terminal": false
      }
    }
  ]
}
```

`exec` is optional and defaults to the extra name. `desktop` is optional; when
present it writes `~/.local/share/applications/valeos-extras-<name>.desktop`.
The URL must use http, https or file. A `file://` URL is used for extras that
are bundled in the ISO.

## Files in the image

| Path | What it is |
| --- | --- |
| `/usr/lib/valeos/valeos-extras` | the client (Python 3, standard library only) |
| `/usr/bin/valeos-extras` | symlink in `PATH` |
| `/etc/valeos/extras.conf` | default manifest URL (the bundled manifest) |
| `/usr/share/valeos/extras/valeos-extras.json` | bundled extras manifest |
| `/usr/share/valeos/extras/files/` | files for bundled extras |

## Rules

- Every download is checked against the size and sha256 in the manifest; a
  mismatch removes the partial file and installs nothing.
- No root access is needed. Everything lives in the user's home.
- Extra software keeps its own licence, recorded in the manifest and shown by
  `valeos-extras info`.
