"""The jobs of prep_scan_cover.py for cover kinds c8 to c11 (bracken, ferns, reeds, silver grass). Run by hand with -I:

  python3 -I scan_cover_jobs.py <src dir> <jobs dir>

<src dir> holds each of Paul's archives copied and unpacked into its own directory named after the
archive (~/.cache/the-unmapped/tools/v3d09-ferns/src/<archive stem>/). Writes <jobs dir>/<name>.json.
The choices and their reasons:

- The CC0 scans (ffishAsia-and-floraZia) are specimens, not plants: the autumn fern file holds two
  fronds, the holly fern one, the reeds and the silver grass one stem with its plume (and a leaf), each
  with a 1 cm scale cube (left out). The western bracken scan is three young crosiers (fiddleheads), not
  an open frond, and the tongue fern a creeping rhizome with leaves: neither is used.
- c8 bracken: the two autumn fern (Dryopteris) fronds, broad and triangular, on three bracken-shaped
  strips (an upright stipe, then a near-level blade): 24 and 12 triangles.
- c9 ferns: the frond of "fern grass 02" (its texture is one clean frond with alpha), the holly fern
  frond and the smaller autumn frond on six arching strips (36 triangles; LOD 1 four, 8).
- c10 reeds: stands composed from the common reed and Japanese reed scans and the Reed Plants Pack's
  five stalks, with copies of the silver grass scan's strap leaf as the stands' lower green mass (the
  reed scans carry one leaf each, so the first try read as brown plumes on bare stems), seen from the
  side, on four cards (8 triangles; LOD 1 two crossed, 4).
- c11 silver grass: fourteen copies of the scan's leaf leant outwards round six flowering stems, two
  seeds, on three crossed cards (6 and 4).
"""
import json, os, sys

SRC, OUT = sys.argv[1], sys.argv[2]
os.makedirs(OUT, exist_ok=True)


def p(*a):
    return os.path.join(SRC, *a)


AUTUMN = p("cc0-autumn-fern-dryopteris-erythrosora", "source", "QS1507-W24_combine_SCALED.gltf")
HOLLY = p("cc0-holly-fern-cyrtomium-sp", "source", "QS1330-W06-files1-1.gltf")
COMMON = p("cc0-common-reed-phragmites-australis", "source", "QS1594-W25-1-1.gltf")
JAPAN = p("cc0-japanese-reed-phragmites-japonicus", "source", "QS1599-W02-1-2.gltf")
SILVER = p("cc0-chinese-silver-grass-m-sinensis", "source", "QS1492-W03_combine_SCALED.gltf")
FERNGRASS = p("fern_grass_02", "textures", "Material_baseColor.png")
REEDPACK = p("reed_plants_pack", "scene.gltf")

LEAVES = {"file": SILVER, "objects": ["leaf"], "count": 12, "spread": 0.2, "height": [0.9, 1.3], "lean_deg": [3, 22]}
jobs = {
    "sc_bracken": {"mode": "fronds", "profile": "bracken", "grid": [2, 1], "fronds": [3, 3], "segments": [4, 2],
                   "cells": [{"file": AUTUMN, "objects": ["QS1507-W24-1-2.001"], "base_hint": [1, 0, -1]},
                             {"file": AUTUMN, "objects": ["QS1507-W24-2-1"], "base_hint": [-1, 0, -1]}]},
    "sc_ferns": {"mode": "fronds", "profile": "shuttle", "grid": [2, 2], "fronds": [6, 4], "segments": [3, 1],
                 "cells": [{"image": FERNGRASS, "base": "left"},
                           {"file": HOLLY, "base_hint": [1, 0, 0]},
                           {"file": AUTUMN, "objects": ["QS1507-W24-2-1"], "base_hint": [-1, 0, -1]}]},
    "sc_reeds": {"mode": "stems", "grid": [2, 2], "frame": 1.3, "cards": [4, 2],
                 "cells": [{"seed": 1, "parts": [{"file": COMMON, "count": 8, "spread": 0.2, "height": [0.8, 1.1], "lean_deg": [0, 7]}, LEAVES]},
                           {"seed": 2, "parts": [{"file": COMMON, "count": 5, "spread": 0.22, "height": [0.75, 1.1], "lean_deg": [0, 8]},
                                                 {"file": JAPAN, "count": 2, "spread": 0.22, "height": [0.6, 0.8], "lean_deg": [0, 8]}, LEAVES]},
                           {"seed": 3, "parts": [{"file": COMMON, "count": 7, "spread": 0.24, "height": [0.7, 1.05], "lean_deg": [0, 9]}, LEAVES]},
                           {"seed": 4, "parts": [{"file": REEDPACK, "objects": ["Object_%d" % a, "Object_%d" % (a + 1)], "count": 2,
                                                  "spread": 0.2, "height": [0.75, 1.05], "lean_deg": [0, 9]} for a in (4, 7, 10, 13, 16)] + [LEAVES]}]},
    "sc_silvergrass": {"mode": "stems", "grid": [2, 1], "frame": 1.5, "cards": [3, 2],
                       "cells": [{"seed": s, "parts": [{"file": SILVER, "objects": ["leaf"], "count": 14, "spread": 0.05, "height": [0.8, 1.1], "lean_deg": [5, 35]},
                                                       {"file": SILVER, "objects": ["flower1"], "count": 3, "spread": 0.07, "height": [0.9, 1.1], "lean_deg": [0, 12]},
                                                       {"file": SILVER, "objects": ["flower2"], "count": 3, "spread": 0.07, "height": [0.9, 1.1], "lean_deg": [0, 12]}]}
                                 for s in (1, 2)]},
}
for name, j in jobs.items():
    j["name"] = name
    j.setdefault("tile_px", 512)
    j.setdefault("samples", 32)
    json.dump(j, open(os.path.join(OUT, name + ".json"), "w"), indent=1)
print("jobs written:", sorted(jobs))
