#!/usr/bin/env python3
"""Write the throwaway Godot 4 project that shows cleaned props (scenes and resources only, no
scripts), beside Poly Haven scanned props for reference.

  python3 -I godot_views.py <clean_dir> <project_dir> [<polyhaven_dir>]

<clean_dir> holds one directory per prop with <prop>.glb and <prop>.json from cleanup.py.
Scenes written (res:// of <project_dir>):
  props/<prop>.tscn    the prop as a game would use it: the GLB with visibility ranges on
                       <prop>_LOD0/1/2 (Godot does not map named LOD meshes to its own mesh LOD)
  view_<prop>_1m.tscn  prop beside its reference at about one metre (small props on a table)
  view_<prop>_05m.tscn held props only: the prop alone at 0.5 m, arm's length
  view_<prop>_lods.tscn LOD0, LOD1, LOD2 side by side
  held_objects.tscn    a table with slots for the ten held props at reach (placeholders for
                       props not yet cleaned), for a later headset check; held_objects_view.tscn
                       adds a camera at standing eye height
The light copies the 3D preview (see kit/make_godot.py for the values and their source).
Blender (x, y, z) is Godot (x, z, -y).
"""
import json, math, os, shutil, sys

clean, proj = sys.argv[1], sys.argv[2]
ph = sys.argv[3] if len(sys.argv) > 3 else os.path.join(
    os.environ.get("AT_TOOLS", os.path.expanduser("~/.cache/the-unmapped/tools/asset-test")), "polyhaven")
os.makedirs(os.path.join(proj, "props"), exist_ok=True)
os.makedirs(os.path.join(proj, "refs"), exist_ok=True)

HELD = ["wooden_tankard", "clay_jug", "wooden_bowl", "pewter_plate", "candlestick",
        "glass_bottle", "iron_key", "bound_book", "smith_hammer", "tongs"]
# Reference beside each prop; default by class.
REF_FOR = {
    "barrel": "wine_barrel_01", "quench_trough": "wine_barrel_01", "grain_sack": "wine_barrel_01",
    "wooden_tankard": "jug_01", "clay_jug": "jug_01", "glass_bottle": "jug_01", "candlestick": "jug_01",
    "oil_lantern": "jug_01",
    "wooden_bowl": "wooden_bowl_02", "pewter_plate": "wooden_bowl_02", "iron_key": "wooden_bowl_02",
    "bound_book": "wooden_bowl_02", "smith_hammer": "wooden_bowl_02", "tongs": "wooden_bowl_02",
    "scales": "wooden_bowl_02",
}
REF_DEFAULT = {"small": "jug_01", "furniture": "wooden_crate_01", "large": "wooden_crate_01"}
TABLE_TOP = 0.76
SMALL_FOV = 30.0  # vertical FOV of the "1 m" view for class small: true 1 m distance, narrower lens
VARIANT_TAGS = ("_1024", "_t3500")  # comparison outputs of cleanup_all.py: 1 m and 0.5 m views only
labels = {}
try:
    labels = json.load(open(os.path.join(clean, "labels.json")))
except (OSError, ValueError):
    pass
# Godot's own LOD generation off: the GLB carries explicit LOD0/1/2 nodes with visibility ranges
IMPORT_CFG = """[remap]

importer="scene"
importer_version=1
type="PackedScene"

[params]

meshes/generate_lods=false
"""
YAW = 120.0  # degrees about Godot Y for every prop (a three-quarter view; puts a +Y handle front left)


def norm(v):
    l = math.sqrt(sum(c * c for c in v))
    return [c / l for c in v]


def cross(a, b):
    return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]


def fmt(vals):
    return "Transform3D(" + ", ".join(f"{v:.6f}" for v in vals) + ")"


def look(direction, origin):
    z = norm([-c for c in direction])
    x = norm(cross([0, 1, 0], z))
    y = cross(z, x)
    return fmt([x[0], y[0], z[0], x[1], y[1], z[1], x[2], y[2], z[2], *origin])


def yaw_tf(deg, origin):
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    return fmt([c, 0, s, 0, 1, 0, -s, 0, c, *origin])


def yaw_vec(deg, v):
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    return [c * v[0] + s * v[2], v[1], -s * v[0] + c * v[2]]


def b2g(v):
    return [v[0], v[2], -v[1]]


open(os.path.join(proj, "project.godot"), "w").write("""config_version=5

[application]
config/name="asset-test-clean-props"

[display]
window/size/viewport_width=1600
window/size/viewport_height=900

[rendering]
anti_aliasing/quality/msaa_3d=2
""")

az, el = math.radians(210.0), math.radians(39.0)
sun_dir = [-math.cos(el) * math.sin(az), -math.sin(el), math.cos(el) * math.cos(az)]
open(os.path.join(proj, "stage.tscn"), "w").write(f"""[gd_scene format=3]

[sub_resource type="ProceduralSkyMaterial" id="sky_mat"]

[sub_resource type="Sky" id="sky"]
sky_material = SubResource("sky_mat")

[sub_resource type="Environment" id="env"]
background_mode = 2
sky = SubResource("sky")
ambient_light_source = 3
ambient_light_color = Color(0.7, 0.74, 0.82, 1)
ambient_light_sky_contribution = 0.4
ambient_light_energy = 0.8
tonemap_mode = 0
ssao_enabled = true
ssao_radius = 3.0
ssao_intensity = 1.5
ssao_power = 1.5
ssao_detail = 0.5
ssao_horizon = 0.06
ssao_sharpness = 0.98
ssao_light_affect = 0.0
adjustment_enabled = true
adjustment_brightness = 0.98
adjustment_contrast = 1.04
adjustment_saturation = 0.62

[sub_resource type="StandardMaterial3D" id="ground_mat"]
albedo_color = Color(0.42, 0.42, 0.42, 1)
roughness = 1.0

[sub_resource type="PlaneMesh" id="ground"]
material = SubResource("ground_mat")
size = Vector2(40, 40)

[node name="Stage" type="Node3D"]

[node name="WorldEnvironment" type="WorldEnvironment" parent="."]
environment = SubResource("env")

[node name="Sun" type="DirectionalLight3D" parent="."]
transform = {look(sun_dir, (0, 0, 0))}
light_energy = 0.83
shadow_enabled = true
shadow_normal_bias = 2.0
shadow_opacity = 0.7
directional_shadow_max_distance = 20.0

[node name="Ground" type="MeshInstance3D" parent="."]
mesh = SubResource("ground")
""")

TABLE_RES = f"""[sub_resource type="StandardMaterial3D" id="table_mat"]
albedo_color = Color(0.5, 0.5, 0.5, 1)
roughness = 0.9

[sub_resource type="BoxMesh" id="table"]
material = SubResource("table_mat")
size = Vector3(1.7, {TABLE_TOP}, 0.8)
"""
TABLE_NODE = f"""[node name="Table" type="MeshInstance3D" parent="."]
transform = Transform3D(1, 0, 0, 0, 1, 0, 0, 0, 1, 0, {TABLE_TOP / 2}, 0)
mesh = SubResource("table")
"""

# references
ref_dims = {}
for rid in sorted(set(REF_FOR.values()) | set(REF_DEFAULT.values())):
    src = os.path.join(ph, rid)
    if not os.path.isdir(src):
        print("missing reference", rid)
        continue
    dst = os.path.join(proj, "refs", rid)
    if not os.path.isdir(dst):
        shutil.copytree(src, dst)
    g = json.load(open(os.path.join(src, rid + ".gltf")))
    lo = [min(g["accessors"][p["attributes"]["POSITION"]]["min"][i] for m in g["meshes"] for p in m["primitives"]) for i in range(3)]
    hi = [max(g["accessors"][p["attributes"]["POSITION"]]["max"][i] for m in g["meshes"] for p in m["primitives"]) for i in range(3)]
    ref_dims[rid] = [hi[i] - lo[i] for i in range(3)]

props = {}
for pid in sorted(os.listdir(clean)):
    j = os.path.join(clean, pid, pid + ".json")
    g = os.path.join(clean, pid, pid + ".glb")
    if os.path.exists(j) and os.path.exists(g):
        props[pid] = json.load(open(j))
        dst = os.path.join(proj, "props", pid + ".glb")
        if not os.path.exists(dst) or os.path.getmtime(dst) < os.path.getmtime(g):
            shutil.copy2(g, dst)
        imp = dst + ".import"
        if not os.path.exists(imp) or "generate_lods=false" not in open(imp).read():
            open(imp, "w").write(IMPORT_CFG)

scenes = []
framing = {}
for pid, info in props.items():
    base_id = info.get("prop", pid)
    variant = any(t in pid for t in VARIANT_TAGS)
    size = max(info["dimensions_m"])
    s1 = 40.0 * size
    s2 = 3 * s1
    open(os.path.join(proj, "props", pid + ".tscn"), "w").write(f"""[gd_scene format=3]

[ext_resource type="PackedScene" path="res://props/{pid}.glb" id="1_glb"]

[node name="{pid}" instance=ExtResource("1_glb")]

[node name="{pid}_LOD0" parent="."]
visibility_range_end = {s1:.2f}
visibility_range_end_margin = {0.05 * s1:.3f}

[node name="{pid}_LOD1" parent="."]
visibility_range_begin = {s1:.2f}
visibility_range_begin_margin = {0.05 * s1:.3f}
visibility_range_end = {s2:.2f}
visibility_range_end_margin = {0.05 * s2:.3f}

[node name="{pid}_LOD2" parent="."]
visibility_range_begin = {s2:.2f}
visibility_range_begin_margin = {0.05 * s2:.3f}
""")
    dx, dy, dz = info["dimensions_m"]  # Blender axes
    p_w, p_h = max(dx, dy), dz
    on_table = info["class"] == "small" and size < 0.6
    surf = TABLE_TOP if on_table else 0.0
    rid = REF_FOR.get(base_id, REF_DEFAULT[info["class"]])
    rd = ref_dims.get(rid, [0.3, 0.3, 0.3])
    r_w, r_h = max(rd[0], rd[2]), rd[1]
    gap = 0.08 if on_table else 0.2
    sep = p_w / 2 + r_w / 2 + gap
    off = yaw_vec(YAW, b2g(info["base_offset_m"]))
    p_pos = [-sep / 2 - off[0], surf - off[1], -off[2]]
    r_pos = [sep / 2, surf, 0.0]
    h = max(p_h, r_h)
    # about one metre from the front of the nearer object, further if the pair would not fit the frame
    half_w = (sep + max(p_w, r_w)) / 2
    if info["class"] == "small":
        # true 1 m from the camera to the pair's centre, with a narrower lens so a small prop is
        # not a speck; further only if the pair would not fit the frame at 1 m
        fov1 = SMALL_FOV
        hfov = math.atan(math.tan(math.radians(fov1 / 2)) * 16 / 9)
        dist = max(1.0, 1.15 * half_w / math.tan(hfov) + max(p_w, r_w) / 2,
                   1.3 * h / (2 * math.tan(math.radians(fov1 / 2))) + max(p_w, r_w) / 2)
    else:
        fov1 = 70.0
        dist = max(1.0 + max(p_w, r_w) / 2, 1.3 * half_w / math.tan(math.radians(45)),
                   1.5 * h / (2 * math.tan(math.radians(35))) + max(p_w, r_w) / 2)
    framing[pid] = {"fov_deg": fov1, "camera_distance_m": round(dist, 3)}
    tgt = [0.0, surf + h * 0.45, 0.0]
    elev = math.radians(28)
    cam = [0.0, tgt[1] + dist * math.sin(elev), dist * math.cos(elev)]
    table_res = TABLE_RES if on_table else ""
    table_node = TABLE_NODE if on_table else ""

    def scene(name, body, cam_pos, cam_tgt, extra_res="", fov=70.0):
        d = [cam_tgt[i] - cam_pos[i] for i in range(3)]
        open(os.path.join(proj, name + ".tscn"), "w").write(f"""[gd_scene format=3]

[ext_resource type="PackedScene" path="res://stage.tscn" id="1_stage"]
[ext_resource type="PackedScene" path="res://props/{pid}.tscn" id="2_prop"]
{extra_res}
{table_res}
[node name="{name}" type="Node3D"]

[node name="Stage" parent="." instance=ExtResource("1_stage")]

{table_node}
{body}
[node name="Camera" type="Camera3D" parent="."]
transform = {look(d, cam_pos)}
current = true
fov = {fov}
near = 0.02
""")
        scenes.append(name)

    ref_res = f'[ext_resource type="PackedScene" path="res://refs/{rid}/{rid}.gltf" id="3_ref"]' if rid in ref_dims else ""
    ref_node = f"""[node name="Reference_{rid}" parent="." instance=ExtResource("3_ref")]
transform = {yaw_tf(30, r_pos)}
""" if ref_res else ""
    scene(f"view_{pid}_1m", f"""[node name="Prop" parent="." instance=ExtResource("2_prop")]
transform = {yaw_tf(YAW, p_pos)}

{ref_node}""", cam, tgt, ref_res, fov=fov1)

    if not variant:
        # LOD strip: three copies of the GLB, each showing one level
        lod_res = f'[ext_resource type="PackedScene" path="res://props/{pid}.glb" id="4_glb"]'
        body = ""
        step = p_w + max(0.05, 0.25 * p_w)
        for i in range(3):
            pos = [(i - 1) * step - off[0], surf - off[1], -off[2]]
            body += f"""[node name="LOD{i}" parent="." instance=ExtResource("4_glb")]
transform = {yaw_tf(YAW, pos)}
"""
            for k in range(3):
                body += f"""
[node name="{pid}_LOD{k}" parent="LOD{i}"]
visible = {"true" if k == i else "false"}
"""
            body += "\n"
        body += "\n".join(f'[editable path="LOD{i}"]' for i in range(3)) + "\n"
        ldist = max(0.5, 1.2 * (3 * step) / 2 / math.tan(math.radians(45)))
        ltgt = [0.0, surf + p_h * 0.5, 0.0]
        scene(f"view_{pid}_lods", body, [0.0, ltgt[1] + ldist * 0.45, ldist * 0.9], ltgt, lod_res)

    if info.get("held"):
        c_tgt = [p_pos[0] + off[0], surf + p_h * 0.5, p_pos[2] + off[2]]
        e = math.radians(30)
        c_pos = [c_tgt[0] + 0.5 * math.cos(e) * math.sin(math.radians(15)), c_tgt[1] + 0.5 * math.sin(e),
                 c_tgt[2] + 0.5 * math.cos(e) * math.cos(math.radians(15))]
        # fov 47: about the angular resolution of a Quest 3 eye (some 2,060 px over 110 degrees)
        # on this 900 px high frame, so the prop covers as many pixels as it would in the headset
        scene(f"view_{pid}_05m", f"""[node name="Prop" parent="." instance=ExtResource("2_prop")]
transform = {yaw_tf(YAW, p_pos)}
""", c_pos, c_tgt, fov=47.0)

    if not variant:
        # detail: the prop alone filling the frame from above, for hunting shading faults
        d_tgt = [p_pos[0] + off[0], surf + p_h * 0.45, p_pos[2] + off[2]]
        dd = 0.75 * size / math.tan(math.radians(15))
        e = math.radians(40)
        d_pos = [d_tgt[0] + dd * math.cos(e) * math.sin(math.radians(-20)), d_tgt[1] + dd * math.sin(e),
                 d_tgt[2] + dd * math.cos(e) * math.cos(math.radians(-20))]
        scene(f"view_{pid}_detail", f"""[node name="Prop" parent="." instance=ExtResource("2_prop")]
transform = {yaw_tf(YAW, p_pos)}
""", d_pos, d_tgt, fov=30.0)

# held objects table: vessels in the back row, the lying tools in the front row with their
# handles to the player's right (+X), within reach of a player standing at z = +0.75. Every prop
# stands at its grip origin: the node origin is the grip, offset so the base rests on the table.
res, nodes = "", ""
BACK = ["wooden_tankard", "clay_jug", "wooden_bowl", "pewter_plate", "candlestick", "glass_bottle"]
FRONT = ["iron_key", "bound_book", "smith_hammer", "tongs"]
slot = {}
for i, pid in enumerate(BACK):
    slot[pid] = ([(i - 2.5) * 0.28, TABLE_TOP, -0.2], YAW)
xs, gap = [], 0.1
widths = [props[p]["dimensions_m"][0] if p in props else 0.15 for p in FRONT]
x = -(sum(widths) + gap * (len(FRONT) - 1)) / 2
for pid, w in zip(FRONT, widths):
    slot[pid] = ([x + w / 2, TABLE_TOP, 0.17], 180.0)
    x += w + gap
for i, pid in enumerate(HELD):
    (x, y, z), yaw = slot[pid]
    if pid in props:
        off = yaw_vec(yaw, b2g(props[pid]["base_offset_m"]))
        res += f'[ext_resource type="PackedScene" path="res://props/{pid}.tscn" id="p{i}"]\n'
        verdict = labels.get(pid, "")
        nn = pid + ("_" + verdict.replace(" ", "_") if verdict else "")
        nodes += f"""[node name="{nn}" parent="Slots" instance=ExtResource("p{i}")]
transform = {yaw_tf(yaw, (x - off[0], y - off[1], z - off[2]))}

"""
    else:
        nodes += f"""[node name="{pid}_placeholder" type="MeshInstance3D" parent="Slots"]
transform = Transform3D(1, 0, 0, 0, 1, 0, 0, 0, 1, {x}, {y + 0.05}, {z})
mesh = SubResource("placeholder")

"""
    lz = z + (0.12 if z > 0 else 0.17)
    nodes += f"""[node name="{pid}_label" type="Label3D" parent="Slots"]
transform = Transform3D(1, 0, 0, 0, 0, 1, 0, -1, 0, {x}, {y + 0.001}, {lz})
pixel_size = 0.0004
text = "{pid.replace('_', ' ')}{' (' + labels[pid] + ')' if pid in labels else ''}"
font_size = 48
modulate = Color(0.1, 0.1, 0.1, 1)
outline_size = 0

"""
open(os.path.join(proj, "held_objects.tscn"), "w").write(f"""[gd_scene format=3]

[ext_resource type="PackedScene" path="res://stage.tscn" id="1_stage"]
{res}
{TABLE_RES}
[sub_resource type="StandardMaterial3D" id="ph_mat"]
albedo_color = Color(0.75, 0.3, 0.3, 1)

[sub_resource type="CylinderMesh" id="placeholder"]
material = SubResource("ph_mat")
top_radius = 0.03
bottom_radius = 0.03
height = 0.1

[sub_resource type="StandardMaterial3D" id="mark_mat"]
albedo_color = Color(0.2, 0.35, 0.6, 1)

[sub_resource type="CylinderMesh" id="mark"]
material = SubResource("mark_mat")
top_radius = 0.25
bottom_radius = 0.25
height = 0.01

[node name="HeldObjects" type="Node3D"]

[node name="Stage" parent="." instance=ExtResource("1_stage")]

{TABLE_NODE}
[node name="StandHere" type="MeshInstance3D" parent="."]
transform = Transform3D(1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0.005, 0.75)
mesh = SubResource("mark")

[node name="Slots" type="Node3D" parent="."]

{nodes}""")
eye = (0.0, 1.65, 0.75)
tgt = (0.0, TABLE_TOP, 0.02)
open(os.path.join(proj, "held_objects_view.tscn"), "w").write(f"""[gd_scene format=3]

[ext_resource type="PackedScene" path="res://held_objects.tscn" id="1_held"]

[node name="held_objects_view" type="Node3D"]

[node name="Held" parent="." instance=ExtResource("1_held")]

[node name="Camera" type="Camera3D" parent="."]
transform = {look([tgt[i] - eye[i] for i in range(3)], eye)}
current = true
fov = 70.0
near = 0.02
""")
scenes.append("held_objects_view")
open(os.path.join(proj, "scenes.txt"), "w").write("\n".join(scenes) + "\n")
json.dump(framing, open(os.path.join(clean, "framing.json"), "w"), indent=1)
print("GODOT_PROJECT_WRITTEN", proj, len(props), "props", len(scenes), "scenes")
