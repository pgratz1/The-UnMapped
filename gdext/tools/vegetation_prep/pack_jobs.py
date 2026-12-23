"""The V3D-09 pack jobs for prep_pack.py and prep_card.py, and their manifest fields. Run by hand with -I:

  python3 -I pack_jobs.py <packs dir> <jobs dir>

<packs dir> holds each of Paul's archives copied and unpacked into its own directory named after the
archive (~/.cache/the-unmapped/tools/v3d09-packs/<archive stem>/). Writes <jobs dir>/<job>.json, one
per pack, and <jobs dir>/variants.json (per variant: slot or cover, kind, weight, display name,
materials owner, group, pack) for asset_list.py. Every variant, its LODs and its weight are chosen
here; the reasons are in the comments (spec V3D-09 3.1 and 4.2: at most 6 variants a slot, trees
LOD 0 <= 24,000 and LOD 1 <= 6,000 triangles, dead trees 8,000 and 1,500, shrubs 4,000 and 800,
stumps 1,500).
"""
import json, os, sys

PACKS, OUT = sys.argv[1], sys.argv[2]
os.makedirs(OUT, exist_ok=True)
TREE = [24000, 6000, 6, 6]
DEAD = [8000, 1500, 6, 6]
# V3D-13 part 2 (Paul, 2026-12-08: a dead tree "heavily distorted in the midfield"): a dead tree's
# LOD 1 decimated from a dense source first drops its smallest loose bark parts down to this many
# times its budget, then collapses; collapsing twig tubes straight to 1,500 triangles made sheets.
TWIGS_FIRST = 14.0
# V3D-16 part 8 (Paul in the headset, 2026-12-22: the trunk moved at the switch from LOD 1 to LOD 0):
# with lod1_wood = "lod0" (the LOLIPOP trees and the dead trees derived from them) LOD 1's wood is
# LOD 0's own wood less its thinnest loose parts, and the pack's lower LOD gives the leaf cards alone,
# moved onto LOD 0 first. Each LOD used to stand on the centre of its own lowest vertices, which put
# the pack's lower LOD up to 1.7 m beside LOD 0, and a derived dead tree pruned each LOD by itself.
# A model whose main wood and cards do not fit takes a raised LOD 1 budget (prep.json lod1_budget).
# V3D-16 part 9 (Paul in the headset, 2026-12-22: the lower levels have less foliage, so more sky
# shows through the crowns and woods look paler with distance): with lod1_leaf = "lod0" LOD 1's cards
# are a spread choice of LOD 0's own cards, as many triangles as before, made larger until LOD 1
# covers what LOD 0 covers (prep_pack.py, cards_like_lod0). lod1_align (the bushes and lilacs) moves
# the pack's lower LOD onto LOD 0 as part 8 does, and changes nothing else of its wood.
# V3D-16 part 9b (Paul in the headset, 2026-12-23: a bare tree is two stems far off and a wide
# branching tree near; the card of a birch has another outline than the tree). A dead tree derived
# from a living one keeps all of LOD 0's wood as LOD 1 (DEAD_DERIVED: the largest is 5,319 triangles),
# and each card's opacity is set so that the card covers what LOD 0 covers at the switch distance:
# IMPOSTOR_COVER, per mille of the four sides' mean covered share, measured with the LOD study
# (prep_pack.py, bake_impostor; a model without a row keeps the bake's opacity).
DEAD_DERIVED = [8000, 5400, 6, 6]
DEAD_SCAN = [8000, 4000, 6, 6]  # Quadra3D's four: LOD 1 collapsed to 1,500 lost 15 to 27 % of the cover
IMPOSTOR_THIN = 0.35  # a bare tree's card draws every texel its wood covers by a third (twigs under a texel wide)
IMPOSTOR_COVER = {
    "lp_birch_1": 1163, "lp_birch_2": 1168, "lp_birch_3": 1104, "lp_birch_4": 1157,
    "lp_birch_5": 1182, "lp_bush_large_1": 1002, "lp_bush_large_2": 1057, "lp_bush_medium_1": 1045,
    "lp_bush_medium_2": 1025, "lp_bush_small_1": 1006, "lp_bush_small_2": 1052, "lp_dead_birch_1": 1062,
    "lp_dead_birch_2": 1067, "lp_dead_fir_1": 1082, "lp_dead_fir_2": 1409, "lp_dead_maple_1": 1072,
    "lp_dead_maple_2": 1130, "lp_dead_oak_1": 969, "lp_dead_oak_2": 954, "lp_dead_pine_1": 1097,
    "lp_dead_pine_2": 1002, "lp_fir_1": 1092, "lp_fir_2": 1160, "lp_fir_3": 1102,
    "lp_fir_4": 1062, "lp_lilac_1": 1016, "lp_lilac_2": 1070, "lp_lilac_3": 1008,
    "lp_maple_large_1": 890, "lp_maple_large_2": 1011, "lp_maple_medium_1": 1074, "lp_maple_medium_2": 1013,
    "lp_maple_small": 1026, "lp_oak_big_1": 1023, "lp_oak_big_2": 1040, "lp_oak_large_1": 1086,
    "lp_oak_large_2": 1067, "lp_oak_medium": 1121, "lp_oak_small": 914, "lp_pine_big_1": 1038,
    "lp_pine_big_2": 959, "lp_pine_large": 1051, "lp_pine_medium_1": 1150, "lp_pine_medium_2": 1072,
    "lp_pine_small": 643, "qd_dead_blighted_1": 1084, "qd_dead_blighted_2": 1426, "qd_dead_natural_1": 1090,
    "qd_dead_natural_2": 1319, "yg_dead_oak_1": 906, "yg_dead_oak_2": 1631,
}
SHRUB = [4000, 800, 6]
STUMP = [1500, 1500, 6, 6]
VARIANTS = []


def tex(pack, f):
    return os.path.join(PACKS, pack, "textures", f)


def job(name, pack, kind, tris, mats, maps, variants, slot, **extra):
    """variants: (asset name, display name, weight, lod0 prefixes, lod1 prefixes or None, extra)."""
    vs = []
    owner = None
    for i, (aname, disp, weight, l0, l1, ex) in enumerate(variants):
        v = {"name": aname, "lod0": l0}
        if l1:
            v["lod1"] = l1
        v.update(ex)
        if aname in IMPOSTOR_COVER:
            v["impostor_cover"] = IMPOSTOR_COVER[aname]
        own_maps = "maps" in ex
        if i == 0 and not own_maps:
            v["maps_owner"] = True
            owner = aname
        vs.append(v)
        row = {"name": aname, "kind": kind, "variant": disp, "weight": weight, "pack": pack}
        row["slot" if isinstance(slot, int) else "cover"] = slot
        if not own_maps and owner and owner != aname:
            row["materials"] = owner
        for k in ("group", "tint", "changes"):
            if k in ex:
                row[k] = ex[k]
                v.pop(k, None)
        VARIANTS.append(row)
    j = {"pack": name, "gltf": os.path.join(PACKS, pack, "scene.gltf"), "kind": kind, "tris": tris, "mats": mats,
         "maps": maps, "variants": vs}
    if kind != "grass":
        # V3D-16 part 9: the impostor's side picture from one side (the model's own outline and gaps)
        # with the crown's own shading baked in (prep_pack.py, bake_impostor).
        j.update(impostor_views=1, impostor_shade=True)
    if kind == "dead":
        j.update(impostor_thin=IMPOSTOR_THIN)
    j.update(extra)
    json.dump(j, open(os.path.join(OUT, name + ".json"), "w"), indent=1)


# Slot 0, oak: LOLIPOP's summer set (Cluster_Mat; the four season sets "*_EX" are left out). Large
# 001 (24,309) and 003 (37,684, the "double") are over 24,000; LOD 1 is the pack's LOD 1 where it is
# within 6,000, else its LOD 2. The saplings (1 m, 170 triangles) are left out: the small oak (4 m)
# is the youngest variant.
P = "oak_trees_pack_17var_lods_seasons_gameready"
job("lp_oak", P, "tree", TREE, {"bark": ["Bark_Mat"], "leaf": ["Cluster_Mat"]},
    {"bark": {"colour": tex(P, "Bark_Mat_baseColor.png"), "normal": tex(P, "Bark_Mat_normal.png"),
              "rough": tex(P, "Bark_Mat_metallicRoughness.png"), "rough_channel": 1},
     "leaf": {"colour": tex(P, "Cluster_Mat_baseColor.png"), "normal": tex(P, "Cluster_Mat_normal.png")}},
    [("lp_oak_large_1", "large 1", 220, ["Large_oak_tree_002_LOD0_"], ["Large_oak_tree_002_LOD2_"], {}),
     ("lp_oak_large_2", "large 2", 220, ["Large_oak_tree_004_LOD0_"], ["Large_oak_tree_004_LOD2_"], {}),
     ("lp_oak_big_1", "big 1", 200, ["Big_oak_tree__001_LOD0_"], ["Big_oak_tree__001_LOD1_"], {}),
     ("lp_oak_big_2", "big 2", 200, ["Big_oak_tree__003_LOD0_"], ["Big_oak_tree__003_LOD1_"], {}),
     ("lp_oak_medium", "medium", 110, ["Medium_oak_tree__003_LOD0_"], ["Medium_oak_tree__003_LOD1_"], {}),
     ("lp_oak_small", "small", 50, ["Small_oak_tree__001_LOD0_"], ["Small_oak_tree__001_LOD1_"], {})], 0, lod1_wood="lod0", lod1_leaf="lod0")

# Slot 16, maple: large 2 (20,356) is left for large 1 and 3, whose shapes differ more.
P = "maple_trees_pack_lowpoly_game_ready_lods"
job("lp_maple", P, "tree", TREE, {"bark": ["Bark_Mat"], "leaf": ["Cluster_Mat"]},
    {"bark": {"colour": tex(P, "Bark_Mat_baseColor.png"), "normal": tex(P, "Bark_Mat_normal.png"),
              "rough": tex(P, "Bark_Mat_metallicRoughness.png"), "rough_channel": 1},
     "leaf": {"colour": tex(P, "Cluster_Mat_baseColor.png"), "normal": tex(P, "Cluster_Mat_normal.png")}},
    [("lp_maple_large_1", "large 1", 250, ["Acer_large_1_LOD0_"], ["Acer_large_1_LOD2_"], {}),
     ("lp_maple_large_2", "large 2", 250, ["Acer_large_3_LOD0_"], ["Acer_large_3_LOD1_"], {}),
     ("lp_maple_medium_1", "medium 1", 200, ["Acer_medium_1_LOD0_"], ["Acer_medium_1_LOD1_"], {}),
     ("lp_maple_medium_2", "medium 2", 200, ["Acer_medium_2_LOD0_"], ["Acer_medium_2_LOD1_"], {}),
     ("lp_maple_small", "small", 100, ["Acer_small_2_LOD0_"], ["Acer_small_2_LOD1_"], {})], 16, lod1_wood="lod0", lod1_leaf="lod0")

# Slot 17, silver birch: all five; the pack's LOD 1 is 5,000 to 13,000 triangles, so LOD 1 is its
# LOD 2 reduced to 6,000 where needed.
P = "five_birch_trees_pack_lowpoly_lods"
job("lp_birch", P, "tree", TREE, {"bark": ["Birch_bark"], "leaf": ["Birch_Atlas"]},
    {"bark": {"colour": tex(P, "Birch_bark_baseColor.png"), "normal": tex(P, "Birch_bark_normal.png")},
     "leaf": {"colour": tex(P, "Birch_Atlas_baseColor.png"), "normal": tex(P, "Birch_Atlas_normal.png")}},
    [("lp_birch_1", "birch 1", 200, ["Birch_Birch_"], ["Birch_LOD2_"], {}),
     ("lp_birch_2", "birch 2", 200, ["Birch_2_Birch_"], ["Birch_2_LOD2_"], {}),
     ("lp_birch_3", "birch 3", 200, ["Birch_3_Birch_"], ["Birch_3_LOD2_"], {}),
     ("lp_birch_4", "birch 4", 200, ["Birch_4_Birch_"], ["Birch_4_LOD2_"], {}),
     ("lp_birch_5", "birch 5", 200, ["Birch_5_Birch_"], ["Birch_5_LOD2_"], {})], 17, lod1_wood="lod0", lod1_leaf="lod0")

# Slot 3, pine: one large (31 m: the largest sets the scale), two big, two medium, one small.
P = "pine_trees_pack_lowpoly_game_ready_lods"
job("lp_pine", P, "tree", TREE, {"bark": ["Bark_Mat"], "leaf": ["Clusters_Mat"]},
    {"bark": {"colour": tex(P, "Bark_Mat_baseColor.png"), "normal": tex(P, "Bark_Mat_normal.png"),
              "rough": tex(P, "Bark_Mat_metallicRoughness.png"), "rough_channel": 1},
     "leaf": {"colour": tex(P, "Clusters_Mat_baseColor.png"), "normal": tex(P, "Clusters_Mat_normal.png")}},
    [("lp_pine_large", "large", 200, ["Pine_large_1_LOD0_"], ["Pine_large_1_LOD2_"], {}),
     ("lp_pine_big_1", "big 1", 200, ["Pine_big_1_LOD0_"], ["Pine_big_1_LOD1_"], {}),
     ("lp_pine_big_2", "big 2", 200, ["Pine_big_3_LOD0_"], ["Pine_big_3_LOD1_"], {}),
     ("lp_pine_medium_1", "medium 1", 150, ["Pine_medium_1_LOD0_"], ["Pine_medium_1_LOD1_"], {}),
     ("lp_pine_medium_2", "medium 2", 150, ["Pine_medium_2_LOD0_"], ["Pine_medium_2_LOD1_"], {}),
     ("lp_pine_small", "small", 100, ["Pine_small_1_LOD0_"], ["Pine_small_1_LOD1_"], {})], 3, lod1_wood="lod0", lod1_leaf="lod0")

# Slot 18, fir ("Christmas tree" in the pack): the four largest of distinct shape; saplings left out.
P = "realistic_fir_trees_pack_lods_gameready"
job("lp_fir", P, "tree", TREE, {"bark": ["Bark_Mat"], "leaf": ["Brunches_Mat"]},
    {"bark": {"colour": tex(P, "Bark_Mat_baseColor.png"), "normal": tex(P, "Bark_Mat_normal.png"),
              "rough": tex(P, "Bark_Mat_metallicRoughness.png"), "rough_channel": 0},
     "leaf": {"colour": tex(P, "Brunches_Mat_baseColor.png"), "normal": tex(P, "Brunches_Mat_normal.png")}},
    [("lp_fir_1", "fir 1", 300, ["Christmas tree_LOD0_"], ["Christmas tree_LOD2_"], {}),
     ("lp_fir_2", "fir 2", 250, ["Christmas tree_3_LOD0_"], ["Christmas tree_3_LOD2_"], {}),
     ("lp_fir_3", "fir 3", 250, ["Christmas tree_6_LOD0_"], ["Christmas tree_6_LOD1_"], {}),
     ("lp_fir_4", "fir 4", 200, ["Christmas tree_4_LOD0_"], ["Christmas tree_4_LOD1_"], {})], 18, lod1_wood="lod0", lod1_leaf="lod0")

# Slots 19 and 20, Quadra3D "Dead Trees Demo": the download holds 4 trees (Object_10, _13, _16, _19;
# 40,605 to 98,813 triangles), not the 40 of the paid set. Looked at (contact sheet of side views):
# none is straight; 10 (twin upright stems) and 19 (one upright twisted stem) read as natural dead
# trees (group "natural", slot 19), 13 (a gnarled umbrella crown) and 16 (a stem bent into an arch,
# its crown hanging) as blighted (group "blighted", slot 20). Roots hang below the stem: base_frac
# lifts the ground to the root flare and faces below -0.3 m are cut. LODs are decimated.
P = "dead_trees_demo"
DT = {"bark": {"colour": tex(P, "DT_Material_1_baseColor.png"), "normal": tex(P, "DT_Material_1_normal.png"),
               "rough": tex(P, "DT_Material_1_metallicRoughness.png"), "rough_channel": 1}}
job("qd_dead_natural", P, "dead", DEAD_SCAN, {"bark": ["DT_Material_1"]}, DT,
    [("qd_dead_natural_1", "twin stem", 500, ["Object_10"], None, {"base_frac": 0.15, "group": "natural", "lod1_twigs_first": TWIGS_FIRST}),
     ("qd_dead_natural_2", "twisted stem", 500, ["Object_19"], None, {"base_frac": 0.2, "group": "natural", "lod1_twigs_first": TWIGS_FIRST})], 19)
job("qd_dead_blighted", P, "dead", DEAD_SCAN, {"bark": ["DT_Material_1"]}, DT,
    [("qd_dead_blighted_1", "gnarled crown", 500, ["Object_13"], None, {"base_frac": 0.22, "group": "blighted", "lod1_twigs_first": TWIGS_FIRST}),
     ("qd_dead_blighted_2", "bent arch", 500, ["Object_16"], None, {"base_frac": 0.2, "group": "blighted", "lod1_twigs_first": TWIGS_FIRST,
                                                           "lod1_tris": 1500})], 20)  # part 9b: at 4,000 its LOD 1 is sheets (+66 % cover) or bare (-25 %)

# Slot 21, Yag1z "3 English Oak Set": the two bare trunks Object_4 and Object_5. Object_3 is the same
# trunk as Object_4 with a crown of bare twig cards (Object_2), which baked to a black blob (the twig
# atlas is near black): left out, as are the autumn leaf cards (Object_6, material "branches").
P = "3_english_oak_set_quercus_robur_updated"
job("yg_dead_oak", P, "dead", DEAD, {"bark": ["bare_trunk", "trunk"]},
    {"bark": {"colour": tex(P, "bare_trunk_baseColor.png"), "normal": tex(P, "trunk_normal.png")}},
    [("yg_dead_oak_1", "gnarled 1", 500, ["Object_4"], None, {"drop_below_ground": False}),
     ("yg_dead_oak_2", "gnarled 2", 500, ["Object_5"], None, {"drop_below_ground": False})], 21, bark_max=[1024, 1024])

# Slot 22, That's Cool Jack "Scanned Stump Collection": the three stumps, each with its own scan maps.
P = "scanned_stump_collection"


def stump_maps(k):
    return {"bark": {"colour": tex(P, "Material.%03d_baseColor.jpeg" % k), "normal": tex(P, "Material.%03d_normal.jpeg" % k)}}


job("tj_stump", P, "stump", STUMP, None, {},
    [("tj_stump_%d" % (k - 4), "stump %d" % (k - 4), w, ["Object_%d" % (k - 3)], None,
      {"maps": stump_maps(k), "mats": {"bark": ["Material.%03d" % k]}, "lod1_tris": 600})
     for k, w in ((5, 340), (6, 330), (7, 330))], 22, bark_max=[1024, 1024])

# Slots 24 to 28, dead oak, maple, birch, pine and fir (Paul, 2026-11-29: "start from the models we have
# and make some procedural changes to generate more variety"): two dead trees per living LOLIPOP species,
# each from another source variant than the other. The job gathers the bark alone (the foliage cards are
# removed), prep_pack.py's derive_dead drops a seeded share of the small branches and twigs and, for the
# second variant, breaks the top; the bark is greyed and darkened by the manifest's tint. Derivatives of
# CC BY 4.0 models: the manifest's "changes" says so. Bark maps at 1024 x 1024.
DERIVED = ("Derived dead tree: foliage cards removed, a seeded share of small branches and twigs pruned{top}; "
           "bark greyed by a tint at run time; converted to glb; LODs reduced; impostors rebaked; bark maps "
           "resized and re-encoded.")


def dead_job(name, pack, slot, bark_mat, bark_maps, variants):
    vs = []
    for k, (src0, src1, cut, tint) in enumerate(variants):
        derive = {"prune": 0.45, "small": 0.12, "seed": 9 + k}
        ex = {}
        if src1 is None:  # LOD 1 from LOD 0's source, twigs dropped first (V3D-13 part 2)
            ex["lod1_twigs_first"] = TWIGS_FIRST
        if cut:
            derive["break_top"] = cut
        top = ", top broken at %d %% of the height" % round(cut * 100) if cut else ""
        # V3D-16 part 8: the pack's lower LOD (src1) is no longer used; LOD 1's wood is LOD 0's.
        # Part 9b: all of it (DEAD_DERIVED), since the twigs are a bare tree's outline.
        vs.append(("%s_%d" % (name, k + 1), "dead %d" % (k + 1), 500, [src0], None,
                   dict({"derive": derive, "drop_below_ground": False, "tint": tint, "changes": DERIVED.format(top=top)}, **ex)))
    job(name, pack, "dead", DEAD_DERIVED, {"bark": [bark_mat]}, {"bark": bark_maps}, vs, slot, bark_max=[1024, 1024], lod1_wood="lod0")


def lp_bark(pack, mat, rough=1):
    m = {"colour": tex(pack, mat + "_baseColor.png"), "normal": tex(pack, mat + "_normal.png")}
    if rough is not None:
        m.update(rough=tex(pack, mat + "_metallicRoughness.png"), rough_channel=rough)
    return m


GREY = [0.78, 0.78, 0.80]
DARK = [0.62, 0.61, 0.62]
P = "oak_trees_pack_17var_lods_seasons_gameready"
dead_job("lp_dead_oak", P, 24, "Bark_Mat", lp_bark(P, "Bark_Mat"),
         [("Large_oak_tree_004_LOD0_", "Large_oak_tree_004_LOD2_", None, GREY),
          ("Big_oak_tree__001_LOD0_", "Big_oak_tree__001_LOD1_", 0.68, DARK)])
P = "maple_trees_pack_lowpoly_game_ready_lods"
dead_job("lp_dead_maple", P, 25, "Bark_Mat", lp_bark(P, "Bark_Mat"),
         [("Acer_large_3_LOD0_", "Acer_large_3_LOD1_", None, GREY),
          ("Acer_medium_1_LOD0_", "Acer_medium_1_LOD1_", 0.7, DARK)])
P = "five_birch_trees_pack_lowpoly_lods"
dead_job("lp_dead_birch", P, 26, "Birch_bark", lp_bark(P, "Birch_bark", None),
         [("Birch_2_Birch_", "Birch_2_LOD2_", None, [0.86, 0.85, 0.86]),
          ("Birch_4_Birch_", None, 0.62, [0.72, 0.71, 0.72])])  # V3D-13 part 2: the pack's LOD 2 lost a stem
P = "pine_trees_pack_lowpoly_game_ready_lods"
dead_job("lp_dead_pine", P, 27, "Bark_Mat", lp_bark(P, "Bark_Mat"),
         [("Pine_big_1_LOD0_", "Pine_big_1_LOD1_", None, GREY),
          ("Pine_medium_1_LOD0_", "Pine_medium_1_LOD1_", 0.6, DARK)])
P = "realistic_fir_trees_pack_lods_gameready"
dead_job("lp_dead_fir", P, 28, "Bark_Mat", lp_bark(P, "Bark_Mat", 0),
         [("Christmas tree_3_LOD0_", None, None, GREY),  # V3D-13 part 2: the pack's LOD 2 bark is a bare pole
          ("Christmas tree_6_LOD0_", "Christmas tree_6_LOD1_", 0.62, DARK)])

# Slot 5, broadleaf bush (hazel and hawthorn stand-in): two big, two medium, two small.
P = "bush_models_pack_gameready_lods"
job("lp_bush", P, "shrub", SHRUB, {"bark": ["Bark_material"], "leaf": ["Brunch_material"]},
    {"bark": {"colour": tex(P, "Bark_material_baseColor.png"), "normal": tex(P, "Bark_material_normal.png"),
              "rough": tex(P, "Bark_material_metallicRoughness.png"), "rough_channel": 1},
     "leaf": {"colour": tex(P, "Brunch_material_baseColor.png"), "normal": tex(P, "Brunch_material_normal.png")}},
    [("lp_bush_large_1", "large 1", 250, ["Bush_big_001_LOD0_"], ["Bush_big_001_LOD1_"], {}),
     ("lp_bush_large_2", "large 2", 250, ["Bush_big_003_LOD0_"], ["Bush_big_003_LOD1_"], {}),
     ("lp_bush_medium_1", "medium 1", 175, ["Bush_medium_003_LOD0_"], ["Bush_medium_003_LOD1_"], {}),
     ("lp_bush_medium_2", "medium 2", 175, ["Bush_medium_005_LOD0_"], ["Bush_medium_005_LOD1_"], {}),
     ("lp_bush_small_1", "small 1", 75, ["Bush_small_002_LOD0_"], ["Bush_small_002_LOD1_"], {}),
     ("lp_bush_small_2", "small 2", 75, ["Bush_small_005_LOD0_"], ["Bush_small_005_LOD1_"], {})], 5, lod1_align=True, lod1_leaf="lod0")

# Slot 23, lilac: three bushes. The large bushes' LOD 0 is 6,800 to 8,300 triangles, so their LOD 0
# is the pack's LOD 1 and their LOD 1 its LOD 2 reduced to 800.
P = "lilac_bush_pack_12_vars_lods_game_ready"
job("lp_lilac", P, "shrub", SHRUB, {"bark": ["Bark_mat"], "leaf": ["Brunches_mat"]},
    {"bark": {"colour": tex(P, "Bark_mat_baseColor.png"), "normal": tex(P, "Bark_mat_normal.png"),
              "rough": tex(P, "Bark_mat_metallicRoughness.png"), "rough_channel": 1},
     "leaf": {"colour": tex(P, "Brunches_mat_baseColor.png"), "normal": tex(P, "Brunches_mat_normal.png")}},
    [("lp_lilac_1", "bush 1", 350, ["Lilac_bush_1_LOD1_"], ["Lilac_bush_1_LOD2_"], {}),
     ("lp_lilac_2", "bush 2", 350, ["Lilac_bush_3_LOD1_"], ["Lilac_bush_3_LOD2_"], {}),
     ("lp_lilac_3", "small bush", 300, ["Lilac_small_bush_1_LOD0_"], ["Lilac_small_bush_1_LOD2_"], {})], 23, lod1_align=True, lod1_leaf="lod0")

# Cover c7, tall grass: the pack's "Grass tall high" (74 triangles) as LOD 0 and its cards thinned
# to 28 as LOD 1. The other five tall models are variations of the same cards (20 to 65 triangles);
# merged they would be 261 triangles, over the 74 of spec 3.4.
P = "grass_pack_lowpoly_game-ready"
job("lp_tall_grass", P, "grass", [74, 28], {"leaf": ["Tall_grass_Mat"]},
    {"leaf": {"colour": tex(P, "Tall_grass_Mat_baseColor.png"), "normal": tex(P, "Tall_grass_Mat_normal.png")}},
    [("lp_tall_grass", "", 0, ["Grass tall high_"], None, {})], "c7", leaf_max=1024)

# Cover c6, meadow herbs: one clump per cell, baked from the side by prep_card.py (clumps), cells in
# spec 3.4's order. The clovers lie flat, so they are seen from 35 degrees above.
D = "daisy_models_pack_realistic_optimized"
C = "clover_game_ready_lowpoly"
U = "undergrowth_pack_lowpoly_game-ready"
B = "broadleaf_plants_pack_gameready_lods"
card = {"name": "lp_meadow_herbs", "grid": [4, 2], "tile_px": 512, "cell_cards": [3, 2], "samples": 32,
        "clump_list": [
            {"file": os.path.join(PACKS, D, "scene.gltf"), "prefix": "Daisy_patch_small_1_LOD0_"},
            {"file": os.path.join(PACKS, C, "scene.gltf"), "prefix": "clover_2_flower_LOD0_", "elev_deg": 35},
            {"file": os.path.join(PACKS, C, "scene.gltf"), "prefix": "clover_2_LOD0_", "elev_deg": 35},
            {"file": os.path.join(PACKS, U, "scene.gltf"), "prefix": "Dandelion.003_"},
            {"file": os.path.join(PACKS, U, "scene.gltf"), "prefix": "Plantain.002_"},
            {"file": os.path.join(PACKS, U, "scene.gltf"), "prefix": "Lactuca.002_"},
            {"file": os.path.join(PACKS, B, "scene.gltf"), "prefix": "Broadleaf_plant_002_LOD0_"}]}
json.dump(card, open(os.path.join(OUT, "lp_meadow_herbs.card.json"), "w"), indent=1)
VARIANTS.append({"name": "lp_meadow_herbs", "cover": "c6", "kind": "meadow herbs", "variant": "", "weight": 0,
                 "pack": [D, C, U, B], "cells": 7})
json.dump(VARIANTS, open(os.path.join(OUT, "variants.json"), "w"), indent=1)
print("jobs written:", len(os.listdir(OUT)))
