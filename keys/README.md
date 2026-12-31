# ValeOS-Paketschluessel

Update-Pakete (`.vpkg`) werden mit Ed25519 signiert. Die Signatur liegt als
Nachbarasset `<name>.vpkg.sig` (64 Byte Rohsignatur ueber die exakten
Archivbytes) beim Release. Der Updater laedt sie zusammen mit dem Paket,
prueft sie vor dem Entpacken und lehnt Pakete mit fehlender oder ungueltiger
Signatur ab, bevor eine Datei geaendert wird.

## Oeffentliche Schluessel (Trust-Store)

- Verzeichnis im Repo: `keys/`; alle Dateien `*.pub.pem` sind gueltige
  Paketschluessel.
- Im System: `/usr/lib/valeos/keys/*.pub.pem` (im ISO-Rootfs und im
  Systempaket; der Pfad laesst sich fuer Tests ueber `VALEOS_PKG_PUBKEY`
  auf ein Verzeichnis oder eine einzelne Schluesseldatei setzen)
- Aktueller Schluessel: `keys/valeos-pkg-signing.pub.pem`
- Key-ID = Fingerabdruck (SHA-256 ueber den DER-Public-Key, 64 Hexzeichen):
  `02ebea783a03903a5211a7a00041cbc6ff768d7621d5527c7151ed2c583bd7c0`

Der Updater probiert eine Signatur gegen alle `.pub.pem`-Schluessel im
Verzeichnis. Jedes Paket traegt zusaetzlich `key_id=<Fingerabdruck>` im
Manifest. Nach erfolgreicher Signaturpruefung muss die `key_id` zur
verwendeten Schluesseldatei passen; fehlt sie oder weicht sie ab, wird die
Installation abgelehnt.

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
Schluessel gesetzt ist, und berechnet daraus die `key_id` fuer alle Manifeste.

Fuer lokale Tests werden Wegwerfschluessel erzeugt (`tests/test_pkg_sig.sh`,
`tests/test_update_packages.sh`, `tests/test_mouse_host.sh`); Testschluessel
werden nur ueber `VALEOS_PKG_PUBKEY` bzw. `VALEOS_PKG_KEYS_DIR` verwendet.

## Rotation

Mehrere oeffentliche Schluessel sind parallel gueltig. So laeuft eine
Rotation ohne harte Unterbrechung:

1. Neues Ed25519-Schluesselpaar erzeugen und den oeffentlichen Schluessel
   unter einem neuen Namen, z. B. `keys/valeos-pkg-<keyid>.pub.pem`, in
   `keys/` ablegen. Der alte Schluessel bleibt zunaechst liegen.
2. Neues GitHub-Secret `VALEOS_PKG_SIGNING_KEY` auf den neuen privaten
   Schluessel setzen (bei GitHub Actions Secret `VALEOS_PKG_SIGNING_KEY`).
3. Release bauen. ISO und Systempaket enthalten jetzt beide
   `.pub.pem`-Schluessel; jedes neue Paket traegt die neue `key_id`.
   Systeme mit beiden Schluesseln akzeptieren alte und neue Pakete.
4. Nach einer Uebergangsrunde den alten oeffentlichen Schluessel aus `keys/`
   entfernen. Neue ISOs und Systempakete enthalten ihn dann nicht mehr;
   Pakete, die mit dem alten Schluessel signiert sind, werden abgelehnt.
   Ein bereits installiertes System mit beiden Schluesseln kann das naechste
   Systempaket installieren, das den alten Schluessel mit entfernt.

Der Host-Test `tests/test_pkg_sig.sh` deckt beide Schluessel parallel, die
Key-ID-Bindung, die Ablehnung nach Entfernen des alten Schluessels sowie
manipulierte, fehlende und falsch signierte Pakete ab.
`tests/test_update_packages.sh` prueft, dass alle Schluessel im Systempaket
landen und die `key_id` im Manifest stimmt.
