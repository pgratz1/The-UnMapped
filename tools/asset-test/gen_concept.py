"""Concept images for the asset generation test.

Runs in the `concept` env (setup_env.sh). One image per prop from the fixed template in props.toml.
Writes <out>/<prop id>/concept-<model>-s<seed>.png and a JSON beside it with prompt, seed, model
revision, timings and peak GPU memory.

  source tools/asset-test/env.sh
  $AT_TOOLS/envs/concept/bin/python tools/asset-test/gen_concept.py --model zimage --props barrel wooden_tankard
"""
import argparse
import json
import pathlib
import time
import tomllib

import torch

MODELS = {
    # name: (repo, revision, pipeline class, call kwargs)
    "zimage": ("Tongyi-MAI/Z-Image-Turbo", "f332072aa78be7aecdf3ee76d5c247082da564a6", "ZImagePipeline",
               {"num_inference_steps": 9, "guidance_scale": 0.0}),
    "klein": ("black-forest-labs/FLUX.2-klein-4B", "e7b7dc27f91deacad38e78976d1f2b499d76a294", "Flux2KleinPipeline",
              {"num_inference_steps": 4, "guidance_scale": 1.0}),
}


def main():
    here = pathlib.Path(__file__).resolve().parent
    ap = argparse.ArgumentParser()
    ap.add_argument("--model", choices=MODELS, default="zimage")
    ap.add_argument("--props", nargs="*", help="prop ids (default: all)")
    ap.add_argument("--seed", type=int, help="override the template seed")
    ap.add_argument("--attempt", type=int, default=0, help="added to the seed for a re-roll")
    ap.add_argument("--out", default=str(pathlib.Path.home() / ".cache/the-unmapped/out/asset-test/bringup"))
    ap.add_argument("--jobs", help="JSON file: list of {prop, seed, out}; overrides --props/--seed/--out. "
                    "A job whose image already exists is skipped (resumable).")
    ap.add_argument("--offload", choices=["none", "model"], default="model",
                    help="model: diffusers model CPU offload (text encoder and DiT take turns on the GPU)")
    args = ap.parse_args()

    cfg = tomllib.loads((here / "props.toml").read_text())
    tpl = cfg["prompt"]
    by_id = {p["id"]: p for p in cfg["prop"]}
    base_seed = (args.seed if args.seed is not None else tpl["seed"]) + args.attempt
    if args.jobs:
        jobs = [({**by_id[j["prop"]], **({"subject": j["subject"]} if j.get("subject") else {})},
                 int(j["seed"]), pathlib.Path(j["out"])) for j in json.loads(pathlib.Path(args.jobs).read_text())]
    else:
        props = [p for p in cfg["prop"] if not args.props or p["id"] in args.props]
        if args.props and len(props) != len(args.props):
            raise SystemExit(f"unknown prop id in {args.props}")
        jobs = [(p, base_seed, pathlib.Path(args.out)) for p in props]
    jobs = [j for j in jobs if not (j[2] / j[0]["id"] / f"concept-{args.model}-s{j[1]}.png").exists()]
    if not jobs:
        print("nothing to do")
        return

    repo, rev, cls_name, call_kw = MODELS[args.model]
    import diffusers
    cls = getattr(diffusers, cls_name)
    t0 = time.perf_counter()
    pipe = cls.from_pretrained(repo, revision=rev, torch_dtype=torch.bfloat16)
    if args.offload == "model":
        pipe.enable_model_cpu_offload()
    else:
        pipe.to("cuda")
    load_s = time.perf_counter() - t0

    for p, seed, out in jobs:
        prompt = tpl["template"].format(subject=p["subject"])
        torch.cuda.reset_peak_memory_stats()
        t1 = time.perf_counter()
        gen = torch.Generator("cpu").manual_seed(seed)
        image = pipe(prompt=prompt, width=tpl["width"], height=tpl["height"], generator=gen, **call_kw).images[0]
        torch.cuda.synchronize()
        gen_s = time.perf_counter() - t1
        d = out / p["id"]
        d.mkdir(parents=True, exist_ok=True)
        stem = f"concept-{args.model}-s{seed}"
        image.save(d / f"{stem}.png")
        meta = {
            "prop": p["id"], "model": repo, "revision": rev, "pipeline": cls_name,
            "diffusers": diffusers.__version__, "torch": torch.__version__,
            "prompt": prompt, "subject": p["subject"], "subject_changed": p["subject"] != by_id[p["id"]]["subject"], "negative_prompt_used": False, "seed": seed,
            "width": tpl["width"], "height": tpl["height"], **call_kw, "offload": args.offload,
            "load_seconds": round(load_s, 2), "generate_seconds": round(gen_s, 2),
            "peak_vram_allocated_mib": round(torch.cuda.max_memory_allocated() / 2**20),
            "peak_vram_reserved_mib": round(torch.cuda.max_memory_reserved() / 2**20),
        }
        (d / f"{stem}.json").write_text(json.dumps(meta, indent=2))
        print(f"{p['id']}: {gen_s:.1f} s, peak {meta['peak_vram_allocated_mib']} MiB -> {d / stem}.png", flush=True)


if __name__ == "__main__":
    main()
