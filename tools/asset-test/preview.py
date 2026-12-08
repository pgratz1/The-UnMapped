"""4-view preview PNG of a GLB: headless Blender (Cycles, CPU), views tiled 2x2 with PIL.

  python preview.py <file.glb> [--blender PATH] [--size 512]
Writes <file>-preview.png beside the GLB. The views look from yaw 30, 120, 210 and 300 degrees,
25 degrees above the horizon, under an even grey world light, so material and shape are visible.
"""
import argparse
import os
import pathlib
import subprocess
import tempfile

BLENDER_SCRIPT = r'''
import bpy, math, sys, mathutils
argv = sys.argv[sys.argv.index("--") + 1:]
glb, outdir, size = argv[0], argv[1], int(argv[2])
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=glb)
objs = [o for o in bpy.context.scene.objects if o.type == "MESH"]
pts = [o.matrix_world @ mathutils.Vector(c) for o in objs for c in o.bound_box]
lo = mathutils.Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
hi = mathutils.Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
centre, radius = (lo + hi) / 2, (hi - lo).length / 2
scene = bpy.context.scene
scene.render.engine = "CYCLES"
scene.cycles.device = "CPU"
scene.cycles.samples = 48
scene.cycles.use_denoising = True
scene.render.resolution_x = scene.render.resolution_y = size
scene.render.film_transparent = False
world = bpy.data.worlds.new("w"); scene.world = world; world.use_nodes = True
world.node_tree.nodes["Background"].inputs[0].default_value = (0.55, 0.55, 0.55, 1)
world.node_tree.nodes["Background"].inputs[1].default_value = 1.0
sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
sun.data.energy = 2.0; sun.rotation_euler = (math.radians(40), 0, math.radians(30)); scene.collection.objects.link(sun)
cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); scene.collection.objects.link(cam); scene.camera = cam
cam.data.lens = 50
dist = radius / math.sin(math.radians(19)) * 1.05
for i, yaw in enumerate([30, 120, 210, 300]):
    y, p = math.radians(yaw), math.radians(25)
    cam.location = centre + mathutils.Vector((math.cos(y) * math.cos(p), math.sin(y) * math.cos(p), math.sin(p))) * dist
    cam.rotation_euler = (centre - cam.location).to_track_quat("-Z", "Y").to_euler()
    scene.render.filepath = f"{outdir}/view{i}.png"
    bpy.ops.render.render(write_still=True)
'''


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("glb")
    ap.add_argument("--blender", default=str(pathlib.Path.home() / ".cache/the-unmapped/tools/blender-4.5.16/blender"))
    ap.add_argument("--size", type=int, default=512)
    a = ap.parse_args()
    from PIL import Image
    glb = pathlib.Path(a.glb).resolve()
    with tempfile.TemporaryDirectory() as td:
        script = pathlib.Path(td) / "render.py"
        script.write_text(BLENDER_SCRIPT)
        r = subprocess.run([a.blender, "-b", "--factory-startup", "--python-exit-code", "1", "--python", str(script),
                            "--", str(glb), td, str(a.size)], capture_output=True, text=True)
        if r.returncode != 0:
            print(r.stdout[-3000:], r.stderr[-3000:])
            raise SystemExit("blender failed")
        sheet = Image.new("RGB", (2 * a.size, 2 * a.size))
        for i in range(4):
            sheet.paste(Image.open(f"{td}/view{i}.png").convert("RGB"), ((i % 2) * a.size, (i // 2) * a.size))
    out = glb.with_name(glb.stem + "-preview.png")
    sheet.save(out)
    print(out)


if __name__ == "__main__":
    main()
