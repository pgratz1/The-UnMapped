#!/usr/bin/env python3
"""Run cleanup.py over every generated prop, then (optionally) the Godot captures.

  python3 -I cleanup_all.py [--gen DIR] [--out DIR] [--only id,id] [--all] [--jobs N] [--capture]

Input per prop: <gen>/<prop>/raw-*.glb. With <gen>/plan.json readable, the mesh of the attempt
marked "accept" is used (file raw-<tier>-concept-<model>-s<concept seed>-s<mesh seed>.glb);
--all, or a prop without verdicts, takes the newest raw GLB instead. Props with no raw GLB are
skipped. Output: <out>/<prop>/ (see cleanup.py), <out>/summary.json and <out>/summary.tsv, with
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
ap.add_argument("--jobs", type=int, default=2)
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
    glbs = [g for g in glbs if not g.endswith("-preview.glb")]
    if not glbs:
        return None, "no raw GLB"
    if not a.all and pid in plan:
        acc = [t for t in plan[pid].get("attempts", []) if t.get("verdict") == "accept"]
        if not acc:
            return None, "no accepted attempt"
        t = acc[-1]
        cs, ms = t.get("concept_seed"), t.get("mesh_seed")
        hit = [g for g in glbs if f"-s{cs}-s{ms}.glb" in os.path.basename(g)]
        if hit:
            return hit[-1], "accepted"
        return glbs[-1], "accepted (file not matched by seeds: newest used)"
    return glbs[-1], "newest (no verdict)"


def run(pid, inp, why):
    out = os.path.join(a.out, pid)
    os.makedirs(out, exist_ok=True)
    logf = os.path.join(out, "cleanup.log")
    t = time.time()
    with open(logf, "w") as lf:
        r = subprocess.run([BLENDER, "-b", "--factory-startup", "--python", os.path.join(HERE, "cleanup.py"),
                            "--", "--in", inp, "--out", out, "--prop", pid], stdout=lf, stderr=subprocess.STDOUT)
    rec = {"prop": pid, "input": inp, "picked": why, "exit": r.returncode, "seconds": round(time.time() - t, 1)}
    js = os.path.join(out, pid + ".json")
    if r.returncode == 0 and os.path.exists(js) and os.path.getmtime(js) >= t:
        rec["result"] = json.load(open(js))
    else:
        err = [l.strip() for l in open(logf, errors="replace") if "FAILED" in l or "Error" in l][-3:]
        rec["error"] = err or ["no result written"]
    print(f"{pid}: {'ok' if 'result' in rec else 'FAILED'} {rec['seconds']} s ({why})", flush=True)
    return rec


todo, skipped = [], []
for pr in props:
    pid = pr["id"]
    if only and pid not in only:
        continue
    inp, why = pick(pid)
    (todo if inp else skipped).append((pid, inp, why))
with ThreadPoolExecutor(max_workers=max(1, a.jobs)) as ex:
    recs = list(ex.map(lambda x: run(*x), todo))
summary = {"runs": recs, "skipped": [{"prop": p, "why": w} for p, _i, w in skipped]}
os.makedirs(a.out, exist_ok=True)
json.dump(summary, open(os.path.join(a.out, "summary.json"), "w"), indent=1)
with open(os.path.join(a.out, "summary.tsv"), "w") as f:
    f.write("prop\tstatus\tLOD0\tLOD1\tLOD2\ttex\trgba8_MB\tvram_MB\thulls\tuv_used\tblack_in_islands\tseconds\n")
    for r in recs:
        res = r.get("result")
        if not res:
            f.write(f"{r['prop']}\tFAILED: {' | '.join(r['error'])}\n")
            continue
        t, m = res["triangles"], res["texture_memory_bytes"]
        f.write(f"{r['prop']}\tok\t{t['LOD0']}\t{t['LOD1']}\t{t['LOD2']}\t{res['textures']['size']}\t"
                f"{m['rgba8_mipmapped'] / 2**20:.1f}\t{m['vram_bc1_bc5_bc1'] / 2**20:.2f}\t{res['collision_shapes']}\t"
                f"{res['uv_used_share']}\t{res['black_texel_share_in_islands']}\t{res['wall_seconds']}\n")
print(f"done: {sum('result' in r for r in recs)} ok, {sum('result' not in r for r in recs)} failed, {len(skipped)} skipped")
if a.capture:
    subprocess.run(["sh", os.path.join(HERE, "godot_capture.sh")], check=False)
