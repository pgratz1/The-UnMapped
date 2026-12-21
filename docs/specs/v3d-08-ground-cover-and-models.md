# V3D-08 Ground cover and real models

Status: **r4, 2026-11-29, as built and tuned twice.** Paul flew the first tuned build on 2026-11-29; the second tuning round answers that flight. Q-V3D-08-9 is closed by his ruling of 2026-11-29: no WOODLAND texture is used (20). Sections marked **(r4)** describe the second round; V3D-09 later replaced most WOODLAND trees and met the draw-call budget at the 1024 forest view (its spec, 8.3). r3's text follows. "As built" notes below state what exists; where a figure was not recorded, the text says "not measured". The record is `gdext/README.md`, "Real models and ground cover", the manifest `game/assets/vegetation/manifest.toml` and the V3D-08 entry of `docs/design/proposals.md`. r2 was **approved by Paul on 2026-11-28 with the recommendations of Q-V3D-08-1 to 6 accepted**; on Q-V3D-08-6 Paul read the mod's description on 2026-11-28 and reports that the textures appear to be free to use as well, so the engineer may keep the author's bark and foliage textures (manifest `textures = "author"`, with Paul's reading and date recorded) and falls back to CC0 maps for any texture whose files or names point to Skyrim or another author (r2: WOODLAND becomes a named source for seven model sets, 7.6). Eighth stage of the 3D terrain viewer track (`docs/handoff-3d-terrain-viewer.md`), on top of V3D-01 r3 to V3D-06 r2 and V3D-07 r1 as built ("V3D-0n m" refers to their sections; "README" is `gdext/README.md`, "Terrain preview"). It answers Paul's judgement of V3D-07: close up the ground looks much better, but bare textures repeat from a distance, nothing breaks up the surface, and the generated trees, shrubs, snags and boulders look cartoonish against photo ground. Sources: **CC0 from Poly Haven first and ambientCG second** (V3D-07, Paul 2026-11-28), and, for exactly seven tree and shrub model sets, **WOODLAND - Flora Overhaul** under its author's open-permissions statement, which Paul read on 2026-11-28 (7.6). Quaternius and Kenney are CC0 but low-poly, which is the look to leave. Nothing else comes from WOODLAND, and nothing comes from any other Skyrim mod.

**No world change.** The stage reads `world.db` and writes nothing to it or to the source tree at run time. `GENERATOR_VERSION`, the schema, every golden file and `world-hashes.sh` are unchanged; nothing under `worldgen/`, `tools/worldgen-cli/` or `game/data/` changes; Terrain3D is not edited. Added: model and cover files with their manifest under `game/assets/vegetation/`. Every position, yaw, scale, tint and count of trees, shrubs, reeds, snags and boulders is V3D-07's bit for bit; this stage changes what is drawn at each instance and adds a new, keyed ground-cover tier. Owner: viewer engineer.

**Not in this stage:** towns, houses and site models (P6); roads; carved rivers and water shading; animals; wind animation (the cover shader has no sway; a later stage may add it); seasons; reeds (no CC0 reed scan exists, review 1: the placeholder reeds stay); VR itself (costs are stated for it, 10); exporting the project; the 2D viewer.

## 1. Purpose

Two things. **Ground cover**: grass tufts, dry grass, ferns, leaf litter, twigs and small stones, per ground type, placed in 2 m tiles by a keyed draw, in small cells around the camera, dense at walking height and thinned and shrunk to nothing between 48 m and 80 m, so the ground's texture repeat is broken where it shows and no edge is seen. **Real models**: scanned CC0 trees, shrubs, snags and boulders, and WOODLAND's conifers, aspen and shrubs where they fit, replace the generated meshes, several species per kind chosen per instance by a keyed draw, each with four levels of detail, the last an impostor of two crossed cards, so the far tier (up to 2,000,000 instances on Terrain3D's instancer) stays as cheap as V3D-02's 8 to 14 triangle LOD 1. `--look-v3d07` restores V3D-07's preview item by item.

## 2. Parts

| Area | Files | Contents |
| --- | --- | --- |
| cover (plain C++, no Godot types) | new `gdext/src/terrain/cover.hpp`, `.cpp` | cover kinds and densities (4), `cover_ground_at`, `cover_candidates`, `cover_buffer` (5) |
| species (plain C++) | new `species.hpp`, `.cpp` | the species table, `species_of` (6.3), the model manifest parser and checks (7.2), `pack_foliage` with coverage-kept mipmaps (7.4) |
| near cells (plain C++) | `near_cells.*` | a second `NearCells` with its own `NearParams` for cover (5.4); no change to the vegetation one |
| look | `look.*` | `Look8`, `parse_look_v3d07` (9) |
| scene | `terrain_preview.*`, new `terrain_preview_models.cpp`, `terrain_preview_cover.cpp` | model loading, materials, mesh assets, near nodes, cover nodes and shader, options, keys, status, bench |
| prep (manual, not run by the build) | new `gdext/src/terrain/model_prep.cpp` in the extension | `--prep-models` mode of the preview scene (7.3) |
| check | new `terrain_check_models.cpp`, `terrain_check_cover.cpp`; `terrain_check.cmake` | T63 to T76 (12.2) |
| unit tests | new `gdext/tests/cover_test.cpp`, `species_test.cpp` | U80 to U93 (12.1) |
| assets | new `game/assets/vegetation/` | species and cover folders, `manifest.toml`, `LICENSE-CC0-1.0.txt`, `.gdignore` (7) |
| docs | README; `game/README.md` | options, keys, checks, bench, the prep run, the assets folder |

**As built:**

- `species` also holds `species_weights`, `species_draw` (6.2), `model_tint` and `summer_foliage` (6.4). `cover` also holds `cover_keep`, `build_cover_grid` and `cover_params`; `COVER_TARGET_M` is in `cover.hpp`.
- `NearParams` gained `cell_m` and `visible_max` (the vegetation's values by default); `build_near_grid` gained an `above` margin.
- `model_prep.cpp` is not built. The prep is a set of Blender and Python scripts in `gdext/tools/vegetation_prep/` (7.3); `--prep-models` is refused with a pointer to them.
- The checks are in `terrain_check_models.cpp`; there is no `terrain_check_cover.cpp`.
- Unit tests U80 to U94 (U94 added: `summer_foliage`).

## 3. What is drawn where

| Kind (V3D-02 mesh id) | Tier | V3D-07 | V3D-08 |
| --- | --- | --- | --- |
| 0 broadleaf, 1 conifer | far (Terrain3D) and near | generated, 2 LODs | real species (6.1), LOD 0 to 3 |
| 2 shrub | near to 1,000 m | generated lobes | real species, LOD 0 to 2 |
| 3 reed clump | near to 800 m | generated | unchanged (no CC0 reed) |
| 4 snag | far and near | generated | real species, LOD 0 to 3 |
| boulders (V3D-06) | near | 3 generated meshes | real rock species, LOD 0 to 2 |
| ground cover | new cover tier, within 128 m | none | 6 cover kinds (4) |

As built: trees and snags have LOD 0, LOD 1 and the impostor as LOD 2 (6.3); shrubs LOD 0, 1 and the impostor; rocks LOD 0 to 2. Snags are fallen trunks.

## 4. Ground cover

### 4.1 Kinds and densities

Expected count per 2 m tile (4 m²) in Q8 (256 = one per tile = 0.25 per m²), per ground type (V3D-02 3.1 ids). Density per m² in brackets.

| Ground type | c0 grass tuft | c1 dry grass | c2 fern | c3 leaf litter | c4 twigs | c5 stones |
| --- | --- | --- | --- | --- | --- | --- |
| 1 grassland | 2560 (2.5) | 0 | 0 | 0 | 0 | 26 (0.025) |
| 2 forest floor | 205 (0.2) | 0 | 307 (0.3) | 1024 (1.0) | 154 (0.15) | 51 (0.05) |
| 3 carr | 410 (0.4) | 0 | 614 (0.6) | 614 (0.6) | 102 (0.1) | 0 |
| 4 marsh | 1536 (1.5) | 0 | 0 | 0 | 0 | 0 |
| 5 fen | 1229 (1.2) | 0 | 0 | 0 | 0 | 0 |
| 6 steppe | 0 | 1843 (1.8) | 0 | 0 | 0 | 102 (0.1) |
| 7 heath | 410 (0.4) | 410 (0.4) | 0 | 0 | 51 (0.05) | 205 (0.2) |
| 8 moor | 1229 (1.2) | 0 | 102 (0.1) | 0 | 0 | 205 (0.2) |
| 9 scree | 102 (0.1) | 0 | 0 | 0 | 0 | 1024 (1.0) |
| 10 waste | 0 | 205 (0.2) | 0 | 0 | 102 (0.1) | 307 (0.3) |
| 0, 11 to 16 | 0 | 0 | 0 | 0 | 0 | 0 |

**As built:** grassland's c0 is **1536** (1.5 per m²), lowered from 2560 in the tuning round; the other values are as the table.

**(r4) Second tuning round: grass taller, denser and in patches.** Grassland's c0 is back to **2560**. `COVER_TARGET_M` is 0.8 m for grass (c0) and 0.7 m for dry grass (c1); the full row is 0.8, 0.7, 0.8, 0.6, 0.8, 0.25 m for c0 to c5. A seeded patch field `cover_patch` acts on c0 and c1: value noise on lattices of 18 m and 6 m, weights 0.7 and 0.3, stretched × 2.4 about its middle. Its value p (0 to 1000) gives:

| p | count factor (per mille) |
| --- | --- |
| below 150 | 0 (bare) |
| 150 to 350 | rising to 600 (thin) |
| 350 to 650 | 600 to 1,300 (sward) |
| 650 to 1,000 | up to 2,600 (thick stands) |

The size factor runs from 600 to 1,600 per mille with p. Tested by U95.

`COVER_DENSITY` in `cover.cpp`; tuned once against A1 and A8 (15), then reported. Marsh and fen use the grass tuft as a sedge stand-in (no sedge scan). Each kind has a size range (per mille of the model's own size, 10 bits as V3D-02 6.4): c0, c1 600 to 1,400; c2 700 to 1,300; c3, c4 800 to 1,200; c5 400 to 1,600.

### 4.2 Modifiers (integer, per mille)

`cover_ground_at(X, Z)` gives, at the nearest fine vertex (round half up; the coarse cell with `--ground-detail off`): base id b, overlay id o, blend w (0 to 255), painted p, water flag, slope g (the larger of |Δh| to the four neighbours, in cm per m, from the field), V3D-06's rough weight R and mountain weight mw (0 to 1000, bilinear on the coarse factor fields as detail does) and `pad_calm` c (0 to 1000, 1000 = full calm). It reads only what `detail` already computes and keeps; it computes nothing new about the ground. **As built:** the cover reads the fine control kept from the import (shared bytes; at 2048 this keeps 256 MB of the control image resident). R and mw are the coarse cell's values, not bilinear.

```
none if: b not in 1..10, p > 0, water != 0, E <= 0, (o in {11,12,15,16} and w >= 128 and kind != c5)
fs  = clamp(1000 - (g - 47) * 1000 / 37, 0, 1000)            full up to 25 deg (tan 0.47), none from 40 deg (tan 0.84)
fo  = o in {12} ? (255 - w) * 1000 / 255 : 1000               snow thins every kind
fr  = kind == c5 ? 1000 + 2 * R : 1000 - R / 2                rough patches: more stones, less grass
fp  = 1000 - c                                                 none on a pad's calm core
e   = base_q8 * fs / 1000 * fo / 1000 * fr / 1000 * fp / 1000  (uint32, each step truncated)
```

### 4.3 Placement (normative)

Tiles of 2 m in world metres: u = (X + 8N) div 2, v = (Z + 8N) div 2 (non-negative), tile centre X = 2u + 1 − 8N. `mix64` is V3D-02 6.4's.

```
gkey     = mix64(seed ^ 0x7633642D67636F76)                        ("v3d-gcov")
ht(u, v) = mix64(gkey ^ ((uint64(u) << 32) | uint64(v)))
per kind j = 0..5 in order: hc = mix64(ht + 64*j); count = (e >> 8) + ((hc & 0xFF) < (e & 0xFF) ? 1 : 0)
for k in 0..count-1:
  h   = mix64(ht + 64*j + 1 + k)
  jx  = float(2*(mix64(h ^ 0x6A09E667F3BCC909) >> 57) + 1) / 128 - 1     (128 steps of 1/64 m over [-0.992, 0.992])
  jz  = the same with 0xBB67AE8584CAA73B
  X   = 2u + 1 - 8N + jx;  Z = 2v + 1 - 8N + jz;  drop if outside [-8N, 8N - 16]
  yaw = (h >> 20) & 0x3FF;  sc = smin + ((smax - smin)*((h >> 30) & 0x3FF) + 511) / 1023;  tint = (h >> 40) & 0xFF
  fade= (h >> 48) & 0xFF                                                   (the instance's place in the thinning, 5.3)
  Y   = ground_low(X, Z) on the field (V3D-06), minus 0.05 m
```

The modifiers of 4.2 are evaluated once per tile at its centre, so e and the whole draw are a pure function of (world, seed, options that change the ground, tile). Order: tiles row-major (v, then u), kinds, k. The key's constant is new; no V3D-02 or V3D-06 key is reused, so nothing placed before moves.

## 5. The cover tier

### 5.1 Cells and fill

Cover cells are 32 m (16 × 16 tiles), on their own grid, managed by a second `NearCells` (V3D-03 6) with `CoverParams { radius 128, hysteresis 32, max_in_flight 4, max_attach_cells 4, max_drop_cells 16, max_attach_instances 16384 }`. The box is the cell's square from `bot` − 1 m to `top` + 2 m of the field. The distance d and its rules are V3D-03 6.1 and 6.2 unchanged; `in_view` too. Workers run `cover_candidates` and `cover_buffer` (no Godot call), exactly as V3D-03 7.1 does for vegetation, in the same per-frame order after it.

| Quantity | Value |
| --- | --- |
| cells wanted at ground level, held at most | (π·128² + 4·128·32 + 32²)/32² = 67; with R + H: 100 |
| instances in a 32 m cell, densest (grassland, 2.55 per m²) | about 2,600 |
| held at most, all grassland | about 260,000 (16.6 MB of buffers at 64 bytes) |
| drawn (within 80 m), all grassland | about 51,000 |
| lead before a cell can be drawn | 128 − 80 − 16 (half a cell) = 32 m: 6 s walking at 5 m/s, 0.16 s at 200 m/s |

At 200 m/s near the ground cells arrive late (counted by `late`); the textures are there, so the ground is bare for a moment, never wrong. From 300 m up no cell is wanted (dy), so air views draw no cover at all.

### 5.2 Nodes

Per filled cell and cover kind with instances: one `MultiMeshInstance3D` named `c<q>k<kind>` under a `Node3D` `GroundCover`, `custom_aabb` the box, visibility range [0, 96 m] (80 + half the cell's diagonal), fade disabled (the shader fades), `cast_shadow` off, the kind's LOD 0 mesh within 24 m and LOD 1 from 24 m (two multimeshes per kind; ranges [0, 24], [24, 96]). Buffer: 16 floats per instance as V3D-03 7.2, then `INSTANCE_CUSTOM` = (fade / 255, tint / 255, 0, 0) (`use_custom_data` true; 20 floats per instance).

### 5.3 Fading without an edge (`COVER_SHADER`, a string in `terrain_preview_cover.cpp`)

A `ShaderMaterial` per cover kind, its code a constant string compiled at run time (no shader file in `game/`). Distance d from the camera to the instance origin (`MODEL_MATRIX[3]`, world space):

```
keep  = clamp((COVER_END - d) / (COVER_END - COVER_FULL), 0, 1)      COVER_FULL 48 m, COVER_END 80 m
cut   = INSTANCE_CUSTOM.x                                             the instance's fade value, uniform in [0, 1)
s     = clamp((keep - cut) * 8.0, 0, 1)                               shrinks over its own last 1/8 of the ring
VERTEX *= s; and s == 0 moves the vertex behind the far plane (no fragment)
```

So density falls linearly from 100 % at 48 m to 0 at 80 m, and each tuft shrinks to nothing rather than popping. Colour: the kind's albedo × `albedo_tint`, a uniform per ground type set so that a kind's mean colour on a ground type equals that type's tinted texture mean (V3D-07 6, t) times `COVER_LIFT` (1.10 for grass and fern, 1.0 otherwise), times (0.9 + 0.2·INSTANCE_CUSTOM.y). The cover blends into the ground it stands on at the end of the ring. Alpha scissor at 0.5, cull disabled, roughness from the texture, no `discard` path other than the scissor.

**As built (after the tuning round):** with the colours above the tufts vanished into the grass (A1 18 %). Now:

- Each instance's colour carries the ground's tint for its kind (per instance, not a per-type uniform). `COVER_LIFT` **1.15** on grass and fern (spec 1.10). Tint spread **0.8 + 0.4·t** (spec 0.9 + 0.2·t), jittered yellow-green.
- The shader uses the authored normal on both faces and bends it up by `up_bend`: 1 for grass, fern and litter, 0.3 for twigs, 0 for stones. (A cull-disabled back face is lit from below otherwise: Godot flips a back face's normal.)
- Grass darkens towards its root (`base_dark` 0.75). Each instance is stretched by up to 35 % and leant by up to 35 % of its height, from hashes of its custom data. Specular 0.2.
- `COVER_TARGET_M` 0.6 m for grass.

### 5.4 Cover models

Each cover kind is a small clump: c0 and c1 a tuft of 6 to 12 alpha-tested blade cards (LOD 0 ≤ 48 triangles, LOD 1 ≤ 12, about 0.5 × 0.5 × 0.4 m before scale), c2 a fern of 8 to 16 frond cards (≤ 96, ≤ 24), c3 a flat litter card of 2 to 4 crossed quads lying on the ground (≤ 8, ≤ 4), c4 a twig or branch (≤ 120, ≤ 24, opaque), c5 a stone (≤ 80, ≤ 16, opaque). Sources: c0 from Poly Haven `grass_medium_01`, c1 `grass_medium_02` (tinted dry), c2 `fern_02`, c3 cards cut from an ambientCG leaf-set atlas (W51), c4 `dry_branches_medium_01`, c5 `stone_01`; each decimated by the prep run (7.3). A source that fails 7.1's viewing rule is replaced from the same two sources and recorded as a `[[substitution]]`.

**As built** (triangles from the manifest, LOD 0 / LOD 1):

| Kind | Asset | How it is made | Triangles |
| --- | --- | --- | --- |
| c0 grass tuft | PH `grass_medium_01`, clumps mid_a, large_b, mid_b, tall_a | **clump cards:** each clump baked once from the side, crisp, into a 2 × 2 atlas at one common scale; one card per clump at its own size, yaw, offset and lean; seed heads cut by `drop_dark` | 10 / 4 |
| c1 dry grass | PH `grass_medium_02`, clumps e, d, c, b | as c0 | 10 / 4 |
| c2 fern | PH `fern_02`, clump b | its top view on a 6 × 6 grid that rises from the centre and droops at the edge | 72 / 18 |
| c3 leaf litter | aCG `LeafSet009` (`leafset009`) | an atlas on flat cards | 6 / 2 |
| c4 twigs | PH `dry_branches_medium_01` | decimated | 117 / 23 |
| c5 stones | PH `stone_01` | decimated | 80 / 16 |

The first build baked one 15 cm clump as the average of four sides onto four crossed, tilted cards; it read as a carpet of stiff pyramids. The manifest's `[[substitution]]` rows c0 to c2 record the change. W51 holds (LeafSet009).

## 6. Real models

### 6.1 Species (first set; Q-V3D-08-2)

WL = WOODLAND (7.6). A WL slot's "fallback" column is the Poly Haven species used when its conversion fails (7.6) or when Paul withdraws the source; PH slots keep a second choice for the viewing rule (7.1). Conifers and the listed shrubs come from WOODLAND where they fit: boreal and upland forest, the alpine edge, heath and moor. Broadleaf trees of the lowlands, snags, rocks and cover come from Poly Haven.

| Slot | Kind | Species (first choice) | Second choice or fallback | Height target (m, at scale 1000) | Fits |
| --- | --- | --- | --- | --- | --- |
| 0 | broadleaf | PH `tree_small_02` | best PH broadleaf by 7.1 | 12 | lowland types 1 to 5 |
| 1 | broadleaf (aspen) | WL Aspen | slot 0's tree | 14 | uplands and cold forest, 6 to 9 |
| 2 | conifer (spruce) | WL Spruces | PH `fir_tree_01` | 18 | all with conifer |
| 3 | conifer (pine) | PH `pine_tree_01` | | 15 | dry uplands, 6 to 8 |
| 4 | conifer (young spruce) | WL Small spruces | PH `fir_sapling_medium` | 4 | moor, scree, tree line |
| 5 | shrub | PH `shrub_01` | `shrub_02` | 1.6 | grassland, forest, steppe |
| 6 | shrub (juniper) | WL Juniper | PH `shrub_03` | 1.5 | heath, moor, scree, waste |
| 7 | shrub (low) | PH `shrub_sorrel_01` | `nettle_plant` | 0.8 | forest, carr, marsh, fen |
| 8 | snag | PH `dead_tree_trunk` | | 7 | waste |
| 9 | snag | PH `dead_tree_trunk_02` | `tree_stump_01` | 5 | waste |
| 10 | rock | PH `boulder_01` | `rock_07` | diameter 1.0 | 9, 11, 15, 16, alpine |
| 11 | rock (mossy) | PH `rock_moss_set_01` | `rock_moss_set_02` | diameter 1.0 | 1 to 8 |
| 12 | rock (arid) | PH `namaqualand_boulder_02` | `_03` to `_06` | diameter 1.0 | 6, 10 |
| 13 | conifer (small pine) | WL Small pines | PH `pine_sapling_medium` | 3.5 | heath, moor, scree |
| 14 | shrub (dwarf pine) | WL Pine shrubs | PH `shrub_04` | 1.2 | moor, scree, alpine edge |
| 15 | shrub (snowberry) | WL Snowberry | PH `shrub_02` | 1.0 | forest and grassland edges |

**As built.** No Poly Haven tree or shrub is used. Poly Haven's trees are scans with every leaf or needle modelled (`tree_small_02` 2.1 M triangles, `pine_tree_01` 17 M, `fir_tree_01` 7.9 M, the saplings 2.3 M and 9.8 M); no decimation brings them to 24,000 with their outline (the prep's impostor of `tree_small_02` was an empty trunk). Its "shrubs" are 6 to 40 cm herbs and ground covers. Poly Haven has no standing dead tree. The trees and shrubs all come from WOODLAND's sets.

| Slot | Kind | As built (source) | Note |
| --- | --- | --- | --- |
| 0 | broadleaf | none | drawn by slot 1 (`species_draw`, 6.2) |
| 1 | broadleaf (aspen) | `wl_aspen` (WL Aspen, `treeaspen01`) | **stands for every broadleaf**; leaves turned summer green at load (6.4) |
| 2 | conifer (spruce) | `wl_spruce` (WL Spruces, `treepineforest01`) | |
| 3 | conifer (pine) | none | drawn by slots 2, 4 and 13 |
| 4 | conifer (young spruce) | `wl_small_spruce` (WL Small spruces, `treepineforest03`) | |
| 5 | shrub | none | `shrub_01` is a 0.4 m ground cover, `shrub_02` a 6 m wide sprawl; drawn by 6 and 14 |
| 6 | shrub (juniper) | `wl_juniper` (WL Juniper, `florajuniper01`) | also draws forest-floor shrubs |
| 7 | shrub (low) | none | sorrel and nettle are herbs; drawn by 6 and 14 |
| 8 | snag | PH `dead_tree_trunk` | a **fallen trunk**, scaled by its length to 7 m |
| 9 | snag | PH `dead_tree_trunk_02` | a fallen trunk, 5 m; `tree_stump_01` would be a 5 m wide stump |
| 10 | rock | PH `boulder_01` | |
| 11 | rock (mossy) | PH `rock_moss_set_01` (rock 02) | |
| 12 | rock (arid) | PH `namaqualand_boulder_02` | |
| 13 | conifer (small pine) | `wl_small_pine` (WL Small pines, `dlc1treepineshortheavysnow` with the unsnowed `treepineforestbranchcomp01` atlas) | |
| 14 | shrub (dwarf pine) | `wl_pine_shrub` (WL Pine shrubs, `pineshrub01`) | a young pine at 1.2 m; `pineshrub02` is a tall pine with two saplings |
| 15 | shrub (snowberry) | none (**dropped** in the tuning round) | its atlas is dark stems and red berries: every bush drew as a dark purple-black blob |

Every change has a `[[substitution]]` row in the manifest. The Poly Haven fallbacks of the WOODLAND slots are not committed (they fail 7.1 as above). `SPECIES` keeps 16 slots.

**(r4)** The WOODLAND slots keep the mod's model geometry only. Their foliage atlases are rendered from CC0 Poly Haven trees into the atlas regions the cards' UVs already use (7.6): spruce and young spruce from `fir_sapling`, small pine, dwarf pine and juniper from `pine_tree_01`, aspen from `tree_small_02`. Bark is CC0 (`pine_bark`, `bark_willow`); the juniper takes `pine_bark`. The glb files are unchanged.

**(r4) Species by place** (`species_draw_at`, U96). Each tree or shrub instance carries its cell's place (elevation, north-facing gradient, steepness, fresh water within three cells, poor timber) and the hash of its stand: the nearest seeded site of a jittered 288 m grid. Trees draw from every tree slot with a mesh, across kinds (a broadleaf instance may be a spruce):

| Term | Value (per mille of the conifer share) |
| --- | --- |
| start | 300 for a broadleaf instance, 700 for a conifer instance |
| altitude | + 450 from 200 m to 800 m |
| north slope | + 250 |
| fresh water near | − 500 (aspen along rivers) |
| clamp | 30 to 970 |

Within the conifers the ground's weights of 6.2 apply, the small pine × (1 + 4 max(poor, steep)). Shrubs: juniper × (1 + 3 max(poor, steep)), dwarf pine × (1 + 2 altitude + 2 steep). The stand draws one dominant slot with these weights and multiplies it by `STAND_DOMINANCE` 8, so one species holds most of a stand. Positions, counts, scales and tints are unchanged. Only the slot changes, so the far tier's mesh ids and the near sets change.

Height targets: the model is scaled once at load so its bounding height (rocks: the mean of its three extents) equals the target; V3D-02's per-instance scale (or V3D-06's boulder diameter) then multiplies it. So a tree's size distribution is V3D-02's. The near cell's box top becomes max over the species used of target × max scale + 2 m (spruce, slot 2: 18 × 1.40 + 2 = 27.2 m; V3D-03 6.1 had 22 m).

### 6.2 Species choice (normative)

The instance's V3D-02 hash h (or V3D-06's boulder hash) and its ground type b choose the slot; nothing else of the instance changes.

```
r      = uint32(mix64(h ^ 0x5350454349455321) >> 32)           ("SPECIES!")
w[]    = SPECIES_WEIGHTS[kind][b]                               per mille, the slots of that kind, summing to 1000
slot   = the first slot whose running sum of w exceeds (r * 1000) >> 32
```

`SPECIES_WEIGHTS` (in `species.cpp`), per mille:

| Kind: slots | types 1 to 5 | 6, 7 | 8 | 9 | 10 |
| --- | --- | --- | --- | --- | --- |
| broadleaf: 0 / 1 | 850 / 150 | 600 / 400 | 200 / 800 | 200 / 800 | 1000 / 0 |
| conifer: 2 / 3 / 4 / 13 | 600 / 250 / 100 / 50 | 300 / 450 / 50 / 200 | 300 / 300 / 150 / 250 | 350 / 150 / 250 / 250 | 600 / 400 / 0 / 0 |
| snag: 8 / 9 | 600 / 400 everywhere | | | | |
| rock: 10 / 11 / 12 | 200 / 800 / 0 | 6: 300 / 0 / 700; 7: 200 / 800 / 0 | 200 / 800 / 0 | 1000 / 0 / 0 | 300 / 0 / 700 |

Shrubs, slots 5 / 6 / 7 / 14 / 15: types 1 and 6 500 / 150 / 0 / 0 / 350; 2 and 3 350 / 0 / 400 / 0 / 250; 4 and 5 0 / 0 / 1000 / 0 / 0; 7 0 / 600 / 0 / 200 / 200; 8 0 / 500 / 0 / 400 / 100; 9 0 / 300 / 0 / 700 / 0; 10 0 / 600 / 0 / 400 / 0. Rocks on the rock ids use 1000 / 0 / 0. A slot whose asset and fallback are both missing uses the kind's placeholder mesh, so a gap never hides an instance.

**As built:** a slot without a mesh is drawn by its kind's other slots (`species_draw`: the weights of the slots with a mesh are renormalised and the same r chooses among them). Only a kind with no mesh at all takes its placeholder. So no biome mixes cartoon and real models, and the aspen draws every broadleaf instance (the reading of Q-V3D-08-3; Paul's decision, Q-V3D-08-7).

### 6.3 Levels of detail

| Kind | LOD 0 | LOD 1 | LOD 2 | LOD 3 (impostor) |
| --- | --- | --- | --- | --- |
| trees (slots 0 to 4, 13) | ≤ 24,000 tris, 0 to 40 m | ≤ 6,000, 40 to 150 m | ≤ 400, 150 to 600 m | 2 crossed cards, 4 tris, 600 to 6,000 m (far) / 1,200 m + fade (near, V3D-03 4.1) |
| snags (8, 9) | ≤ 8,000, 0 to 40 | ≤ 1,500, 40 to 150 | ≤ 200, 150 to 600 | 4 tris, 600 to 3,000 / 1,200 |
| shrubs (5 to 7, 14, 15) | ≤ 4,000, 0 to 30 | ≤ 800, 30 to 120 | 2 crossed cards, 120 to 1,000 | |
| rocks (10 to 12) | ≤ 4,000, 0 to 30 | ≤ 800, 30 to 150 | ≤ 120, 150 to 600 (opaque) | |

LOD 0 to 2 keep the source's bark and leaf materials; leaves are alpha-tested cards or the source's leaf geometry, simplified by the prep run (7.3). LOD 2 of a tree is a closed opaque hull with the leaf colour where the crown was (no alpha), so from 150 m on there is no alpha-tested overdraw at all except the impostor. The impostor's two cards carry a side view baked by the prep run (512 × 1,024, colour and opacity, normal straight up blended with the card's), alpha-tested with coverage-kept mipmaps (7.4), so far forests neither shimmer nor thin out with distance.

**As built:**

- **The impostor is LOD 2 of trees and snags, with a top card.** The closed opaque hull read as a grey blob from 150 m (the forest looked like modelling clay). The impostor has **three cards, 6 triangles**: two crossed vertical cards with the side view, and a horizontal card at 55 % of the height, 1.4 times the crown wide, with a top view baked into the right half of the same map. So forests stay visible from above (16's 3-card fallback). Shrubs' last LOD is the same impostor.
- Triangles in the manifest (LOD 0 / 1 / 2 / 3): WOODLAND trees 698 to 1,134 at LOD 0, LOD 1 the same mesh, then 6 / 6; WOODLAND shrubs 656 and 776, the same, then 6; snags 8,000 / 1,500 / 6 / 6; rocks 4,000 / about 800 / 120.
- **Near tier: LOD 0 and 1 in 64 m tiles.** A node's visibility range is measured to its box, so with 256 m cells the camera's own cell drew every instance at LOD 0 (a rough patch's thousand boulders at 4,000 triangles; 14 M triangles in the frame with shadows). LOD 0 and 1 of species and rocks are drawn per 64 m tile of the cell (nodes `n<q>s<slot>l<lod>t<k>`, `b<q>r<slot>l<lod>t<k>`); LOD 2 and 3 per cell as V3D-03.
- **Far tier: two LODs.** LOD 1 to 150 m, then the impostor to 6,000 m (snags 3,000 m); shadows from LOD 0 (the README's words). With four LODs per far id, Terrain3D creates more multimeshes than the renderer allocates on a 2048 map (thousands of "Null MM" errors and an empty forest). W48 holds for two LODs.
- The near ranges of LOD 0 and 1 are those of the table (not restated by the README).

**(r4) Per-instance LOD switch with a dither crossfade.** Every model LOD switch of 60 m or more is per instance (`lod_fade_glsl` in the shaders, the same formula in plain C++ `lod_fade` for U97):

```
h       = a hash of the instance origin, in [0, 1)
switch  = nominal distance × (1 + 0.4 × (h − 0.5))
band    = ± 6 % of switch, crossed with screen-space interleaved gradient noise
          (the two LODs keep complementary pixels)
d       = distance to the main camera, the global shader parameter unmapped_camera set every frame
```

Shadows read the same camera, so they pick the same LOD. Bark and rocks moved from `StandardMaterial3D` to a model shader with the same block. Each LOD mesh is a copy whose materials carry its switch (`lod_dither_switch`). Near nodes' visibility ranges are widened by the spread, the band and half their box's diagonal (`lod_node_range`). Terrain3D's far tier gets a fade margin of 64 m (its largest), so its two ranges overlap and the shaders choose. The last LOD of trees and snags ends at 1,250 m, and of rocks at 650 m, the same way (V3D-03's per-node fade is no longer used there). Switches under 60 m stay hard per node: LOD 0 to 1 at 30 to 40 m (where WOODLAND's two LODs are one mesh) and cover's 24 m. A band there drew the 4,000-triangle rock LOD 0 over two to three times the area. Shrubs take the impostor from **80 m** (was 120).

**Far tier.** Terrain3D mesh ids become one per species slot of a far kind (slots 0 to 4, 13, 8, 9: eight ids; ids for shrub and reed stay with no instances). Each Terrain3D mesh asset gets the slot's four LODs and ranges (W48). The partition (V3D-03 4.2), T, S_far and every far instance's transform are unchanged; only the mesh id of an instance is now its slot. **Near tier.** Per filled cell, per slot with instances, per LOD, one multimesh (V3D-03 7.2 otherwise unchanged).

### 6.4 Materials and shadows

Bark and rock: `StandardMaterial3D`, albedo, normal (OpenGL) and roughness textures, cull back. Leaves: alpha scissor 0.5, cull disabled, backlight 0.25 of the leaf colour (cheap light through leaves), no subsurface scattering. Colour against the map: per species `albedo_color` is chosen as V3D-07 6 does for ground, with the kind's map colour (V3D-02 6.2's crown, foliage, shrub and trunk colours) as c and k = 0.25, so far forests keep V3D-07's brightness (A7). Rocks: tinted towards the mean of the rock texture of their patch (V3D-07 8, the boulder's rock id), so boulders match the cliffs beside them.

Shadows (Q-V3D-08-4): tree and snag LOD 0 to 2, shrub LOD 0 and rock LOD 0 to 1 cast shadows (`cast_shadow` on; Terrain3D's asset `cast_shadows` 1 with its LOD shadow settings, W49); impostors, cover and reeds cast none. The directional shadow already ends at 1,500 m (V3D-07 9.1); its first two splits (to 300 m) carry the near trees.

**As built (after the tuning round):**

- **One foliage shader** (`foliage_shader_code`) for leaves and impostors: authored normal on both faces, bent up 0.45 for leaves and 0.85 for impostors; the tint linear and unclamped; impostors `shadows_disabled`. Causes it fixes: trees black at middle and far distance from back faces lit from below, the impostor's top card shading its own side cards, and `StandardMaterial3D`'s albedo colour clamped to 1, so a dark atlas (spruce, sRGB 0.17) never reached the map colour's luminance.
- Foliage hue weight `TINT_K_FOLIAGE` **0.6**; bark keeps 0.25 (`model_tint`).
- **Summer-green aspen.** `summer_foliage` (plain C++, U94) moves every saturated warm texel of broadleaf leaf and impostor maps to green at load (hue 0.08 -> 0.25, saturation × 0.85, weighted by saturation so grey bark keeps its colour). The files are unchanged.
- Each tree instance gets a small hue and value jitter from a hash of its origin, the same at every LOD.
- Rocks cast from LOD 0 only (the table above: 0 and 1).
- From 2.5 km the forest reads dark green: a forest window's mean (60, 78, 55) against V3D-07's placeholders (59, 78, 59).

**(r4) Colour grade and fog.**

- Lower saturation in one place: the `Environment`'s adjustment, `GRADE_SATURATION` 0.62, contrast 1.04, brightness 0.98. It mutes ground, grass, foliage, sea and sky alike. The tint targets are unchanged.
- Distance fog, on by default: depth fog in the sky's horizon colour from 400 m to 16 km, at most 75 %, curve 1.1. The sea and the sky below the horizon take the same mix. `--fog on|off` and key F (9.1).

## 7. Files, prep and loading

### 7.1 Viewing rule

The engineer views each candidate in the source's preview and in the preview scene at 2 m, 20 m and 300 m before adopting it. A choice must read as its kind at all three, must not be a tropical or garden plant, and must fit its LOD budgets after simplification without losing its outline. A rejected candidate is replaced from Poly Haven or ambientCG under the same licence, recorded as `[[substitution]]` (slot, planned, used, reason). A rejected WOODLAND set gets its slot's Poly Haven fallback (6.1), never another WOODLAND set.

### 7.2 Layout and manifest

```
game/assets/vegetation/.gdignore             empty: Godot neither scans nor imports this folder (V3D-07 4.4)
game/assets/vegetation/manifest.toml         the provenance and budget record
game/assets/vegetation/LICENSE-CC0-1.0.txt   CC0 1.0 legal code
game/assets/vegetation/<name>/<name>.glb     geometry only: nodes lod0..lod3, no images, no materials beyond names
game/assets/vegetation/<name>/<name>_<map>_<res>.jpg|png   bark_colour, bark_normal_gl, bark_rough, leaf_colour (jpg), leaf_opacity (png, 8-bit grey), leaf_normal_gl, impostor_colour (jpg), impostor_opacity (png)
```

The manifest is V3D-07 4.2's form with, per asset: `slot` (or `cover = "c0"`), `kind`, `source`, `page`, `licence` (`CC0-1.0`, or for WOODLAND `author-statement` with the fields of 7.6), `fetched`, `height_m`, `tris = [l0, l1, l2, l3]`, `prep_version`, `[[asset.source_file]]` (url, bytes, sha256 of each downloaded file, so anyone can re-fetch and re-run the prep) and `[[asset.file]]` (role, file, bytes, sha256, width, height for images). `.gitattributes` already covers `game/assets/**` (V3D-07 4.4).

### 7.3 The prep run (manual, like vendoring)

The published files are not game-ready: Poly Haven's scans have no LODs and carry 2K to 8K textures (review 6). So, unlike V3D-07, the committed files are derived. The prep is a mode of the preview scene, run by hand on a machine with a GPU, never by the build or CI:

```
"$GODOT" --path "$B/game" res://viewer3d/terrain_preview.tscn -- --prep-models <source dir> <out dir> [--only <name>]
```

Both directories outside the source tree (refused otherwise). Per asset: `GLTFDocument::append_from_file` on the downloaded glTF in `<source dir>` (outside the project, so no importer runs); `ImporterMesh::generate_lods` (Godot's meshoptimizer) and the LOD index arrays picked to fit 6.3's budgets; LOD 2 hull and the impostor baked in a `SubViewport` (orthographic, 4 yaw angles averaged into the two card views); textures resized with `Image::resize` (Lanczos) to the budget's sizes and saved as JPEG (quality 90) or 8-bit PNG; the glb written by `GLTFDocument::write_to_filesystem` from a scene of `MeshInstance3D`s named `lod0` to `lod3` with no images. It prints each file's bytes, SHA-256 and triangle counts in manifest form. The engineer views the result, copies `<out dir>/<name>/` into `game/assets/vegetation/`, fills the manifest and commits. The prep need not be bit-reproducible (GPU bake); the committed bytes and their hashes are the record.

**As built: Blender scripts, not a mode of the preview.** The scripts are in `gdext/tools/vegetation_prep/` and never run by the build. Blender 4.5.16 LTS (portable, in `~/.cache/the-unmapped/tools/blender-4.5.16/`, SHA-256 checked against blender.org's list) runs in background mode with `BLENDER_USER_RESOURCES=~/.cache/the-unmapped/tools/blender-user`.

| Script | Does |
| --- | --- |
| `fetch_polyhaven.py <dir> <asset> 1k [maps]` | each asset in its own new directory; `sources.json` with URL, bytes, SHA-256 and the CC0 confirmation from the asset's page |
| `prep_model.py <job.json> <out>` | trees, shrubs, snags, rocks: LOD 0 the source within budget, LOD 1 thinned cards or decimated, the impostor baked by Cycles from four yaws plus a top view, maps resized and re-encoded, glb without images |
| `prep_card.py` | cover: `clumps` (5.4's clump cards), `arch` (the fern's grid), or an atlas on flat cards |
| `nif_reader.py`, `bsa_extract.py` | WOODLAND input (7.6) |
| `asset_list.py <tools dir> <out>` | the asset list and substitutions; the job files are written per asset from its choices |
| `make_manifest.py <list> <prep dir> game/assets/vegetation` | copies, hashes, writes `manifest.toml` |

The source textures are fetched at 1K. `git status` is clean after a prep run (the scripts write only to their output directory; `prep_model.py` writes no bytecode).

### 7.4 Loading at run time (once per process; kept across G, J, K and V reopens)

1. Read the manifest; check presence and byte counts (not hashes; that is U80). A problem: placeholders for this process, status `models: real assets missing or damaged (<first problem>): placeholders used`.
2. Main thread: `FileAccess::get_file_as_bytes`, then `GLTFDocument::append_from_buffer` with an empty base path into a `GLTFState`; `GLTFState::get_meshes()` → each `GLTFMesh::get_mesh()` (an `ImporterMesh`) → `get_mesh()` gives the `ArrayMesh` of each LOD node. The glb holds no image, so nothing is loaded through `ResourceLoader` and nothing is imported (W47). **Fallback** (if `append_from_buffer` writes, imports or fails from a GDExtension): vendor `cgltf` (single header, MIT) in `extern/` through the build engineer and read the glb in plain C++ into vertex, normal, uv, index arrays; then `species.cpp` owns the reading and U-tests can read the committed files without Godot.
3. Images: `Image::load_jpg_from_buffer` / `load_png_from_buffer` as V3D-07 5.4. Foliage colour and opacity are packed on workers into RGBA8 by `pack_foliage` with mipmaps whose alpha keeps level 0's coverage: per level k ≥ 1, alpha box-averaged as V3D-07 5.3, then scaled by the integer factor a_k (per mille, binary search over 0 to 4000 in steps of 1) that makes the count of texels with alpha ≥ 128 closest to level 0's share (ties to the smaller factor), clamped to 255. Bark and rock colour stay RGB8. Then `compress` BC3 (foliage), BC1 (`COMPRESS_S3TC` on RGB), BC5 for normals (`COMPRESS_SOURCE_NORMAL`).
4. Materials, Terrain3D mesh assets (one per far slot, W48) and the near-tier mesh table; then V3D-03's far placement with the slot as mesh id.

**As built:** W47 holds: `GLTFDocument::append_from_buffer` with an empty base path loads the glb files, and nothing is imported or written; cgltf is not vendored. `pack_foliage` also gives texels under alpha 32 the mean colour of the covered texels, and weights each mip's RGB by alpha (an unweighted mean darkened sub-pixel impostors to black dots). The models build in 0.66 to 0.72 s. The cover needs the model set: with `--model-root` holding the manifest alone, neither real models nor cover are drawn.

### 7.5 Budget (Q-V3D-08-1)

**Proposed: 160 MB for `game/assets/vegetation/`** (beside V3D-07's 184 MB of terrain; the repository's assets then about 345 MB, under GitHub's 1 GB "ideal"). Estimates per asset, to be replaced by the manifest's measured sizes:

| Asset | Textures | Mesh (all LODs) | Per asset | Count | Total |
| --- | --- | --- | --- | --- | --- |
| tree, 2K leaves (slots 0 to 3) | bark 1K ×3 (2.5 MB), leaves 2K colour + opacity + normal (9 MB), impostor (0.8 MB) | 1.2 MB | about 13.5 MB | 4 | 54 MB |
| young tree, 1K leaves (4, 13) | bark 1K ×3 (2.5), leaves 1K ×3 (3), impostor (0.6) | 0.8 | 6.9 | 2 | 14 |
| snag | bark 1K ×3 (2.5), impostor (0.6) | 0.4 | 3.5 | 2 | 7 |
| shrub (5 to 7, 14, 15) | leaves 1K ×3 (3), bark 512 (0.4) | 0.3 | 3.7 | 5 | 19 |
| rock | 2K colour, normal, rough (8) | 0.3 | 8.3 | 3 | 25 |
| cover kind | 1K colour + opacity + normal (2.5) | 0.05 | 2.6 | 6 | 16 |
| | | | | **22** | **about 135 MB** |

WOODLAND slots cost the same whether they keep the author's textures or are retextured with CC0 maps (7.6); a CC0 map shared by several slots is stored once. Room for 2 more species within 160 MB. Poly Haven fallbacks of WOODLAND slots are committed only when used. At 100 MB: leaves at 1K (trees 7 MB each), rocks at 1K, one shrub fewer: blurrier crowns under 10 m. Every file stays under 50 MiB; the largest is expected near 4 MB. If the set exceeds the budget: leaf normals to 1K, then rocks to 1K, then report.

**As built: 21.5 MB** of the 160 MB budget (`budget_bytes` 160000000), the largest file 3 MB: 6 WOODLAND assets, 2 snags, 3 rocks and 6 cover kinds, 17 in all, textures at 1K. The budget's estimate assumed Poly Haven trees with 2K leaves; WOODLAND's models are light and none of those trees is used. **(r4)** After the CC0 foliage atlases: **21.7 MB**.

### 7.6 WOODLAND (seven model sets, by the author's statement)

**What is allowed.** Paul read the mod's permissions panel on Nexus (`https://www.nexusmods.com/skyrimspecialedition/mods/48926`) on 2026-11-28 and keeps a dated screenshot. The author's text, as Paul pasted it:

> "Completely open permissions here, folks! Feel free to use any of the tree/shrub models in any project you like. Those models are: Spruces, Small spruces, Pine shrubs, Small pines, Aspen, Juniper, Snowberry"

So exactly these seven model sets may be used: **Spruces, Small spruces, Pine shrubs, Small pines, Aspen, Juniper, Snowberry**. Nothing else from the mod (no other mesh, no mountain flower, which is credited to another author, no plugin, no LOD billboard, no grass). This is the author's statement, not a formal licence.

**As built, licence note of 2026-12-19** (proposals, "WOODLAND: the author's confirmation, and its textures allowed", Paul, 2026-12-17). The author answered Paul in writing that the mod is CC0/public domain. The three WOODLAND sets in use (Juniper, Pine shrubs, Small pines) are now `licence = "CC0-1.0"` with `author = "Outobugi"` (the only name the author goes by), `licence_confirmed = "2026-12-17"` and `licence_source` quoting his answer; the licence id `author-statement` is gone. A WOODLAND asset is now recognised by its `source` (`ModelAsset::is_woodland()`), not by its licence, and keeps every other field and rule of this section (`set`, `statement`, `statement_date`, `statement_note`, `textures = "cc0"`, a CC0 `texture_source` for every map, NIF-only mod sources, a WOODLAND slot); `model_manifest_problem` refuses a WOODLAND asset that is not CC0-1.0 or lacks that author and date. The texture ruling of 2026-12-17 is not used: the sets keep their Poly Haven bark and foliage. The credits are in V3D-09 6.4 (as built).

**Manifest fields of a WOODLAND asset** (all required; `model_manifest_problem` refuses a WOODLAND asset without them or with a `set` outside the seven):

```toml
source = "WOODLAND - Flora Overhaul (Nexus 48926)"
page = "https://www.nexusmods.com/skyrimspecialedition/mods/48926"
licence = "author-statement"
set = "Spruces"                        # one of the seven names, exactly
statement = "Completely open permissions here, folks! Feel free to use any of the tree/shrub models in any project you like. Those models are: Spruces, Small spruces, Pine shrubs, Small pines, Aspen, Juniper, Snowberry"
statement_date = "2026-11-28"
statement_note = "The author's statement on the Nexus permissions panel, not a formal licence. Paul keeps a dated screenshot."
textures = "author"                    # or "cc0": see below; "cc0" names each CC0 map's source asset in [[asset.texture_source]]
```

**Textures.** The statement names models, not textures. Until Paul has read the mod's credits (Q-V3D-08-6), the rule is: keep the author's bark and foliage textures only if the credits say they are the author's own work; otherwise, or if the credits are unclear, retexture the model with CC0 bark and foliage from Poly Haven or ambientCG (`textures = "cc0"`). Decided 2026-11-28: see the status line (the author's textures may be kept; CC0 where a texture's origin is doubtful).

**Download.** Nexus needs a login, so Paul downloads the mod himself and gives the engineer a local path outside the source tree (for example `~/Downloads/woodland/`). The engineer never fetches it.

**Conversion (by hand, outside the build).** The mod ships Skyrim NIF meshes and DDS textures. Per set:

1. Blender (4.2 LTS or newer, installed by hand; not a build requirement and not vendored) with the **PyNifly** add-on, which reads Skyrim SE NIF files. Import the set's NIF from Paul's path, keep the tree or shrub shapes, drop collision, LOD billboard and wind data, apply scale (Skyrim units; the height target of 6.1 rescales anyway), and export glTF 2.0 (`.gltf` with separate buffers, no embedded images) into a scratch folder outside the tree. Fallback tool: the NifTools Blender add-on.
2. With `textures = "author"`: the DDS textures are converted by the prep run (`Image::load_dds_from_buffer`, W55), the normal map's green channel flipped from DirectX to OpenGL. With `cc0`: the prep run assigns the CC0 maps named in the manifest.
3. The prep run of 7.3 on that glTF: LODs, hull, impostor, resized textures, glb with no images, all into `<out dir>` outside the tree.
4. The engineer views the result by 7.1, then commits only the converted, simplified glb and the textures allowed by the rule above.

**Never committed:** any NIF, DDS, ESP or BSA file, the Blender file, the intermediate glTF, or any file derived from Skyrim's own assets. A set whose conversion fails (PyNifly cannot read it, the shapes are broken, or it cannot meet 6.3's budgets with its outline) gets its slot's Poly Haven fallback of 6.1, recorded as a `[[substitution]]`.

**As built:**

- **A plain-Python NIF reader, not PyNifly.** PyNifly 30.3.0 was installed, but its native library ships for Windows only (`NiflyDLL.dll`: "invalid ELF header" on Linux). `nif_reader.py` reads the NIF shapes, transforms, UVs, normals and texture sets of the two layouts the sets use (NiTriShape with BS version 83, BSTriShape with 100), and checks every block against its size. The NifTools add-on was not needed. `bsa_extract.py` took the snowberry out of the mod's BSA (version 105, LZ4 frames); the snowberry was later dropped (6.1).
- Six sets are used: Spruces, Small spruces, Small pines, Aspen, Juniper, Pine shrubs. Snowberry is dropped.
- **Textures:** the bark is CC0 (`pine_bark`, `bark_willow` from Poly Haven). The foliage atlases are the files the mod ships (`textures = "author"`, Paul's reading of 2026-11-28); the juniper uses the mod's texture for its whole model. These atlases carry **Skyrim's own texture file names** (a replacer's naming). The reading taken is that they are the author's work; the push waits for Paul's confirmation (Q-V3D-08-9).
- Each WOODLAND asset carries the fields above; U80 refuses any NIF, DDS or other mod file under the root.

**(r4) No WOODLAND texture** (Paul, 2026-11-29: the author's statement covers the models only, and the mod's page does not say its textures are free). None of the mod's textures, and nothing baked from them, stays. The rule above (`textures = "author"`) is withdrawn. Every WOODLAND asset is now `textures = "cc0"`, with a `texture_source` row for every map. Two new prep scripts:

| Script | Does |
| --- | --- |
| `render_tiles.py` (Blender) | renders crops of a CC0 Poly Haven tree with Cycles' diffuse colour, coverage and normal passes. Each crop is an orthographic view cut to a slab by the camera's clip range: a branch from above with its stem at the tile's left edge, or a layer of the crown from the side. A contact sheet to choose from |
| `woodland_atlas.py` (Blender's Python, for numpy and OpenImageIO) | reads only the leaf cards' positions and UVs from the NIF (`nif_reader.py`; no texture is opened); merges the cards' UV boxes into the atlas regions they use; finds for each region the UV direction towards the trunk; fills each region with one or two sprays turned so their stem meets that edge (`spray`: spruce, young spruce, small pine, dwarf pine) or with a mosaic of rounded clusters to a coverage (`cluster`: aspen 0.36 with tiles 0.12 to 0.24 of the region, so its single-triangle cards break up; juniper 0.85, hue +12 degrees, saturation 0.8, value 0.85). The cut edges of each tile are faded |

Then `prep_model.py` runs on the new maps (impostors rebaked) and `make_manifest.py` writes the manifest. The NIF is the only WOODLAND source file. The tree sources are `fir_sapling` (fetched for this round), `pine_tree_01` and `tree_small_02`, all CC0 on their pages. U80 now refuses `textures = "author"`, a WOODLAND source file that is not a NIF, and a map without a `texture_source` row.

The model geometry still rests on the author's open-permissions statement, which is not a formal licence. A written confirmation from the author is still wanted before any public release (16, Q-V3D-08-11). After V3D-09 only three WOODLAND sets remain in use: Juniper, Pine shrubs and Small pines (V3D-09 spec 3.1).

## 8. Performance budgets and how they are measured

### 8.1 Budgets (flat screen, RTX 4090 Laptop, 1600 × 900, everything on)

| Item | Budget | Measured by |
| --- | --- | --- |
| GPU time, bench forest view (`--at-forest --above 2`) and `rough-2` | ≤ 8.0 ms | `RenderingServer::viewport_set_measure_render_time` and `viewport_get_measured_render_time_gpu`, mean of 300 frames (GPU time is valid under Xvfb, unlike frame time) |
| GPU time, the same views at 4032 × 2240 (the pixels of two VR views) | ≤ 9.0 ms (80 % of 11.1) | the same, `--resolution 4032x2240`; the VR proxy |
| triangles submitted per frame | ≤ 8,000,000 | `get_rendering_info(RENDERING_INFO_TOTAL_PRIMITIVES_IN_FRAME)` |
| draw calls per frame | ≤ 3,000 (V3D-06: 2,129 to 2,346) | `RENDERING_INFO_TOTAL_DRAW_CALLS_IN_FRAME` |
| cover instances drawn | ≤ 80,000 | counted on our side (instances in cells within 96 m) |
| overdraw factor, forest view | ≤ 4.0 mean | `VIEWPORT_DEBUG_DRAW_OVERDRAW` screenshot, mean luma / one layer's luma |
| GPU memory over V3D-07 at 1024 | ≤ +500 MiB | `nvidia-smi --query-gpu=memory.used`, as V3D-07 |
| load time over V3D-07 | ≤ +3.0 s at 1024 and 2048 | bench lines (11.3) |
| cover cell on a worker | mean ≤ 1.0 ms, max ≤ 4 ms | bench |
| main-thread attach (vegetation + cover) | ≤ 1.5 ms in any frame | bench |

**Measured** (seed 42, Xvfb, RTX 4090 Laptop, `--gpu-view`, 300 frames after settling, 1600 × 900; Paul's viewer was open, so GPU times move by about 1 to 2 ms between runs and are indicative; V3D-07 is `--look-v3d07 all`). After the tuning round:

| View | V3D-07 | V3D-08 (tuned) |
| --- | --- | --- |
| 1024 forest, 2 m | 9.4 ms, 3.28 M tris, 2,079 calls | 9.9 ms, 4.14 M, 3,325 calls, cover 37,425 |
| 1024 rough, 2 m | 7.9 ms, 1.84 M, 2,293 | 10.1 ms, 2.44 M, 2,951, cover 32,805 |
| 2048 forest, 2 m | 11.7 ms, 4.25 M, 2,439 | 11.0 ms, 4.54 M, 4,854, cover 33,629 |

Before the tuning round: 10.0 ms, 4.01 M, 3,322 calls (1024 forest); 7.4 ms, 2.36 M, 3,149, cover 52,677 (1024 rough); 10.9 ms, 4.37 M, 4,849 (2048 forest). With `--veg-shadows off` (before tuning): 9.5 ms, 2.64 M, 3,238 calls (1024 forest); vegetation shadows cost 0.5 ms and 1.4 M triangles there.

| Budget | Result |
| --- | --- |
| GPU time ≤ 8.0 ms | **missed**: about V3D-07's time plus 0 to 1.5 ms, and V3D-07 already sat at 8 to 12 ms under this load |
| GPU time at 4032 × 2240 ≤ 9.0 ms | **not measured** (the Xvfb screen is 1600 × 900) |
| triangles ≤ 8 M | met (at most 4.54 M) |
| draw calls ≤ 3,000 | **missed**: 3,325 at the 1024 forest, 4,854 at the 2048 forest (each far species is its own Terrain3D mesh per 128 m instancer cell; near nodes per cell, LOD and 64 m tile). No simple merge was found in the round's one try; materials are already shared per asset |
| cover drawn ≤ 80,000 | met (at most 52,677) |
| overdraw ≤ 4.0 | not measured |
| GPU memory ≤ +500 MiB | not measured |
| load ≤ +3.0 s | met: models build in 0.66 to 0.72 s |
| cover cell on a worker, main-thread attach | not measured (the bench line exists) |

**(r4) Measured after the second tuning round** (same machine and method):

| View | V3D-08 (second round) |
| --- | --- |
| 1024 forest, 2 m | 6.0 ms, 10.6 M triangles, 3,755 draw calls, cover 36,893 |
| 1024 rough, 2 m | 5.3 ms, 7.7 M, 3,228, cover 60,154 |
| 2048 forest, 2 m | 7.0 ms, 10.9 M, 5,643, cover 34,366 |

| Budget | Result (r4) |
| --- | --- |
| GPU time ≤ 8.0 ms | met at these views (indicative, as above) |
| triangles ≤ 8 M | **missed** at the forest views (10.6 M, 10.9 M). The dither band draws the far tier's model LOD out to 214 m instead of 150 m (twice the area), and those trees also cast into the shadow splits. A fade margin of 40 m would cut it at the cost of a narrower band |
| draw calls ≤ 3,000 | **missed** at every view (3,228 to 5,643). Not worked on in this round (Paul: no round for it) |
| cover drawn ≤ 80,000 | met (at most 60,154) |
| the other rows | not measured, as r3 |

Both misses were taken up by V3D-09: at its gate 2 the 1024 forest view drew 7.9 M triangles and 2,960 draw calls (the shadow of each tree past LOD 0 is its class impostor card); the 2048 forest view stayed above 3,000 calls (3,913) but under V3D-08's 5,643, which is V3D-09's budget (its spec, 8.3).

Expected triangles at the forest view (150 trees per ha, a third in the frustum): LOD 0 within 40 m about 25 trees × 24k = 0.6 M; LOD 1 to 150 m about 330 × 6k = 2.0 M; LOD 2 to 600 m about 5,300 × 400 = 2.1 M; impostors beyond about 300,000 × 4 = 1.2 M; cover 51,000 × 30 = 1.5 M: about 7.4 M. If the bench shows more, the first lever is LOD 1's distance (40 to 150 → 30 to 100 m), then LOD 0 to 16,000 tris.

### 8.2 Alpha-tested foliage and overdraw

Godot's Forward+ depth prepass runs the alpha scissor, so a hidden leaf costs its prepass, not its shading. The levers, in order: (1) alpha only where it pays: LOD 2 is opaque, so all alpha beyond 150 m is the impostors' two cards; (2) cards trimmed to the leaf outline by the prep run (the simplified leaf geometry keeps its polygon outline, not full quads); (3) cover shrinks to nothing over its ring (5.3) instead of thinning by dither, so no half-covered pixels at 80 m; (4) coverage-kept mipmaps (7.4) so distant cards neither thin nor need a lower scissor; (5) no MSAA and no alpha-to-coverage (the preview runs without MSAA). The overdraw line measures it; if the forest view exceeds 4.0, the leaf cards of LOD 1 are halved first.

## 9. Options, keys, status, bench

### 9.1 Options and keys

| Option | Meaning |
| --- | --- |
| `--models real\|placeholder` | default real; placeholder: V3D-07's generated meshes, ranges and far ids |
| `--ground-cover on\|off` | default on; off: no cover tier, no `GroundCover` node |
| `--cover-radius <m>` | 64 to 256, a multiple of 32 (default 128); `COVER_FULL` and `COVER_END` scale with it (48/128 and 80/128 of it) |
| `--cover-density <per mille>` | 0 to 2,000 (default 1,000), multiplies every e of 4.2; for tuning and the VR proxy |
| `--veg-shadows on\|off` | default on (6.4) |
| `--look-v3d07 <list>` | `all`, or a comma list of `models`, `cover`, `veg-shadows`: drawn as in V3D-07 |
| `--model-root <dir>` | read the assets from `<dir>` instead of `res://assets/vegetation/` |
| `--prep-models <src> <out> [--only <name>]` | 7.3; no world is opened |

Refusals (exit 1): `--models <v>: real or placeholder`, `--ground-cover <v>: on or off`, `--cover-radius <v>: a multiple of 32 from 64 to 256`, `--cover-density <v>: a whole number from 0 to 2000`, `--veg-shadows <v>: on or off`, `--look-v3d07 <v>: all, or a comma list of models, cover, veg-shadows`, `--prep-models: <dir> is inside the source tree`. `--look-v3d06 all` and `--look-v3d03 all` also give V3D-07's `models`, `cover` and `veg-shadows`.

**As built:** `--prep-models` is refused with a pointer to the prep scripts (7.3). New: `--gpu-view <label>` settles at the view as `--screenshot` does, then measures 300 frames of GPU time, triangles and draw calls and prints 9.3's view line. Whole-map placement (`--veg-whole-map`) keeps placeholders. Keys V and C were free (W54 holds).

Keys: **V** models real or placeholder by reopening (as K; camera and look kept; the first switch to real loads, later ones reuse); **C** ground cover on or off (`GroundCover.visible`; bookkeeping keeps running, as key T). If either letter is taken in `HUD_KEYS`, the engineer takes the next free letter and records it. `HUD_KEYS` gains `, V models, C cover`.

**(r4) Added in the second tuning round:**

| Option or key | Meaning |
| --- | --- |
| `--fog on\|off`, key **F** | distance fog (6.4), default on. Refusal `--fog <v>: on or off` |
| `--look-v3d07 <list>` | items now `models`, `cover`, `veg-shadows`, `fog`, `grade`; `all` restores all five, so `--look-v3d07 all` keeps the V3D-07 picture. Refusal `--look-v3d07 <v>: all, or a comma list of models, cover, veg-shadows, fog, grade` |
| `--shot-sequence <n> <step>` | n screenshots step metres apart along the heading at the same height above the ground (files `<screenshot>-<k>.png`). Refusal: `a count from 2 to 64 and a positive step in metres` |

### 9.4 Controls (r4; Paul, 2026-11-29)

- **Mouse look is the default.** While the window has focus the cursor is captured and moving the mouse turns the view, no button held. **Escape** frees the cursor (the window can be left, "Open world..." and the other controls work). A click in the view captures it again, and so does the window regaining focus. Screenshot, bench and check runs never capture the mouse (`TerrainPreview::interactive()`).
- **Ctrl** held is fast flight (× 4). **Shift** no longer speeds up. **Shift+N** stays the previous settlement.
- **Right mouse held, then a left click** identifies what is under the pointer. The cursor is freed while the right button is held; releasing it captures the cursor again. The result is the last HUD line and stays until the next pick. The ray meets, nearest first:
  1. a marker: an upright cylinder of 10 m around its anchor; the nearest-marker text (name, kind, realm, status, population, founding or ruin);
  2. a tree, shrub, snag or rock: upright cylinders from the deterministic placement (the far tier along the ray's path, and the near tier's instances and boulders of the 3 × 3 near cells around the ground hit; no physics bodies). The line gives kind, species and slot, asset and source, and the LOD by nominal distance (far tier model or impostor, or near LOD k);
  3. else the ground, from the height data: cell, ground type, biome, region, height, slope, roughness patch value and whether it is on a pad.
  Ground cover is not picked.
- Code: `pick.hpp` / `pick.cpp` (plain C++: `pick_ground`, `ray_cylinder`, `pick_first`, `MouseState`, `mouse_start`, `mouse_next`, `click_picks`; `fly_state`'s `FlyKeys` and `fly_input`) and `terrain_preview_pick.cpp` (`pick_text`, `pick_at_screen`, `set_mouse`). The key line is `HUD_KEYS`, the mouse line `HUD_MOUSE`.

### 9.2 Status lines

`models: real, <n> species (<m> slots placeholder), <MB> MB of files; built in <ms> ms`; `models: placeholder (as V3D-07)`; the fallback of 7.4; `ground cover: within <R> m in cells of 32 m, full to <F> m, gone by <E> m, density <d> per mille` or `ground cover: off`; `look: V3D-07 for <items>`.

### 9.3 Bench (measurements only)

```
UNMAPPED-TERRAIN-BENCH: models: <n> species; read <ms> ms, gltf <ms> ms, images <ms> ms, pack <ms> ms (<t> threads), compress <ms> ms, assets <ms> ms; files <MB> MB; video estimate <MB> MB; triangles per LOD <list>
UNMAPPED-TERRAIN-BENCH: cover: cells <c>, instances held <h>, drawn <d>, per kind <list>; compute mean <us> us, max <us> us; attach max <us> us; late <L>
UNMAPPED-TERRAIN-BENCH: view gpu: <view> <W>x<H>: gpu mean <ms> ms, max <ms> ms, triangles <n>, draw calls <k>, cover drawn <d> (300 frames)
UNMAPPED-TERRAIN-BENCH: walk at 5 m/s and fly at 200 m/s, 2 m above ground: cover late <L1>, <L2>; most pending <P>
```

Headless: the first two. The README records them at 1024 and 2048, against `--look-v3d07 all`, with GPU memory.

## 10. VR at 90 Hz (stated, not built)

Two views of about 2016 × 2240 at 11.1 ms. Godot renders both views in one pass (multiview), so triangles and draw calls are shared and pixels are 6.3 times this screen's. The 4032 × 2240 GPU line of 8.1 is the proxy. If it misses, the levers are, in order: `--cover-density 500`, `--cover-radius 96`, `--veg-shadows off`, SSAO off (V3D-07 9.3), LOD 1 nearer. They are options already, so the VR stage only picks values. As built, the proxy line was not measured (Xvfb's screen is 1600 × 900).

## 11. Plain C++ contracts

| Name | Contract |
| --- | --- |
| `COVER_DENSITY[17][6]`, `COVER_SIZE[6]`, `COVER_FULL` 48, `COVER_END` 80, `COVER_CELL_TILES` 16, `CoverParams` | 4.1, 5 |
| `struct CoverGround { std::uint8_t base, overlay, blend, painted, water; std::int32_t slope_cm, R, mw, calm; bool land; }`; `CoverGround cover_ground_at(const DetailView&, double X, double Z)` | 4.2; `DetailView` a read-only view of what `detail` keeps (field, control, factor fields, pad calm) |
| `std::uint32_t cover_expected(const CoverGround&, int kind, int density_pm)` | 4.2 |
| `std::array<std::vector<CoverInstance>, 6> cover_candidates(const CoverInputs&, int i, int j)` | 4.3 for cover cell (i, j), per kind, in placement order; equal to the whole map's list filtered by cell |
| `std::vector<float> cover_buffer(std::span<const CoverInstance>)` | 20 floats per instance (5.2) |
| `SPECIES[16]` (slot, kind, asset, fallback asset, height target, LOD ranges), `SPECIES_WEIGHTS`, `int species_of(int kind, int ground, std::uint64_t h)` | 6.1 to 6.3 |
| `WOODLAND_SETS` (the seven names of 7.6), `WOODLAND_STATEMENT` (the quoted text) | 7.6 |
| `parse_model_manifest`, `model_manifest_problem(const ModelManifest&, root, bool hashes)` | 7.2, with V3D-07 11's checks plus triangle budgets of 6.3 and the 160 MB budget; licence `CC0-1.0` from Poly Haven or ambientCG, or `author-statement` only for a WOODLAND asset whose `set` is in `WOODLAND_SETS`, whose `statement` equals `WOODLAND_STATEMENT` and which has `statement_date`, `statement_note` and `textures`; no file with extension `.nif`, `.dds`, `.esp`, `.bsa` or `.blend` under the root |
| `std::vector<std::uint8_t> pack_foliage(colour, opacity, int size)`; `std::uint32_t coverage_factor(...)` | 7.4 |
| `struct Look8 { bool models = true, cover = true, veg_shadows = true; }`; `parse_look_v3d07` | 9.1 |
| as built: `species_weights`, `species_draw`, `model_tint`, `summer_foliage`, `TINT_K_FOLIAGE` 0.6; `cover_keep`, `build_cover_grid`, `cover_params`, `COVER_TARGET_M`; `NearParams::cell_m`, `NearParams::visible_max`, `build_near_grid`'s `above` margin | 5.3, 6.2, 6.3, 6.4 as built |

## 12. Tests

### 12.1 Unit tests (`gdext-terrain-tests`, no Godot)

| Id | Test |
| --- | --- |
| U80 | the shipped manifest: parses; `model_manifest_problem(…, hashes = true)` empty on `game/assets/vegetation/`: files, bytes, SHA-256, licence, sources, every file under 50 MiB, total under `budget_bytes`, recorded triangles within 6.3; the WOODLAND rules of 7.6 (and refusals for a set outside the seven, a changed statement, a missing note, a `.nif` file) |
| U81 | `cover_expected`: the table at hand-made grounds; each modifier at its ends (25° and 40°, w 0/128/255, R 0/1000, calm 0/1000, p and water); none on ids 0, 11 to 16 |
| U82 | `cover_candidates` equals the test's own copy of 4.3 at 64 tiles on seeds 0 and 42; 20 rectangles (corners, edges, the whole 512 test map) equal the whole list filtered by cell, in order |
| U83 | exclusion: over a 512 test world, no candidate on a tile whose centre is water, painted, E ≤ 0, a pad core (calm 1000), slope ≥ 40° or rock/snow blend ≥ 128 (stones excepted on rock) |
| U84 | jitter: every instance inside its tile, |jx|, |jz| ≤ 0.992; fade, yaw, scale, tint bits as 4.3 |
| U85 | `cover_buffer`: three hand-made instances, as V3D-03 U24 plus the custom floats |
| U86 | the cover `NearCells`: V3D-03 U20 to U23 rerun with `CoverParams` (wanted set, hysteresis, budgets, teleport) |
| U87 | `species_of`: own copy at 1,000 hashes per (kind, type); weights sum to 1000; shares over 10^5 draws within ±1 % of the weights; an empty slot never chosen |
| U88 | species leave placement alone: `place_candidates`, `place_far_tier` and the boulder placement give the same positions, yaw, scale, tint and T with species on (a field-by-field comparison with V3D-07's functions) |
| U89 | `pack_foliage`: level sizes and offsets; RGB box mips; at every level the share of alpha ≥ 128 within 1 % of level 0's on a 256 × 256 leaf mask and a checkerboard; the test's own copy byte for byte on a random image |
| U90 | the cover shader's keep and shrink as plain arithmetic (`cover_keep(d, cut)` mirrored in C++): 1 at ≤ 48 m, 0 at ≥ 80 m, monotone in d |
| U91 | options: every value and refusal of 9.1; `Look8{}` all true; `--look-v3d06 all` and `--look-v3d03 all` imply `Look8` all false |
| U92 | `SPECIES`: 16 slots, kinds as 6.1, every WOODLAND slot with a Poly Haven fallback, height targets > 0, LOD ranges ascending and contiguous, the far kinds' last range 6,000 or 3,000 m |
| U93 | the near box top: for every species used, target × max scale + 2 ≤ top |
| U94 | (as built) `summer_foliage`: warm saturated texels move to green; grey texels keep their colour |

As built, `gdext-terrain-tests` has 106 cases.

**(r4)** Added in the second tuning round, and with the controls:

| Id | Test |
| --- | --- |
| U95 | `cover_patch` and its count and size factors (4.1 r4) |
| U96 | `species_draw_at`: species by place and stand (6.1 r4) |
| U97 | `lod_fade`: the per-instance switch and band (6.3 r4) |
| U98 | picking: ground hit, cylinders, first hit (9.4) |
| U99 | the mouse states (9.4) |
| U100 | Ctrl fast, Shift not (9.4) |

U80 and U81 to U84 were updated (U80: the CC0 texture rules of 7.6 r4). After the second round `gdext-terrain-tests` had 109 cases; the count with U98 to U100 is not recorded.

### 12.2 Terrain check (`gdext-terrain-check`; additions)

Every existing run gains `--look-v3d07 all` and passes unchanged (T1 to T62). New runs on `w512` (seed 49): `a` the default; `b` `--ground-cover on --models placeholder --veg-threads 0`; `c` `--model-root <scratch>/empty` (manifest copy only); a headless bench; the refusals.

| Id | Check |
| --- | --- |
| T63 | models loaded: one mesh set per species slot with an asset; triangle counts per LOD equal the manifest; no Godot import message and nothing written under `res://assets/` |
| T64 | Terrain3D: one mesh id per far slot, each with its four LODs and ranges; total far instances per kind equal V3D-03's T17; each instance's id equal to the check's own `species_of` |
| T65 | near tier along the V3D-03 path: per filled cell, nodes per slot and LOD, buffers equal to the check's own (V3D-03 T18 with slots) |
| T66 | boulders: slot per boulder from the check's own `species_of`; transforms V3D-06's with the model's normalising scale |
| T67 | materials: alpha scissor 0.5 and cull off on leaves; textures' sizes, formats (DXT5, DXT1, RGTC2) and mipmaps; `cast_shadow` per LOD as 6.4; with `--veg-shadows off` none |
| T68 | cover cells along the path at 2 m above ground: settled; filled ⊇ {d ≤ R}, ⊆ {d ≤ R + H}; per cell and kind `instance_count` and buffer equal to the check's own 4.3; `custom_aabb`, ranges, `use_custom_data` |
| T69 | cover exclusions at the check's own `cover_ground_at` on every instance of 64 cells (as U83, on the shaped field and pads) |
| T70 | cover determinism: run `b` (main thread) gives byte-identical cover buffers to `a` at every point; back at P0 equal to the first visit |
| T71 | from 300 m above ground no cover cell is wanted; `--ground-cover off`: no `GroundCover` node |
| T72 | cover shader: compiles, its uniforms (`cover_full`, `cover_end`, tints per type) equal 5.3 and the check's own tint within 1e-4 |
| T73 | keys V (reopen, one Terrain3D node, assets loaded once) and C (visible toggled, bookkeeping kept) |
| T74 | status, HUD and bench lines of 9; the refusals |
| T75 | run `c`: placeholders, the fallback line naming the first missing file; cover still drawn |
| T76 | `--look-v3d07 all`: no `GroundCover`, V3D-07's mesh assets, ranges and far ids (T12, T13, T17 unchanged) |

**As built:** every earlier run gains `--look-v3d07 all` (or has `--look-v3d06 all`, which implies it). Three V3D-08 runs on w512 at the forest, 2 m up: `a` (default: T63 to T65, T67, T68, T71 to T74; T59's casters count only markers and sea when the models cast), `b` (`--models placeholder --veg-threads 0`, with `--textures generated`: T70, the cover placement hash equal to a's) and `c` (`--model-root` with the manifest alone, with `--textures generated`: T75, placeholders and no cover); the refusals. **Not built: T66, T69, and T76's mesh comparison** (T76 is covered by every earlier run passing unchanged). Check time: 88 s on `linux-gcc-release`, 228 s on `linux-gcc-debug` (265 s before the tuning round, which now generates the four worlds at once, each `generate` in a `cmake -P` helper writing its world's `generate.log`). The next stage that adds a run trims first. `gdext-headless-check` is unchanged.

**As built (2026-12-20, T70):** the cover hash covers V3D-08's placement (no boulders) of every kind c0 to c5 in every filled cell, whatever the run's own lists and models. Until then a kind was hashed only where the run's own list of it was not empty, so run `a`'s V3D-09 lists (corruption's bare patches, its own densities) left out kinds that run `b`'s V3D-08 lists kept: seed 42 at 512 gave a and b different hashes in every run, deterministically (60 runs, half under load, no variation; no race in the placement). The check adds the pair `a42` and `b42` on that world (seed 42, 512, every stage), both with `--no-boulders --textures generated` (T172 fails on that world's rock models with boulders on, a matter of its own). Note that since the V3D-09 trim, run `b` builds its cover on worker threads too, so T70 compares two configurations rather than worker against main thread; T68 checks every worker-built buffer against the check's own main-thread placement.

**(r4)** T65 also compares each near node's range with `lod_node_range`; T67 checks the model shader and every LOD's switch. Run `a` adds the control checks:

| Id | Check |
| --- | --- |
| T81 | the mouse is captured by default when interactive, never in a check run |
| T82 | Ctrl boosts, Shift does not; the key line |
| T83 | a ray down onto the first marker gives its text |
| T84 | the ground at cell (N/2, N/2 + 3) |
| T85 | a lone far-tier tree from above gives its kind, species, slot and asset |

Check time after the second round: 95 s on `linux-gcc-release`, 252 to 254 s on `linux-gcc-debug` run alone (an interactive preview was open on the machine; not trimmed further). V3D-09 trimmed it back to 242 s and then 225 s. `gdext-headless-check` is unchanged.

Expected cost: about 15 s more in `linux-gcc-release` (model load about 2 s per run, the cover path), about 35 s in `linux-gcc-debug` (to about 240 s of the 300 s timeout). If debug passes 260 s, run `b` drops `--models`' load with `--models placeholder` already given and run `c` gains `--no-trees`.

### 12.3 Screenshots (the engineer judges from these)

V3D-07 12.3's `X`, `OUT`, `W` and spots, all heading 300; `OLD="--look-v3d07 all"`.

```
D=$OUT/v3d08
for v in "rough 664 440" "foot 568 392" "calm 584 232"; do set -- $v
  for h in "2 -6" "20 -12" "300 -35"; do set -- $1 $2 $3 $h
    X $W --at $2 $3 --above $4 --heading 300 --pitch $5 $OLD --screenshot $D/v3d08-$1-$4-before.png
    X $W --at $2 $3 --above $4 --heading 300 --pitch $5      --screenshot $D/v3d08-$1-$4-after.png; done; done
X $W --at 584 232 --above 2 --heading 300 --pitch -6 --ground-cover off --screenshot $D/v3d08-calm-2-nocover.png
X $W --at 584 232 --above 20 --pitch -89 $OLD --screenshot $D/v3d08-grass-down-before.png   # and -after
X $W --at-forest --above 2 --pitch -4 $OLD --screenshot $D/v3d08-forest-2-before.png         # and -after
X $W --at-forest --above 40 --pitch -12 $OLD --screenshot $D/v3d08-forest-40-before.png      # and -after
X $W --at 312 328 --above 20 --heading 300 --pitch -5 $OLD --screenshot $D/v3d08-mount-20-before.png   # and -after
X $W --at 602 609 --above 40 --heading 300 --pitch -25 $OLD --screenshot $D/v3d08-village-before.png   # and -after
X $W --at 512 700 --alt 2500 --pitch -35 $OLD --screenshot $D/v3d08-far-before.png                    # and -after
X $W --at 512 512 --alt 22000 --pitch -89 $OLD --screenshot $D/v3d08-top-before.png                   # and -after
X $W --alt 30000 --pitch -10 --screenshot $D/v3d08-horizon-after.png
X $W --bench; X $W $OLD --bench; X $OUT/seed42-2048.db --bench; X $W --bench --resolution 4032x2240
```

As built, the tuning round's screenshots are `$OUT/v3d08b/<view>-final.png`: `calm-2`, `forest-2`, `forest-120`, `rough-2`, `rough-300`, `far`, and `calm-2-v3d07` with `--look-v3d07 all`. GPU figures come from `--gpu-view` (9.1).

**(r4)** The second round's screenshots are `$OUT/v3d08c/shots/<view>-r<n>.png`; the last round of each view is the one to look at: `forest-2-r5`, `forest-120-r5`, `calm-2-r5`, `calm-2-v3d07-r4`, `rough-2-r5`, `foot-20-r4`, `far-r4` with `far-nofog-r5`, and the flight `flight-r5-0` to `-7` (8 frames 25 m apart, 20 m above the forest at `--at-forest`, `--shot-sequence`) with the contact sheet `flight-r5-sheet.png`. No LOD front shows in the flight.

## 13. By hand on a GPU (Paul)

| Id | Look for |
| --- | --- |
| G37 | walking at 2 m over grassland, forest, heath, moor, scree and waste: the ground is broken up by tufts, ferns, litter and stones that suit it; no repeat of the texture is noticed |
| G38 | no edge or ring where the cover ends, standing still or walking; no tuft popping in front |
| G39 | trees, shrubs, snags and boulders read as real plants and rocks, not cartoon; they sit on the ground |
| G40 | flying at 200 m/s at 40 m and 300 m: no visible LOD pops at 40, 150 or 600 m, impostors not shimmering, far forests as dense as before |
| G41 | 60 frames per second held at the display with everything on; V and C work |

## 14. Invariants

1. The preview opens `world.db` read-only and writes nothing but `--screenshot`'s file; nothing is written under `game/` (no `.import`, no `uid`) by the preview, the prep (its output directory is outside the tree), the editor's scan or the checks.
2. `--look-v3d07 all` gives V3D-07's preview but for the HUD key line and the status lines.
3. Every tree, shrub, reed, snag and boulder has V3D-07's position, yaw, scale factor, tint and tier; the far tier's T, S_far and count are unchanged; species only choose the mesh.
4. Cover instances are a pure function of (world, seed, ground options, `--cover-density`, cell), the same for every camera path, run, thread count and platform; none stands on water, a painted river, a pad's calm core, ground at or above 40°, or rock or snow blend ≥ 128 (stones excepted on rock).
5. Each committed file's bytes and SHA-256 are those in the manifest; each source file's URL and SHA-256 are recorded.
6. Nothing from WOODLAND is committed but converted glb files of its seven named sets and, when the credits allow it, the author's textures; no NIF, DDS or Skyrim-derived file is ever in the repository. As built (r4): six sets (no snowberry), geometry only; bark and foliage atlases are CC0 (7.6 r4). No texture of the mod, or anything baked from one, is committed.

## 15. Acceptance criteria

Luma, the ground region (rows 450 to 749), the HUD exclusion, σ9 and C5 are V3D-07 12.3's.

| Id | Criterion |
| --- | --- |
| A1 | cover breaks the ground: in `calm-2-after` against `calm-2-nocover`, at least 50 % of ground-region pixels differ by more than 12 luma; the same for `rough-2` and `forest-2` against their `--ground-cover off` twins (engineer adds them) |
| A2 | repetition: in `grass-down-*`, the luma autocorrelation along x at the lag of one grassland repeat (1.5 m in pixels, from the camera's fov and 20 m) is at most 0.6 × its `before` value |
| A3 | no edge: in `calm-2-after − calm-2-nocover`, the mean difference of successive 16-row bands of the ground region never changes by more than 3 luma from one band to the next |
| A4 | from 300 m, cover is absent: the ground region of `*-300-after` equals the same view with `--ground-cover off` byte for byte |
| A5 | far look kept: `far-after` and `top-after` mean luma within ±5 % of `before`; five forest windows of `top-*` (recorded) within ±10 % |
| A6 | old look: `--look-v3d07 all` gives V3D-07's screenshot of `rough-20` byte for byte in the ground region (taken with the V3D-07 build) |
| A7 | performance: every row of 8.1 met at 1024 and 2048 (GPU times, triangles, draw calls, overdraw, cover drawn, worker and attach times) |
| A8 | load and memory: load ≤ +3.0 s, GPU memory ≤ +500 MiB over `--look-v3d07 all` |
| A9 | walk: at 5 m/s no late cover cell; at 200 m/s 2 m up, late cells counted and reported (no bound) |
| A10 | assets: U80 passes; total ≤ the budget Paul sets (Q-V3D-08-1); every source CC0 from Poly Haven or ambientCG, or one of WOODLAND's seven sets with the fields of 7.6 |
| A11 | checks: T1 to T76 and U80 to U93 pass on Linux and Windows CI; `git status` clean after the check and after a prep run |
| A12 | G37 to G41 met by Paul |

**Measured** (seed 42 at 1024; figures as recorded in the README, which gives A1 and A3 once, without saying whether before or after the tuning round, and does not re-measure them after the grass density change):

| Id | Result |
| --- | --- |
| A1 | **missed**: 44 % on grassland, 17 % in the rough patch, 9 % on forest floor (bound 50 %); 18 % on grassland with 5.3's colours as first written |
| A2 | not measured |
| A3 | **missed**: the band step reaches 6.3 luma on grassland (bound 3) |
| A4 | met: from 300 m the ground is byte for byte the `--ground-cover off` view |
| A5 | met: far, village, mountain and foothill mean luma within 1.4 % of V3D-07's; the forest from 2.5 km dark green (6.4) |
| A6 | not measured byte for byte against a V3D-07 build; every earlier check run passes with `--look-v3d07 all` |
| A7 | **missed**: GPU time 8 ms and draw calls 3,000 (8.1); triangles and cover drawn met; VR proxy, overdraw, worker and attach times not measured |
| A8 | load met (0.66 to 0.72 s); GPU memory not measured |
| A9 | not measured |
| A10 | met: U80 passes; 21.5 MB of 160 MB; sources as 7.6 (author-statement for six WOODLAND sets) |
| A11 | **partly missed**: T66, T69 and T76's mesh comparison not built; U80 to U94 and the built checks pass on Linux; Windows CI not yet run (not pushed); `git status` clean after the check and after a prep run |
| A12 | pending: not yet flown by Paul |

**(r4) Re-measured after the second round** (cover on against `--ground-cover off`, the `-r5` shots):

| Id | Result (r4) |
| --- | --- |
| A1 | **partly missed**: 55 % on grassland (`calm-2`, met); 6 % in the rough patch (rough ground halves the grass, and the view falls on a thin patch); 17 % on forest floor |
| A3 | **missed** on grassland and forest floor: largest band step 5.1 (grassland), 2.0 (rough), 3.8 (forest floor) against 3. The patches make the change from band to band uneven by design |
| A7 | triangles and draw calls **missed** at this stage (8.1 r4); met at the 1024 forest view in V3D-09 |
| A12 | Paul flew the first tuned build (2026-11-29); the second round answers it. His flight of the second round is not recorded here (V3D-09 followed) |

## 16. Risks

| Risk | Mitigation |
| --- | --- |
| Poly Haven tree scans are heavy, with leaves as dense geometry that simplifies badly | the prep's budgets and the viewing rule; a tree that cannot reach 24k/6k/400 with its outline is replaced; failing that, a slot stays placeholder (6.2's fallback) |
| Few CC0 broadleaf trees; `tree_small_02` alone reads as one tree cloned in the lowlands | Q-V3D-08-3; yaw, scale and tint already vary; WOODLAND's aspen takes 15 % of lowland broadleaf (6.2) |
| WOODLAND's permission is an author's statement on a mod page, not a licence; it can be edited or withdrawn, and the repository is already public | the quoted text, date and Paul's screenshot in the manifest (7.6); **before any public release of the game or its assets, a written confirmation from the author** (Nexus message or e-mail, kept with the screenshot) that use outside Skyrim, modification, redistribution in a public repository and sale are allowed; without it, or if the author objects, every WOODLAND slot switches to its Poly Haven fallback (one manifest change, no code change) |
| the mod's textures turn out to be photo-sourced, from other authors or from Skyrim | the texture rule of 7.6 (CC0 retexture by default); Q-V3D-08-6 |
| PyNifly cannot read a set, or Skyrim's tree shapes (leaf cards tuned for Skyrim's renderer) look wrong in Godot | that slot's Poly Haven fallback (7.6) |
| alpha overdraw near the camera in VR | opaque LOD 2, impostors, shrink fade, coverage mips; the VR proxy line; density and radius options |
| GLTFDocument at run time imports or writes from a GDExtension | W47's fallback: cgltf vendored, plain C++ reader |
| Terrain3D's mesh asset takes LODs only from a scene file, not from code | W48's fallback: far tier LOD 0 to 2 drawn by our own per-cell multimeshes within 600 m (V3D-06 W32's fallback), Terrain3D keeps the impostor only |
| impostor cards look flat from above (`top`, `far`) | normal blended with straight up; A5 measures the brightness; 3 cards (6 tris) if the far view reads as crosses |
| cover tint off against the ground at the ring | tint from the ground's own tinted texture mean (5.3); A3 |
| the check approaches its 300 s timeout in debug | 12.2's trims |
| repository growth (each replaced asset stays in history) | budget, manifest, replacements batched in one commit |

## 17. Determinism

Cover placement, species choice and `pack_foliage` are integer arithmetic on V3D-02's `mix64`; the checks compare them byte for byte. Jitter values are exact in float (multiples of 1/64). Ordering is row-major with ties broken by cell index, never by completion order (V3D-03 13). Rendering-only parts use floats and are compared with tolerances: the shader's fade, tints, decoded images, compression, the prep's simplification and bakes (committed as bytes, so run time never depends on them). Nothing reaches a world file.

## 18. To verify (engineer, before building on it)

| Id | Assumed | If false |
| --- | --- | --- |
| W47 | `GLTFDocument::append_from_buffer` on a glb with no images, from a GDExtension, headless and drawn, loads meshes without `ResourceLoader`, import or any file written | cgltf in `extern/` (build engineer), plain C++ reader (7.4) |
| W48 | a `Terrain3DMeshAsset` can be given four LOD meshes and ranges built in code (a `PackedScene` packed at run time, or its mesh setters) | 16's fallback |
| W49 | Terrain3D's mesh asset allows shadows on some LODs only, or `cast_shadows` on the whole asset costs under 1 ms with impostors | impostors cast too if cheap, else trees cast within 300 m through the near tier only |
| W50 | Poly Haven's tree, shrub and rock models are glTF with separate bark and leaf materials and leaf opacity | the prep separates by material name or the asset is replaced |
| W51 | an ambientCG leaf-set atlas with opacity exists for c3 | c3 stays empty (no hand-made art in this stage) and half of forest floor's and carr's litter density moves to c4 |
| W52 | `viewport_get_measured_render_time_gpu` gives plausible times under Xvfb | GPU time only on the real display; Paul's G41 |
| W53 | `VERTEX *= 0` plus pushing behind the far plane costs no fragments on a shrunk instance | `discard` in the fragment when s = 0 |
| W54 | keys V and C are free | 9.1's rule |
| W55 | Godot 4.7's `Image::load_dds_from_buffer` reads the mod's DDS formats (BC1, BC3, BC7) | Blender converts the DDS to PNG in step 1 (outside the tree) |
| W56 | PyNifly imports the seven sets' NIF files with usable UVs and normals | NifTools add-on; then the fallback species |

**Results:** W47 holds. W48 holds for two LODs per far id; four overflow the renderer's multimeshes on a 2048 map (6.3). W49: not recorded; far shadows come from LOD 0 and impostors cast none. W50 false in another way: the trees are glTF but far too heavy (6.1). W51 holds (`LeafSet009`). W52: GPU times are read under Xvfb and treated as indicative. W53: not measured. W54 holds. W55: not recorded. W56 false: PyNifly's native library is Windows-only; the plain-Python `nif_reader.py` is used instead (7.6).

## 19. Questions for Paul (interim readings in force until he decides)

| Id | Question | Options | Recommendation (interim) |
| --- | --- | --- | --- |
| Q-V3D-08-1 | Budget for model and cover files | (a) 160 MB: 2K leaves on full-size trees, 2K rocks, about 22 assets (135 MB) and room for 2 more; (b) 100 MB: 1K leaves and rocks, one shrub fewer, blurrier crowns close up; (c) 250 MB: 2K everywhere and more species, the repository near 450 MB | (a) 160 MB |
| Q-V3D-08-2 | Which species first, per biome | the table of 6.1 (WOODLAND's spruce, small spruce, small pine, aspen, juniper, dwarf pine and snowberry for boreal, upland, heath and alpine-edge ground; Poly Haven's broadleaf, pine, two shrubs, two snags, three rocks and six cover kinds); or conifers, rocks and cover first, the rest in a second pass | 6.1 as one set: every kind changes together, so no biome mixes cartoon and photo |
| Q-V3D-08-3 | Lowland broadleaf trees: Poly Haven has few, and some are tropical (WOODLAND's aspen fits uplands and cold forest only) | (a) the best CC0 broadleaf that passes 7.1, with the aspen mixed in at 15 %; (b) keep the placeholder broadleaf in the lowlands until a better source; (c) a Quaternius or Kenney tree (cartoon) | (a) if one passes, else (b); never (c) |
| Q-V3D-08-4 | Shadows from vegetation | (a) trees, snags, shrubs and rocks cast within the shadow range, impostors and cover not (about 1 to 2 ms here, more in VR); (b) none, as V3D-07 | (a): trees without shadows look pasted on photo ground; `--veg-shadows off` for VR |
| Q-V3D-08-5 | Ground cover reach and density | (a) to 128 m, full to 48 m, gone by 80 m, about 2.5 tufts per m² on grass; (b) shorter, 64 m (full 24, gone 40), cheaper for VR but the ring is nearer the feet; (c) longer, 256 m | (a); VR picks a lower `--cover-density` if needed |
| Q-V3D-08-6 | WOODLAND's textures: the author's statement names the models only. Please read the mod's credits | (a) keep the author's bark and foliage textures only if the credits say they are his own work, else retexture with CC0 maps; (b) always retexture with CC0 maps, whatever the credits say; (c) use the mod's textures as they are | (a); the engineer builds with CC0 textures until you have read the credits |

No `proposals.md` entry: nothing touches the design or the world file. The species tables are C++ constants, as V3D-02's densities are; the design's scatter sets in each biome's TOML (Q-V3D-02-6) still replace them later. As built, `proposals.md` has the entry "3D terrain: V3D-08 real models, what CC0 sources cannot give (2026-11-28)" for the questions below.

## 20. Questions for Paul after the build

| Id | Question | Interim reading |
| --- | --- | --- |
| Q-V3D-08-7 | Lowland broadleaf trees: keep the aspen everywhere, or find or make a lowland broadleaf (a modelled tree with leaf cards; WOODLAND's other trees are excluded by the author's statement) | the aspen, turned summer green, draws every broadleaf |
| Q-V3D-08-8 | Snags: Poly Haven has only fallen trunks; accept them as snags, or find a standing dead tree | fallen trunks |
| Q-V3D-08-9 | The WOODLAND foliage atlases are the files the mod ships under Skyrim's own texture names (a replacer's naming). Are they the author's own work, fit to commit? | read as the author's work; **the stage is not pushed until Paul confirms**; if not, retexture with CC0 foliage (`textures = "cc0"`) |
| Q-V3D-08-10 | Draw calls: 3,300 at 1024 and 4,850 at 2048 against the budget of 3,000. Raise the budget, or spend a stage on merging (fewer far species, or bigger near tiles) | budget missed and reported; no merge yet |
| Q-V3D-08-11 | A written confirmation from the WOODLAND author before any public release (16) now covers every tree and shrub in the preview | needed before any release; without it every WOODLAND slot falls back (there is no Poly Haven fallback that passes 7.1, so the kinds would go back to placeholders) |

**(r4) Answers and later state (2026-11-29):**

| Id | State |
| --- | --- |
| Q-V3D-08-7 | superseded by V3D-09: LOLIPOP oak, maple and birch (CC BY 4.0) draw the broadleaf kind; the aspen is retired (V3D-09 Q-V3D-09-3) |
| Q-V3D-08-8 | fallen trunks stay as snags; V3D-09 adds standing dead trees and stumps (slots 19 to 22, 24 to 28) |
| Q-V3D-08-9 | **decided by Paul**: no WOODLAND texture; the foliage is rendered from CC0 Poly Haven trees (7.6 r4) |
| Q-V3D-08-10 | not decided as a budget change; the 1024 forest view met 3,000 in V3D-09 (2,960 at its gate 2) |
| Q-V3D-08-11 | still open: written confirmation wanted before a public release; it now covers the three WOODLAND sets V3D-09 keeps |

## 21. Open after this stage

1. Paul's flight of the tuned build (G37 to G41) and his answers to 20.
2. Cover criteria A1 (44 %, 17 %, 9 % against 50 %) and A3 (6.3 against 3) missed; not re-measured after the tuning round.
3. GPU time over 8 ms and draw calls over 3,000 (8.1); the VR proxy, overdraw, GPU memory and the worker and attach times not measured.
4. Checks not built: T66, T69, T76's mesh comparison. The check takes 228 s of 300 s in debug; the next run added trims first.
5. Slots 0, 3, 5 and 7 have no model; slot 15 is dropped. A lowland broadleaf and a low shrub need a source.
6. W49, W53 and W55 not recorded.
7. Wind, seasons, reeds and VR stay for later stages.

**(r4) State after the second round:** item 2 is re-measured (A1 met on grassland only; A3 still missed, 15 r4). Item 3: GPU time met at the three views; triangles (10.6 M and 10.9 M) and draw calls (3,228 to 5,643) missed, taken up by V3D-09. Item 5: V3D-09 fills slots 0, 3 and 5 with LOLIPOP assets; slot 7 stays empty. Reeds became a ground-cover kind in V3D-09's fern pass. Q-V3D-08-11 is open (20).

## Revision notes

- r1 (2026-11-28): first draft for Paul.
- r2 (2026-11-28): WOODLAND is a named source for its seven model sets, by the author's statement that Paul read on 2026-11-28 (7.6: quoted text, manifest fields, texture rule, conversion with Blender and PyNifly outside the build, nothing from Skyrim committed, Poly Haven fallbacks). 6.1 reworked to 16 slots (spruce, small spruce, small pine, aspen, juniper, dwarf pine and snowberry from WOODLAND), with new weights, far ids (eight), box top 27.2 m and the budget estimate (22 assets, about 135 MB; 160 MB kept). A written confirmation from the author is needed before any public release (16). Q-V3D-08-6 is now the texture question. W55 and W56 added.
- r3 (2026-11-28): as built and tuned once. No Poly Haven trees or shrubs (too heavy, or herbs); the aspen stands for every broadleaf, turned summer green; snowberry dropped; snags are fallen trunks; the plain-Python NIF reader instead of PyNifly; prep by Blender scripts; impostor as LOD 2 with a top card; two far LODs; near LOD 0 and 1 per 64 m tile; clump-card grass and the cover shader's tuning; `species_draw`, the foliage shader and `TINT_K_FOLIAGE`; `--gpu-view`; the asset set (21.5 MB); measured budgets and criteria, with GPU time, draw calls, A1, A3 and the unbuilt checks marked missed; results of W47 to W56; "Questions for Paul after the build" and "Open after this stage".
- r4 (2026-11-29): as built and tuned twice, after Paul's flight. No WOODLAND texture: foliage atlases rendered from CC0 Poly Haven trees fitted to the WOODLAND card UVs, geometry only (7.6, Q-V3D-08-9 decided). Grass taller (0.8 m, dry 0.7 m) and denser (2,560) with the seeded patch field (4.1). Species by place and stand (6.1). Lower saturation and distance fog with `--fog` and key F (6.4). Per-instance hashed LOD switch with a dither crossfade, last LOD to 1,250 m, shrub impostor from 80 m (6.3). Options `--fog`, `--shot-sequence`, `--look-v3d07` items `fog` and `grade` (9.1). Controls: mouse look by default, Escape, Ctrl fast, Shift+N, right-held left-click picking (9.4). Tests U95 to U100 and T81 to T85 (12). Measured figures with triangles and draw calls missed at this stage (8.1, 15). Answers to 20.
