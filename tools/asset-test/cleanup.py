"""Clean one raw generated GLB into a game-ready prop (headless Blender, no hand editing).

  blender -b --factory-startup --python cleanup.py -- \
      --in RAW.glb --out OUT_DIR --prop PROP_ID [--props props.toml] [--tris N] [--tex N] [--samples N]

Writes OUT_DIR/<prop>.glb, OUT_DIR/<prop>.json and the baked textures as PNG
(OUT_DIR/<prop>_basecolor.png, _normal.png, _orm.png).

Method (see the "why" notes inline):
  1. Import, bake every transform into the mesh, join. TRELLIS.2 writes glTF Y-up, which the
     importer turns into Blender Z-up, so the prop is already upright; UPRIGHT below can rotate
     a prop that is not.
  2. Scale so the largest dimension is size_m of props.toml; origin at base centre, or at the grip
     for held props (GRIP table; default: centre of the bounding box's lower third).
  3. LOD0: a fresh copy of the raw geometry with no UVs or normals, welded, collapse-decimated to the
     class budget. Re-UV (Smart UV Project + concave packing) and rebake, rather than decimating with
     preserved UVs: the raw atlas has thousands of small charts, whose seams either stop the
     decimator well short of a 2,000-triangle budget or, if collapsed, smear texels across charts;
     and a normal map of the lost detail needs a bake from the raw mesh anyway, so the colour
     channels ride along in the same pass at no extra risk.
  4. Bake from the raw mesh onto LOD0 (Cycles on the CPU, selected-to-active): base colour and the
     packed occlusion/roughness/metallic map as emission (exact values, no lighting), normal in
     tangent space, OpenGL convention (+Y), Blender's default and what glTF and Godot expect.
     glTF packs roughness in G and metallic in B; R is written as 1 (no occlusion).
  5. LOD1 and LOD2: LOD0 collapse-decimated to 50% and 20%, UVs kept, sharing LOD0's textures.
  6. Collision: convex hulls of surface samples of LOD0; small props get one, furniture and large
     props are split greedily (axis-aligned cuts that most reduce the summed hull volume) into up to
     MAX_HULLS parts while the hulls are much larger than the mesh. Named <prop>_colN-convcolonly so
     Godot imports each as a StaticBody3D with a ConvexPolygonShape3D.
  7. One GLB per prop with the nodes <prop>_LOD0, <prop>_LOD1, <prop>_LOD2 and the hulls. Godot does
     not turn named LODs into its mesh LOD; a scene sets visibility ranges on the three nodes.
"""
import argparse, json, math, os, sys, time

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

try:
    import tomllib
except ImportError:  # Blender 4.5 ships Python 3.11, which has tomllib
    tomllib = None

BUDGET = {"small": 1800, "furniture": 4500, "large": 6000}  # LOD0 triangles per class
TEX = {"small": 1024, "furniture": 1024, "large": 2048}
MAX_HULLS = {"small": 1, "furniture": 6, "large": 8}
LOD_RATIOS = (0.5, 0.2)
VOXEL_RES = 320
# Grip hints for held props: "handle" finds a handle sticking out of a round body; "lower_third"
# is the centre of the bounding box's lower third; (u, v, w) is a point in the box, 0..1 per axis.
GRIP = {
    "wooden_tankard": "handle",
    "clay_jug": "handle",
    "candlestick": "lower_third",
    "pewter_plate": (0.5, 0.0, 0.5),   # rim edge
    "wooden_bowl": (0.5, 0.05, 0.6),
}
# Rotations (degrees about X, Y, Z in Blender axes) for props whose raw mesh is not upright.
UPRIGHT = {}


def log(*a):
    print("[cleanup]", *a, flush=True)


def parse():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    p = argparse.ArgumentParser()
    p.add_argument("--in", dest="inp", required=True)
    p.add_argument("--out", required=True)
    p.add_argument("--prop", required=True)
    p.add_argument("--props", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "props.toml"))
    p.add_argument("--tris", type=int, default=0)
    p.add_argument("--tex", type=int, default=0)
    p.add_argument("--samples", type=int, default=8)
    p.add_argument("--extrusion", type=float, default=0.006, help="bake cage extrusion, share of the diagonal")
    p.add_argument("--ray", type=float, default=0.03, help="bake max ray distance, share of the diagonal")
    return p.parse_args(argv)


def prop_info(path, pid):
    with open(path, "rb") as f:
        data = tomllib.load(f)
    for pr in data["prop"]:
        if pr["id"] == pid:
            return pr
    raise SystemExit(f"prop {pid} not in {path}")


def select_only(objs, active=None):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = active or objs[0]


def tri_count(o):
    return sum(len(p.vertices) - 2 for p in o.data.polygons)


def mesh_arrays(me):
    co = np.empty(len(me.vertices) * 3, np.float64)
    me.vertices.foreach_get("co", co)
    me.calc_loop_triangles()
    tris = np.empty(len(me.loop_triangles) * 3, np.int64)
    me.loop_triangles.foreach_get("vertices", tris)
    return co.reshape(-1, 3), tris.reshape(-1, 3)


def bare_copy(src, name):
    """A copy of the geometry only: no UVs, normals, materials or attributes."""
    co, tris = mesh_arrays(src.data)
    me = bpy.data.meshes.new(name)
    me.vertices.add(len(co))
    me.vertices.foreach_set("co", co.astype(np.float32).ravel())
    me.loops.add(tris.size)
    me.loops.foreach_set("vertex_index", tris.astype(np.int32).ravel())
    me.polygons.add(len(tris))
    me.polygons.foreach_set("loop_start", (np.arange(len(tris)) * 3).astype(np.int32))
    me.update()
    me.validate()
    o = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(o)
    return o


def decimate_to(o, target, keep_uv):
    for _ in range(3):
        n = tri_count(o)
        if n <= target * 1.02:
            break
        m = o.modifiers.new("dec", "DECIMATE")
        m.decimate_type = "COLLAPSE"
        m.ratio = max(target / n, 1e-4)
        m.use_collapse_triangulate = True
        select_only([o])
        bpy.ops.object.modifier_apply(modifier=m.name)
    return tri_count(o)


def grip_point(co, mode):
    lo, hi = co.min(0), co.max(0)
    size = hi - lo
    if isinstance(mode, tuple):
        return lo + size * np.array(mode)
    if mode == "handle":
        # The axis (x or y) and direction in which the box sticks out furthest from a round body:
        # the body's radius is half the box size on the other horizontal axis.
        best = None
        for ax in (0, 1):
            other = 1 - ax
            r = size[other] / 2
            for sgn in (1, -1):
                start = lo[ax] if sgn > 0 else hi[ax]
                edge = start + sgn * 2 * r
                proj = (co[:, ax] - edge) * sgn
                over = proj.max()
                if best is None or over > best[0]:
                    best = (over, ax, sgn, edge)
        over, ax, sgn, edge = best
        if over > 0.08 * size.max():
            sel = co[((co[:, ax] - edge) * sgn) > 0.25 * over]
            g = sel.mean(0)
            log(f"grip: handle on axis {ax} side {sgn}, protrudes {over:.3f} m, {len(sel)} verts")
            return g
        log("grip: no handle found, using lower third")
    c = (lo + hi) / 2
    return np.array([c[0], c[1], lo[2] + size[2] / 6])


def principled_sources(mat):
    nt = mat.node_tree
    p = next((n for n in nt.nodes if n.type == "BSDF_PRINCIPLED"), None)
    if p is None:
        return None
    def src(name):
        s = p.inputs[name]
        return s.links[0].from_socket if s.is_linked else s.default_value
    return p, src("Base Color"), src("Roughness"), src("Metallic")


def set_emission(mat, mode):
    """Point the material output at an emission shader carrying base colour or packed ORM."""
    nt = mat.node_tree
    out = next(n for n in nt.nodes if n.type == "OUTPUT_MATERIAL")
    res = principled_sources(mat)
    if res is None:
        return
    _p, base, rough, metal = res
    em = nt.nodes.new("ShaderNodeEmission")
    em.inputs["Strength"].default_value = 1.0
    if mode == "white":
        em.inputs["Color"].default_value = (1, 1, 1, 1)
    elif mode == "base":
        if isinstance(base, bpy.types.NodeSocket):
            nt.links.new(base, em.inputs["Color"])
        else:
            em.inputs["Color"].default_value = base
    else:
        cc = nt.nodes.new("ShaderNodeCombineColor")
        cc.inputs[0].default_value = 1.0
        for i, s in ((1, rough), (2, metal)):
            if isinstance(s, bpy.types.NodeSocket):
                nt.links.new(s, cc.inputs[i])
            else:
                cc.inputs[i].default_value = s
        nt.links.new(cc.outputs[0], em.inputs["Color"])
    nt.links.new(em.outputs[0], out.inputs["Surface"])
    mat["_emit_node"] = em.name


def restore_surface(mat, orig_links):
    nt = mat.node_tree
    out = next(n for n in nt.nodes if n.type == "OUTPUT_MATERIAL")
    nt.links.new(orig_links[mat.name], out.inputs["Surface"])


def surface_samples(o, n, seed=0):
    co, tris = mesh_arrays(o.data)
    a, b, c = co[tris[:, 0]], co[tris[:, 1]], co[tris[:, 2]]
    area = np.linalg.norm(np.cross(b - a, c - a), axis=1) / 2
    rng = np.random.default_rng(seed)
    idx = rng.choice(len(tris), size=n, p=area / area.sum())
    u, v = rng.random(n), rng.random(n)
    flip = u + v > 1
    u[flip], v[flip] = 1 - u[flip], 1 - v[flip]
    pts = a[idx] + (b[idx] - a[idx]) * u[:, None] + (c[idx] - a[idx]) * v[:, None]
    return np.vstack([pts, co])


def hull_bm(pts):
    bm = bmesh.new()
    for p in pts:
        bm.verts.new(p)
    res = bmesh.ops.convex_hull(bm, input=bm.verts[:])
    junk = {id(g): g for g in res["geom_interior"] + res["geom_unused"] if isinstance(g, bmesh.types.BMVert)}
    bmesh.ops.delete(bm, geom=list(junk.values()), context="VERTS")
    return bm


def hull_volume(pts):
    if len(pts) < 4:
        return 0.0
    bm = hull_bm(pts)
    v = abs(bm.calc_volume())
    bm.free()
    return v


def decompose(pts, mesh_vol, max_parts):
    rng = np.random.default_rng(1)
    sub = lambda p: p if len(p) <= 3000 else p[rng.choice(len(p), 3000, replace=False)]
    parts = [pts]
    vols = [hull_volume(sub(pts))]
    while len(parts) < max_parts:
        total = sum(vols)
        if mesh_vol > 0 and total <= 1.25 * mesh_vol:
            break
        best = None
        for i, p in enumerate(parts):
            if len(p) < 200:
                continue
            lo, hi = p.min(0), p.max(0)
            for ax in range(3):
                for f in (0.15, 0.3, 0.45, 0.55, 0.7, 0.85):
                    cut = lo[ax] + (hi[ax] - lo[ax]) * f
                    a, b = p[p[:, ax] <= cut], p[p[:, ax] > cut]
                    if len(a) < 50 or len(b) < 50:
                        continue
                    va, vb = hull_volume(sub(a)), hull_volume(sub(b))
                    gain = vols[i] - va - vb
                    if best is None or gain > best[0]:
                        best = (gain, i, a, b, va, vb)
        if best is None or best[0] < 0.08 * total:
            break
        _g, i, a, b, va, vb = best
        parts[i:i + 1] = [a, b]
        vols[i:i + 1] = [va, vb]
    return parts


def hull_object(pts, name, max_verts=48):
    bm = hull_bm(pts)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(o)
    if len(me.vertices) > max_verts:
        decimate_to(o, max(2 * max_verts - 4, 8), keep_uv=False)
        co, _t = mesh_arrays(o.data)
        bm = hull_bm(co)
        bm.to_mesh(o.data)
        bm.free()
    return o


def uv_coverage(o, res):
    me = o.data
    me.calc_loop_triangles()
    uv = np.empty(len(me.loops) * 2, np.float64)
    me.uv_layers.active.data.foreach_get("uv", uv)
    uv = uv.reshape(-1, 2) * res
    loops = np.empty(len(me.loop_triangles) * 3, np.int64)
    me.loop_triangles.foreach_get("loops", loops)
    tri = uv[loops.reshape(-1, 3)]
    mask = np.zeros((res, res), bool)
    for a, b, c in tri:
        x0, y0 = np.floor(np.minimum(np.minimum(a, b), c)).astype(int).clip(0, res - 1)
        x1, y1 = np.ceil(np.maximum(np.maximum(a, b), c)).astype(int).clip(0, res - 1)
        xs, ys = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        d = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
        if abs(d) < 1e-12:
            continue
        w1 = ((xs - a[0]) * (c[1] - a[1]) - (ys - a[1]) * (c[0] - a[0])) / d
        w2 = ((b[0] - a[0]) * (ys - a[1]) - (b[1] - a[1]) * (xs - a[0])) / d
        inside = (w1 >= 0) & (w2 >= 0) & (w1 + w2 <= 1)
        mask[y0:y1 + 1, x0:x1 + 1] |= inside
    return mask


def make_image(name, size, non_color):
    img = bpy.data.images.new(name, size, size, alpha=False, float_buffer=False)
    if non_color:
        img.colorspace_settings.name = "Non-Color"
    return img


def main():
    a = parse()
    t0 = time.time()
    times = {}
    info = prop_info(a.props, a.prop)
    cls = info["class"]
    target = a.tris or BUDGET[cls]
    tex = a.tex or TEX[cls]
    os.makedirs(a.out, exist_ok=True)
    pid = a.prop

    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=a.inp)
    meshes = [o for o in bpy.context.scene.objects if o.type == "MESH"]
    for o in meshes:
        o.data.transform(o.matrix_world)
        o.parent = None
        o.matrix_world = Matrix.Identity(4)
    for o in [o for o in bpy.context.scene.objects if o.type != "MESH"]:
        bpy.data.objects.remove(o)
    if len(meshes) > 1:
        select_only(meshes)
        bpy.ops.object.join()
    high = bpy.context.view_layer.objects.active if len(meshes) > 1 else meshes[0]
    high.name = "raw"
    raw_tris = tri_count(high)
    if pid in UPRIGHT:
        rx, ry, rz = (math.radians(v) for v in UPRIGHT[pid])
        from mathutils import Euler
        high.data.transform(Euler((rx, ry, rz)).to_matrix().to_4x4())
    co, _t = mesh_arrays(high.data)
    lo, hi = co.min(0), co.max(0)
    raw_dims = hi - lo
    s = info["size_m"] / raw_dims.max()
    high.data.transform(Matrix.Scale(s, 4))
    co = co * s
    lo, hi = co.min(0), co.max(0)
    base = np.array([(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, lo[2]])
    origin = grip_point(co, GRIP.get(pid, "lower_third")) if info.get("held") else base
    high.data.transform(Matrix.Translation(Vector(-origin)))
    dims = hi - lo
    diag = float(np.linalg.norm(dims))
    times["import_scale"] = time.time() - t0
    log(f"raw tris {raw_tris}, scale {s:.4f}, dims {dims.round(3).tolist()}")

    # LOD0
    t = time.time()
    low = bare_copy(high, f"{pid}_LOD0")
    # A voxel remesh first: the raw surface has non-manifold edges and loose shells, on which
    # Blender's collapse decimation stalls (welded tankard: 21,000 triangles at a 1,800 target).
    # The remeshed surface is manifold and decimates to any budget; detail below a voxel
    # (largest dimension / VOXEL_RES) is lost from the geometry but kept by the bake.
    rm = low.modifiers.new("remesh", "REMESH")
    rm.mode = "VOXEL"
    rm.voxel_size = float(dims.max()) / VOXEL_RES
    select_only([low])
    bpy.ops.object.modifier_apply(modifier=rm.name)
    remesh_tris = tri_count(low)
    lod0_tris = decimate_to(low, target, keep_uv=False)
    me = low.data
    me.shade_smooth()
    me.set_sharp_from_angle(angle=math.radians(75))
    times["decimate"] = time.time() - t
    log(f"LOD0 tris {lod0_tris}")

    # UVs
    t = time.time()
    select_only([low])
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.0, area_weight=0.0,
                             correct_aspect=True, scale_to_bounds=False)
    bpy.ops.uv.pack_islands(udim_source="CLOSEST_UDIM", rotate=True, shape_method="CONCAVE",
                            margin_method="FRACTION", margin=6.0 / tex)
    bpy.ops.object.mode_set(mode="OBJECT")
    times["uv"] = time.time() - t

    # bake material on LOD0
    mat = bpy.data.materials.new(f"{pid}_mat")
    mat.use_nodes = True
    nt = mat.node_tree
    pr = nt.nodes["Principled BSDF"]
    img_base = make_image(f"{pid}_basecolor", tex, False)
    img_nrm = make_image(f"{pid}_normal", tex, True)
    img_orm = make_image(f"{pid}_orm", tex, True)
    n_base = nt.nodes.new("ShaderNodeTexImage"); n_base.image = img_base
    n_nrm = nt.nodes.new("ShaderNodeTexImage"); n_nrm.image = img_nrm
    n_orm = nt.nodes.new("ShaderNodeTexImage"); n_orm.image = img_orm
    low.data.materials.append(mat)

    # bake
    t = time.time()
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = a.samples
    sc.cycles.use_denoising = False
    bk = sc.render.bake
    bk.use_selected_to_active = True
    bk.use_cage = False
    bk.cage_extrusion = a.extrusion * diag
    bk.max_ray_distance = a.ray * diag
    bk.margin = 16
    bk.margin_type = "EXTEND"
    bk.use_clear = True
    hmats = [m for m in high.data.materials if m and m.use_nodes]
    orig = {}
    for m in hmats:
        out = next(n for n in m.node_tree.nodes if n.type == "OUTPUT_MATERIAL")
        orig[m.name] = out.inputs["Surface"].links[0].from_socket
    select_only([high, low], active=low)
    # Two bakes per map: a tight cage (extrusion below the wall thickness of thin vessels, so a ray
    # cannot start inside the wall and pick up the inner surface's colour) and a loose one that
    # fills only the texels whose ray missed in the tight bake (found with a white mask bake).
    near = (a.extrusion * diag, a.ray * diag)
    far = (0.02 * diag, 0.08 * diag)

    def bake(kind, node, cage, emit_mode=None):
        bk.cage_extrusion, bk.max_ray_distance = cage
        for m in hmats:
            if emit_mode:
                set_emission(m, emit_mode)
            else:
                restore_surface(m, orig)
        nt.nodes.active = node
        if kind == "NORMAL":
            bpy.ops.object.bake(type="NORMAL", normal_space="TANGENT",
                                normal_r="POS_X", normal_g="POS_Y", normal_b="POS_Z")
        else:
            bpy.ops.object.bake(type="EMIT")
        buf = np.empty(tex * tex * 4, np.float32)
        node.image.pixels.foreach_get(buf)
        return buf.reshape(-1, 4)

    img_mask = make_image(f"{pid}_mask", tex, True)
    n_mask = nt.nodes.new("ShaderNodeTexImage"); n_mask.image = img_mask
    mask = bake("EMIT", n_mask, near, "white")[:, 0] > 0.5
    for kind, node, mode in (("EMIT", n_base, "base"), ("EMIT", n_orm, "orm"), ("NORMAL", n_nrm, None)):
        loose = bake(kind, node, far, mode).copy()
        tight = bake(kind, node, near, mode)
        tight[~mask] = loose[~mask]
        node.image.pixels.foreach_set(tight.ravel())
        times[f"bake_{mode or 'normal'}"] = time.time() - t
    for m in hmats:
        restore_surface(m, orig)
    nt.nodes.remove(n_mask)
    times["bake"] = time.time() - t
    for img in (img_base, img_nrm, img_orm):
        img.filepath_raw = os.path.join(a.out, img.name + ".png")
        img.file_format = "PNG"
        img.save()

    # fault check: UV coverage, and the share of black texels inside the UV islands (missed rays
    # bake black), both on a 256 x 256 raster of the LOD0 UV triangles
    cover = uv_coverage(low, 256)
    px = np.empty(tex * tex * 4, np.float32)
    img_base.pixels.foreach_get(px)
    step = tex // 256
    rgb = px.reshape(tex, tex, 4)[::step, ::step, :3]
    black = rgb.max(2) < 1e-4  # a missed ray bakes exactly black
    uv_used = float(cover.mean())
    black_share = float((black & cover).sum() / max(cover.sum(), 1))
    missed = ~mask.reshape(tex, tex)[::step, ::step]
    miss_share = float((missed & cover).sum() / max(cover.sum(), 1))

    # wire the final material
    links = nt.links
    links.new(n_base.outputs["Color"], pr.inputs["Base Color"])
    nmap = nt.nodes.new("ShaderNodeNormalMap")
    links.new(n_nrm.outputs["Color"], nmap.inputs["Color"])
    links.new(nmap.outputs["Normal"], pr.inputs["Normal"])
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    links.new(n_orm.outputs["Color"], sep.inputs["Color"])
    links.new(sep.outputs[1], pr.inputs["Roughness"])
    links.new(sep.outputs[2], pr.inputs["Metallic"])

    # LOD1, LOD2
    t = time.time()
    lods = [low]
    for i, r in enumerate(LOD_RATIOS, start=1):
        o = low.copy()
        o.data = low.data.copy()
        o.name = f"{pid}_LOD{i}"
        sc.collection.objects.link(o)
        decimate_to(o, max(int(lod0_tris * r), 12), keep_uv=True)
        lods.append(o)
    times["lods"] = time.time() - t

    # collision
    t = time.time()
    pts = surface_samples(low, 20000)
    bm = bmesh.new()
    bm.from_mesh(low.data)
    mesh_vol = abs(bm.calc_volume())
    bm.free()
    parts = decompose(pts, mesh_vol, MAX_HULLS[cls])
    hulls = [hull_object(p, f"{pid}_col{i}-convcolonly") for i, p in enumerate(parts)]
    hull_vol = sum(hull_volume(mesh_arrays(h.data)[0]) for h in hulls)
    times["collision"] = time.time() - t

    # export
    t = time.time()
    sc.collection.objects.unlink(high)
    glb = os.path.join(a.out, f"{pid}.glb")
    select_only(lods + hulls)
    bpy.ops.export_scene.gltf(filepath=glb, export_format="GLB", use_selection=True,
                              export_tangents=True, export_yup=True, export_apply=True,
                              export_image_format="AUTO", export_materials="EXPORT")
    times["export"] = time.time() - t

    rgba_mip = tex * tex * 4 * 4 / 3
    bc1 = tex * tex * 0.5 * 4 / 3
    bc57 = tex * tex * 1.0 * 4 / 3
    rep = {
        "prop": pid,
        "class": cls,
        "held": bool(info.get("held")),
        "input": a.inp,
        "glb": glb,
        "raw_triangles": raw_tris,
        "remesh_triangles": remesh_tris,
        "triangles": {"LOD0": tri_count(lods[0]), "LOD1": tri_count(lods[1]), "LOD2": tri_count(lods[2])},
        "dimensions_m": [round(float(v), 4) for v in dims],
        "origin": "grip" if info.get("held") else "base centre",
        "base_offset_m": [round(float(v), 4) for v in (base - origin)],  # from origin to base centre, Blender axes
        "textures": {"size": tex, "maps": ["basecolor (sRGB)", "normal (tangent, OpenGL)", "orm (R=1, G=roughness, B=metallic)"]},
        "texture_memory_bytes": {
            "rgba8_mipmapped": int(3 * rgba_mip),
            "vram_bc1_bc5_bc1": int(bc1 + bc57 + bc1),
            "vram_bc7_bc5_bc7": int(3 * bc57),
        },
        "collision_shapes": len(hulls),
        "collision_hull_vertices": [len(h.data.vertices) for h in hulls],
        "collision_hull_over_mesh_volume": round(hull_vol / mesh_vol, 3) if mesh_vol > 0 else None,
        "uv_used_share": round(uv_used, 3),
        "black_texel_share_in_islands": round(black_share, 4),
        "tight_bake_miss_share": round(miss_share, 4),
        "seconds": {k: round(v, 2) for k, v in times.items()},
        "wall_seconds": round(time.time() - t0, 2),
    }
    json.dump(rep, open(os.path.join(a.out, f"{pid}.json"), "w"), indent=1)
    log("DONE", json.dumps(rep["triangles"]), "wall", rep["wall_seconds"])


try:
    main()
except Exception as e:
    import traceback
    traceback.print_exc()
    print("[cleanup] FAILED:", e, flush=True)
    sys.exit(1)
