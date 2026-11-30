"""Render foliage tiles (branch sprays, leaf clusters) from a CC0 tree model (V3D-08 second tuning round).

Run by hand in Blender's background mode (gdext/README.md, "Real models and ground cover"):

  blender -b --factory-startup -noaudio --python render_tiles.py -- <job.json> <out dir>

The job names a Poly Haven glTF ("source") and its crops. Each crop is an orthographic view of
part of the model, cut to a slab by the camera's clip range so only one branch (or one layer of
the crown) shows:

  top:  from above, the frame starting at the trunk axis of object "obj" and running "length" m
        outward at "dir_deg", "width" m across, the slab "z" = [z0, z1]; the stem is at the
        tile's left edge (u = 0).
  side: from outside the crown looking in at "dir_deg", the frame centred at radius "r" and
        height "zc", "length" (across) by "width" (up), "depth" m of crown behind the front.

Each crop writes <out>/<name>.png (RGBA, sRGB albedo from Cycles' diffuse colour pass, alpha
from coverage) and <out>/<name>_n.png (tangent-space normal, OpenGL convention: x the tile's
right, y its up, z towards the viewer). With "sheet": true it also writes sheet.png, every crop
on grey in job order, eight to a row. Inputs are untrusted data: they are only parsed.
"""
import bpy, json, math, os, sys
import numpy as np
from mathutils import Matrix, Vector

sys.dont_write_bytecode = True
argv = sys.argv[sys.argv.index("--") + 1:]
JOB = json.load(open(argv[0]))
OUT = argv[1]
os.makedirs(OUT, exist_ok=True)
import OpenImageIO as oiio  # bundled with Blender

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
bpy.ops.import_scene.gltf(filepath=JOB["source"])
objs = [o for o in bpy.data.objects if o.type == "MESH"]
objs.sort(key=lambda o: o.name)


def axis_of(o):
    """The trunk axis: the mean x, y of the lowest 3 % of the object's vertices (world)."""
    mw = o.matrix_world
    vs = np.array([tuple(mw @ v.co) for v in o.data.vertices], dtype=np.float64)
    z0, z1 = vs[:, 2].min(), vs[:, 2].max()
    low = vs[vs[:, 2] <= z0 + 0.03 * (z1 - z0)]
    return (float(low[:, 0].mean()), float(low[:, 1].mean()), float(z0), float(z1))


AX = [axis_of(o) for o in objs]
for o, a in zip(objs, AX):
    print("OBJ", o.name, "axis %.3f %.3f z %.3f..%.3f" % a)

scene.render.engine = "CYCLES"
scene.cycles.device = "CPU"
scene.cycles.samples = JOB.get("samples", 32)
scene.cycles.use_denoising = False
scene.cycles.max_bounces = 0
scene.render.film_transparent = True
scene.render.use_persistent_data = True
scene.render.resolution_percentage = 100
vl = scene.view_layers[0]
vl.use_pass_diffuse_color = True
vl.use_pass_normal = True
scene.world = bpy.data.worlds.new("w")
cam_data = bpy.data.cameras.new("cam")
cam_data.type = "ORTHO"
cam = bpy.data.objects.new("cam", cam_data)
scene.collection.objects.link(cam)
scene.camera = cam
scene.render.image_settings.file_format = "OPEN_EXR_MULTILAYER"
TMP = os.path.join(OUT, "_tile.exr")
RES = JOB.get("res", 256)


def render(c):
    cx, cy, zlo, zhi = AX[c.get("obj", 0)]
    t = math.radians(c["dir_deg"])
    d = Vector((math.cos(t), math.sin(t), 0.0))
    perp = Vector((-math.sin(t), math.cos(t), 0.0))
    Z = Vector((0.0, 0.0, 1.0))
    L, W = c["length"], c["width"]
    if c["view"] == "top":
        z0, z1 = c["z"]
        centre = Vector((cx, cy, 0.0)) + d * (c.get("start", 0.0) + L / 2)
        rot = Matrix((d, perp, Z)).transposed()
        cam.location = (centre.x, centre.y, z1 + 1.0)
        cam_data.clip_start = 1.0
        cam_data.clip_end = 1.0 + (z1 - z0)
        right, up, toward = d, perp, Z
    else:
        r, zc, depth = c["r"], c["zc"], c["depth"]
        rot = Matrix((perp, Z, d)).transposed()
        p = Vector((cx, cy, zc)) + d * (r + 1.0)
        cam.location = p
        cam_data.clip_start = 1.0
        cam_data.clip_end = 1.0 + depth
        right, up, toward = perp, Z, d
    cam.rotation_euler = rot.to_euler()
    cam_data.ortho_scale = max(L, W)
    w = RES if L >= W else max(8, int(round(RES * L / W)))
    h = RES if W >= L else max(8, int(round(RES * W / L)))
    scene.render.resolution_x, scene.render.resolution_y = w, h
    scene.render.filepath = TMP
    bpy.ops.render.render(write_still=True)
    img = oiio.ImageBuf(TMP)
    names = img.spec().channelnames
    px = np.asarray(img.get_pixels(oiio.FLOAT)).reshape(h, w, -1)
    os.remove(TMP)
    dc = np.stack([px[..., names.index("ViewLayer.DiffCol." + k)] for k in "RGB"], -1)
    a = px[..., names.index("ViewLayer.Combined.A")]
    n = np.stack([px[..., names.index("ViewLayer.Normal." + k)] for k in "XYZ"], -1)
    nt = np.stack([n @ np.array(right), n @ np.array(up), n @ np.array(toward)], -1)
    nt[..., 2] = np.abs(nt[..., 2])  # a card is seen from both sides
    nt /= np.maximum(np.linalg.norm(nt, axis=-1, keepdims=True), 1e-6)
    nt[a < 1e-3] = (0.0, 0.0, 1.0)
    srgb = np.where(dc <= 0.0031308, dc * 12.92, 1.055 * np.power(np.clip(dc, 0, None), 1 / 2.4) - 0.055)
    return np.clip(srgb, 0, 1), np.clip(a, 0, 1), nt * 0.5 + 0.5


def save(arr, path, ch):
    h, w = arr.shape[:2]
    o = oiio.ImageBuf(oiio.ImageSpec(w, h, ch, oiio.UINT8))
    o.set_pixels(oiio.ROI(0, w, 0, h, 0, 1, 0, ch), arr.reshape(h, w, ch).astype(np.float32))
    o.write(path, oiio.UINT8)


tiles = []
for c in JOB["crops"]:
    col, a, nrm = render(c)
    save(np.concatenate([col, a[..., None]], -1), os.path.join(OUT, c["name"] + ".png"), 4)
    save(nrm, os.path.join(OUT, c["name"] + "_n.png"), 3)
    tiles.append((col, a))
    print("TILE", c["name"], "cover %.3f" % float((a > 0.5).mean()))

if JOB.get("sheet"):
    S = 160
    rows = (len(tiles) + 7) // 8
    sheet = np.full((rows * S, 8 * S, 3), 0.35, np.float32)
    for k, (col, a) in enumerate(tiles):
        h, w = a.shape
        f = S / max(h, w)
        ys = (np.arange(int(h * f)) / f).astype(int)
        xs = (np.arange(int(w * f)) / f).astype(int)
        cc = col[ys][:, xs]
        aa = a[ys][:, xs][..., None]
        r0, c0 = (k // 8) * S, (k % 8) * S
        sheet[r0:r0 + cc.shape[0], c0:c0 + cc.shape[1]] = cc * aa + 0.35 * (1 - aa)
        sheet[r0:r0 + S, c0] = 1.0
        sheet[r0, c0:c0 + S] = 1.0
    save(sheet, os.path.join(OUT, "sheet.png"), 3)
print("TILES-DONE", len(tiles))
