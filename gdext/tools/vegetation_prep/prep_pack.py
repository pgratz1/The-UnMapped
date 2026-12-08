"""Prepare the variants of one model pack for the preview (spec V3D-09 4.1, as built with Blender).

Run by hand, never by the build, in Blender's background mode (gdext/README.md, "Real models and
ground cover"):

  BLENDER_USER_RESOURCES=$TOOLS/blender-user $TOOLS/blender-4.5.16/blender -b --factory-startup \
      -noaudio --python-exit-code 1 --python prep_pack.py -- <job.json> <out dir>

The job names one glTF file of a pack (the Sketchfab download, unpacked into its own directory), the
kind (tree, dead, shrub, stump, grass), the triangle budgets per LOD (spec 4.2), the pack's bark and
leaf materials and their source maps, and per variant the node-name prefixes of its LOD 0 and,
optionally, of the pack's LOD that becomes LOD 1. Per variant, in <out dir>/<variant>/:

  <variant>.glb                 nodes lod0 .. lodN (trees, dead trees and stumps: lod0, lod1 and the
                                impostor twice; shrubs: lod0, lod1, the impostor; grass: lod0, lod1),
                                materials bark, leaf, impostor, no images
  <variant>_impostor_*_512.*    the impostor (512 x 512: the side view, the average of four yaws, in
                                the left half; the top view in the right half's top square)
  <owner>_bark_*, _leaf_*       the pack's shared maps, written by the variant that owns them
                                (`maps_owner`, or a variant with its own `maps`); the others name it
                                with the manifest key `materials` (spec 8.2 D1)
  prep.json                     triangle counts per LOD, height, extent, crown and bark colours

A LOD over its budget is reduced: the bark is decimated first (to at most half), then leaf cards are
thinned (whole cards dropped, the rest scaled up to keep cover). The pack's billboards are not used:
LOLIPOP's are 8 to 14 crossed quads with their own maps, not V3D-08's three-card layout, so every
impostor is rebaked with Cycles. Inputs are untrusted data: they are only parsed. Nothing is written
outside <out dir>.
"""
import bpy, bmesh, json, math, os, random, sys
import numpy as np
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree
import OpenImageIO as oiio

sys.dont_write_bytecode = True

argv = sys.argv[sys.argv.index("--") + 1:]
JOB = json.load(open(argv[0]))
OUTROOT = argv[1]
KIND = JOB["kind"]
BUDGET = JOB["tris"]
RNG = random.Random(JOB.get("seed", 1))

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene


# ---------------------------------------------------------------- images
def read(path):
    b = oiio.ImageBuf(path)
    if b.has_error:
        raise RuntimeError("cannot read %s: %s" % (path, b.geterror()))
    return b


def fit(w, h, maxw, maxh):
    f = 1.0
    while w * f > maxw or h * f > maxh:
        f /= 2
    return max(4, int(w * f)), max(4, int(h * f))


def load_resized(path, maxw, maxh):
    b = read(path)
    sp = b.spec()
    w, h = fit(sp.width, sp.height, maxw, maxh)
    if (w, h) != (sp.width, sp.height):
        b = oiio.ImageBufAlgo.resize(b, filtername="lanczos3", roi=oiio.ROI(0, w, 0, h, 0, 1, 0, sp.nchannels))
    return np.asarray(b.get_pixels(oiio.FLOAT), dtype=np.float32).reshape(h, w, -1)


def save(arr, path, jpg):
    h, w = arr.shape[:2]
    ch = 3 if jpg else 1
    spec = oiio.ImageSpec(w, h, ch, oiio.UINT8)
    if jpg:
        spec.attribute("Compression", "jpeg:%d" % JOB.get("jpeg_quality", 88))
        spec.attribute("jpeg:subsampling", "4:2:0")
    b = oiio.ImageBuf(spec)
    b.set_pixels(oiio.ROI(0, w, 0, h, 0, 1, 0, ch), np.clip(arr.reshape(h, w, -1)[..., :ch], 0, 1).astype(np.float32))
    b.write(path, oiio.UINT8)


def res_tag(w, h):
    m = max(w, h)
    return "%dk" % (m // 1024) if m >= 1024 else str(m)


def emit(out, written, name, role, arr, jpg):
    h, w = arr.shape[:2]
    fn = "%s_%s_%s.%s" % (name, role, res_tag(w, h), "jpg" if jpg else "png")
    save(arr, os.path.join(out, fn), jpg)
    written.append((role, fn, w, h))


def lin(c):
    return np.where(c <= 0.04045, c / 12.92, np.power((c + 0.055) / 1.055, 2.4))


def write_maps(out, written, name, maps):
    """The shared bark and leaf maps of one material set; returns (crown_rgb, bark_rgb)."""
    crown, barkc = [0.2, 0.3, 0.15], [0.3, 0.25, 0.2]
    bw, bh = JOB.get("bark_max", [1024, 2048])
    b = maps.get("bark", {})
    if b.get("colour"):
        a = load_resized(b["colour"], bw, bh)
        emit(out, written, name, "bark_colour", a[..., :3], True)
        barkc = [float(x) for x in lin(a[..., :3].reshape(-1, 3)).mean(axis=0)]
    if b.get("normal"):
        emit(out, written, name, "bark_normal_gl", load_resized(b["normal"], bw, bh)[..., :3], True)
    if b.get("rough"):
        a = load_resized(b["rough"], bw, bh)
        emit(out, written, name, "bark_rough", a[..., min(b.get("rough_channel", 1), a.shape[2] - 1)], False)
    lf = maps.get("leaf", {})
    lm = JOB.get("leaf_max", 2048)
    if lf.get("colour"):
        a = load_resized(lf["colour"], lm, lm)
        op = load_resized(lf["opacity"], lm, lm)[..., 0] if lf.get("opacity") else (a[..., 3] if a.shape[2] > 3 else np.ones(a.shape[:2], np.float32))
        emit(out, written, name, "leaf_colour", a[..., :3], True)
        emit(out, written, name, "leaf_opacity", op, False)
        m = op > 0.5
        if m.any():
            crown = [float(x) for x in lin(a[..., :3][m]).mean(axis=0)]
    if lf.get("normal"):
        emit(out, written, name, "leaf_normal_gl", load_resized(lf["normal"], lm, lm)[..., :3], True)
    return crown, barkc


# ---------------------------------------------------------------- materials for the bake
def bake_material(name, colour, alpha):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    if colour:
        t = nt.nodes.new("ShaderNodeTexImage")
        t.image = bpy.data.images.load(colour)
        nt.links.new(t.outputs["Color"], bsdf.inputs["Base Color"])
        if alpha:
            nt.links.new(t.outputs["Alpha"], bsdf.inputs["Alpha"])
    return m


# ---------------------------------------------------------------- input
bpy.ops.import_scene.gltf(filepath=JOB["gltf"])
SRC = {}
for o in [o for o in bpy.data.objects if o.type == "MESH"]:
    me = o.data.copy()
    if me.shape_keys is not None:
        o.shape_key_clear()
    me.transform(o.matrix_world)
    SRC[o.name] = (me, [m.name if m else "" for m in o.data.materials])
for o in list(bpy.data.objects):
    bpy.data.objects.remove(o, do_unlink=True)


def class_of(matname, mats):
    if matname in mats.get("bark", []):
        return "bark"
    if matname in mats.get("leaf", []):
        return "leaf"
    return None


def gather(prefixes, mats, materials, tag):
    """One object per class (bark, leaf) from the source meshes whose names match a prefix."""
    parts = {"bark": [], "leaf": []}
    for n in sorted(SRC):
        if not any(n == p or n.startswith(p) for p in prefixes):
            continue
        me, mnames = SRC[n]
        for i, mn in enumerate(mnames):
            cls = class_of(mn, mats)
            if cls is None:
                continue
            m2 = me.copy()
            bm = bmesh.new()
            bm.from_mesh(m2)
            bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.material_index != i], context="FACES")
            bm.to_mesh(m2)
            bm.free()
            if len(m2.polygons) == 0:
                continue
            m2.materials.clear()
            m2.materials.append(materials[cls])
            for p in m2.polygons:
                p.material_index = 0
            ob = bpy.data.objects.new("%s_%s" % (tag, cls), m2)
            scene.collection.objects.link(ob)
            parts[cls].append(ob)
    out = {}
    for cls, lst in parts.items():
        if lst:
            out[cls] = join(lst, "%s_%s" % (tag, cls))
    assert out, "no mesh matches %s" % prefixes
    return out


def join(objs, name):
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


def tris(ob):
    return sum(len(p.vertices) - 2 for p in ob.data.polygons)


def decimate_to(ob, target):
    n = tris(ob)
    if n <= target:
        return
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    bm.to_mesh(ob.data)
    bm.free()
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    ratio = target / max(1, tris(ob))
    for _ in range(16):
        if tris(ob) <= target:
            return
        m = ob.modifiers.new("dec", "DECIMATE")
        m.decimate_type = "COLLAPSE"
        m.ratio = min(1.0, ratio)
        m.use_collapse_triangulate = True
        bpy.ops.object.modifier_apply(modifier=m.name)
        ratio = target / max(1, tris(ob)) * 0.92


def thin_cards(ob, keep):
    """Keep a share of the leaf cards (loose parts), scaled up about their centres to keep cover."""
    if keep >= 1.0:
        return
    bm = bmesh.new()
    bm.from_mesh(ob.data)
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
    total = sum(len(p) for p in parts)
    goal = keep * total
    kept, n = [], 0
    for p in parts:
        if n + len(p) <= goal or not kept:
            kept.append(p)
            n += len(p)
    s = min(JOB.get("thin_scale_max", 1.5), 1.0 / math.sqrt(max(keep, 1e-3)))
    keepset = {id(p) for p in kept}
    drop = [f for p in parts if id(p) not in keepset for f in p]
    for p in kept:
        vs = {v for f in p for v in f.verts}
        c = sum((v.co for v in vs), Vector()) / len(vs)
        for v in vs:
            v.co = c + (v.co - c) * s
    bmesh.ops.delete(bm, geom=drop, context="FACES")
    bm.to_mesh(ob.data)
    bm.free()


def drop_small(ob, target):
    """Where collapsing stalls (thin twigs as separate tubes), drop the smallest loose parts."""
    if tris(ob) <= target:
        return
    bm = bmesh.new()
    bm.from_mesh(ob.data)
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
    parts.sort(key=lambda p: sum(f.calc_area() for f in p))
    n = sum(len(f.verts) - 2 for f in bm.faces)
    drop = []
    for p in parts[:-1]:
        if n <= target:
            break
        drop += p
        n -= sum(len(f.verts) - 2 for f in p)
    bmesh.ops.delete(bm, geom=drop, context="FACES")
    bm.to_mesh(ob.data)
    bm.free()


def reduce(parts, target, twigs_first=0.0):
    """twigs_first > 0 (V3D-13 part 2, a dead tree's LOD 1): before any collapse, the smallest loose
    bark parts are dropped down to twigs_first times the bark's goal, so that collapsing works on the
    stem and the main branches only. Collapsing thin twig tubes straight to a small budget (Quadra3D's
    trees, 40,000 to 99,000 triangles to 1,500) merged them into large flat sheets."""
    b = tris(parts["bark"]) if "bark" in parts else 0
    l = tris(parts["leaf"]) if "leaf" in parts else 0
    if b + l <= target:
        return
    if "bark" in parts:
        if KIND == "dead":  # bare wood: most of the budget is bark, twig cards keep at most 35 %
            goal = target - min(l, int(target * 0.35))
        else:
            goal = max(int(b * 0.5) if l else 8, target - l)
        if twigs_first > 0.0:
            drop_small(parts["bark"], int(goal * twigs_first))
        decimate_to(parts["bark"], goal)
        drop_small(parts["bark"], goal)
        b = tris(parts["bark"])
    if "leaf" in parts and b + l > target:
        thin_cards(parts["leaf"], max(0.02, (target - b) / l))
        if tris(parts["leaf"]) + b > target:
            decimate_to(parts["leaf"], target - b)


def placement(parts, base_frac):
    """Translation that stands the LOD on its trunk: the low bark vertices' centre at x = y = 0,
    the base at z = 0 (raised by base_frac of the height where roots hang below the ground)."""
    allv = [v.co for o in parts.values() for v in o.data.vertices]
    zs = [v.z for v in allv]
    src = [v.co for v in parts["bark"].data.vertices] if "bark" in parts and KIND != "grass" else allv
    zmin = min(v.z for v in src)
    low = sorted(src, key=lambda v: v.z)[: max(3, len(src) // 20)]
    if KIND in ("stump", "grass", "shrub") and "leaf" in parts and "bark" not in parts:
        low = allv
    if KIND in ("stump", "grass"):
        cx = (min(v.x for v in allv) + max(v.x for v in allv)) / 2
        cy = (min(v.y for v in allv) + max(v.y for v in allv)) / 2
    else:
        cx = sum(v.x for v in low) / len(low)
        cy = sum(v.y for v in low) / len(low)
    return Vector((-cx, -cy, -(zmin + base_frac * (max(zs) - zmin))))


# ---------------------------------------------------------------- impostor
def bake_impostor(obj, out, written, name, w_px, h_px, width, height):
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    cam.data.type = "ORTHO"
    cam.data.clip_end = 3000
    scene.collection.objects.link(cam)
    scene.camera = cam
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = JOB.get("impostor_samples", 48)
    scene.cycles.use_denoising = False
    scene.cycles.max_bounces = 0
    scene.render.film_transparent = True
    scene.render.resolution_percentage = 100
    scene.view_layers[0].use_pass_diffuse_color = True
    if scene.world is None:
        scene.world = bpy.data.worlds.new("w")
    scene.render.image_settings.file_format = "OPEN_EXR_MULTILAYER"
    for o in bpy.data.objects:
        if o.type == "MESH":
            o.hide_render = o is not obj
    tmp = os.path.join(out, "_bake.exr")

    def render(loc, rot, w, h, ortho):
        scene.render.resolution_x, scene.render.resolution_y = w, h
        cam.data.ortho_scale = ortho
        cam.location, cam.rotation_euler = loc, rot
        scene.render.filepath = tmp
        bpy.ops.render.render(write_still=True)
        img = oiio.ImageBuf(tmp)
        names = img.spec().channelnames
        px = np.asarray(img.get_pixels(oiio.FLOAT)).reshape(h, w, -1)
        dc = np.stack([px[..., names.index("ViewLayer.DiffCol." + c)] for c in "RGB"], -1)
        a = px[..., names.index("ViewLayer.Combined.A")]
        os.remove(tmp)
        return dc, a

    acc_c = np.zeros((h_px, 2 * w_px, 3))
    acc_a = np.zeros((h_px, 2 * w_px))
    for k in range(4):
        yaw = k * math.pi / 2
        dc, a = render((math.sin(yaw) * 1000.0, -math.cos(yaw) * 1000.0, height / 2), (math.pi / 2, 0, yaw), w_px, h_px,
                       max(width, height))
        acc_c[:, :w_px] += dc
        acc_a[:, :w_px] += a
    sq = min(w_px, h_px)
    tc, ta = render((0.0, 0.0, 1000.0), (0.0, 0.0, 0.0), sq, sq, width)
    acc_c[:sq, w_px:w_px + sq] = tc * 4
    acc_a[:sq, w_px:w_px + sq] = ta * 4
    a = acc_a / 4
    col = np.where(a[..., None] > 1e-4, acc_c / np.maximum(acc_a[..., None], 1e-6), 0)
    filled = a > 1e-3
    for _ in range(16):  # bleed colour into transparent texels so mipmaps keep the edge colour
        if filled.all():
            break
        sh = [np.roll(col, s, axis=ax) for ax in (0, 1) for s in (1, -1)]
        fs = [np.roll(filled, s, axis=ax) for ax in (0, 1) for s in (1, -1)]
        num = sum(s * f[..., None] for s, f in zip(sh, fs))
        den = sum(f.astype(np.float64) for f in fs)
        new = (~filled) & (den > 0)
        col[new] = num[new] / den[new][:, None]
        filled = filled | new
    c = np.clip(col, 0, 1)
    srgb = np.where(c <= 0.0031308, c * 12.92, 1.055 * np.power(c, 1 / 2.4) - 0.055)
    emit(out, written, name, "impostor_colour", srgb.astype(np.float32), True)
    emit(out, written, name, "impostor_opacity", np.clip(a, 0, 1).astype(np.float32), False)
    bpy.data.objects.remove(cam, do_unlink=True)
    for o in bpy.data.objects:
        o.hide_render = False


def impostor_mesh(fw, fh, width, H, w_px, h_px, mat):
    me = bpy.data.meshes.new("impostor")
    hw = fw / 2
    tz = H * (0.5 if KIND == "shrub" else 0.55)
    th = width / 2 * 1.4  # as V3D-08: the crown disc 1.4 x wider, so forests close from above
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
            uvl.data[li].uv = uvq[me.loops[li].vertex_index]
    nrm = []
    for li in range(len(me.loops)):
        vi = me.loops[li].vertex_index
        n = Vector((0, -1, 0)) if vi < 4 else Vector((1, 0, 0)) if vi < 8 else Vector((0, 0, 1))
        nrm.append(tuple((n + Vector((0, 0, 1))).normalized()))
    me.normals_split_custom_set(nrm)
    me.materials.append(mat)
    ob = bpy.data.objects.new("impostor", me)
    scene.collection.objects.link(ob)
    return ob


# ---------------------------------------------------------------- dead derivatives
def loose_parts(bm):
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
    return parts


def derive_dead(l0, l1, d, name, same_source=False):
    """V3D-09 (Paul, 2026-11-29: more dead-tree variety from the models we have): a dead tree made from a
    living one. The job gathers the bark only, so the foliage cards are gone; here a seeded share
    (`prune`) of the small loose bark parts (twigs and small branches: under `small` of the largest
    part's area) is dropped, and with `break_top` every face whose centre lies above that fraction of
    the tree's height is cut away (a broken crown). The same cut height (in metres) holds for both LODs;
    each LOD prunes its own parts with a generator seeded from the variant's name and `seed`. With
    same_source (LOD 1 made from LOD 0's source, V3D-13 part 2) both LODs take LOD 0's generator, so
    LOD 1 keeps the branches LOD 0 keeps."""
    for parts in (l0, l1):
        parts.pop("leaf", None)
    assert "bark" in l0 and "bark" in l1, name + ": no bark to derive a dead tree from"
    H = max(v.co.z for v in l0["bark"].data.vertices)
    cut = d.get("break_top")
    for li, parts in enumerate((l0, l1)):
        rng = random.Random("%s:%d:%d" % (name, d.get("seed", 1), 0 if same_source else li))
        o = parts["bark"]
        bm = bmesh.new()
        bm.from_mesh(o.data)
        bm.faces.ensure_lookup_table()
        ps = loose_parts(bm)
        areas = [sum(f.calc_area() for f in p) for p in ps]
        big = max(areas)
        drop = []
        for p, a in zip(ps, areas):
            if a < d.get("small", 0.12) * big and rng.random() < d.get("prune", 0.4):
                drop += p
        if cut:
            zc = cut * H
            keep_ids = {id(f) for f in drop}
            drop += [f for f in bm.faces if id(f) not in keep_ids and f.calc_center_median().z > zc]
        bmesh.ops.delete(bm, geom=list({id(f): f for f in drop}.values()), context="FACES")
        bm.to_mesh(o.data)
        bm.free()
        print("DERIVE", name, "lod", li, "parts", len(ps), "faces left", len(o.data.polygons), flush=True)


ATTACH_M = 0.03  # a loose part within 3 cm of (or intersecting) an attached part is attached


def prune_floating(ob, name, li):
    """V3D-11 headset feedback 1: drop every loose part that no chain of touching parts joins to the
    trunk (the largest part). Pruning, a broken top and drop_small could remove the piece a branch
    hung from and leave the branch in the air. A part attaches when it intersects an attached part or
    comes within ATTACH_M of one; parts that floated in the source already are dropped as well."""
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    bm.faces.ensure_lookup_table()
    bm.verts.ensure_lookup_table()
    ps = loose_parts(bm)
    if len(ps) < 2:
        bm.free()
        return
    trees = []
    for p in ps:
        vs = sorted({v.index for f in p for v in f.verts})
        remap = {k: i for i, k in enumerate(vs)}
        trees.append((BVHTree.FromPolygons([bm.verts[k].co.copy() for k in vs], [[remap[v.index] for v in f.verts] for f in p]),
                      [bm.verts[k].co.copy() for k in vs]))
    areas = [sum(f.calc_area() for f in p) for p in ps]
    root = max(range(len(ps)), key=lambda i: areas[i])
    attached, frontier = {root}, [root]
    while frontier:
        a = frontier.pop()
        ta, va = trees[a]
        for b in range(len(ps)):
            if b in attached:
                continue
            tb, vb = trees[b]
            hit = bool(ta.overlap(tb))
            if not hit:
                for co in vb:
                    r = ta.find_nearest(co, ATTACH_M)
                    if r[0] is not None:
                        hit = True
                        break
            if hit:
                attached.add(b)
                frontier.append(b)
    drop = [f for i, p in enumerate(ps) if i not in attached for f in p]
    bmesh.ops.delete(bm, geom=drop, context="FACES")
    bm.to_mesh(ob.data)
    bm.free()
    print("PRUNE_FLOATING", name, "lod", li, "parts", len(ps), "floating dropped", len(ps) - len(attached), flush=True)


# ---------------------------------------------------------------- variants
def material_set(maps):
    return {"bark": bake_material("bark", maps.get("bark", {}).get("colour"), False),
            "leaf": bake_material("leaf", maps.get("leaf", {}).get("colour"), True)}


PACK_MATS = material_set(JOB.get("maps", {}))
PACK_COLOURS = None
summary = []
for var in JOB["variants"]:
    name = var["name"]
    out = os.path.join(OUTROOT, name)
    os.makedirs(out, exist_ok=True)
    written = []
    maps = var.get("maps", JOB.get("maps", {}))
    mats = var.get("mats", JOB["mats"])
    materials = material_set(maps) if "maps" in var else PACK_MATS
    if "maps" in var or var.get("maps_owner"):
        colours = write_maps(out, written, name, maps)
        if "maps" not in var:
            PACK_COLOURS = colours
    else:
        colours = PACK_COLOURS
    assert colours is not None, name + ": the maps' owner must come first"
    base_frac = var.get("base_frac", 0.0)
    l0 = gather(var["lod0"], mats, materials, "l0")
    off0 = placement(l0, base_frac)
    l1 = gather(var.get("lod1", var["lod0"]), mats, materials, "l1")
    off1 = placement(l1, base_frac) if "lod1" in var else off0
    for parts, off in ((l0, off0), (l1, off1)):
        for o in parts.values():
            o.data.transform(Matrix.Translation(off))
    if "derive" in var:
        derive_dead(l0, l1, var["derive"], name, "lod1" not in var)
    if var.get("drop_below_ground", KIND == "dead"):
        for parts in (l0, l1):  # roots that hang below the ground are cut at z = -0.3 m
            for o in parts.values():
                bm = bmesh.new()
                bm.from_mesh(o.data)
                bmesh.ops.delete(bm, geom=[f for f in bm.faces if max(v.co.z for v in f.verts) < -0.3], context="FACES")
                bm.to_mesh(o.data)
                bm.free()
    # A derived dead tree whose LOD 1 comes from LOD 0's source drops its floating parts before the
    # reduction: collapsing can part a stem from the trunk, which the check would then drop
    # (V3D-13 part 2).
    early = "derive" in var and "lod1" not in var
    if early:
        prune_floating(l1["bark"], name, 1)
    reduce(l0, BUDGET[0])
    reduce(l1, var.get("lod1_tris", BUDGET[1]), var.get("lod1_twigs_first", 0.0))
    if "derive" in var:
        for li, parts in enumerate((l0, l1)):
            if not (early and li == 1):
                prune_floating(parts["bark"], name, li)
    lod0 = join(list(l0.values()), "lod0")
    lod1 = join(list(l1.values()), "lod1")
    lods = [lod0, lod1]
    allv = [v.co for v in lod0.data.vertices]
    H = max(v.z for v in allv)
    R = max(max(abs(v.x), abs(v.y)) for v in allv)
    info = {"name": name, "kind": KIND, "crown_rgb": colours[0], "bark_rgb": colours[1]}
    if KIND != "grass":
        w_px, h_px = JOB.get("impostor_px", [256, 512])
        width, height = 2 * R * 1.02, H * 1.02
        fw = max(width, height * w_px / h_px)
        fh = fw * h_px / w_px
        bake_impostor(lod0, out, written, name, w_px, h_px, fw, fh)
        imp = impostor_mesh(fw, fh, width, H, w_px, h_px, bpy.data.materials.get("impostor") or bpy.data.materials.new("impostor"))
        if KIND == "shrub":
            lods.append(imp)
        else:
            d = imp.copy()
            d.data = imp.data.copy()
            scene.collection.objects.link(d)
            lods += [d, imp]
        info["impostor_frame"] = [fw, fh]
    for i, o in enumerate(lods):
        o.name = "lod%d" % i
        o.data.name = "lod%d" % i
    info["tris"] = [tris(o) for o in lods]
    for k, b in zip(info["tris"], BUDGET):
        assert k <= b, "%s: %s over %s" % (name, info["tris"], BUDGET)
    info["height"] = H
    info["radius"] = R
    info["extent"] = [max(v.x for v in allv) - min(v.x for v in allv), max(v.y for v in allv) - min(v.y for v in allv), H]
    info["files"] = written
    bpy.ops.object.select_all(action="DESELECT")
    for o in lods:
        o.select_set(True)
    bpy.ops.export_scene.gltf(filepath=os.path.join(out, name + ".glb"), export_format="GLB", use_selection=True,
                              export_image_format="NONE", export_materials="EXPORT", export_yup=True, export_apply=True,
                              export_texcoords=True, export_normals=True, export_tangents=True, export_attributes=False,
                              export_extras=False, export_cameras=False, export_lights=False)
    json.dump(info, open(os.path.join(out, "prep.json"), "w"), indent=1)
    summary.append("%s %s H %.2f R %.2f" % (name, info["tris"], H, R))
    print("PREP-DONE", summary[-1], flush=True)
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
print("PACK-DONE", JOB.get("pack", ""), len(summary))
