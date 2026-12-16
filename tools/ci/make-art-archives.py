#!/usr/bin/env python3
"""Make the art archives pinned in tools/ci/art-archives.pin.

    tools/ci/make-art-archives.py [--assets DIR] [--out DIR] [--no-pin]

For each pin line <set> the archive unmapped-art-<set>-v<version>.zip holds
every file under <assets>/<set>/ that lies in a sub-folder (the textures and
models), as <set>/<path>, plus the member SHA512SUMS (sha512 of every other
member). Files directly in the set folder (manifest.toml, licence texts,
.gdignore) stay in git, which is where the build reads them. Copies of the
manifest, the licence texts and CREDITS.txt go into the archive's NOTICES/
folder, so that an archive handed out by its own link carries the credits
its licences (CC BY) ask for; nothing reads those copies.

Reproducible: members sorted by name, stored (no compression, so no
dependence on the zlib version), fixed time 1980-01-01, mode 0644, no
owners. The same files give the same bytes and digest.

Writes the archives to --out (default ~/.cache/the-unmapped/out/art-archives)
and, unless --no-pin, rewrites size and digest in the pin file. Uploads
nothing. Refuses an output folder inside the source tree.
"""
import argparse
import hashlib
import os
import sys
import zipfile

SRC = os.path.realpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
PIN = os.path.join(SRC, "tools", "ci", "art-archives.pin")


def sha512(path):
    h = hashlib.sha512()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def add(z, name, data):
    zi = zipfile.ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
    zi.compress_type = zipfile.ZIP_STORED
    zi.external_attr = (0o100644 << 16)
    zi.create_system = 3
    z.writestr(zi, data)


def build(assets, setname, version, out):
    root = os.path.join(assets, setname)
    files = []
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames.sort()
        for fn in filenames:
            full = os.path.join(dirpath, fn)
            rel = os.path.relpath(full, root).replace(os.sep, "/")
            if "/" in rel:
                files.append(rel)
    files.sort()
    if not files:
        sys.exit("make-art-archives: no art under %s" % root)
    members = [("NOTICES/CREDITS.txt", os.path.join(assets, "CREDITS.txt"))]
    for fn in sorted(os.listdir(root)):
        if fn == "manifest.toml" or fn.startswith("LICENSE"):
            members.append(("NOTICES/" + fn, os.path.join(root, fn)))
    members += [(setname + "/" + r, os.path.join(root, r)) for r in files]
    sums = "".join("%s  %s\n" % (sha512(full), name) for name, full in members)
    path = os.path.join(out, "unmapped-art-%s-v%s.zip" % (setname, version))
    tmp = path + ".partial"
    with zipfile.ZipFile(tmp, "w") as z:
        add(z, "SHA512SUMS", sums.encode())
        for name, full in members:
            with open(full, "rb") as f:
                add(z, name, f.read())
    os.replace(tmp, path)
    return path


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--assets", default=os.path.join(SRC, "game", "assets"))
    ap.add_argument("--out", default=os.path.expanduser("~/.cache/the-unmapped/out/art-archives"))
    ap.add_argument("--no-pin", action="store_true")
    a = ap.parse_args()
    out = os.path.realpath(a.out)
    if out == SRC or out.startswith(SRC + os.sep):
        sys.exit("make-art-archives: refusing to write inside the source tree: %s" % out)
    os.makedirs(out, exist_ok=True)
    lines = open(PIN).read().split("\n")
    for i, line in enumerate(lines):
        f = line.split()
        if not f or f[0].startswith("#"):
            continue
        path = build(a.assets, f[0], f[1], out)
        f[2], f[3] = str(os.path.getsize(path)), sha512(path)
        print("%s  %s bytes  %s" % (os.path.basename(path), f[2], f[3]))
        lines[i] = " ".join(f)
    if not a.no_pin:
        with open(PIN, "w", newline="\n") as fh:
            fh.write("\n".join(lines))


main()
