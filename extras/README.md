# Extras client

The image stays small. This directory holds the plan for the small client that
downloads extra software later. It is not in the image in version 0.1.1.

## Why

Everything not needed on day one stays out of the ISO: extra tools, helper
apps and game helpers. They come from GitHub releases of the ValeOS
repository, so the ISO stays small and fast to download.

## Shape

- One small program, `valeos-extras`, written in Go or Rust so it has no
  runtime dependencies. It goes into the image in a later version, in
  `/usr/lib/valeos/valeos-extras`.
- A manifest in this repository defines each extra: name, description, asset
  file name and sha256. The client reads the manifest from GitHub, shows the
  list, downloads the chosen asset to `/var/lib/valeos/extras/<name>/` and
  checks the sha256 before it runs anything.
- Extras are static binaries or AppImages with their own desktop file. The
  client does not add an extra package manager to the image and does not run
  apt.
- No listening socket. The client is a command line program, started by the
  user.

## Manifest draft

```json
{
  "schema": 1,
  "extras": [
    {
      "name": "example-tool",
      "version": "1.0.0",
      "description": "What it does in one line.",
      "url": "https://github.com/Valekuriel/valeos/releases/download/extras-v1.0.0/example-tool-linux-amd64",
      "sha256": "0000000000000000000000000000000000000000000000000000000000000000",
      "size": 12345678
    }
  ]
}
```

## Rules

- The client needs network access and nothing else.
- Every download is checked against the sha256 in the manifest.
- Extra software keeps its own licence, recorded in the manifest.
