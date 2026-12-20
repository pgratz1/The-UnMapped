#!/usr/bin/env python3
"""Write game/assets/CREDITS.txt from every manifest.toml under game/assets/ (spec V3D-09 6.3, 6.4).

Python 3.11 or newer, standard library only. The text is the same, byte for byte, as
credits_text() in gdext/src/terrain/credits.cpp; the unit test U115 (spec U112) compares the
committed file with it.

    python3 -B gdext/tools/vegetation_prep/make_credits.py            # write game/assets/CREDITS.txt
    python3 -B gdext/tools/vegetation_prep/make_credits.py --check    # exit 1 when the file differs
    python3 -B gdext/tools/vegetation_prep/make_credits.py --root DIR --out FILE
"""

import argparse
import pathlib
import sys
import tomllib

HEADER = "Credits for the assets under game/assets/. Generated from the manifests by make_credits.py; do not edit."
BY = ("CC-BY-3.0", "CC-BY-4.0", "CC-BY-SA-3.0", "CC-BY-SA-4.0")
KEYS = ("name", "licence", "source", "title", "author", "attribution", "changes", "set", "statement_date", "licence_confirmed")


def credit_assets(text):
    data = tomllib.loads(text)
    out = []
    for row in data.get("asset", []):
        if not isinstance(row, dict):
            raise ValueError("asset is not a table")
        out.append({k: (row.get(k) if isinstance(row.get(k), str) else "") for k in KEYS})
    return out


def key(s):
    # Byte order of the UTF-8 text, as std::string compares.
    return s.encode("utf-8")


def section(title, body):
    return "\n" + title + "\n" + "-" * len(title.encode("utf-8")) + "\n" + body


def credits_text(assets):
    by = {}
    cc0 = {}
    for a in assets:
        lic = a["licence"]
        if lic in BY:
            e = by.setdefault((a["title"], a["author"], a["changes"]), {"names": set(), "first": None})
            e["names"].add(a["name"])
            if e["first"] is None or key(a["name"]) < key(e["first"]["name"]):
                e["first"] = a
        elif lic == "CC0-1.0":
            cc0.setdefault((a["source"], a["author"], a["licence_confirmed"]), set()).add(a["set"] or a["name"])

    def join(names):
        return ", ".join(sorted(names, key=key))

    out = HEADER + "\n"
    if by:
        entries = []
        for k in sorted(by, key=lambda t: (key(t[0]), key(t[1]), key(t[2]))):
            e = by[k]
            entries.append(e["first"]["attribution"] + " Modified: " + e["first"]["changes"] + "\n"
                           + "  Used as: " + join(e["names"]) + "\n")
        out += section("Attribution required", "\n".join(entries))
    if cc0:
        body = ""
        for k in sorted(cc0, key=lambda t: (key(t[0]), key(t[1]), key(t[2]))):
            src, author, confirmed = k
            body += src + (" by " + author if author and author not in src else "") + ": " + join(cc0[k])
            body += " (confirmed CC0 by the author on " + confirmed + ")\n" if confirmed else "\n"
        out += section("CC0 1.0 (no attribution required; listed with thanks)", body)
    return out


def credits_for_tree(root):
    manifests = sorted((p.relative_to(root).as_posix(), p) for p in root.rglob("manifest.toml") if p.is_file())
    assets = []
    for rel, path in sorted(manifests, key=lambda t: key(t[0])):
        try:
            assets += credit_assets(path.read_text(encoding="utf-8"))
        except (ValueError, tomllib.TOMLDecodeError) as e:
            raise SystemExit(f"{rel}: {e}")
    return credits_text(assets)


def main():
    here = pathlib.Path(__file__).resolve().parent
    default_root = here.parents[2] / "game" / "assets"
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--root", type=pathlib.Path, default=default_root, help="the assets folder (default game/assets/)")
    ap.add_argument("--out", type=pathlib.Path, default=None, help="the credits file (default <root>/CREDITS.txt)")
    ap.add_argument("--check", action="store_true", help="compare instead of writing; exit 1 when different")
    args = ap.parse_args()
    out = args.out if args.out is not None else args.root / "CREDITS.txt"
    text = credits_for_tree(args.root).encode("utf-8")
    if args.check:
        same = out.is_file() and out.read_bytes() == text
        print(f"{out}: {'up to date' if same else 'differs from the manifests'}")
        return 0 if same else 1
    out.write_bytes(text)
    print(f"{out}: {len(text)} bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
