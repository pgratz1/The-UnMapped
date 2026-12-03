# Inspect MedievalKit.blend headless and write a JSON summary.
# Run: blender --background --disable-autoexec --factory-startup <kit>/MedievalKit.blend \
#        --python inspect_kit.py -- <out.json> [<Townhouse_LODs.blend>]
# Reads only; never saves the .blend. Part 2 of the asset generation test.
import bpy, sys, json, collections
from mathutils import Vector

argv = sys.argv[sys.argv.index("--") + 1:]
out_path = argv[0]
lods_path = argv[1] if len(argv) > 1 else None

dg = bpy.context.evaluated_depsgraph_get()


def tris(ob):
    if ob.type != 'MESH':
        return 0
    me = ob.data
    return sum(len(p.vertices) - 2 for p in me.polygons)


def eval_tris(ob):
    if ob.type != 'MESH':
        return 0
    e = ob.evaluated_get(dg)
    me = e.to_mesh()
    n = sum(len(p.vertices) - 2 for p in me.polygons)
    e.to_mesh_clear()
    return n


def bbox_local(ob):
    if ob.type != 'MESH' or not ob.data.vertices:
        return None
    xs = [v.co for v in ob.data.vertices]
    mn = [min(v[i] for v in xs) for i in range(3)]
    mx = [max(v[i] for v in xs) for i in range(3)]
    return [round(x, 4) for x in mn], [round(x, 4) for x in mx]


def custom_props(idb):
    d = {}
    for k in idb.keys():
        try:
            v = idb[k]
            if isinstance(v, (int, float, str, bool)):
                d[k] = v
        except Exception:
            pass
    return d


def obj_info(ob, with_tris=True):
    d = {
        "name": ob.name, "type": ob.type,
        "data": ob.data.name if ob.data else None,
        "parent": ob.parent.name if ob.parent else None,
        "loc": [round(x, 4) for x in ob.location],
        "rot": [round(x, 4) for x in ob.rotation_euler],
        "scale": [round(x, 4) for x in ob.scale],
        "mats": [s.material.name if s.material else None for s in ob.material_slots],
        "mods": [(m.type, m.name) for m in ob.modifiers],
        "props": custom_props(ob),
        "instance": ob.instance_collection.name if ob.instance_type == 'COLLECTION' and ob.instance_collection else None,
        "bbox": bbox_local(ob),
    }
    if with_tris:
        d["tris"] = tris(ob)
        d["eval_tris"] = eval_tris(ob) if ob.modifiers else d["tris"]
    return d


res = {"blender": bpy.app.version_string, "file_version": list(bpy.data.version)}
res["counts"] = {k: len(getattr(bpy.data, k)) for k in
                 ["objects", "meshes", "materials", "images", "collections", "node_groups", "actions", "textures"]}

# collections tree
def walk(c, depth=0, acc=None):
    acc = acc if acc is not None else []
    acc.append({"name": c.name, "depth": depth, "n_obj": len(c.objects), "hide_render": c.hide_render})
    for ch in c.children:
        walk(ch, depth + 1, acc)
    return acc
res["collections"] = walk(bpy.context.scene.collection)

coll = bpy.data.collections
res["kit"] = [obj_info(o) for o in coll["MedievalKit"].all_objects] if "MedievalKit" in coll else []
res["colliders"] = [obj_info(o) for o in coll["Colliders"].all_objects] if "Colliders" in coll else []
for ex in ["Example_Townhouse", "Example_Terrace"]:
    if ex in coll:
        res[ex] = [obj_info(o) for o in coll[ex].all_objects]

# version-gap checks
undefined = []
node_types = collections.Counter()
for m in bpy.data.materials:
    if m.node_tree:
        for n in m.node_tree.nodes:
            node_types[n.bl_idname] += 1
            if n.bl_idname == 'NodeUndefined' or n.type == 'CUSTOM' and 'Undefined' in n.bl_idname:
                undefined.append(("material", m.name, n.name))
for g in bpy.data.node_groups:
    for n in g.nodes:
        node_types[n.bl_idname] += 1
        if n.bl_idname == 'NodeUndefined':
            undefined.append(("group", g.name, n.name))
res["undefined_nodes"] = undefined
res["node_types"] = dict(node_types)
mod_types = collections.Counter(m.type for o in bpy.data.objects for m in o.modifiers)
res["modifier_types"] = dict(mod_types)
res["long_names"] = [i.name for i in list(bpy.data.objects) + list(bpy.data.meshes) + list(bpy.data.materials)
                     + list(bpy.data.images) if len(i.name.encode()) >= 60]
res["empty_meshes"] = [m.name for m in bpy.data.meshes if len(m.vertices) == 0]

# materials: textures by socket
mats = {}
for m in bpy.data.materials:
    info = {"users": m.users, "blend": getattr(m, "surface_render_method", None), "images": []}
    if m.node_tree:
        for n in m.node_tree.nodes:
            if n.type == 'TEX_IMAGE' and n.image:
                tgt = [(l.to_node.bl_idname, l.to_socket.name) for l in n.outputs[0].links] if n.outputs else []
                info["images"].append({"img": n.image.name, "to": tgt, "cs": n.image.colorspace_settings.name})
            if n.type == 'NORMAL_MAP':
                info.setdefault("normal_space", []).append(n.space)
    mats[m.name] = info
res["materials"] = mats
res["images"] = [{"name": i.name, "size": list(i.size), "packed": bool(i.packed_file),
                  "bytes": i.packed_file.size if i.packed_file else 0, "cs": i.colorspace_settings.name,
                  "users": i.users, "file": i.filepath} for i in bpy.data.images]

# custom props on scene / text blocks (provenance)
res["texts"] = [(t.name, t.as_string()[:400]) for t in bpy.data.texts]
res["scene_props"] = custom_props(bpy.context.scene)

if lods_path:
    bpy.ops.wm.open_mainfile(filepath=lods_path, load_ui=False)
    dg = bpy.context.evaluated_depsgraph_get()
    res["lods"] = [{"name": o.name, "tris": tris(o), "eval_tris": eval_tris(o), "mats": len(o.material_slots),
                    "props": custom_props(o), "colls": [c.name for c in o.users_collection]}
                   for o in bpy.data.objects if o.type == 'MESH']
    res["lods_images"] = [{"name": i.name, "size": list(i.size)} for i in bpy.data.images]

with open(out_path, "w") as f:
    json.dump(res, f, indent=1)
print("INSPECT_DONE", out_path)
