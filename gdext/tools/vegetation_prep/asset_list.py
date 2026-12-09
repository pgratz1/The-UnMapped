"""The vegetation asset list and substitutions, as fed to make_manifest.py (manifest version 2, spec
V3D-09 6.1). Run by hand with -I:

  python3 -I asset_list.py <tools dir> <packs dir> <jobs dir> <out assets.json>

<tools dir> holds woodland/ (unpacked copies of Paul's WOODLAND zips) and vegsrc/ (fetch_polyhaven.py
downloads and ambientCG zips) of V3D-08; <packs dir> the V3D-09 packs, each archive copied and unpacked
into its own directory named after the archive; <jobs dir> pack_jobs.py's output (variants.json and the
jobs). Writes <out>.json and <out>.subs.json. V3D-08's assets are marked `keep`: make_manifest.py takes
their files, triangle counts and colours from the manifest already in place.
"""
import hashlib, json, os, sys, zipfile

T, PACKS, JOBS, OUT = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4]
TB = T + "/woodland/TreesandBushes/Data"
ZTB = "WOODLAND - Trees and Bushes-48926-2-0-1630252799.zip"
FETCHED = "2026-11-29"
CHANGES = ("Converted to glb; variants selected; LODs selected or reduced; impostors rebaked; textures resized "
           "and re-encoded; summer atlas only.")


def sha(path):
    b = open(path, "rb").read()
    return len(b), hashlib.sha256(b).hexdigest()


def sf(root, rel, zipname, inner):
    n, h = sha(root + "/" + rel)
    return {"url": "nexus:48926/" + zipname + "!" + inner + rel, "bytes": n, "sha256": h}


def ph(a):
    j = json.load(open(T + "/vegsrc/" + a + ".sources.json"))
    assert j["license"] == "CC0-1.0", a
    return j


def phsf(a):
    return [{"url": f["url"], "bytes": f["bytes"], "sha256": f["sha256"]} for f in ph(a)["files"]]


def bark(a):
    return [{"role": r, "asset": a, "page": "https://polyhaven.com/a/" + a, "licence": "CC0-1.0"}
            for r in ["bark_colour", "bark_normal_gl", "bark_rough"]]


def leaf(a):
    """Leaf and impostor maps rendered from CC0 model `a` to the WOODLAND cards' UVs (V3D-08 second
    tuning round; no WOODLAND texture is used: Paul, 2026-11-29)."""
    return [{"role": r, "asset": a, "page": "https://polyhaven.com/a/" + a, "licence": "CC0-1.0"}
            for r in ["leaf_colour", "leaf_opacity", "leaf_normal_gl", "impostor_colour", "impostor_opacity"]]


WLS = "WOODLAND - Flora Overhaul (Nexus 48926)"
WLP = "https://www.nexusmods.com/skyrimspecialedition/mods/48926"


def wl(name, slot, kind, variant, set_, files, barkasset, leafasset):
    d = {"name": name, "slot": slot, "variant": variant, "weight": 1000, "kind": kind, "source": WLS, "page": WLP,
         "licence": "author-statement", "fetched": "2026-11-28", "set": set_, "textures": "cc0", "keep": True,
         "source_files": files, "texture_sources": bark(barkasset) + leaf(leafasset)}
    d["source_files"] += phsf(barkasset) + phsf(leafasset)
    return d


D = "Data/"
# Q-V3D-09-3 (a): the WOODLAND aspen (slot 1), spruce (2) and young spruce (4) are retired now that the
# LOLIPOP birch, fir and pine are in; the small pine, dwarf pine and juniper stay.
A = [
    wl("wl_small_pine", 13, "conifer", "small pine", "Small pines", [sf(TB, "meshes/dlc01/landscape/trees/dlc1treepineshortheavysnow.nif", ZTB, D)], "pine_bark", "pine_tree_01"),
    wl("wl_pine_shrub", 14, "shrub", "dwarf pine", "Pine shrubs", [sf(TB, "meshes/landscape/plants/pineshrub01.nif", ZTB, D)], "pine_bark", "pine_tree_01"),
    wl("wl_juniper", 6, "shrub", "juniper", "Juniper", [sf(TB, "meshes/plants/florajuniper01.nif", ZTB, D)], "pine_bark", "pine_tree_01"),
]


def pha(name, key, val, kind, variant=None):
    j = ph(name)
    d = {"name": name, key: val, "kind": kind, "source": "Poly Haven", "page": j["page"], "licence": "CC0-1.0",
         "fetched": "2026-11-28", "keep": True, "source_files": phsf(name)}
    if key == "slot":
        d["variant"], d["weight"] = variant, 1000
    return d


A += [pha("dead_tree_trunk", "slot", 8, "snag", "fallen trunk"), pha("dead_tree_trunk_02", "slot", 9, "snag", "fallen trunk"),
      pha("boulder_01", "slot", 10, "rock", "boulder"), pha("rock_moss_set_01", "slot", 11, "rock", "mossy rock"),
      pha("namaqualand_boulder_02", "slot", 12, "rock", "arid boulder"),
      pha("grass_medium_01", "cover", "c0", "grass tuft"), pha("grass_medium_02", "cover", "c1", "dry grass"),
      pha("fern_02", "cover", "c2", "fern"), pha("dry_branches_medium_01", "cover", "c4", "twigs"), pha("stone_01", "cover", "c5", "stones")]
n, h = sha(T + "/vegsrc/LeafSet009.zip")
A.append({"name": "leafset009", "cover": "c3", "kind": "leaf litter", "source": "ambientCG", "page": "https://ambientcg.com/view?id=LeafSet009",
          "licence": "CC0-1.0", "fetched": "2026-11-28", "keep": True,
          "source_files": [{"url": "https://ambientcg.com/get?file=LeafSet009_1K-PNG.zip", "bytes": n, "sha256": h}]})


# ---------------------------------------------------------------- V3D-09 packs (CC BY 4.0, Sketchfab)
def pack_info(pack):
    """The fields of spec 6.1 from the pack's own license.txt (the Sketchfab glTF download)."""
    p = os.path.join(PACKS, pack, "license.txt")
    lines = open(p, encoding="utf-8").read().splitlines()
    f = {}
    for ln in lines:
        if ln.startswith("* ") and ":\t" in ln:
            k, v = ln[2:].split(":\t", 1)
            f[k.strip()] = v.strip()
    assert f["license type"].startswith("CC-BY-4.0 "), pack
    author, url = f["author"].rsplit(" (", 1)
    att = lines[lines.index(next(x for x in lines if x.startswith("If you use this 3D model"))) + 1]
    assert att.startswith("This work is based on"), pack
    n, h = sha(p)
    return {"title": f["title"], "page": f["source"], "author": author, "author_url": url.rstrip(")"),
            "attribution": att, "licence_sha": h, "licence_bytes": n}


def member_rows(pack, paths):
    """[[asset.source_file]] rows: archive members, checked against the archive's member list."""
    zipname = pack + ".zip"
    names = set(zipfile.ZipFile(os.path.join(PACKS, zipname)).namelist())
    rows = []
    for p in sorted(set(paths)):
        rel = os.path.relpath(p, os.path.join(PACKS, pack)).replace(os.sep, "/")
        assert rel in names, (zipname, rel)
        n, h = sha(p)
        rows.append({"url": "archive:" + zipname + "!" + rel, "bytes": n, "sha256": h})
    return rows


def job_files(job, var):
    fs = [job["gltf"], job["gltf"].replace("scene.gltf", "scene.bin"), job["gltf"].replace("scene.gltf", "license.txt")]
    for maps in [job.get("maps", {})] + [v.get("maps", {}) for v in job["variants"] if v["name"] == var]:
        for m in maps.values():
            fs += [v for k, v in m.items() if isinstance(v, str) and k != "rough_channel"]
    return fs


JOBS_BY_VAR = {}
for fn in os.listdir(JOBS):
    if fn.endswith(".json") and fn != "variants.json" and not fn.endswith(".card.json"):
        j = json.load(open(os.path.join(JOBS, fn)))
        for v in j["variants"]:
            JOBS_BY_VAR[v["name"]] = j
for v in json.load(open(os.path.join(JOBS, "variants.json"))):
    packs = v["pack"] if isinstance(v["pack"], list) else [v["pack"]]
    infos = [pack_info(p) for p in packs]
    d = {k: v[k] for k in ("name", "kind") if k in v}
    if "slot" in v:
        d.update(slot=v["slot"], variant=v["variant"], weight=v["weight"])
        for k in ("materials", "group", "tint", "ground_line_cm"):
            if k in v:
                d[k] = v[k]
    else:
        d["cover"] = v["cover"]
        if v.get("cells"):
            d["cells"] = v["cells"]
    d.update(source="Sketchfab", licence="CC-BY-4.0", fetched=FETCHED, changes=v.get("changes", CHANGES), modified=True)
    if len(infos) == 1:
        i = infos[0]
        d.update(page=i["page"], title=i["title"], author=i["author"], author_url=i["author_url"],
                 attribution=i["attribution"],
                 licence_source="license.txt in the Sketchfab glTF download, sha256 " + i["licence_sha"])
        d["source_files"] = member_rows(packs[0], job_files(JOBS_BY_VAR[v["name"]], v["name"]))
    else:
        # c6: one atlas from four packs of one author; each pack's attribution is kept verbatim, in order.
        d.update(page=infos[0]["page"], title="; ".join(i["title"] for i in infos), author=infos[0]["author"],
                 author_url=infos[0]["author_url"], attribution=" ".join(i["attribution"] for i in infos),
                 licence_source="license.txt in each Sketchfab glTF download, sha256 " + ", ".join(i["licence_sha"] for i in infos))
        card = json.load(open(os.path.join(JOBS, v["name"] + ".card.json")))
        rows = []
        for p in packs:
            base = os.path.join(PACKS, p)
            rows += member_rows(p, [base + "/scene.gltf", base + "/scene.bin", base + "/license.txt"])
        d["source_files"] = rows
        d["changes"] = ("One plant of each pack baked from the side (the clovers from 35 degrees above) into one "
                        "2048 x 1024 atlas on crossed cards; re-encoded.")
    A.append(d)

json.dump(A, open(OUT + ".json", "w"), indent=1)
SUBS = [
    {"slot": "1", "planned": "wl_aspen (WOODLAND Aspen, V3D-08)", "used": "none (slots 0, 16 and 17 draw the broadleaf kind)", "reason": "retired by Q-V3D-09-3 (a) once the LOLIPOP oak, maple and birch were in."},
    {"slot": "2", "planned": "wl_spruce (WOODLAND Spruces, V3D-08)", "used": "none (slots 3, 18 and 13 draw the conifer kind)", "reason": "retired by Q-V3D-09-3 (a) once the LOLIPOP fir and pine were in."},
    {"slot": "4", "planned": "wl_small_spruce (WOODLAND Small spruces, V3D-08)", "used": "none (the fir's and pine's smaller variants)", "reason": "retired by Q-V3D-09-3 (a)."},
    {"slot": "7", "planned": "shrub_sorrel_01", "used": "none (slots 5, 23, 6 and 14 draw the shrub kind)", "reason": "sorrel (6 cm) and nettle_plant (22 cm) are herbs; scaled to 0.8 m they read as giant leaves."},
    {"slot": "8", "planned": "dead_tree_trunk (a standing snag)", "used": "dead_tree_trunk, a fallen trunk, scaled by its length to 7 m", "reason": "Poly Haven has no standing dead tree; its dead trunks lie on the ground (standing dead trees are slots 19 to 21)."},
    {"slot": "9", "planned": "dead_tree_trunk_02", "used": "dead_tree_trunk_02, a fallen trunk, scaled by its length to 5 m", "reason": "as slot 8."},
    {"slot": "14", "planned": "Pine shrubs: pineshrub02", "used": "Pine shrubs: pineshrub01", "reason": "pineshrub02 is a tall pine with two saplings; pineshrub01 is one young pine, read as a dwarf pine at 1.2 m."},
    {"slot": "15", "planned": "wl_snowberry (WOODLAND Snowberry)", "used": "none", "reason": "the snowberry's atlas is dark stems and red berries with few leaves: every bush drew as a dark purple-black blob at walking height (V3D-08 tuning round)."},
    {"slot": "19", "planned": "Quadra3D Dead Trees Demo, the straight grey subset of 40 trees, 4 variants", "used": "qd_dead_natural_1 and _2 (Object_10, Object_19)", "reason": "the download holds 4 trees, not 40 (232,924 triangles in all); none is straight: the two upright ones are slot 19, the two twisted ones slot 20."},
    {"slot": "20", "planned": "Quadra3D Dead Trees Demo, the twisted subset, 4 variants", "used": "qd_dead_blighted_1 and _2 (Object_13, Object_16)", "reason": "as slot 19."},
    {"slot": "21", "planned": "Yag1z 3 English Oak Set, 3 variants", "used": "yg_dead_oak_1 and _2 (the bare trunks Object_4 and Object_5)", "reason": "the third tree is Object_4's trunk again with a crown of bare twig cards whose near-black atlas baked to a black blob; the autumn leaf cards are not dead wood."},
    {"slot": "22", "planned": "Scanned Stump Collection, 4 variants", "used": "tj_stump_1 to _3", "reason": "the collection holds three stumps."},
    {"slot": "c2", "planned": "cell 1 bracken, baked from the CC0 scan Bracken (Sketchfab, ffishAsia-and-floraZia)", "used": "fern_02 only (cells = 1), as V3D-08", "reason": "Sketchfab downloads need a login, so the CC0 scan could not be fetched by the prep; no other CC0 bracken source was found."},
    {"slot": "reed", "planned": "the V3D-02 reed clump (kind 3) as cards from the CC0 scan of common reed (Sketchfab, same account)", "used": "the V3D-02 placeholder reeds, as V3D-08", "reason": "as c2: the scan needs a Sketchfab login to download."},
    {"slot": "c7", "planned": "the LP Grass pack's 6 tall models merged into one clump per LOD", "used": "lp_tall_grass: the model \"Grass tall high\" (74 triangles), its cards thinned to 21 for LOD 1", "reason": "the six merged are 261 triangles, over spec 3.4's 74; the five others are variations of the same cards."},
    {"slot": "c0", "planned": "grass_medium_01, clump large_a baked from four sides onto crossed cards", "used": "grass_medium_01, clumps mid_a, large_b, mid_b and tall_a each baked once from the side into a 2 x 2 atlas, one card per clump", "reason": "the four-side average of a 15 cm clump scaled to 0.75 m read as a carpet of stiff pyramids (V3D-08 tuning round)."},
    {"slot": "c1", "planned": "grass_medium_02 baked from four sides", "used": "grass_medium_02, clumps e, d, c and b each baked once from the side, one card per clump", "reason": "as c0."},
    {"slot": "c2", "planned": "fern_02 as frond cards", "used": "fern_02, clump b, baked from above onto a grid that rises from the centre and droops at the edge", "reason": "seen from the side the fern bakes to a blob; on flat cards it read as a sticker (V3D-08 tuning round)."},
]
json.dump(SUBS, open(OUT + ".subs.json", "w"), indent=1)
print("assets", len(A), "substitutions", len(SUBS))
