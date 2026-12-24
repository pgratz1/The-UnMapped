"""Measure how far LOD 1 of each prepared tree, dead tree, stump or snag lies from its LOD 0
(spec V3D-16 part 8: a crossfade between the two must show no movement of the trunk or main limbs).

Run by hand, never by the build, in Blender's background mode (for mathutils' BVH tree; nothing of
Blender's scene is used):

  BLENDER_USER_RESOURCES=$TOOLS/blender-user $TOOLS/blender-4.5.16/blender -b --factory-startup \
      -noaudio --python-exit-code 1 --python measure_lod_shift.py -- <out.tsv> <model root> [<model root 2> ...]

A model root holds <asset>/<asset>.glb as the vegetation art folder does; with several roots a later
root's file replaces an earlier one's (an override folder after the fetched art). Every glb with nodes
lod0 and lod1 and a wood material (any material but "leaf" and "impostor") is measured; lengths are
metres of the model (y up), before the instance scale:

  axis0, axis13   horizontal distance between the trunk centres of LOD 0 and LOD 1 in the slice at
                  0.1 m and at breast height (1.3 m, or 30 % of the height of a model under 4.3 m);
                  the trunk is the slice's loop with the longest perimeter in LOD 0, and in LOD 1 the
                  loop nearest to it
  dbh0, dbh1      trunk width at breast height (perimeter / pi) of each LOD
  v95, vmax       distance from LOD 1's wood vertices to LOD 0's wood surface (95th percentile, max):
                  LOD 1 wood where LOD 0 has none
  m95, mmax       distance from LOD 0's main wood to LOD 1's wood surface: main wood is every LOD 0
                  wood triangle whose limb is at least max(4 cm, dbh0 / 4) thick (thickness by a ray
                  through the limb); limbs LOD 1 lost or moved
  mlost           share of that main wood (by area) farther from LOD 1 than half its own thickness
  score           max(axis0, axis13, v95, m95) / dbh0, the sort key (worst first)

Inputs are only parsed. Writes <out.tsv> alone.
"""
import json, math, os, struct, sys
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

sys.dont_write_bytecode = True
argv = sys.argv[sys.argv.index("--") + 1:]
OUT, ROOTS = argv[0], argv[1:]

CT = {5120: "i1", 5121: "u1", 5122: "<i2", 5123: "<u2", 5125: "<u4", 5126: "<f4"}
NC = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}


def load(path):
    d = open(path, "rb").read()
    assert d[:4] == b"glTF", path
    n = struct.unpack("<I", d[12:16])[0]
    j = json.loads(d[20:20 + n])
    binary = d[20 + n + 8:]

    def acc(i):
        a = j["accessors"][i]
        bv = j["bufferViews"][a["bufferView"]]
        off = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
        k = NC[a["type"]]
        assert "byteStride" not in bv or bv["byteStride"] == np.dtype(CT[a["componentType"]]).itemsize * k
        return np.frombuffer(binary, CT[a["componentType"]], a["count"] * k, off).reshape(-1, k)

    out = {}
    for node in j["nodes"]:
        if node.get("name") not in ("lod0", "lod1") or "mesh" not in node:
            continue
        assert not any(k in node for k in ("translation", "rotation", "scale", "matrix")), path + ": node transform"
        vs, fs, base = [], [], 0
        for p in j["meshes"][node["mesh"]]["primitives"]:
            if j["materials"][p["material"]]["name"] in ("leaf", "impostor"):
                continue
            v = acc(p["attributes"]["POSITION"]).astype(np.float64)
            f = acc(p["indices"]).astype(np.int64).reshape(-1, 3)
            vs.append(v)
            fs.append(f + base)
            base += len(v)
        if vs:
            out[node["name"]] = (np.concatenate(vs), np.concatenate(fs))
    return out


def slice_loops(v, f, h):
    """Loops of the wood's cross-section at height h: [(perimeter, centre xz)]."""
    y = v[:, 1][f] - h
    segs = []
    for t in np.nonzero((y.min(axis=1) < 0) & (y.max(axis=1) >= 0))[0]:
        pts = []
        for a, b in ((0, 1), (1, 2), (2, 0)):
            ya, yb = y[t, a], y[t, b]
            if (ya < 0) != (yb < 0):
                s = ya / (ya - yb)
                pts.append(v[f[t, a]] + s * (v[f[t, b]] - v[f[t, a]]))
        if len(pts) == 2:
            segs.append((pts[0][[0, 2]], pts[1][[0, 2]]))
    if not segs:
        return []
    ids, parent = {}, []

    def key(p):
        k = (round(p[0] * 2000), round(p[1] * 2000))
        if k not in ids:
            ids[k] = len(parent)
            parent.append(len(parent))
        return ids[k]

    def find(a):
        while parent[a] != a:
            parent[a] = parent[parent[a]]
            a = parent[a]
        return a

    ends = []
    for a, b in segs:
        ka, kb = key(a), key(b)
        ends.append(ka)
        parent[find(ka)] = find(kb)
    loops = {}
    for (a, b), ka in zip(segs, ends):
        length = float(np.linalg.norm(b - a))
        e = loops.setdefault(find(ka), [0.0, np.zeros(2)])
        e[0] += length
        e[1] += length * (a + b) / 2
    return [(p, c / p) for p, c in loops.values() if p > 0]


def bvh(v, f):
    return BVHTree.FromPolygons([Vector(p) for p in v], [tuple(int(i) for i in t) for t in f])


def measure(path):
    m = load(path)
    if "lod0" not in m or "lod1" not in m:
        return None
    (v0, f0), (v1, f1) = m["lod0"], m["lod1"]
    H = float(v0[:, 1].max())
    hb = 1.3 if H >= 4.3 else 0.3 * H
    r = {"H": H, "t0": len(f0), "t1": len(f1), "same": v0.shape == v1.shape and bool(np.array_equal(v0, v1))}
    for tag, h in (("0", 0.1), ("13", hb)):
        l0, l1 = slice_loops(v0, f0, h), slice_loops(v1, f1, h)
        if not l0 or not l1:
            r["axis" + tag] = float("nan")
            if tag == "13":
                r["dbh0"] = r["dbh1"] = float("nan")
            continue
        p0, c0 = max(l0, key=lambda e: e[0])
        p1, c1 = min(l1, key=lambda e: float(np.linalg.norm(e[1] - c0)) - 0.25 * e[0])
        r["axis" + tag] = float(np.linalg.norm(c1 - c0))
        if tag == "13":
            r["dbh0"], r["dbh1"] = p0 / math.pi, p1 / math.pi
    b0, b1 = bvh(v0, f0), bvh(v1, f1)
    d = np.array([b0.find_nearest(Vector(p))[3] for p in v1])
    r["v95"], r["vmax"] = float(np.percentile(d, 95)), float(d.max())
    tri = v0[f0]
    cen = tri.mean(axis=1)
    nrm = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    area = np.linalg.norm(nrm, axis=1) / 2
    dbh = r.get("dbh0", float("nan"))
    thick_min = max(0.04, dbh / 4) if dbh == dbh else 0.04
    dist, wts, lost = [], [], 0.0
    for c, n, a in zip(cen, nrm, area):
        if a <= 0:
            continue
        n = Vector(n).normalized()
        best = None
        for sgn in (-1.0, 1.0):  # the winding is not relied on: the nearer opposite wall on either side
            hit = b0.ray_cast(Vector(c) + n * (sgn * 1e-4), n * sgn, 3.0)
            if hit[0] is not None and (best is None or hit[3] < best):
                best = hit[3]
        if best is None or best < thick_min:
            continue
        dd = b1.find_nearest(Vector(c))[3]
        dist.append(dd)
        wts.append(a)
        if dd > best / 2:
            lost += a
    if dist:
        dist, wts = np.array(dist), np.array(wts)
        order = np.argsort(dist)
        cw = np.cumsum(wts[order]) / wts.sum()
        r["m95"] = float(dist[order][min(len(dist) - 1, int(np.searchsorted(cw, 0.95)))])
        r["mmax"] = float(dist.max())
        r["mlost"] = float(lost / wts.sum())
    else:
        r["m95"] = r["mmax"] = r["mlost"] = float("nan")
    vals = [x for x in (r["axis0"], r["axis13"], r["v95"], r["m95"]) if x == x]
    r["score"] = max(vals) / dbh if vals and dbh == dbh and dbh > 0 else float("nan")
    return r


files = {}
for root in ROOTS:
    for name in sorted(os.listdir(root)):
        p = os.path.join(root, name, name + ".glb")
        if os.path.isfile(p):
            files[name] = p
rows = []
for name in sorted(files):
    r = measure(files[name])
    if r is not None:
        rows.append((name, r))
        print("MEASURED", name, flush=True)
rows.sort(key=lambda e: -(e[1]["score"] if e[1]["score"] == e[1]["score"] else -1))
cols = ["score", "axis0", "axis13", "dbh0", "dbh1", "v95", "vmax", "m95", "mmax", "mlost", "H", "t0", "t1", "same"]
with open(OUT, "w") as fh:
    fh.write("name\t" + "\t".join(cols) + "\n")
    for name, r in rows:
        fh.write(name + "\t" + "\t".join(("%.3f" % r[c]) if isinstance(r[c], float) else str(int(r[c])) for c in cols) + "\n")
print("MEASURE-DONE", len(rows), OUT)
