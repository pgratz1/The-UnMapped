# Assemble village houses from MedievalKit modules and export them as GLB.
# Part 2 of the asset generation test (docs/handoff-asset-generation-test.md).
#
# Run headless, never with auto-run scripts:
#   blender --background --disable-autoexec --factory-startup <kit>/MedievalKit.blend \
#     --python assemble_house.py -- <out_dir>
#
# Writes <out_dir>/house_a.glb (two storeys, 8 m x 6 m), <out_dir>/cottage.glb (one storey,
# 6 m x 6 m, the same script with other parameters), <out_dir>/example_townhouse.glb (the
# kit's own Example_Townhouse, for comparison) and <out_dir>/assembly.json (counts).
# Each placed module brings the kit's collision boxes for it, renamed "<...>-colonly" so
# that Godot's glTF importer turns them into static collision. Never saves the .blend.
#
# Kit conventions (measured with measure_kit.py): 2 m grid, 2.6 m storeys; a wall module
# spans local x 0..2 with its outer face at y = 0 facing -y and its thickness towards +y
# (timber 0.29 m, plaster and stone 0.4 m); a roof slope spans x 0..2 with the eave at
# y = 0 and the ridge 3 m in (+y), 3.575 m higher; gables are 6 m wide, so every roof
# spans 6 m.
import bpy, sys, json, math
from mathutils import Matrix, Vector

argv = sys.argv[sys.argv.index("--") + 1:]
OUT = argv[0]

STOREY = 2.6
RIDGE_DZ = 3.5753  # ridge module height above the eave line (from Example_Townhouse)
LIB = {o.name: o for o in bpy.data.collections["MedievalKit"].all_objects}
COLS = {}
for c in bpy.data.collections["Colliders"].all_objects:
    COLS.setdefault(c.get("source_module", c.name.split("_COL_")[0]), []).append(c)


class Build:
    def __init__(self, name):
        self.name = name
        self.coll = bpy.data.collections.new("BUILD_" + name)
        bpy.context.scene.collection.children.link(self.coll)
        self.objs, self.cols = [], []
        self.n = 0
        self.mods = {}

    def place(self, module, x, y, z, rot_deg=0.0):
        src = LIB[module]
        m = Matrix.Translation((x, y, z)) @ Matrix.Rotation(math.radians(rot_deg), 4, 'Z')
        self.add(src, m, module)

    # matrix_basis, not matrix_world: objects in collections excluded from the view layer
    # are never evaluated, so their matrix_world can be stale.

    def add(self, src, m, module):
        """src: a library object; m: its new world matrix."""
        self.n += 1
        self.mods[module] = self.mods.get(module, 0) + 1
        ob = src.copy()  # shares the mesh, copies the bevel/smooth modifiers
        ob.name = f"{self.name}_{self.n:03d}_{module}"
        ob.matrix_world = m
        ob.animation_data_clear() if ob.animation_data else None
        self.coll.objects.link(ob)
        self.objs.append(ob)
        inv = src.matrix_basis.inverted()
        for i, c in enumerate(COLS.get(module, [])):
            cc = c.copy()
            cc.name = f"{self.name}_{self.n:03d}_{module}_col{i}-colonly"
            cc.matrix_world = m @ inv @ c.matrix_basis
            self.coll.objects.link(cc)
            self.cols.append(cc)

    # one ring of four walls, `kinds` lists modules per side in placement order
    def ring(self, w, d, z, front, back, left, right, extra=None):
        """Footprint x 0..w, y 0..d. front: y=0 faces -y; back: y=d faces +y;
        left: x=0 faces -x; right: x=w faces +x. Each list runs in +x / +y order."""
        for i, mod in enumerate(front):
            if mod: self.place(mod, 2 * i, 0, z, 0)
        for i, mod in enumerate(back):          # rot 180: local x runs -x
            if mod: self.place(mod, 2 * i + 2, d, z, 180)
        for i, mod in enumerate(left):          # rot -90: local x runs -y
            if mod: self.place(mod, 0, 2 * i + 2, z, -90)
        for i, mod in enumerate(right):         # rot 90: local x runs +y
            if mod: self.place(mod, w, 2 * i, z, 90)

    def gable_roof(self, w, d, z, slope, ridge, gable_left, gable_right):
        """Ridge along x at y = d/2; d must be 6."""
        assert d == 6
        n = w // 2
        for i in range(n):
            self.place(slope, 2 * i, 0, z, 0)
            self.place(slope, 2 * i + 2, d, z, 180)
            self.place(ridge, 2 * i, d / 2, z + RIDGE_DZ, 0)
        self.place(gable_left, 0, d, z, -90)
        self.place(gable_right, w, 0, z, 90)
        for (x, dx) in ((0, -0.006), (w, 0.003)):
            self.place("Verge_Board", x + dx, 0, z, 0)
            self.place("Verge_Board", x + dx, d, z, 180)

    def floor(self, w, d, z, skip=()):
        for x in range(0, w, 2):
            for y in range(0, d, 2):
                if (x, y) not in skip:
                    self.place("Floor_2x2", x, y, z, 0)


def house_a():
    """Two storeys, 8 m x 6 m, timber frame on a stone plinth, door on the long side."""
    b = Build("house_a")
    W, D, z0 = 8, 6, 0.75
    # plinth: 1 m foundation strips, 0.75 m above the ground
    b.ring(W, D, z0, ["Foundation_2m_10"] * 4, ["Foundation_2m_10"] * 4,
           ["Foundation_2m_10"] * 3, ["Foundation_2m_10"] * 3)
    # ground storey
    b.ring(W, D, z0,
           ["FWall_Window", "FWall_Door", "FWall_2m", "FWall_Window"],
           ["FWall_2m", "FWall_Window", "FWall_2m", "FWall_2m"],
           ["FWall_2m", "FWall_Window", "FWall_2m"],
           ["FWall_2m", "FWall_2m", "FWall_2m"])
    b.place("Door_Rect", 2, 0, z0, 0)  # square leaf for the square timber opening
    for x in (0, 6):
        b.place("FShutter_Pair", x, 0, z0, 0)
    # jetty beam between the storeys, all round
    z1 = z0 + STOREY
    b.ring(W, D, z1, ["FJetty_2m"] * 4, ["FJetty_2m"] * 4, ["FJetty_2m"] * 3, ["FJetty_2m"] * 3)
    # upper storey
    b.ring(W, D, z1,
           ["FWall_Window", "FWall_2m", "FWall_Window", "FWall_Window"],
           ["FWall_Window", "FWall_2m", "FWall_Window", "FWall_2m"],
           ["FWall_2m", "FWall_Window", "FWall_2m"],
           ["FWall_2m", "FWall_Window", "FWall_2m"])
    for x in (0, 4, 6):
        b.place("FShutter_Pair_Red", x, 0, z1, 0)
    # floors: ground and upper; the upper leaves a 4 m x 2 m stairwell at the back right
    b.floor(W, D, z0)
    b.floor(W, D, z1, skip={(4, 4), (6, 4)})
    b.place("SStair_3m", 4.4, 4.5, z0, 0)
    # roof
    z2 = z0 + 2 * STOREY
    b.gable_roof(W, D, z2, "Roof_Slope_2m", "Roof_Ridge_2m", "FGable_6m_Window", "FGable_6m")
    b.place("Chimney_Saddle", 4.75, 2.75, z2 + RIDGE_DZ - 0.6, 0)
    # entrance steps up to the door sill at z0 (the steps' top is 0.75 m)
    b.place("EntrySteps", 2.35, 0, 0, 0)
    return b


def cottage():
    """One storey, 6 m x 6 m, stone walls, timber gables, the same functions."""
    b = Build("cottage")
    W, D, z0 = 6, 6, 0.0
    b.ring(W, D, z0,
           ["SWall_Window", "SWall_Door", "SWall_Window"],
           ["SWall_2m", "SWall_Window", "SWall_2m"],
           ["SWall_2m", "SWall_Slit", "SWall_2m"],
           ["SWall_2m", "SWall_Window", "SWall_2m"])
    for (x, y, r) in ((0, 0, 0), (W, 0, 90), (W, D, 180), (0, D, -90)):
        b.place("SCorner", x, y, z0, r)
    b.place("Door_Plank", 2, 0, z0, 0)
    b.floor(W, D, z0 + 0.001)
    z1 = z0 + STOREY
    b.gable_roof(W, D, z1, "Roof_Slope_2m_B", "Roof_Ridge_2m_B", "FGable_6m", "FGable_6m_Window")
    # stone chimney through the back slope, 0.6 m behind the ridge
    b.place("Chimney", 4.25, 3.35, z1 + 2.4 * RIDGE_DZ / 3 - 0.3, 0)
    b.place("Woodpile", 1.0, D + 0.45, 0, 0)
    b.place("Barrel", 4.8, -0.7, 0, 0)
    return b


def example():
    b = Build("example_townhouse")
    off = Matrix.Translation((-20.0, 50.0, 0.0))  # front-left corner to the origin
    for o in bpy.data.collections["Example_Townhouse"].all_objects:
        if o.type != 'MESH':
            continue
        mod = o.get("source_module") or o.name.split(".")[0]
        if mod.startswith("Ground_Paving") or mod.startswith("Decal"):
            # the paved yard and streak decals are scenery, not the house
            continue
        src_m = LIB[mod].matrix_basis if mod in LIB else Matrix.Identity(4)
        b.n += 1
        b.mods[mod] = b.mods.get(mod, 0) + 1
        ob = o.copy()
        ob.name = f"{b.name}_{b.n:03d}_{mod}"
        ob.parent = None
        ob.matrix_world = off @ o.matrix_basis
        b.coll.objects.link(ob)
        b.objs.append(ob)
        if mod in LIB:
            inv = src_m.inverted()
            for i, c in enumerate(COLS.get(mod, [])):
                cc = c.copy()
                cc.name = f"{b.name}_{b.n:03d}_{mod}_col{i}-colonly"
                cc.matrix_world = off @ o.matrix_basis @ inv @ c.matrix_basis
                b.coll.objects.link(cc)
                b.cols.append(cc)
    return b


def tris_of(objs, bevel=True):
    saved = []
    if not bevel:
        for o in objs:
            for m in o.modifiers:
                if m.type == 'BEVEL':
                    saved.append((m, m.show_viewport)); m.show_viewport = False
    bpy.context.view_layer.update()
    dg = bpy.context.evaluated_depsgraph_get()
    n = 0
    for o in objs:
        e = o.evaluated_get(dg)
        me = e.to_mesh()
        n += sum(len(p.vertices) - 2 for p in me.polygons)
        e.to_mesh_clear()
    for m, v in saved:
        m.show_viewport = v
    bpy.context.view_layer.update()
    return n


def export(b):
    bpy.ops.object.select_all(action='DESELECT')
    for o in b.objs + b.cols:
        o.select_set(True)
    path = f"{OUT}/{b.name}.glb"
    bpy.ops.export_scene.gltf(filepath=path, export_format='GLB', use_selection=True,
                              export_apply=True, export_yup=True, export_extras=False,
                              export_cameras=False, export_lights=False, export_animations=False,
                              export_image_format='AUTO')
    mats = set()
    slots = 0
    for o in b.objs:
        for s in o.material_slots:
            if s.material:
                mats.add(s.material.name)
                slots += 1
    imgs = set()
    for mn in mats:
        m = bpy.data.materials[mn]
        if m.node_tree:
            for n in m.node_tree.nodes:
                if n.type == 'TEX_IMAGE' and n.image:
                    imgs.add(n.image.name)
    mods = b.mods
    return {"glb": path, "objects": len(b.objs), "colliders": len(b.cols),
            "tris": tris_of(b.objs), "tris_no_bevel": tris_of(b.objs, bevel=False),
            "collider_tris": tris_of(b.cols, bevel=False),
            "material_slots": slots, "materials": sorted(mats), "images": sorted(imgs),
            "modules": dict(sorted(mods.items()))}


def glass_for_godot():
    """The kit's glass relies on transmission (KHR_materials_transmission), which Godot's
    importer ignores, so panes import as opaque white. Export it alpha-blended instead
    (in memory only; the .blend is never saved)."""
    m = bpy.data.materials.get("R5_Handmade_Glass")
    if not m or not m.node_tree:
        return
    for n in m.node_tree.nodes:
        if n.type == 'BSDF_PRINCIPLED':
            n.inputs["Alpha"].default_value = 0.3
            n.inputs["Transmission Weight"].default_value = 0.0
    m.surface_render_method = 'BLENDED'


glass_for_godot()
result = {}
for fn in (house_a, cottage, example):
    b = fn()
    result[b.name] = export(b)
    print("EXPORTED", b.name, result[b.name]["tris"], result[b.name]["objects"])
with open(f"{OUT}/assembly.json", "w") as f:
    json.dump(result, f, indent=1)
print("ASSEMBLE_DONE")
