#!/usr/bin/env python3
"""Contact sheets, small copies for the docs, and the final measures of the clean-up run.

  python3 -I final_outputs.py [--clean DIR] [--capture-seconds S] \
      [--best SHOT --typical SHOT --fault SHOT]

Reads <clean>/summary.json (cleanup_all.py), labels.json, framing.json (godot_views.py) and the
shots in <clean>/shots/. Writes under <clean>:
  contact-all-1m.png         all props at 1 m, labelled with the verdict of the generation step
  contact-held-05m.png       the ten held props at 0.5 m
  held-512-vs-1024.png       each held prop at 0.5 m: 512 tier and 1024_cascade tier after clean-up
  round-2000-vs-3500.png     jug, tankard and bowl at 0.5 m with LOD0 at 2,000 and 3,500 triangles
  for-docs/asset-test-*.jpg  copies under 350 KB and at most 2000 px wide
  final-measures.json, final-summary.txt
SHOT is a shot name without extension, e.g. view_wooden_bowl_05m.
"""
import argparse, io, json, math, os, statistics, tomllib

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
AT_OUT = os.environ.get("AT_OUT", os.path.expanduser("~/.cache/the-unmapped/out/asset-test"))
ap = argparse.ArgumentParser()
ap.add_argument("--clean", default=os.path.join(AT_OUT, "clean"))
ap.add_argument("--capture-seconds", type=float, default=0.0)
ap.add_argument("--best", default="")
ap.add_argument("--typical", default="")
ap.add_argument("--fault", default="")
a = ap.parse_args()
C = a.clean
SH = os.path.join(C, "shots")
DOCS = os.path.join(C, "for-docs")
os.makedirs(DOCS, exist_ok=True)
props = tomllib.load(open(os.path.join(HERE, "props.toml"), "rb"))["prop"]
labels = json.load(open(os.path.join(C, "labels.json")))
summary = json.load(open(os.path.join(C, "summary.json")))
try:
    framing = json.load(open(os.path.join(C, "framing.json")))
except OSError:
    framing = {}
HELD = [p["id"] for p in props if p.get("held")]
try:
    FONT = ImageFont.truetype("DejaVuSans.ttf", 20)
except OSError:
    FONT = ImageFont.load_default()


def tile(path, text, tw, th):
    im = Image.new("RGB", (tw, th), (60, 60, 60))
    if path and os.path.exists(path):
        im = Image.open(path).convert("RGB").resize((tw, th), Image.LANCZOS)
    else:
        d = ImageDraw.Draw(im)
        d.text((20, th // 2 - 10), "no image", fill=(220, 220, 220), font=FONT)
    return im, text


def sheet(out, tiles, cols, tw=560):
    th = round(tw * 9 / 16)
    lab = 30
    rows = math.ceil(len(tiles) / cols)
    sh = Image.new("RGB", (cols * tw, rows * (th + lab)), (24, 24, 24))
    d = ImageDraw.Draw(sh)
    for i, (path, text) in enumerate(tiles):
        r, c = divmod(i, cols)
        im, _ = tile(path, text, tw, th)
        x, y = c * tw, r * (th + lab)
        sh.paste(im, (x, y + lab))
        d.text((x + 6, y + 4), text, fill=(235, 235, 235), font=FONT)
    sh.save(out)
    return sh


def small_jpg(im, path, max_w=2000, max_kb=350):
    if im.width > max_w:
        im = im.resize((max_w, round(im.height * max_w / im.width)), Image.LANCZOS)
    while True:
        for q in (88, 80, 72, 64, 56):
            buf = io.BytesIO()
            im.save(buf, "JPEG", quality=q, optimize=True)
            if buf.tell() < max_kb * 1024:
                open(path, "wb").write(buf.getvalue())
                return buf.tell()
        im = im.resize((int(im.width * 0.85), int(im.height * 0.85)), Image.LANCZOS)


shot = lambda n, k: os.path.join(SH, f"view_{n}_{k}.png")
written = {}

all_tiles = [(shot(p["id"], "1m"), f"{p['id']} - {labels.get(p['id'], 'not cleaned')}") for p in props]
im = sheet(os.path.join(C, "contact-all-1m.png"), all_tiles, 6)
written["asset-test-contact-all.jpg"] = small_jpg(im, os.path.join(DOCS, "asset-test-contact-all.jpg"))

held_tiles = [(shot(p, "05m"), f"{p} - {labels.get(p, 'not cleaned')} (0.5 m)") for p in HELD]
im = sheet(os.path.join(C, "contact-held-05m.png"), held_tiles, 5)
written["asset-test-contact-held.jpg"] = small_jpg(im, os.path.join(DOCS, "asset-test-contact-held.jpg"))

pair_tiles = []
for p in HELD:
    pair_tiles.append((shot(p, "05m"), f"{p} 512 ({labels.get(p, '')})"))
    big = shot(p + "_1024", "05m")
    pair_tiles.append((big, f"{p} 1024_cascade" if os.path.exists(big) else f"{p} 1024: generation failed"))
im = sheet(os.path.join(C, "held-512-vs-1024.png"), pair_tiles, 4)
written["asset-test-held-512-vs-1024.jpg"] = small_jpg(im, os.path.join(DOCS, "asset-test-held-512-vs-1024.jpg"))

round_tiles = []
for p in ("clay_jug", "wooden_tankard", "wooden_bowl"):
    round_tiles.append((shot(p, "05m"), f"{p} LOD0 2,000 tris"))
    round_tiles.append((shot(p + "_t3500", "05m"), f"{p} LOD0 3,500 tris"))
sheet(os.path.join(C, "round-2000-vs-3500.png"), round_tiles, 2)

for key, name in (("best", a.best), ("typical", a.typical), ("fault", a.fault)):
    if name and os.path.exists(os.path.join(SH, name + ".png")):
        im = Image.open(os.path.join(SH, name + ".png")).convert("RGB")
        written[f"asset-test-shot-{key}.jpg"] = small_jpg(im, os.path.join(DOCS, f"asset-test-shot-{key}.jpg"))

# measures
rows, failed = [], []
for r in summary["runs"]:
    res = r.get("result")
    if not res:
        failed.append({"name": r["name"], "error": r.get("error")})
        continue
    m = res["texture_memory_bytes"]
    rows.append({
        "name": r["name"], "prop": r["prop"], "picked": r["picked"], "class": res["class"], "held": res["held"],
        "triangles": res["triangles"], "triangle_budget": res["triangle_budget"],
        "texture_size": res["textures"]["size"], "lod2_texture_size": res["textures"]["lod2_size"],
        "texture_memory_rgba8_mipmapped_MiB": round(m["rgba8_mipmapped"] / 2**20, 2),
        "texture_memory_bc1_bc5_bc1_MiB": round(m["vram_bc1_bc5_bc1"] / 2**20, 2),
        "collision_hulls": res["collision_shapes"],
        "cleanup_seconds": res["wall_seconds"],
        "orientation": res["orientation"], "origin": res["origin"],
        "sharp_edge_angle_deg": res["sharp_edge_angle_deg"],
        "remesh_shells_removed": res.get("remesh_shells_removed"),
        "bake_wrong_side_share": res["bake_lod0"]["wrong_side_share"],
        "bake_black_share": res["bake_lod0"]["black_texel_share_in_islands"],
        "uv_used_share": res["bake_lod0"]["uv_used_share"],
    })
main = [x for x in rows if x["name"] == x["prop"]]


def med(key, sub=None, rs=main):
    v = [(x[key][sub] if sub else x[key]) for x in rs]
    return statistics.median(v) if v else None


medians = {
    "LOD0_triangles": med("triangles", "LOD0"), "LOD1_triangles": med("triangles", "LOD1"),
    "LOD2_triangles": med("triangles", "LOD2"),
    "texture_memory_rgba8_mipmapped_MiB": med("texture_memory_rgba8_mipmapped_MiB"),
    "texture_memory_bc1_bc5_bc1_MiB": med("texture_memory_bc1_bc5_bc1_MiB"),
    "collision_hulls": med("collision_hulls"), "cleanup_seconds": med("cleanup_seconds"),
}
out = {
    "props_cleaned": len(main), "outputs_cleaned": len(rows), "failed": failed,
    "skipped": summary.get("skipped", []),
    "medians_over_the_30_props": medians,
    "cleanup_wall_seconds_total": summary.get("wall_seconds_total"), "cleanup_jobs": summary.get("jobs"),
    "godot_capture_wall_seconds": a.capture_seconds or None,
    "framing_1m": {"small": "vertical FOV 30 deg at a true 1 m camera distance to the pair's centre "
                   "(further only if prop and reference do not fit); other classes FOV 70 deg",
                   "per_view": framing},
    "texture_memory_note": "rgba8: three maps uncompressed with mipmaps; bc: BC1 basecolor + BC5 normal + "
                           "BC1 orm with mipmaps; both include LOD2's own quarter-size set",
    "props": rows,
    "for_docs_bytes": written,
}
json.dump(out, open(os.path.join(C, "final-measures.json"), "w"), indent=1)

L = []
L.append("Asset generation test, final clean-up run (cleanup.py, cleanup_all.py, godot_views.py)")
L.append("")
L.append(f"Outputs cleaned: {len(rows)} ({len(main)} props, plus {len(rows) - len(main)} comparison outputs: "
         "held props at 1024_cascade, and jug, tankard and bowl at 3,500 triangles)")
L.append(f"Clean-up wall time, whole run: {summary.get('wall_seconds_total')} s with {summary.get('jobs')} "
         f"parallel Blender jobs; Godot captures: {a.capture_seconds:.0f} s")
L.append("Failed: " + (", ".join(f"{f['name']} ({'; '.join(f['error'] or [])})" for f in failed) or "none"))
L.append("Skipped: " + (", ".join(f"{s['prop']} ({s['why']})" for s in summary.get("skipped", [])) or "none"))
L.append("")
L.append("Medians over the 30 props: " + ", ".join(f"{k} {v}" for k, v in medians.items()))
L.append("")
hdr = f"{'name':24} {'verdict':13} {'LOD0':>5} {'LOD1':>5} {'LOD2':>5} {'tex':>9} {'rgba8MiB':>8} {'bcMiB':>6} {'hulls':>5} {'sec':>6}"
L.append(hdr)
L.append("-" * len(hdr))
for x in rows:
    t = x["triangles"]
    L.append(f"{x['name']:24} {labels.get(x['name'], ''):13} {t['LOD0']:>5} {t['LOD1']:>5} {t['LOD2']:>5} "
             f"{str(x['texture_size']) + '+' + str(x['lod2_texture_size']):>9} "
             f"{x['texture_memory_rgba8_mipmapped_MiB']:>8} {x['texture_memory_bc1_bc5_bc1_MiB']:>6} "
             f"{x['collision_hulls']:>5} {x['cleanup_seconds']:>6}")
L.append("")
L.append("Rules recorded:")
L.append("- Orientation (broom, wood_axe, iron_sword, iron_key, smith_hammer, tongs): long principal axis of the "
         "surface along +X, the end with more surface (head) at +X, rolled about the long axis to the pose with "
         "the lowest centre above its lowest point (the pose it comes to rest in on a table).")
L.append("- Grip origin: one hint per held prop in cleanup.py GRIP (handle of tankard and jug, rim of bowl and plate, "
         "stem of the candlestick, neck of the bottle, bow of the key, handles of hammer and tongs, long edge of the book).")
L.append("- 1 m views of class small: vertical FOV 30 deg at a true 1 m distance (70 deg before); 0.5 m views FOV 47 deg.")
L.append("- Godot import: meshes/generate_lods=false for every prop GLB (explicit LOD nodes with visibility ranges).")
L.append("- Bake: nearest-surface transfer from the raw mesh (no rays except a short one where the nearest face "
         "is the wrong side of a wall); LOD2 has its own UVs and quarter-size textures.")
L.append("")
L.append("Findings:")
for r in summary["runs"]:
    for st in (r.get("result") or {}).get("decimation_stalled", []):
        L.append(f"- {r['name']}: collapse decimation stalled for {st['object']} at {st['reached']} triangles "
                 f"(target {st['target']}); kept over budget and reported")
L.append("- Round held props: at 2,000 triangles the jug, tankard and bowl read smooth at 0.5 m with the "
         "nearest-surface normal bake; 3,500 (round-2000-vs-3500.png) rounds the jug's rim polygon a little "
         "more and leaves fewer inner-wall crossings, a small gain: 2,000 holds the silhouette at arm's length.")
L.append("- Thin-walled jug: LOD1 and LOD2 still show one or two dark spots where the decimated inner wall "
         "crosses the outer one; LOD2 is no worse than LOD1 (it was patchy before its own bake and thicker wall).")
L.append("- 512 vs 1024_cascade after clean-up: at 2,000 triangles the shapes are identical; 1024 differs only "
         "in texture (plate and bottle cleaner, hammer handle lighter, bowl less baked shadow).")
open(os.path.join(C, "final-summary.txt"), "w").write("\n".join(L) + "\n")
print("FINAL_OUTPUTS", json.dumps(written), "medians", json.dumps(medians))
