"""Batch driver for phase B1 of the asset generation test: 30 props, up to three attempts each.

Every attempt is one concept image + one TRELLIS.2 mesh, recorded in <gen>/plan.json together with the
verdict given after looking at the concept and the 4-view preview. Each stage loads its model once,
skips finished outputs (resumable) and runs as one command:

  source tools/asset-test/env.sh && export HF_HUB_OFFLINE=1
  PY=$AT_TOOLS/envs/concept/bin/python          # any Python 3.11+ with Pillow
  $PY tools/asset-test/run_batch.py init         # plan.json: attempt 1 of every prop; adopts the bring-up runs
  $PY tools/asset-test/run_batch.py concept      # every missing concept image (FLUX.2 klein, concept env)
  $PY tools/asset-test/run_batch.py mesh         # every missing raw mesh at tier 512 + preview (trellis2 env)
  $PY tools/asset-test/run_batch.py judge <prop> <attempt> accept|reject [--reason R] --note "..."
  $PY tools/asset-test/run_batch.py retry        # adds the next attempt for each rejected prop (max three)
  $PY tools/asset-test/run_batch.py held1024     # tier 1024_cascade for the ten held props (comparison)
  $PY tools/asset-test/run_batch.py judge1024 <prop> better|same|worse|failed --note "..."
  $PY tools/asset-test/run_batch.py collect      # results.json, summary.txt, raw-contact.png, <prop>/prop.json

A retry keeps the concept and changes the mesh seed (42, 43, 44 ...) unless the rejection reason is
`bad concept`, in which case the concept seed changes (1001, 1002, ...) and the mesh seed stays.
"""
import argparse
import json
import os
import pathlib
import shutil
import statistics
import subprocess
import sys
import tomllib

HERE = pathlib.Path(__file__).resolve().parent
AT_TOOLS = pathlib.Path(os.environ.get("AT_TOOLS", pathlib.Path.home() / ".cache/the-unmapped/tools/asset-test"))
AT_OUT = pathlib.Path(os.environ.get("AT_OUT", pathlib.Path.home() / ".cache/the-unmapped/out/asset-test"))
GEN = AT_OUT / "gen"
PLAN = GEN / "plan.json"
MODEL = "klein"
TIER = "512"
MAX_ATTEMPTS = 3
REASONS = {"wrong shape", "melted detail", "bad texture", "broken geometry", "off style", "bad concept"}
KINDS = {  # acceptance by kind, as the brief asks
    "small held": ["wooden_tankard", "clay_jug", "wooden_bowl", "pewter_plate", "candlestick", "glass_bottle",
                   "iron_key", "bound_book", "smith_hammer", "tongs"],
    "furniture": ["stool", "bench", "trestle_table", "bed", "chest", "barrel", "crate", "market_stall", "hand_cart",
                  "quench_trough"],
    "metal": ["pewter_plate", "candlestick", "oil_lantern", "anvil", "smith_hammer", "tongs", "iron_sword",
              "iron_key", "scales", "wood_axe"],
    "cloth/soft": ["bed", "grain_sack", "bellows", "broom", "market_stall"],
    "thin/complex": ["tongs", "iron_key", "scales", "broom", "candlestick", "oil_lantern", "market_stall",
                     "hand_cart", "grindstone", "bellows", "iron_sword", "wood_axe"],
}


def props():
    return tomllib.loads((HERE / "props.toml").read_text())["prop"]


def load():
    return json.loads(PLAN.read_text())


def save(plan):
    PLAN.write_text(json.dumps(plan, indent=2))


def concept_stem(a):
    return f"concept-{MODEL}-s{a['concept_seed']}"


def mesh_stem(a, tier=TIER):
    return f"raw-{tier}-{concept_stem(a)}-s{a['mesh_seed']}"


def cmd_init(_):
    GEN.mkdir(parents=True, exist_ok=True)
    if PLAN.exists():
        raise SystemExit(f"{PLAN} exists")
    plan = {"model": MODEL, "tier": TIER, "props": {}, "held1024": {}, "notes": {}}
    for p in props():
        plan["props"][p["id"]] = {"attempts": [{"n": 1, "concept_seed": 1001, "mesh_seed": 42, "verdict": None,
                                                "reason": None, "note": None}]}
        d = GEN / p["id"]
        d.mkdir(exist_ok=True)
        b = AT_OUT / "bringup" / p["id"]
        if (b / "raw-512-s42.glb").exists():  # the bring-up run is attempt 1 of this prop
            for f in ("concept-klein-s1001.png", "concept-klein-s1001.json", "nobg-concept-klein-s1001.png"):
                shutil.copy2(b / f, d / f)
            stem = "raw-512-concept-klein-s1001-s42"
            shutil.copy2(b / "raw-512-s42.glb", d / f"{stem}.glb")
            shutil.copy2(b / "raw-512-s42-preview.png", d / f"{stem}-preview.png")
            meta = json.loads((b / "raw-512-s42.json").read_text())
            meta["adopted_from_bringup"] = str(b)
            meta["glb"] = str(d / f"{stem}.glb")
            (d / f"{stem}.json").write_text(json.dumps(meta, indent=2))
    save(plan)
    print(f"wrote {PLAN}")


def run(cmd, log):
    print(" ".join(map(str, cmd)), "->", log, flush=True)
    with open(log, "a") as f:
        r = subprocess.run(list(map(str, cmd)), stdout=f, stderr=subprocess.STDOUT)
    print(f"exit {r.returncode}")
    return r.returncode


def cmd_concept(_):
    plan = load()
    jobs = [{"prop": pid, "seed": a["concept_seed"], "out": str(GEN), **({"subject": a["subject"]} if a.get("subject") else {})}
            for pid, e in plan["props"].items() for a in e["attempts"]
            if not (GEN / pid / f"{concept_stem(a)}.png").exists()]
    seen, uniq = set(), []
    for j in jobs:
        if (j["prop"], j["seed"]) not in seen:
            seen.add((j["prop"], j["seed"]))
            uniq.append(j)
    print(f"{len(uniq)} concept images to make")
    if not uniq:
        return
    jf = GEN / "jobs-concept.json"
    jf.write_text(json.dumps(uniq, indent=2))
    (GEN / "logs").mkdir(exist_ok=True)
    sys.exit(run([AT_TOOLS / "envs/concept/bin/python", HERE / "gen_concept.py", "--model", MODEL, "--jobs", jf],
                 GEN / "logs/concept.log"))


def mesh_jobs(pairs, tier):
    return [{"prop": pid, "concept": concept_stem(a), "seed": a["mesh_seed"], "tier": tier, "out": str(GEN)}
            for pid, a in pairs if not (GEN / pid / f"{mesh_stem(a, tier)}.json").exists()]


def run_mesh(jobs, name, extra=()):
    print(f"{len(jobs)} meshes to make")
    if not jobs:
        return 0
    jf = GEN / f"jobs-{name}.json"
    jf.write_text(json.dumps(jobs, indent=2))
    (GEN / "logs").mkdir(exist_ok=True)
    return run([AT_TOOLS / "envs/trellis2/bin/python", HERE / "gen_mesh.py", "--jobs", jf, *extra], GEN / f"logs/{name}.log")


def cmd_mesh(_):
    plan = load()
    pairs = [(pid, a) for pid, e in plan["props"].items() for a in e["attempts"]
             if (GEN / pid / f"{concept_stem(a)}.png").exists()]
    sys.exit(run_mesh(mesh_jobs(pairs, TIER), "mesh-512"))


def chosen(e):
    acc = [a for a in e["attempts"] if a["verdict"] == "accept"]
    return acc[0] if acc else e["attempts"][-1]


def cmd_held1024(a):
    plan = load()
    held = [p["id"] for p in props() if p["held"]]
    pairs = [(pid, chosen(plan["props"][pid])) for pid in held]
    extra = ["--max-num-tokens", str(a.max_num_tokens)] if a.max_num_tokens else []
    jobs = mesh_jobs(pairs, "1024_cascade")
    if not a.isolate:
        sys.exit(run_mesh(jobs, "mesh-1024", extra))
    # one process per job: a CUDA out-of-memory inside CuMesh can leave the context unusable, which made
    # the next prop in the same process fail at its first allocation
    rc = 0
    for j in jobs:
        rc |= run_mesh([j], "mesh-1024", extra)
    sys.exit(rc)


def cmd_judge(a):
    plan = load()
    at = plan["props"][a.prop]["attempts"][a.attempt - 1]
    if a.verdict == "reject" and a.reason not in REASONS:
        raise SystemExit(f"reason must be one of {sorted(REASONS)}")
    at.update(verdict=a.verdict, reason=a.reason if a.verdict == "reject" else None, note=a.note)
    if a.also:
        at["also"] = a.also
    if a.retry:
        at["retry"] = a.retry
    if a.subject:
        at["next_subject"] = a.subject
    save(plan)


def cmd_judge1024(a):
    plan = load()
    plan["held1024"][a.prop] = {"verdict": a.verdict, "note": a.note}
    save(plan)


def cmd_retry(_):
    plan = load()
    added = []
    for pid, e in plan["props"].items():
        last = e["attempts"][-1]
        if last["verdict"] != "reject" or len(e["attempts"]) >= MAX_ATTEMPTS:
            continue
        cs = {x["concept_seed"] for x in e["attempts"]}
        ms = {x["mesh_seed"] for x in e["attempts"]}
        if last.get("retry", "concept" if last["reason"] == "bad concept" else "mesh") == "concept":
            nxt = {"concept_seed": max(cs) + 1, "mesh_seed": last["mesh_seed"]}
        else:
            nxt = {"concept_seed": last["concept_seed"], "mesh_seed": max(ms) + 1}
        subj = last.get("next_subject") or (last.get("subject") if nxt["concept_seed"] == last["concept_seed"] else None)
        if last.get("next_subject") is None and last.get("subject"):
            subj = last["subject"]  # a changed subject stays changed
        if subj:
            nxt["subject"] = subj
        e["attempts"].append({"n": len(e["attempts"]) + 1, **nxt, "verdict": None, "reason": None, "note": None})
        added.append(f"{pid}#{len(e['attempts'])}")
    save(plan)
    print("added:", " ".join(added) or "none")


def times(pid, a, tier=TIER):
    t = {}
    cj = GEN / pid / f"{concept_stem(a)}.json"
    if cj.exists():
        t["concept"] = json.loads(cj.read_text())["generate_seconds"]
    mj = GEN / pid / f"{mesh_stem(a, tier)}.json"
    if mj.exists():
        m = json.loads(mj.read_text())
        s = m["seconds"]
        t.update(background_removal=s["background_removal"], generate=s["trellis2_generate"],
                 export=s["glb_export"], preview=s.get("preview"))
        t["peak_gpu_mib"] = m["gpu_whole_device_mib"]["peak_sampled"]
        t["faces"] = m.get("faces")
        t["export_note"] = m.get("export_note")
    elif (GEN / pid / f"{mesh_stem(a, tier)}-error.json").exists():
        t["error"] = json.loads((GEN / pid / f"{mesh_stem(a, tier)}-error.json").read_text())["error"]
    return t


def cost(t):
    return sum(t.get(k) or 0 for k in ("concept", "background_removal", "generate", "export"))


def cmd_collect(_):
    from PIL import Image, ImageDraw, ImageFont
    plan = load()
    meta = {p["id"]: p for p in props()}
    res = {"model": MODEL, "concept_model": "black-forest-labs/FLUX.2-klein-4B", "tier": TIER, "props": [],
           "held1024": [], "notes": plan.get("notes", {})}
    for pid, e in plan["props"].items():
        atts = []
        for a in e["attempts"]:
            atts.append({**a, "concept": concept_stem(a), "mesh": mesh_stem(a), "seconds": times(pid, a)})
        acc = next((x["n"] for x in atts if x["verdict"] == "accept"), None)
        row = {"prop": pid, "name": meta[pid]["name"], "held": meta[pid]["held"], "class": meta[pid]["class"],
               "attempts": atts, "accepted_attempt": acc,
               "seconds_to_accept": round(sum(cost(x["seconds"]) for x in atts[:acc]), 1) if acc else None,
               "seconds_all_attempts": round(sum(cost(x["seconds"]) for x in atts), 1)}
        res["props"].append(row)
        (GEN / pid / "prop.json").write_text(json.dumps(row, indent=2))
    for pid, v in plan.get("held1024", {}).items():
        a = chosen(plan["props"][pid])
        res["held1024"].append({"prop": pid, "concept": concept_stem(a), "mesh_seed": a["mesh_seed"],
                                "mesh": mesh_stem(a, "1024_cascade"), "seconds": times(pid, a, "1024_cascade"),
                                "compare_512": times(pid, a), **v})
    (GEN / "results.json").write_text(json.dumps(res, indent=2))

    rows = res["props"]
    n = len(rows)
    first = sum(1 for r in rows if r["accepted_attempt"] == 1)
    within = sum(1 for r in rows if r["accepted_attempt"])
    med = statistics.median([r["seconds_to_accept"] for r in rows if r["accepted_attempt"]]) if within else None
    L = ["Asset generation test, phase B1: raw meshes (FLUX.2 klein 4B concept -> BiRefNet -> TRELLIS.2 tier 512)",
         "", f"{'prop':16} {'held':4} {'class':9} attempts  verdicts (seeds c=concept m=mesh)", "-" * 100]
    for r in rows:
        v = "; ".join(f"#{x['n']} c{x['concept_seed']} m{x['mesh_seed']} "
                      f"{'ACCEPT' if x['verdict'] == 'accept' else ('reject: ' + str(x['reason']))}"
                      for x in r["attempts"])
        L.append(f"{r['prop']:16} {'yes' if r['held'] else '':4} {r['class']:9} {len(r['attempts']):^8}  {v}")
    L += ["", f"Accepted at the first attempt: {first}/{n} ({100 * first / n:.0f}%)",
          f"Accepted within three attempts: {within}/{n} ({100 * within / n:.0f}%)",
          f"Median time per accepted prop, failed attempts included (concept + bg removal + generate + export, "
          f"model loading excluded): {med:.0f} s" if med else "No prop accepted",
          f"Total GPU time all attempts: {sum(r['seconds_all_attempts'] for r in rows) / 60:.1f} min "
          f"over {sum(len(r['attempts']) for r in rows)} attempts", "", "Acceptance by kind (props may be in several kinds):"]
    for k, ids in KINDS.items():
        rr = [r for r in rows if r["prop"] in ids]
        a1 = sum(1 for r in rr if r["accepted_attempt"] == 1)
        a3 = sum(1 for r in rr if r["accepted_attempt"])
        L.append(f"  {k:13} {len(rr):2} props: first attempt {a1}, within three {a3}")
    rej = {}
    for r in rows:
        for x in r["attempts"]:
            if x["verdict"] == "reject":
                rej[x["reason"]] = rej.get(x["reason"], 0) + 1
    L += ["", "Rejection reasons over all attempts: " + ", ".join(f"{k} {v}" for k, v in sorted(rej.items(), key=lambda t: -t[1]))]
    if res["held1024"]:
        L += ["", "Tier 1024_cascade on the ten held props (one attempt each, same concept and mesh seed):",
              f"  {'prop':14} {'gen 512':>8} {'gen 1024':>9} {'exp 512':>8} {'exp 1024':>9} {'peak MiB':>9}  verdict  note"]
        for h in res["held1024"]:
            s, c = h["seconds"], h["compare_512"]
            L.append(f"  {h['prop']:14} {c.get('generate', 0):8.0f} {s.get('generate', 0):9.0f} "
                     f"{c.get('export', 0):8.0f} {s.get('export', 0):9.0f} {s.get('peak_gpu_mib', 0):9}  "
                     f"{h['verdict']:7}  {h['note']}")
    for k, v in plan.get("notes", {}).items():
        L += ["", f"{k}:", v]
    L += ["", "Per-attempt notes:"]
    for r in rows:
        for x in r["attempts"]:
            L.append(f"  {r['prop']} #{x['n']}: {x['note']}")
    (GEN / "summary.txt").write_text("\n".join(L) + "\n")

    # contact image: view 0 (top-left quarter) of the chosen attempt's preview
    cell, cols = 300, 6
    font = None
    for f in ("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "/usr/share/fonts/TTF/DejaVuSans.ttf"):
        if pathlib.Path(f).exists():
            font = ImageFont.truetype(f, 15)
    font = font or ImageFont.load_default()
    sheet = Image.new("RGB", (cols * cell, -(-n // cols) * (cell + 22)), (40, 40, 40))
    dr = ImageDraw.Draw(sheet)
    for i, r in enumerate(rows):
        e = plan["props"][r["prop"]]
        a = chosen(e)
        pv = GEN / r["prop"] / f"{mesh_stem(a)}-preview.png"
        x, y = (i % cols) * cell, (i // cols) * (cell + 22)
        if pv.exists():
            im = Image.open(pv)
            q = im.crop((0, 0, im.width // 2, im.height // 2)).resize((cell, cell))
            sheet.paste(q, (x, y + 22))
        tag = f"accepted #{a['n']}" if a["verdict"] == "accept" else f"not accepted ({len(e['attempts'])})"
        dr.text((x + 4, y + 3), f"{r['prop']}: {tag}", fill=(255, 255, 255) if a["verdict"] == "accept"
                else (255, 140, 120), font=font)
    sheet.save(GEN / "raw-contact.png")
    print("\n".join(L[-0:8]))
    print(f"wrote {GEN / 'results.json'}, summary.txt, raw-contact.png")


def main():
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)
    for c in ("init", "concept", "mesh", "retry", "collect"):
        sub.add_parser(c)
    h = sub.add_parser("held1024")
    h.add_argument("--max-num-tokens", type=int, help="passed to gen_mesh.py (retry of out-of-memory cases)")
    h.add_argument("--isolate", action="store_true", help="run each job in its own process")
    j = sub.add_parser("judge")
    j.add_argument("prop")
    j.add_argument("attempt", type=int)
    j.add_argument("verdict", choices=["accept", "reject"])
    j.add_argument("--reason")
    j.add_argument("--also", help="secondary faults, free text")
    j.add_argument("--note", required=True)
    j.add_argument("--retry", choices=["concept", "mesh"], help="what the next attempt changes (default from reason)")
    j.add_argument("--subject", help="subject phrase for the next attempt's concept (recorded change)")
    k = sub.add_parser("judge1024")
    k.add_argument("prop")
    k.add_argument("verdict", choices=["better", "same", "worse", "failed"])
    k.add_argument("--note", required=True)
    a = ap.parse_args()
    globals()[f"cmd_{a.cmd}"](a)


if __name__ == "__main__":
    main()
