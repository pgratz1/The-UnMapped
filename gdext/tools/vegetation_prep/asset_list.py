"""The V3D-08 asset list and substitutions, as fed to make_manifest.py. Run by hand with -I:

  python3 -I asset_list.py <tools dir> <out assets.json>

<tools dir> holds woodland/ (unpacked copies of Paul's WOODLAND zips and bsa_out/ from
bsa_extract.py) and vegsrc/ (fetch_polyhaven.py downloads and ambientCG zips). Writes
<out>.json and <out>.subs.json.
"""
import hashlib, json, sys

T, OUT = sys.argv[1], sys.argv[2]
TB = T + "/woodland/TreesandBushes/Data"
BB = T + "/woodland/bsa_out"
ZTB = "WOODLAND - Trees and Bushes-48926-2-0-1630252799.zip"
ZFO = "WOODLAND - Flora Overhaul-48926-2-0-1630252705.zip"


def sf(root, rel, zipname, inner):
    b = open(root + "/" + rel, "rb").read()
    return {"url": "nexus:48926/" + zipname + "!" + inner + rel, "bytes": len(b), "sha256": hashlib.sha256(b).hexdigest()}


def ph(a):
    j = json.load(open(T + "/vegsrc/" + a + ".sources.json"))
    assert j["license"] == "CC0-1.0", a
    return j


def phsf(a):
    return [{"url": f["url"], "bytes": f["bytes"], "sha256": f["sha256"]} for f in ph(a)["files"]]


def bark(a):
    return [{"role": r, "asset": a, "page": "https://polyhaven.com/a/" + a, "licence": "CC0-1.0"}
            for r in ["bark_colour", "bark_normal_gl", "bark_rough"]]


WLS = "WOODLAND - Flora Overhaul (Nexus 48926)"
WLP = "https://www.nexusmods.com/skyrimspecialedition/mods/48926"


def leaf(a):
    """The leaf and impostor maps: tiles rendered by render_tiles.py from CC0 model `a` into an atlas
    laid out to the model's card UVs by woodland_atlas.py (V3D-08 second tuning round; no WOODLAND
    texture is used: Paul, 2026-11-29)."""
    return [{"role": r, "asset": a, "page": "https://polyhaven.com/a/" + a, "licence": "CC0-1.0"}
            for r in ["leaf_colour", "leaf_opacity", "leaf_normal_gl", "impostor_colour", "impostor_opacity"]]


def wl(name, slot, kind, set_, files, barkasset, leafasset):
    d = {"name": name, "slot": slot, "kind": kind, "source": WLS, "page": WLP, "licence": "author-statement",
         "fetched": "2026-11-28", "set": set_, "textures": "cc0", "source_files": files,
         "texture_sources": bark(barkasset) + leaf(leafasset)}
    d["source_files"] += phsf(barkasset) + phsf(leafasset)
    return d


t = "textures/landscape/trees/"
D = "Data/"
A = [
    wl("wl_spruce", 2, "conifer", "Spruces", [sf(TB, "meshes/landscape/trees/treepineforest01.nif", ZTB, D)], "pine_bark", "fir_sapling"),
    wl("wl_aspen", 1, "broadleaf", "Aspen", [sf(TB, "meshes/landscape/trees/treeaspen01.nif", ZTB, D)], "bark_willow", "tree_small_02"),
    wl("wl_small_spruce", 4, "conifer", "Small spruces", [sf(TB, "meshes/landscape/trees/treepineforest03.nif", ZTB, D)], "pine_bark", "fir_sapling"),
    wl("wl_small_pine", 13, "conifer", "Small pines", [sf(TB, "meshes/dlc01/landscape/trees/dlc1treepineshortheavysnow.nif", ZTB, D)], "pine_bark", "pine_tree_01"),
    wl("wl_pine_shrub", 14, "shrub", "Pine shrubs", [sf(TB, "meshes/landscape/plants/pineshrub01.nif", ZTB, D)], "pine_bark", "pine_tree_01"),
    wl("wl_juniper", 6, "shrub", "Juniper", [sf(TB, "meshes/plants/florajuniper01.nif", ZTB, D)], "pine_bark", "pine_tree_01"),
]


def pha(name, key, val, kind):
    j = ph(name)
    return {"name": name, key: val, "kind": kind, "source": "Poly Haven", "page": j["page"], "licence": "CC0-1.0",
            "fetched": "2026-11-28", "source_files": phsf(name)}


A += [pha("dead_tree_trunk", "slot", 8, "snag"), pha("dead_tree_trunk_02", "slot", 9, "snag"), pha("boulder_01", "slot", 10, "rock"),
      pha("rock_moss_set_01", "slot", 11, "rock"), pha("namaqualand_boulder_02", "slot", 12, "rock"),
      pha("grass_medium_01", "cover", "c0", "grass tuft"), pha("grass_medium_02", "cover", "c1", "dry grass"),
      pha("fern_02", "cover", "c2", "fern"), pha("dry_branches_medium_01", "cover", "c4", "twigs"), pha("stone_01", "cover", "c5", "stones")]
b = open(T + "/vegsrc/LeafSet009.zip", "rb").read()
A.append({"name": "leafset009", "cover": "c3", "kind": "leaf litter", "source": "ambientCG", "page": "https://ambientcg.com/view?id=LeafSet009",
          "licence": "CC0-1.0", "fetched": "2026-11-28",
          "source_files": [{"url": "https://ambientcg.com/get?file=LeafSet009_1K-PNG.zip", "bytes": len(b), "sha256": hashlib.sha256(b).hexdigest()}]})
json.dump(A, open(OUT + ".json", "w"), indent=1)
SUBS = [
    {"slot": "0", "planned": "tree_small_02", "used": "none (slot 1, the aspen, draws the broadleaf kind)", "reason": "Poly Haven's broadleaf scans model every leaf as geometry (2.1 M triangles); thinned or decimated to 24,000 triangles the crown falls apart (looked at: the prep's impostor is an empty trunk). No lighter Poly Haven broadleaf exists. Paul's decision on Q-V3D-08-3."},
    {"slot": "3", "planned": "pine_tree_01", "used": "none (slots 2, 4 and 13 draw the conifer kind)", "reason": "17 M triangles of modelled needles; fir_tree_01 (7.9 M) and the saplings (2.3 M, 9.8 M) are the same kind of scan: none meets 24,000 with its outline."},
    {"slot": "5", "planned": "shrub_01", "used": "none (slots 6 and 14 draw the shrub kind)", "reason": "shrub_01 is a 0.4 m flowering ground cover and shrub_02 a 1.7 m tall, 6 m wide sprawl: neither reads as a 1.6 m shrub."},
    {"slot": "7", "planned": "shrub_sorrel_01", "used": "none (slots 6 and 14 draw the shrub kind)", "reason": "sorrel (6 cm) and nettle_plant (22 cm) are herbs; scaled to 0.8 m they read as giant leaves."},
    {"slot": "8", "planned": "dead_tree_trunk (a standing snag)", "used": "dead_tree_trunk, a fallen trunk, scaled by its length to 7 m", "reason": "Poly Haven has no standing dead tree; its dead trunks lie on the ground."},
    {"slot": "9", "planned": "dead_tree_trunk_02", "used": "dead_tree_trunk_02, a fallen trunk, scaled by its length to 5 m", "reason": "as slot 8; tree_stump_01 (0.6 m tall, 1.9 m wide) would be a 5 m wide stump."},
    {"slot": "15", "planned": "wl_snowberry (WOODLAND Snowberry)", "used": "none (slot 6, the juniper, draws the shrub kind on forest floor)", "reason": "the snowberry's atlas is dark stems and red berries with few leaves: every bush drew as a dark purple-black blob at walking height (V3D-08 tuning round)."},
    {"slot": "14", "planned": "Pine shrubs: pineshrub02", "used": "Pine shrubs: pineshrub01", "reason": "pineshrub02 is a tall pine with two saplings; pineshrub01 is one young pine, read as a dwarf pine at 1.2 m."},
    {"slot": "c0", "planned": "grass_medium_01, clump large_a baked from four sides onto crossed cards", "used": "grass_medium_01, clumps mid_a, large_b, mid_b and tall_a each baked once from the side into a 2 x 2 atlas, one card per clump", "reason": "the four-side average of a 15 cm clump scaled to 0.75 m read as a carpet of stiff pyramids (V3D-08 tuning round)."},
    {"slot": "c1", "planned": "grass_medium_02 baked from four sides", "used": "grass_medium_02, clumps e, d, c and b each baked once from the side, one card per clump", "reason": "as c0."},
    {"slot": "c2", "planned": "fern_02 as frond cards", "used": "fern_02, clump b, baked from above onto a grid that rises from the centre and droops at the edge", "reason": "seen from the side the fern bakes to a blob; on flat cards it read as a sticker (V3D-08 tuning round)."},
]
json.dump(SUBS, open(OUT + ".subs.json", "w"), indent=1)
