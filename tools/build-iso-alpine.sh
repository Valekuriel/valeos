#!/bin/sh
# Runs as root inside alpine:3.22 on the CI runner (Docker).
# Assembles the live/installed root filesystem and a hybrid BIOS+UEFI ISO.
set -eu
export PATH=/usr/sbin:/usr/bin:/sbin:/bin
cd /build
VERSION=$(cat VERSION | tr -d '\n')
OUT=/build/out
mkdir -p "$OUT"
echo "== ValeOS ISO build $VERSION =="
apk update >/dev/null
apk add --no-cache bash coreutils util-linux parted e2fsprogs e2fsprogs-extra dosfstools grub grub-efi grub-bios efibootmgr os-prober ntfs-3g jq squashfs-tools xorriso mtools busybox-static linux-lts linux-firmware ca-certificates wpa_supplicant iw curl tar gzip xz zstd findutils grep sed gawk file kmod openssl >/dev/null
echo "== packages installed =="
# Generate module dependency indexes for the kernel we ship (depmod from kmod).
for d in /lib/modules/*; do
  [ -d "$d" ] || continue
  kv=$(basename "$d")
  depmod -a "$kv" && echo "depmod ok: $kv ($(ls "$d"/modules.dep* 2>/dev/null | wc -l) index files)"
done
mkdir -p /usr/lib/valeos /usr/sbin /usr/bin /etc/valeos /etc/modprobe.d /usr/share/valeos/store /var/lib/valeos/backups /var/lib/valeos/store /usr/share/valeos/boot
cp /build/assets/valeosd /usr/sbin/valeosd
cp /build/assets/valeosctl /usr/bin/valeosctl
cp /build/assets/valeos-shell /usr/bin/valeos-shell
cp /build/assets/valeos-passwd /usr/bin/valeos-passwd
cp /build/assets/valeos-boot /usr/bin/valeos-boot
cp /build/scripts/valeos-*.sh /usr/lib/valeos/
mkdir -p /usr/lib/valeos/keys
for k in /build/keys/*.pub.pem; do
  [ -f "$k" ] || continue
  cp "$k" /usr/lib/valeos/keys/
done
chmod 0644 /usr/lib/valeos/keys/*.pub.pem
rm -f /sbin/init
cp /build/scripts/root-init /sbin/init
chmod 0755 /usr/sbin/valeosd /usr/bin/valeosctl /usr/bin/valeos-shell /usr/bin/valeos-passwd /usr/bin/valeos-boot /usr/lib/valeos/*.sh /sbin/init
cat > /etc/valeos/os-release <<EOF
NAME="ValeOS"
VERSION="$VERSION"
ID=valeos
PRETTY_NAME="ValeOS $VERSION"
EOF
cp /etc/valeos/os-release /etc/os-release
echo "$VERSION" > /etc/valeos/version
# Live ISO default login password: "valeos" (documented). The installer
# replaces this hash on the installed system with the password typed there.
printf 'valeos' | /build/assets/valeos-passwd hash 5a1f6c2b9d4e7a30 > /etc/valeos/login.conf
chmod 0600 /etc/valeos/login.conf
cat > /usr/share/valeos/store/README <<'EOF'
Local ValeOS store (0.1.0-beta.18).
store.idx lists the test programs; *.vapp packages are signed like update
packages (manifest, icon.ppm, files/usr/share/valeos/apps/<id>/...).
The store area is in Settings > Store. A different source can be set in
/etc/valeos/store.conf (source=<directory or URL>); remote sources need the
privacy switch "App-Store". Flatpak/Flathub is not part of this round.
EOF
cat > /etc/valeos/store.conf <<'EOF'
# ValeOS store source: local directory, file://, http:// or https://
source=/usr/share/valeos/store
EOF
# The network helper (scripts/valeos-network.sh) is copied above with all
# valeos-*.sh scripts and made executable with them.
# 0.5.2: sample home folder for the Files app (documents, project subfolder,
# a binary file and three small images: PPM, BMP and PNG are generated here).
mkdir -p /home/valeos/Dokumente/Projekte /home/valeos/Bilder /home/valeos/Downloads
cat > /home/valeos/Dokumente/Willkommen.txt <<'EOF'
Willkommen bei ValeOS!

Dies ist eine Beispiel-Textdatei. Sie liegt im Ordner Dokumente und lässt
sich in der Dateien-App mit einem Doppelklick öffnen.

Die Dateien-App kann:
  - Ordner und Dateien anzeigen, sortieren und durchsuchen
  - Textdateien und Bilder (PPM, BMP, PNG) ansehen
  - Ordner anlegen, Einträge umbenennen, kopieren und löschen
  - Gelöschtes im Papierkorb sammeln

Viel Spaß beim Ausprobieren.
EOF
cat > /home/valeos/Dokumente/Notizen.txt <<'EOF'
Einkauf: Brot, Käse, Äpfel
Termin: Freitag 10 Uhr
Idee: Dateien-App um Drag and Drop erweitern
EOF
cat > /home/valeos/Dokumente/Projekte/Rezept.txt <<'EOF'
Ofengemüse
Kartoffeln, Möhren, Zwiebeln und Paprika klein schneiden,
mit Öl und Salz mischen und 25 Minuten bei 200 Grad backen.
EOF
printf '\000\001\002\377\376\375ValeOS-Bin\000\020\021\022\023\024\025\026\027' > /home/valeos/Dokumente/Daten.bin
cat > /home/valeos/Downloads/README.txt <<'EOF'
Hier landen neue Downloads.
EOF
# 0.1.0-beta.8: long text file for the text viewer (about 13 KiB, more than
# the 8 KiB preview limit). It sits in the home folder, not in Dokumente or
# Downloads, so the fixed row indexes of the other checks stay the same.
awk 'BEGIN{for(i=1;i<=220;i++) printf "Zeile %03d: ValeOS Langtext zum Scrollen und Lesen langer Dateien.\n", i}' > /home/valeos/Langtext.txt
# Sample images: every byte stays below 128 so busybox awk (UTF-8 aware) writes
# exactly one byte per %c; larger values would be encoded as two bytes.
awk 'BEGIN{printf "P6\n64 40\n255\n"; for(y=0;y<40;y++) for(x=0;x<64;x++) printf "%c%c%c", 40+x, 30+y*2, 50+x }' > /home/valeos/Bilder/Verlauf.ppm
# BMP header as octal escapes (busybox awk drops or widens NUL bytes in %c);
# pixels via awk with values below 128. 24x14, 24 bpp, bottom-up.
printf '\102\115\046\004\000\000\000\000\000\000\066\000\000\000\050\000\000\000\030\000\000\000\016\000\000\000\001\000\030\000\000\000\000\000\360\003\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000' > /home/valeos/Bilder/Muster.bmp
awk 'BEGIN{w=24;h=14; for(y=h-1;y>=0;y--) for(x=0;x<w;x++) printf "%c%c%c", 110-x*3, 60+y*4, 40+x*3 }' >> /home/valeos/Bilder/Muster.bmp
# PNG sample: 24x14 blocks, 8-bit RGB, stored as octal escapes (same reason
# as the BMP header); 97 bytes, generated on the host.
printf '\211\120\116\107\015\012\032\012\000\000\000\015\111\110\104\122\000\000\000\030\000\000\000\016\010\002\000\000\000\272\232\113' > /home/valeos/Bilder/Muster.png
printf '\051\000\000\000\050\111\104\101\124\170\332\143\070\121\241\201\206\154\002\026\240\041\142\324\060\214\032\104\330\040\362\264' >> /home/valeos/Bilder/Muster.png
printf '\141\252\031\065\210\010\203\106\023\044\101\065\000\122\055\261\060\014\034\267\023\000\000\000\000\111\105\116\104\256\102\140' >> /home/valeos/Bilder/Muster.png
printf '\202' >> /home/valeos/Bilder/Muster.png
echo "home samples: $(ls -l /home/valeos/Dokumente /home/valeos/Bilder | wc -l) entries"
KERNEL=$(find /boot -maxdepth 2 -type f -name 'vmlinuz*' | head -1)
[ -n "$KERNEL" ] || { echo "no kernel image found"; exit 1; }
cp "$KERNEL" "$OUT/vmlinuz-lts"
echo "kernel: $KERNEL ($(du -h "$KERNEL" | cut -f1))"
ls -d /lib/modules/* | head -5
# The local store ships signed test packages in /usr/share/valeos/store, so
# build them before the root filesystem is packed. The same key is reused for
# the update packages further down (the container gets it from the CI secret).
if [ -n "${VALEOS_PKG_SIGNING_KEY:-}" ] && [ ! -r "$VALEOS_PKG_SIGNING_KEY" ]; then
  printf '%s\n' "$VALEOS_PKG_SIGNING_KEY" > /tmp/valeos-pkg-signing.key
  chmod 0600 /tmp/valeos-pkg-signing.key
  VALEOS_PKG_SIGNING_KEY=/tmp/valeos-pkg-signing.key
  export VALEOS_PKG_SIGNING_KEY
fi
if [ -n "${VALEOS_PKG_SIGNING_KEY:-}" ]; then
  echo "== building local store packages =="
  bash /build/tools/build-store-packages.sh /usr/share/valeos/store "$VALEOS_PKG_SIGNING_KEY" "$VERSION"
  rm -rf "$OUT/store" && cp -a /usr/share/valeos/store "$OUT/store"
else
  echo "VALEOS_PKG_SIGNING_KEY missing: local store packages not built" >&2
  exit 1
fi
echo "== creating rootfs.tar =="
tar -C / -cpf "$OUT/rootfs.tar" --exclude='./build' --exclude='./proc' --exclude='./sys' --exclude='./dev' --exclude='./run' --exclude='./tmp' --exclude='./mnt' --exclude='./media' --exclude='./iso' --exclude='./boot' --exclude='./var/cache/apk' --exclude='./root' --exclude='./out' --exclude='./assets' --exclude='./src' --exclude='./scripts' --exclude='./tests' --exclude='./tools' --exclude='./docs' --exclude='./.github' --exclude='./.git' .
echo "rootfs.tar: $(du -h "$OUT/rootfs.tar" | cut -f1)"
echo "== creating squashfs =="
rm -rf /tmp/rootfs-src && mkdir -p /tmp/rootfs-src
tar -xpf "$OUT/rootfs.tar" -C /tmp/rootfs-src
mksquashfs /tmp/rootfs-src "$OUT/rootfs.squashfs" -comp gzip -noappend -no-progress >/dev/null
echo "rootfs.squashfs: $(du -h "$OUT/rootfs.squashfs" | cut -f1)"
echo "== creating initramfs =="
rm -rf /tmp/initrd && mkdir -p /tmp/initrd/bin /tmp/initrd/lib /tmp/initrd/proc /tmp/initrd/sys /tmp/initrd/dev /tmp/initrd/run /tmp/initrd/iso /tmp/initrd/root
if [ -x /bin/busybox.static ]; then
  cp /bin/busybox.static /tmp/initrd/bin/busybox
else
  echo "busybox.static missing, using dynamic busybox + musl"
  cp /bin/busybox /tmp/initrd/bin/busybox
  cp /lib/ld-musl-x86_64.so.1 /tmp/initrd/lib/ 2>/dev/null || true
  cp /lib/libc.musl-x86_64.so.1 /tmp/initrd/lib/ 2>/dev/null || true
fi
cp -a /lib/modules /tmp/initrd/lib/
cp /build/scripts/initramfs-init /tmp/initrd/init
cp /build/assets/valeos-boot /tmp/initrd/bin/valeos-boot
chmod 0755 /tmp/initrd/init /tmp/initrd/bin/busybox /tmp/initrd/bin/valeos-boot
( cd /tmp/initrd && find . -print0 | cpio --null -o -H newc 2>/dev/null | gzip -1 > "$OUT/initramfs.img" )
echo "initramfs.img: $(du -h "$OUT/initramfs.img" | cut -f1), modules: $(du -sh /lib/modules | cut -f1)"
echo "== creating update packages =="
bash /build/tools/build-update-packages.sh "$OUT/packages" / "$OUT" "$VERSION"
rm -f /tmp/valeos-pkg-signing.key
ls -lh "$OUT"/packages/*.vpkg "$OUT"/packages/*.vpkg.sha256 "$OUT"/packages/*.vpkg.sig
rm -rf /tmp/isoroot && mkdir -p /tmp/isoroot/boot/grub /tmp/isoroot/valeos
cp "$OUT/vmlinuz-lts" "$OUT/initramfs.img" "$OUT/rootfs.squashfs" "$OUT/rootfs.tar" /tmp/isoroot/valeos/
cat > /tmp/isoroot/boot/grub/grub.cfg <<EOF
set timeout=5
set default=0
insmod all_video
set gfxpayload=keep
menuentry "ValeOS $VERSION starten" {
  linux /valeos/vmlinuz-lts quiet loglevel=3 vt.global_cursor_default=0 console=ttyS0,115200 fbcon=nodefer initcall_blacklist=simpledrm_platform_driver_init
  initrd /valeos/initramfs.img
}
menuentry "ValeOS $VERSION - Sichere Grafik (nomodeset)" {
  linux /valeos/vmlinuz-lts nomodeset quiet loglevel=3 vt.global_cursor_default=0 console=ttyS0,115200 fbcon=nodefer initcall_blacklist=simpledrm_platform_driver_init
  initrd /valeos/initramfs.img
}
menuentry "Von Festplatte starten" {
  exit
}
EOF
echo "== grub-mkrescue =="
grub-mkrescue -o "$OUT/valeos-$VERSION-amd64.iso" /tmp/isoroot > /tmp/grub-mkrescue.log 2>&1 || { cat /tmp/grub-mkrescue.log; exit 1; }
( cd "$OUT" && sha256sum "valeos-$VERSION-amd64.iso" > "valeos-$VERSION-amd64.iso.sha256" )
echo "== done =="
ls -lh "$OUT"/*.iso "$OUT"/v*.sha256
