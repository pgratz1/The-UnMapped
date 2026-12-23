"""The two measured shades of each model from LOD study tables (V3D-16 part 9). Run by hand with -I:

  python3 -I shades.py <out shades.tsv> <study.tsv> [<previous shades.tsv> [<older study.tsv> <older shades.tsv>]]
                       [--stamp <prep out dir>] [--bare <text>] [--max-step <factor>]

<study.tsv> is the table of a LOD study run (UNMAPPED_LOD_STUDY; gdext/README.md, "part 9") made with
the shades of <previous shades.tsv> in force (none: 1000 each). Per asset: lod1_shade is the previous
value times the mean crown luminance of LOD 0 over LOD 1's at the two LOD 0 to LOD 1 switch
distances (four sides each); card_shade the same for the impostor card at its two switch distances.
With an older study and its shades the step is a secant's: the luminance followed the shade by the
power seen between the two runs (held to 0.6 to 1; under 0.2 lod1_shade does not reach the model, which
has no leaves, and goes back to the older value; a step changes a shade by 35 % at most; the picture's tone curve and the light that does
not pass the albedo make it less than 1), and the ratio is raised to one over it. Both per mille, held to 300 to 3000, and written as asset, lod1_shade, card_shade. A value within
1.5 % of the previous one is left as it was. --stamp writes the two values into each asset's
prep.json of a prep folder (make_manifest.py then puts them into the manifest). --bare <text> (part
9b: "dead"): an asset whose name holds the text has no leaves, so its lod1_shade stays the previous one.
"""
import csv, json, math, os, sys

sys.dont_write_bytecode = True
args = [a for a in sys.argv[1:] if a not in ("--stamp", "--bare", "--max-step")]
max_step = 1.35
if "--max-step" in sys.argv:
    max_step = float(sys.argv[sys.argv.index("--max-step") + 1])
    args.remove(sys.argv[sys.argv.index("--max-step") + 1])
stamp = None
bare = None
if "--bare" in sys.argv:
    bare = sys.argv[sys.argv.index("--bare") + 1]
    args.remove(bare)
if "--stamp" in sys.argv:
    stamp = sys.argv[sys.argv.index("--stamp") + 1]
    args.remove(stamp)
out, study = args[0], args[1]
prev = {}
if len(args) > 2:
    for line in open(args[2]).read().splitlines()[1:]:
        n, a, b = line.split("\t")[:3]
        prev[n] = (int(a), int(b))
views = {}
for r in csv.DictReader(open(study), delimiter="\t"):
    views.setdefault((r["asset"], r["switch"], r["set"], r["heading"]), {})[r["state"]] = float(r["luma"])
sums = {}
for (asset, switch, _set, _h), v in views.items():
    other = "lod1" if switch == "near" else "impostor"
    if "lod0" in v and other in v and v[other] > 0:
        s = sums.setdefault(asset, {"lod1": [0.0, 0.0], "impostor": [0.0, 0.0]})[other]
        s[0] += v["lod0"]
        s[1] += v[other]
def ratios(path):
    views = {}
    for r in csv.DictReader(open(path), delimiter="\t"):
        views.setdefault((r["asset"], r["switch"], r["set"], r["heading"]), {})[r["state"]] = float(r["luma"])
    sums = {}
    for (asset, switch, _set, _h), v in views.items():
        other = "lod1" if switch == "near" else "impostor"
        if "lod0" in v and other in v and v[other] > 0:
            s = sums.setdefault(asset, {"lod1": [0.0, 0.0], "impostor": [0.0, 0.0]})[other]
            s[0] += v["lod0"]
            s[1] += v[other]
    return sums


older, older_shades = {}, {}
if len(args) > 4:
    older = ratios(args[3])
    for line in open(args[4]).read().splitlines()[1:]:
        n, a, b = line.split("\t")[:3]
        older_shades[n] = (int(a), int(b))
rows = []
for asset in sorted(sums):
    p = prev.get(asset, (1000, 1000))
    new = []
    for k, key in enumerate(("lod1", "impostor")):
        if key == "lod1" and bare and bare in asset:
            new.append(p[k])
            continue
        a, b = sums[asset][key]
        ratio = a / b if b > 0 else 1.0
        if asset in older and older[asset][key][1] > 0:
            a0, b0 = older[asset][key]
            s0 = older_shades.get(asset, (1000, 1000))[k]
            if abs(math.log(p[k] / s0)) > 0.02 and a0 > 0 and a > 0:
                # the card's (or LOD 1's) luminance over LOD 0's went from b0 / a0 to b / a as the shade went from s0 to p[k]
                power = math.log((b / a) / (b0 / a0)) / math.log(p[k] / s0)
                if key == "lod1" and power < 0.2:  # the shade does not reach this model (a dead tree has no leaves for lod1_shade)
                    new.append(s0)
                    continue
                ratio = ratio ** (1.0 / max(0.6, min(1.0, power)))
        ratio = max(1 / max_step, min(max_step, ratio))  # one step changes a shade by 35 % at most (--max-step)
        new.append(p[k] if abs(ratio - 1.0) < 0.015 else max(300, min(3000, round(p[k] * ratio))))
    rows.append((asset, new[0], new[1]))
with open(out, "w") as fh:
    fh.write("asset\tlod1_shade\tcard_shade\n")
    for r in rows:
        fh.write("%s\t%d\t%d\n" % r)
if stamp:
    for asset, a, b in rows:
        p = os.path.join(stamp, asset, "prep.json")
        if os.path.isfile(p):
            info = json.load(open(p))
            info["lod1_shade"], info["card_shade"] = a, b
            json.dump(info, open(p, "w"), indent=1)
print("shades:", len(rows), "assets,", out)
