#!/usr/bin/env python3
"""Run cleanup.py over every generated prop, then (optionally) the Godot captures.

  python3 -I cleanup_all.py [--gen DIR] [--out DIR] [--only id,id] [--all] [--jobs N] [--capture]

Input per prop: <gen>/<prop>/raw-512-*.glb. With <gen>/plan.json readable, the mesh of the attempt
marked "accept" is used (file raw-<tier>-concept-<model>-s<concept seed>-s<mesh seed>.glb), else
the last attempt (labelled "not accepted"); --all takes the newest raw GLB of every prop. Props
with no raw GLB are skipped. Comparison outputs: <prop>_1024 for every held prop with a
1024_cascade raw GLB, and <prop>_t3500 (LOD0 at 3,500 triangles) for COMPARE_TRIS. Output: <out>/<prop>/ (see cleanup.py), <out>/summary.json and <out>/summary.tsv, with
every failure recorded. Defaults: --gen $AT_OUT/gen, --out $AT_OUT/clean.
"""
import argparse, glob, json, os, subprocess, sys, time, tomllib
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
AT_OUT = os.environ.get("AT_OUT", os.path.expanduser("~/.cache/the-unmapped/out/asset-test"))
BLENDER = os.environ.get("BLENDER", os.path.expanduser("~/.cache/the-unmapped/tools/blender-4.5.16/blender"))

ap = argparse.ArgumentParser()
ap.add_argument("--gen", default=os.path.join(AT_OUT, "gen"))
ap.add_argument("--out", default=os.path.join(AT_OUT, "clean"))
ap.add_argument("--only", default="")
ap.add_argument("--all", action="store_true", help="ignore verdicts: newest raw GLB of every prop")
ap.add_argument("--jobs", type=int, default=6)
ap.add_argument("--no-variants", action="store_true", help="skip the _1024 and _t3500 comparison outputs")
ap.add_argument("--capture", action="store_true", help="run godot_capture.sh afterwards")
a = ap.parse_args()

props = tomllib.load(open(os.path.join(HERE, "props.toml"), "rb"))["prop"]
only = set(filter(None, a.only.split(",")))
try:
    plan = json.load(open(os.path.join(a.gen, "plan.json")))["props"]
except (OSError, ValueError, KeyError):
    plan = {}


def pick(pid):
    d = os.path.join(a.gen, pid)
    glbs = sorted(glob.glob(os.path.join(d, "raw-*.glb")), key=os.path.getmtime)
    glbs = [g for g in glbs if os.path.basename(g).startswith("raw-512-") and not g.endswith("-preview.glb")]
    if not glbs:
        return None, "no raw GLB"
    if not a.all and pid in plan:
        atts = plan[pid].get("attempts", [])
        acc = [t for t in atts if t.get("verdict") == "accept"]
        t, why = (acc[-1], "accepted") if acc else (atts[-1], "not accepted")
        cs, ms = t.get("concept_seed"), t.get("mesh_seed")
        hit = [g for g in glbs if f"-s{cs}-s{ms}.glb" in os.path.basename(g)]
        if hit:
            return hit[-1], why
        return glbs[-1], why + " (file not matched by seeds: newest used)"
    return glbs[-1], "newest (no verdict)"


COMPARE_TRIS = {"clay_jug": 3500, "wooden_tankard": 3500, "wooden_bowl": 3500}


def run(pid, inp, why, name=None, extra=()):
    name = name or pid
    out = os.path.join(a.out, name)
    os.makedirs(out, exist_ok=True)
    logf = os.path.join(out, "cleanup.log")
    t = time.time()
    with open(logf, "w") as lf:
        r = subprocess.run([BLENDER, "-b", "--factory-startup", "--python", os.path.join(HERE, "cleanup.py"),
                            "--", "--in", inp, "--out", out, "--prop", pid, "--name", name, *extra],
                           stdout=lf, stderr=subprocess.STDOUT)
    rec = {"name": name, "prop": pid, "input": inp, "picked": why, "exit": r.returncode,
           "seconds": round(time.time() - t, 1)}
    js = os.path.join(out, name + ".json")
    if r.returncode == 0 and os.path.exists(js) and os.path.getmtime(js) >= t:
        rec["result"] = json.load(open(js))
    else:
        err = [l.strip() for l in open(logf, errors="replace") if "FAILED" in l or "Error" in l][-3:]
        rec["error"] = err or ["no result written"]
    print(f"{name}: {'ok' if 'result' in rec else 'FAILED'} {rec['seconds']} s ({why})", flush=True)
    return rec


T0 = time.time()
todo, skipped, labels = [], [], {}
for pr in props:
    pid = pr["id"]
    if only and pid not in only:
        continue
    inp, why = pick(pid)
    if not inp:
        skipped.append((pid, None, why))
        continue
    labels[pid] = "accepted" if why.startswith("accepted") else "not accepted"
    todo.append((pid, inp, why, pid, ()))
    if a.no_variants:
        continue
    if pr.get("held"):
        big = [g for g in sorted(glob.glob(os.path.join(a.gen, pid, "raw-1024_cascade-*.glb")))
               if not g.endswith("-preview.glb")]
        if big:
            todo.append((pid, big[-1], "1024_cascade, same concept and seeds", pid + "_1024", ()))
            labels[pid + "_1024"] = "1024_cascade"
        else:
            skipped.append((pid + "_1024", None, "no 1024_cascade raw GLB (generation failed)"))
    if pid in COMPARE_TRIS:
        n = COMPARE_TRIS[pid]
        todo.append((pid, inp, f"{why}; LOD0 at {n} triangles", f"{pid}_t{n}", ("--tris", str(n))))
        labels[f"{pid}_t{n}"] = f"{n} triangles"
# longest first: the 1024 meshes and furniture
todo.sort(key=lambda x: -os.path.getsize(x[1]))
with ThreadPoolExecutor(max_workers=max(1, a.jobs)) as ex:
    recs = list(ex.map(lambda x: run(*x), todo))
order = {p["id"]: i for i, p in enumerate(props)}
recs.sort(key=lambda r: (order.get(r["prop"], 99), r["name"]))
summary = {"wall_seconds_total": round(time.time() - T0, 1), "jobs": a.jobs, "runs": recs,
           "skipped": [{"prop": p, "why": w} for p, _i, w in skipped]}
json.dump(labels, open(os.path.join(a.out, "labels.json"), "w"), indent=1)
os.makedirs(a.out, exist_ok=True)
json.dump(summary, open(os.path.join(a.out, "summary.json"), "w"), indent=1)
with open(os.path.join(a.out, "summary.tsv"), "w") as f:
    f.write("prop\tstatus\tLOD0\tLOD1\tLOD2\ttex\trgba8_MB\tvram_MB\thulls\tuv_used\tblack_in_islands\tseconds\n")
    for r in recs:
        res = r.get("result")
        if not res:
            f.write(f"{r['name']}\tFAILED: {' | '.join(r['error'])}\n")
            continue
        t, m = res["triangles"], res["texture_memory_bytes"]
        f.write(f"{r['name']}\tok\t{t['LOD0']}\t{t['LOD1']}\t{t['LOD2']}\t{res['textures']['size']}\t"
                f"{m['rgba8_mipmapped'] / 2**20:.1f}\t{m['vram_bc1_bc5_bc1'] / 2**20:.2f}\t{res['collision_shapes']}\t"
                f"{res['bake_lod0']['uv_used_share']}\t{res['bake_lod0']['black_texel_share_in_islands']}\t{res['wall_seconds']}\n")
print(f"wall {summary['wall_seconds_total']} s; done: {sum('result' in r for r in recs)} ok, {sum('result' not in r for r in recs)} failed, {len(skipped)} skipped")
if a.capture:
    subprocess.run(["sh", os.path.join(HERE, "godot_capture.sh")], check=False)
