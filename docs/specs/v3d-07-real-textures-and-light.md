# V3D-07 Real ground textures and a lighting pass

Status: **r2, 2026-11-28, as built and tuned; CI green on Linux and Windows (run 46218002377); Paul's judgement of the tuned build is pending.** r1 was approved by Paul on 2026-11-28 with the recommendations of Q-V3D-07-1 to 4 accepted. Paul flew the first build the same day: the textures are much better close up, but the repetition is obvious from a distance, and the mountains are worst (they repeat, or read as one constant colour). The tuning round answered with our own colour map (`macro_rgb`, 7.3), the sun at 39° and energy 0.83 (9.1), and new tint limits and per-type targets (6). "As built" notes below state what exists; where a figure was not recorded, the text says "not measured". The record is `gdext/README.md`, "Real textures and light". Seventh stage of the 3D terrain viewer track (`docs/handoff-3d-terrain-viewer.md`), on top of V3D-01 r3, V3D-02 r2, V3D-03 r2, V3D-04 r2, V3D-05 r2 and V3D-06 r2 as built ("V3D-0n m" refers to their sections). It answers Paul's review of 2026-11-28: the generated textures are "distractingly generic" and the rock banding "pretty artificial" (settles Q-V3D-04-6); time to use open-source textures. And it answers V3D-06's "Open after r2" item 1: the ground's relief is there but does not read, because one even colour under high, soft light gives the eye nothing to read slope from. Sources are decided by Paul: **CC0 only, Poly Haven first, ambientCG second**, nothing from the Skyrim mods; ordinary files in the repository (no Git LFS for now) within a size budget. The candidates come from `docs/reviews/v3d-art-sources.md` (research of 2026-11-28; nobody has looked at them yet).

**No world change.** The stage reads `world.db` and writes nothing to it or to the source tree at run time. `GENERATOR_VERSION`, the schema, every golden file, `world-hashes.sh` and its cases are unchanged; nothing under `worldgen/`, `tools/worldgen-cli/`, `game/data/` or `extern/` changes (Terrain3D is not edited). Added to the repository: the texture files and their manifest under `game/assets/terrain/`, two `.gitattributes` lines. Placement, densities, tiers, the far budget, the height field, pads and markers are V3D-06's bit for bit. Owner: viewer engineer.

**Not in this stage:** real tree, shrub, reed, snag, boulder and marker models (the next art stage: "real vegetation and rocks", from the review's model candidates); carved rivers; water shading (lakes and painted rivers keep the generated water texture); streaming; 1 m ground; towns and site plans (P6); VR (costs are stated for it, 9.3); exporting the project (the textures are read as plain files, 4.4); a change to the 2D viewer.

## 1. Purpose

Each ground type gets a real, scanned CC0 texture set (colour, height, OpenGL normal, roughness, ambient occlusion), packed at load into Terrain3D's two arrays and tinted so that from afar the map keeps the 2D map's brightness per biome. The rock strata go; real rock textures are chosen per mountain by a large seeded patch field. Repetition is hidden by Terrain3D's detiling, a seeded large-scale brightness variation in the colour map, and Terrain3D's projection on steep faces. A lighting pass makes relief read: a lower sun, directional shadows from the terrain, and screen-space ambient occlusion. `--textures generated` and `--look-v3d06` restore V3D-06's preview item by item, so every earlier check runs unchanged.

## 2. Parts

| Area | Files | Contents |
| --- | --- | --- |
| texture set (plain C++, no Godot types) | new `gdext/src/terrain/texture_set.hpp`, `.cpp` | slot table (3), manifest reading and checks (4), image header reading, packing with mipmaps (5.3), tile upscaling, tint (6), macro bytes (7.3), rock patches (8) |
| look (plain C++) | `look.hpp`, `.cpp` | `Look7`, `parse_look_v3d06`, the light, shadow and SSAO constants (9) |
| ground, detail (plain C++) | `ground.*`, `detail.*` | the rock rule by texture mode (8); the macro in the colour map (7.3) |
| scene | `terrain_preview.*`, new `terrain_preview_textures.cpp` | file reading, decoding, worker packing, compression, texture assets, material features, light, shadows, SSAO, options, keys K and L, status, bench (5.4, 9, 10) |
| check | new `terrain_check_textures.cpp`; `terrain_check.cmake` | T54 to T62 (12.2) |
| unit tests | new `gdext/tests/texture_set_test.cpp`; `look_test.cpp` | U70 to U79 (12.1) |
| assets | new `game/assets/terrain/` | 15 texture folders, `manifest.toml`, `LICENSE-CC0-1.0.txt`, `.gdignore` (4) |
| repository | `.gitattributes` | 4.4 |
| docs | `gdext/README.md`, "Terrain preview"; `game/README.md` | options, keys, checks, bench, screenshots; the assets folder and why it is not imported |

As built: `texture_set` holds `macro_rgb` (7.3) in place of `macro_byte`; the scene's entry point is `TerrainPreview::build_real_textures` in `terrain_preview_textures.cpp`; U78 is in `texture_set_test.cpp`, not `look_test.cpp`.

`texture_set.cpp` joins `unmapped_terrain_core`, which then also links `unmapped::tomlplusplus` (vendored; worldgen's SHA-256 comes through `worldgen::worldgen`). `texture_set_test.cpp` joins `gdext-terrain-tests` with the compile definition `UNMAPPED_SOURCE_DIR` (it reads `game/assets/terrain/`, writes nothing). One commit for code; the asset files may come in a commit of their own before it.

## 3. The texture set

### 3.1 Slots

The 17 ground ids of V3D-02 3.1 and V3D-04 4.1 stay (the control map encodes them; Terrain3D's arrays hold one layer per id, at most 32). Fifteen get a real asset; unknown (0, magenta on purpose, marks a missing biome mapping) and water (13, tinted by the colour map; water shading is a later stage) keep their generated tiles, upscaled to the common size (5.3). PH = Poly Haven, page `https://polyhaven.com/a/<id>`; aCG = ambientCG, page `https://ambientcg.com/a/<id>`.

| Id | Type (biome key) | First choice | Second choice | Default uv (m per repeat) | Detiling rot., shift | Note |
| --- | --- | --- | --- | --- | --- | --- |
| 0 | unknown | generated (V3D-02 3.2) | | 16 | 0, 0 | |
| 1 | grassland (`grassland`) | aCG `Grass004` | aCG `Grass001` | 3 | 0.5, 0.5 | PH has no plain grass scan among the candidates |
| 2 | forest floor (`temperate_forest`) | PH `forest_leaves_02` | PH `forrest_ground_01` | 3 | 0.5, 0.5 | |
| 3 | carr (`wet_woodland`) | PH `brown_mud_leaves_01` | PH `leaves_forest_ground` | 3 | 0.5, 0.5 | |
| 4 | marsh (`marsh`) | PH `brown_mud_03` | PH `aerial_mud_1` | 4 | 0.5, 0.5 | no reed scan exists (review 1): reeds stay the placeholder meshes |
| 5 | fen (`fen`) | PH `brown_mud_02` | aCG `Ground054` | 4 | 0.5, 0.5 | stand-in: no sedge or peat scan |
| 6 | steppe (`steppe`) | PH `grass_ground` | PH `dry_ground_rocks` | 3 | 0.5, 0.5 | |
| 7 | heath (`heath`) | PH `aerial_grass_rock` | PH `brown_mud_leaves_01` | 4 | 0.5, 0.5 | stand-in: no heather scan |
| 8 | moor (`highland_moor`) | PH `rocky_terrain_02` | PH `aerial_grass_rock` | 4 | 0.5, 0.5 | stand-in: no peat or heather scan |
| 9 | scree (`alpine`) | PH `gray_rocks` | PH `rocks_ground_05` | 4 | 0.5, 0.5 | |
| 10 | waste (`blighted_waste`) | PH `dry_ground_01` | PH `mud_cracked_dry_03` | 4 | 0.5, 0.5 | |
| 11 | rock | PH `rock_face` | PH `lichen_rock` | 8 | 0.15, 0.5 | grey |
| 12 | snow | PH `snow_02` | aCG `Snow006` | 6 | 0.5, 0.5 | |
| 13 | water | generated (V3D-02 3.2) | | 8 | 0, 0 | |
| 14 | shore (`ocean` bed) | PH `coast_sand_01` | PH `aerial_beach_01` | 4 | 0.5, 0.5 | |
| 15 | pale rock | PH `rock_08` | PH `rocks_ground_05` | 8 | 0.15, 0.5 | paler than 11 |
| 16 | brown rock | PH `rock_face_03` | PH `dry_riverbed_rock` | 8 | 0.15, 0.5 | browner than 11 |

**As built.** Every candidate was viewed first. Seven slots were substituted; the manifest's `[[substitution]]` rows give each reason.

| Id | Type | Used (source) | Planned | Reason (short) |
| --- | --- | --- | --- | --- |
| 1 | grassland | `Grass004` (aCG) | as planned | uv 1.5 m |
| 2 | forest floor | `forest_leaves_03` (PH) | `forest_leaves_02` | its dark moss patches repeat as a grid |
| 3 | carr | `mud_forest` (PH) | `brown_mud_leaves_01` | green clover on red soil reads as a garden bed |
| 4 | marsh | `brown_mud_03` (PH) | as planned | |
| 5 | fen | `brown_mud_02` (PH) | as planned | |
| 6 | steppe | `grass_ground` (PH) | as planned | |
| 7 | heath | `coast_land_rocks_01` (PH) | `aerial_grass_rock` | bright yellow moss; uv 20 m |
| 8 | moor | `coast_sand_rocks_02` (PH) | `rocky_terrain_02` | a 90 m aerial scan, 4.4 cm texels; uv 15 m |
| 9 | scree | `gray_rocks` (PH) | as planned | |
| 10 | waste | `dry_ground_01` (PH) | as planned | |
| 11 | rock | `Rock030` (aCG) | `rock_face` | `rock_face` is red-brown, not grey; no plain grey rock among the PH scans viewed |
| 12 | snow | `Snow006` (aCG) | `snow_02` | dark twig marks repeat |
| 14 | shore | `coast_sand_01` (PH) | as planned | uv 15 m |
| 15 | pale rock | `rock_08` (PH) | as planned | |
| 16 | brown rock | `rock_face` (PH) | `rock_face_03` | a repeating crack; `dry_riverbed_rock` is banded; `lichen_rock`, tried, read as camouflage once brightened |

The uv sizes follow the rule below from the manifest's `size_m`; the README records grassland 1.5 m, heath 20 m, moor 15 m and shore 15 m, and `TEXTURE_SLOTS` holds the rest.

**The engineer views every candidate first** (the source's preview at 2 m and from afar). A choice must read as its ground at 2 m, carry no single feature (a log, a puddle, a stone) that would repeat visibly at its uv size, and, for 15 and 16, differ in tone from 11. The engineer may substitute any asset from the same two sources under the same licence and records it in the manifest (`[[substitution]]`: id, planned, used, reason). The uv size is the source's stated real-world width (Poly Haven's `dimensions`, ambientCG's physical size) rounded to 0.5 m; where none is stated, the table's default. Rock (8 m) is drawn larger than its scan where the scan is under 4 m wide, since cliffs are seen from far.

### 3.2 Resolution and size

**2048 × 2048, JPEG, as published** (Q-V3D-07-1). Estimates per asset (to be replaced by the measured sizes in the manifest):

| Set | colour | normal | roughness | height | AO | per asset | 15 assets |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 2K JPEG (chosen) | 2.5 to 4 MB | 3 to 5 | 1 to 2 | 0.3 to 1 | 0.5 to 1 | 7 to 13 MB | **110 to 195 MB** |
| 1K PNG | 1.5 to 2.5 | 2 to 3 | 0.5 to 1 | 0.5 to 1.5 | 0.3 to 0.6 | 5 to 9 MB | 72 to 129 MB |
| 2K PNG | ×4 of 1K PNG | | | | | 19 to 35 MB | 290 to 520 MB (over budget) |

Budget for `game/assets/terrain/`: **200 MB** (the lead's proposal); every file under 50 MiB (Git's warning; GitHub refuses 100 MiB): the largest is about 5 MB. If the fetched set exceeds 200 MB: drop the AO maps (Terrain3D works without, 5.3), then the height maps at 1K (resampled at load), then report. Why 2K: at 2 m eye height the ground 2 to 4 m ahead covers about 1.7 mm a screen pixel at 1600 × 900; a 3 m repeat at 2K gives 1.5 mm a texel, at 1K 2.9 mm (blurred at the feet, worse in VR). JPEG normal maps carry slight block noise; it is accepted at this budget (2K PNG would be 2 to 3 times over).

**As built:** with the AO maps the set was 226 MB, so the AO maps are left out (the first fallback above). The committed set is **184.1 MB**; the largest file is 10.0 MB (estimate: about 5 MB).

### 3.3 Maps kept

| Map | Source file (PH / aCG) | Used for |
| --- | --- | --- |
| colour | `<id>_diff_2k.jpg` / `<id>_2K-JPG_Color.jpg` | albedo RGB (sRGB) |
| height | `<id>_disp_2k.jpg` / `_Displacement.jpg` | albedo alpha: Terrain3D's height blending (`main.glsl:350`, `exp2(sharpness·log2(weight + id_w + alb.a))`); not displacement (tessellation stays 0) |
| normal | `<id>_nor_gl_2k.jpg` / `_NormalGL.jpg` | normal RGB, OpenGL (+Y): Godot's and Terrain3D's convention (V3D-02 W5; Godot import docs) |
| roughness | `<id>_rough_2k.jpg` / `_Roughness.jpg` | normal alpha (`main.glsl:339`) |
| AO | `<id>_ao_2k.jpg` / `_AmbientOcclusion.jpg` (if present) | folded into the normal's length (5.3): Terrain3D reads AO as `length(nrm.xyz)·2 − 1` (`main.glsl:342-343`), weighted by the asset's `ao_strength` (default 0.5) |

Poly Haven file URL: `https://dl.polyhaven.org/file/ph-assets/Textures/jpg/2k/<id>/<id>_<map>_2k.jpg`, to be confirmed per asset through `https://api.polyhaven.com/files/<id>` (the supported way to get URLs). ambientCG: `https://ambientcg.com/get?file=<id>_2K-JPG.zip`; the zip is not committed, its members are. Metalness and the packed `arm` maps are not used. **As built, no AO map is committed** (3.2); the packing reads AO as 255 everywhere.

## 4. Files, records and the build

### 4.1 Layout

```
game/assets/terrain/.gdignore                 empty: Godot neither scans nor imports this folder (4.4)
game/assets/terrain/manifest.toml             the one provenance record (4.2)
game/assets/terrain/LICENSE-CC0-1.0.txt       CC0 1.0 legal code, https://creativecommons.org/publicdomain/zero/1.0/legalcode.txt
game/assets/terrain/<asset name>/<file>       the source files with their published names, unaltered
```

### 4.2 Manifest (`manifest.toml`, hand-edited, LF)

```toml
version = 1
budget_bytes = 200000000
[[asset]]
name = "forest_leaves_02"                  # folder name = the source's id
source = "Poly Haven"                      # or "ambientCG"
page = "https://polyhaven.com/a/forest_leaves_02"
licence = "CC0-1.0"
licence_url = "https://polyhaven.com/license"
fetched = "2026-11-29"
size_m = 2.5                               # the source's real-world width; 0 when not stated
processing = "none"                        # aCG: "extracted from <zip name>, zip SHA-256 <hex>"
  [[asset.file]]
  map = "colour"                           # colour | height | normal_gl | roughness | ao
  file = "forest_leaves_02_diff_2k.jpg"
  url = "https://dl.polyhaven.org/file/ph-assets/Textures/jpg/2k/forest_leaves_02/forest_leaves_02_diff_2k.jpg"
  bytes = 3456789
  sha256 = "<64 hex>"
  width = 2048
  height = 2048
[licence]
file = "LICENSE-CC0-1.0.txt"
url = "https://creativecommons.org/publicdomain/zero/1.0/legalcode.txt"
sha256 = "<64 hex>"
[[substitution]]                           # one per change against 3.1; none if none
id = 7
planned = "aerial_grass_rock"
used = "<id>"
reason = "<one line>"
```

Assets in ascending `name` order, files in the map order above. The licence sentences of both sources are quoted in `docs/reviews/v3d-art-sources.md` 2; CC0 asks for no attribution, so the manifest is proof of origin, not a notice.

### 4.3 Fetching

A one-time manual fetch, like vendoring: never by the build, CMake or CI; no network anywhere in the build. The engineer downloads with `curl` into a scratch folder outside the tree (each download in a fresh, empty folder), views the images, copies the chosen files under their published names into `game/assets/terrain/<name>/`, records `bytes`, `sha256` (`sha256sum`), `width` and `height` in the manifest, and commits. Anyone can re-fetch from the recorded URLs and compare with `sha256sum`. A handful of API-listed downloads is within Poly Haven's terms (review 2: no bulk mirroring).

### 4.4 Import, `.import` files and git (the stage's build question)

The run copy links every entry of `game/` (`gdext/cmake/assemble_project.cmake`: one symbolic link or junction per entry; `bin/`, `.godot/` and `addons/` are real folders of the run copy). An imported asset would get its `.import` file (and in Godot 4.4+ a `uid`) written **beside the asset, through the link, into `game/`** (`game/README.md`, "What Godot writes"), by every editor scan, by `--headless --import` in the checks, and on every CI runner: a generated file in the source tree, which hard rules forbid and CI's clean-checkout check fails. Committing the `.import` files does not cure it, since Godot rewrites them (uid, importer version, settings) and the imported data would land in `<build>/game/.godot/imported/` as one more copy of 190 to 760 MB.

**Decision: the textures are not Godot resources.** `game/assets/terrain/.gdignore` makes Godot skip the folder (no scan, no import, no `.import`, no `uid`); the extension reads the files as bytes with `FileAccess::get_file_as_bytes("res://assets/terrain/<name>/<file>")` and decodes them itself (5.4). So no `.import` file exists or is committed, nothing is written into `game/`, and `.godot/imported/` stays empty. The cost: an exported game would not contain them (a folder with `.gdignore` is not exported); exporting is not in this stage, and the shipped game will need its own import decision then (noted in `game/README.md`).

`.gitattributes` gains, after the existing lines:

```
game/assets/** -text
game/assets/**/*.toml text eol=lf
game/assets/**/*.txt text eol=lf
```

so images are never converted and the manifest and licence are LF. `.gitignore` needs nothing: no file is written there. The run copy needs no change (`assets` is an ordinary linked entry).

## 5. Packing for Terrain3D

### 5.1 What Terrain3D requires (from source)

| Requirement | Source |
| --- | --- |
| albedo texture: RGB colour (sampled `source_color`, sRGB-decoded), A height; normal texture: RGB normal (`hint_normal`, linear), A roughness | `shaders/main.glsl:77-78`, `:336-345` |
| every albedo the same size, format and mipmap setting; every normal likewise (albedo and normal may differ from each other); else an error and no arrays | `terrain_3d_assets.cpp:210-273` (`_update_texture_files`) |
| any `Image::Format` below `FORMAT_MAX`, compressed formats included; arrays built by `RenderingServer::texture_2d_layered_create` from the images | `terrain_3d_texture_asset.cpp:15-30`; `generated_texture.cpp:27-36` |
| warnings, not errors, for no mipmaps, not square, not a power of 2 | `terrain_3d_texture_asset.cpp:107-115`, `:138-146` |
| per asset: `uv_scale` [0.001, 100], `detiling_rotation`, `detiling_shift` [0, 1], `normal_depth` [0, 2] (default 1), `ao_strength` [0, 1] (0.5), `roughness` modifier [−1, 1] (0), `albedo_color` (multiplies RGB) | `terrain_3d_texture_asset.cpp:51-59`, `:153-211`; `main.glsl:338-343` |
| a texture whose path contains `ImageTexture` logs "saved in the scene" outside the editor; a texture made in code has an empty path | `terrain_3d_assets.cpp:305-307` |

### 5.2 Choice: packed at load in C++

| | (a) pack at load (chosen) | (b) pack once by a tool, commit the packed files |
| --- | --- | --- |
| repository | the files as published: the manifest's SHA-256 can be checked against the source | derived files (2 per asset, about the same bytes); provenance needs the source hashes and the tool's version too |
| tool | none: plain C++ in `unmapped_terrain_core` | a packer run by hand (Python is not a build requirement; Terrain3D's packer is an editor menu, not scriptable from C++); output would have to be written outside the tree and copied in |
| load at 2K (estimate, laptop) | read 120 to 195 MB (0.1 s, cached); decode 60 JPEGs of 4.2 MP at about 20 ms (1.2 s, main thread); pack with mipmaps 15 × 2 images, about 11 M texels each (0.15 s per asset, 0.3 s on 8 workers); compress 34 images to BC3 (about 1 s); upload 190 MB (0.1 s): **about 2.5 to 3 s** | decode 30 RGBA images (0.6 s) + the same compress and upload: about 2 s |
| load at 1K | about 0.8 s | about 0.6 s |
| changing an asset | replace the files, update the manifest | re-run the tool, re-commit |

(a) costs about one second more at load, once per process (the arrays are kept across key G, J and K reopens, as V3D-02's textures are), and keeps the repository as published with no tool. V3D-06's ground textures took 36 to 41 ms; the difference is measured by the bench (10.3). Fallback if the bench shows over 6 s at 2K: cache the compressed images in the run copy's real `.godot/` folder (`res://.godot/unmapped/textures/`, in the build tree), keyed by the manifest's SHA-256s and the packer version.

### 5.3 The packing (plain C++, integer only)

Input per asset, S = `--texture-size` (2048 default, or 1024): the decoded maps as 8-bit arrays, resized to S × S (5.4) where they differ: colour RGB, height (R channel), normal RGB, roughness (R), AO (R; absent: all 255). Output per asset: two RGBA8 byte arrays with full mipmap chains in Godot's layout (levels of max(1, S >> k), k = 0 to log2 S, concatenated; total 4·Σ texels, 4/3·4S² bytes).

```
albedo level 0:  (r, g, b, height)
level k >= 1:    each channel (a + b + c + d + 2) >> 2 over the 2 x 2 texels of level k - 1 (colour averaged on sRGB bytes, as Godot does)
normal, per texel: n = (2r - 255, 2g - 255, 2b - 255) (int32); unit level 0: u = n * 4096 / isqrt(|n|^2) (rounded half up, per component)
unit level k:    s = sum of the four u of level k - 1; u = s * 4096 / isqrt(|s|^2)       (renormalised: averaging alone would shorten it)
ao level k, rough level k: as albedo
fold:            q = (255 + ao) / 2 (127..255);  byte(c) = clamp(fdiv(255 * 4096 + c * q + 4096, 2 * 4096), 0, 255) for c in u.x, u.y, u.z
normal texel:    (byte(u.x), byte(u.y), byte(u.z), rough)
```

So the shader's length·2 − 1 recovers ao/255 within 1/127 at every level, and distant ground is not darkened by the shortening of averaged normals (it would be: a bumpy map's mips shorten to about 0.85, which Terrain3D reads as 30 % occlusion). Generated tiles (ids 0 and 13): V3D-02 3.2's 256 × 256 albedo and normal, upscaled to S by wrap-around bilinear interpolation in integers (`upscale_tile`, factor S/256: x' = i·256/S with 8 fractional bits, neighbours mod 256), then the same mipmaps; their uv stays 1/16 and 1/8, so they cover the same metres as before.

### 5.4 Scene steps (once per process, at the first open with real textures)

1. Main thread: read the manifest (`texture_set` parser) and check every file's presence and byte count (not the SHA-256; that is the tests'). A problem: generated textures for this process, status `textures: real assets missing or damaged (<first problem>): generated used`.
2. Main thread: `FileAccess::get_file_as_bytes`, `Image::load_jpg_from_buffer` (or `load_png_from_buffer` for a PNG), `convert` to `FORMAT_RGB8` or `FORMAT_L8`, `resize(S, S, INTERPOLATE_LANCZOS)` only where the size differs (recorded in the bench line), copy the bytes out.
3. Workers: one `WorkerThreadPool` task per asset (17), plain C++ only (5.3), each writing its own two output arrays; V3D-03's rules (no Godot call on a worker; the main thread reads nothing until all have ended). `--detail-threads 0` packs on the main thread.
4. Main thread: `Image::create_from_data(S, S, true, FORMAT_RGBA8, bytes)`, `compress` per `--texture-compress` (`bc3`: `COMPRESS_S3TC`, giving `FORMAT_DXT5`; `bc7`: `COMPRESS_BPTC`, `FORMAT_BPTC_RGBA`; `none`: kept `FORMAT_RGBA8`), `ImageTexture::create_from_image`; the decoded and packed bytes are freed.
5. The 17 `Terrain3DTextureAsset`s as V3D-02 9.1 with: the textures; `uv_scale` = 1 / uv; `detiling_rotation`, `detiling_shift` of 3.1; `normal_depth` 1.0; `ao_strength` 0.5; `roughness` 0; `albedo_color` of 6.

| S | video memory, BC3 or BC7 | `none` (RGBA8) | V3D-06 generated |
| --- | --- | --- | --- |
| 2048 | 34 layers × 5.6 MB = 190 MB | 761 MB | 34 × 0.35 = 12 MB |
| 1024 | 48 MB | 190 MB | |

Default `bc3`. BC3's RGB is 5:6:5 endpoints, which may band on smooth normals (snow); `bc7` is the comparison mode, and the engineer makes it the default if the bench shows it within 1.5 s more at 2K (one constant, recorded in the README).

**As built: BC3 stays the default** (Paul confirmed after his flight). BC7 compresses in 5.5 s against 0.24 to 0.64 s for BC3, over the 1.5 s margin, and its error on the noisy normals is no smaller. Measured load at 2048 (seed 42, Xvfb, RTX 4090 Laptop): read 25 ms, decode 1.9 s on the main thread (about 32 ms a file), pack 0.38 s on 8 threads, compress 0.24 to 0.64 s; 2.5 to 3.0 s in all. `--texture-size 1024` is slower, 5.2 s, because Lanczos resizing of 60 maps takes 5.0 s. The cache fallback of 5.2 was not needed.

## 6. Colour agreement with the 2D map

Today each type's texture is tinted so its average is the biome's catalogue colour (V3D-02 3.3). Real ground under the map's colours would be purple moor and teal carr, which is the "generic" look Paul objects to; natural colours alone lose the map's light and dark pattern. **Choice (Q-V3D-07-2): the 2D map's brightness per biome, the texture's own hue, a quarter of the way towards the map's hue.** Per real asset, in linear RGB (float, rendering only, never hashed):

```
m   = mean over level 0 texels of lin(byte) per channel       (lin of V3D-02 3.3, a 256-entry table)
c   = lin(the biome record's colour), or the table colour of V3D-02 3.1 / V3D-04 4.1 for 11, 12, 14, 15, 16
Y(x)= 0.2126 r + 0.7152 g + 0.0722 b
rho = clamp(Y(c) / Y(m), 0.5, 2.0)                             (TINT_RHO_MIN, TINT_RHO_MAX; a clamped type is named in the bench)
t   = (1 - k) * m * rho + k * c                                 k = TINT_K = 0.25
albedo_color = srgb_encode(t / m / macro) per channel, alpha 1  macro = lin(MACRO_MID / 255) on ids 0 to 10, 14; 1 elsewhere (7.3)
```

**As built (r2).** The scans are 2 to 5 times darker than the map's colours (rho: grassland 2.6, scree 2.9, carr 2.9, steppe 5.3). At `TINT_RHO_MAX` 2.0 eleven of fifteen types were clamped. The first build used 3.0; the tuning round set **6.0**, so no type is clamped high. The tuning round also made k, c and a gain per id:

```
k   = TINT_K_BY_ID[id]       grassland 0.30, forest 0.55, carr 0.40, marsh 0.50, fen 0.45, steppe 0.45, others 0.25
c   = TINT_TARGET_BY_ID[id]  marsh 86A060 (reed green), fen 868456 (sedge olive), each scaled to its map colour's
                             luminance; other ids the map colour as above
t   = ((1 - k) * m * rho + k * c) * TINT_GAIN_BY_ID[id]   carr 1.08, heath 1.25, moor 1.20, scree 1.08, others 1.0
albedo_color = srgb_encode(t / m / macro)   macro = lin(MACRO_MID / 255) on ground ids, lin(ROCK_MID / 255) on scree and rock (7.3)
```

`TINT_RHO_MIN` stays 0.5. So Y(t) = Y(c) holds only where the gain is 1.

Unclamped, Y(t) = Y(c): a type seen from afar (its mipmaps averaged) has the map's luminance; its hue is three quarters its own. Ids 0 and 13 keep V3D-02 3.3's tint. A far view therefore shows the 2D map's pattern of light and dark ground with natural greens, browns and greys; heath and moor read as brown-olive upland with a slight lean to the map's red and purple, carr as dark wet woodland with a slight blue. `--flat-colours` is unchanged (V3D-01's one white texture and the biome colours in the colour map; no texture is read).

## 7. Tiling and repetition

### 7.1 Scale

uv of 3.1 (true scale): grass and litter repeat every 3 m, mud and scree 4 m, snow 6 m, rock 8 m. At 2 m height the repeat is out of sight; from 20 m it would show as a grid without 7.2 and 7.3.

### 7.2 Terrain3D's own features (from source)

| Feature | Source | Use |
| --- | --- | --- |
| detiling | `main.glsl:322-326`: per texture repeat cell (`uv_center` = floor(i_pos·scale + 0.5), i_pos the vertex position in metres, `:287-288`), a random rotation up to `detiling_rotation`·π and shift up to `detiling_shift`; the four vertices' samples are blended, so cell edges are soft over one vertex quad | on, 3.1's values (rock rotates little: its scans have a grain) |
| projection | `shaders/projection.glsl:6-18`: on faces steeper than 45° the UV runs along the face (direction snapped to 45° steps) instead of top-down; all textures | **on** with real textures: real rock stretched top-down on 60° faces is plainly smeared. V3D-04 deferred it for the seams of the snapping; judged here by V22, fallback off |
| dual scaling | `shaders/dual_scaling.glsl:5-78`: one texture id (`dual_scale_texture`) also drawn at `dual_scale_reduction` 0.3 of its scale, blended in over 100 to 170 m | off: one id only. Fallback if grassland repeats from 300 m (V22): on for id 1 with the shader's defaults |
| macro variation | `shaders/macro_variation.glsl:17-25`: two colours mixed by Terrain3D's own noise texture over every texture | off: it shifts every type's colour (6) and its noise is not ours to test; 7.3 does the same job in the colour map |

Material features are set on the Terrain3D node's material (`projection_enabled`, `macro_variation_enabled`, `dual_scaling_enabled`; `terrain_3d_material.cpp:219-232`, `:922-930`); under `--textures generated` all three stay off, as in V3D-06.

### 7.3 Macro brightness in the colour map (integer)

The colour map multiplies the albedo (`pbr_views.glsl:58`); on land it is white today. With real textures, on every vertex (fine, or coarse with `--ground-detail off`) whose control base is 0 to 10 or 14:

```
z    = fdiv(600 * noise_octave(patch_key(seed, 7), 512, X_m, Z_m) + 400 * noise_octave(patch_key(seed, 8), 128, X_m, Z_m), 1000)
mb   = 255 - ((MACRO_SPAN * (32767 - z)) >> 16)            MACRO_SPAN 20: mb in [236, 255]; MACRO_MID 245
rgb' = (rgb * mb + 127) / 255  per channel; alpha unchanged
```

(`noise_octave`, `patch_key` of V3D-06 6 and 5; keys 7 and 8 are unused there.) In linear terms the ground varies from 0.84 to 1.0 over 128 to 512 m, which breaks the uniform tone from the air; `albedo_color` divides by lin(245/255) = 0.913 so the mean is kept (6). River, lake and sea vertices are untouched (V3D-02 5.1's colours, T3). `--look-v3d06 macro` or `--textures generated` gives V3D-06's colour map.

**As built (r2): `macro_rgb` replaces `macro_byte`.** The rule above was the first build. After Paul's flight (repeats show from afar; mountains one flat colour) the tuning round made the macro an RGB multiplier with two parts, mixed by a rock weight. It is integer and keyed (keys 9 to 20 of `patch_key`), as before. No Terrain3D material feature is turned on: dual scaling covers one id only, and macro variation is Terrain3D's own noise, weakest on steep faces.

| Part | Rule | Constant |
| --- | --- | --- |
| applies to | every land, rock and shore vertex whose base is not snow or water | |
| ground brightness | octaves of 2,048, 512 and 128 m | `MACRO_GROUND_SPAN` 40 |
| ground, against the repeat grid | an octave of 24 m | `MACRO_SHORT_SPAN` 14 |
| ground hue | a warm or cool lean over 1 km | `MACRO_HUE` 18 |
| rock | masses (768 and 128 m), a 28 m grain, strata that follow the height (36 m and 11 m of height, tilted by up to 40 m over 1.5 km), lighter talus below 48°, darker steep faces | `ROCK_SPAN` 110, `ROCK_SLOPE_KNEE` 1100 per mille |
| rock hue | a rust or grey lean over 768 m | `ROCK_HUE` 40 |
| rock weight | the vertex's rock share (`rock_share`); raised on scree to 200; on heath, moor and waste raised by slope from 6° to 31° | `UPLAND_SLOPE_LO` 100, `UPLAND_SLOPE_HI` 600 |
| means divided out by the tints (6) | ground ids, scree and rock | `MACRO_MID` 228, `ROCK_MID` 189 |

The coarse map (`--ground-detail off`) takes the same rule at 16 m, with the slope from the elevation. The exact formulas are those of `macro_rgb` in `texture_set.cpp` and the check's own copy; this table names the parts and constants. Cost: the fine ground build takes about 740 ms instead of 550 ms on 8 threads. Frame cost and video memory are unchanged.

## 8. Rock and snow

The altitude bands go (Q-V3D-04-6). With real textures the three rock ids 11, 15 and 16 stay and are chosen by a large seeded patch field, so a range shows one rock over kilometres and changes gradually, never in contour stripes:

```
zr = fdiv(700 * noise_octave(patch_key(seed, 5), 2048, X_m, Z_m) + 300 * noise_octave(patch_key(seed, 6), 512, X_m, Z_m), 1000)
rock_patch = zr < -ROCK_PATCH_T ? 15 : zr > ROCK_PATCH_T ? 16 : 11        ROCK_PATCH_T 6000
```

At coarse cells X_m = 16x, Z_m = 16y (`GroundCells::rock_variant`, so V3D-04 4.4's control and the boulders' colours follow it); at fine vertices X_m = xf·s (V3D-06 9's rock overlay). `ROCK_PATCH_T` is tuned once so that 11 covers 45 to 55 % of a 16 km square on seeds 42 and 7 (U75). **As built: `ROCK_PATCH_T` 8000.** At 6000, id 11 covered 35 to 41 %; at 8000, 48 % (seed 42) and 53 % (seed 7). Rock-overlaid vertices on seed 42: 11 56 %, 15 16 %, 16 29 % at 1024; 51, 22 and 27 % at 2048. Since r2 the rock's look within a patch is also varied by `macro_rgb` (7.3). `--textures generated` keeps V3D-04 4.2's bands; `--look-v3d03 rock` gives 11 everywhere in either mode.

Snow: the real snow texture on id 12; the snow line (V3D-04 4.3), its hold and V3D-06 9's fine hold are unchanged. Where snow and rock blend, Terrain3D's height blending lets the rock's higher texels (its height map) show through the snow's smoother ones, so the snow edge follows the rock's relief instead of a straight blend.

## 9. The lighting pass

### 9.1 Items and values

| Item (`--look-v3d06` name) | V3D-06 | V3D-07 | Reason |
| --- | --- | --- | --- |
| sun (`light`) | azimuth 210°, elevation 45°, energy 0.75 | azimuth 210°, **elevation 30°**, **energy 1.05** | shading gradient: a slope of α towards or away from the sun is lit sin(e ± α); at α = 10° the difference over flat is ±35 % of flat at 45°, ±60 % at 30°. Energy keeps flat ground at V3D-06's total of about 0.84 (0.5·1.05 + 0.31 ambient), so the map's brightness (L2, 6) holds. Azimuth stays (Paul accepted Q-V3D-04-1). Ambient unchanged (0.4 sky + (0.70, 0.74, 0.82) × 0.8), so V3D-04's L1 floor for shaded faces holds |
| shadows (`shadows`) | off | `shadow_enabled` true; `directional_shadow_mode` 4 splits; `directional_shadow_max_distance` 1,500 m; splits 0.1, 0.2, 0.5 (150, 300, 750 m); `directional_shadow_blend_splits` true; `shadow_normal_bias` 2.0; bias, blur, atlas (4,096) at Godot's defaults | V3D-01 left them off at 16 m cells; at 4 m with hummocks of up to 15 m and terraces, a 2 m bump casts a 3.5 m shadow at 30°, which reads at walking height and from 300 m. Casters: the Terrain3D node only (`cast_shadows` 1, On); vegetation, boulders, markers and beacons stay off (placeholders; the next art stage) |
| ambient occlusion (`ao`) | off | `ssao_enabled` true; radius 3.0 m; intensity 1.5; power 1.5; detail 0.5; horizon 0.06; sharpness 0.98; light affect 0; SSIL off | darkens hollows between hummocks and the feet of boulders and trees; SSIL costs more and adds little on this palette |
| texture AO | none (generated tiles have no AO) | the AO maps, `ao_strength` 0.5 (5.3) | crevices in rock and litter |
| normal strength | 1.0 | `normal_depth` 1.0 per asset, Terrain3D's `distant_normal_scale` 2.0 kept | tuned once on V16 (to 1.5) if needed |
| macro (`macro`) | none | 7.3 | |
| projection (`projection`) | off | on (7.2) | |

**As built (r2):**

- **Sun: elevation 39°, energy 0.83** (r1: 30° and 1.05; Paul asked to raise the sun). Flat ground keeps 0.52 of direct light. Reason: at 30° the foot of the mountains at (568, 392) lay in the range's cast shadow, so at 20 m it was evenly shaded; at 39° it is lit.
- Shadows, SSAO, projection: as the table. The sea plane casts no shadow (it is drawn over shore terrain below 0 m).
- Texture AO: none, since no AO map is committed (3.2).
- `normal_depth` stays 1.0 (the V16 tune to 1.5 was not made; the tuning round worked on light and colour instead).
- Macro: `macro_rgb` of 7.3, not the r1 rule.

**Considered and not built:** fog or aerial perspective (the depth fog of V3D-02 7 has the sea's colour so the sea reaches the horizon, V3D-04 6; Godot has one fog mode at a time, so haze nearer than 200 km would tint distant land dark sea-blue or break H1; left to the water stage); tone mapping other than linear (Filmic, ACES and AgX change every colour against the 2D map and V3D-04's calibrated L checks); SSIL; shadows from vegetation (cost with up to 2 million instances, and placeholder shapes).

### 9.2 Switches

`--look-v3d06 <list>`: `all`, or a comma list of `light`, `shadows`, `ao`, `macro`, `projection`, drawn as in V3D-06 (V3D-04 9.1's scheme; refusal `--look-v3d06 <v>: all, or a comma list of light, shadows, ao, macro, projection`). `--look-v3d03 light` (or `all`) also gives V3D-06's `light`, `shadows` and `ao` (V3D-03 had none of them). `--textures generated` also gives V3D-06's `macro` and `projection`. Key L switches `light`, `shadows` and `ao` together between V3D-07's and V3D-06's at once (Sun and Environment properties; no reopen).

### 9.3 Cost (estimates; the bench measures, 10.3)

| Effect | Laptop (RTX 4090 Laptop, 1600 × 900) | VR at 90 Hz (11.1 ms; two views of about 2016 × 2240) | Switch |
| --- | --- | --- | --- |
| lower sun | 0 | 0 | `light`, L |
| terrain shadows, 4 splits to 1.5 km | 0.3 to 0.8 ms (the clipmap, about 250,000 vertices, drawn into each split's culled part) | 1 to 2 ms; directional shadow maps are rendered once a frame for both views | `shadows`, L |
| SSAO, half size | 0.3 to 0.6 ms | 2 to 4 ms (per view, about 6 times the pixels): likely off in VR | `ao`, L |
| real textures | same lookups as generated (Terrain3D samples per id either way); BC3 halves bandwidth against RGBA8 | | `--textures`, K |
| projection | a few ALU per steep pixel | small | `projection` |

**Measured** (1024 bench view, Xvfb, copy-bound, so differences are indicative): base 26.1 ms, +light 26.7, +shadows 28.7, +ao 30.1, all 30.8. VR costs: not measured.

## 10. Options, keys, status, bench

### 10.1 Options and keys

| Option | Meaning |
| --- | --- |
| `--textures real\|generated` | default real; generated: V3D-06's textures, tints, uv, detiling, rock bands, colour map, material features |
| `--texture-size 2048\|1024` | S (default 2048) |
| `--texture-compress bc3\|bc7\|none` | default bc3 (5.4) |
| `--look-v3d06 <list>` | 9.2 |
| `--texture-root <dir>` | read the assets from `<dir>` (absolute) instead of `res://assets/terrain/`; for the check's fallback run |

Refusals (exit 1): `--textures <v>: real or generated`, `--texture-size <v>: 2048 or 1024`, `--texture-compress <v>: bc3, bc7 or none`, the `--look-v3d06` text of 9.2. Key K: textures real or generated by reopening the world (as G and J; camera, look, M and J kept; the first switch to real packs, later ones reuse the arrays). Key L: 9.2. `HUD_KEYS` gains `, K textures, L light`. With `--flat-colours`, K does nothing (status note) and L still works.

### 10.2 Status lines

`textures: real, <n> assets at <S> (<format>), <MB> MB of files; built in <ms> ms`; `textures: generated (as V3D-06)`; the fallback line of 5.4; `look: V3D-06 for <items>` in the order light, shadows, ao, macro, projection (no line when none); `light: sun 210/39, shadows to 1500 m in 4 splits, SSAO` (r1: `210/30`; or the V3D-06 form). The real-texture line reads, as built, `textures: real, 15 assets at 2048 (bc3), 184 MB of files; built in <ms> ms`.

### 10.3 Bench (measurements only, no bounds)

```
UNMAPPED-TERRAIN-BENCH: textures: real <n> at <S> <format>; files <MB> MB read <ms> ms, decode <ms> ms (<r> resized), pack <ms> ms (<t> threads), compress <ms> ms, assets <ms> ms; video estimate <MB> MB; tints clamped <ids or none>
UNMAPPED-TERRAIN-BENCH: rock patches: 11 <p>%, 15 <p>%, 16 <p>% of rock-overlaid vertices
UNMAPPED-TERRAIN-BENCH: view effects: base <ms>, +light <ms>, +shadows <ms>, +ao <ms>, all <ms> (300 frames each, mean; max <ms>)
```

As built, the textures line also gives the total and the resident peak.

Headless: the first two. The README records 1024 and 2048 at S = 2048 and 1024, each compression, against `--textures generated`: load times, static memory, resident peak and video memory (sampled with `nvidia-smi --query-gpu=memory.used`, as V3D-06's table, since the renderer reports 0 on this driver), and the view-effects line.

## 11. Plain C++ contracts (`texture_set.hpp`, `look.hpp`)

| Name | Contract |
| --- | --- |
| `struct TextureSlot { int id; const char* asset; float uv_m; float detile_rot, detile_shift; }`; `TEXTURE_SLOTS` (17, by id; `asset` nullptr for 0 and 13) | 3.1 as built |
| `std::optional<Manifest> parse_manifest(std::string_view toml, std::string* error)` | 4.2; unknown keys and maps refused |
| `std::string manifest_problem(const Manifest&, const std::filesystem::path& root, bool hashes)` | first problem or empty: a slot's asset missing, a missing file, a byte count, (with `hashes`) a SHA-256, a size not square or unequal within an asset, a licence other than `CC0-1.0`, a source other than the two, the total over `budget_bytes` |
| `struct ImageHeader { int w, h, channels; bool jpeg; }`; `std::optional<ImageHeader> read_image_header(std::span<const std::uint8_t>)` | JPEG SOF0/SOF2 or PNG IHDR only |
| `std::vector<std::uint8_t> pack_albedo(...)`, `pack_normal(...)`, `upscale_tile(...)`, `mip_offset(S, k)` | 5.3 |
| `std::array<float, 3> tint_colour(mean_lin, biome_rgb, bool macro)` | 6 (float, rendering only) |
| `std::uint8_t macro_byte(seed, X_m, Z_m)`; `std::uint8_t rock_patch(seed, X_m, Z_m)` | 7.3, 8 |
| `struct Look7 { bool light = true, shadows = true, ao = true, macro = true, projection = true; }`; `parse_look_v3d06`, `restored_items_v3d06` | 9.2 |
| `SUN7_ELEVATION_DEG` **39** (r1 30), `SUN7_ENERGY` **0.83** (r1 1.05), `SHADOW_MAX_DISTANCE` 1500, `SHADOW_SPLITS` {0.1, 0.2, 0.5}, `SHADOW_NORMAL_BIAS` 2.0, `SSAO_RADIUS` 3.0, `SSAO_INTENSITY` 1.5, `SSAO_POWER` 1.5, `TINT_K` 0.25 (the default of `TINT_K_BY_ID`), `TINT_RHO_MIN` 0.5, `TINT_RHO_MAX` **6.0** (r1 2.0), `TINT_K_BY_ID`, `TINT_TARGET_BY_ID`, `TINT_GAIN_BY_ID`, `MACRO_GROUND_SPAN` 40, `MACRO_SHORT_SPAN` 14, `MACRO_HUE` 18, `ROCK_SPAN` 110, `ROCK_HUE` 40, `ROCK_SLOPE_KNEE` 1100, `UPLAND_SLOPE_LO` 100, `UPLAND_SLOPE_HI` 600, `MACRO_MID` **228** (r1 245), `ROCK_MID` 189, `ROCK_PATCH_T` **8000** (r1 6000); `MACRO_SPAN` is gone | 6 to 9 (as built) |
| as built: `macro_rgb(...)` in place of `std::uint8_t macro_byte(seed, X_m, Z_m)` | 7.3 as built |

## 12. Tests

### 12.1 Unit tests (`gdext-terrain-tests`, no Godot)

| Id | Test |
| --- | --- |
| U70 | the shipped manifest: parses; `manifest_problem(…, hashes = true)` is empty on `game/assets/terrain/` (every file present with its bytes and SHA-256; licence; sources; budget; no file over 50 MiB); every slot's asset in the manifest; the licence file's SHA-256 |
| U71 | every image file's header: square, a power of 2, equal within an asset and across assets (2048 at the chosen set); colour and normal 3 channels; JPEG or PNG |
| U72 | `pack_albedo` on hand images: level 0 bytes, height in alpha; level sizes and `mip_offset` equal Godot's layout for S = 4, 1024, 2048; box rounding |
| U73 | `pack_normal`: (128, 128, 255) with AO 255 stays (128, 128, 255) ± 1 at every level; AO 0 gives length 0.5 ± 1/127 by the shader's unpack; four different unit normals renormalised at level 1 (length within 1/127 of q/255); roughness in alpha; the test's own copy of 5.3 on a 64 × 64 random image, byte for byte |
| U74 | `upscale_tile`: factor 1 identity; ×8 of V3D-02's 256 tile continuous across the wrap; equal to the test's own copy |
| U75 | `rock_patch`: own copy at 64 points for seeds 0 and 42; ids only 11, 15, 16; shares over a 16 km square (11: 45 to 55 %) |
| U76 | `macro_byte`: own copy; range [236, 255]; mean over a 16 km square 245 ± 2. **As built:** `macro_rgb` against its own copy; it measures both means, `MACRO_MID` 228 on ground and `ROCK_MID` 189 on rock |
| U77 | `tint_colour`: Y(t) = Y(c) within 1e-4 unclamped; k = 0.25 hue; clamp at 0.5 and 2.0; macro divisor |
| U78 | options: `--textures`, `--texture-size`, `--texture-compress`, `--look-v3d06` (`all`, `light`, `ao,shadows`, repeats; refused empty, `Light`, `trees`, `ao,`); `Look7{}` all true; the constants of 11 |
| U79 | `TEXTURE_SLOTS`: 17 by id; 0 and 13 generated, the others real; uv > 0; detiling in [0, 1]; `parse_manifest` refuses a missing `sha256`, an unknown map and a duplicate asset |

### 12.2 Terrain check (`gdext-terrain-check`; additions)

Every existing run gains `--textures generated --look-v3d06 all` and passes unchanged (T1 to T53). New runs, all on `w512` (seed 49): `a` the default (real, 2048, bc3, every V3D-07 item); `b` `--texture-size 1024 --texture-compress none --no-trees`; `c` `--look-v3d06 all --no-trees`; `d` `--texture-root <scratch>/empty --no-trees` (a folder holding only a copy of the manifest, under the build tree); the refusals of 10.1; a headless `--bench` with the texture line. The detail checks T41 to T53 run in `a` with the check's own copies of 7.3 and 8 in place of the V3D-06 colour and rock rules. CI has the files (plain git checkout); `a` to `c` decode and pack, about 3 s each in release, so the check grows by about 15 s in `linux-gcc-release` and 30 s in `linux-gcc-debug` (to about 75 and 180 s; timeout 300 s; Windows CI runs release).

| Id | Check |
| --- | --- |
| T54 | 17 texture assets; every albedo and normal texture S × S with mipmaps and the mode's format (`FORMAT_DXT5`, `FORMAT_BPTC_RGBA`, `FORMAT_RGBA8`); no Terrain3D texture error on stderr |
| T55 | run `b`: every asset's albedo and normal image equal to the check's own call of `pack_albedo`/`pack_normal` on the same decoded sources, all levels, byte for byte; at 16 fixed texels per asset the check's own per-texel formula of 5.3 from the decoded maps; run `a`: level 0 decompressed against the packed bytes at 1,024 fixed texels, mean |Δ| ≤ 4 and max ≤ 64 per channel |
| T56 | asset properties per id: `uv_scale`, detiling, `normal_depth`, `ao_strength`, `roughness`; `albedo_color` equal to the check's own 6 within 1e-4; ids 0 and 13 the upscaled generated tiles |
| T57 | rock: the control's rock overlays equal the check's own `rock_patch` at 4,096 vertices and every coarse cell's `rock_variant`; boulder rock ids from it; under `--textures generated` V3D-04's bands (T25 unchanged) |
| T58 | colour map: land and shore vertices equal the check's own 7.3; river, lake and sea vertices V3D-06's bytes; under `look-v3d06 macro` V3D-06's map |
| T59 | `Sun` −Z within 1e-5 of `sun_direction(210, 30)`, energy 1.05; the shadow settings of 9.1; Terrain3D `cast_shadows` 1; every mesh asset, near node, boulder and marker node casting off; environment SSAO on with 9.1's values, SSIL off; material `projection_enabled` true, `macro_variation_enabled` and `dual_scaling_enabled` false; run `c` and `--look-v3d03 light`: V3D-06's values (shadows and SSAO off) |
| T60 | keys K (reopen, one Terrain3D node, camera kept, arrays not rebuilt the second time) and L (values toggled, no reopen) |
| T61 | status, HUD and bench lines of 10; the refusals |
| T62 | run `d`: generated textures and the fallback status line naming the first missing file |

**As built:**

- Runs `b` and `c` are one run: `--texture-size 1024 --texture-compress none --look-v3d06 all --no-trees`. It compares real textures byte for byte in V3D-06's light, colour map and material.
- T55's bound for compressed textures (mean ≤ 4, max ≤ 64) cannot hold for BC3 or BC7 on the noisy grass and rock normals (measured up to 25 mean and 119 max on normals, 6 mean on the grass colour). Built: albedo mean ≤ 8, normal mean ≤ 32, max ≤ 128 (a layout or channel error gives about 100 mean). `none` is compared byte for byte at every level.
- T57 and T58 at fine vertices use T43's own rule (the check's copies of 7.3 as built and 8). The boulders are checked to read the patched cells.
- V3D-06's ground-detail bench runs with real textures and also checks the texture and rock lines.
- T62's fallback names `Grass004/Grass004_2K-JPG_Color.jpg missing`.
- **Check time, missed:** 77 s in `linux-gcc-release` (56 s before; hoped about 75 s with 15 s more, so about 21 s more against the hoped-for 10 to 15), 75 s in `linux-clang-release`, 203 s in `linux-gcc-debug` (147 s before; estimate about 180 s). Within the 300 s timeout. Paul accepted the longer check after his flight.

### 12.3 Screenshots (the engineer judges from these)

```
X() { env -u WAYLAND_DISPLAY xvfb-run -a -s "-screen 0 1600x900x24" "$GODOT" --display-driver x11 --path "$B/game" res://viewer3d/terrain_preview.tscn -- "$@"; }
OUT=~/.cache/the-unmapped/out; W=$OUT/seed42-1024.db; D=$OUT/v3d07; OLD="--textures generated --look-v3d06 all"
for v in "rough 664 440" "foot 568 392" "calm 584 232"; do set -- $v
  for h in "2 -6" "20 -12" "300 -35"; do set -- $1 $2 $3 $h
    X $W --at $2 $3 --above $4 --heading 300 --pitch $5 $OLD --screenshot $D/v3d07-$1-$4-before.png
    X $W --at $2 $3 --above $4 --heading 300 --pitch $5      --screenshot $D/v3d07-$1-$4-after.png; done; done
X $W --at 312 328 --above 20 --heading 300 --pitch -5 $OLD --screenshot $D/v3d07-mount-20-before.png   # and -after without $OLD
X $W --at 312 328 --above 300 --heading 300 --pitch -20 $OLD --screenshot $D/v3d07-mount-300-before.png # and -after
X $W --at 602 609 --above 40 --heading 300 --pitch -25 $OLD --screenshot $D/v3d07-village-before.png     # and -after
X $W --at 512 700 --alt 2500 --pitch -35 $OLD --screenshot $D/v3d07-far-before.png                      # and -after
X $W --at 512 512 --alt 22000 --pitch -89 $OLD --screenshot $D/v3d07-top-before.png                     # and -after
X $W --at 800 380 --above 250 --heading 270 --pitch -15 --screenshot $D/v3d07-v3d02view-after.png
X $W --alt 30000 --pitch -10 --screenshot $D/v3d07-horizon-after.png
for i in light shadows ao; do X $W --at 568 392 --above 20 --heading 300 --pitch -12 --look-v3d06 $i --screenshot $D/v3d07-foot-20-no$i.png; done
X $W --at 568 392 --above 20 --heading 300 --pitch -12 --ground-detail off --no-boulders --screenshot $D/v3d07-foot-20-after-off.png
X $W --at 568 392 --above 20 --heading 300 --pitch -12 --ground-detail off --no-boulders $OLD --screenshot $D/v3d07-foot-20-before-off.png
X $W --bench; X $W $OLD --bench; X $OUT/seed42-2048.db --bench; X $OUT/seed42-2048.db $OLD --bench; X $W --texture-compress bc7 --bench
```

Spots are those Paul flew (V3D-06 15.3); the README records no heading for them, so all look 300° (west-north-west), with the sun (210°) from the left, the side light that shows relief best. Luma is (54r + 183g + 19b)/256; the ground region is rows 450 to 749 (all columns), which is ground in every view above but `top`; HUD rows 0 to 110 and the bottom 150 are excluded everywhere. σ9 is the standard deviation over the region of the luma after a 9 × 9 box blur (removes texture grain); C5 is the mean over the region's 32 × 32 blocks of the standard deviation of the luma after a 5 × 5 box blur.

| Id | Good means (record the before figure too) |
| --- | --- |
| V16 | relief at 20 m: σ9(`foot-20-after`) / σ9(`foot-20-after-off`) ≥ 1.5, and ≥ 1.3 × the same ratio of the `before` pair (V3D-06's look). Tune once: `normal_depth` 1.5, then report |
| V17 | relief from 300 m: C5(`rough-300-after`) / C5(`calm-300-after`) ≥ 1.5 (V3D-06's `before` ratio expected near 1). Tune once: shadows to 2,000 m, then report |
| V18 | shadows: in `foot-20-after` the share of region pixels darker than 0.6 × the region's median luma ≥ 3 % and ≥ 2 × that of `foot-20-noshadows`; no shadow acne (striped self-shadow on lit slopes) by eye |
| V19 | AO: region mean luma of `foot-20-after` 1 to 8 % below `foot-20-noao`; no bright halo round tree crowns or boulders by eye |
| V20 | light kept: `v3d02view-after` rows 120 to 300, columns 300 to 1,000, darkest decile ≥ 45 (V3D-04 L1); `top-after` mean luma within ±5 of `top-before` and at most 1 % of pixels with a channel at 255 (L2) |
| V21 | colour: in `top-*`, five 40 × 40 px windows chosen by the engineer on grassland, forest, heath, moor and alpine ground (from `seed42-1024.biomes.png`, recorded) each within ±10 % mean luma of before; hues natural by eye (no purple moor, no teal carr) |
| V22 | textures at 2 m and 20 m: each type reads as its ground; no visible grid of repeats at 20 m or 300 m; cliffs not smeared, projection seams not distracting (else projection off); rock in kilometre patches, no stripes; snow edges follow the rock |
| V23 | far view and horizon: `far-after` reads as the same land as `far-before`; `horizon-after` meets V3D-04 H1 |
| V24 | bench: load and memory recorded (10.3); the view-effects line at 1024 and 2048, each effect's cost noted against 9.3 (indicative under Xvfb) |

**Measured.** First build (r1 values): `$OUT/v3d07/`. Tuned build (r2 values): `$OUT/v3d07b/`, with head 5d05be4 as `*-before`, the round as `*-r4`, and `top-final`, `far-final`. Seed 42 at 1024, heading 300.

| Id | First build | Tuned build | Result |
| --- | --- | --- | --- |
| V16 | σ9 ratio at the foothill 1.17 (before 1.27): the view lay in the range's cast shadow | 1.45 | **missed** (wants ≥ 1.5 and ≥ 1.3 × before) |
| V17 | C5 rough/calm 1.23 (before 0.93) | 0.89 (grass blocks only 1.05 -> 0.85; 1.07 with `--look-v3d06 macro`, so the sun is neutral and the macro's brightness patches lower the figure; the calm view also gains contrast from the brightened steppe) | **missed** (wants ≥ 1.5) |
| V18 | failed at the foothill (cast shadow) | not measured | missed in the first build |
| V19 | SSAO darkens by 0.5 % | not measured | **missed** in the first build (wants 1 to 8 %) |
| V20 | top mean luma 59.7 against 59.9 | 59.8 against 59.8 | mean held; darkest decile and saturated share not measured |
| V21 | grassland −5 %, forest −3 %, alpine −8 %, heath −21 %, moor −14 % | grassland −5 %, forest −7 %, carr −10 %, heath −4 %, moor −6 %, fen −4 %, marsh −4 %, steppe −3 %, **alpine −13 %** (snow and scree mixed) | **alpine missed**; the others within ±10 %; hues natural (forests brown-green, steppe grey-brown) |
| V22 | each type reads as its ground at 2 m; no grid of repeats seen at 20 m or 300 m; rock in kilometre patches, no stripes; no projection seams seen | answered by `macro_rgb`; judged by eye in the round | **missed by Paul's flight** of the first build (repetition obvious from a distance; mountains one colour); tuned build awaits his judgement |
| V23 | not measured | not measured | |
| V24 | recorded (5.4, 9.3) | frame cost and video memory unchanged | met |

Memory: resident peak during the build 1.9 to 2.3 GB; static memory after it unchanged (773 against 771 MB at 1024; 1,307 MB against 1,126 at 2048). `none` holds 761 MB of layers, BC3 190 MB. GPU memory at 1024 peaks at 1,397 MiB against 714 MiB with `--textures generated --look-v3d06 all` (the layers, Terrain3D's arrays and the shadow atlas).

### 12.4 By hand on a GPU (Paul)

| Id | Look for |
| --- | --- |
| G33 | at walking height over each biome the ground looks like real ground of that kind; nothing "generic"; rock without stripes |
| G34 | from 300 m the rough patches and foothills read as rough; terraces of towns visible |
| G35 | flying at 200 m/s: shadows do not crawl or pop at the split edges (150, 300, 750 m) or at 1.5 km |
| G36 | 60 frames per second held at the display with everything on; K and L work |

Paul's flight of the first build: G33 met close up ("much better"); G34 missed (repeats from afar, mountains one colour); G35 and G36 not reported. The tuned build is not yet flown.

## 13. Invariants

1. The preview opens `world.db` read-only and writes nothing but `--screenshot`'s file; nothing is written under `game/` (no `.import`, no `uid`) by the preview, the editor's scan or the checks.
2. `--textures generated --look-v3d06 all` gives V3D-06's preview but for the HUD key line and the status lines; with `--ground-detail off --no-boulders` added, V3D-05's; `--flat-colours --no-trees --look-v3d03 all --ground-detail off --no-boulders --no-markers` gives V3D-01's look.
3. Placement, the far tier, near cells, the height field, pads, markers and boulder positions are V3D-06's bit for bit in every mode; only the rock id of boulders follows the rock rule.
4. Every control value keeps V3D-06's invariant 6; rock overlays are 11, 15 or 16.
5. The packed textures are a pure function of the source files and S (integer); every asset of a run has one size and format.
6. The committed files are byte-identical to the published ones named in the manifest.

## 14. Determinism and CI

Packing, upscaling, macro bytes and rock patches are integer arithmetic (`isqrt64`, `fdiv` written out, V3D-06's `noise_octave`); the checks compare them byte for byte. Decoding (Godot's JPEG decoder), compression, the tint, the light and every effect are rendering only, compared with tolerances. Nothing reaches a world file. CI: no workflow change; the repository grows by the asset set (110 to 195 MB) and every job's shallow checkout downloads it once a run; `gdext-linux` and `gdext-windows` run U70 to U79 and the new check runs.

## 15. To verify (engineer, before building on it)

| Id | Assumed | If false |
| --- | --- | --- |
| W38 | `FileAccess` reads `res://assets/terrain/...` through the run copy's link although the folder has `.gdignore`, and `--headless --import` writes nothing there | read the absolute path of the source folder (`ProjectSettings::globalize_path`) |
| W39 | `Image::load_jpg_from_buffer` decodes a 2K colour map in about 20 ms on the laptop | over 2 s in all: report; vendoring a decoder for the workers is a build-engineer change for a later stage |
| W40 | `Image::compress(COMPRESS_S3TC)` (and `COMPRESS_BPTC`) work in the editor binary, headless too, in about 1 s for 34 2K images | headless: `none` in the check runs with the expected format adjusted; drawn: the cache of 5.2 |
| W41 | Terrain3D builds its arrays from compressed, mipmapped `ImageTexture`s made in code (T54) | `none` (RGBA8), with the video memory of 5.4 |
| W42 | headless, `ImageTexture::get_image` returns the compressed or RGBA8 image set (T55) | T55 compares the images kept by the scene before upload |
| W43 | projection's 45° snapping shows no distracting seams on real rock (V22) | projection off (one constant) |
| W44 | terrain shadows show no acne with `shadow_normal_bias` 2.0 at 30° | raise to 3.0, then `shadow_bias` 0.2 |
| W45 | Godot's `ssao_radius` is in world metres | scale to the measured unit |
| W46 | every chosen asset has 2K JPEG colour, `nor_gl`, roughness and displacement files (AO where listed); every ambientCG zip holds `NormalGL` | another asset of 3.1's rule; a DirectX normal is not converted in this stage |
| W47 | the set fits 200 MB | 3.2's fallback order |

**Results:** W38 to W42 hold (decode about 32 ms a 2K file, 1.9 s for 60; S3TC compression works headless in 0.24 s; Terrain3D accepts compressed mipmapped `ImageTexture`s with no error; headless `get_image` returns the images). W43: no seam seen on the cliff views. W44: no acne seen. W45: not measured. W46: holds (every Poly Haven set has `nor_gl`, every ambientCG zip `NormalGL`). W47: holds only without the AO maps (226 MB with them).

## 16. Questions for Paul (interim readings in force until he decides)

| Id | Question | Recommendation (interim) |
| --- | --- | --- |
| Q-V3D-07-1 | Resolution and budget: 2K JPEG as published (110 to 195 MB, budget 200 MB), or 1K PNG (72 to 129 MB, blurrier at the feet and in VR) | 2K JPEG within 200 MB |
| Q-V3D-07-2 | Colour against the 2D map: the map's brightness per biome with natural hues a quarter towards the map's (6); or natural colours only (the far view loses the map's pattern); or V3D-02's full tint (purple moor, teal carr) | brightness matched, hue 25 % towards the map |
| Q-V3D-07-3 | Shadows: terrain shadows to 1.5 km in 4 splits (0.3 to 0.8 ms here, 1 to 2 ms in VR), vegetation casting none; or no shadows | on, terrain only |
| Q-V3D-07-4 | Sun elevation: 30° (relief reads; mountains throw longer shadows), 35°, or keep 45°; azimuth 210° kept | 30° |

All four were decided by Paul on 2026-11-28 as recommended. After his flight he changed Q-V3D-07-4 (raise the sun: built at 39°), kept BC3 and accepted the longer check.

No `proposals.md` entry: nothing here touches the design or the world file; the sources and the repository rule are Paul's decisions of 2026-11-28.

## 17. Open after this stage

1. Paul's judgement of the tuned build (repetition from afar, mountain colour, the 39° sun).
2. Relief contrast: V16 (1.45 against 1.5) and V17 (0.89 against 1.5) are missed. Levers not yet tried: `normal_depth` 1.5, shadows to 2,000 m.
3. Alpine brightness from 22 km: −13 % against ±10 % (V21).
4. SSAO is nearly invisible (0.5 % against 1 to 8 %, V19); its values were not retuned.
5. V18, V20's decile and saturation, V23 and W45: not measured.
6. AO maps are not in the set; adding them needs room in the 200 MB budget.
7. Exporting the game needs its own import decision for `game/assets/` (4.4).
8. Water shading, carved rivers and fog stay for later stages.

## Revision notes

- r1 (2026-11-28): first draft for Paul's approval.
- r2 (2026-11-28): as built and tuned. The set with seven substitutions and no AO maps (184.1 MB); BC3 kept; `TINT_RHO_MAX` 6.0 with per-id k, targets and gains; `ROCK_PATCH_T` 8000; `macro_rgb` in place of `macro_byte` with its constants; sun 39° at 0.83; the check's merged run and T55's bounds; measured figures, with V16, V17, V19, V21 (alpine) and the check time marked missed; results of W38 to W47; "Open after this stage".
