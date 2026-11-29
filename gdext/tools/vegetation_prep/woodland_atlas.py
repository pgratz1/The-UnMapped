"""Build a CC0 foliage atlas for one WOODLAND model's leaf cards (V3D-08 second tuning round).

The WOODLAND foliage textures may not be used (Paul, 2026-11-29): only the model geometry stays.
This script reads the model's leaf cards from its NIF (nif_reader.py: positions and UVs only,
never a texture), finds the atlas regions the cards' UVs use, and fills each region with tiles
rendered by render_tiles.py from a CC0 Poly Haven tree, so the existing card UVs fit the new
atlas. No WOODLAND texture is opened.

Run by hand in Blender's background mode (for numpy and OpenImageIO):

  blender -b --factory-startup -noaudio --python woodland_atlas.py -- <job.json> <out dir>

Job: "nif" (the model), "size" [w, h] of the atlas, "tiles" (a directory of render_tiles.py
output), "mode" ("spray": each region gets one or two sprays with the stem at the edge nearest
the trunk, found from the cards' geometry; "cluster": each region is filled with a mosaic of
tiles to "fill" coverage), "pick" (how many of the best-covered tiles to use), optional "tile_scale" [lo, hi] (cluster tile
size against the region), "fill" (cluster coverage),
"hue_shift" (degrees), "sat" and "value" factors applied to the colour, "seed".
Writes <out>/<name>_leaf_colour.png, _leaf_opacity.png, _leaf_normal_gl.png and atlas.json.
"""
import json, math, os, random, sys
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True
sys.path.insert(0, HERE)
import nif_reader  # noqa: E402
import OpenImageIO as oiio  # noqa: E402

argv = sys.argv[sys.argv.index("--") + 1:]
JOB = json.load(open(argv[0]))
OUT = argv[1]
os.makedirs(OUT, exist_ok=True)
W, H = JOB["size"]
RNG = random.Random(JOB.get("seed", 7))


def read(path, ch):
    b = oiio.ImageBuf(path)
    s = b.spec()
    return np.asarray(b.get_pixels(oiio.FLOAT)).reshape(s.height, s.width, s.nchannels)[..., :ch].astype(np.float32)


def resize(a, w, h):
    hh, ww, ch = a.shape
    src = oiio.ImageBuf(oiio.ImageSpec(ww, hh, ch, oiio.FLOAT))
    src.set_pixels(oiio.ROI(0, ww, 0, hh, 0, 1, 0, ch), np.ascontiguousarray(a, dtype=np.float32))
    r = oiio.ImageBufAlgo.resize(src, filtername="lanczos3", roi=oiio.ROI(0, w, 0, h, 0, 1, 0, ch))
    return np.clip(np.asarray(r.get_pixels(oiio.FLOAT)).reshape(h, w, ch), 0, 1).astype(np.float32)


def save(a, path):
    h, w, ch = a.shape
    o = oiio.ImageBuf(oiio.ImageSpec(w, h, ch, oiio.UINT8))
    o.set_pixels(oiio.ROI(0, w, 0, h, 0, 1, 0, ch), np.clip(a, 0, 1).astype(np.float32))
    o.write(path, oiio.UINT8)


# ---------------------------------------------------------------- tiles
names = sorted(f[:-4] for f in os.listdir(JOB["tiles"]) if f.endswith(".png") and not f.endswith("_n.png"))
scored = []
for n in names:
    rgba = read(os.path.join(JOB["tiles"], n + ".png"), 4)
    a = rgba[..., 3]
    cov = float((a > 0.5).mean())
    if cov < 0.02:
        continue
    c = rgba[..., :3][a > 0.5]
    leafy = float((c[:, 1] >= c[:, 0]).mean())  # green over red: leaves, not bark
    scored.append((cov * leafy * leafy, n))
scored.sort(reverse=True)
PICK = [n for _, n in scored[: JOB.get("pick", 8)]]
print("PICK", PICK)


def tile(n):
    """A tile with its cut edges faded: a spray keeps its stem edge (left), a cluster is rounded,
    so no straight edge of a render frame shows in the atlas."""
    rgba = read(os.path.join(JOB["tiles"], n + ".png"), 4)
    nrm = read(os.path.join(JOB["tiles"], n + "_n.png"), 3) * 2 - 1
    h, w = rgba.shape[:2]
    y = (np.arange(h)[:, None] + 0.5) / h
    x = (np.arange(w)[None, :] + 0.5) / w
    if JOB["mode"] == "spray":
        m = np.clip((1 - x) / 0.15, 0, 1) * np.clip(y / 0.12, 0, 1) * np.clip((1 - y) / 0.12, 0, 1)
    else:
        r = np.hypot((x - 0.5) / 0.5, (y - 0.5) / 0.5)
        m = np.clip((1 - r) / 0.35, 0, 1)
    rgba[..., 3] *= m.astype(np.float32)
    return rgba, nrm


def rot(rgba, nrm, k):
    """Rotate counter-clockwise k quarter turns, normals with it."""
    rgba = np.rot90(rgba, k).copy()
    nrm = np.rot90(nrm, k).copy()
    for _ in range(k % 4):
        nrm[..., 0], nrm[..., 1] = -nrm[..., 1].copy(), nrm[..., 0].copy()
    return rgba, nrm


def flip_v(rgba, nrm):
    rgba = rgba[::-1].copy()
    nrm = nrm[::-1].copy()
    nrm[..., 1] = -nrm[..., 1]
    return rgba, nrm


def over(dst_c, dst_a, dst_n, src_c, src_a, src_n, y, x):
    h, w = src_a.shape
    y0, x0 = max(0, y), max(0, x)
    y1, x1 = min(dst_a.shape[0], y + h), min(dst_a.shape[1], x + w)
    if y1 <= y0 or x1 <= x0:
        return
    s = (slice(y0 - y, y1 - y), slice(x0 - x, x1 - x))
    d = (slice(y0, y1), slice(x0, x1))
    a1 = src_a[s][..., None]
    a0 = dst_a[d][..., None]
    ao = a1 + a0 * (1 - a1)
    dst_c[d] = np.where(ao > 1e-6, (src_c[s] * a1 + dst_c[d] * a0 * (1 - a1)) / np.maximum(ao, 1e-6), dst_c[d])
    dst_n[d] = np.where(a1 > 0.5, src_n[s], dst_n[d])
    dst_a[d] = ao[..., 0]


# ---------------------------------------------------------------- regions from the cards
shapes = [s for s in nif_reader.read(JOB["nif"]).shapes() if s["alpha"]]
boxes = []  # (u0, u1, v0, v1, stem vector in uv, weight)
for s in shapes:
    w_ = s["world"]
    pos = [(w_[0][0] * v[0] + w_[0][1] * v[1] + w_[0][2] * v[2] + w_[0][3],
            w_[1][0] * v[0] + w_[1][1] * v[1] + w_[1][2] * v[2] + w_[1][3],
            w_[2][0] * v[0] + w_[2][1] * v[1] + w_[2][2] * v[2] + w_[2][3]) for v in s["verts"]]
    nv = len(pos)
    par = list(range(nv))

    def fd(a):
        while par[a] != a:
            par[a] = par[par[a]]
            a = par[a]
        return a
    for t in s["tris"]:
        for k in (1, 2):
            a, b = fd(t[0]), fd(t[k])
            if a != b:
                par[a] = b
    isl = {}
    for t in s["tris"]:
        isl.setdefault(fd(t[0]), set()).update(t)
    allp = np.array(pos)
    ax, ay = float(np.median(allp[:, 0])), float(np.median(allp[:, 1]))
    for vs in isl.values():
        vs = sorted(vs)
        uv = np.array([s["uvs"][v] for v in vs], dtype=np.float64)
        p = np.array([pos[v] for v in vs], dtype=np.float64)
        dist = np.hypot(p[:, 0] - ax, p[:, 1] - ay) if JOB.get("stem", "trunk") == "trunk" else p[:, 2]
        g = np.zeros(2)
        if len(vs) >= 3:
            A = np.c_[np.ones(len(vs)), uv]
            coef, *_ = np.linalg.lstsq(A, dist, rcond=None)
            g = -coef[1:]
            n = np.linalg.norm(g)
            g = g / n if n > 1e-9 else g
        boxes.append([float(uv[:, 0].min()), float(uv[:, 0].max()), float(uv[:, 1].min()), float(uv[:, 1].max()), g, 1.0])

# merge boxes overlapping by more than 30 % of the smaller one
regions = []
for b in boxes:
    b = [min(max(b[0], 0), 1), min(max(b[1], 0), 1), min(max(b[2], 0), 1), min(max(b[3], 0), 1), b[4], 1.0]
    merged = True
    while merged:
        merged = False
        for r in regions:
            iu = max(0, min(r[1], b[1]) - max(r[0], b[0]))
            iv = max(0, min(r[3], b[3]) - max(r[2], b[2]))
            small = min((r[1] - r[0]) * (r[3] - r[2]), (b[1] - b[0]) * (b[3] - b[2])) or 1e-9
            if iu * iv > 0.3 * small:
                regions.remove(r)
                b = [min(r[0], b[0]), max(r[1], b[1]), min(r[2], b[2]), max(r[3], b[3]), r[4] + b[4], r[5] + b[5]]
                merged = True
                break
    regions.append(b)
regions.sort(key=lambda r: (r[2], r[0]))

col = np.zeros((H, W, 3), np.float32)
alp = np.zeros((H, W), np.float32)
nrm = np.zeros((H, W, 3), np.float32)
nrm[..., 2] = 1.0
info = []
for r in regions:
    x0, x1 = int(math.floor(r[0] * W)), int(math.ceil(r[1] * W))
    y0, y1 = int(math.floor(r[2] * H)), int(math.ceil(r[3] * H))
    rw, rh = max(4, x1 - x0), max(4, y1 - y0)
    g = r[4] / max(r[5], 1)
    if JOB["mode"] == "spray" and np.linalg.norm(g) > 0.3:
        # stem edge: the uv direction towards the trunk (u right, v down)
        if abs(g[0]) >= abs(g[1]):
            edge, k = ("L", 0) if g[0] < 0 else ("R", 2)
        else:
            edge, k = ("T", 3) if g[1] < 0 else ("B", 1)
        for m, n in enumerate(RNG.sample(PICK, min(JOB.get("layers", 2), len(PICK)))):
            t_c, t_n = tile(n)
            t_c, t_n = rot(t_c, t_n, k)
            if m % 2 == 1:
                t_c, t_n = (flip_v(t_c, t_n) if k in (0, 2) else (t_c[:, ::-1].copy(), t_n[:, ::-1].copy()))
                if k not in (0, 2):
                    t_n[..., 0] = -t_n[..., 0]
            c4 = resize(t_c, rw, rh)
            n3 = resize(t_n, rw, rh)
            over(col, alp, nrm, c4[..., :3], c4[..., 3], n3, y0, x0)
        info.append({"region": [x0, y0, rw, rh], "stem": edge})
    else:
        sub_c = np.zeros((rh, rw, 3), np.float32)
        sub_a = np.zeros((rh, rw), np.float32)
        sub_n = np.zeros((rh, rw, 3), np.float32)
        sub_n[..., 2] = 1
        tries = 0
        while (sub_a > 0.5).mean() < JOB.get("fill", 0.7) and tries < 200:
            tries += 1
            t_c, t_n = tile(RNG.choice(PICK))
            t_c, t_n = rot(t_c, t_n, RNG.randrange(4))
            lo, hi = JOB.get("tile_scale", [0.45, 0.75])
            s = RNG.uniform(lo, hi) * min(rw, rh) / max(t_c.shape[:2])
            tw, th = max(4, int(t_c.shape[1] * s)), max(4, int(t_c.shape[0] * s))
            c4 = resize(t_c, tw, th)
            n3 = resize(t_n, tw, th)
            over(sub_c, sub_a, sub_n, c4[..., :3], c4[..., 3], n3, RNG.randrange(-th // 4, rh - th // 2), RNG.randrange(-tw // 4, rw - tw // 2))
        over(col, alp, nrm, sub_c, sub_a, sub_n, y0, x0)
        info.append({"region": [x0, y0, rw, rh], "stem": "none", "tiles": tries})

# colour grading (hue rotation about the grey axis, saturation and value)
if JOB.get("hue_shift") or JOB.get("sat") or JOB.get("value"):
    hs = math.radians(JOB.get("hue_shift", 0.0))
    k = np.array([1, 1, 1]) / math.sqrt(3)
    K = np.array([[0, -k[2], k[1]], [k[2], 0, -k[0]], [-k[1], k[0], 0]])
    R = np.eye(3) + math.sin(hs) * K + (1 - math.cos(hs)) * K @ K
    c = col.reshape(-1, 3) @ R.T
    grey = c.mean(axis=1, keepdims=True)
    c = grey + (c - grey) * JOB.get("sat", 1.0)
    col = np.clip(c.reshape(col.shape) * JOB.get("value", 1.0), 0, 1).astype(np.float32)

# fill transparent texels with the covered mean (mipmaps; pack_foliage does the same at load)
m = alp > 0.5
mean = col[m].mean(axis=0) if m.any() else np.array([0.2, 0.3, 0.15])
col[~m] = mean
nrm[~m] = (0, 0, 1)
name = JOB["name"]
save(col, os.path.join(OUT, name + "_leaf_colour.png"))
save(alp[..., None], os.path.join(OUT, name + "_leaf_opacity.png"))
save(nrm * 0.5 + 0.5, os.path.join(OUT, name + "_leaf_normal_gl.png"))
json.dump({"name": name, "pick": PICK, "regions": info, "coverage": float(m.mean())}, open(os.path.join(OUT, "atlas.json"), "w"), indent=1)
print("ATLAS-DONE", name, len(regions), "regions, coverage %.3f" % float(m.mean()))
