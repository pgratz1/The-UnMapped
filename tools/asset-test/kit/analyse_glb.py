#!/usr/bin/env python3
"""Measure the exported kit houses (stdlib only).

  python3 -I analyse_glb.py <glb_dir> <godot_project_dir> > measures.json

Per GLB: render nodes and collision nodes (names ending "-colonly"), triangles as drawn
(instanced meshes counted per instance), draw calls (one per primitive per render node,
before any merging), materials, textures with their pixel sizes, uncompressed texture
memory (RGBA8 with a full mip chain, x4/3) and the size of the textures as Godot
imported them (the .ctex files of the extracted images, VRAM-compressed, with mips).
"""
import glob, json, os, struct, sys

glb_dir, proj = sys.argv[1], sys.argv[2]


def read_glb(path):
    with open(path, "rb") as f:
        data = f.read()
    magic, ver, length = struct.unpack_from("<4sII", data, 0)
    assert magic == b"glTF"
    off, js, binc = 12, None, None
    while off < length:
        clen, ctype = struct.unpack_from("<I4s", data, off)
        chunk = data[off + 8: off + 8 + clen]
        if ctype == b"JSON":
            js = json.loads(chunk)
        elif ctype == b"BIN\x00":
            binc = chunk
        off += 8 + clen
    return js, binc


def image_size(buf):
    if buf[:8] == b"\x89PNG\r\n\x1a\n":
        return struct.unpack(">II", buf[16:24])
    if buf[:2] == b"\xff\xd8":
        i = 2
        while i < len(buf):
            if buf[i] != 0xFF:
                i += 1; continue
            marker = buf[i + 1]
            seglen = struct.unpack(">H", buf[i + 2:i + 4])[0]
            if marker in (0xC0, 0xC1, 0xC2):
                h, w = struct.unpack(">HH", buf[i + 5:i + 9])
                return w, h
            i += 2 + seglen
    return (0, 0)


res = {}
for path in sorted(glob.glob(os.path.join(glb_dir, "*.glb"))):
    name = os.path.splitext(os.path.basename(path))[0]
    js, binc = read_glb(path)
    acc = js["accessors"]
    meshes = js["meshes"]
    mesh_tris, mesh_prims = [], []
    for m in meshes:
        t = 0
        for p in m["primitives"]:
            if "indices" in p:
                t += acc[p["indices"]]["count"] // 3
            else:
                t += acc[p["attributes"]["POSITION"]]["count"] // 3
        mesh_tris.append(t); mesh_prims.append(len(m["primitives"]))
    render_nodes = coll_nodes = tris = coll_tris = draws = 0
    used_mats = set()
    for n in js["nodes"]:
        if "mesh" not in n:
            continue
        if n.get("name", "").endswith("-colonly"):
            coll_nodes += 1; coll_tris += mesh_tris[n["mesh"]]
            continue
        render_nodes += 1
        tris += mesh_tris[n["mesh"]]
        draws += mesh_prims[n["mesh"]]
        for p in meshes[n["mesh"]]["primitives"]:
            if "material" in p:
                used_mats.add(p["material"])
    mats = js.get("materials", [])
    tex_of_mat = {}
    used_tex = set()
    normal_tex = set()
    exts = set()
    for mi in used_mats:
        m = mats[mi]
        exts.update(m.get("extensions", {}).keys())
        pbr = m.get("pbrMetallicRoughness", {})
        for key in ("baseColorTexture", "metallicRoughnessTexture"):
            if key in pbr:
                used_tex.add(pbr[key]["index"])
        for key in ("normalTexture", "occlusionTexture", "emissiveTexture"):
            if key in m:
                used_tex.add(m[key]["index"])
                if key == "normalTexture":
                    normal_tex.add(m[key]["index"])
    imgs = {}
    for ti in used_tex:
        ii = js["textures"][ti]["source"]
        im = js["images"][ii]
        bv = js["bufferViews"][im["bufferView"]]
        buf = binc[bv.get("byteOffset", 0): bv.get("byteOffset", 0) + bv["byteLength"]]
        w, h = image_size(buf)
        imgs[im.get("name", str(ii))] = {"w": w, "h": h, "mime": im.get("mimeType"), "bytes": bv["byteLength"],
                                          "normal": ti in normal_tex}
    unc = sum(v["w"] * v["h"] * 4 * 4 / 3 for v in imgs.values())
    # shipped estimate: BC5/BC3 (1 byte per pixel) for normal maps, BC1/BC4 (half a byte)
    # for colour and roughness, with mips; the kit ships 1K maps, the test's target size
    vram = sum(v["w"] * v["h"] * (1.0 if v["normal"] else 0.5) * 4 / 3 for v in imgs.values())
    # Godot's import of the extracted images
    ctex = glob.glob(os.path.join(proj, ".godot", "imported", f"{name}_*.ctex"))
    ctex_bytes = sum(os.path.getsize(c) for c in ctex)
    res[name] = {
        "glb_bytes": os.path.getsize(path), "render_nodes": render_nodes, "collision_nodes": coll_nodes,
        "triangles": tris, "collision_triangles": coll_tris, "draw_calls_unmerged": draws,
        "materials": len(used_mats), "draw_calls_if_merged_by_material": len(used_mats),
        "textures": len(imgs), "texture_sizes": sorted({f"{v['w']}x{v['h']}" for v in imgs.values()}),
        "normal_maps": len([v for v in imgs.values() if v["normal"]]),
        "texture_mib_uncompressed_rgba8_mips": round(unc / 2 ** 20, 1),
        "texture_mib_vram_bc_estimate": round(vram / 2 ** 20, 1),
        # Godot's first import of extracted glTF images is lossless (detect-3D re-imports
        # them VRAM-compressed only once a material uses them in the editor), so this is
        # disk size, not VRAM
        "texture_mib_godot_ctex_on_disk": round(ctex_bytes / 2 ** 20, 1), "ctex_files": len(ctex),
        "material_extensions": sorted(exts), "extensions_used": js.get("extensionsUsed", []),
    }
json.dump(res, sys.stdout, indent=1)
print()
