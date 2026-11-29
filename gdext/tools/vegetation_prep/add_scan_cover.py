"""Copy the scan cover kinds c8 to c11 (prep_scan_cover.py's output) into game/assets/vegetation/ and write their
manifest rows. Plain Python 3.11+, standard library only; run by hand with -I, never by the build:

  python3 -I add_scan_cover.py <src dir> <prep root> <dest: game/assets/vegetation>

<src dir> holds Paul's archives, each copied and unpacked into its own directory named after the
archive (scan_cover_jobs.py). The rows are inserted before the first [[substitution]] of the existing
manifest.toml; earlier sc_* rows are replaced, so the script can be run again. The provenance of each
asset (sources, licence, the archive files read with their bytes and SHA-256) is written here.

Licence findings (2026-11-29): the Sketchfab glTF conversions (underscore names) carry license.txt:
"fern grass 02" by Digital screen official and "Reed Plants Pack" by Nicholas-3D, both CC-BY-4.0. The
ffishAsia-and-floraZia scans hold no licence in their files (the glTF says only copyright "ffish.asia |
floraZia.com"); their CC0 licence is the Sketchfab API record read by the lead ("CC0 Public Domain"),
recorded in licence_source. "Realistic beech fern" (3d-artist-shop) states no licence in its files and
is not used.
"""
import hashlib, json, os, shutil, sys, tomllib

SRC, PREP, DEST = sys.argv[1], sys.argv[2], sys.argv[3]
FETCHED = "2026-11-29"
SCAN_AUTHOR = "ffishAsia-and-floraZia"
SCAN_AUTHOR_URL = "https://sketchfab.com/ffishAsia-and-floraZia"
SCAN_LICENCE_SOURCE = ("Sketchfab API record of the model, read by the lead on 2026-11-29: license \"CC0 Public Domain\", "
                       "author ffishAsia-and-floraZia; the download's files state no licence (glTF asset.copyright "
                       "\"ffish.asia | floraZia.com\")")
SCANS = {
    "autumn": ("cc0-autumn-fern-dryopteris-erythrosora", "Autumn fern (Dryopteris erythrosora)", "26eb5b81f4934cba9fd6011e3203ec57",
               ["source/QS1507-W24_combine_SCALED.gltf", "textures/QS1507-W24-1-2_1.jpeg", "textures/QS1507-W24-2-1_2.jpeg"]),
    "holly": ("cc0-holly-fern-cyrtomium-sp", "Holly fern (Cyrtomium sp.)", "b96f9bfdad9445919b0a90b012a26f31",
              ["source/QS1330-W06-files1-1.gltf", "textures/QS1330-W06-files1-1_1.jpeg"]),
    "common": ("cc0-common-reed-phragmites-australis", "Common reed (Phragmites australis)", "91f546fb238149ff9e99a8594a3a2b58",
               ["source/QS1594-W25-1-1.gltf", "textures/QS1594-W25-1-1_1.jpeg"]),
    "japan": ("cc0-japanese-reed-phragmites-japonicus", "Japanese reed (Phragmites japonicus)", "365c33ce6b5a4a68898b97c69cfe0b2f",
              ["source/QS1599-W02-1-2.gltf", "textures/QS1599-W02-1-2_1.jpeg"]),
    "silver": ("cc0-chinese-silver-grass-m-sinensis", "Chinese silver grass (Miscanthus sinensis)", "99f88f1b9a6b4313bc2380addee29791",
               ["source/QS1492-W03_combine_SCALED.gltf", "textures/leaf_1.jpeg", "textures/flower1_2.jpeg", "textures/flower2_3.jpeg"]),
}
FERNGRASS = ("fern_grass_02", ["license.txt", "textures/Material_baseColor.png"])
REEDPACK = ("reed_plants_pack", ["license.txt", "scene.gltf", "scene.bin", "textures/Plant_Bark_baseColor.png",
                                 "textures/Reed_Leaves_baseColor.png"])


def scan_url(k):
    return "https://sketchfab.com/3d-models/none-" + SCANS[k][2]


def scan_credit(k):
    return "\"%s\" (%s) by %s, CC0 1.0" % (SCANS[k][1], scan_url(k), SCAN_AUTHOR)


def files_of(archive, rels):
    out = []
    for r in rels:
        b = open(os.path.join(SRC, archive, r), "rb").read()
        out.append({"url": "archive:%s.zip!%s" % (archive, r), "bytes": len(b), "sha256": hashlib.sha256(b).hexdigest()})
    return out


def licence_txt(archive):
    text = open(os.path.join(SRC, archive, "license.txt"), encoding="utf-8").read()
    sha = hashlib.sha256(open(os.path.join(SRC, archive, "license.txt"), "rb").read()).hexdigest()
    attribution = [ln.strip() for ln in text.splitlines() if ln.startswith("This work is based on")][0]
    fields = dict(ln.lstrip("* ").split(":\t", 1) for ln in text.splitlines() if ln.startswith("* ") and ":\t" in ln)
    author, url = fields["author"].rsplit(" (", 1)
    assert "CC-BY-4.0" in fields["license type"], archive
    return {"title": fields["title"], "author": author, "author_url": url.rstrip(")"), "page": fields["source"],
            "attribution": attribution, "licence_source": "license.txt in the Sketchfab glTF download, sha256 " + sha}


def cc0_row(name, cover, kind, scan, more_scans, changes):
    srcs = files_of(SCANS[scan][0], SCANS[scan][3])
    for k in more_scans:
        srcs += files_of(SCANS[k][0], SCANS[k][3])
    return {"name": name, "cover": cover, "kind": kind, "source": "Sketchfab, " + SCAN_AUTHOR, "page": scan_url(scan),
            "licence": "CC0-1.0", "title": SCANS[scan][1], "author": SCAN_AUTHOR, "author_url": SCAN_AUTHOR_URL,
            "attribution": scan_credit(scan), "changes": changes, "licence_source": SCAN_LICENCE_SOURCE, "source_files": srcs}


def by_row(name, cover, kind, archive, rels, scans, changes):
    lic = licence_txt(archive)
    srcs = files_of(archive, rels)
    for k in scans:
        srcs += files_of(SCANS[k][0], SCANS[k][3])
    row = {"name": name, "cover": cover, "kind": kind, "source": "Sketchfab", "licence": "CC-BY-4.0", "changes": changes,
           "source_files": srcs, "modified": True}
    row.update(lic)
    return row


ROWS = [
    cc0_row("sc_bracken", "c8", "bracken", "autumn", [],
            "The scan's two fronds rendered square-on with Cycles (diffuse colour and coverage) into a 2-cell atlas, "
            "levelled in brightness; drawn on three bent strips shaped as bracken (an upright stipe, a near-level blade). "
            "The scan's geometry is not used."),
    by_row("sc_ferns", "c9", "ferns", FERNGRASS[0], FERNGRASS[1], ["holly", "autumn"],
           "The model's frond texture only, turned and levelled in brightness, in a 3-cell atlas with two CC0 fronds "
           "rendered square-on with Cycles from " + scan_credit("holly") + " and " + scan_credit("autumn") +
           "; drawn on six arching strips. The model's geometry is not used."),
    by_row("sc_reeds", "c10", "reeds", REEDPACK[0], REEDPACK[1], ["common", "japan", "silver"],
           "Stands composed of copies of the pack's five reeds (scaled, turned, leant) rendered from the side with "
           "Cycles into one cell of a 4-cell atlas whose cells also hold stands of the CC0 scans " + scan_credit("common") +
           ", " + scan_credit("japan") + " and " + scan_credit("silver") + " (its leaf); drawn on four vertical cards. "
           "The model's geometry is not used."),
    cc0_row("sc_silvergrass", "c11", "silver grass", "silver", [],
            "Tufts composed of copies of the scan's leaf and two flowering stems (scaled, turned, leant) rendered from "
            "the side with Cycles into a 2-cell atlas; drawn on three crossed cards. The scan's geometry is not used."),
]


def q(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def image_size(b):
    import struct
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
        i += 2 + struct.unpack(">H", b[i + 2:i + 4])[0]
    raise ValueError("no image size")


def block(a):
    info = json.load(open(os.path.join(PREP, a["name"], "prep.json")))
    d = os.path.join(DEST, a["name"])
    if os.path.isdir(d):
        shutil.rmtree(d)
    os.makedirs(d)
    out = ["", "[[asset]]", "name = " + q(a["name"]), "cover = " + q(a["cover"]), "cells = %d" % info["cells"],
           "kind = " + q(a["kind"]), "source = " + q(a["source"]), "page = " + q(a["page"]), "licence = " + q(a["licence"]),
           "fetched = " + q(FETCHED), "height_m = %.4f" % info["extent"][2],  # c8 to c11: the mesh's height
           "tris = [%d, %d]" % tuple(info["tris"][:2]), "prep_version = 2",
           "crown_rgb = [%.5f, %.5f, %.5f]" % tuple(info["crown_rgb"]), "bark_rgb = [%.5f, %.5f, %.5f]" % tuple(info["bark_rgb"])]
    for k in ("title", "author", "author_url", "attribution", "changes"):
        out.append(k + " = " + q(a[k]))
    if a["licence"].startswith("CC-BY"):
        out.append("modified = true")
    out.append("licence_source = " + q(a["licence_source"]))
    out.append("ai_generated = false")
    for s in a["source_files"]:
        out += ["[[asset.source_file]]", "url = " + q(s["url"]), "bytes = %d" % s["bytes"], "sha256 = " + q(s["sha256"])]
    total = 0
    for role, fn in [("model", a["name"] + ".glb")] + [(r, f) for r, f, _w, _h in info["files"]]:
        b = open(os.path.join(PREP, a["name"], fn), "rb").read()
        assert len(b) < 2 * 1024 * 1024, fn
        shutil.copyfile(os.path.join(PREP, a["name"], fn), os.path.join(d, fn))
        total += len(b)
        out += ["[[asset.file]]", "role = " + q(role), "file = " + q(fn), "bytes = %d" % len(b),
                "sha256 = " + q(hashlib.sha256(b).hexdigest())]
        if role != "model":
            w, h = image_size(b)
            out += ["width = %d" % w, "height = %d" % h]
    return out, total


def main():
    path = os.path.join(DEST, "manifest.toml")
    text = open(path, encoding="utf-8").read()
    names = {a["name"] for a in ROWS}
    # Drop earlier sc_* asset blocks (each runs to the next blank line followed by a table header).
    parts = text.split("\n\n")
    kept = [p for p in parts if not any(p.startswith("[[asset]]\nname = " + q(n)) for n in names)]
    text = "\n\n".join(kept)
    rows, total = [], 0
    for a in ROWS:
        b, t = block(a)
        rows += b
        total += t
    # The V3D-09 substitution rows that the fern pass answers.
    text = text.replace('used = "fern_02 only (cells = 1), as V3D-08"\nreason = "Sketchfab downloads need a login, so the CC0 scan could not be fetched by the prep; no other CC0 bracken source was found."',
                        'used = "fern_02 only (cells = 1), as V3D-08; bracken is the cover kind c8 (sc_bracken) since the fern pass"\nreason = "Sketchfab downloads need a login, so the CC0 scan could not be fetched by the prep. Paul downloaded it later: it holds three young crosiers, not an open frond, so sc_bracken is drawn from the CC0 autumn fern scan."')
    text = text.replace('used = "the V3D-02 placeholder reeds, as V3D-08"\nreason = "as c2: the scan needs a Sketchfab login to download."',
                        'used = "the V3D-02 placeholder reeds, as V3D-08; reed beds are the cover kind c10 (sc_reeds) since the fern pass"\nreason = "as c2: the scan needs a Sketchfab login to download. The fern pass draws reeds as ground cover near water instead."')
    cut = text.index("\n\n[[substitution]]")
    text = text[:cut] + "\n" + "\n".join(rows) + text[cut:]
    tomllib.loads(text)
    open(path, "w", newline="\n", encoding="utf-8").write(text)
    print("added", sorted(names), "files", total, "bytes")


main()
