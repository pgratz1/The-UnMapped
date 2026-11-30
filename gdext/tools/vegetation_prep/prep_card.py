"""Bake a ground-cover clump into alpha-tested cards (spec V3D-08 5.4, as built with Blender).

  BLENDER_USER_RESOURCES=... blender -b --factory-startup -noaudio --python prep_card.py -- <job.json> <out dir>

Poly Haven's grass, dry grass and fern are dense geometry (up to 1.6 M triangles a clump), which
no decimation brings to 48 triangles with its outline. So the clump is rendered from the side at
four yaws (Cycles, diffuse colour and coverage, averaged) into one colour and opacity map, and
the model is a tuft of crossed vertical cards with that map: LOD 0 `cards` cards (2 triangles
each), LOD 1 two. Leaf litter (`flat: true`) is the same bake seen from above on two crossed
quads lying on the ground; with `arch: true` (the fern) that top view lies on a grid that rises from
the centre and droops at the edge, as fronds do. With `clumps` (the grasses, V3D-08 tuning round:
the four-yaw average of a low clump scaled up read as a carpet of stiff pyramids) each named clump
is rendered once from the side, crisp, into its own tile of a 2 x 2 atlas at one common scale, and
LOD 0 is one card per clump at its own size, yaw, offset and lean (LOD 1 the first two crossed).
With `clump_list` (V3D-09 3.4, cover c6) each clump comes from its own file and node-name prefix and is
rendered once, from the side or from `elev_deg` above (the clovers lie flat), into cell k of a
`grid` (4 x 2: column k mod 4, row k / 4 from the top) at one common scale, its base on the cell's
bottom edge; the mesh is `cell_cards` crossed full-cell cards (LOD 0 and LOD 1) whose UVs address
cell 0 (u 0 to 1/4, glTF v 0 to 1/2); the viewer adds the cell's offset per instance.
Output as prep_model.py: <name>.glb (lod0, lod1; material leaf),
<name>_leaf_colour_<res>.jpg, <name>_leaf_opacity_<res>.png and prep.json.
"""
import bpy, json, math, os, sys
import numpy as np
from mathutils import Matrix, Vector
import OpenImageIO as oiio

argv = sys.argv[sys.argv.index("--") + 1:]
JOB = json.load(open(argv[0]))
NAME = JOB["name"]
OUT = os.path.join(argv[1], NAME)
os.makedirs(OUT, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
WRITTEN = []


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


CLUMPS = JOB.get("clumps")
CLIST = JOB.get("clump_list")
TILES = []  # (u0, v0, u1, v1, width, height) per clump: UV rectangle and size in metres

if CLIST:
    gx, gy = JOB.get("grid", [4, 2])
    tile = JOB.get("tile_px", 512)
    groups, loaded = [], {}
    for c in CLIST:
        if c["file"] not in loaded:
            before = set(bpy.data.objects)
            bpy.ops.import_scene.gltf(filepath=c["file"])
            loaded[c["file"]] = [o for o in bpy.data.objects if o not in before and o.type == "MESH"]
        g = [o for o in loaded[c["file"]] if o.name.startswith(c["prefix"])]
        assert g, "no clump " + c["prefix"]
        pts = [o.matrix_world @ Vector(q) for o in g for q in o.bound_box]
        groups.append((g, pts, math.radians(c.get("elev_deg", 0.0))))
    allobjs = [o for v in loaded.values() for o in v]
    F = max(max(max(p[i] for p in pts) - min(p[i] for p in pts) for i in range(3)) for _, pts, _ in groups) * 1.04
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = JOB.get("samples", 32)
    scene.cycles.use_denoising = False
    scene.cycles.max_bounces = 0
    scene.cycles.filter_width = 0.8
    scene.render.film_transparent = True
    scene.render.resolution_x = scene.render.resolution_y = tile
    scene.render.resolution_percentage = 100
    scene.view_layers[0].use_pass_diffuse_color = True
    scene.world = bpy.data.worlds.new("w")
    scene.render.image_settings.file_format = "OPEN_EXR_MULTILAYER"
    cam_data = bpy.data.cameras.new("cam")
    cam_data.type = "ORTHO"
    cam_data.ortho_scale = F
    cam_data.clip_start, cam_data.clip_end = 900.0, 1100.0
    cam = bpy.data.objects.new("cam", cam_data)
    scene.collection.objects.link(cam)
    scene.camera = cam
    atlas_c = np.zeros((gy * tile, gx * tile, 3))
    atlas_a = np.zeros((gy * tile, gx * tile))
    for k, (g, pts, e) in enumerate(groups):
        for o in allobjs:
            o.hide_render = o not in g
        lo = Vector([min(p[i] for p in pts) for i in range(3)])
        hi = Vector([max(p[i] for p in pts) for i in range(3)])
        c = (lo + hi) / 2
        d = Vector((0.0, math.cos(e), -math.sin(e)))
        up = Vector((0.0, math.sin(e), math.cos(e)))
        low = min((p - c).dot(up) for p in pts)
        target = c + up * (low + F / 2)
        cam.location = target - d * 1000.0
        cam.rotation_euler = (math.pi / 2 - e, 0, 0)
        tmp = os.path.join(OUT, "_bake.exr")
        scene.render.filepath = tmp
        bpy.ops.render.render(write_still=True)
        img = oiio.ImageBuf(tmp)
        names = img.spec().channelnames
        p_ = np.asarray(img.get_pixels(oiio.FLOAT)).reshape(tile, tile, -1)
        a = p_[..., names.index("ViewLayer.Combined.A")]
        dc = np.stack([p_[..., names.index("ViewLayer.DiffCol." + ch)] for ch in "RGB"], -1)
        os.remove(tmp)
        r, cc = k // gx, k % gx
        atlas_c[r * tile:(r + 1) * tile, cc * tile:(cc + 1) * tile] = dc
        atlas_a[r * tile:(r + 1) * tile, cc * tile:(cc + 1) * tile] = a
    bpy.data.objects.remove(cam, do_unlink=True)
    col = np.where(atlas_a[..., None] > 1e-6, atlas_c / np.maximum(atlas_a[..., None], 1e-6), 0)
    filled = atlas_a > 1e-3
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
    srgb = np.where(lin <= 0.0031308, lin * 12.92, 1.055 * np.power(lin, 1 / 2.4) - 0.055)
    op = np.clip(atlas_a * JOB.get("opacity_gain", 1.0), 0, 1)
    emit("leaf_colour", srgb.astype(np.float32), True)
    emit("leaf_opacity", op.astype(np.float32), False)
    cover = op > 0.5
    crown = [float(x) for x in (lin[cover].mean(axis=0) if cover.any() else [0.2, 0.3, 0.1])]
    fw = fh = F
    flat = False
    CELL_UV = (0.0, 1.0 - 1.0 / gy, 1.0 / gx, 1.0)
elif CLUMPS:
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=JOB["file"])
    objs = [o for o in bpy.data.objects if o not in before and o.type == "MESH"]
    for o in list(bpy.data.objects):
        o.hide_render = True
    groups = []
    for word in CLUMPS:
        g = [o for o in objs if o.name.endswith(word) or ("_" + word + "_") in o.name or o.name.endswith("_" + word)]
        assert g, "no clump " + word
        pts = [o.matrix_world @ Vector(c) for o in g for c in o.bound_box]
        groups.append((g, min(p.x for p in pts), max(p.x for p in pts), min(p.y for p in pts), max(p.y for p in pts),
                       min(p.z for p in pts), max(p.z for p in pts)))
    F = max(max(x1 - x0, z1 - z0) for _, x0, x1, _, _, z0, z1 in groups) * 1.04
    tile = JOB.get("tile_px", 512)
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = JOB.get("samples", 32)
    scene.cycles.use_denoising = False
    scene.cycles.max_bounces = 0
    scene.cycles.filter_width = 0.8
    scene.render.film_transparent = True
    scene.render.resolution_x = scene.render.resolution_y = tile
    scene.render.resolution_percentage = 100
    scene.view_layers[0].use_pass_diffuse_color = True
    scene.world = bpy.data.worlds.new("w")
    scene.render.image_settings.file_format = "OPEN_EXR_MULTILAYER"
    cam_data = bpy.data.cameras.new("cam")
    cam_data.type = "ORTHO"
    cam_data.ortho_scale = F
    cam = bpy.data.objects.new("cam", cam_data)
    scene.collection.objects.link(cam)
    scene.camera = cam
    slab = JOB.get("slab", 1.0)
    atlas_c = np.zeros((2 * tile, 2 * tile, 3))
    atlas_a = np.zeros((2 * tile, 2 * tile))
    for i, (g, x0, x1, y0, y1, z0, z1) in enumerate(groups):
        for o in objs:
            o.hide_render = o not in g
        cx, cy, D = (x0 + x1) / 2, (y0 + y1) / 2, y1 - y0
        cam.location = (cx, cy - 1000.0, z0 + F / 2)
        cam.rotation_euler = (math.pi / 2, 0, 0)
        cam_data.clip_start = 1000.0 - slab * D / 2
        cam_data.clip_end = 1000.0 + slab * D / 2
        tmp = os.path.join(OUT, "_bake.exr")
        scene.render.filepath = tmp
        bpy.ops.render.render(write_still=True)
        img = oiio.ImageBuf(tmp)
        names = img.spec().channelnames
        p = np.asarray(img.get_pixels(oiio.FLOAT)).reshape(tile, tile, -1)
        a = p[..., names.index("ViewLayer.Combined.A")]
        dc = np.stack([p[..., names.index("ViewLayer.DiffCol." + c)] for c in "RGB"], -1)
        os.remove(tmp)
        r, c = i // 2, i % 2
        atlas_c[r * tile:(r + 1) * tile, c * tile:(c + 1) * tile] = dc
        atlas_a[r * tile:(r + 1) * tile, c * tile:(c + 1) * tile] = a
        w, h = (x1 - x0) * 1.04, (z1 - z0) * 1.02
        ut0, ut1 = 0.5 - w / (2 * F), 0.5 + w / (2 * F)
        vt1 = h / F
        # Blender UVs: v = 1 is the image's top row; tile row r from the top.
        TILES.append(((c + ut0) / 2, 1 - (r + 1) / 2, (c + ut1) / 2, 1 - (r + 1) / 2 + vt1 / 2, w, h))
    bpy.data.objects.remove(cam, do_unlink=True)
    col = np.where(atlas_a[..., None] > 1e-6, atlas_c / np.maximum(atlas_a[..., None], 1e-6), 0)
    a = atlas_a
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
    srgb = np.where(lin <= 0.0031308, lin * 12.92, 1.055 * np.power(lin, 1 / 2.4) - 0.055)
    op = np.clip(a * JOB.get("opacity_gain", 1.0), 0, 1)
    # The 1k files' seed heads are cut-out quads whose colour map is black there (the
    # alpha map is not in the set): texels darker than `drop_dark` (linear) are cut.
    if JOB.get("drop_dark"):
        op[lin.mean(axis=-1) < JOB["drop_dark"]] = 0
    emit("leaf_colour", srgb.astype(np.float32), True)
    emit("leaf_opacity", op.astype(np.float32), False)
    cover = op > 0.5
    crown = [float(x) for x in (lin[cover].mean(axis=0) if cover.any() else [0.2, 0.3, 0.1])]
    fw = max(t[4] for t in TILES)
    fh = max(t[5] for t in TILES)
    flat = False
elif JOB.get("atlas"):
    # A leaf atlas (ambientCG): no bake, its colour and opacity resized, the cards flat.
    def rd(p, n):
        b = oiio.ImageBufAlgo.resize(oiio.ImageBuf(p), filtername="lanczos3", roi=oiio.ROI(0, n, 0, n // 2 if JOB.get("half") else n, 0, 1, 0, 4))
        return np.asarray(b.get_pixels(oiio.FLOAT))
    n = JOB.get("px_atlas", 512)
    c = rd(JOB["atlas"]["colour"], n)
    o = rd(JOB["atlas"]["opacity"], n)
    emit("leaf_colour", c[..., :3].astype(np.float32), True)
    emit("leaf_opacity", o[..., 0].astype(np.float32), False)
    lin_c = np.where(c[..., :3] <= 0.04045, c[..., :3] / 12.92, np.power((c[..., :3] + 0.055) / 1.055, 2.4))
    m = o[..., 0] > 0.5
    crown = [float(x) for x in lin_c[m].mean(axis=0)]
    fw = fh = 1.0
    flat = True
    for ob in list(bpy.data.objects):
        bpy.data.objects.remove(ob, do_unlink=True)
else:
  before = set(bpy.data.objects)
  bpy.ops.import_scene.gltf(filepath=JOB["file"])
  objs = [o for o in bpy.data.objects if o not in before and o.type == "MESH"]
  for o in list(bpy.data.objects):
      if o.type != "MESH":
          o.hide_render = True
  # Pick one clump when the file holds several (the job names a node-name word, else all).
  if JOB.get("only"):
      keep = [o for o in objs if JOB["only"] in o.name]
      for o in objs:
          if o not in keep:
              o.hide_render = True
      objs = keep
  pts = [o.matrix_world @ Vector(c) for o in objs for c in o.bound_box]
  x0 = min(p.x for p in pts); x1 = max(p.x for p in pts)
  y0 = min(p.y for p in pts); y1 = max(p.y for p in pts)
  z0 = min(p.z for p in pts); z1 = max(p.z for p in pts)
  cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
  W = max(x1 - x0, y1 - y0)
  H = z1 - z0
  flat = JOB.get("flat", False)

  scene.render.engine = "CYCLES"
  scene.cycles.device = "CPU"
  scene.cycles.samples = JOB.get("samples", 32)
  scene.cycles.use_denoising = False
  scene.cycles.max_bounces = 0
  scene.render.film_transparent = True
  px = JOB.get("px", [512, 512] if flat else ([512, 256] if W > 1.8 * H else [512, 512]))
  scene.render.resolution_x, scene.render.resolution_y = px
  scene.render.resolution_percentage = 100
  scene.view_layers[0].use_pass_diffuse_color = True
  scene.world = bpy.data.worlds.new("w")
  scene.render.image_settings.file_format = "OPEN_EXR_MULTILAYER"
  cam_data = bpy.data.cameras.new("cam")
  cam_data.type = "ORTHO"
  cam = bpy.data.objects.new("cam", cam_data)
  scene.collection.objects.link(cam)
  scene.camera = cam
  fw = W * 1.02
  fh = fw * px[1] / px[0]
  if not flat and fh < H * 1.02:
      fh = H * 1.02
      fw = fh * px[0] / px[1]
  cam_data.ortho_scale = max(fw, fh)
  cam_data.clip_end = 5000
  acc_c = np.zeros((px[1], px[0], 3))
  acc_a = np.zeros((px[1], px[0]))
  views = 1 if flat else 4
  for k in range(views):
      tmp = os.path.join(OUT, "_bake.exr")
      if flat:
          cam.location = (cx, cy, z1 + 100)
          cam.rotation_euler = (0, 0, 0)
      else:
          yaw = k * math.pi / 2
          cam.location = (cx + math.sin(yaw) * 1000, cy - math.cos(yaw) * 1000, z0 + fh / 2)
          cam.rotation_euler = (math.pi / 2, 0, yaw)
      scene.render.filepath = tmp
      bpy.ops.render.render(write_still=True)
      img = oiio.ImageBuf(tmp)
      names = img.spec().channelnames
      p = np.asarray(img.get_pixels(oiio.FLOAT)).reshape(px[1], px[0], -1)
      a = p[..., names.index("ViewLayer.Combined.A")]
      dc = np.stack([p[..., names.index("ViewLayer.DiffCol." + c)] for c in "RGB"], -1)
      acc_c += dc
      acc_a += a
      os.remove(tmp)
  a = acc_a / views
  col = np.where(acc_a[..., None] > 1e-6, acc_c / np.maximum(acc_a[..., None], 1e-6), 0)
  filled = a > 1e-3
  for _ in range(32):
      if filled.all():
          break
      sh = [np.roll(col, s, axis=ax) for ax in (0, 1) for s in (1, -1)]
      fs = [np.roll(filled, s, axis=ax) for ax in (0, 1) for s in (1, -1)]
      num = sum(s * f[..., None] for s, f in zip(sh, fs))
      den = sum(f.astype(float) for f in fs)
      new = (~filled) & (den > 0)
      col[new] = num[new] / den[new][:, None]
      filled = filled | new
  lin = np.clip(col, 0, 1)
  srgb = np.where(lin <= 0.0031308, lin * 12.92, 1.055 * np.power(lin, 1 / 2.4) - 0.055)
  op = np.clip(a * JOB.get("opacity_gain", 1.0), 0, 1)
  emit("leaf_colour", srgb.astype(np.float32), True)
  emit("leaf_opacity", op.astype(np.float32), False)
  cover = op > 0.5
  crown = [float(x) for x in (lin[cover].mean(axis=0) if cover.any() else [0.2, 0.3, 0.1])]

# The cards: vertical quads around the centre (base at 0, width fw, height fh), or for flat
# litter two crossed quads lying on the ground.
for o in list(bpy.data.objects):
    bpy.data.objects.remove(o, do_unlink=True)
mat = bpy.data.materials.new("leaf")


def clump_cards(name, n):
    # One card per clump tile: its own width and height, yaw spread over a half turn with a
    # fixed jitter, offset off the centre and leaning, normals straight up (the shader bends
    # them up anyway).
    verts, faces, uvs, nrm = [], [], [], []
    jit = [0.0, 0.31, -0.22, 0.17]
    offs = [0.10, -0.14, 0.06, -0.08]
    leans = [0.10, -0.08, 0.12, -0.06]
    for i in range(n):
        u0, v0, u1, v1, w, h = TILES[i % len(TILES)]
        ang = i * math.pi / n + jit[i % 4]
        ca, sa = math.cos(ang), math.sin(ang)
        nx, ny = -sa, ca
        off = offs[i % 4] * fw
        lean = leans[i % 4] * h
        b = len(verts)
        for (s_, z), uv in zip([(-w / 2, 0), (w / 2, 0), (w / 2, h), (-w / 2, h)], [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]):
            o = off + (lean if z > 0 else 0)
            verts.append((s_ * ca + o * nx, s_ * sa + o * ny, z))
            uvs.append(uv)
            nrm.append((0, 0, 1))
        faces += [(b, b + 1, b + 2), (b, b + 2, b + 3)]
    return mesh_object(name, verts, faces, uvs, nrm)


def arch_grid(name, k):
    # The top view on a (k+1) x (k+1) grid: height A fw sin(pi min(r, 1.05) / 1.1), r the
    # distance from the centre over the half width, so fronds rise from the centre, peak at
    # half way and droop to their tips.
    verts, faces, uvs, nrm = [], [], [], []
    A = JOB.get("arch_height", 0.4)
    for j in range(k + 1):
        for i in range(k + 1):
            u, v = i / k, j / k
            x, y = (u - 0.5) * fw, (v - 0.5) * fw
            r = math.hypot(x, y) / (fw / 2)
            verts.append((x, y, 0.02 + A * fw * math.sin(math.pi * min(r, 1.05) / 1.1)))
            uvs.append((u, v))
            nrm.append((0, 0, 1))
    for j in range(k):
        for i in range(k):
            a = j * (k + 1) + i
            faces += [(a, a + 1, a + k + 2), (a, a + k + 2, a + k + 1)]
    return mesh_object(name, verts, faces, uvs, nrm)


def mesh_object(name, verts, faces, uvs, nrm):
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    uvl = me.uv_layers.new(name="UVMap")
    for poly in me.polygons:
        for li in poly.loop_indices:
            uvl.data[li].uv = uvs[me.loops[li].vertex_index]
    me.normals_split_custom_set([nrm[me.loops[i].vertex_index] for i in range(len(me.loops))])
    me.materials.append(mat)
    ob = bpy.data.objects.new(name, me)
    scene.collection.objects.link(ob)
    return ob


def cards(name, n):
    verts, faces, uvs, nrm = [], [], [], []
    hw = fw / 2
    for i in range(n):
        if flat:
            ang = i * math.pi / 2 / max(1, n)
            ca, sa = math.cos(ang), math.sin(ang)
            corners = [(-hw, -hw), (hw, -hw), (hw, hw), (-hw, hw)]
            b = len(verts)
            for (u, v), uv in zip(corners, [(0, 0), (1, 0), (1, 1), (0, 1)]):
                verts.append((u * ca - v * sa, u * sa + v * ca, 0.02 + 0.01 * i))
                uvs.append(uv)
                nrm.append((0, 0, 1))
            faces += [(b, b + 1, b + 2), (b, b + 2, b + 3)]
            continue
        ang = i * math.pi / n
        ca, sa = math.cos(ang), math.sin(ang)
        tilt = JOB.get("tilt", 0.12) * fh
        b = len(verts)
        for (s, z), uv in zip([(-hw, 0), (hw, 0), (hw, fh), (-hw, fh)], [(0, 0), (1, 0), (1, 1), (0, 1)]):
            off = tilt if z > 0 else 0
            verts.append((s * ca - off * sa * (1 if i % 2 else -1), s * sa + off * ca * (1 if i % 2 else -1), z))
            uvs.append(uv)
            n_ = Vector((-sa, ca, 0)) + Vector((0, 0, 0.8))
            nrm.append(tuple(n_.normalized()))
        faces += [(b, b + 1, b + 2), (b, b + 2, b + 3)]
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    uvl = me.uv_layers.new(name="UVMap")
    for poly in me.polygons:
        for li in poly.loop_indices:
            uvl.data[li].uv = uvs[me.loops[li].vertex_index]
    me.normals_split_custom_set([nrm[me.loops[i].vertex_index] for i in range(len(me.loops))])
    me.materials.append(mat)
    ob = bpy.data.objects.new(name, me)
    scene.collection.objects.link(ob)
    return ob


def cell_cards(name, n):
    # n crossed vertical cards, each the whole cell (F x F), base at 0, normals straight up.
    verts, faces, uvs, nrm = [], [], [], []
    u0, v0, u1, v1 = CELL_UV
    for i in range(n):
        ang = i * math.pi / n
        ca, sa = math.cos(ang), math.sin(ang)
        b = len(verts)
        for (s_, z), uv in zip([(-fw / 2, 0), (fw / 2, 0), (fw / 2, fh), (-fw / 2, fh)], [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]):
            verts.append((s_ * ca, s_ * sa, z))
            uvs.append(uv)
            nrm.append((0, 0, 1))
        faces += [(b, b + 1, b + 2), (b, b + 2, b + 3)]
    return mesh_object(name, verts, faces, uvs, nrm)


if CLIST:
    l0 = cell_cards("lod0", JOB.get("cell_cards", [3, 2])[0])
    l1 = cell_cards("lod1", JOB.get("cell_cards", [3, 2])[1])
elif CLUMPS:
    l0 = clump_cards("lod0", JOB.get("cards", 4))
    l1 = clump_cards("lod1", 2)
elif JOB.get("arch"):
    l0 = arch_grid("lod0", JOB.get("grid", 6))
    l1 = arch_grid("lod1", 3)
else:
    l0 = cards("lod0", JOB.get("cards", 4))
    l1 = cards("lod1", 2 if not flat else 1)
tris = [len(l0.data.polygons), len(l1.data.polygons)]
bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, NAME + ".glb"), export_format="GLB", export_image_format="NONE",
                          export_materials="EXPORT", export_yup=True, export_apply=True, export_texcoords=True,
                          export_normals=True, export_tangents=True, export_cameras=False, export_lights=False)
ez = fh if not flat else (JOB.get("arch_height", 0.4) * fw if JOB.get("arch") else 0.03)
info = {"name": NAME, "kind": "cover", "tris": tris, "height": fh, "radius": fw / 2, "extent": [fw, fw, ez],
        "crown_rgb": crown, "bark_rgb": crown, "files": WRITTEN}
json.dump(info, open(os.path.join(OUT, "prep.json"), "w"), indent=1)
print("PREP-DONE", NAME, tris, "fw %.2f fh %.2f" % (fw, fh))
