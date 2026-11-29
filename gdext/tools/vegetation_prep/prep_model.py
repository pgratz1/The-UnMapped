"""Prepare one vegetation or rock model for the preview (spec V3D-08 7.3, as built with Blender).

Run by hand, never by the build, in Blender's background mode with a user directory under the
tools folder (gdext/README.md, "Preparing the vegetation assets"):

  BLENDER_USER_RESOURCES=$TOOLS/blender-user $TOOLS/blender-4.5.16/blender -b --factory-startup \
      -noaudio --python prep_model.py -- <job.json> <out dir>

The job file (written by prep_all.py) names the input (WOODLAND NIF files read by nif_reader.py,
or a Poly Haven glTF), the kind (tree, snag, shrub, rock, cover), the triangle budgets of
spec 6.3 and 5.4 and the texture sources. Output, in <out dir>/<name>/:

  <name>.glb                  nodes lod0 .. lodN, materials named (bark, leaf, hull_leaf,
                              hull_bark, impostor, rock), no images
  <name>_<map>_<res>.jpg|png  the maps of spec 7.2, resized and re-encoded
  prep.json                   triangle counts per LOD, crown colour, bounds

Inputs are untrusted data: they are only parsed. Nothing is written outside <out dir>.
"""
import bpy, bmesh, json, math, os, random, sys
import numpy as np
from mathutils import Vector, Matrix

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True  # nothing written beside the scripts (the checkout is synced)
sys.path.insert(0, HERE)
import nif_reader  # noqa: E402

argv = sys.argv[sys.argv.index("--") + 1:]
JOB = json.load(open(argv[0]))
OUT = os.path.join(argv[1], JOB["name"])
os.makedirs(OUT, exist_ok=True)
NAME = JOB["name"]
KIND = JOB["kind"]
RNG = random.Random(JOB.get("seed", 1))

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene


# ---------------------------------------------------------------- images (OpenImageIO)
import OpenImageIO as oiio  # bundled with Blender


def oiio_read(path):
    buf = oiio.ImageBuf(path)
    if buf.has_error:
        raise RuntimeError("cannot read %s: %s" % (path, buf.geterror()))
    return buf


def oiio_resize(buf, w, h):
    spec = buf.spec()
    if spec.width == w and spec.height == h:
        return buf
    return oiio.ImageBufAlgo.resize(buf, filtername="lanczos3", roi=oiio.ROI(0, w, 0, h, 0, 1, 0, spec.nchannels))


def as_array(buf):
    a = buf.get_pixels(oiio.FLOAT)
    return np.asarray(a, dtype=np.float32)


def save_rgb(arr, path, jpg=True):
    h, w = arr.shape[:2]
    spec = oiio.ImageSpec(w, h, 3, oiio.UINT8)
    if jpg:
        spec.attribute("Compression", "jpeg:90")
        spec.attribute("jpeg:subsampling", "4:2:0")
    out = oiio.ImageBuf(spec)
    out.set_pixels(oiio.ROI(0, w, 0, h, 0, 1, 0, 3), np.clip(arr[..., :3], 0, 1).astype(np.float32))
    out.write(path, oiio.UINT8)


def save_grey(arr, path):
    h, w = arr.shape[:2]
    spec = oiio.ImageSpec(w, h, 1, oiio.UINT8)
    out = oiio.ImageBuf(spec)
    out.set_pixels(oiio.ROI(0, w, 0, h, 0, 1, 0, 1), np.clip(arr.reshape(h, w, 1), 0, 1).astype(np.float32))
    out.write(path, oiio.UINT8)


def pot_size(w, h, limit):
    s = max(w, h)
    f = 1.0
    while s * f > limit:
        f /= 2
    return max(4, int(w * f)), max(4, int(h * f))


WRITTEN = []


def emit_map(role, arr, jpg):
    h, w = arr.shape[:2]
    ext = "jpg" if jpg else "png"
    res = "%dk" % (max(w, h) // 1024) if max(w, h) >= 1024 else str(max(w, h))
    fn = "%s_%s_%s.%s" % (NAME, role, res, ext)
    if jpg:
        save_rgb(arr, os.path.join(OUT, fn))
    else:
        save_grey(arr, os.path.join(OUT, fn))
    WRITTEN.append((role, fn, w, h))
    return fn


def texture_maps(src, prefix, limit, flip_green, keep_alpha_as):
    """Write colour, normal and roughness maps of one material from its source files."""
    out = {}
    if src.get("colour"):
        b = oiio_read(src["colour"])
        sp = b.spec()
        w, h = pot_size(sp.width, sp.height, limit)
        a = as_array(oiio_resize(b, w, h))
        if a.shape[2] == 1:
            a = np.repeat(a, 3, axis=2)
        out["colour_arr"] = a
        emit_map(prefix + "_colour", a, True)
        if keep_alpha_as and a.shape[2] >= 4:
            emit_map(prefix + "_opacity", a[..., 3], False)
            out["opacity_arr"] = a[..., 3]
    if src.get("opacity"):
        b = oiio_read(src["opacity"])
        sp = b.spec()
        w, h = pot_size(sp.width, sp.height, limit)
        a = as_array(oiio_resize(b, w, h))
        emit_map(prefix + "_opacity", a[..., 0], False)
        out["opacity_arr"] = a[..., 0]
    if src.get("normal"):
        b = oiio_read(src["normal"])
        sp = b.spec()
        w, h = pot_size(sp.width, sp.height, min(limit, src.get("normal_limit", limit)))
        a = as_array(oiio_resize(b, w, h))[..., :3].copy()
        if flip_green:
            a[..., 1] = 1.0 - a[..., 1]
        emit_map(prefix + "_normal_gl", a, True)
    if src.get("rough"):
        b = oiio_read(src["rough"])
        sp = b.spec()
        w, h = pot_size(sp.width, sp.height, limit)
        a = as_array(oiio_resize(b, w, h))
        emit_map(prefix + "_rough", a[..., min(src.get("rough_channel", 0), a.shape[2] - 1)], False)
    return out


# ---------------------------------------------------------------- geometry input
def material(name, colour_path=None, opacity_path=None, alpha=False):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    if colour_path:
        tex = nt.nodes.new("ShaderNodeTexImage")
        tex.image = bpy.data.images.load(colour_path)
        nt.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
        if alpha and not opacity_path:
            nt.links.new(tex.outputs["Alpha"], bsdf.inputs["Alpha"])
    if opacity_path:
        t2 = nt.nodes.new("ShaderNodeTexImage")
        t2.image = bpy.data.images.load(opacity_path)
        t2.image.colorspace_settings.name = "Non-Color"
        nt.links.new(t2.outputs["Color"], bsdf.inputs["Alpha"])
    if alpha:
        m.blend_method = "CLIP" if hasattr(m, "blend_method") else m.blend_method
    return m


def mesh_from_nif_shapes(shapes, unit):
    """One mesh per class (bark, leaf) from the NIF shapes; positions scaled by unit."""
    by_class = {"bark": [], "leaf": []}
    for s in shapes:
        by_class["leaf" if s["alpha"] else "bark"].append(s)
    objs = {}
    for cls, lst in by_class.items():
        if not lst:
            continue
        verts, faces, uvs, normals = [], [], [], []
        for s in lst:
            w = s["world"]
            base = len(verts)
            for v in s["verts"]:
                x = w[0][0] * v[0] + w[0][1] * v[1] + w[0][2] * v[2] + w[0][3]
                y = w[1][0] * v[0] + w[1][1] * v[1] + w[1][2] * v[2] + w[1][3]
                z = w[2][0] * v[0] + w[2][1] * v[1] + w[2][2] * v[2] + w[2][3]
                verts.append((x * unit, y * unit, z * unit))
            for n in (s["normals"] or [(0, 0, 1)] * len(s["verts"])):
                nx = w[0][0] * n[0] + w[0][1] * n[1] + w[0][2] * n[2]
                ny = w[1][0] * n[0] + w[1][1] * n[1] + w[1][2] * n[2]
                nz = w[2][0] * n[0] + w[2][1] * n[1] + w[2][2] * n[2]
                ln = math.sqrt(nx * nx + ny * ny + nz * nz) or 1
                normals.append((nx / ln, ny / ln, nz / ln))
            uvs.extend(s["uvs"] or [(0, 0)] * len(s["verts"]))
            for t in s["tris"]:
                faces.append((base + t[0], base + t[1], base + t[2]))
        me = bpy.data.meshes.new(cls)
        me.from_pydata(verts, [], faces)
        me.validate(clean_customdata=False)
        uvl = me.uv_layers.new(name="UVMap")
        for poly in me.polygons:
            for li in poly.loop_indices:
                vi = me.loops[li].vertex_index
                u, v = uvs[vi]
                uvl.data[li].uv = (u, 1.0 - v)
        loop_normals = [normals[me.loops[i].vertex_index] for i in range(len(me.loops))]
        try:
            me.normals_split_custom_set(loop_normals)
        except Exception:
            pass
        ob = bpy.data.objects.new(cls, me)
        scene.collection.objects.link(ob)
        objs[cls] = ob
    return objs


def import_gltf(path):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=path)
    new = [o for o in bpy.data.objects if o not in before and o.type == "MESH"]
    if JOB.get("only"):
        for o in new:
            if JOB["only"] not in o.name:
                bpy.data.objects.remove(o, do_unlink=True)
        new = [o for o in bpy.data.objects if o.type == "MESH"]
    for o in new:
        if o.data.shape_keys is not None:
            o.shape_key_clear()
    # One object per material, so bark and leaves of one mesh are told apart.
    for o in list(new):
        if len(o.data.materials) > 1:
            bpy.ops.object.select_all(action="DESELECT")
            o.data = o.data.copy()
            o.select_set(True)
            bpy.context.view_layer.objects.active = o
            bpy.ops.object.mode_set(mode="EDIT")
            bpy.ops.mesh.separate(type="MATERIAL")
            bpy.ops.object.mode_set(mode="OBJECT")
    new = [o for o in bpy.data.objects if o.type == "MESH"]
    # glTF splits vertices at every seam; weld them so decimation can collapse across.
    for o in new:
        bm = bmesh.new()
        bm.from_mesh(o.data)
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
        bm.to_mesh(o.data)
        bm.free()
    # Realise instances into one mesh per material class.
    for o in bpy.data.objects:
        o.select_set(False)
    by_class = {"bark": [], "leaf": [], "rock": []}
    for o in new:
        names = [m.name.lower() for m in o.data.materials if m]
        if KIND in ("rock", "stone"):
            by_class["rock"].append(o)
        elif any(k in n for n in names for k in JOB.get("leaf_words", ["leaf", "leaves", "foliage", "needle", "twig", "grass", "fern", "blade"])):
            by_class["leaf"].append(o)
        else:
            by_class["bark"].append(o)
    objs = {}
    for cls, lst in by_class.items():
        if not lst:
            continue
        for o in lst:
            o.data = o.data.copy()  # make single user so the join does not touch shared data
        ctx = {"active_object": lst[0], "selected_editable_objects": lst, "selected_objects": lst}
        for o in lst:
            o.select_set(True)
        bpy.context.view_layer.objects.active = lst[0]
        bpy.ops.object.make_single_user(type="SELECTED_OBJECTS", object=True, obdata=True)
        bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
        if len(lst) > 1:
            bpy.ops.object.join()
        ob = bpy.context.view_layer.objects.active
        ob.name = cls
        for o in bpy.data.objects:
            o.select_set(False)
        objs[cls] = ob
    for o in list(bpy.data.objects):
        if o.type != "MESH" or o.name not in objs:
            if o not in objs.values():
                bpy.data.objects.remove(o, do_unlink=True)
    return objs


def tri_count(ob):
    return sum(len(p.vertices) - 2 for p in ob.data.polygons)


def apply_mods(ob):
    bpy.context.view_layer.objects.active = ob
    for m in list(ob.modifiers):
        bpy.ops.object.modifier_apply(modifier=m.name)


def duplicate(ob, name):
    o2 = ob.copy()
    o2.data = ob.data.copy()
    o2.name = name
    scene.collection.objects.link(o2)
    return o2


def decimate_to(ob, target):
    n = tri_count(ob)
    if n <= target:
        return
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    ratio = target / n
    for _ in range(16):
        m = ob.modifiers.new("dec", "DECIMATE")
        m.decimate_type = "COLLAPSE"
        m.ratio = ratio
        m.use_collapse_triangulate = True
        apply_mods(ob)
        n2 = tri_count(ob)
        if n2 <= target:
            return
        ratio = target / n2 * 0.9


def thin_cards(ob, keep):
    """Keep a share of the leaf cards (loose parts), scaled up about their centres to keep cover."""
    if keep >= 1.0:
        return
    me = ob.data
    bm = bmesh.new()
    bm.from_mesh(me)
    bm.verts.ensure_lookup_table()
    seen, parts = set(), []
    for f in bm.faces:
        if f.index in seen:
            continue
        stack, part = [f], []
        seen.add(f.index)
        while stack:
            g = stack.pop()
            part.append(g)
            for e in g.edges:
                for h in e.link_faces:
                    if h.index not in seen:
                        seen.add(h.index)
                        stack.append(h)
        parts.append(part)
    RNG.shuffle(parts)
    nkeep = max(1, int(round(len(parts) * keep)))
    s = min(JOB.get("thin_scale_max", 1.6), 1.0 / math.sqrt(keep))
    drop = [f for p in parts[nkeep:] for f in p]
    for p in parts[:nkeep]:
        vs = {v for f in p for v in f.verts}
        c = sum((v.co for v in vs), Vector()) / len(vs)
        for v in vs:
            v.co = c + (v.co - c) * s
    bmesh.ops.delete(bm, geom=drop, context="FACES")
    bm.to_mesh(me)
    bm.free()


def hull(ob, name, target, zmin=None, zmax=None):
    me = ob.data
    pts = [v.co.copy() for v in me.vertices if (zmin is None or v.co.z >= zmin) and (zmax is None or v.co.z <= zmax)]
    bm = bmesh.new()
    for p in pts:
        bm.verts.new(p)
    res = bmesh.ops.convex_hull(bm, input=bm.verts)
    for g in res.get("geom_interior", []):
        if isinstance(g, bmesh.types.BMVert):
            bm.verts.remove(g)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    nm = bpy.data.meshes.new(name)
    bm.to_mesh(nm)
    bm.free()
    o = bpy.data.objects.new(name, nm)
    scene.collection.objects.link(o)
    decimate_to(o, target)
    for p in o.data.polygons:
        p.use_smooth = True
    return o


def set_material(ob, mat):
    ob.data.materials.clear()
    ob.data.materials.append(mat)


def join(objs, name):
    objs = [o for o in objs if o]
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    if len(objs) > 1:
        bpy.ops.object.join()
    o = bpy.context.view_layer.objects.active
    o.name = name
    o.data.name = name
    return o


# ---------------------------------------------------------------- build
if JOB["input"] == "nif":
    shapes = []
    for f in JOB["files"]:
        n = nif_reader.read(f)
        shapes.extend(n.shapes())
    parts = mesh_from_nif_shapes(shapes, JOB.get("unit", 1.0 / 70.0))
else:
    parts = import_gltf(JOB["file"])
    if JOB.get("drop_mesh_words"):
        pass

# Normalise: base at z = 0 (the lowest vertex of the trunk or of everything), centred on x, y.
allv = [o.matrix_world @ v.co for o in parts.values() for v in o.data.vertices]
xs = [v.x for v in allv]; ys = [v.y for v in allv]; zs = [v.z for v in allv]
trunk = parts.get("bark")
if trunk and KIND in ("tree", "snag"):
    tv = [trunk.matrix_world @ v.co for v in trunk.data.vertices]
    low = sorted(tv, key=lambda v: v.z)[: max(3, len(tv) // 20)]
    cx = sum(v.x for v in low) / len(low); cy = sum(v.y for v in low) / len(low)
    base = min(v.z for v in tv)
    # Skyrim trunks reach below the ground; stand the tree on the trunk's 3 % height.
    base = base + 0.03 * (max(zs) - base) if JOB["input"] == "nif" else base
else:
    cx = (min(xs) + max(xs)) / 2; cy = (min(ys) + max(ys)) / 2; base = min(zs)
for o in parts.values():
    o.data.transform(Matrix.Translation((-cx, -cy, -base)) @ o.matrix_world)
    o.matrix_world = Matrix.Identity(4)

allv = [v.co for o in parts.values() for v in o.data.vertices]
H = max(v.z for v in allv)
R = max(max(abs(v.x), abs(v.y)) for v in allv)

# Materials and maps
src = JOB.get("maps", {})
limit_leaf = JOB.get("leaf_size", 2048)
limit_bark = JOB.get("bark_size", 1024)
mats = {}
info = {"name": NAME, "kind": KIND}
crown_rgb = [0.2, 0.3, 0.15]
if "leaf" in parts:
    lm = texture_maps(src.get("leaf", {}), "leaf", limit_leaf, src.get("leaf", {}).get("flip_green", False), keep_alpha_as=not src.get("leaf", {}).get("opacity"))
    if "colour_arr" in lm and "opacity_arr" not in lm:
        lm["opacity_arr"] = np.ones(lm["colour_arr"].shape[:2], np.float32)
        emit_map("leaf_opacity", lm["opacity_arr"], False)
    if "colour_arr" in lm and "opacity_arr" in lm:
        a = lm["opacity_arr"] > 0.5
        c = lm["colour_arr"][..., :3][a]
        if len(c):
            lin = np.where(c <= 0.04045, c / 12.92, np.power((c + 0.055) / 1.055, 2.4))
            crown_rgb = [float(x) for x in lin.mean(axis=0)]
    mats["leaf"] = material("leaf", src.get("leaf", {}).get("colour"), src.get("leaf", {}).get("opacity"), alpha=True)
    set_material(parts["leaf"], mats["leaf"])
bark_rgb = [0.3, 0.25, 0.2]
if "bark" in parts or "rock" in parts:
    key = "rock" if "rock" in parts else "bark"
    bm_ = texture_maps(src.get(key, {}), key, limit_bark, src.get(key, {}).get("flip_green", False), keep_alpha_as=False)
    if "colour_arr" in bm_:
        c = bm_["colour_arr"][..., :3].reshape(-1, 3)
        lin = np.where(c <= 0.04045, c / 12.92, np.power((c + 0.055) / 1.055, 2.4))
        bark_rgb = [float(x) for x in lin.mean(axis=0)]
    mats[key] = material(key, src.get(key, {}).get("colour"))
    set_material(parts[key], mats[key])
    if key == "bark" and JOB.get("bark_uv_scale"):
        su, sv = JOB["bark_uv_scale"]
        for d in parts["bark"].data.uv_layers.active.data:
            d.uv = (d.uv[0] * su, d.uv[1] * sv)
info["crown_rgb"] = crown_rgb
info["bark_rgb"] = bark_rgb

budget = JOB["tris"]  # [l0, l1, l2, (l3)]
lods = []

# LOD 0: the source, decimated to its budget (bark first, leaves keep their cards)
l0 = [duplicate(o, "lod0_" + k) for k, o in parts.items()]
tot = sum(tri_count(o) for o in l0)
if tot > budget[0]:
    share = budget[0] / tot
    for o in l0:
        if o.name.endswith("leaf") and JOB.get("thin_leaves"):
            thin_cards(o, share)
        if tri_count(o) > int(tri_count(o) * share) + 1:
            decimate_to(o, max(8, int(tri_count(o) * share)))
lod0 = join(l0, "lod0")
lods.append(lod0)

# LOD 1
l1 = []
for k, o in parts.items():
    d = duplicate(o, "lod1_" + k)
    l1.append(d)
tot = sum(tri_count(o) for o in l1)
if tot > budget[1]:
    share = budget[1] / tot
    for o in l1:
        if o.name.endswith("leaf") and (JOB["input"] == "nif" or JOB.get("thin_leaves")):
            thin_cards(o, max(0.3 if JOB["input"] == "nif" else 0.0, share))
        if tri_count(o) > int(tri_count(o) * share) + 1:
            decimate_to(o, max(8, int(tri_count(o) * share)))
lod1 = join(l1, "lod1")
lods.append(lod1)

hull_leaf = None
if KIND in ("tree", "snag"):
    # LOD 2: a closed opaque hull where the crown was, and a low trunk
    objs = []
    if "leaf" in parts:
        lz = [v.co.z for v in parts["leaf"].data.vertices]
        hl = hull(parts["leaf"], "lod2_leaf", int(budget[2] * 0.8))
        hull_leaf = bpy.data.materials.new("hull_leaf")
        set_material(hl, hull_leaf)
        objs.append(hl)
        crown_low = min(lz)
    else:
        crown_low = H
    if "bark" in parts:
        hb = hull(parts["bark"], "lod2_bark", max(12, budget[2] - sum(tri_count(o) for o in objs)), zmax=crown_low + 0.5 if "leaf" in parts else None)
        set_material(hb, bpy.data.materials.new("hull_bark") if "leaf" in parts else mats["bark"])
        objs.append(hb)
    lods.append(join(objs, "lod2"))
elif KIND in ("rock", "stone"):
    d = duplicate(lod1, "lod2")
    decimate_to(d, budget[2])
    if tri_count(d) > budget[2]:
        # Islands that do not collapse: the closed hull, in the rock's mean colour.
        bpy.data.objects.remove(d, do_unlink=True)
        d = hull(lod1, "lod2", budget[2])
        set_material(d, bpy.data.materials.new("hull_bark"))
    lods.append(d)
# rocks at LOD 2 keep the rock material; shrubs take the impostor as LOD 2


# ---------------------------------------------------------------- impostor (two crossed cards)
def bake_impostor(src_obj, w_px, h_px, width, height):
    cam_data = bpy.data.cameras.new("cam")
    cam_data.type = "ORTHO"
    cam_data.ortho_scale = max(width, height)
    cam = bpy.data.objects.new("cam", cam_data)
    scene.collection.objects.link(cam)
    scene.camera = cam
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = JOB.get("impostor_samples", 48)
    scene.cycles.use_denoising = False
    scene.render.film_transparent = True
    scene.render.resolution_x = w_px
    scene.render.resolution_y = h_px
    scene.render.resolution_percentage = 100
    scene.cycles.max_bounces = 0
    vl = scene.view_layers[0]
    vl.use_pass_diffuse_color = True
    if scene.world is None:
        scene.world = bpy.data.worlds.new("w")
    for o in bpy.data.objects:
        if o.type == "MESH":
            o.hide_render = (o != src_obj)
    tmp = os.path.join(OUT, "_bake.exr")
    scene.render.image_settings.file_format = "OPEN_EXR_MULTILAYER"
    cam_data.clip_end = 3000

    def render(loc, rot, w, h, ortho):
        scene.render.resolution_x = w
        scene.render.resolution_y = h
        cam_data.ortho_scale = ortho
        cam.location = loc
        cam.rotation_euler = rot
        scene.render.filepath = tmp
        bpy.ops.render.render(write_still=True)
        img = oiio.ImageBuf(tmp)
        names = img.spec().channelnames
        px = np.asarray(img.get_pixels(oiio.FLOAT)).reshape(h, w, -1)
        dc = np.stack([px[..., names.index("ViewLayer.DiffCol." + c)] for c in "RGB"], -1)
        a_ = px[..., names.index("ViewLayer.Combined.A")]
        os.remove(tmp)
        return dc, a_

    acc_c = np.zeros((h_px, w_px, 3), np.float64)
    acc_a = np.zeros((h_px, w_px), np.float64)
    for k in range(4):
        yaw = k * math.pi / 2
        dc, a_ = render((math.sin(yaw) * 1000.0, -math.cos(yaw) * 1000.0, height / 2), (math.pi / 2, 0, yaw), w_px, h_px,
                        max(width, height))
        acc_c += dc
        acc_a += a_
    # The top view (as built: a third, horizontal card, so crowns show from
    # above) in the right half's top square.
    sq = min(w_px, h_px)
    tc, ta = render((0.0, 0.0, 1000.0), (0.0, 0.0, 0.0), sq, sq, width)
    full_c = np.zeros((h_px, 2 * w_px, 3), np.float64)
    full_a = np.zeros((h_px, 2 * w_px), np.float64)
    full_c[:, :w_px] = acc_c
    full_a[:, :w_px] = acc_a
    full_c[:sq, w_px:w_px + sq] = tc * 4
    full_a[:sq, w_px:w_px + sq] = ta * 4
    acc_c, acc_a = full_c, full_a
    a = acc_a / 4
    col = np.where(a[..., None] > 1e-4, acc_c / np.maximum(acc_a[..., None], 1e-6), 0)
    # bleed colour into the transparent texels so mipmaps do not darken the edge
    filled = a > 1e-3
    c2 = col.copy()
    for _ in range(16):
        if filled.all():
            break
        sh = [np.roll(c2, s, axis=ax) for ax in (0, 1) for s in (1, -1)]
        fs = [np.roll(filled, s, axis=ax) for ax in (0, 1) for s in (1, -1)]
        num = sum(s * f[..., None] for s, f in zip(sh, fs))
        den = sum(f.astype(np.float64) for f in fs)
        new = (~filled) & (den > 0)
        c2[new] = (num[new] / den[new][:, None])
        filled = filled | new
    # rendered images have row 0 at the top already (OIIO reads top-down)
    lin = np.clip(c2, 0, 1)
    srgb = np.where(lin <= 0.0031308, lin * 12.92, 1.055 * np.power(lin, 1 / 2.4) - 0.055)
    emit_map("impostor_colour", srgb.astype(np.float32), True)
    emit_map("impostor_opacity", np.clip(a, 0, 1).astype(np.float32), False)
    bpy.data.objects.remove(cam, do_unlink=True)
    for o in bpy.data.objects:
        o.hide_render = False


if KIND in ("tree", "snag", "shrub"):
    width = 2 * R * 1.02
    height = H * 1.02
    if KIND == "shrub":
        w_px, h_px = (512, 512) if width <= height * 1.5 else (512, 256)
    else:
        w_px, h_px = JOB.get("impostor_px", [512, 1024])
    # the frame of the bake: card width follows the pixel aspect
    fw = max(width, height * w_px / h_px)
    fh = fw * h_px / w_px
    if fh < height:
        fh = height; fw = fh * w_px / h_px
    bake_impostor(lod0, w_px, h_px, fw, fh)
    # the two crossed cards, base at z = 0, normals tilted half-way to straight up
    me = bpy.data.meshes.new("impostor")
    hw = fw / 2
    tz = fh * (0.55 if KIND != "shrub" else 0.5)
    th = width / 2 * 1.4  # as built: the crown disc 1.4 x wider, so forests close from above
    v = [(-hw, 0, 0), (hw, 0, 0), (hw, 0, fh), (-hw, 0, fh), (0, -hw, 0), (0, hw, 0), (0, hw, fh), (0, -hw, fh),
         (-th, -th, tz), (th, -th, tz), (th, th, tz), (-th, th, tz)]
    f = [(0, 1, 2), (0, 2, 3), (4, 5, 6), (4, 6, 7), (8, 9, 10), (8, 10, 11)]
    me.from_pydata(v, [], f)
    uvl = me.uv_layers.new(name="UVMap")
    sq = min(w_px, h_px)
    u1 = 0.5 + 0.5 * sq / w_px
    v0 = 1.0 - sq / h_px
    uvq = [(0, 0), (0.5, 0), (0.5, 1), (0, 1)] * 2 + [(0.5, v0), (u1, v0), (u1, 1), (0.5, 1)]
    for poly in me.polygons:
        for li in poly.loop_indices:
            vi = me.loops[li].vertex_index
            uvl.data[li].uv = uvq[vi]
    nrm = []
    for li in range(len(me.loops)):
        vi = me.loops[li].vertex_index
        n = Vector((0, -1, 0)) if vi < 4 else Vector((1, 0, 0)) if vi < 8 else Vector((0, 0, 1))
        nrm.append(tuple((n + Vector((0, 0, 1))).normalized()))
    me.normals_split_custom_set(nrm)
    imp = bpy.data.objects.new("lod%d" % len(lods), me)
    scene.collection.objects.link(imp)
    set_material(imp, bpy.data.materials.new("impostor"))
    if KIND in ("tree", "snag"):
        # As built: LOD 2 is the impostor too (the closed hull read as a grey blob).
        for o in list(lods[2:]):
            lods.remove(o)
            bpy.data.objects.remove(o, do_unlink=True)
        lods.append(duplicate(imp, "lod2i"))
    lods.append(imp)
    info["impostor_frame"] = [fw, fh]

# ---------------------------------------------------------------- export
for o in list(bpy.data.objects):
    if o not in lods:
        bpy.data.objects.remove(o, do_unlink=True)
for i, o in enumerate(lods):
    o.name = "lod%d" % i
    o.data.name = "lod%d" % i
info["tris"] = [tri_count(o) for o in lods]
info["height"] = H
info["radius"] = R
allv = [v.co for v in lods[0].data.vertices]
info["extent"] = [max(v.x for v in allv) - min(v.x for v in allv), max(v.y for v in allv) - min(v.y for v in allv), H]
info["files"] = WRITTEN
bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, NAME + ".glb"), export_format="GLB",
                          export_image_format="NONE", export_materials="EXPORT", export_yup=True,
                          export_apply=True, export_texcoords=True, export_normals=True,
                          export_tangents=True, export_attributes=False, export_extras=False,
                          export_cameras=False, export_lights=False, use_selection=False)
json.dump(info, open(os.path.join(OUT, "prep.json"), "w"), indent=1)
print("PREP-DONE", NAME, info["tris"], "H %.2f R %.2f" % (H, R))
