#!/usr/bin/env python3
"""Build real update packages for the QEMU update test.

The published beta.14 packages carry version 0.1.0-beta.14. A beta.14 system
does not offer its own version, so the test feed uses newer test tags. The
payload comes from the built/published beta.14 packages (kernel, initramfs,
scripts, payload files); only the versioned userland binaries (shell, boot,
daemon) are rebuilt with the test version so the boot slot marker matches.

Usage: tests/prepare_qemu_update_packages.py <outdir> <source-version> <test-version>...
Writes <outdir>/v<test-version>/valeos-<test-version>-<type>.vpkg (+ .sha256).
"""
import hashlib
import os
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TYPES = ["security", "performance", "qol", "driver", "system"]


def build_binaries(version, bdir, srcver):
    os.makedirs(bdir, exist_ok=True)
    # Compile against the userland/lvgl build that the ISO build also used.
    inc = os.path.join(ROOT, "build", "lvgl")
    lib = os.path.join(ROOT, "build", "liblvgl.a")
    fonts = os.path.join(ROOT, "build", "fonts")
    if not os.path.isdir(inc) or not os.path.isfile(lib) or not os.path.isdir(fonts):
        raise SystemExit("build/lvgl, build/liblvgl.a or build/fonts missing; run tools/build-userland.sh first")
    font_srcs = [os.path.join(fonts, f) for f in sorted(os.listdir(fonts))
                 if f.startswith("valeos_font_") and f.endswith(".c")]
    verdef = '-DVALEOS_VERSION="' + version + '"'
    shell_cmd = ["gcc", "-O2", "-Wall", "-Wextra", "-Werror", "-DLV_CONF_INCLUDE_SIMPLE",
                 verdef, "-I" + inc, "-I" + os.path.join(ROOT, "src"),
                 os.path.join(ROOT, "src/ui.c"), os.path.join(ROOT, "src/ui_logic.c"),
                 os.path.join(ROOT, "src/ui_logic_files.c"), os.path.join(ROOT, "src/ui_update.c"),
                 os.path.join(ROOT, "src/ui_boot.c"), os.path.join(ROOT, "src/ui_pkg.c"),
                 os.path.join(ROOT, "src/ui_pkg_sig.c"), os.path.join(ROOT, "src/ui_store.c"),
                 *font_srcs, lib, "-lm", "-static", "-o", os.path.join(bdir, "valeos-shell")]
    subprocess.run(shell_cmd, check=True)
    subprocess.run(["gcc", "-O2", "-Wall", "-Wextra", "-Werror", verdef,
                    os.path.join(ROOT, "src/valeos-boot.c"), os.path.join(ROOT, "src/ui_boot.c"),
                    os.path.join(ROOT, "src/ui_update.c"), os.path.join(ROOT, "src/ui_pkg.c"),
                    "-static", "-o", os.path.join(bdir, "valeos-boot")], check=True)
    subprocess.run(["gcc", "-O2", "-Wall", "-Wextra", "-Werror", verdef,
                    os.path.join(ROOT, "src/valeosd.c"), "-static",
                    "-o", os.path.join(bdir, "valeosd")], check=True)
    _ = srcver


def make_packages(outdir, srcver, testver):
    bdir = os.path.join(outdir, "build-" + testver)
    shutil.rmtree(bdir, ignore_errors=True)
    build_binaries(testver, bdir, srcver)
    out = os.path.join(outdir, "v" + testver)
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)
    for t in TYPES:
        srcpkg = os.path.join(ROOT, "out", "packages", "valeos-%s-%s.vpkg" % (srcver, t))
        if not os.path.isfile(srcpkg):
            raise SystemExit("missing source package: " + srcpkg)
        stage = tempfile.mkdtemp(prefix="vpkg-")
        subprocess.run(["tar", "--zstd", "-xf", srcpkg, "-C", stage], check=True)
        if t == "system":
            for name, rel in (("valeos-shell", "files/usr/bin/valeos-shell"),
                              ("valeos-boot", "files/usr/bin/valeos-boot"),
                              ("valeosd", "files/usr/sbin/valeosd")):
                shutil.copy2(os.path.join(bdir, name), os.path.join(stage, rel))
        count = 0
        total = 0
        for dp, _, fn in os.walk(os.path.join(stage, "files")):
            for f in fn:
                total += os.path.getsize(os.path.join(dp, f))
                count += 1
        vals = {}
        with open(os.path.join(stage, "manifest")) as mf:
            for line in mf:
                if "=" in line:
                    k, v = line.rstrip("\n").split("=", 1)
                    vals[k] = v
        signkey = os.environ.get("VALEOS_PKG_SIGNING_KEY", "")
        tempkey = None
        if signkey and not os.path.isfile(signkey):
            # GitHub secret passes the PEM content, not a path.
            fd, tempkey = tempfile.mkstemp(prefix="valeos-sign-", suffix=".pem")
            with os.fdopen(fd, "w") as kf:
                kf.write(signkey.rstrip("\n") + "\n")
            signkey = tempkey
        if signkey and os.path.isfile(signkey):
            der = subprocess.check_output(["openssl", "pkey", "-in", signkey, "-pubout",
                                           "-outform", "DER"], stderr=subprocess.DEVNULL)
            vals["key_id"] = hashlib.sha256(der).hexdigest()
        vals["version"] = testver
        vals["size"] = str(total)
        vals["files"] = str(count)
        vals["replaces"] = "%s-%s" % (t, srcver)
        order = ["format", "type", "version", "key_id", "size", "requires", "replaces", "restart", "migration", "files"]
        order = [k for k in order if k in vals]
        with open(os.path.join(stage, "manifest"), "w") as mf:
            mf.write("\n".join("%s=%s" % (k, vals[k]) for k in order) + "\n")
        name = "valeos-%s-%s.vpkg" % (testver, t)
        subprocess.run(["tar", "--zstd", "--sort=name", "--mtime=UTC 1970-01-01",
                        "--owner=0", "--group=0", "--numeric-owner", "-cf",
                        os.path.join(out, name), "-C", stage, "manifest", "files"], check=True)
        h = hashlib.sha256()
        with open(os.path.join(out, name), "rb") as f:
            for chunk in iter(lambda: f.read(65536), b""):
                h.update(chunk)
        with open(os.path.join(out, name + ".sha256"), "w") as sf:
            sf.write(h.hexdigest() + "  " + name + "\n")
        if signkey and os.path.isfile(signkey):
            subprocess.run(["openssl", "pkeyutl", "-sign", "-inkey", signkey, "-rawin",
                            "-in", os.path.join(out, name), "-out", os.path.join(out, name + ".sig")], check=True)
        elif signkey or os.environ.get("VALEOS_REQUIRE_PKG_SIG"):
            raise SystemExit("VALEOS_PKG_SIGNING_KEY is not readable: " + signkey)
        if tempkey:
            os.unlink(tempkey)
        shutil.rmtree(stage)
        print("package: %s %s (%d bytes, files=%d)" % (testver, t, os.path.getsize(os.path.join(out, name)), count))


def main():
    if len(sys.argv) < 4:
        raise SystemExit(__doc__)
    outdir, srcver = sys.argv[1], sys.argv[2]
    os.makedirs(outdir, exist_ok=True)
    for v in sys.argv[3:]:
        make_packages(outdir, srcver, v)


if __name__ == "__main__":
    main()
