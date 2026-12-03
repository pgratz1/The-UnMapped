"""Concept image -> background removed -> TRELLIS.2 -> raw GLB with PBR textures, plus a 4-view preview.

Runs in the `trellis2` env (setup_env.sh). Reads <out>/<prop>/concept-<model>-s<seed>.png from
gen_concept.py and writes beside it:
  nobg-...png        the concept with the background removed (BiRefNet, MIT)
  raw-<tier>-s<seed>.glb, .json (per-step timings, peak GPU memory, configuration), -preview.png

  source tools/asset-test/env.sh
  $AT_TOOLS/envs/trellis2/bin/python tools/asset-test/gen_mesh.py --props barrel wooden_tankard --tier 512

The official pipeline.json names briaai/RMBG-2.0 (non-commercial, gated) and the gated
facebook/dinov3-vitl16-pretrain-lvd1689m. This script loads the pipeline from a local copy of
pipeline.json in which the remover is ZhengPeng7/BiRefNet and the image encoder is the DINOv3
ViT-L/16 converted from timm's copy by convert_dinov3.py. Nothing else in the pipeline changes.
"""
import argparse
import json
import os
import pathlib
import subprocess
import sys
import threading
import time

os.environ.setdefault("OPENCV_IO_ENABLE_OPENEXR", "1")
os.environ.setdefault("PYTORCH_CUDA_ALLOC_CONF", "expandable_segments:True")
os.environ.setdefault("ATTN_BACKEND", "flash_attn")

HERE = pathlib.Path(__file__).resolve().parent
AT_TOOLS = pathlib.Path(os.environ["AT_TOOLS"])
TRELLIS_SRC = AT_TOOLS / "src/TRELLIS.2"
sys.path.insert(0, str(TRELLIS_SRC))

REVS = {
    "microsoft/TRELLIS.2-4B": "af44b45f2e35a493886929c6d786e563ec68364d",
    "microsoft/TRELLIS-image-large": "25e0d31ffbebe4b5a97464dd851910efc3002d96",
    "ZhengPeng7/BiRefNet": "e2bf8e4460fc8fa32bba5ea4d94b3233d367b0e4",
}
TIERS = ["512", "1024", "1024_cascade", "1536_cascade"]


class GpuSampler:
    """Samples whole-GPU memory use with nvidia-smi every 0.2 s (includes other processes' baseline)."""

    def __init__(self):
        self.peak = 0
        self.baseline = self._read()
        self._stop = threading.Event()
        self._t = threading.Thread(target=self._run, daemon=True)

    @staticmethod
    def _read():
        out = subprocess.run(["nvidia-smi", "--query-gpu=memory.used", "--format=csv,noheader,nounits"],
                             capture_output=True, text=True).stdout
        return int(out.split()[0])

    def _run(self):
        while not self._stop.is_set():
            self.peak = max(self.peak, self._read())
            self._stop.wait(0.2)

    def __enter__(self):
        self._t.start()
        return self

    def __exit__(self, *a):
        self._stop.set()
        self._t.join()


def local_pipeline_dir():
    from huggingface_hub import snapshot_download
    t2 = pathlib.Path(snapshot_download("microsoft/TRELLIS.2-4B", revision=REVS["microsoft/TRELLIS.2-4B"]))
    t1 = pathlib.Path(snapshot_download("microsoft/TRELLIS-image-large", revision=REVS["microsoft/TRELLIS-image-large"],
                                        allow_patterns=["ckpts/ss_dec_conv3d_16l8_fp16.*", "README.md"]))
    bi = pathlib.Path(snapshot_download("ZhengPeng7/BiRefNet", revision=REVS["ZhengPeng7/BiRefNet"]))
    dino = AT_TOOLS / "models/dinov3-vitl16-lvd1689m-hf"
    if not (dino / "model.safetensors").exists():
        raise SystemExit(f"{dino} missing: run convert_dinov3.py first")
    d = AT_TOOLS / "trellis2-local"
    d.mkdir(exist_ok=True)
    if not (d / "ckpts").exists():
        (d / "ckpts").symlink_to(t2 / "ckpts")
    cfg = json.loads((t2 / "pipeline.json").read_text())
    a = cfg["args"]
    a["models"]["sparse_structure_decoder"] = str(t1 / "ckpts/ss_dec_conv3d_16l8_fp16")
    a["rembg_model"]["args"]["model_name"] = str(bi)
    a["image_cond_model"]["args"]["model_name"] = str(dino)
    (d / "pipeline.json").write_text(json.dumps(cfg, indent=2))
    return d


def timed(obj, name, log):
    import torch
    fn = getattr(obj, name)

    def wrapper(*a, **k):
        torch.cuda.synchronize()
        torch.cuda.reset_peak_memory_stats()
        t = time.perf_counter()
        r = fn(*a, **k)
        torch.cuda.synchronize()
        log.append({"step": name, "seconds": round(time.perf_counter() - t, 2),
                    "peak_allocated_mib": round(torch.cuda.max_memory_allocated() / 2**20),
                    "peak_reserved_mib": round(torch.cuda.max_memory_reserved() / 2**20)})
        return r
    setattr(obj, name, wrapper)


STEP_NAMES = ["preprocess_image", "get_cond", "sample_sparse_structure", "sample_shape_slat",
              "sample_shape_slat_cascade", "sample_tex_slat", "decode_latent"]


def free_gpu(pipe):
    """Move every pipeline model to the CPU and return torch's cached blocks to the driver.

    CuMesh (simplify, remesh) allocates with cudaMalloc outside torch's caching allocator, so memory
    torch has reserved but not freed is invisible to it: at 1024 the export ran out of memory
    inside mesh.simplify while the allocator still held the sampling steps' blocks."""
    import gc
    import torch
    for m in getattr(pipe, "models", {}).values():
        m.cpu()
    for name in ("rembg_model", "image_cond_model"):
        obj = getattr(pipe, name, None)
        if obj is not None and hasattr(obj, "cpu"):
            obj.cpu()
    gc.collect()
    torch.cuda.synchronize()
    torch.cuda.empty_cache()


def export_glb(mesh, args, glb_path, o_voxel, pre_simplify, remesh=True):
    mesh.simplify(pre_simplify)
    glb = o_voxel.postprocess.to_glb(
        vertices=mesh.vertices, faces=mesh.faces, attr_volume=mesh.attrs, coords=mesh.coords,
        attr_layout=mesh.layout, voxel_size=mesh.voxel_size, aabb=[[-0.5, -0.5, -0.5], [0.5, 0.5, 0.5]],
        decimation_target=args.decimation_target, texture_size=args.texture_size,
        remesh=remesh, remesh_band=1, remesh_project=0, verbose=False)
    glb.export(str(glb_path), extension_webp=False)
    return glb


def run_job(pipe, o_voxel, args, load_s, pid, concept, seed, tier, out):
    import torch
    from PIL import Image
    d = pathlib.Path(out) / pid
    src = d / f"{concept}.png"
    stem = f"raw-{tier}-{concept}-s{seed}" if args.stem_with_concept else f"raw-{tier}-s{seed}"
    glb_path = d / f"{stem}.glb"
    if (d / f"{stem}.json").exists():
        print(f"{pid}: {stem} exists, skipped", flush=True)
        return
    steps = []
    for n in STEP_NAMES:
        timed(pipe, n, steps)
    export_note = "pre-simplify 16777216 faces (web demo default)"
    try:
        with GpuSampler() as gs:
            # 1. background removal, explicit and saved, with the pipeline's BiRefNet wrapper
            t = time.perf_counter()
            nobg = d / f"nobg-{concept}.png"
            img = Image.open(src).convert("RGB")
            pipe.rembg_model.to("cuda")
            rgba = pipe.rembg_model(img)
            pipe.rembg_model.cpu()
            torch.cuda.empty_cache()
            rembg_s = time.perf_counter() - t
            if not nobg.exists():
                rgba.save(nobg)
            # 2. TRELLIS.2 (the image has alpha, so its own remover is skipped)
            t = time.perf_counter()
            mesh = pipe.run(rgba, seed=seed, pipeline_type=tier, max_num_tokens=args.max_num_tokens)[0]
            gen_s = time.perf_counter() - t
            # 3. GLB export: remesh, UV unwrap, bake PBR textures (o-voxel; uses nvdiffrast)
            t = time.perf_counter()
            free_gpu(pipe)
            peak_before_export = torch.cuda.memory_allocated() // 2**20
            try:
                glb = export_glb(mesh, args, glb_path, o_voxel, 16777216)
            except RuntimeError as e:
                if "out of memory" not in str(e):
                    raise
                # fallback: shrink the mesh harder before the remesh and simplification
                free_gpu(pipe)
                export_note = f"OOM at default ({str(e).splitlines()[0][:80]}); retried with pre-simplify 2000000"
                print(f"{pid}: {export_note}", flush=True)
                try:
                    glb = export_glb(mesh, args, glb_path, o_voxel, 2000000)
                except RuntimeError as e2:
                    if "out of memory" not in str(e2):
                        raise
                    # last fallback: no dual-contouring remesh (the step that rebuilds a dense band)
                    free_gpu(pipe)
                    export_note += "; OOM again; retried with pre-simplify 1000000 and remesh off"
                    print(f"{pid}: {export_note}", flush=True)
                    glb = export_glb(mesh, args, glb_path, o_voxel, 1000000, remesh=False)
            export_s = time.perf_counter() - t
            del mesh
            free_gpu(pipe)
    except Exception as e:  # record and go on with the next job
        for n in STEP_NAMES:
            vars(pipe).pop(n, None)
        free_gpu(pipe)
        err = {"prop": pid, "concept": concept, "seed": seed, "tier": tier,
               "error": f"{type(e).__name__}: {str(e)[:500]}", "steps": steps}
        (d / f"{stem}-error.json").write_text(json.dumps(err, indent=2))
        print(f"{pid}: FAILED {err['error'][:200]}", flush=True)
        return
    meta = {
        "prop": pid, "concept_image": str(src), "nobg_image": str(nobg), "glb": str(glb_path),
        "tier": tier, "seed": seed, "low_vram": pipe.low_vram,
        "attn_backend": os.environ["ATTN_BACKEND"],
        "decimation_target": args.decimation_target, "texture_size": args.texture_size,
        "faces": int(len(glb.faces)) if hasattr(glb, "faces") else None,
        "export_note": export_note, "max_num_tokens": args.max_num_tokens, "torch_allocated_before_export_mib": int(peak_before_export),
        "seconds": {"pipeline_load_once": round(load_s, 1), "background_removal": round(rembg_s, 2),
                    "trellis2_generate": round(gen_s, 2), "glb_export": round(export_s, 2)},
        "steps": steps,
        "gpu_whole_device_mib": {"baseline_before": gs.baseline, "peak_sampled": gs.peak},
        "torch_peak_allocated_mib_max_step": max(s["peak_allocated_mib"] for s in steps),
        "torch": torch.__version__, "revisions": REVS,
    }
    for n in STEP_NAMES:  # undo the wrappers for the next job
        vars(pipe).pop(n, None)
    if not args.no_preview:
        t = time.perf_counter()
        subprocess.run([sys.executable, "-I", str(HERE / "preview.py"), str(glb_path)], check=True)
        meta["seconds"]["preview"] = round(time.perf_counter() - t, 1)
    (d / f"{stem}.json").write_text(json.dumps(meta, indent=2))
    print(f"{pid}: generate {gen_s:.1f} s, export {export_s:.1f} s, peak GPU {gs.peak} MiB "
          f"(baseline {gs.baseline}) -> {glb_path}", flush=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--props", nargs="+")
    ap.add_argument("--tier", choices=TIERS, default="512")
    ap.add_argument("--seed", type=int, default=42)
    ap.add_argument("--concept", default="concept-zimage-s1001", help="concept image stem")
    ap.add_argument("--out", default=str(pathlib.Path.home() / ".cache/the-unmapped/out/asset-test/bringup"))
    ap.add_argument("--jobs", help="JSON file: list of {prop, concept, seed, tier, out}; overrides the single-run "
                    "options and names outputs raw-<tier>-<concept>-s<seed>. Finished jobs are skipped.")
    ap.add_argument("--stem-with-concept", action="store_true", help="name outputs raw-<tier>-<concept>-s<seed>")
    ap.add_argument("--decimation-target", type=int, default=500000)
    ap.add_argument("--texture-size", type=int, default=2048)
    ap.add_argument("--no-preview", action="store_true")
    ap.add_argument("--max-num-tokens", type=int, default=49152,
                    help="cascade token cap (pipeline default 49152); a lower cap drops a dense object to a lower "
                    "resolution instead of running out of memory in decode or export")
    args = ap.parse_args()
    if args.jobs:
        args.stem_with_concept = True
        jobs = [(j["prop"], j["concept"], int(j["seed"]), j["tier"], j["out"])
                for j in json.loads(pathlib.Path(args.jobs).read_text())]
    elif args.props:
        jobs = [(p, args.concept, args.seed, args.tier, args.out) for p in args.props]
    else:
        raise SystemExit("--props or --jobs required")

    from trellis2.pipelines import Trellis2ImageTo3DPipeline
    import o_voxel

    t0 = time.perf_counter()
    pipe = Trellis2ImageTo3DPipeline.from_pretrained(str(local_pipeline_dir()))
    pipe.cuda()  # low_vram (the default): each model moves to the GPU only while it runs
    load_s = time.perf_counter() - t0
    print(f"pipeline loaded in {load_s:.1f} s, low_vram={pipe.low_vram}", flush=True)
    for job in jobs:
        run_job(pipe, o_voxel, args, load_s, *job)


if __name__ == "__main__":
    main()
