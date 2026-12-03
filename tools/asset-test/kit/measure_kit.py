# Measure MedievalKit modules headless: exported (modifier-applied) triangles per module
# against docs/ASSET_INDEX.csv, the state of the geometry-node modifiers after the
# 5.2 -> 4.5 downgrade, and per-material bounds of the opening modules (door and
# window sizes). Read only; never saves.
# Run: blender --background --disable-autoexec --factory-startup <kit>/MedievalKit.blend \
#        --python measure_kit.py -- <out.json> <ASSET_INDEX.csv>
import bpy, sys, json, csv

argv = sys.argv[sys.argv.index("--") + 1:]
out_path, index_csv = argv[0], argv[1]

index = {}
with open(index_csv, newline="") as f:
    for row in csv.DictReader(f):
        index[row["asset_id"]] = int(row["exported_triangles_including_colliders"])

scene = bpy.context.scene
probe = bpy.data.collections.new("Probe")
scene.collection.children.link(probe)
# make sure the probe collection is not excluded
kit = [o for o in bpy.data.collections["MedievalKit"].all_objects if o.type == 'MESH']
cols = [o for o in bpy.data.collections["Colliders"].all_objects if o.type == 'MESH']
for o in kit + cols:
    probe.objects.link(o)
bpy.context.view_layer.update()
dg = bpy.context.evaluated_depsgraph_get()


def tri_count(ob, evaluated=True):
    if evaluated:
        e = ob.evaluated_get(dg)
        me = e.to_mesh()
        n = sum(len(p.vertices) - 2 for p in me.polygons)
        e.to_mesh_clear()
        return n
    return sum(len(p.vertices) - 2 for p in ob.data.polygons)


def col_module(name):
    return name.split("_COL_")[0]


res = {"modules": {}, "nodes_mods": [], "openings": {}}
col_by_mod = {}
for c in cols:
    col_by_mod.setdefault(c.get("source_module", col_module(c.name)), []).append(c)

for o in sorted(kit, key=lambda o: o.name):
    raw = tri_count(o, False)
    ev = tri_count(o, True)
    cl = sum(tri_count(c, False) for c in col_by_mod.get(o.name, []))
    # without bevel: disable bevel modifiers temporarily
    saved = [(m, m.show_viewport) for m in o.modifiers if m.type == 'BEVEL']
    for m, _ in saved:
        m.show_viewport = False
    bpy.context.view_layer.update()
    dg = bpy.context.evaluated_depsgraph_get()
    nob = tri_count(o, True)
    for m, v in saved:
        m.show_viewport = v
    bpy.context.view_layer.update()
    dg = bpy.context.evaluated_depsgraph_get()
    res["modules"][o.name] = {"raw": raw, "eval": ev, "no_bevel": nob, "colliders": cl,
                              "n_colliders": len(col_by_mod.get(o.name, [])),
                              "index": index.get(o.name), "match": index.get(o.name) == ev + cl}

for o in bpy.data.objects:
    for m in o.modifiers:
        if m.type == 'NODES':
            ng = m.node_group
            res["nodes_mods"].append((o.name, m.name, ng.name if ng else None,
                                      ng.library.filepath if ng and ng.library else None,
                                      bool(ng and ng.is_missing)))
res["node_groups"] = [(g.name, g.library.filepath if g.library else None, g.is_missing, g.users)
                      for g in bpy.data.node_groups]
res["libraries"] = [(l.name, l.filepath) for l in bpy.data.libraries]

openings = ["PWall_Door", "FWall_Door", "SWall_Door", "Door_Plank", "Door_Rect", "EntrySteps",
            "EntrySteps_Side", "PWall_Window", "FWall_Window", "SStair_3m", "Floor_2x2", "FJetty_2m",
            "Gallery_2m", "StairAlley_2m", "Chimney_Saddle", "FGable_6m", "Roof_Slope_2m", "Roof_Ridge_2m"]
for name in openings:
    o = bpy.data.objects.get(name)
    if not o:
        continue
    e = o.evaluated_get(dg)
    me = e.to_mesh()
    per = {}
    for p in me.polygons:
        mat = o.material_slots[p.material_index].material.name if p.material_index < len(o.material_slots) and o.material_slots[p.material_index].material else "?"
        b = per.setdefault(mat, [[1e9] * 3, [-1e9] * 3, 0])
        for vi in p.vertices:
            co = me.vertices[vi].co
            for i in range(3):
                b[0][i] = min(b[0][i], co[i]); b[1][i] = max(b[1][i], co[i])
        b[2] += 1
    # count faces whose normal points +y (inward for wall modules) to see if there is an inner face
    inward = sum(1 for p in me.polygons if p.normal.y > 0.7)
    outward = sum(1 for p in me.polygons if p.normal.y < -0.7)
    res["openings"][name] = {"per_material": {k: [[round(x, 3) for x in v[0]], [round(x, 3) for x in v[1]], v[2]]
                                              for k, v in per.items()},
                             "faces_+y": inward, "faces_-y": outward}
    e.to_mesh_clear()

with open(out_path, "w") as f:
    json.dump(res, f, indent=1)
print("MEASURE_DONE")
