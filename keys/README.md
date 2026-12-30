# ValeOS-Paketschluessel

Update-Pakete (`.vpkg`) werden mit Ed25519 signiert. Die Signatur liegt als
Nachbarasset `<name>.vpkg.sig` (64 Byte Rohsignatur ueber die exakten
Archivbytes) beim Release. Der Updater laedt sie zusammen mit dem Paket,
prueft sie vor dem Entpacken und lehnt Pakete mit fehlender oder ungueltiger
Signatur ab, bevor eine Datei geaendert wird.

## Oeffentlicher Schluessel

- Datei: `keys/valeos-pkg-signing.pub.pem`
- Im System: `/usr/lib/valeos/keys/valeos-pkg-signing.pub.pem` (im ISO-Rootfs
  und im Systempaket; der Pfad laesst sich fuer Tests ueber
  `VALEOS_PKG_PUBKEY` ueberschreiben)
- Fingerabdruck (SHA-256 ueber den DER-Public-Key):
  `02ebea783a03903a5211a7a00041cbc6ff768d7621d5527c7151ed2c583bd7c0`

Pruefen:

```sh
openssl pkey -pubin -in keys/valeos-pkg-signing.pub.pem -outform DER | sha256sum
openssl pkeyutl -verify -pubin -inkey keys/valeos-pkg-signing.pub.pem \
  -rawin -in valeos-<version>-security.vpkg \
  -sigfile valeos-<version>-security.vpkg.sig
```

## Privater Schluessel

Der private Schluessel ist **nicht** im Repository und nicht im ISO. Er liegt
nur als GitHub-Actions-Secret `VALEOS_PKG_SIGNING_KEY` im Repository
`Valekuriel/valeos` (PEM-Inhalt oder Pfad) und wird im Build als
`VALEOS_PKG_SIGNING_KEY` an `tools/build-update-packages.sh` bzw. den
Alpine-Container uebergeben. Der Build bricht ab, wenn kein lesbarer
Schluessel gesetzt ist.

Fuer lokale Tests werden Wegwerfschluessel erzeugt (`tests/test_pkg_sig.sh`,
`tests/test_update_packages.sh`, `tests/test_mouse_host.sh`); der oeffentliche
Testschluessel wird nur ueber `VALEOS_PKG_PUBKEY` verwendet.

## Rotation

1. Neues Ed25519-Schluesselpaar erzeugen und den oeffentlichen Schluessel
   unter einem neuen Namen in `keys/` ablegen.
2. Neuen oeffentlichen Schluessel in ISO und Systempaket aufnehmen und die
   Verifikation auf eine Liste erlaubter Schluessel umstellen (oder den alten
   Schluessel nach einer Uebergangsrunde entfernen).
3. Neues GitHub-Secret `VALEOS_PKG_SIGNING_KEY` setzen, Release bauen und die
   `.vpkg.sig`-Dateien mit dem neuen Schluessel pruefen.
4. Alten oeffentlichen Schluessel erst entfernen, wenn kein unterstuetztes
   System mehr auf ihn angewiesen ist.
