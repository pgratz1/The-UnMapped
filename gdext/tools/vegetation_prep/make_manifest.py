"""Copy prepared assets into game/assets/vegetation/ and write its manifest.toml (version 2, spec V3D-09 6.1;
the field rules are the lead's interface of 2026-11-29).

  python3 -I make_manifest.py <assets.json> <prep root> <dest: game/assets/vegetation>

assets.json (from asset_list.py) lists per asset: name, slot or cover, variant and weight (slot assets),
materials, group, cells, kind, source, page, licence, fetched, the CC BY fields (title, author,
author_url, attribution, changes, modified, licence_source), for WOODLAND set and textures (a WOODLAND asset is
CC0-1.0 with the author and the date of his confirmation),
source_files and texture_sources. An asset with `keep` is V3D-08's: its files stay in <dest>/<name>/
and its height, triangle counts and colours are read from the manifest already there. Any other asset
is copied from <prep root>/<name>/ (prep.json gives files, triangle counts, size and colours). A
directory of <dest> that names no asset is removed. Plain Python 3.11+ (tomllib), no bpy. Run by hand;
never by the build.
"""
import hashlib, json, os, shutil, struct, sys, tomllib

STATEMENT = ("Completely open permissions here, folks! Feel free to use any of the tree/shrub models in any project "
             "you like. Those models are: Spruces, Small spruces, Pine shrubs, Small pines, Aspen, Juniper, Snowberry")
ROLES = ["model", "bark_colour", "bark_normal_gl", "bark_rough", "leaf_colour", "leaf_opacity", "leaf_normal_gl",
         "impostor_colour", "impostor_opacity", "rock_colour", "rock_normal_gl", "rock_rough"]
LICENCES = [("CC0-1.0", "LICENSE-CC0-1.0.txt"), ("CC-BY-4.0", "LICENSE-CC-BY-4.0.txt")]
CCBY_FIELDS = ["title", "author", "author_url", "attribution", "changes"]
WOODLAND_SOURCE = "WOODLAND - Flora Overhaul (Nexus 48926)"
WOODLAND_CONFIRMATION = ("The author's written answer to Paul of 2026-12-17: \"Permissions are open. I need to specify the "
                         "license type on the mod page, but it's CC0/public domain. Of course, attribution is always welcome.\"")


def image_size(b):
    if b[:8] == b"\x89PNG\r\n\x1a\n":
        return struct.unpack(">II", b[16:24])
    i = 2
    while i < len(b):
        if b[i] != 0xFF:
            i += 1
            continue
        m = b[i + 1]
        if m in (0xC0, 0xC1, 0xC2):
            h, w = struct.unpack(">HH", b[i + 5:i + 9])
            return w, h
        ln = struct.unpack(">H", b[i + 2:i + 4])[0]
        i += 2 + ln
    raise ValueError("no image size")


def q(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def main():
    assets = json.load(open(sys.argv[1]))
    prep_root, dest = sys.argv[2], sys.argv[3]
    old = {}
    if os.path.exists(os.path.join(dest, "manifest.toml")):
        with open(os.path.join(dest, "manifest.toml"), "rb") as f:
            old = {a["name"]: a for a in tomllib.load(f).get("asset", [])}
    names = {a["name"] for a in assets}
    for d in sorted(os.listdir(dest)):
        if os.path.isdir(os.path.join(dest, d)) and d not in names:
            shutil.rmtree(os.path.join(dest, d))
    out = ["# Vegetation and rock models: provenance and budget (spec V3D-08 7.2, V3D-09 6.1). Written by",
           "# gdext/tools/vegetation_prep/make_manifest.py; the bytes and SHA-256 of every file are the record.",
           "version = 2", "budget_bytes = 160000000"]
    for lid, fn in LICENCES:
        b = open(os.path.join(dest, fn), "rb").read()
        out += ["[[licence]]", "id = " + q(lid), "file = " + q(fn), "sha256 = " + q(hashlib.sha256(b).hexdigest())]
    total, largest = 0, (0, "")
    slot_weights = {}
    for a in sorted(assets, key=lambda x: x["name"]):
        name = a["name"]
        d = os.path.join(dest, name)
        if a.get("keep"):
            o = old[name]
            height, tris, crown, barkc = o["height_m"], o["tris"], o["crown_rgb"], o["bark_rgb"]
            prep_version = o["prep_version"]
            files = [(f["role"], f["file"]) for f in o["file"]]
            src = d
        else:
            src = os.path.join(prep_root, name)
            info = json.load(open(os.path.join(src, "prep.json")))
            if os.path.isdir(d):
                shutil.rmtree(d)
            os.makedirs(d)
            files = [("model", name + ".glb")] + [(role, fn) for role, fn, _w, _h in info["files"]]
            ext = info["extent"]
            height = max(ext) if "cover" in a else info["height"]
            tris = info["tris"][:2] if "cover" in a else info["tris"]
            crown, barkc, prep_version = info["crown_rgb"], info["bark_rgb"], 2
            for k in ("lod1_shade", "card_shade"):  # V3D-16 part 9: the measured shades, per mille (shades.py --stamp)
                if k in info:
                    a[k] = info[k]
        out += ["", "[[asset]]", "name = " + q(name)]
        if "slot" in a:
            out += ["slot = %d" % a["slot"], "variant = " + q(a["variant"]), "weight = %d" % a["weight"]]
            slot_weights[a["slot"]] = slot_weights.get(a["slot"], 0) + a["weight"]
            for k in ("materials", "group"):
                if k in a:
                    out.append(k + " = " + q(a[k]))
            if "tint" in a:  # V3D-09: a dead derivative's bark tint (linear, per channel)
                out.append("tint = [%.3f, %.3f, %.3f]" % tuple(a["tint"]))
            if "ground_line_cm" in a:  # V3D-13 4.10.5: the model's ground line, cm above its lowest bark point
                out.append("ground_line_cm = %d" % a["ground_line_cm"])
            for k in ("lod1_shade", "card_shade"):
                if a.get(k, 1000) != 1000:
                    out.append("%s = %d" % (k, a[k]))
        else:
            out.append("cover = " + q(a["cover"]))
            if "cells" in a:
                out.append("cells = %d" % a["cells"])
        out += ["kind = " + q(a["kind"]), "source = " + q(a["source"]), "page = " + q(a["page"]),
                "licence = " + q(a["licence"]), "fetched = " + q(a["fetched"]), "height_m = %.4f" % height,
                "tris = [" + ", ".join(str(t) for t in tris) + "]", "prep_version = %d" % prep_version,
                "crown_rgb = [%.5f, %.5f, %.5f]" % tuple(crown), "bark_rgb = [%.5f, %.5f, %.5f]" % tuple(barkc)]
        if a["source"] == WOODLAND_SOURCE:
            out += ["set = " + q(a["set"]), "statement = " + q(STATEMENT), 'statement_date = "2026-11-28"',
                    'statement_note = "The author\'s statement on the Nexus permissions panel, not a formal licence. '
                    'Paul keeps a dated screenshot. It covers the models only: no texture of the mod is used (Paul, '
                    '2026-11-29). Foliage atlases are rendered from CC0 Poly Haven trees to the cards\' UVs, bark is CC0 '
                    '(texture_source rows)."',
                    "textures = " + q(a["textures"]),
                    # The author's confirmation (Paul, 2026-12-17): CC0, credited to him.
                    'author = "Outobugi"', 'licence_confirmed = "2026-12-17"', "licence_source = " + q(WOODLAND_CONFIRMATION)]
        if a["licence"].startswith("CC-BY"):
            for k in CCBY_FIELDS:
                out.append(k + " = " + q(a[k]))
            assert a["modified"] is True
            out += ["modified = true", "licence_source = " + q(a["licence_source"])]
            lic_rows = [s for s in a["source_files"] if s["url"].endswith("!license.txt")]
            assert lic_rows and all(r["sha256"] in a["licence_source"] for r in lic_rows), name
        out.append("ai_generated = false")
        for s in a.get("source_files", []):
            out += ["[[asset.source_file]]", "url = " + q(s["url"]), "bytes = %d" % s["bytes"], "sha256 = " + q(s["sha256"])]
        for ts in a.get("texture_sources", []):
            out += ["[[asset.texture_source]]", "role = " + q(ts["role"]), "asset = " + q(ts["asset"]),
                    "page = " + q(ts["page"]), 'licence = "CC0-1.0"']
        for role, fn in files:
            assert role in ROLES, role
            b = open(os.path.join(src, fn), "rb").read()
            if len(b) > 50 * 1024 * 1024:
                sys.exit(fn + " is over 50 MiB")
            if src != d:
                shutil.copyfile(os.path.join(src, fn), os.path.join(d, fn))
            total += len(b)
            largest = max(largest, (len(b), fn))
            out += ["[[asset.file]]", "role = " + q(role), "file = " + q(fn), "bytes = %d" % len(b),
                    "sha256 = " + q(hashlib.sha256(b).hexdigest())]
            if role != "model":
                w, h = image_size(b)
                out += ["width = %d" % w, "height = %d" % h]
    for slot, w in sorted(slot_weights.items()):
        assert w == 1000, "slot %d weights sum to %d" % (slot, w)
    subs = sys.argv[1].replace(".json", ".subs.json")
    for s in json.load(open(subs)) if os.path.exists(subs) else []:
        out += ["", "[[substitution]]", "slot = " + q(s["slot"]), "planned = " + q(s["planned"]), "used = " + q(s["used"]),
                "reason = " + q(s["reason"])]
    open(os.path.join(dest, "manifest.toml"), "w", newline="\n").write("\n".join(out) + "\n")
    print("TOTAL", total, "bytes", len(assets), "assets; largest", largest)


main()
