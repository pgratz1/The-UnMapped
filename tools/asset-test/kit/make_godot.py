#!/usr/bin/env python3
"""Write a throwaway Godot 4 project (scenes and resources only, no scripts) that shows
the kit houses under the 3D preview's light, one scene per camera.

  python3 -I make_godot.py <glb_dir> <project_dir>

The light copies the terrain preview (gdext/src/terrain/look.hpp, terrain_preview.cpp
apply_light, apply_grade): sun azimuth 210 deg, elevation 39 deg, energy 0.83, shadows
with normal bias 2 and opacity 0.7; ambient from the sky, colour (0.70, 0.74, 0.82),
sky contribution 0.4, energy 0.8; SSAO radius 3, intensity 1.5, power 1.5, detail 0.5,
horizon 0.06, sharpness 0.98, light affect 0; linear tonemap; grade saturation 0.62,
contrast 1.04, brightness 0.98; Godot's default procedural sky. Fog starts at 400 m in
the preview, so it is left out. Camera fov 70 as in the preview.

Blender (x, y, z) is Godot (x, z, -y): each house's front (Blender -y) faces Godot +z.
"""
import math, os, shutil, sys

glb_dir, proj = sys.argv[1], sys.argv[2]
os.makedirs(proj, exist_ok=True)


def norm(v):
    l = math.sqrt(sum(c * c for c in v))
    return [c / l for c in v]


def cross(a, b):
    return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]


def look_basis(direction):
    """Godot Basis.looking_at(direction, up=Y): -Z along direction."""
    z = norm([-c for c in direction])
    x = norm(cross([0, 1, 0], z))
    y = cross(z, x)
    return x, y, z


def transform(direction, origin=(0, 0, 0)):
    x, y, z = look_basis(direction)
    # tscn Transform3D lists the basis by rows: (x.x, y.x, z.x, x.y, y.y, z.y, x.z, y.z, z.z)
    vals = [x[0], y[0], z[0], x[1], y[1], z[1], x[2], y[2], z[2], *origin]
    return "Transform3D(" + ", ".join(f"{v:.6f}" for v in vals) + ")"


az, el = math.radians(210.0), math.radians(39.0)
sun_dir = [-math.cos(el) * math.sin(az), -math.sin(el), math.cos(el) * math.cos(az)]

open(os.path.join(proj, "project.godot"), "w").write("""config_version=5

[application]
config/name="kit-house-screens"

[display]
window/size/viewport_width=1600
window/size/viewport_height=900

[rendering]
anti_aliasing/quality/msaa_3d=2
""")

# houses: name -> (door x, sill height, interior camera, interior target, capsule pos)
HOUSES = {
    "house_a": dict(door_x=3.0, sill=0.75, centre=(4.0, 4.0, -3.0),
                    inside=((0.8, 0.75 + 1.7, -0.8), (6.5, 1.9, -5.2)), capsule=(4.4, 0.4)),
    "cottage": dict(door_x=3.0, sill=0.0, centre=(3.0, 2.8, -3.0),
                    inside=((0.9, 1.7, -0.9), (5.0, 1.3, -5.2)), capsule=(5.4, 0.7)),
    "example_townhouse": dict(door_x=3.0, sill=0.76, centre=(3.0, 5.0, -4.0),
                              inside=((0.9, 1.7, -0.9), (5.0, 1.6, -7.0)), capsule=(4.6, 0.6)),
}

for h, cfg in HOUSES.items():
    d = os.path.join(proj, h)
    os.makedirs(d, exist_ok=True)
    src = os.path.join(glb_dir, h + ".glb")
    dst = os.path.join(d, h + ".glb")
    if not os.path.exists(dst) or os.path.getmtime(dst) < os.path.getmtime(src):
        shutil.copy2(src, dst)
    cx, cz = cfg["capsule"]
    base = f"""[gd_scene format=3]

[ext_resource type="PackedScene" path="res://{h}/{h}.glb" id="1_glb"]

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
albedo_color = Color(0.36, 0.33, 0.28, 1)
roughness = 1.0

[sub_resource type="PlaneMesh" id="ground"]
material = SubResource("ground_mat")
size = Vector2(80, 80)

[sub_resource type="StandardMaterial3D" id="ref_mat"]
albedo_color = Color(0.85, 0.45, 0.15, 1)

[sub_resource type="CapsuleMesh" id="ref"]
material = SubResource("ref_mat")
radius = 0.22
height = 1.75

[node name="{h}_base" type="Node3D"]

[node name="WorldEnvironment" type="WorldEnvironment" parent="."]
environment = SubResource("env")

[node name="Sun" type="DirectionalLight3D" parent="."]
transform = {transform(sun_dir)}
light_energy = 0.83
shadow_enabled = true
shadow_normal_bias = 2.0
shadow_opacity = 0.7
directional_shadow_max_distance = 60.0

[node name="Ground" type="MeshInstance3D" parent="."]
transform = Transform3D(1, 0, 0, 0, 1, 0, 0, 0, 1, 0, -0.02, 0)
mesh = SubResource("ground")

[node name="ScaleRef_1_75m" type="MeshInstance3D" parent="."]
transform = Transform3D(1, 0, 0, 0, 1, 0, 0, 0, 1, {cx}, 0.875, {cz})
mesh = SubResource("ref")

[node name="House" parent="." instance=ExtResource("1_glb")]
"""
    open(os.path.join(proj, f"{h}_base.tscn"), "w").write(base)

    c = cfg["centre"]
    r = 12.0
    ext_pos = (c[0] - r * math.sin(math.radians(40)), 4.5, c[2] + r * math.cos(math.radians(40)))
    door_y = cfg["sill"] + 1.3
    views = {
        "exterior": (ext_pos, c),
        "door": ((cfg["door_x"] + 0.3, 1.7, 1.5), (cfg["door_x"], door_y, 0.0)),
        "inside": cfg["inside"],
    }
    for v, (pos, tgt) in views.items():
        dvec = [tgt[i] - pos[i] for i in range(3)]
        open(os.path.join(proj, f"{h}_{v}.tscn"), "w").write(f"""[gd_scene format=3]

[ext_resource type="PackedScene" path="res://{h}_base.tscn" id="1_base"]

[node name="{h}_{v}" type="Node3D"]

[node name="Base" parent="." instance=ExtResource("1_base")]

[node name="Camera" type="Camera3D" parent="."]
transform = {transform(dvec, pos)}
current = true
fov = 70.0
near = 0.05
""")
print("GODOT_PROJECT_WRITTEN", proj)
