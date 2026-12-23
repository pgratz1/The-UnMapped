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
thinned (whole cards dropped, the rest scaled up to keep cover). With the job key `lod1_wood` =
"lod0" (V3D-16 part 8: trees and the dead trees derived from them) LOD 1's wood is LOD 0's finished
wood less its thinnest loose parts, so the trunk and every limb LOD 1 keeps are LOD 0's vertex for
vertex, and the pack's own LOD, which then gives the leaf cards alone, is first moved onto LOD 0
(`align_lod1`). The pack's billboards are not used:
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
GLB_ONLY = "--glb-only" in argv  # V3D-16 part 8: LOD 0 unchanged, so the impostor is not baked again
argv = [a for a in argv if a != "--glb-only"]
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
SHADE_RANGE = (0.45, 1.5)


def bake_impostor(obj, out, written, name, w_px, h_px, width, height, cover_pm=None):
    """V3D-16 part 9b, variant key impostor_cover (per mille; pack_jobs.py IMPOSTOR_COVER, measured with
    the LOD study): the side picture's opacity is raised or lowered about a threshold so that the share
    of it over one half, which is what the viewer's alpha scissor draws, is the four sides' mean
    covered share times this. A twig thinner than a texel has an opacity under one half and was not
    drawn at all: a bare tree's card was its stems alone. Without the key the opacity is the bake's.
    V3D-16 part 9, job keys: impostor_views = 1 bakes the side picture from one side alone, the one of the
    four whose covered share is nearest their mean (the
    card then shows the model's own outline and gaps; the mean of the four sides is a blurred, left-
    right even shape whose thin limbs fall under the alpha threshold); impostor_shade bakes the
    crown's own shading into the colour (a light from straight above and an even sky, direct light
    only), so that the card's lower and inner parts are darker as the model's are."""
    views = JOB.get("impostor_views", 4)
    assert views in (1, 2, 4)
    shade = bool(JOB.get("impostor_shade"))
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
    sun = None
    if shade:
        scene.world.use_nodes = False
        scene.world.color = (0.5, 0.5, 0.5)
        scene.cycles.transparent_max_bounces = 64
        sun = bpy.data.objects.new("bake_sun", bpy.data.lights.new("bake_sun", "SUN"))
        sun.data.energy = 2.5
        sun.data.angle = math.radians(20)
        scene.collection.objects.link(sun)  # a sun lamp shines along its -Z: straight down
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
        if shade:
            # The light the crown lets through to each texel: the lit picture's luminance over the
            # unlit colour's, about its covered mean, held within SHADE_RANGE.
            lit = np.stack([px[..., names.index("ViewLayer.Combined." + c)] for c in "RGB"], -1)
            lum = lambda v: 0.2126 * v[..., 0] + 0.7152 * v[..., 1] + 0.0722 * v[..., 2]
            cov = a > 0.5
            ratio = lum(lit) / np.maximum(lum(dc), 1e-5)  # both are weighted by the texel's cover
            mean = float(ratio[cov].mean()) if cov.any() else 1.0
            ratio = np.clip(ratio / max(mean, 1e-6), SHADE_RANGE[0], SHADE_RANGE[1])
            ratio = np.where(cov, ratio, 1.0)
            before = [float(dc[..., k].sum()) for k in range(3)]
            dc = dc * ratio[..., None]
            for k in range(3):  # each channel's covered mean stays the unlit bake's (the viewer's tints are tuned to it)
                dc[..., k] *= before[k] / max(float(dc[..., k].sum()), 1e-9)
        os.remove(tmp)
        return dc, a

    acc_c = np.zeros((h_px, 2 * w_px, 3))
    acc_a = np.zeros((h_px, 2 * w_px))
    shots = []
    for k in range(4):
        yaw = k * math.pi / 2
        shots.append(render((math.sin(yaw) * 1000.0, -math.cos(yaw) * 1000.0, height / 2), (math.pi / 2, 0, yaw), w_px, h_px,
                            max(width, height)))
    if views == 1:
        # The side whose covered share is nearest the four sides' mean stands for all of them.
        areas = [float((a > 0.5).mean()) for _dc, a in shots]
        # part 9b: with impostor_cover, the side nearest the cover asked for (a birch whose sides cover
        # 0.22 and 0.30 cannot reach 0.30 from the narrow side, whatever its opacity)
        aim = sum(areas) / 4 * (cover_pm or 1000) / 1000.0
        pick = min(range(4), key=lambda k: (abs(areas[k] - aim), k))
        print("IMPOSTOR-SIDE %s side %d cover %s" % (name, pick, " ".join("%.4f" % x for x in areas)), flush=True)
        use = [pick]
    else:
        use = list(range(0, 4, 4 // views))
    for k in use:
        dc, a = shots[k]
        acc_c[:, :w_px] += dc * (4 // len(use))
        acc_a[:, :w_px] += a * (4 // len(use))
    sq = min(w_px, h_px)
    tc, ta = render((0.0, 0.0, 1000.0), (0.0, 0.0, 0.0), sq, sq, width)
    acc_c[:sq, w_px:w_px + sq] = tc * 4
    acc_a[:sq, w_px:w_px + sq] = ta * 4
    a = acc_a / 4
    col = np.where(a[..., None] > 1e-4, acc_c / np.maximum(acc_a[..., None], 1e-6), 0)
    if cover_pm:
        side = a[:, :w_px]
        mean4 = sum(float((sa > 0.5).mean()) for _dc, sa in shots) / 4
        target = mean4 * cover_pm / 1000.0
        ranked = np.sort(side.ravel())[::-1]
        t = float(ranked[max(1, min(side.size - 1, int(round(target * side.size))))])
        # impostor_thin (bare trees): a texel covered by this share at least is drawn whatever the cover
        # asked for, so that twigs thinner than a texel stay on the card; the cover is then over.
        t = max(0.02, min(0.98, t, JOB.get("impostor_thin", 1.0)))
        if t <= 0.5:
            side = side * (0.5 / t)
        else:
            side = 0.5 + (side - t) * 0.5 / (1.0 - t)
        a[:, :w_px] = np.clip(side, 0, 1)
        print("IMPOSTOR-COVER %s want %.4f (four sides %.4f x %d per mille) threshold %.3f got %.4f"
              % (name, target, mean4, cover_pm, t, float((a[:, :w_px] > 0.5).mean())), flush=True)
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
    if sun is not None:
        bpy.data.objects.remove(sun, do_unlink=True)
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


def derive_dead(lods, d, name, same_source=False):
    """V3D-09 (Paul, 2026-11-29: more dead-tree variety from the models we have): a dead tree made from a
    living one. The job gathers the bark only, so the foliage cards are gone; here a seeded share
    (`prune`) of the small loose bark parts (twigs and small branches: under `small` of the largest
    part's area) is dropped, and with `break_top` every face whose centre lies above that fraction of
    the tree's height is cut away (a broken crown). The same cut height (in metres) holds for both LODs;
    each LOD prunes its own parts with a generator seeded from the variant's name and `seed`. With
    same_source (LOD 1 made from LOD 0's source, V3D-13 part 2) both LODs take LOD 0's generator, so
    LOD 1 keeps the branches LOD 0 keeps."""
    for parts in lods:
        parts.pop("leaf", None)
        assert "bark" in parts, name + ": no bark to derive a dead tree from"
    H = max(v.co.z for v in lods[0]["bark"].data.vertices)
    cut = d.get("break_top")
    for li, parts in enumerate(lods):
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


# ---------------------------------------------------------------- LOD 1 on LOD 0 (V3D-16 part 8)
MAIN_WOOD_M = 0.04      # a loose wood part at least this thick is trunk or main limb: LOD 1 keeps it
LEAF_KEEP_MIN = 0.6     # LOD 1's cards are thinned to this share at most before the budget is raised
COLLAPSE_MIN = 0.6      # and its kept wood is collapsed to this share at most
ALIGN_MAX_M = 0.05      # the pack's LOD fits LOD 0 when 90 % of its wood lies this near after the move


def bvh_of(ob):
    return BVHTree.FromPolygons([v.co.copy() for v in ob.data.vertices], [tuple(p.vertices) for p in ob.data.polygons])


def low_stem_centre(ob):
    """Area-weighted centre of the wood between 3 % and 10 % of its height (the stem above the root
    flare), unlike `placement`'s mean of the lowest vertices, which follows the vertex density."""
    zs = [v.co.z for v in ob.data.vertices]
    z0, H = min(zs), max(zs) - min(zs)
    acc, wsum = Vector(), 0.0
    for p in ob.data.polygons:
        if z0 + 0.03 * H <= p.center.z <= z0 + 0.10 * H:
            acc += p.center * p.area
            wsum += p.area
    return acc / wsum if wsum > 0 else None


def align_lod1(l0, l1, raw_shift, name):
    """Headset feedback of 2026-12-22: the pack's lower LOD stood up to 1.7 m beside LOD 0, because
    each LOD was stood on the centre of its own lowest vertices. Here the pack's LOD is moved onto
    LOD 0: from three starts (its own placement, the pack's own coordinates, the low stems' centres
    on each other) a translation is refined by nearest points on LOD 0's wood (the nearest 70 % of
    3,000 wood vertices, 40 rounds), and the start with the smallest 90th percentile distance wins."""
    if "bark" not in l0 or "bark" not in l1:
        return 0.0
    tree = bvh_of(l0["bark"])
    vs = [v.co.copy() for v in l1["bark"].data.vertices]
    if len(vs) > 3000:
        vs = random.Random(name).sample(vs, 3000)
    starts = [("own", Vector()), ("pack", raw_shift.copy())]
    c0, c1 = low_stem_centre(l0["bark"]), low_stem_centre(l1["bark"])
    if c0 is not None and c1 is not None:
        starts.append(("stem", Vector((c0.x - c1.x, c0.y - c1.y, 0.0))))
    best = None
    for tag, t in starts:
        t = t.copy()
        for _ in range(40):
            ds = sorted((tree.find_nearest(p + t)[0] - (p + t) for p in vs), key=lambda d: d.length)
            ds = ds[: max(1, int(len(ds) * 0.7))]
            step = sum(ds, Vector()) / len(ds)
            t += step
            if step.length < 1e-5:
                break
        res = sorted(tree.find_nearest(p + t)[3] for p in vs)[int(len(vs) * 0.9)]
        if best is None or res < best[0]:
            best = (res, tag, t)
    res, tag, t = best
    for o in l1.values():
        o.data.transform(Matrix.Translation(t))
    print("ALIGN %s start %s shift %.3f %.3f %.3f (%.3f m) residual p90 %.4f m" % (name, tag, t.x, t.y, t.z, t.length, res), flush=True)
    return res


def copy_object(ob, name):
    o = ob.copy()
    o.data = ob.data.copy()
    o.name = name
    scene.collection.objects.link(o)
    return o


def reduce_keeping_wood(parts, target, name, soft=None):
    """LOD 1 whose wood is LOD 0's: loose wood parts thinner than MAIN_WOOD_M are dropped, the
    smallest area first, down to `soft` (the triangles of the pack's own lower LOD, so that the frame
    costs what it did; the budget without one); nothing else of the wood moves. Where the main wood
    and the cards are still over, the cards are thinned (to LEAF_KEEP_MIN at most), then the wood is
    collapsed (to COLLAPSE_MIN at most); what is left over is the model's raised LOD 1 budget.
    A part's thickness is its area over pi times its length (the diagonal of its box)."""
    bark = parts["bark"]
    l = tris(parts["leaf"]) if "leaf" in parts else 0
    b0 = tris(bark)
    bm = bmesh.new()
    bm.from_mesh(bark.data)
    ps = loose_parts(bm)
    rows = []
    for p in ps:
        vs = {v for f in p for v in f.verts}
        lo = Vector((min(v.co.x for v in vs), min(v.co.y for v in vs), min(v.co.z for v in vs)))
        hi = Vector((max(v.co.x for v in vs), max(v.co.y for v in vs), max(v.co.z for v in vs)))
        area = sum(f.calc_area() for f in p)
        rows.append((area, area / (math.pi * max((hi - lo).length, 1e-6)), sum(len(f.verts) - 2 for f in p), p))
    biggest = max(range(len(rows)), key=lambda i: rows[i][0])
    main = sum(r[2] for i, r in enumerate(rows) if i == biggest or r[1] >= MAIN_WOOD_M)
    n, drop, dropped = b0, [], 0
    for i in sorted(range(len(rows)), key=lambda i: rows[i][0]):
        if n + l <= min(target, soft or target):
            break
        if i == biggest or rows[i][1] >= MAIN_WOOD_M:
            continue
        drop += rows[i][3]
        n -= rows[i][2]
        dropped += 1
    bmesh.ops.delete(bm, geom=drop, context="FACES")
    bm.to_mesh(bark.data)
    bm.free()
    b = tris(bark)
    if "leaf" in parts and b + l > target:
        thin_cards(parts["leaf"], max(LEAF_KEEP_MIN, (target - b) / l))
        l = tris(parts["leaf"])
    collapsed = False
    if b + l > target:
        decimate_to(bark, max(int(b * COLLAPSE_MIN), target - l))
        collapsed = True
        b = tris(bark)
    print("KEEP-WOOD %s wood %d -> %d (parts %d, main %d tris, twig parts dropped %d%s) cards %d total %d budget %d%s"
          % (name, b0, b, len(rows), main, dropped, ", collapsed" if collapsed else "", l, b + l, target,
             " RAISED" if b + l > target else ""), flush=True)


# ---------------------------------------------------------------- LOD 1 cards like LOD 0's crown (V3D-16 part 9)
COVER_PX = 128          # the crown's cover is measured in pictures this wide and high
COVER_SAMPLES = 4
COVER_VIEWS = [(30, 0), (120, 0), (210, 0), (300, 0), (75, 35), (255, 35)]  # heading and elevation, degrees
COVER_CROWN_FROM = 0.3  # side views count the rows above this share of the height (the crown, not the trunk)
CARD_SCALE_MAX = 4.0
SKIN_RAYS = 12          # part 9b: a part of the leaf material that stands around its own centre is a stem, not a card


def crown_cover(objs, H, R):
    """The share of each view's picture the objects cover (mean alpha of an orthographic Cycles
    picture with the leaf map's alpha, the frame the same for every call of one model)."""
    cam = bpy.data.objects.new("cover_cam", bpy.data.cameras.new("cover_cam"))
    cam.data.type = "ORTHO"
    cam.data.clip_end = 3000
    scene.collection.objects.link(cam)
    scene.camera = cam
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = COVER_SAMPLES
    scene.cycles.use_denoising = False
    scene.cycles.max_bounces = 0
    scene.render.film_transparent = True
    scene.render.resolution_percentage = 100
    scene.render.resolution_x = scene.render.resolution_y = COVER_PX
    if scene.world is None:
        scene.world = bpy.data.worlds.new("w")
    scene.render.image_settings.file_format = "OPEN_EXR"
    scene.render.image_settings.color_mode = "RGBA"
    keep = {id(o) for o in objs}
    for o in bpy.data.objects:
        if o.type == "MESH":
            o.hide_render = id(o) not in keep
    S = max(2 * R, H) * 1.05
    cam.data.ortho_scale = S
    tmp = os.path.join(OUTROOT, "_cover_%d.exr" % os.getpid())
    out = []
    for yaw_deg, elev_deg in COVER_VIEWS:
        yaw, el = math.radians(yaw_deg), math.radians(elev_deg)
        cam.location = (math.sin(yaw) * math.cos(el) * 1000.0, -math.cos(yaw) * math.cos(el) * 1000.0, H / 2 + math.sin(el) * 1000.0)
        cam.rotation_euler = (math.pi / 2 - el, 0, yaw)
        scene.render.filepath = tmp
        bpy.ops.render.render(write_still=True)
        img = oiio.ImageBuf(tmp)
        a = np.asarray(img.get_pixels(oiio.FLOAT)).reshape(COVER_PX, COVER_PX, -1)[..., 3]
        os.remove(tmp)
        if elev_deg == 0:  # rows from the top: z = H / 2 + (0.5 - (row + 0.5) / px) * S
            rows = int((0.5 - (COVER_CROWN_FROM * H - H / 2) / S) * COVER_PX)
            a = a[: max(1, min(COVER_PX, rows))]
        out.append(float(np.clip(a, 0, 1).mean()))
    bpy.data.objects.remove(cam, do_unlink=True)
    for o in bpy.data.objects:
        o.hide_render = False
    return out


def cards_like_lod0(l0, wood1, target, name):
    """Paul in the headset (2026-12-22): the lower levels have less foliage, more sky shows through
    the crown and woods look paler with distance. LOD 1's cards are a spread choice of LOD 0's own
    cards (so the crown's outline is LOD 0's), made larger about their centres until LOD 1 (its wood
    and these cards) covers what LOD 0 covers, the mean of COVER_VIEWS. The choice: LOD 0's cards
    (loose parts) by the cell of a grid of a tenth of the crown's box, the cells in turn giving their
    largest card left, until `target` triangles are reached. Returns the cards' object.
    Part 9b (Paul in the headset, 2026-12-23: a grey box around the foot of birches 15 to 40 m away):
    a part of the leaf material that is a tube (all but one of SKIN_RAYS level rays from the centre
    of one of its four slices by height hit the part itself: the birches' trunk foot, which the pack draws with the leaf atlas) is no
    card. It is always kept and never made larger; enlarged about its centre with the cards it stood
    around the trunk as a box half as wide again."""
    leaf0 = l0["leaf"]
    allv = [v.co for o in l0.values() for v in o.data.vertices]
    H = max(v.z for v in allv)
    R = max(max(abs(v.x), abs(v.y)) for v in allv)
    ob = copy_object(leaf0, "l1_leaf")
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    ps = loose_parts(bm)
    rows = []
    lo = Vector((min(v.co.x for v in bm.verts), min(v.co.y for v in bm.verts), min(v.co.z for v in bm.verts)))
    hi = Vector((max(v.co.x for v in bm.verts), max(v.co.y for v in bm.verts), max(v.co.z for v in bm.verts)))
    cell = max((hi - lo).length / 10.0, 1e-3)
    for p in ps:
        vs = list({v for f in p for v in f.verts})
        c = sum((v.co for v in vs), Vector()) / len(vs)
        rows.append((sum(f.calc_area() for f in p), sum(len(f.verts) - 2 for f in p), c, vs, p))
    skin = set()
    for i, r in enumerate(rows):
        if r[1] < 2 * SKIN_RAYS:
            continue
        idx = {v: k for k, v in enumerate(r[3])}
        own = BVHTree.FromPolygons([v.co.copy() for v in r[3]], [[idx[v] for v in f.verts] for f in r[4]])
        zs = sorted(v.co.z for v in r[3])
        hits = 0
        for q in range(4):  # the centres of four slices by height: a forked foot is a tube in its lowest slice only
            vs = [v.co for v in r[3] if zs[0] + (zs[-1] - zs[0]) * q / 4 <= v.co.z <= zs[0] + (zs[-1] - zs[0]) * (q + 1) / 4]
            if len(vs) >= 3:
                c = sum(vs, Vector()) / len(vs)
                hits = max(hits, sum(1 for k in range(SKIN_RAYS) if own.ray_cast(
                    c, Vector((math.cos(2 * math.pi * k / SKIN_RAYS), math.sin(2 * math.pi * k / SKIN_RAYS), 0.0)))[0] is not None))
        if hits >= SKIN_RAYS - 1:
            skin.add(i)
            print("SKIN %s part %d triangles %d area %.3f z %.2f" % (name, i, r[1], r[0], r[2].z), flush=True)
    cells = {}
    for i, r in enumerate(rows):
        if i in skin:
            continue
        k = (int((r[2].x - lo.x) / cell), int((r[2].y - lo.y) / cell), int((r[2].z - lo.z) / cell))
        cells.setdefault(k, []).append(i)
    for k in cells:
        cells[k].sort(key=lambda i: (-rows[i][0], i))
    order = sorted(cells)
    total = sum(r[1] for r in rows)
    kept, n, depth = sorted(skin), sum(rows[i][1] for i in skin), 0
    while n < target and len(kept) < len(rows):
        took = False
        for k in order:
            if depth < len(cells[k]):
                i = cells[k][depth]
                if n + rows[i][1] <= target or len(kept) == len(skin):
                    kept.append(i)
                    n += rows[i][1]
                took = True
        if not took:
            break
        depth += 1
    keepset = set(kept)
    bmesh.ops.delete(bm, geom=[f for i, r in enumerate(rows) if i not in keepset for f in r[4]], context="FACES")
    base = [(v, v.co.copy(), rows[i][2]) for i in kept if i not in skin for v in rows[i][3]]

    def at(s):
        for v, co, c in base:
            v.co = c + (co - c) * s
        bm.to_mesh(ob.data)
        ob.data.update()
        return crown_cover([ob] + ([wood1] if wood1 is not None else []), H, R)

    want = crown_cover(list(l0.values()), H, R)
    goal = sum(want) / len(want)
    got = at(1.0)
    s_lo, s_hi, s = 1.0, CARD_SCALE_MAX, 1.0
    if n < total and sum(got) / len(got) < goal:
        for _ in range(9):
            s = (s_lo + s_hi) / 2
            got = at(s)
            if sum(got) / len(got) < goal:
                s_lo = s
            else:
                s_hi = s
        s = (s_lo + s_hi) / 2
        got = at(s)
    bm.free()
    worst = max(abs(g - w) / max(w, 1e-6) for g, w in zip(got, want))
    print("CARDS %s cards %d of %d (%d of %d triangles) scale %.3f cover %.4f want %.4f worst view %.1f %%%s"
          % (name, len(kept), len(rows), n, total, s, sum(got) / len(got), goal, 100 * worst,
             " SCALE-MAX" if s > CARD_SCALE_MAX - 0.02 else ""), flush=True)
    return ob, {"cards": len(kept), "skin_parts": len(skin), "cards_lod0": len(rows), "card_scale": round(s, 4), "cover_lod0": [round(x, 5) for x in want],
                "cover_lod1": [round(x, 5) for x in got]}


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
    pack_lod1_tris = sum(tris(o) for o in l1.values()) if "lod1" in var else None
    for parts, off in ((l0, off0), (l1, off1)):
        for o in parts.values():
            o.data.transform(Matrix.Translation(off))
    wood0 = JOB.get("lod1_wood") == "lod0"  # V3D-16 part 8: LOD 1's wood is LOD 0's
    if not wood0 and JOB.get("lod1_align") and "lod1" in var:  # part 9: the pack's LOD moved onto LOD 0, nothing else
        if align_lod1(l0, l1, off0 - off1, name) > ALIGN_MAX_M:
            print("ALIGN-LOOSE %s: the pack's LOD 1 does not fit LOD 0 within %.2f m" % (name, ALIGN_MAX_M), flush=True)
    if wood0:
        fits = "lod1" not in var or align_lod1(l0, l1, off0 - off1, name) <= ALIGN_MAX_M
        for o in [l1.pop("bark", None)] + ([l1.pop("leaf", None)] if "derive" in var or not fits else []):
            if o is not None:
                bpy.data.objects.remove(o, do_unlink=True)
        if not fits and "leaf" in l0:  # the pack's LOD is another shape: LOD 1's cards are LOD 0's, thinned
            print("ALIGN-FAILED %s: LOD 1 takes LOD 0's cards" % name, flush=True)
            l1["leaf"] = copy_object(l0["leaf"], "l1_leaf")
    lods_in = (l0,) if wood0 else (l0, l1)
    if "derive" in var:
        derive_dead(lods_in, var["derive"], name, "lod1" not in var)
    if var.get("drop_below_ground", KIND == "dead"):
        for parts in lods_in:  # roots that hang below the ground are cut at z = -0.3 m
            for o in parts.values():
                bm = bmesh.new()
                bm.from_mesh(o.data)
                bmesh.ops.delete(bm, geom=[f for f in bm.faces if max(v.co.z for v in f.verts) < -0.3], context="FACES")
                bm.to_mesh(o.data)
                bm.free()
    lod1_budget = var.get("lod1_tris", BUDGET[1])
    if wood0:
        reduce(l0, BUDGET[0])
        if "derive" in var:
            prune_floating(l0["bark"], name, 0)
        l1["bark"] = copy_object(l0["bark"], "l1_bark")
        reduce_keeping_wood(l1, lod1_budget, name, pack_lod1_tris)
        if "derive" in var:
            prune_floating(l1["bark"], name, 1)
        lod1_budget = max(lod1_budget, sum(tris(o) for o in l1.values()))
        l1 = {k: l1[k] for k in ("bark", "leaf") if k in l1}  # the wood first, as the other path joins
    else:
        # A derived dead tree whose LOD 1 comes from LOD 0's source drops its floating parts before
        # the reduction: collapsing can part a stem from the trunk, which the check would then drop
        # (V3D-13 part 2).
        early = "derive" in var and "lod1" not in var
        if early:
            prune_floating(l1["bark"], name, 1)
        reduce(l0, BUDGET[0])
        reduce(l1, lod1_budget, var.get("lod1_twigs_first", 0.0))
        if "derive" in var:
            for li, parts in enumerate((l0, l1)):
                if not (early and li == 1):
                    prune_floating(parts["bark"], name, li)
    cards_info = None
    if JOB.get("lod1_leaf") == "lod0" and "leaf" in l0 and "leaf" in l1 and "derive" not in var:  # V3D-16 part 9
        n_cards = tris(l1["leaf"])
        bpy.data.objects.remove(l1.pop("leaf"), do_unlink=True)
        l1["leaf"], cards_info = cards_like_lod0(l0, l1.get("bark"), n_cards + var.get("lod1_more_cards", 0), name)
        lod1_budget = max(lod1_budget, sum(tris(o) for o in l1.values()))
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
        if not GLB_ONLY:
            bake_impostor(lod0, out, written, name, w_px, h_px, fw, fh, var.get("impostor_cover"))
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
    info["lod1_budget"] = lod1_budget
    if cards_info:
        info["lod1_cards"] = cards_info
    for k, b in zip(info["tris"], [BUDGET[0], lod1_budget] + list(BUDGET[2:])):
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
