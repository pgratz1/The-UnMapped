"""Copy prepared assets into game/assets/vegetation/ and write its manifest.toml (spec V3D-08 7.2).

  python3 -I make_manifest.py <assets.json> <prep root> <dest: game/assets/vegetation>

assets.json lists, per asset: name, slot or cover, kind, source, page, licence, fetched, and for
WOODLAND set and textures (the statement fields are fixed here), source_files (url, bytes,
sha256) and texture_sources (role, asset, page, licence). The prep output <prep root>/<name>/
gives the files, triangle counts, size and mean colours (prep.json). Plain Python, no bpy.
Run by hand; never by the build.
"""
import hashlib, json, os, shutil, struct, sys

STATEMENT = ("Completely open permissions here, folks! Feel free to use any of the tree/shrub models in any project "
             "you like. Those models are: Spruces, Small spruces, Pine shrubs, Small pines, Aspen, Juniper, Snowberry")
ROLES = ["model", "bark_colour", "bark_normal_gl", "bark_rough", "leaf_colour", "leaf_opacity", "leaf_normal_gl",
         "impostor_colour", "impostor_opacity", "rock_colour", "rock_normal_gl", "rock_rough"]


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
    out = ["# V3D-08 vegetation and rock models: provenance and budget (spec 7.2). Written by",
           "# gdext/tools/vegetation_prep/make_manifest.py; the bytes and SHA-256 of every file are the record.",
           "version = 1", "budget_bytes = 160000000", 'licence_file = "LICENSE-CC0-1.0.txt"']
    lic = open(os.path.join(dest, "LICENSE-CC0-1.0.txt"), "rb").read()
    out.append("licence_sha256 = " + q(hashlib.sha256(lic).hexdigest()))
    total = 0
    for a in sorted(assets, key=lambda x: x["name"]):
        name = a["name"]
        src = os.path.join(prep_root, name)
        info = json.load(open(os.path.join(src, "prep.json")))
        d = os.path.join(dest, name)
        if os.path.isdir(d):
            shutil.rmtree(d)
        os.makedirs(d)
        files = [("model", name + ".glb")]
        for role, fn, _w, _h in info["files"]:
            files.append((role.replace("_gl", "_gl"), fn))
        out += ["", "[[asset]]", "name = " + q(name)]
        if "slot" in a:
            out.append("slot = %d" % a["slot"])
        else:
            out.append("cover = " + q(a["cover"]))
        ext = info["extent"]
        if a["kind"] == "rock":
            height = sum(ext) / 3.0
        elif "cover" in a or a["kind"] == "snag":
            height = max(ext)
        else:
            height = info["height"]
        out += ["kind = " + q(a["kind"]), "source = " + q(a["source"]), "page = " + q(a["page"]),
                "licence = " + q(a["licence"]), "fetched = " + q(a["fetched"]), "height_m = %.4f" % height,
                "tris = [" + ", ".join(str(t) for t in (info["tris"][:2] if "cover" in a else info["tris"])) + "]", "prep_version = 1",
                "crown_rgb = [%.5f, %.5f, %.5f]" % tuple(info["crown_rgb"]),
                "bark_rgb = [%.5f, %.5f, %.5f]" % tuple(info["bark_rgb"])]
        if a["licence"] == "author-statement":
            out += ["set = " + q(a["set"]), "statement = " + q(STATEMENT), 'statement_date = "2026-11-28"',
                    'statement_note = "The author\'s statement on the Nexus permissions panel, not a formal licence. '
                    'Paul keeps a dated screenshot. It covers the models only: no texture of the mod is used (Paul, '
                    '2026-11-29). Foliage atlases are rendered from CC0 Poly Haven trees to the cards\' UVs, bark is CC0 '
                    '(texture_source rows)."',
                    "textures = " + q(a["textures"])]
        for sf in a.get("source_files", []):
            out += ["[[asset.source_file]]", "url = " + q(sf["url"]), "bytes = %d" % sf["bytes"], "sha256 = " + q(sf["sha256"])]
        for ts in a.get("texture_sources", []):
            out += ["[[asset.texture_source]]", "role = " + q(ts["role"]), "asset = " + q(ts["asset"]),
                    "page = " + q(ts["page"]), 'licence = "CC0-1.0"']
        for role, fn in files:
            assert role in ROLES, role
            b = open(os.path.join(src, fn), "rb").read()
            if len(b) > 50 * 1024 * 1024:
                sys.exit(fn + " is over 50 MiB")
            shutil.copyfile(os.path.join(src, fn), os.path.join(d, fn))
            total += len(b)
            out += ["[[asset.file]]", "role = " + q(role), "file = " + q(fn), "bytes = %d" % len(b),
                    "sha256 = " + q(hashlib.sha256(b).hexdigest())]
            if role != "model":
                w, h = image_size(b)
                out += ["width = %d" % w, "height = %d" % h]
    for s in json.load(open(sys.argv[1].replace(".json", ".subs.json"))) if os.path.exists(sys.argv[1].replace(".json", ".subs.json")) else []:
        out += ["", "[[substitution]]", "slot = " + q(s["slot"]), "planned = " + q(s["planned"]), "used = " + q(s["used"]),
                "reason = " + q(s["reason"])]
    open(os.path.join(dest, "manifest.toml"), "w").write("\n".join(out) + "\n")
    print("TOTAL", total, "bytes", len(assets), "assets")


main()
