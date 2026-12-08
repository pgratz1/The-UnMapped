"""Clean one raw generated GLB into a game-ready prop (headless Blender, no hand editing).

  blender -b --factory-startup --python cleanup.py -- \
      --in RAW.glb --out OUT_DIR --prop PROP_ID [--name NAME] [--props props.toml] [--tris N] [--tex N]

Writes OUT_DIR/<name>.glb, OUT_DIR/<name>.json and the baked textures as PNG
(<name>_basecolor.png, _normal.png, _orm.png, and the _lod2_* set). NAME defaults to PROP_ID.

Method (see the "why" notes inline):
  1. Import, bake every transform into the mesh, join. TRELLIS.2 writes glTF Y-up, which the
     importer turns into Blender Z-up, so upright props are already upright.
  2. Orientation. Props drawn lying or leaning (ORIENT, "lying") are re-oriented by the principal
     axes of their surface: the long axis along Blender +X (Godot +X), the shortest axis up, the
     end with more surface (the head of a hammer or axe, the brush of a broom) at +X, then rolled
     about the long axis to the pose with the lowest centre of surface above its lowest point,
     the pose a real object comes to rest in on a table.
  3. Scale so the largest dimension is size_m of props.toml; origin at base centre, or at the grip
     for held props (GRIP table, one hint per held prop).
  4. LOD0: voxel remesh of the raw geometry, collapse decimation to ~15,000 triangles, then a
     weighted decimation to the budget in which enclosed surfaces (the inside of a jug below its
     neck, found by ambient rays) cost less, so the silhouette keeps the triangles. Smooth
     shading with sharp edges by angle (SHARP_ROUND for turned and round props).
  5. Re-UV (Smart UV Project + concave packing).
  6. Bake by nearest-surface transfer, not by rays: every texel of LOD0 finds the nearest point of
     the raw surface (BVH), whose raw texture colour, roughness/metallic and shading normal are
     copied. A ray bake from a cage picked up the body or the inside of thin parts (the jug's
     handle came out patchy); the nearest surface cannot jump across a gap wider than the
     decimation error. Where the nearest raw face points away from the LOD0 normal (a wall seen
     from the wrong side), a short ray along the normal picks the right wall. Normals are written
     in LOD0's MikkTSpace tangent space (OpenGL, +Y), as glTF and Godot expect.
  7. LOD1: LOD0 collapse-decimated to 50%, UVs kept, LOD0's textures. LOD2: its own decimation to
     20% with its own UVs and its own quarter-size texture set baked the same way, because a 20%
     collapse with kept UVs stretched texels across islands (smears on jug and lantern).
  8. Collision: convex hulls of surface samples of LOD0 (see decompose). Named
     <name>_colN-convcolonly so Godot imports each as a StaticBody3D with a ConvexPolygonShape3D.
  9. One GLB with <name>_LOD0, _LOD1, _LOD2 and the hulls. A scene sets visibility ranges on the
     three nodes; Godot's own LOD generation is switched off in the import settings.
"""
import argparse, json, math, os, sys, time

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

import tomllib

BUDGET = {"small": 1800, "furniture": 4500, "large": 6000}  # LOD0 triangles per class
HELD_BUDGET = 2000  # held props: the top of the brief's 500-2,000 range
TEX = {"small": 1024, "furniture": 1024, "large": 2048}
MAX_HULLS = {"small": 1, "furniture": 6, "large": 8}
LOD_RATIOS = (0.5, 0.2)
VOXEL_RES = 320
PRE_DECIMATE = 15000      # unweighted step before the openness-weighted decimation
OPEN_RAYS = 32            # ambient rays per vertex for the openness weight
OPEN_LIMIT = 0.35         # openness below which a vertex counts as enclosed
THICKEN_OPEN = 0.2        # openness below which a vertex is pushed into its cavity
THICKEN = 0.008           # push distance at openness 0, share of the largest dimension
LOD2_THICKEN = 4.0
SHARP_ROUND = 80.0        # sharp-edge angle for turned and round props (degrees)
SHARP_DEFAULT = 60.0
ROUND = {"wooden_tankard", "clay_jug", "wooden_bowl", "pewter_plate", "candlestick", "glass_bottle",
         "barrel", "grain_sack", "round_shield", "oil_lantern"}
ORIENT = {"broom": "lying", "wood_axe": "lying", "iron_sword": "lying", "iron_key": "lying",
          "smith_hammer": "lying", "tongs": "lying"}
# Grip hints for held props, in the props' final axes (Blender, Z up, lying props long along X):
#   "handle"              a handle sticking out of a round body (centre of its outer part)
#   ("axis", f)           the centre of the horizontal slice at height fraction f (stem, neck)
#   ("end", s, f)         the centre of the slice at fraction f of the length from the -X (s=-1)
#                         or +X (s=+1) end (handles of tools; the head end is +X)
#   ("box", (u, v, w))    a point in the bounding box, 0..1 per axis
GRIP = {
    "wooden_tankard": "handle",
    "clay_jug": "handle",
    "wooden_bowl": ("box", (0.5, 0.04, 0.75)),   # rim, side nearest -Y
    "pewter_plate": ("box", (0.5, 0.02, 0.6)),   # rim edge
    "candlestick": ("axis", 0.35),               # the stem above the drip pan
    "glass_bottle": ("axis", 0.82),              # the neck
    "iron_key": ("end", -1, 0.12),               # the bow
    "smith_hammer": ("end", -1, 0.22),           # the handle, a hand's width from its end
    "tongs": ("end", -1, 0.2),                   # the handles
    "bound_book": ("box", (0.5, 0.0, 0.5)),      # middle of one long edge
}


def log(*a):
    print("[cleanup]", *a, flush=True)


def parse():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    p = argparse.ArgumentParser()
    p.add_argument("--in", dest="inp", required=True)
    p.add_argument("--out", required=True)
    p.add_argument("--prop", required=True)
    p.add_argument("--name", default="")
    p.add_argument("--props", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "props.toml"))
    p.add_argument("--tris", type=int, default=0)
    p.add_argument("--tex", type=int, default=0)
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
    return tri_count_me(o.data)


def tri_count_me(me):
    return sum(len(p.vertices) - 2 for p in me.polygons)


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


def remove_cavities(o):
    """Delete the closed inner shells that the voxel remesh leaves inside a raw surface that is
    not watertight (a hollow skin: half the triangles were spent on invisible cavity walls).
    A cavity shell's normals point into the cavity, so its signed volume is negative; loose
    debris under 0.1% of the triangles goes too."""
    co, tris = mesh_arrays(o.data)
    n = len(co)
    # connected components: repeated min-label propagation over triangle edges
    lab = np.arange(n)
    e = np.concatenate([tris[:, [0, 1]], tris[:, [1, 2]], tris[:, [2, 0]]])
    while True:
        m = np.minimum(lab[e[:, 0]], lab[e[:, 1]])
        new = lab.copy()
        np.minimum.at(new, e[:, 0], m)
        np.minimum.at(new, e[:, 1], m)
        new = new[new]
        if (new == lab).all():
            break
        lab = new
    tl = lab[tris[:, 0]]
    a, b, c = co[tris[:, 0]], co[tris[:, 1]], co[tris[:, 2]]
    vol = (a * np.cross(b, c)).sum(1) / 6
    comps, inv = np.unique(tl, return_inverse=True)
    cvol = np.bincount(inv, weights=vol)
    ctri = np.bincount(inv)
    drop = (cvol < 0) | (ctri < 0.001 * len(tris))
    if not drop.any():
        return 0, len(comps)
    dead = drop[inv]
    bm = bmesh.new()
    bm.from_mesh(o.data)
    bm.faces.ensure_lookup_table()
    # loop triangles of a remeshed quad mesh: map back through polygon index
    o.data.calc_loop_triangles()
    lt_poly = np.empty(len(o.data.loop_triangles), np.int64)
    o.data.loop_triangles.foreach_get("polygon_index", lt_poly)
    dead_polys = np.unique(lt_poly[dead])
    bmesh.ops.delete(bm, geom=[bm.faces[int(i)] for i in dead_polys], context="FACES")
    loose = [v for v in bm.verts if not v.link_faces]
    bmesh.ops.delete(bm, geom=loose, context="VERTS")
    bm.to_mesh(o.data)
    bm.free()
    o.data.update()
    return int(drop.sum()), len(comps)


STALLED = []


def decimate_to(o, target, vgroup=None, factor=0.0):
    for _ in range(4):
        n = tri_count(o)
        if n <= target * 1.02:
            break
        m = o.modifiers.new("dec", "DECIMATE")
        m.decimate_type = "COLLAPSE"
        m.ratio = max(target / n, 1e-4)
        m.use_collapse_triangulate = True
        if vgroup:
            # weight 1 is decimated first, weight 0 is kept (tested: not inverted)
            m.vertex_group = vgroup
            m.vertex_group_factor = factor
        select_only([o])
        bpy.ops.object.modifier_apply(modifier=m.name)
    if vgroup and tri_count(o) > target * 1.02:
        # the weighted collapse stalls short of the target; finish unweighted
        return decimate_to(o, target)
    if tri_count(o) > target * 1.15 and not o.name.endswith("-convcolonly"):
        # Collapse stalls on meshes with many thin tubes (lantern wires: 5,400 at a 1,800
        # target), where any further collapse would fold a face. Quadriflow was tried as a
        # fallback and tore the lantern into fragments, so the stall is kept and reported.
        log(f"collapse stalled at {tri_count(o)} triangles (target {target}): over budget")
        STALLED.append({"object": o.name, "target": target, "reached": tri_count(o)})
    return tri_count(o)


def surface_samples(o, n, seed=0, with_verts=True):
    co, tris = mesh_arrays(o.data)
    return samples_of(co, tris, n, seed, with_verts)


def samples_of(co, tris, n, seed=0, with_verts=True):
    a, b, c = co[tris[:, 0]], co[tris[:, 1]], co[tris[:, 2]]
    area = np.linalg.norm(np.cross(b - a, c - a), axis=1) / 2
    rng = np.random.default_rng(seed)
    idx = rng.choice(len(tris), size=n, p=area / area.sum())
    u, v = rng.random(n), rng.random(n)
    flip = u + v > 1
    u[flip], v[flip] = 1 - u[flip], 1 - v[flip]
    pts = a[idx] + (b[idx] - a[idx]) * u[:, None] + (c[idx] - a[idx]) * v[:, None]
    return np.vstack([pts, co]) if with_verts else pts


# ---------------------------------------------------------------- orientation and grip

def lying_rotation(pts):
    """Rotation matrix (3x3) for a lying prop: long axis to +X, head end at +X, rolled to the
    lowest centre above the support."""
    c = pts.mean(0)
    q = pts - c
    w, v = np.linalg.eigh(np.cov(q.T))
    order = np.argsort(w)[::-1]
    ax = v[:, order].T              # rows: long, middle, short
    ax[2] = np.cross(ax[0], ax[1])  # right-handed
    r = ax
    x = q @ r[0]
    lo, hi = x.min(), x.max()
    L = hi - lo
    n_hi = (x > hi - 0.25 * L).sum()
    n_lo = (x < lo + 0.25 * L).sum()
    if n_lo > n_hi:  # head end (more surface) to +X: turn 180 degrees about Z
        r = np.array([-r[0], -r[1], r[2]])
    best = None
    q2 = q @ r.T
    for deg in range(0, 360, 2):
        a = math.radians(deg)
        rx = np.array([[1, 0, 0], [0, math.cos(a), -math.sin(a)], [0, math.sin(a), math.cos(a)]])
        z = q2 @ rx[2]
        h = -z.min()  # height of the centre above the lowest point
        if best is None or h < best[0] - 1e-9:
            best = (h, deg, rx)
    return best[2] @ r, best[1]


def grip_point(pts, mode):
    lo, hi = pts.min(0), pts.max(0)
    size = hi - lo
    if isinstance(mode, tuple) and mode[0] == "box":
        return lo + size * np.array(mode[1]), "box"
    if isinstance(mode, tuple) and mode[0] == "axis":
        z = lo[2] + size[2] * mode[1]
        sl = pts[np.abs(pts[:, 2] - z) < 0.04 * size[2]]
        g = sl.mean(0) if len(sl) else (lo + hi) / 2
        return np.array([g[0], g[1], z]), f"stem at {mode[1]:.2f} of height"
    if isinstance(mode, tuple) and mode[0] == "end":
        _k, s, f = mode
        x = (lo[0] + f * size[0]) if s < 0 else (hi[0] - f * size[0])
        sl = pts[np.abs(pts[:, 0] - x) < 0.04 * size[0]]
        g = sl.mean(0) if len(sl) else (lo + hi) / 2
        return np.array([x, g[1], g[2]]), f"{f:.2f} of the length from the {'-X' if s < 0 else '+X'} end"
    if mode == "handle":
        # the horizontal axis and direction in which the shape sticks out furthest from a round
        # body, whose radius is half the box size on the other horizontal axis
        best = None
        for ax in (0, 1):
            r = size[1 - ax] / 2
            for sgn in (1, -1):
                start = lo[ax] if sgn > 0 else hi[ax]
                edge = start + sgn * 2 * r
                over = ((pts[:, ax] - edge) * sgn).max()
                if best is None or over > best[0]:
                    best = (over, ax, sgn, edge)
        over, ax, sgn, edge = best
        if over > 0.08 * size.max():
            sel = pts[((pts[:, ax] - edge) * sgn) > 0.25 * over]
            log(f"grip: handle on axis {ax} side {sgn}, protrudes {over:.3f} m, {len(sel)} samples")
            return sel.mean(0), "handle"
        log("grip: no handle found, using lower third")
    c = (lo + hi) / 2
    return np.array([c[0], c[1], lo[2] + size[2] / 3]), "lower third"


# ---------------------------------------------------------------- openness weights

def thicken_inside(o, diag, size):
    """Vertex group 'enclosed': weight 1 for vertices that see little open sky (the inside of a
    vessel), 0 for open ones; the decimator spends fewer triangles where the weight is high."""
    me = o.data
    co, tris = mesh_arrays(me)
    # vertex normals from area-weighted face normals (the mesh's cached normals were not
    # trustworthy right after a modifier was applied)
    fnr = np.cross(co[tris[:, 1]] - co[tris[:, 0]], co[tris[:, 2]] - co[tris[:, 0]])
    nrm = np.zeros_like(co)
    for k in range(3):
        np.add.at(nrm, tris[:, k], fnr)
    nrm /= np.maximum(np.linalg.norm(nrm, axis=1), 1e-30)[:, None]
    bvh = BVHTree.FromPolygons([tuple(v) for v in co], [tuple(t) for t in tris])
    rng = np.random.default_rng(7)
    d = rng.normal(size=(OPEN_RAYS, 3))
    d /= np.linalg.norm(d, axis=1)[:, None]
    eps = 1e-3 * diag
    opn = np.zeros(len(co))
    for i in range(len(co)):
        n = nrm[i]
        dirs = d * np.sign(d @ n)[:, None]
        dirs = dirs + n  # cosine-ish lobe around the normal
        dirs /= np.linalg.norm(dirs, axis=1)[:, None]
        p = Vector(co[i] + n * eps)
        free = 0
        for dv in dirs:
            if bvh.ray_cast(p, Vector(dv), diag)[0] is None:
                free += 1
        opn[i] = free / OPEN_RAYS
    # Thin walls: the inside of a vessel lies a wall's thickness (2 to 3 mm on the jug) behind
    # the outside, and two surfaces decimated independently cross each other: the inner wall
    # showed through the outer one as dark triangles at 2,000 triangles. Enclosed vertices are
    # pushed into the cavity along their normal before the final decimation, which thickens the
    # wall from the inside, where it cannot be seen.
    push = np.clip((THICKEN_OPEN - opn) / THICKEN_OPEN, 0.0, 1.0) * THICKEN * size
    # LOD2 (a fifth of the triangles) needs a thicker wall: a copy pushed LOD2_THICKEN times as far
    far = bare_copy(o, o.name + "_far")
    if push.any():
        far.data.vertices.foreach_set("co", (co + nrm * (LOD2_THICKEN * push)[:, None]).astype(np.float32).ravel())
        far.data.update()
        me.vertices.foreach_set("co", (co + nrm * push[:, None]).astype(np.float32).ravel())
        me.update()
    return float((push > 0).mean()), far


# ---------------------------------------------------------------- nearest-surface bake

class RawSurface:
    def __init__(self, o):
        me = o.data
        co, tris = mesh_arrays(me)
        self.co, self.tris = co, tris
        nl = len(me.loop_triangles)
        lt_loops = np.empty(nl * 3, np.int64)
        me.loop_triangles.foreach_get("loops", lt_loops)
        self.lt_loops = lt_loops.reshape(-1, 3)
        lt_poly = np.empty(nl, np.int64)
        me.loop_triangles.foreach_get("polygon_index", lt_poly)
        pmat = np.empty(len(me.polygons), np.int64)
        me.polygons.foreach_get("material_index", pmat)
        self.tri_mat = pmat[lt_poly]
        uv = np.empty(len(me.loops) * 2, np.float64)
        me.uv_layers.active.data.foreach_get("uv", uv)
        self.uv = uv.reshape(-1, 2)
        cn = np.empty(len(me.loops) * 3, np.float64)
        me.corner_normals.foreach_get("vector", cn)
        self.cn = cn.reshape(-1, 3)
        a, b, c = co[tris[:, 0]], co[tris[:, 1]], co[tris[:, 2]]
        fn = np.cross(b - a, c - a)
        self.fn = fn / np.maximum(np.linalg.norm(fn, axis=1), 1e-30)[:, None]
        self.bvh = BVHTree.FromPolygons([tuple(v) for v in co], [tuple(t) for t in tris])
        # per material: base colour image (H, W, 4) or constant, orm image or constant
        self.mats = []
        for m in me.materials:
            self.mats.append(material_sources(m))

    def query(self, P, N, reach):
        n = len(P)
        idx = np.empty(n, np.int64)
        loc = np.empty((n, 3))
        fb = rays = 0
        bvh = self.bvh
        fn = self.fn
        for i in range(n):
            p = Vector(P[i])
            hit = bvh.find_nearest(p)
            j = hit[2]
            l = hit[0]
            nv = N[i]
            if fn[j] @ nv < 0.0:
                fb += 1
                # wrong side of a wall: a short ray along the normal, either way, to a face
                # that agrees
                best = None
                for sgn in (1.0, -1.0):
                    d = Vector(nv * -sgn)
                    o = Vector(P[i] + nv * sgn * reach)
                    h = bvh.ray_cast(o, d, 2 * reach)
                    if h[0] is not None and fn[h[2]] @ nv > 0.0:
                        dd = (h[0] - p).length
                        if best is None or dd < best[0]:
                            best = (dd, h[0], h[2])
                if best is not None:
                    rays += 1
                    l, j = best[1], best[2]
            idx[i] = j
            loc[i] = l
        return idx, loc, fb, rays

    def bary(self, idx, loc):
        t = self.tris[idx]
        a, b, c = self.co[t[:, 0]], self.co[t[:, 1]], self.co[t[:, 2]]
        v0, v1, v2 = b - a, c - a, loc - a
        d00 = (v0 * v0).sum(1); d01 = (v0 * v1).sum(1); d11 = (v1 * v1).sum(1)
        d20 = (v2 * v0).sum(1); d21 = (v2 * v1).sum(1)
        den = d00 * d11 - d01 * d01
        den[np.abs(den) < 1e-30] = 1e-30
        v = (d11 * d20 - d01 * d21) / den
        w = (d00 * d21 - d01 * d20) / den
        bc = np.stack([1 - v - w, v, w], 1).clip(0, 1)
        return bc / bc.sum(1)[:, None]

    def sample(self, idx, loc):
        bc = self.bary(idx, loc)
        lp = self.lt_loops[idx]
        uv = (self.uv[lp] * bc[:, :, None]).sum(1)
        nr = (self.cn[lp] * bc[:, :, None]).sum(1)
        nr /= np.maximum(np.linalg.norm(nr, axis=1), 1e-12)[:, None]
        base = np.ones((len(idx), 3))
        orm = np.ones((len(idx), 3))
        for mi, (b_src, r_src, m_src) in enumerate(self.mats):
            sel = self.tri_mat[idx] == mi
            if not sel.any():
                continue
            base[sel] = sample_src(b_src, uv[sel])[:, :3]
            orm[sel, 1] = sample_src(r_src, uv[sel])
            orm[sel, 2] = sample_src(m_src, uv[sel])
        return base, orm, nr


def image_array(img):
    w, h = img.size
    px = np.empty(w * h * 4, np.float32)
    img.pixels.foreach_get(px)
    return px.reshape(h, w, 4)


def material_sources(mat):
    """(base, roughness, metallic) sources: ('img', array, channel or None) or ('const', value)."""
    base = ("const", np.array([0.8, 0.8, 0.8, 1.0]))
    rough = ("const", 0.5)
    metal = ("const", 0.0)
    if mat is None or not mat.use_nodes:
        return base, rough, metal
    p = next((n for n in mat.node_tree.nodes if n.type == "BSDF_PRINCIPLED"), None)
    if p is None:
        return base, rough, metal

    def src(name, chan):
        s = p.inputs[name]
        if not s.is_linked:
            v = s.default_value
            return ("const", np.array(v[:]) if hasattr(v, "__len__") else float(v))
        fs = s.links[0].from_socket
        node = fs.node
        if node.type == "TEX_IMAGE" and node.image:
            return ("img", image_array(node.image), None)
        if node.type == "SEPARATE_COLOR" and node.inputs[0].is_linked:
            up = node.inputs[0].links[0].from_node
            if up.type == "TEX_IMAGE" and up.image:
                ch = {"Red": 0, "Green": 1, "Blue": 2}[fs.name]
                return ("img", image_array(up.image), ch)
        log(f"material {mat.name}: {name} from {node.type} not followed, default used")
        return ("const", np.array([0.8, 0.8, 0.8, 1.0]) if chan is None else 0.5)
    return src("Base Color", None), src("Roughness", 1), src("Metallic", 2)


def bilinear(arr, uv):
    h, w = arr.shape[:2]
    x = uv[:, 0] * w - 0.5
    y = uv[:, 1] * h - 0.5
    x0 = np.floor(x).astype(np.int64); y0 = np.floor(y).astype(np.int64)
    fx = (x - x0)[:, None]; fy = (y - y0)[:, None]
    x0m, x1m = x0 % w, (x0 + 1) % w
    y0m, y1m = y0 % h, (y0 + 1) % h
    return ((arr[y0m, x0m] * (1 - fx) + arr[y0m, x1m] * fx) * (1 - fy)
            + (arr[y1m, x0m] * (1 - fx) + arr[y1m, x1m] * fx) * fy)


def sample_src(src, uv):
    if src[0] == "const":
        v = src[1]
        if np.ndim(v):
            return np.tile(np.asarray(v, float)[None, :4], (len(uv), 1))
        return np.full(len(uv), float(v))
    arr, ch = src[1], src[2]
    s = bilinear(arr, uv)
    return s if ch is None else s[:, ch]


def raster_uv(o, res):
    """Per texel (row 0 at v = 0): loop-triangle index (-1 for none) and barycentric weights."""
    me = o.data
    me.calc_loop_triangles()
    uv = np.empty(len(me.loops) * 2, np.float64)
    me.uv_layers.active.data.foreach_get("uv", uv)
    uv = uv.reshape(-1, 2) * res
    loops = np.empty(len(me.loop_triangles) * 3, np.int64)
    me.loop_triangles.foreach_get("loops", loops)
    loops = loops.reshape(-1, 3)
    tri_id = np.full((res, res), -1, np.int64)
    bary = np.zeros((res, res, 3))
    for t, (la, lb, lc) in enumerate(loops):
        a, b, c = uv[la], uv[lb], uv[lc]
        x0, y0 = np.floor(np.minimum(np.minimum(a, b), c)).astype(int).clip(0, res - 1)
        x1, y1 = np.ceil(np.maximum(np.maximum(a, b), c)).astype(int).clip(0, res - 1)
        d = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
        if abs(d) < 1e-12:
            continue
        xs, ys = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        w1 = ((xs - a[0]) * (c[1] - a[1]) - (ys - a[1]) * (c[0] - a[0])) / d
        w2 = ((b[0] - a[0]) * (ys - a[1]) - (b[1] - a[1]) * (xs - a[0])) / d
        w0 = 1 - w1 - w2
        e = -1e-6
        inside = (w0 >= e) & (w1 >= e) & (w2 >= e)
        sub_t = tri_id[y0:y1 + 1, x0:x1 + 1]
        sub_b = bary[y0:y1 + 1, x0:x1 + 1]
        sub_t[inside] = t
        sub_b[inside] = np.stack([w0[inside], w1[inside], w2[inside]], 1)
    return tri_id, bary, loops


def dilate(img, filled, iters):
    img = img.copy()
    filled = filled.copy()
    for _ in range(iters):
        acc = np.zeros_like(img)
        cnt = np.zeros(filled.shape)
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1)):
            sf = np.roll(np.roll(filled, dy, 0), dx, 1)
            si = np.roll(np.roll(img, dy, 0), dx, 1)
            acc += si * sf[..., None]
            cnt += sf
        new = (~filled) & (cnt > 0)
        if not new.any():
            break
        img[new] = acc[new] / cnt[new][:, None]
        filled |= new
    # whatever is still empty: mean colour, so mip levels do not pull in black
    if (~filled).any():
        img[~filled] = img[filled].mean(0) if filled.any() else 0.5
    return img


def transfer_bake(low, raw, res, diag, prefix, out_dir):
    """Bake base colour, ORM and tangent-space normal from the raw surface onto low's active
    UV map by nearest-surface transfer. Returns the three images and fault shares."""
    me = low.data
    tri_id, bary, loops = raster_uv(low, res)
    me.calc_tangents(uvmap=me.uv_layers.active.name)
    nl = len(me.loops)
    tan = np.empty(nl * 3); me.loops.foreach_get("tangent", tan); tan = tan.reshape(-1, 3)
    sgn = np.empty(nl); me.loops.foreach_get("bitangent_sign", sgn)
    cn = np.empty(nl * 3); me.corner_normals.foreach_get("vector", cn); cn = cn.reshape(-1, 3)
    vidx = np.empty(nl, np.int64); me.loops.foreach_get("vertex_index", vidx)
    co = np.empty(len(me.vertices) * 3); me.vertices.foreach_get("co", co); co = co.reshape(-1, 3)
    cov = tri_id >= 0
    ti = tri_id[cov]
    bw = bary[cov][:, :, None]
    lp = loops[ti]
    P = (co[vidx[lp]] * bw).sum(1)
    N = (cn[lp] * bw).sum(1)
    N /= np.maximum(np.linalg.norm(N, axis=1), 1e-12)[:, None]
    T = (tan[lp] * bw).sum(1)
    S = np.where(sgn[lp].sum(1) >= 0, 1.0, -1.0)
    T = T - N * (T * N).sum(1)[:, None]
    T /= np.maximum(np.linalg.norm(T, axis=1), 1e-12)[:, None]
    B = np.cross(N, T) * S[:, None]
    me.free_tangents()

    idx, loc, fb, rays = raw.query(P, N, 0.02 * diag)
    base, orm, nr = raw.sample(idx, loc)
    dist = np.linalg.norm(loc - P, axis=1)
    tn = np.stack([(nr * T).sum(1), (nr * B).sum(1), (nr * N).sum(1)], 1)
    tn[:, 2] = np.maximum(tn[:, 2], 0.05)
    tn /= np.linalg.norm(tn, axis=1)[:, None]

    imgs = {}
    for key, vals, non_color in (("basecolor", base, False), ("orm", orm, True), ("normal", tn * 0.5 + 0.5, True)):
        arr = np.zeros((res, res, 3))
        arr[cov] = vals
        arr = dilate(arr, cov, 16)
        img = bpy.data.images.new(f"{prefix}_{key}", res, res, alpha=False, float_buffer=False)
        if non_color:
            img.colorspace_settings.name = "Non-Color"
        rgba = np.concatenate([arr, np.ones((res, res, 1))], 2).astype(np.float32)
        img.pixels.foreach_set(rgba.ravel())
        img.filepath_raw = os.path.join(out_dir, f"{prefix}_{key}.png")
        img.file_format = "PNG"
        img.save()
        imgs[key] = img
    n = max(len(P), 1)
    stats = {
        "uv_used_share": round(float(cov.mean()), 3),
        "wrong_side_share": round(fb / n, 4),
        "wrong_side_fixed_by_ray_share": round(rays / n, 4),
        "transfer_distance_p99_m": round(float(np.percentile(dist, 99)), 5) if len(dist) else 0.0,
        "black_texel_share_in_islands": round(float((base.max(1) < 0.02).mean()), 4) if len(base) else 0.0,
    }
    return imgs, stats


def material_for(name, imgs):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    pr = nt.nodes["Principled BSDF"]
    nb = nt.nodes.new("ShaderNodeTexImage"); nb.image = imgs["basecolor"]
    nn = nt.nodes.new("ShaderNodeTexImage"); nn.image = imgs["normal"]
    no = nt.nodes.new("ShaderNodeTexImage"); no.image = imgs["orm"]
    nt.links.new(nb.outputs["Color"], pr.inputs["Base Color"])
    nmap = nt.nodes.new("ShaderNodeNormalMap")
    nt.links.new(nn.outputs["Color"], nmap.inputs["Color"])
    nt.links.new(nmap.outputs["Normal"], pr.inputs["Normal"])
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(no.outputs["Color"], sep.inputs["Color"])
    nt.links.new(sep.outputs[1], pr.inputs["Roughness"])
    nt.links.new(sep.outputs[2], pr.inputs["Metallic"])
    return mat


def smart_uv(o, tex):
    select_only([o])
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.0, area_weight=0.0,
                             correct_aspect=True, scale_to_bounds=False)
    bpy.ops.uv.pack_islands(udim_source="CLOSEST_UDIM", rotate=True, shape_method="CONCAVE",
                            margin_method="FRACTION", margin=6.0 / tex)
    bpy.ops.object.mode_set(mode="OBJECT")


def shade(o, angle):
    o.data.shade_smooth()
    o.data.set_sharp_from_angle(angle=math.radians(angle))


# ---------------------------------------------------------------- collision (unchanged)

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
        decimate_to(o, max(2 * max_verts - 4, 8))
        co, _t = mesh_arrays(o.data)
        bm = hull_bm(co)
        bm.to_mesh(o.data)
        bm.free()
    return o


def tex_bytes(tex):
    rgba_mip = tex * tex * 4 * 4 / 3
    bc1 = tex * tex * 0.5 * 4 / 3
    bc57 = tex * tex * 1.0 * 4 / 3
    return int(3 * rgba_mip), int(bc1 + bc57 + bc1)


# ---------------------------------------------------------------- main

def main():
    a = parse()
    t0 = time.time()
    times = {}
    info = prop_info(a.props, a.prop)
    cls = info["class"]
    pid = a.prop
    name = a.name or pid
    held = bool(info.get("held"))
    target = a.tris or (HELD_BUDGET if held else BUDGET[cls])
    tex = a.tex or TEX[cls]
    tex2 = max(256, tex // 4)
    os.makedirs(a.out, exist_ok=True)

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

    # orientation
    orient = "as generated (upright)"
    if ORIENT.get(pid) == "lying":
        co, tris = mesh_arrays(high.data)
        pts = samples_of(co, tris, 30000, with_verts=False)
        rot, roll = lying_rotation(pts)
        m = Matrix([list(rot[0]) + [0], list(rot[1]) + [0], list(rot[2]) + [0], [0, 0, 0, 1]])
        high.data.transform(m)
        orient = (f"lying: long principal axis along +X, head end (more surface) at +X, rolled {roll} deg "
                  f"about the long axis to the lowest centre above the support")
        log("orientation:", orient)

    co, tris = mesh_arrays(high.data)
    lo, hi = co.min(0), co.max(0)
    s = info["size_m"] / (hi - lo).max()
    high.data.transform(Matrix.Scale(s, 4))
    co = co * s
    lo, hi = co.min(0), co.max(0)
    base = np.array([(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, lo[2]])
    grip_rule = None
    if held:
        pts = samples_of(co, tris, 30000, with_verts=False)
        origin, grip_rule = grip_point(pts, GRIP.get(pid, "lower_third"))
    else:
        origin = base
    high.data.transform(Matrix.Translation(Vector(-origin)))
    high.data.update()
    dims = hi - lo
    diag = float(np.linalg.norm(dims))
    times["import_orient_scale"] = time.time() - t0
    log(f"raw tris {raw_tris}, scale {s:.4f}, dims {dims.round(3).tolist()}, grip {grip_rule}")

    # LOD0 geometry
    t = time.time()
    low = bare_copy(high, f"{name}_LOD0")
    times["remesh_start"] = 0.0
    # Voxel remesh first: the raw surface has non-manifold edges and loose shells, on which
    # collapse decimation stalls; the remeshed surface is manifold and decimates to any budget.
    rm = low.modifiers.new("remesh", "REMESH")
    rm.mode = "VOXEL"
    rm.voxel_size = float(dims.max()) / VOXEL_RES
    select_only([low])
    bpy.ops.object.modifier_apply(modifier=rm.name)
    remesh_tris = tri_count(low)
    cav, ncomp = remove_cavities(low)
    log(f"remesh {remesh_tris} tris, {ncomp} shells, {cav} cavity or debris shells removed -> {tri_count(low)}")
    decimate_to(low, max(PRE_DECIMATE, 4 * target))
    enclosed, far = thicken_inside(low, diag, float(dims.max()))
    times["openness"] = time.time() - t
    lod0_tris = decimate_to(low, target)
    sharp = SHARP_ROUND if pid in ROUND else SHARP_DEFAULT
    shade(low, sharp)
    # LOD2 geometry from the pre-decimated mesh with the thicker wall (own UVs and bake)
    lod2 = far
    lod2.name = f"{name}_LOD2"
    lod2.data.name = lod2.name
    lod2_tris = decimate_to(lod2, max(int(lod0_tris * LOD_RATIOS[1]), 12))
    shade(lod2, sharp)
    times["decimate"] = time.time() - t
    log(f"LOD0 tris {lod0_tris}, enclosed vertex share {enclosed:.3f}")

    t = time.time()
    smart_uv(low, tex)
    times["uv_lod0"] = time.time() - t
    smart_uv(lod2, tex2)
    times["uv"] = time.time() - t

    # bake
    t = time.time()
    raw = RawSurface(high)
    times["bvh"] = time.time() - t
    imgs, bake_stats = transfer_bake(low, raw, tex, diag, name, a.out)
    low.data.materials.append(material_for(f"{name}_mat", imgs))
    imgs2, bake2_stats = transfer_bake(lod2, raw, tex2, diag, f"{name}_lod2", a.out)
    lod2_own = bake2_stats["uv_used_share"] >= 0.05
    if lod2_own:
        lod2.data.materials.append(material_for(f"{name}_lod2_mat", imgs2))
    else:
        # A stalled mesh of thousands of tiny UV islands (the lantern) covers almost no texel of
        # a quarter-size map: LOD2 then reuses LOD0's UVs and textures, decimated with kept UVs.
        log(f"LOD2 own bake covers {bake2_stats['uv_used_share']} of its map: LOD2 shares LOD0's textures")
        bpy.data.objects.remove(lod2)
        lod2 = low.copy()
        lod2.data = low.data.copy()
        lod2.name = f"{name}_LOD2"
        bpy.context.scene.collection.objects.link(lod2)
        decimate_to(lod2, max(int(lod0_tris * LOD_RATIOS[1]), 12))
        tex2 = 0
    times["bake"] = time.time() - t
    log("bake", json.dumps(bake_stats))

    # LOD1: decimated from LOD0 with its UVs, LOD0's textures
    t = time.time()
    sc = bpy.context.scene
    lod1 = low.copy()
    lod1.data = low.data.copy()
    lod1.name = f"{name}_LOD1"
    sc.collection.objects.link(lod1)
    decimate_to(lod1, max(int(lod0_tris * LOD_RATIOS[0]), 12))
    lods = [low, lod1, lod2]
    times["lods"] = time.time() - t

    # collision
    t = time.time()
    pts = surface_samples(low, 20000)
    bm = bmesh.new()
    bm.from_mesh(low.data)
    mesh_vol = abs(bm.calc_volume())
    bm.free()
    parts = decompose(pts, mesh_vol, MAX_HULLS[cls])
    hulls = [hull_object(p, f"{name}_col{i}-convcolonly") for i, p in enumerate(parts)]
    hull_vol = sum(hull_volume(mesh_arrays(h.data)[0]) for h in hulls)
    times["collision"] = time.time() - t

    # export
    t = time.time()
    sc.collection.objects.unlink(high)
    glb = os.path.join(a.out, f"{name}.glb")
    select_only(lods + hulls)
    bpy.ops.export_scene.gltf(filepath=glb, export_format="GLB", use_selection=True,
                              export_tangents=True, export_yup=True, export_apply=True,
                              export_image_format="AUTO", export_materials="EXPORT")
    times["export"] = time.time() - t

    m0, c0 = tex_bytes(tex)
    m2, c2 = tex_bytes(tex2) if tex2 else (0, 0)
    rep = {
        "name": name,
        "prop": pid,
        "class": cls,
        "held": held,
        "input": a.inp,
        "glb": glb,
        "raw_triangles": raw_tris,
        "remesh_triangles": remesh_tris,
        "remesh_shells_removed": cav,
        "decimation_stalled": STALLED,
        "triangle_budget": target,
        "triangles": {"LOD0": tri_count(lods[0]), "LOD1": tri_count(lods[1]), "LOD2": tri_count(lods[2])},
        "dimensions_m": [round(float(v), 4) for v in dims],
        "orientation": orient,
        "origin": f"grip ({grip_rule})" if held else "base centre",
        "base_offset_m": [round(float(v), 4) for v in (base - origin)],  # from origin to base centre, Blender axes
        "sharp_edge_angle_deg": sharp,
        "enclosed_vertex_share": round(enclosed, 3),
        "textures": {"size": tex, "lod2_size": tex2,
                     "maps": ["basecolor (sRGB)", "normal (tangent, OpenGL)", "orm (R=1, G=roughness, B=metallic)"],
                     "note": "LOD0 and LOD1 share one set; LOD2 has its own quarter-size set"},
        "texture_memory_bytes": {
            "rgba8_mipmapped": m0 + m2,
            "vram_bc1_bc5_bc1": c0 + c2,
        },
        "bake": "nearest-surface transfer from the raw mesh",
        "bake_lod0": bake_stats,
        "bake_lod2": bake2_stats if tex2 else "none: shares LOD0's textures",
        "collision_shapes": len(hulls),
        "collision_hull_vertices": [len(h.data.vertices) for h in hulls],
        "collision_hull_over_mesh_volume": round(hull_vol / mesh_vol, 3) if mesh_vol > 0 else None,
        "seconds": {k: round(v, 2) for k, v in times.items()},
        "wall_seconds": round(time.time() - t0, 2),
    }
    json.dump(rep, open(os.path.join(a.out, f"{name}.json"), "w"), indent=1)
    log("DONE", json.dumps(rep["triangles"]), "wall", rep["wall_seconds"])


try:
    main()
except Exception as e:
    import traceback
    traceback.print_exc()
    print("[cleanup] FAILED:", e, flush=True)
    sys.exit(1)
