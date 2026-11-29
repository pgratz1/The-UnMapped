"""Bake scanned plants into ground-cover atlases and card meshes (cover kinds c8 to c11, as built with Blender).

  BLENDER_USER_RESOURCES=... blender -b --factory-startup -noaudio --python-exit-code 1 \
      --python prep_scan_cover.py -- <job.json> <out dir>

The CC0 photogrammetry scans of ffishAsia-and-floraZia are single specimens (a frond, a stem with its
plume, a leaf) of 0.15 to 1 M triangles, laid out as on a herbarium sheet; they are atlas sources, not
game meshes. Two modes:

  fronds   each atlas cell is one frond seen square-on, its stipe on the cell's bottom edge and its tip
           at the top: a scan object is turned by its principal axes (the longest axis up, the thinnest
           towards the camera; `base_hint`, a vector pointing at the stipe end, picks the sign), a frond
           image (`image`, `crop`, `base` = left/right/bottom/top) is rotated the same way. The mesh is
           a plant of `fronds` bent strips (each `segments` long, as wide as the widest frond of the
           atlas), with the profile `shuttle` (fronds rise from the crown and arch over: ferns) or
           `bracken` (an upright stipe, then a near-level blade).
  stems    each atlas cell is a side view of a small stand composed from scan parts: every part is
           copied `count` times, scaled with its whole specimen to a common height, turned about its
           foot, leant outwards and spread over `spread`; the mesh is `cards` crossed vertical cards
           cut to the widest and tallest cell.

Cells sit in a `grid` (columns x rows, glTF v from the top) of `tile_px` squares; every cell's covered
mean luminance is levelled to the atlas median (`level`), so a scan and a photograph read alike under
one tint. The mesh's UVs address cell 0; the viewer adds each instance's cell offset (cover shader
`atlas_grid`). Output, as prep_card.py: <name>.glb (lod0, lod1; material leaf),
<name>_leaf_colour_<res>.jpg, <name>_leaf_opacity_<res>.png and prep.json. Inputs are untrusted data:
they are only parsed. Nothing is written outside <out dir>.
"""
import bpy, json, math, os, random, sys
import numpy as np
from mathutils import Matrix, Vector
import OpenImageIO as oiio

sys.dont_write_bytecode = True
argv = sys.argv[sys.argv.index("--") + 1:]
JOB = json.load(open(argv[0]))
NAME = JOB["name"]
OUT = os.path.join(argv[1], NAME)
os.makedirs(OUT, exist_ok=True)
MODE = JOB["mode"]
GX, GY = JOB.get("grid", [2, 2])
TILE = JOB.get("tile_px", 512)
WRITTEN = []

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene


def srgb_to_lin(c):
    return np.where(c <= 0.04045, c / 12.92, np.power((c + 0.055) / 1.055, 2.4))


def lin_to_srgb(c):
    c = np.clip(c, 0, 1)
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * np.power(c, 1 / 2.4) - 0.055)


def save(arr, path, channels, jpg):
    h, w = arr.shape[:2]
    spec = oiio.ImageSpec(w, h, channels, oiio.UINT8)
    if jpg:
        spec.attribute("Compression", "jpeg:90")
    b = oiio.ImageBuf(spec)
    b.set_pixels(oiio.ROI(0, w, 0, h, 0, 1, 0, channels), np.clip(arr.reshape(h, w, channels), 0, 1).astype(np.float32))
    b.write(path, oiio.UINT8)


def emit(role, arr, jpg):
    h, w = arr.shape[:2]
    fn = "%s_%s_%d.%s" % (NAME, role, max(w, h), "jpg" if jpg else "png")
    save(arr, os.path.join(OUT, fn), 3 if jpg else 1, jpg)
    WRITTEN.append((role, fn, w, h))


def resize(arr, w, h):
    """Resize an H x W x C float array (premultiplied colour and alpha) with OIIO's lanczos3."""
    c = arr.shape[2]
    src = oiio.ImageBuf(oiio.ImageSpec(arr.shape[1], arr.shape[0], c, oiio.FLOAT))
    src.set_pixels(oiio.ROI(0, arr.shape[1], 0, arr.shape[0], 0, 1, 0, c), arr.astype(np.float32))
    dst = oiio.ImageBufAlgo.resize(src, filtername="lanczos3", roi=oiio.ROI(0, w, 0, h, 0, 1, 0, c))
    return np.clip(np.asarray(dst.get_pixels(oiio.FLOAT)).reshape(h, w, c), 0, None)


# ---------------------------------------------------------------- rendering
def setup_render(px):
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = JOB.get("samples", 32)
    scene.cycles.use_denoising = False
    scene.cycles.max_bounces = 0
    scene.cycles.filter_width = 0.8
    scene.render.film_transparent = True
    scene.render.resolution_x = scene.render.resolution_y = px
    scene.render.resolution_percentage = 100
    scene.view_layers[0].use_pass_diffuse_color = True
    scene.world = bpy.data.worlds.new("w")
    scene.render.image_settings.file_format = "OPEN_EXR_MULTILAYER"
    cd = bpy.data.cameras.new("cam")
    cd.type = "ORTHO"
    cam = bpy.data.objects.new("cam", cd)
    scene.collection.objects.link(cam)
    scene.camera = cam
    return cam


def render(px):
    """Premultiplied linear diffuse colour and alpha, rows from the top."""
    tmp = os.path.join(OUT, "_bake.exr")
    scene.render.filepath = tmp
    bpy.ops.render.render(write_still=True)
    img = oiio.ImageBuf(tmp)
    names = img.spec().channelnames
    p = np.asarray(img.get_pixels(oiio.FLOAT)).reshape(px, px, -1)
    os.remove(tmp)
    a = p[..., names.index("ViewLayer.Combined.A")]
    dc = np.stack([p[..., names.index("ViewLayer.DiffCol." + ch)] for ch in "RGB"], -1)
    return np.concatenate([dc, a[..., None]], -1)


def import_file(path, cache={}):
    if path not in cache:
        before = set(bpy.data.objects)
        bpy.ops.import_scene.gltf(filepath=path)
        objs = [o for o in bpy.data.objects if o not in before and o.type == "MESH"]
        for o in objs:
            o.hide_render = True
        cache[path] = objs
    return cache[path]


def pick(objs, names):
    """The named objects, or every object but the scans' scale cube."""
    if names:
        got = [o for o in objs if o.name in names]
        assert len(got) == len(names), "missing objects %s" % names
        return got
    return [o for o in objs if "Cube" not in o.name]


def world_verts(objs):
    out = []
    for o in objs:
        me = o.data
        v = np.empty(len(me.vertices) * 3)
        me.vertices.foreach_get("co", v)
        v = v.reshape(-1, 3)
        m = np.array(o.matrix_world)
        out.append(v @ m[:3, :3].T + m[:3, 3])
    return np.concatenate(out)


# ---------------------------------------------------------------- cells
def frond_from_scan(c, cam):
    objs = pick(import_file(c["file"]), c.get("objects"))
    v = world_verts(objs)
    mu = v.mean(axis=0)
    w, vec = np.linalg.eigh(np.cov((v - mu).T))
    up, normal = vec[:, 2], vec[:, 0]  # longest, thinnest
    if np.dot(up, np.array(c["base_hint"], dtype=float)) > 0:
        up = -up  # up points from the stipe to the tip
    right = np.cross(up, normal)
    x, y = (v - mu) @ right, (v - mu) @ up
    ext = max(x.max() - x.min(), y.max() - y.min()) * 1.02
    centre = mu + right * (x.max() + x.min()) / 2 + up * (y.max() + y.min()) / 2
    rot = Matrix([list(right), list(up), list(normal)]).transposed()  # camera axes x, y, z (looks along -z)
    cam.data.ortho_scale = ext
    cam.data.clip_start, cam.data.clip_end = 1.0, 2000.0
    cam.matrix_world = Matrix.Translation(Vector(centre + normal * 1000.0)) @ rot.to_4x4()
    for o in objs:
        o.hide_render = False
    px = JOB.get("render_px", 1024)
    scene.render.resolution_x = scene.render.resolution_y = px
    img = render(px)
    scene.render.resolution_x = scene.render.resolution_y = TILE
    for o in objs:
        o.hide_render = True
    return img


def frond_from_image(c):
    b = oiio.ImageBuf(c["image"])
    s = b.spec()
    p = np.asarray(b.get_pixels(oiio.FLOAT)).reshape(s.height, s.width, s.nchannels)
    if "crop" in c:
        x0, y0, x1, y1 = c["crop"]
        p = p[y0:y1, x0:x1]
    col = srgb_to_lin(p[..., :3])
    a = p[..., 3] if p.shape[2] > 3 else np.ones(p.shape[:2])
    img = np.concatenate([col * a[..., None], a[..., None]], -1)
    k = {"bottom": 0, "left": 1, "top": 2, "right": 3}[c["base"]]  # counter-clockwise turns that bring the base down
    return np.rot90(img, k).copy()


def fit_cell(img, height_frac=0.98):
    """Crop to the covered box and scale so the content is the cell's height (or width when wider),
    its bottom on the cell's bottom edge, centred: premultiplied RGBA of TILE x TILE."""
    a = img[..., 3]
    ys, xs = np.nonzero(a > 0.02)
    img = img[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
    h, w = img.shape[:2]
    f = height_frac * TILE / max(h, w)
    nh, nw = max(1, int(round(h * f))), max(1, int(round(w * f)))
    small = resize(img, nw, nh)
    out = np.zeros((TILE, TILE, 4))
    x0 = (TILE - nw) // 2
    out[TILE - nh:TILE, x0:x0 + nw] = small
    return out


def stems_cell(c, cam, F):
    rng = random.Random(c.get("seed", 1))
    made = []
    for part in c["parts"]:
        allobjs = import_file(part["file"])
        objs = pick(allobjs, part.get("objects"))
        spec_v = world_verts(pick(allobjs, None))
        unit = 1.0 / (spec_v[:, 2].max() - spec_v[:, 2].min())  # the whole specimen to height 1
        v = world_verts(objs)
        low = v[np.argmin(v[:, 2])]
        foot = Vector((low[0], low[1], v[:, 2].min()))
        for k in range(part["count"]):
            s = unit * rng.uniform(*part.get("height", [0.9, 1.1]))
            r = part.get("spread", 0.2) * math.sqrt(rng.random())
            t = rng.uniform(0, 2 * math.pi)
            dx, dy = r * math.cos(t), r * math.sin(t)
            yaw = rng.uniform(0, 2 * math.pi)
            lean = math.radians(rng.uniform(*part.get("lean_deg", [0, 6])))
            out_dir = Vector((dx, dy, 0)).normalized() if r > 1e-6 else Vector((1, 0, 0))
            axis = Vector((0, 0, 1)).cross(out_dir)
            m = (Matrix.Translation(Vector((dx, dy, 0))) @ Matrix.Rotation(lean, 4, axis) @ Matrix.Rotation(yaw, 4, "Z") @
                 Matrix.Scale(s, 4) @ Matrix.Translation(-foot))
            for o in objs:
                d = o.copy()  # shares the mesh
                scene.collection.objects.link(d)
                d.matrix_world = m @ o.matrix_world
                d.hide_render = False
                made.append(d)
    cam.data.ortho_scale = F
    cam.data.clip_start, cam.data.clip_end = 1.0, 2000.0
    cam.matrix_world = Matrix.Translation(Vector((0.0, -1000.0, F / 2))) @ Matrix.Rotation(math.pi / 2, 4, "X")
    img = render(TILE)
    for d in made:
        bpy.data.objects.remove(d, do_unlink=True)
    return img


# ---------------------------------------------------------------- atlas
cam = setup_render(TILE)
cells = []
if MODE == "fronds":
    for c in JOB["cells"]:
        img = frond_from_image(c) if "image" in c else frond_from_scan(c, cam)
        cells.append(fit_cell(img))
else:
    F = JOB.get("frame", 1.6)  # in specimen heights
    for c in JOB["cells"]:
        cells.append(stems_cell(c, cam, F))
assert len(cells) <= GX * GY
bpy.data.objects.remove(cam, do_unlink=True)

# Level each cell's covered mean luminance to the median of the cells.
lum = []
for c in cells:
    a = c[..., 3]
    m = a > 0.5
    col = c[..., :3] / np.maximum(a[..., None], 1e-6)
    lum.append(float((col[m] @ np.array([0.2126, 0.7152, 0.0722])).mean()) if m.any() else 0.0)
target = float(np.median([l for l in lum if l > 0]))
if JOB.get("level", True):
    for k, c in enumerate(cells):
        if lum[k] > 0:
            c[..., :3] *= min(4.0, target / lum[k])
atlas = np.zeros((GY * TILE, GX * TILE, 4))
for k, c in enumerate(cells):
    r, cc = k // GX, k % GX
    atlas[r * TILE:(r + 1) * TILE, cc * TILE:(cc + 1) * TILE] = c
a = atlas[..., 3]
col = np.where(a[..., None] > 1e-6, atlas[..., :3] / np.maximum(a[..., None], 1e-6), 0)
filled = a > 1e-3
for _ in range(32):
    if filled.all():
        break
    sh = [np.roll(col, s_, axis=ax) for ax in (0, 1) for s_ in (1, -1)]
    fs = [np.roll(filled, s_, axis=ax) for ax in (0, 1) for s_ in (1, -1)]
    num = sum(x * f[..., None] for x, f in zip(sh, fs))
    den = sum(f.astype(float) for f in fs)
    new = (~filled) & (den > 0)
    col[new] = num[new] / den[new][:, None]
    filled = filled | new
lin = np.clip(col, 0, 1)
op = np.clip(a * JOB.get("opacity_gain", 1.0), 0, 1)
emit("leaf_colour", lin_to_srgb(lin).astype(np.float32), True)
emit("leaf_opacity", op.astype(np.float32), False)
cov = op > 0.5
crown = [float(x) for x in (lin[cov].mean(axis=0) if cov.any() else [0.2, 0.3, 0.1])]
# The widest and tallest content over the cells, as fractions of a cell.
wf = hf = 0.0
for c in cells:
    ys, xs = np.nonzero(c[..., 3] > 0.02)
    if len(xs):
        wf = max(wf, 2 * max(TILE / 2 - xs.min(), xs.max() + 1 - TILE / 2) / TILE)
        hf = max(hf, (TILE - ys.min()) / TILE)
wf, hf = min(1.0, wf * 1.02), min(1.0, hf * 1.01)

# ---------------------------------------------------------------- meshes
for o in list(bpy.data.objects):
    bpy.data.objects.remove(o, do_unlink=True)
mat = bpy.data.materials.new("leaf")
U0, U1 = (0.5 - wf / 2) / GX, (0.5 + wf / 2) / GX  # cell 0, Blender v from the bottom
V0 = 1.0 - 1.0 / GY


def mesh_object(name, verts, faces, uvs):
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    uvl = me.uv_layers.new(name="UVMap")
    for poly in me.polygons:
        for li in poly.loop_indices:
            uvl.data[li].uv = uvs[me.loops[li].vertex_index]
    me.normals_split_custom_set([(0.0, 0.0, 1.0)] * len(me.loops))
    me.materials.append(mat)
    ob = bpy.data.objects.new(name, me)
    scene.collection.objects.link(ob)
    return ob


def profile(s, kind, jit):
    """Angle above the horizontal (radians) at arc length s in [0, 1]."""
    if kind == "bracken":
        if s < 0.32:
            return math.radians(84 + 3 * jit)
        t = min(1.0, (s - 0.32) / 0.18)
        return math.radians((84 + 3 * jit) * (1 - t) + (12 + 6 * jit) * t - (28 * max(0.0, s - 0.5) / 0.5))
    return math.radians(72 + 8 * jit - (105 + 10 * jit) * s ** 1.4)


JIT = [0.0, 0.7, -0.5, 0.3, -0.8, 0.5, -0.2, 0.9]
LEN = [1.0, 0.86, 0.94, 0.8, 0.97, 0.9, 0.84, 0.92]


def frond_plant(name, n, seg, kind):
    verts, faces, uvs = [], [], []
    hw = wf / 2  # strip half width, frond length 1
    for i in range(n):
        yaw = 2 * math.pi * i / n + 0.35 * JIT[i % 8]
        d = Vector((math.cos(yaw), math.sin(yaw), 0.0))
        side = Vector((-d.y, d.x, 0.0))
        L = LEN[i % 8]
        p = d * (0.16 if kind == "bracken" else 0.03)
        b = len(verts)
        for k in range(seg + 1):
            s = k / seg
            if k > 0:
                # Integrate the profile over the segment (midpoint angle).
                ang = profile((k - 0.5) / seg, kind, JIT[i % 8])
                p = p + (d * math.cos(ang) + Vector((0, 0, 1)) * math.sin(ang)) * (L / seg)
            for sgn in (-1, 1):
                verts.append(tuple(p + side * (sgn * hw * L)))
                uvs.append((U0 if sgn < 0 else U1, V0 + s / GY))
        for k in range(seg):
            q = b + 2 * k
            faces += [(q, q + 1, q + 3), (q, q + 3, q + 2)]
    return mesh_object(name, verts, faces, uvs)


def stem_cards(name, n):
    verts, faces, uvs = [], [], []
    w, h = wf * F, hf * F
    offs = [0.0, 0.09, -0.07, 0.05, -0.1, 0.03]
    leans = [0.0, 0.04, -0.05, 0.03, -0.03, 0.05]
    for i in range(n):
        ang = i * math.pi / n + 0.2 * JIT[i % 8]
        ca, sa = math.cos(ang), math.sin(ang)
        nx, ny = -sa, ca
        b = len(verts)
        for (s_, z), uv in zip([(-w / 2, 0), (w / 2, 0), (w / 2, h), (-w / 2, h)],
                               [(U0, V0), (U1, V0), (U1, V0 + hf / GY), (U0, V0 + hf / GY)]):
            o = offs[i % 6] * w + (leans[i % 6] * h if z > 0 else 0)
            verts.append((s_ * ca + o * nx, s_ * sa + o * ny, z))
            uvs.append(uv)
        faces += [(b, b + 1, b + 2), (b, b + 2, b + 3)]
    return mesh_object(name, verts, faces, uvs)


if MODE == "fronds":
    kind = JOB["profile"]
    l0 = frond_plant("lod0", JOB["fronds"][0], JOB["segments"][0], kind)
    l1 = frond_plant("lod1", JOB["fronds"][1], JOB["segments"][1], kind)
else:
    l0 = stem_cards("lod0", JOB["cards"][0])
    l1 = stem_cards("lod1", JOB["cards"][1])
v0 = np.array([v.co[:] for v in l0.data.vertices])
ext = [float(v0[:, 0].max() - v0[:, 0].min()), float(v0[:, 1].max() - v0[:, 1].min()), float(v0[:, 2].max())]
tris = [len(l0.data.polygons), len(l1.data.polygons)]
bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, NAME + ".glb"), export_format="GLB", export_image_format="NONE",
                          export_materials="EXPORT", export_yup=True, export_apply=True, export_texcoords=True,
                          export_normals=True, export_tangents=True, export_cameras=False, export_lights=False)
info = {"name": NAME, "kind": "cover", "tris": tris, "height": ext[2], "radius": max(ext[0], ext[1]) / 2, "extent": ext,
        "crown_rgb": crown, "bark_rgb": crown, "files": WRITTEN, "cells": len(cells), "grid": [GX, GY],
        "cell_luma": lum, "content": [wf, hf]}
json.dump(info, open(os.path.join(OUT, "prep.json"), "w"), indent=1)
print("PREP-DONE", NAME, tris, "extent %.3f %.3f %.3f" % tuple(ext), "cells", len(cells), "content %.2f %.2f" % (wf, hf))
