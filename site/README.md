# ValeOS website

Static HTML and CSS. No framework, no build step, no JavaScript except
`assets/valeos.js`, which fills in the version, the download block and the
changelog from the release feed.

## Files

| Path | What it is |
| --- | --- |
| `index.html` | home |
| `downloads.html` | version, file name, size, sha256 and the download link |
| `features.html` | what is in the image |
| `install.html` | VirtualBox first, then a real machine |
| `changelog.html` | release notes from the feed |
| `about.html` | what ValeOS is and what it is not |
| `assets/valeos.css` | the only stylesheet |
| `assets/valeos.js` | the only script |
| `data/feed.json` | the release feed, generated; the single source of version and releases |

Every page agrees on the version because every page reads `data/feed.json`.
Do not type a version into a page.

## Publish it

The folder is the website. Copy it to any static host:

1. Run `release/make-feed.py --site site/data/feed.json` at the repository root,
   so `data/feed.json` matches the newest release. A release workflow does this
   too; do it again before a manual publish.
2. Upload the contents of `site/` so that `index.html` is at the web root.
   Any static host works: a directory on a web server, GitHub Pages, Cloudflare
   Pages, Netlify. No server side code is needed.
3. Open the site over HTTP or HTTPS and check the version strip, the download
   block and the changelog.

The pages read `data/feed.json` with `fetch`, so they need a web server, not a
`file://` page:

```sh
python3 -m http.server 8000 --directory site
```

Then open <http://127.0.0.1:8000/>.

If the feed cannot be read, the downloads page and the changelog page say so
and the rest of the page still works.

## Design rules

- Flat and angular: 1px lines, no rounded cards, no gradients, no shadows.
- Warm dark grey background, amber `#d9a441` as the only accent.
- Dense text, small labels in upper case, hashes in a monospace font.
- Every link and button goes somewhere. Hover and focus states are visible.
- One column below 820 px; the layout has no horizontal scroll at 400 px.

## Links

The repository is private for now. The download link and the repository links
ask for a GitHub account with access until the owner makes it public.
