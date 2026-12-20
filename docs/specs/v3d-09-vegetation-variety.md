# V3D-09 Vegetation variety and corrupted woods

Status: **r2, 2026-11-29, as built and tuned.** r1 was approved by Paul on 2026-11-29 with the recommendations of Q-V3D-09-1 to 6 accepted, except that lilac is 5 % of lowland shrubs, not 10 % (Q-V3D-09-6). Built, tuned once by the engineer, flown by Paul and tuned again ("tune 2"), then extended by the fern pass (cover kinds c8 to c11). Sections marked **(r2)** state what was built where it differs from r1, or what r1 did not have. The record is `gdext/README.md`, "Vegetation variety and corrupted woods" and "Ferns, reeds and silver grass", the sources `gdext/src/terrain/species.*`, `corruption.*`, `cover.*`, and the manifest `game/assets/vegetation/manifest.toml`. Where a figure was not recorded, the text says "not recorded". Ninth stage of the 3D terrain viewer track (`docs/handoff-3d-terrain-viewer.md`), on top of V3D-08 r4 ("V3D-0n m" refers to their sections). It answers Paul's flight of V3D-08 (2026-11-29): "we'll need more variety; in particular we should see different types of trees in different places", and his addition: "some of these dead and uglier trees could be placed in more evil areas showing the corruption of those places".

**Paul's rulings this stage rests on (2026-11-29).** No WOODLAND texture (its model shapes may stay for now; Q-V3D-09-3). The game is open source, never sold; code stays MIT. **Licence policy of 2026-11-29:** assets may be **CC0, CC BY or CC BY-SA**, each recorded per asset, with a credits file. Rejected: non-commercial, no-derivatives, licences forbidding redistribution, anything derived from a commercial game, AI-generated assets (the 27-species "AI-generated under direction" pack is rejected), and Tree It trees whose texture origin is unknown. Paul viewed the LOLIPOP previews and approved them all.

**No world change.** The stage reads `world.db` (geography layers, and the history through the `worldgen` public API as V3D-05 already does) and writes nothing to it or to the source tree at run time. Nothing under `worldgen/`, `tools/worldgen-cli/`, `game/data/` or the schema changes. Every position, yaw, scale and tint of trees, shrubs, reeds, snags and boulders is V3D-08's; this stage changes which species and variant is drawn at each instance, adds cover kinds, and adds corruption. (r2) Dead trees, stumps and snags also get a keyed per-instance variation (3.2); their placement is unchanged. Owner: viewer engineer.

**Not in this stage:** towns, houses, site models; roads; carved rivers and water; wind; seasons (the LOLIPOP packs carry spring, autumn and winter atlases; only summer is committed, the rest is noted for a seasons stage); ivy; a year bar in 3D (corruption follows `--year` at open, V3D-05); VR itself (costs stated, 8.3); a tree generator (described as a fallback, 4.3); heather, gorse, mushrooms, alder, willow, ash, lime, larch and yew (3.3).

## 1. Purpose

Three things. **Variety by place**: real, consistent tree and shrub sets (mainly LOLIPOP, CC BY 4.0) with several variants each, placed by community rules at three scales (region, stand, instance) from altitude, aspect, wetness, poverty, slope and distance to the coast, so that crossing the map one meets oak-maple lowland woods, birch along rivers and fens, pine heath, fir on mountain flanks, and stunted pine at the tree line. **Corrupted woods**: a corruption value per place from what the history records (lairs, living monsters, blight, undead, lost holds, evil-held land) turns living trees into dead and gnarled ones, thins shrubs, dries grass and darkens the ground, and recovers as the shown year moves past the cause. **Licences in practice**: CC BY fields in the manifests, licence texts beside the assets, and a generated `CREDITS.txt` kept in step by a test. All of it without more draw calls than V3D-08.

## 2. Parts

| Area | Files | Contents |
| --- | --- | --- |
| species (plain C++) | `species.hpp`, `.cpp` | the slots (3.1), variants (3.2), `place_class` (5.1), `species_draw_v9` (5.3), `dead_slot_of`, `instance_floats`, the tile cap (8.2), manifest checks for CC BY (6) |
| corruption (plain C++) | `corruption.hpp`, `.cpp` | sources from the history (7.2), the grid (7.3), effects (7.4), `corruption_wooded_source` (9), the info text |
| cover (plain C++) | `cover.*` | `cover_candidates_v9`, kinds c6 to c11 and atlas cells (3.4), corruption effects on cover (7.4) |
| credits (plain C++) | `credits.hpp`, `.cpp` | `credits_text(manifests)` (6.4), used by U-tests only |
| scene | `terrain_preview_species.cpp` (class atlases, far tier, status, bench), `terrain_preview_corruption.cpp` (grid, colour map, key X), `terrain_preview_models.cpp`, `_cover.cpp`, `_pick.cpp` | 8.1, materials per pack, the colour-map tint, info text |
| prep (manual) | `gdext/tools/vegetation_prep/`: `prep_pack.py` (with `derive_dead`), `prep_card.py`, `make_manifest.py`, `make_credits.py`; fern pass: `scan_cover_jobs.py`, `prep_scan_cover.py`, `add_scan_cover.py` | 4.1, 6 |
| assets | `game/assets/vegetation/`, `game/assets/CREDITS.txt`, licence texts | 3, 6 |
| tests | `gdext/tests/species_v9_test.cpp`, `corruption_test.cpp`, `credits_test.cpp`, `cover_test.cpp`; `terrain_check_species.cpp`, `terrain_check_models.cpp` | U101 to U123, T86 to T98 (10) |

## 3. The species set

### 3.1 Slots (r2: as built)

`SPECIES` has **29 slots**: V3D-08's 16, the 8 new slots 16 to 23 of r1 (`V3D09_SPECIES_SLOTS` 24), and **dead slots 24 to 28** added on Paul's word of 2026-11-29 (more dead-tree variety). LP = LOLIPOP (`lolipop_1707`, Sketchfab, CC BY 4.0); WL = WOODLAND shape with CC0 textures (V3D-08 r4 7.6); PH = Poly Haven (CC0).

| Slot | Kind | Species | Asset(s) | Variants | Height target (m, largest variant) |
| --- | --- | --- | --- | --- | --- |
| 0 | broadleaf | oak | LP "Oak trees pack (17var, LODs, seasons, gameready)" | 6 | 20 |
| 16 | broadleaf | maple | LP "Maple trees pack (lowpoly, game ready, LODs)" | 5 | 18 |
| 17 | broadleaf | silver birch | LP "Five Birch trees pack (lowpoly, LODs)" | 5 | 17 |
| 1 | broadleaf | aspen | **retired** (Q-V3D-09-3 (a)) | 0 | 14 |
| 3 | conifer | pine | LP "Pine trees pack (lowpoly, game ready, LODs)" | 6 | 18 |
| 18 | conifer | fir | LP "Realistic fir trees pack (LODS, gameready)" | 4 | 22 |
| 2, 4 | conifer | spruce, young spruce | **retired** (Q-V3D-09-3 (a)) | 0 | 18, 4 |
| 13 | conifer | small pine | WL Small pines | 1 | 3.5 |
| 19 | dead (natural) | standing dead tree | Quadra3D "Dead Trees Demo" (CC BY 4.0), the two upright trees | 2 | 12 |
| 20 | dead (blighted) | gnarled dead tree | Quadra3D, the two twisted trees | 2 | 12 |
| 21 | dead (blighted) | dead fantasy oak | yag1z "3 English Oak Set (Quercus Robur) *Updated" (CC BY 4.0), two bare trunks | 2 | 14 |
| 22 | stump | stump | That's Cool Jack "Scanned Stump Collection" (CC BY 4.0) | 3 | 0.8 |
| 24 to 28 | dead | dead oak, maple, birch, pine, fir | derived from the LP packs of slots 0, 16, 17, 3, 18 | 2 each | 20, 18, 17, 18, 22 |
| 5 | shrub | broadleaf bush | LP "Bush models pack (gameready, LODs)" | 6 | 2.5 |
| 23 | shrub | lilac | LP "Lilac bush pack (12 vars, LODs, game ready)" | 3 | 3 |
| 6 | shrub | juniper | WL Juniper; **no community weight** since tune 2 (5.2); kept for `--look-v3d08 species` | 1 | 1.5 |
| 14 | shrub | dwarf pine | WL Pine shrubs | 1 | 1.2 |
| 7 | shrub (low) | none | | | 0.8 |
| 8, 9 | snag | fallen trunks | PH (unchanged) | 1 each | 7, 5 |
| 10 to 12 | rock | unchanged | PH | 1 each | |
| 15 | | unused (V3D-08 dropped snowberry) | | | |

Every shortfall against r1 has a `[[substitution]]` row in the manifest: the Quadra3D download holds 4 trees, not 40 (none straight: the two upright ones are slot 19, the two twisted ones slot 20); yag1z's third tree was a crown of near-black twig cards that baked to a black blob; the stump collection holds three stumps.

**Dead slots 24 to 28** (`prep_pack.py`, `derive_dead`): each is made from two other source variants of its living pack. The job keeps the bark only (foliage cards gone) and drops 45 % of the loose bark parts under 12 % of the largest part's area (seeded). The second variant also loses everything above 60 to 70 % of its height (broken top). The manifest key `tint` greys (first variant) or darkens (second) the bark through the instance colour. `dead_slot_of(living)`: 0 → 24, 16 → 25, 17 → 26, 3 → 27, 18 → 28, any other slot → none.

LOD budgets in `SPECIES` (triangles, LOD 0 / 1 / 2 / 3): trees 24,000 / 6,000 / 400 / 6 (V3D-08); dead trees `DEAD_TRIS` 8,000 / 1,500 / 400 / 6; stumps `STUMP_TRIS` 1,500 / 1,500 / 200 / 6.

### 3.2 Variants

Each slot has 1 to 6 variants (`MAX_VARIANTS` 6), each its own glb with its own `height_m` and `weight` (per mille, summing to 1000 per slot; saplings and small trees weigh less). The variant's height is scaled at load so that the **largest** variant meets the slot's target and the others keep their size relative to it; V3D-02's instance scale then multiplies. Variants of one pack share one bark and one leaf material (8.2, D1).

**(r2) Per-instance variation of dead trees, stumps and snags** (`instance_floats`, key `DEAD_VARIATION_KEY` 0x6465616476617221, "deadvar!", on the instance hash): an extra yaw; a lean of at most `DEAD_LEAN_DEG` 4 degrees towards a keyed direction; a scale per axis within ±`DEAD_SCALE_PM` 150 per mille; a mirror (x negated) for half of them, drawn with two-sided bark (`model_shader_code(true)`, the normal turned to the viewer); and a bark tint jitter within ±`DEAD_TINT_PM` 100 per mille per channel. Both tiers use `instance_floats`. Other slots get none.

### 3.3 What still has no source (r2: as built)

| Gap | As built |
| --- | --- |
| bracken | not a c2 cell (the CC0 "Bracken" scan needed a Sketchfab login, and when Paul downloaded it, it held three young crosiers, not an open frond). Since the fern pass: cover kind **c8** from the CC0 autumn fern scan (3.4) |
| reed | V3D-02's placeholder reed clump (kind 3) stays. Since the fern pass: reed beds are cover kind **c10** (3.4) |
| fern | kept (PH `fern_02`); fern pass adds c9 |
| heather | waits: no CC0, CC BY or BY-SA source found |
| alder, willow | stand-ins: wet woods are birch |
| ash, lime, larch, yew | wait (4.3) |
| hawthorn, gorse | hawthorn stand-in: the LP bush; gorse waits |
| mushrooms | wait |

### 3.4 Ground cover additions (r2: as built, after tune 2 and the fern pass)

`COVER_KIND_COUNT_V9` is 12. Kinds c0 to c5 are V3D-08's, unchanged byte for byte.

| Kind | Asset | Mesh (LOD 0 / 1 triangles) | Target height (`COVER_TARGET_M_V9`) | Size range (per mille) |
| --- | --- | --- | --- | --- |
| c2 fern | PH `fern_02`, **one cell** (no bracken cell) | 72 / 18 | 0.8 m | 700 to 1,300 |
| c6 meadow herbs and flowers | `lp_meadow_herbs`: one plant each of LP Daisy, Clover, Undergrowth and Broadleaf plants packs, baked from the side (the clovers from 35 degrees above) into one 2048 × 1024 atlas of 7 cells on crossed cards | 10 / 4 | **0.65 m** (r1 0.35) | 700 to 1,300 |
| c7 tall grass | `lp_tall_grass`: the LP Grass pack's model "Grass tall high" (the six merged were 261 triangles, over budget; the five others are variations of the same cards) | 74 / 21 | 1.1 m | 700 to 1,300 |
| c8 bracken | `sc_bracken`: the two fronds of the CC0 autumn fern scan, square-on (2 cells) | 24 / 12 | 0.75 m | 670 to 1,330 |
| c9 ferns | `sc_ferns`: the frond texture of "fern grass 02" and the CC0 holly fern and autumn fern fronds (3 cells) | 36 / 8 | 0.4 m | 750 to 1,250 |
| c10 reeds | `sc_reeds`: side views of stands composed from the CC0 common and Japanese reed scans and the Reed Plants Pack's five stalks, with the silver grass scan's leaf as the green mass (4 cells) | 8 / 4 | 2.0 m | 750 to 1,250 |
| c11 silver grass | `sc_silvergrass`: tufts of 14 copies of the scan's leaf round six flowering stems (2 cells) | 6 / 4 | 1.5 m | 800 to 1,200 |

For c8 to c11 the manifest's `height_m` is the mesh's height. No geometry of any fern-pass source is drawn: every kind is cards or strips with baked atlases. The atlases level each cell's brightness to the median cell.

The atlas cell is `INSTANCE_CUSTOM.z = cell / 8`, drawn as `cell = (h >> 56) mod n` among the cells allowed on the ground type, so one kind is one multimesh per cell and LOD however many plants it shows. The c6 shader offsets by ((k mod 4) / 4, (k div 4) / 2). Atlas grid for c8 to c11: 2 × 1 for two cells, 2 × 2 for three or four.

Density (Q8 per 2 m tile, `COVER_DENSITY_V9`) and allowed cells:

| Ground type | c6 (× meadow factor on 1 only) | c6 cells | c7 | c8 | c9 | c10 | c11 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 grassland | **1200** (r1 205) | 0 to 6 | 154 where patch ≥ 650, else 0 | 26 | 0 | 0 | 13 |
| 2 forest floor | **77** (r1 51) | 4, 6 | 0 | 154 | 38 | 0 | 0 |
| 3 carr | 26 | 6 | 102 | 38 | 102 | 77 | 0 |
| 4 marsh | 0 | | 410 | 0 | 0 | 512 | 0 |
| 5 fen | 0 | | 410 | 0 | 0 | 307 | 0 |
| 6 steppe | 26 | 3, 4, 5 | 0 | 0 | 0 | 0 | 13 |
| 7 heath | 0 | | 0 | 154 | 0 | 0 | 20 |
| 8 moor | **77** (r1 51) | 1, 2, 4 | 0 | 77 | 0 | 0 | 8 |
| others | 0 | | 0 | 0 | 0 | 0 | 0 |

c2 cells: forest floor 0, 1 in the code's table, with one cell committed. c8 to c11 allow every committed cell.

- **Meadow factor** m (per mille) from V3D-08's `cover_patch` value p: 0 below 300, `(p − 300) × 2000 / 200` to 500, `(700 − p) × 2000 / 200` to 700, 0 from 700. It applies to c6 on grassland only.
- **c8 bracken factors**: altitude 1 to 400 m, falling to 0 at 900 m (under broadleaf and mixed woods); its own patch field (lattice 30 m; 0 below 450, 2.0 at 750, 2.5 at 1000: stands with gaps).
- **c9 ferns factors**: wet factor 1 + 3 × (1, 0.67, 0.33) with fresh water 1, 2, 3 cells away; patch field (9 m; 0 below 400, 2.0 from 800).
- **c10 reeds**: on land types 1 to 8 the larger of the table value and the water's edge, 768 × (1, 0.55, 0.2) for a river or lake cell (never the sea) 1, 2, 3 cells away, times the height above that water's level (full to 0.5 m, 0 at 1.5 m and below −0.6 m), flatness (full to 15 cm per m, 0 at 35) and 0.25 under trees. Then V3D-08 4.2's modifiers and a patch field (14 m; 0 below 250, 1.0 at 450, 1.6 from 800: belts with gaps).
- **c11 silver grass**: patch field (40 m; 0 below 350, 3.0 from 900: loose groups).
- **Keys**: kinds 6 to 11 continue V3D-08 4.3's loop (`ht + 64 k`, k 6 to 11), so c0 to c5 are unchanged. New patch-field keys `v3d-brak`, `v3d-fern`, `v3d-reed`, `v3d-silv`; the corruption draw `CORRUPT_THIN` 8 for c8 to c11.

**Cover colour (r2).** c6 is not tinted to the ground. Its tint is **(1.25, 1.2, 1.2)** (r1 0.9 grey). Each c6 cell gets a gain (`cell_gain[8]` in the cover shader, from the cell's covered linear luminance measured at load, `c6_cell_luma`) up to 0.9 of the grassland's tinted luminance, at most 3 (`C6_CELL_GAIN_MAX`); flower cells keep 1. Tune 2 found the broadleaf plant (cell 6) and the clovers (cells 1, 2) near black under the single tint. c7 is tinted as grass (lift 1.15). c8 and c9 are pulled to one fern green (sRGB 88, 110, 48); c10 and c11 keep their atlas hue. All four move a third of the way (in log) to the ground's luminance, lifts 1.1, 1.1, 1.0, 1.05.

## 4. Assets and the prep

### 4.1 Prep (by hand, as V3D-08 7.3 as built)

Portable Blender 4.5.16 in background mode; each archive extracted into its own new directory outside the tree (untrusted data; scripts in `gdext/tools/vegetation_prep/`). `prep_pack.py <job.json> <out>`: imports glTF (preferred) or FBX/blend, picks per variant the pack's LODs that fit the budget (8.3) or makes them, rebakes impostors with Cycles, resizes and re-encodes textures, writes glb files with no images; `derive_dead` makes slots 24 to 28 (3.1). Of each pack's two archives (underscore name: Sketchfab's glTF with `license.txt`; hyphen name: the author's upload), the engineer picks the better per pack and records which in `[[asset.source_file]]`. As built, the glTF conversions were used. Only converted glb and re-encoded textures are committed. `.gdignore` stays; loading stays `GLTFDocument::append_from_buffer` from bytes (V3D-08 7.4).

**(r2) Fixed at load:** the LOLIPOP maples carried a glTF custom channel that `add_surface_from_arrays` refused, so maples drew nothing. Custom, bone and weight arrays are now dropped at load, and a refused surface fails the set.

The fern pass uses `scan_cover_jobs.py` (the jobs and the reasons for each choice), `prep_scan_cover.py` (Blender) and `add_scan_cover.py` (copies, hashes, writes the manifest rows and the provenance; rerunnable), then `make_credits.py`.

### 4.2 Budget

Paul kept **160 MB** for `game/assets/vegetation/` (Q-V3D-09-4 (a)). **As built: 78 MB after the stage's assets, 77 MB of 160 MB as recorded after the fern pass** (the fern pass's files are 0.77 MB, the largest 0.24 MB; the README gives both totals and does not explain the difference).

Per-species limits (checked by U101): trees LOD 0 ≤ 24,000 triangles per variant (LP's "double" 37k oak is excluded), LOD 1 ≤ 6,000, impostor 6; dead trees LOD 0 ≤ 8,000, LOD 1 ≤ 1,500; shrubs LOD 0 ≤ 4,000, LOD 1 ≤ 800; stumps ≤ 1,500; branch atlas ≤ 2048 × 2048, bark ≤ 1024 × 2048; at most 6 variants per slot; every file under 50 MiB. Fern-pass cover rows: up to 4 cells for c8 to c11; `c12` is refused (U123).

### 4.3 Fallback route for missing genera (described, not built)

EZ-Tree (MIT, GLB export with LODs) or Blender's Sapling add-on can grow trunks and branch frames for ash, lime, alder, willow and larch, dressed with the LP pack atlases (credited as their pack) or CC0 cards. Not built; the route for the gaps of 3.3 in a later stage.

### 4.4 Asset list and licences (r2)

| Asset (manifest names) | Source | Licence |
| --- | --- | --- |
| `lp_oak_*` (6), `lp_maple_*` (5), `lp_birch_*` (5), `lp_pine_*` (6), `lp_fir_*` (4), `lp_bush_*` (6), `lp_lilac_*` (3), `lp_tall_grass`, `lp_meadow_herbs`; `lp_dead_oak_*`, `_maple_*`, `_birch_*`, `_pine_*`, `_fir_*` (2 each, derived) | LOLIPOP, Sketchfab | CC BY 4.0 |
| `qd_dead_natural_1`, `_2`, `qd_dead_blighted_1`, `_2` | Quadra3D "Dead Trees Demo" | CC BY 4.0 |
| `yg_dead_oak_1`, `_2` | yag1z "3 English Oak Set (Quercus Robur) *Updated" | CC BY 4.0 |
| `tj_stump_1` to `_3` | That's Cool Jack "Scanned Stump Collection" | CC BY 4.0 |
| `sc_ferns` | "fern grass 02" (Digital screen official; the file names that author, not POLYSCAN3D), with CC0 fronds | CC BY 4.0 (its `changes` name the CC0 parts) |
| `sc_reeds` | "Reed Plants Pack" (Nicholas-3D), with CC0 reed and silver grass parts | CC BY 4.0 (as above) |
| `sc_bracken`, `sc_silvergrass` | ffishAsia-and-floraZia scans, Sketchfab | CC0 1.0 by the Sketchfab API record the lead read, written into `licence_source` (the files carry only "ffish.asia \| floraZia.com"); page `https://sketchfab.com/3d-models/none-<id>` |
| `wl_juniper`, `wl_pine_shrub`, `wl_small_pine` | WOODLAND shapes | author's statement, CC0 textures (V3D-08 r4 7.6); as built 2026-12-19: CC0-1.0 by Outobugi, confirmed 2026-12-17 |
| rocks, snags, c0 to c5, terrain textures | Poly Haven, ambientCG | CC0 1.0 |

CC BY licences come from the `license.txt` of each glTF download. **Not used, and why:** "Realistic beech fern" (3d-artist-shop; no licence in its files); the western bracken scan (three young crosiers, not an open frond); the tongue fern scan (a creeping rhizome with leaves, neither a frond strip nor a stand); the hyphen-named originals of the two CC BY fern-pass packs (their glTF conversions were used); the LP small grasses (V3D-08's PH clump cards stay for c0 and c1); the yag1z third tree (3.1); the 27-species AI-generated pack and Tree It trees (Paul's rulings). No CC BY-SA asset exists.

## 5. Species by place

### 5.1 Place class (normative)

Evaluated at the instance's own cell, from data V3D-08's `species_draw_at` already carries (elevation E in m, north-facing gradient, steepness, fresh water within three cells, poor timber) plus the coast distance. First row that holds wins:

| Class | Test |
| --- | --- |
| X waste | ground type 10 |
| W wet | fresh water within 3 cells, or ground type 3, 4 or 5 |
| A alpine edge | E ≥ 1,000 m, or ground type 9 |
| C coast | sea within 60 cells (960 m), and E < 300 m |
| M montane | E ≥ 500 m, or (E ≥ 300 m and north-facing) |
| H heath and poor | ground type 6, 7 or 8, or poor timber, or steep (V3D-08's flag) |
| L lowland | otherwise |

Coast distance: an 8-neighbour BFS in cells from every cell whose biome key is `ocean`, in row-major seed order, `uint16` capped at 255; computed once at open on a worker.

### 5.2 Communities (per mille; `COMMUNITY` in `species.cpp`) (r2: shrub rows changed)

Trees (slots 0 oak, 16 maple, 17 birch, 1 aspen, 3 pine, 18 fir, 2 spruce, 4 young spruce, 13 small pine), unchanged from r1:

| Class | oak | maple | birch | aspen | pine | fir | spruce | y. spruce | s. pine |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| W | 50 | 0 | 550 | 300 | 0 | 0 | 100 | 0 | 0 |
| A | 0 | 0 | 50 | 0 | 50 | 250 | 250 | 200 | 200 |
| C | 250 | 0 | 150 | 0 | 500 | 0 | 0 | 0 | 100 |
| M | 0 | 50 | 100 | 50 | 50 | 400 | 300 | 50 | 0 |
| H | 0 | 0 | 250 | 0 | 550 | 0 | 0 | 50 | 150 |
| L | 450 | 300 | 150 | 50 | 50 | 0 | 0 | 0 | 0 |
| X | dead trees only: slot 19 600, 20 250, 22 150 | | | | | | | | |

**As built, slots 1, 2 and 4 have no mesh** (retired, 3.1), so their weights drop out and the rest are renormalised (5.3). So wet woods draw oak 50 and birch 550 of 600; alpine conifers are fir, pine, birch and small pine.

Shrubs (slots 5 bush, 23 lilac, 6 juniper, 14 dwarf pine), **as built after tune 2**:

| Class | bush | lilac | juniper | dwarf pine | r1 |
| --- | --- | --- | --- | --- | --- |
| W | 1000 | 0 | 0 | 0 | same |
| A | 0 | 0 | 0 | 1000 | 0/0/300/700 |
| C | 500 | 0 | 0 | 500 | 500/0/500/0 |
| M | 400 | 0 | 0 | 600 | 400/0/300/300 |
| H | 100 | 0 | 0 | 900 | 100/0/700/200 |
| L | 950 | 50 | 0 | 0 | same (lilac 5 %, Q-V3D-09-6) |
| X | none drawn | | | | same |

**Why the juniper went (tune 2):** on Paul's flight a young tree a few metres off drew as a flat card. It was the WOODLAND juniper at LOD 0: its leaf atlas is one nearly opaque blob on a few large cards. Its weight moved to the dwarf pine. Slot 6 stays for `--look-v3d08 species` (proposals entry "V3D-09: juniper removed from the shrub communities").

**Natural dead** (r2): in classes L, W, M and H, a living tree instance with `d = (uint32(mix64(h ^ 0x6E61746465616421) >> 32) × 1000) >> 32` ("natdead!") below `NATURAL_DEAD_PM` 20 becomes dead; d in [20, 30) (`NATURAL_STUMP_PM` 10) becomes a stump (slot 22). A natural dead tree takes **the dead slot of the living species drawn there** (`dead_slot_of`, slots 24 to 28) where it has a mesh, else slot 19.

### 5.3 The draw (normative; `species_draw_v9`)

```
if kind is not 0, 1, 2: V3D-08's species_draw (snags, reeds, rocks)
if kind == 2 and class == X: not drawn
w[s]   = COMMUNITY[class][s], only slots with a mesh
w[s]  *= KIND_FAVOUR 2  if SPECIES[s].kind == the instance's V3D-02 kind
if every w is 0: V3D-08's species_draw_at
fav    = weighted draw of w with uint32(mix64(region_key ^ class) >> 32)
         region_key = mix64(seed ^ 0x70726F76696E6365 ^ region id)     ("province"; region layer at the cell)
w[fav] *= PROVINCE_FAVOUR 3
dom    = weighted draw of w with uint32(mix64(stand ^ SPECIES_KEY) >> 32)
w[dom] *= STAND_DOMINANCE 8
slot   = weighted draw of w with uint32(mix64(h ^ SPECIES_KEY) >> 32)
stand variants: n = the slot's variant count; if n ≤ 3 all of them, else 3 drawn without replacement by weight:
         key = mix64(stand ^ 0x76617269616E7421 ^ slot)                 ("variant!")
         draw k = 0, 1, 2 with uint32(mix64(key + k) >> 32), a taken variant's weight set to 0
         (only zero weights left: the first variant not taken); kept ascending
variant = weighted draw among the stand's variants with uint32(mix64(h ^ 0x76617269616E7421) >> 32)
```

A weighted draw is "the first entry whose running sum exceeds (r × total) >> 32", entries in ascending slot order, `uint64`. Then: for shrubs, corruption row 3 (7.4); for living trees, the natural-dead rule of 5.2, then corruption rows 1 and 2 (7.4); then the tile cap (8.2).

## 6. Licences in practice

### 6.1 Manifest fields

Every asset keeps V3D-08 7.2's fields. Licence ids: `CC0-1.0`, `CC-BY-3.0`, `CC-BY-4.0`, `CC-BY-SA-3.0`, `CC-BY-SA-4.0`, and `author-statement` (WOODLAND shapes only, as V3D-08 7.6). **As built, 2026-12-19:** `author-statement` is gone; the WOODLAND shapes are `CC0-1.0` since the author's written confirmation (V3D-08 7.6, as built), with `author = "Outobugi"` and `licence_confirmed = "2026-12-17"` required, and a WOODLAND asset is recognised by its `source`. Any CC0 asset may carry an optional `author` (credited, 6.4) and, only with an author, `licence_confirmed` (the date the author confirmed the licence); `licence_confirmed` on a CC BY or BY-SA asset is refused. A CC BY or BY-SA asset also needs:

```toml
licence = "CC-BY-4.0"
title = "Oak trees pack (17var, LODs, seasons, gameready)"
author = "LOLIPOP"
author_url = "https://sketchfab.com/lolipop_1707"
page = "https://sketchfab.com/3d-models/oak-trees-pack-17var-lods-seasons-gameready-a5e4e64f9f1d4089bdcc6170a9333393"
attribution = "This work is based on \"Oak trees pack (17var, LODs, seasons, gameready)\" (<URL>) by LOLIPOP (https://sketchfab.com/lolipop_1707) licensed under CC-BY-4.0 (http://creativecommons.org/licenses/by/4.0/)"
changes = "Converted to glb; variants selected; LODs selected or reduced; impostors rebaked; textures resized and re-encoded; summer atlas only."
modified = true
ai_generated = false
licence_source = "license.txt in the Sketchfab glTF download, sha256 <hex>"
```

`attribution` is copied verbatim from the pack's `license.txt`. `modified` must be true for every converted, simplified or rebaked file. `model_manifest_problem` refuses: a licence id outside the list; any `NC`, `ND` or unknown id; a CC BY or BY-SA asset without each field above; `ai_generated` absent or true; a `[[asset.source_file]]` set without the `license.txt` it names; a CC BY-SA asset outside `game/assets/vegetation/by-sa/`. (r2) A derived dead tree's `changes` names the derivation (3.1). A CC0 scan's `licence_source` may be the Sketchfab API record (4.4).

### 6.2 Licence texts and share-alike

`[[licence]] { id, file, sha256 }`: `LICENSE-CC0-1.0.txt`, `LICENSE-CC-BY-4.0.txt`, and a BY-SA text only when such an asset exists. A BY-SA asset lives under `by-sa/<name>/` with its licence beside it. None exists.

### 6.3 Where the credits are

`game/assets/CREDITS.txt`, written by `make_credits.py` from every `manifest.toml` under `game/assets/` (`terrain/` and `vegetation/`). The engineer commits it with the manifests.

### 6.4 Credits format (normative, so the test can rebuild it)

```
Credits for the assets under game/assets/. Generated from the manifests by make_credits.py; do not edit.

Attribution required
--------------------
<attribution> Modified: <changes>
  Used as: <asset names joined by ", ", ascending>
(one entry per distinct (title, author, changes), entries ascending by title then author, bytes compared, a blank line between)

Used under the author's statement
---------------------------------
<source>: <set names> (statement of <statement_date>, quoted in the manifest)

CC0 1.0 (no attribution required; listed with thanks)
-----------------------------------------------------
<source>: <asset names joined by ", ", ascending>
```

**(r2)** One entry per **(title, author, changes)**, not (title, author), so each derived dead tree carries its own changes. The tie order among entries with the same title and author is not recorded (in the committed file a pack's own entry comes before its derived entries). LF line ends, UTF-8, one trailing newline; a section with no entries is left out.

**As built, 2026-12-19** (the WOODLAND licence note): the section "Used under the author's statement" is gone. The CC0 section has one line per distinct **(source, author, licence_confirmed)**, ascending (bytes): `<source>[ by <author>]: <names>[ (confirmed CC0 by the author on <licence_confirmed>)]`, where ` by <author>` is printed when the asset has an author that the source text does not already contain, the bracketed date when `licence_confirmed` is set, and an asset with a `set` is named by its set (otherwise by its name). The committed line for WOODLAND reads `WOODLAND - Flora Overhaul (Nexus 48926) by Outobugi: Juniper, Pine shrubs, Small pines (confirmed CC0 by the author on 2026-12-17)`. U115 builds the text with `credits_text` from the committed manifests and compares it byte for byte with `CREDITS.txt`.

## 7. Corrupted woods

### 7.1 What counts as evil (Q-V3D-09-1 (a), accepted)

Lairs, living monsters, blight, undead and lost holds count fully; land held by an evil people lightly; ordinary sacked, starved, abandoned or fled ruins not at all.

### 7.2 Sources, read through the public API (normative; as built)

The history is loaded once with `worldgen::history::load_history` and `worldgen::inspect::MarkerIndex::load`, as V3D-05 does (`corruption_facts`, then `corruption_sources`). Y = V3D-05's shown year. An event without a place (`MarkerIndex::event_place`) is left out.

| # | Source | Place | s(Y) | r0 | r1 |
| --- | --- | --- | --- | --- | --- |
| 1 | open lair (site kind 1), monster alive and awake, monster kind `wake` 1 | site | 800 | 200 | 1,200 |
| 2 | the same, monster asleep | site | 500 | 150 | 800 |
| 3 | the same, monster kind `wake` 2 (undead) or 3 (deep horror) | site | 1,000 | 300 | 1,600 |
| 4 | open lair whose monster is dead, or none | site | 200 | 100 | 400 |
| 5 | living monster with no open lair | `event_place(born_event)` | 400 | 150 | 800 |
| 6 | event `blight` with year ≤ Y | `event_place` | 1,000 × (400 − (Y − year)) / 400, ≥ 0 | 400 | 2,000 |
| 7 | event `hold_lost` with year ≤ Y | `event_place` | 900 while its monster participant is alive at Y; after its death 900 × (300 − (Y − died)) / 300, ≥ 0 | 300 | 1,500 |
| 8 | ruin with ending 2 (overrun) | settlement | 400 × (500 − (Y − ruined)) / 500, ≥ 0 | 150 | 600 |
| 9 | ruin with ending 3 (plague) | settlement | 200 × (200 − (Y − ruined)) / 200, ≥ 0 | 100 | 400 |
| 10 | region held at Y by a civilization whose race has camp 2 (evil) | every cell of the region, no falloff | 100 | | |

Integer division truncates. The radii are `SOURCE_RADII`. Not used: endings 1, 4, 5, 6; `monster_raid` events; beasts. Readers still wanted (proposals, "readers wanted for corrupted woods"): (a) the renaming rule of a `region_name` row; (b) the extent of a blight; (c) a record of ravaged land by year.

**Sources found per world (r2, gate 3):**

| World | Year | Sources | Area above 0.3 | Largest |
| --- | --- | --- | --- | --- |
| seed 49 at 512 | 6000 | 4 (an asleep troll lair, 3 evil lands) | 0.5 km² | 0.50 |
| seed 49 at 512 | 374 (first source 375) | 0 | | grid all 0 |
| seed 42 at 1024 | end | 15 (a lair, 2 overrun ruins, 12 evil lands) | 0.7 km² | 0.50 (Vifae's Deep, on bare alpine rock) |
| seed 42 at 1024 | 324 | 0 | | |
| seed 42 at 2048 | end | 35 | 23.0 km² | 1.00 (an undead host's howes); grid 9 ms |
| seed 42 at 2048 | 120 | 0 | | |

No awake lair (row 1) occurs at 512 or 1024 in these worlds.

### 7.3 The grid (normative)

One `uint16` per map cell (16 m), per mille, computed on a worker at open: for each cell centre P and each source i, d = isqrt of the squared distance in metres (int64) to the source's cell centre; fall(d) = 1000 for d ≤ r0, 0 for d ≥ r1, else (r1 − d) × 1000 / (r1 − r0); contribution = s(Y) × fall(d) / 1000; source 10 contributes s at its region's cells. c(P) = min(1000, max over i). Sources are visited in table order, then ascending id; the nearest source recorded for the info click is the one giving the maximum, ties to the earlier visited. Only cells within r1 of a point source are visited. Overlapping sources do not add up.

Per instance, stands give ragged edges: if c > 0, `c_eff = clamp(c + (int((S >> 40) & 0xFF) − 128) × 150 / 128, 0, 1000)`, else 0. (r2) S is the stand's 64-bit site hash; `Instance::stand` keeps its upper 32 bits, so the code reads `(stand >> 8) & 0xFF`. The result is the same.

### 7.4 Effects (per mille) (r2: as tuned)

| Row | Effect | Formula in c = c_eff (0 to 1000) | r1 |
| --- | --- | --- | --- |
| 1 | living tree becomes dead | 0 below 100, else **min(950, (c − 100) × 950 / 420)**: 452 at 300, 904 at 500, 950 from 542 | / 700 |
| 2 | dead model | c < 500: **the dead slot of the living species (`dead_slot_of`) 900, else slot 20; stumps (22) 100**. c ≥ 500: slot 20 450, 21 450, 22 100 | c < 500: 20 700, 22 300 |
| 3 | shrub drawn | keep = 1000 − c × 7 / 10 | same |
| 4 | grass c0 drawn as dry c1 | dry = min(1000, c × 3 / 2) | same |
| 5 | bare patches | `cover_patch`'s bare threshold raised by **min(750, 3c / 4)**; bare patches also drop c2, c3 and (fern pass) c8 to c11 | c / 4, grass only |
| 6 | flowers c6 | keep = max(0, 1000 − c × 5) | same |
| 7 | ground colour (land cells) | RGB × **(1000 − 420 s/1000, 1000 − 420 s/1000, 1000 − 300 s/1000) / 1000, s = min(1000, 2c)**: 42 % darker and a little cooler from c 500, fading to nothing with c. Rounded (v f + 500) / 1000 | (180, 220, 240) × c |

Each yes/no uses its own keyed draw: `r = (uint32(mix64(h ^ 0x636F727275707421 ^ e)) × 1000) >> 32` ("corrupt!", e the row number; the low 32 bits of the mix), true if r < the share. Row 2's draw renormalises over the slots with a mesh. Trees and shrubs keep position, yaw, scale and tint; a dead tree takes the dead slot's variant by 5.3's rule. Natural dead trees (5.2) are never counted as corrupted.

**Cover under corruption (r2):** ground cover takes row 7's factor at its tile (`CoverInstance::blight`, c / 4, applied in `cover_buffer`). c8 to c11 are also thinned with share dry × 7 / 10 (row 4's dry share) and browned towards a dead-bracken brown of the same luminance by the dry share (`CoverInstance::brown`, applied after row 7's darkening).

**Why the tuning (tuning round):** the land of an evil people (c 100) stays at about 8 % dead (was 5 %). With the stand jitter of ±150, every stand at the core of a 0.5 source is at least 565 dead. Stumps were 30 % of the dead below c 500, which kept A8 under 60 %. **Tune 2:** corrupted ground barely differed under r1's row 7 (under 10 % at a 0.5 source's core) and bare patches did not show at a blight's core. Colours tried on the way: (300, 480, 330) turned the brown litter red, (520, 380, 120) blue.

**Far dead trees (r2):** the class 2 impostor's tint is `model_tint(the asset's bark colour, MAP_DEAD_FAR 8C877F, k TINT_K_DEAD_FAR 0.6)` times the manifest tint: a weathered grey, so a blighted wood reads grey from 60 m up. The first build took the crown colour pulled to the map's dark trunk colour (and, for the derived dead trees, the living pack's leaves), which drew far dead trees as near-black crosses.

**Far trees against their models (r3, V3D-13 r17; supersedes the r2 colour above).** Paul's first flight over 2048: far dead trees drew as white cut-outs behind dark grey near ones, and far conifers brighter and flatter green than near ones. Measured on the trees that switch in one view rendered twice (every tree to 300 m a model, `--impostor-scale 2000`, against every tree from 15 m a card, `--impostor-scale 100`; quality vr, seed 42 at 2048, `--at 914 1687 --heading 284 --above 38.1 --pitch -3`): the cards drew 3.05 times (dead) and 1.34 times (conifers) the models' mean linear luminance. Causes: (1) the dead card's own grey: `model_tint` pulls a colour to the map colour's luminance, `MAP_DEAD_FAR` (0.24 linear) against the bark material's `MAP_TRUNK` (0.06), with ρ clamped at 3, so `qd_dead_*` cards were 3.8 times the model's bark; (2) the manifest tint (0.62 to 0.86 on the LOLIPOP dead trees) was multiplied into the card's tint and again through the instance colour; (3) the bark material's albedo colour is sRGB-encoded and so clamped at 1, the card's tint was not; (4) under the same light a card, its normals bent up (`up_bend` 0.45) and lit whole, is brighter than a model whose crown and branches face every way and shade each other. The bake's own colour is the bark texture's within 5 % (every dead asset), so it is not a cause. **Rules now:** a dead tree's card tint and trunk tint are its bark material's tint, `min(1, model_tint(bark colour, MAP_TRUNK, 0.25))` (the snag's map for snags), with no manifest tint (it comes with the instance colour, as for the model); every card's trunk tint is clamped the same way; each class card's brightness is `IMPOSTOR_CLASS_SHADE` (broadleaf 0.94 as before, conifer 0.70, dead tree and snag 0.60, shrub 0.94) in place of the shader's 0.94. `MAP_DEAD_FAR` and `TINT_K_DEAD_FAR` are removed. Measured after: dead cards 1.04 and conifer cards 1.01 of the models' luminance at the 2048 view (the dead tint fix alone: 1.43 and 1.34); at a 1024 alpine view (`--at-wood A --above 38 --pitch -4`) the green cards draw 0.71 of their models, so the ratio depends on the view and the sun, and a constant per class only centres it: a remaining weak point, see V3D-13 17. Check T170: every dead variant's card tint equals its LOD 0 bark material's albedo colour in linear (0.01).

## 8. Draw calls and performance

### 8.1 Far tier by class (r2: as built)

Terrain3D has **four mesh ids**, the far classes (`FAR_CLASSES` 4): 0 broadleaf, 1 conifer, 2 dead standing, 3 fallen and stumps. Each is one unit 3-card impostor mesh with a **4096 × 2048 atlas of 512 × 512 cells** (32 cells; r1 said 256 × 512 cells). The cell is in the instance colour's alpha (cell / 31); the cards' sizes, tints and top-card UV rectangle are uniform arrays (`impostor_class_shader_code`). V3D-08's snags and WOODLAND shapes were baked in other pixel layouts, resized to 512 and mapped by their own top rectangle. The near tier draws model LOD 0 and 1 of every tree, far instances included, per (slot, variant) in 64 m tiles, and per cell one impostor node per class, with a fifth class for shrubs. The impostor's far switch is 150 m (dithered, V3D-08 6.3 r4), its end 6,000 m (3,000 m for class 3). Far impostors cast no shadow. The class atlases are packed on five workers and are not built for `--look-v3d08`.

**Shadows (r2, gate 2).** Near trees cast from LOD 0 only. Past it each tree's shadow is its class impostor card: nodes `n<q>h<class>`, shadows only, over LOD 1's dithered range, every tree of the cell, far ones too. With LOD 1 casting, the LOLIPOP LOD 1 (up to 6,000 triangles against WOODLAND's 800) put 25 M triangles and 1,300 draw calls a frame into the shadow splits at the 1024 forest view. The sun's shadow opacity is **`SHADOW_OPACITY9` 0.70** with V3D-09's woods (tuning round 0.85, tune 2 0.70; 1.0 with `--look-v3d08 species`), so the floor under a closed canopy is not near black. Lit ground is unchanged.

**Biome tints (r2, tune 2).** Every `TINT_K_BY_ID` is halved: default 0.25 → 0.125, grassland 0.30 → 0.15, forest 0.55 → 0.275, carr 0.40 → 0.20, marsh 0.50 → 0.25, fen and steppe 0.45 → 0.225. The luminance match (`TINT_GAIN_BY_ID`) and the colour map (`macro_rgb`) are unchanged, so biomes still read apart from 2.5 km by brightness. The cover tints follow, since they derive from `tint_colour`.

### 8.2 Rules that hold the count

| Id | Rule |
| --- | --- |
| D1 | one bark and one leaf material per pack; all variants and LODs of a pack share them |
| D2 | far tier: four mesh ids (8.1) |
| D3 | **tile cap**: per 64 m tile (`TILE_CELLS` 4), at most `TILE_TREE_SETS` 8 (slot, variant) tree sets (groups living broadleaf, living conifer, dead and stumps) and `TILE_SHRUB_SETS` 4 shrub sets. Sets are ranked by instance count (descending, ties by slot then variant ascending). **Fallback rule as built:** an instance of a dropped set takes the first kept set of its own slot in ranked order; else the first kept set of its own group; else, for a living tree (group 0 or 1) only, the first kept set of groups 0 to 2 (the most numerous kept tree set). A dropped dead or shrub set with no kept set in its group stays as it is, over the cap, so corrupted woods keep their dead trees. Computed per tile from its candidates, so the near cell and the whole-map far tier agree. The check counts living sets only |
| D4 | cover: c2, c6 and c8 to c11 draw any number of plants as one kind (atlas cells); a kind with no instance in a cell makes no node |
| D5 | stands draw at most 3 variants of a slot (5.3) |

Gate 2 also tried tile caps of 6 and 3: 4,055 calls against 4,347 before the shadow cards. Not needed; the caps stay at 8 and 4.

### 8.3 Budgets (flat screen, RTX 4090 Laptop, Xvfb, `--gpu-view`, 300 frames)

The baseline B is V3D-08 after its second round: 6.0, 5.3 and 7.0 ms; 10.6, 7.7 and 10.9 M triangles; 3,755, 3,228 and 5,643 draw calls at the 1024 forest, 1024 rough and 2048 forest views. (r2) B was not re-measured with `--look-v3d08 all`: on this build that flag gives 5.3 ms, 8.5 M and 1,499 calls at the 1024 forest, because V3D-08's retired WOODLAND slots draw no far ids, so it is not V3D-08's picture.

| Item | Budget |
| --- | --- |
| draw calls per frame | ≤ B at every view; target 3,000 at 1024 `forest-2` |
| triangles per frame | ≤ B; target 8 M |
| GPU time at 1600 × 900 | ≤ B + 0.5 ms |
| GPU time at 4032 × 2240 (the VR proxy: two 2016 × 2240 views at 90 Hz, 11.1 ms a frame) | ≤ 9.0 ms |
| GPU memory | ≤ B + 300 MiB |
| load | models ≤ B + 2.0 s; corruption grid ≤ 300 ms at 2048 |
| tile cap | instances remapped by D3 ≤ 2 % at the bench views |

**Measured (r2)** (seed 42, Xvfb, RTX 4090 Laptop, 1600 × 900, 300 frames, Paul's viewer open, so GPU times are indicative):

| Stage | 1024 forest 2 m | 1024 rough (664, 440, heading 300) 2 m | 2048 forest 2 m |
| --- | --- | --- | --- |
| gate 2 | 5.4 ms, 7.9 M, 2,960 calls, cover 38,148 | 4.9 ms, 4.7 M, 2,697, cover 62,774 | 5.7 ms, 7.6 M, 3,913, cover 35,306 |
| tuning round | 5.5 ms, 7.94 M, 2,984, cover 38,681 | 5.5 ms, 5.2 M, 2,767, cover 65,549 | 5.6 ms, 7.64 M, 3,915, cover 35,799 |
| tune 2 | 3.9 ms, 7.95 M, 2,992, cover 38,681 | 3.6 ms, 5.2 M, 2,765, cover 69,737 | 3.6 ms, 7.63 M, 3,915, cover 35,799 |
| fern pass | 7.98 M, **3,025** calls, cover 43,696 | 5.22 M, 2,791, cover 70,762 | 7.65 M, 3,933, cover 39,679 |

Fern-pass GPU times were 10 to 12 ms on a loaded machine and are not comparable. At 2048 the far tier holds four ids at the 2,000,000 budget, with no "Null MM". The forest triangles are 20,000 under 8 M after the fern pass, so the next cover change there trims first (c2's 72-triangle fern, 1.2 a tile on forest floor, is the largest single cost).

| Budget | Result |
| --- | --- |
| draw calls ≤ B | met at every view and stage |
| target 3,000 at 1024 forest | met to tune 2 (2,992); **missed by 25** after the fern pass (3,025) |
| triangles ≤ B, target 8 M | met (at most 7.98 M) |
| GPU time ≤ B + 0.5 ms | met to tune 2; fern pass not comparable |
| VR proxy at 4032 × 2240 | not recorded |
| GPU memory | not recorded |
| model load | not recorded; corruption grid 9 ms at 2048 (met) |
| tile cap remap ≤ 2 % | not recorded |

## 9. Options, keys, info click (r2: as built)

| Option | Meaning |
| --- | --- |
| `--corruption on\|off` | default on; off: no effect of 7.4, colour map as V3D-08 |
| `--look-v3d08 <list>` | `all`, or a comma list of `species` (V3D-08's slots and `species_draw_at`), `cover` (c0 to c5 only), `corruption`, `far` (V3D-08's far ids). **`far` implies `species`** (the old far ids need V3D-08's draw). `--look-v3d07 all` implies `--look-v3d08 all` |
| `--at-wood <W\|A\|C\|M\|H\|L\|X>` | start 2 m above the stand site nearest the map centre whose class is that and that has at least 60 trees within 150 m |
| `--at-corruption` | **as built:** start 40 m above the most wooded point source: rows 1 to 9 with s ≥ `AT_CORRUPTION_MIN_S` 300, the most tree candidates (V3D-02 kinds 0 and 1) within its r0 (`corruption_wooded_source`, ties the earlier source in 7.3's order); else the cell of largest c (ties lowest index). Its log line names the source, the trees within r0 and the dead share drawn there |
| `--hud on\|off` | **new:** off hides the HUD, the status lines, the open button and the markers, for screenshots. Markers still load, so corruption is unchanged |

Refusals: `--corruption <v>: on or off`; `--look-v3d08 <v>: all, or a comma list of species, cover, corruption, far`; `--at-wood <v>: one of W, A, C, M, H, L, X`; `--hud <v>: on or off`; `--at-wood cannot be combined with --at-corruption`; `--at-wood` (or `--at-corruption`) `cannot be combined with --at, --at-forest or --at-marker`. No history (or `--no-markers`): corruption is 0 everywhere, status `corruption: none (no history)`.

`--at-corruption` resolves to: seed 42 at 1024, cell (774, 612), the overrun ruin of Flyn Glade (s 301, 941 trees); seed 42 at 2048, cell (1128, 1540), the blight of 5920 (s 800, 3,938 trees, the best showcase); seed 49 at 512, cell (362, 301), the troll lair (s 500, 30 trees). Seed 7 at 1024 with `--monster-pressure high` has no point source of 300 or more with a tree. The cells `--at-wood` resolves to are not recorded.

Key **X**: corruption on or off. **As built it reopens the world** (as keys G and V). `colour_image()` stays the uncorrupted map (the earlier checks compare it); Terrain3D imports `imported_colour_image()`. `HUD_KEYS` gains `, X corruption`.

**Info click** (right mouse held, left click on a model; V3D-08 r4 9.4): `<species> (<variant name>), asset <name>; "<title>" by <author>, <licence id>` (CC0: `<source>, CC0-1.0`; WOODLAND: `WOODLAND shape, author's statement; CC0 textures`, as built 2026-12-19 `WOODLAND shape by <author>, CC0-1.0; CC0 textures`), then `; corruption 0.62 from <source text>, <D> m <bearing>` (a row 10 source: no distance) or `; corruption 0`, then for a dead tree or stump `; natural dead` or `; dead by corruption`. Source texts: `lair <site name> of <monster name> (<kind name>)`, `blight of <year>`, `hold lost in <year>`, `ruin of <settlement name> (overrun|plague, <year>)`, `land of <civilization name> (<race plural>)`, `<monster name> abroad`. The fraction is two decimals, truncated.

Status: `species: <n> slots, <v> variants from <p> packs; tile cap remapped <r> per mille`; `corruption: <k> sources at year <Y>, <a> km² above 0.3, largest <c> at <name>` (a to one decimal), `corruption: off` or `corruption: none (no history)`. Bench: `UNMAPPED-TERRAIN-BENCH: corruption: sources <k>, grid <ms> ms; species: sets per tile mean <m>, max <M>, remapped <r>`. Since the fern pass `--gpu-view` also prints `view cover: <label>: held per kind` (c0 to c11). Key C and `--ground-cover`, `--cover-radius` and `--cover-density` cover c6 to c11; `--look-v3d08 cover` draws c0 to c5 only.

## 10. Tests (r2: ids as built)

### 10.1 Unit tests (`gdext-terrain-tests`, no Godot)

r1's U98 to U114 are numbered **U101 to U117** (U98 to U100 went to V3D-08's controls). Added: U118 and the fern pass's U119 to U123.

| Id | r1 id | Test |
| --- | --- | --- |
| U101 | U98 | the manifest: version 2 fields, budgets, licences, refusals |
| U102 | U99 | `place_class`: each row of 5.1 and the order |
| U103 | U100 | coast BFS on a 16 × 16 map against the test's own copy |
| U104 | U101 | `COMMUNITY` sums and `species_draw_v9` against the test's own copy (updated in tune 2) |
| U105 | U102 | variants: stand subsets and instance shares |
| U106 | U103 | natural dead and stumps |
| U107 | U104 | tile cap: 8 tree and 4 shrub sets, the remap and its ties |
| U108 | U105 | placement untouched with species and corruption on |
| U109 | U106 | corruption sources: one of each row of 7.2 before, at and after each event |
| U110 | U107 | the grid: fall, max not sum, nearest and ties, boxes against a full scan |
| U111 | U108 | `c_eff`: 0 stays 0, range and clamp |
| U112 | U109 | effects: each share of 7.4 over 10^5 instances (updated in tune 2) |
| U113 | U110 | cover c6 and c7, atlas cells, corruption swaps; c0 to c5 as V3D-08 (updated in tune 2) |
| U114 | U111 | options and refusals of 9 |
| U115 | U112 | credits: the format of 6.4 and the committed `CREDITS.txt` |
| U116 | U113 | info text: licence forms, each source text, natural and corrupted dead |
| U117 | U114 | variety over seed 42 at 1024: A1 to A4 (needs the world file; 11) |
| U118 | | dead trees of the living species and their variation (3.1, 3.2) |
| U119 | | c8 to c11: densities, patch factors, altitude, wet and reed-edge rules |
| U120 | | `fresh_water_near`: rings, lake level, the sea ignored |
| U121 | | c8 to c11 placement: grounds, reeds only on wet ground or near fresh water, none along the sea, deterministic |
| U122 | | c8 to c11 under corruption: thinned, browned, bare patches; the buffer browns |
| U123 | | the fern pass's manifest rows: covers c8 to c11, cells, budgets, `c12` refused |

Tune 2 also updated U77. `gdext-terrain-tests` had 129 cases at gate 2 (96 s debug); the count after the fern pass is not recorded.

### 10.2 Terrain check (no new run)

r1's T77 to T88 are numbered **T86 to T97** (T81 to T85 went to V3D-08's controls). T98 is the fern pass's.

| Id | r1 id | Run | Check |
| --- | --- | --- | --- |
| T86 | T77 | a | mesh sets per (slot, variant), triangles, materials per pack |
| T87 | T78 | a | four far ids, instances and atlas cells |
| T88 | T79 | a | the 32 nearest near cells' tile and impostor buffers; living sets per 64 m tile |
| T89 | T80 | a | cover c0 to c7 (c8 to c11 since the fern pass) |
| T90 | T81 | a | corruption grid |
| T91 | T82 | a | dead shares at the strongest source and at the peaceful forest cell, printed. The expected share counts standing dead only (0.9 of row 1) |
| T92 | T83 | c | key X, one synchronous reopen; "on again" is not reopened |
| T93 | T84 | a | year 0 gives a grid of all 0 (instead of a scan for the first source's year) |
| T94 | T85 | a | status, HUD, bench and info lines |
| T95 | T86 | c | markers at `--ground-detail 8 --no-boulders`: corruption computed |
| T96 | T87 | | five refusals |
| T97 | T88 | b | V3D-08's run b is now `--look-v3d08 all --no-boulders`: V3D-08's far ids, near sets and cover (no longer on the main thread; the `--veg-threads 0` run covers that) |
| T98 | | a | the four fern-pass assets loaded, bracken present at the forest view, every c8 to c11 instance of the filled cells on its grounds and reeds by wet ground or fresh water |

Trims for time: the `--no-markers` run rides with `--veg-radius 0`, the detail run without markers uses `--ground-detail 2`, the near path (T17 to T24) no longer flies in the real-texture and `--model-root` runs. Check time on `linux-gcc-debug` run alone: 242 s at gate 2 (277 s before the trims), 226 s after the tuning round, 225 s after tune 2; on `linux-gcc-release` 92, 92 and 87 s. The fern pass's time is not recorded. `gdext-headless-check` is unchanged. The build with `UNMAPPED_BUILD_GDEXT=OFF` is untouched.

## 11. Acceptance criteria

Windows for A1 to A3: on seed 42 at 1024, the 512 m squares of the map whose cells are at least half forest-bearing land (types 1 to 10 with trees); "dominant" is the slot with the most tree instances in the square.

| Id | Criterion | Result (r2) |
| --- | --- | --- |
| A1 | at least 7 distinct dominant tree slots; oak, birch, pine and fir (or spruce) each dominant in at least 5 windows | enforced by U117, which passes; the counts are printed by the test and not recorded |
| A2 | no tree slot holds more than 30 % of all tree instances; no shrub slot more than 50 % | **missed**: U117 records it as a warning; the pine and the broadleaf bush exceed it with 5.2's weights. Figures not recorded |
| A3 | at least 35 % of horizontally adjacent window pairs differ | enforced by U117, passes; figure not recorded |
| A4 | class W: birch and aspen ≥ 70 %; A: fir, spruce and the two small conifers ≥ 80 %; L: oak and maple ≥ 60 % | printed by U117, not enforced; figures not recorded |
| A5 | no instance changes slot or variant between near and far | T87, T88 pass |
| A6 | `--look-v3d08 all` gives V3D-08's `forest-2` byte for byte in the ground region | not measured; `--look-v3d08 all` is no longer V3D-08's picture (8.3) |
| A7 | every row of 8.3 | partly met (8.3): calls and triangles met; the 3,000 target missed by 25 after the fern pass; VR proxy, memory, model load and remap share not recorded |
| A8 | within r0 of the check world's strongest source, dead trees ≥ 60 % (and recorded on seed 42 at 1024) | met on the check world (seed 49 at 512, the troll lair, s 500): **76.7 %** standing dead of 30 trees (40 to 53 % before the tuning round). Seed 42 at 1024: not shown; its only strong source is on rock |
| A9 | dead trees ≤ 3 % around the peaceful cell | met: **2.1 %** of 615 trees |
| A10 | a blight's contribution is 0 at its year + 400 (or a hold lost's at monster death + 300) | U109 passes; a world event not recorded |
| A11 | U101 and U115 pass; total ≤ 160 MB; every asset CC0, CC BY or the WOODLAND statement; no AI-generated or unknown-texture asset | met: 77 MB |
| A12 | checks pass on Linux and Windows CI; `git status` clean after the check and a prep run | Linux: `gdext-terrain-tests`, `gdext-terrain-check` and `gdext-headless-check` pass on `linux-gcc-debug` and `linux-gcc-release`; Windows CI not recorded |
| A13 | Paul's flight (G42 to G45) | flown on 2026-11-29; his six notes became tune 2. A judgement per G item is not recorded |

By hand (Paul): **G42** different woods recognisable in different places; **G43** the info click names species, author and licence; **G44** corrupted woods read as sick, gradual at their edge; **G45** no pop between near and far trees.

### 11.1 Known weak points (r2)

- Flowers were sparse at 10 to 30 m after the tuning round (the c6 atlas is mostly herbs, and the grade's saturation 0.62 mutes them); tune 2 doubled their density and lifted the herb cells. Not re-judged.
- `--at-wood` picks the stand site nearest the centre with 60 trees within 150 m. On seed 42 at 1024 this is often a slope or inside a crown, and class A has no such site there.
- From 60 m outside a corrupted wood, the dead trees past 150 m are impostors and read as a darker band, not as dead trees (tune 2's grey far tint helps from 60 m up).
- Corruption at 0.5 or more among trees cannot be shown on seed 42 at 1024: its only strong source is on rock.
- The shadow cards past LOD 0 show no card shapes or pop at 2 and 40 m; left as built.
- Ferns under a closed canopy are dark and hard to see; silver grass is sparse enough that `silvergrass-plain` shows none; from 30 m the reed belt reads as dots at the end of the 80 m cover range; bracken and ferns share frond textures and differ only by shape, size and place.
- The final tuning-round screenshots `corrupt-ground`, `wood-*` and `forest-floor` predate two late changes (c6 density 300 → 600, stumps 300 → 100 below c 500).
- A2 is missed (11).

## 12. Notes for the lead session

Recorded in `proposals.md`: "3D terrain V3D-09: readers wanted for corrupted woods, and engine friction (2026-11-29)", and (r2) "V3D-09: juniper removed from the shrub communities (2026-11-29)". The design's scatter sets in each biome's TOML (Q-V3D-02-6) should in time take over `COMMUNITY` and the effects of 7.4, which are C++ constants here.

## 13. Views Paul will fly

`X` as V3D-08 12.3, `W` seed 42 at 1024.

```
X $W --at-wood L --pitch -4         X $W --at-wood W --pitch -4         X $W --at-wood H --above 20 --pitch -10
X $W --at-wood M --above 40 --pitch -15   X $W --at-wood A --above 20 --pitch -10   X $W --at-wood C --above 20
X $W --at-corruption --pitch -20    X $W --at-corruption --corruption off --pitch -20
X $W --at 512 700 --alt 2500 --pitch -35  (variety from the air)     X $W --at-forest --above 2 --look-v3d08 all
X $W --at-corruption --year 0       (before every source: a healthy wood)
```

(r2) Add `--hud off` for clean pictures. The best corruption showcase is seed 42 at 2048 (`--at-corruption`, the blight of 5920). Pictures: `~/.cache/the-unmapped/out/v3d09/` (gate shots), `v3d09/final/` and `v3d09/tune/` (tuning round), `v3d09/tune2/<item>-before|after.png` (tune 2), `v3d09/ferns/` with `options.txt` (fern pass).

## 14. Risks

| Risk | State (r2) |
| --- | --- |
| LP trees and WL shapes look like two styles side by side | Q-V3D-09-3 (a) applied: aspen, spruce and young spruce retired; small pine, dwarf pine and (unweighted) juniper kept |
| far atlas cell in Terrain3D's instance colour not possible (W57) | W57 holds: the cell is in the instance colour's alpha |
| moving model LODs out of the far tier raises near cost | measured: within B; shadow cards past LOD 0 |
| corruption greys too much of a monster-heavy world | source 10 light, max not sum, A9 met; `--corruption off` |
| the Quadra3D "Demo" is a sample of a paid set | its record is CC BY 4.0, kept with its `license.txt`; it holds 4 trees |
| LP's `license.txt` covers the model; oak textures from the author's file-sharing folder | only the summer set from the glTF download is committed |
| check time in debug | no new run; 225 s |

## 15. Determinism

All species, variant, place, tile-cap and corruption arithmetic is integer on V3D-02's `mix64`, in row-major order with ties by index; the coast BFS and the grid are visited in a fixed order and use max. The history is read through the public API only. Rendering parts (atlases, the colour-map multiply, shaders, the float lean, scale, mirror and tint of `instance_floats`) are compared with tolerances. Nothing reaches a world file.

## 16. To verify (results, r2)

| Id | Assumed | Result |
| --- | --- | --- |
| W57 | Terrain3D's instancer keeps a per-instance colour the foliage shader can read | holds (cell / 31 in the alpha) |
| W58 | LP glTF downloads hold LOD meshes as separate nodes with shared materials, summer textures | not recorded; the glTF downloads were used |
| W59 | Terrain3D accepts four ids with a single impostor LOD and the dither margin | holds: four ids, no "Null MM" at 2048 |
| W60 | the colour map can be multiplied at open without reimporting | holds in effect: Terrain3D imports `imported_colour_image()`, the corrupted copy; key X reopens the world |

## 17. Questions for Paul (answered)

| Id | Question | Answer |
| --- | --- | --- |
| Q-V3D-09-1 | Which history counts as evil | (a), as 7.1 and 7.2 |
| Q-V3D-09-2 | Which gaps to fill now | (a): bracken and reed from CC0 scans; built in the fern pass as cover kinds c8 and c10 |
| Q-V3D-09-3 | WOODLAND shapes once better trees exist | (a): aspen, spruce and young spruce retired; small pine, juniper and dwarf pine kept |
| Q-V3D-09-4 | Budget for `game/assets/vegetation/` | (a): 160 MB |
| Q-V3D-09-5 | Flowers and herbs in meadows | (a): c6 |
| Q-V3D-09-6 | Lilac is a garden shrub | lilac at **5 %** of lowland shrubs (not 10 %) |
| licences | Which licences | Paul, 2026-11-29: CC0, CC BY and CC BY-SA accepted and recorded per asset; no non-commercial, no-derivatives, AI-generated or commercial-game-derived assets |

Still open from V3D-08: the WOODLAND author's written confirmation before a public release (Q-V3D-08-11), now for three sets.

## Revision notes

- r1 (2026-11-29): first draft for Paul. The LOLIPOP oak pack is present with its `license.txt`, so oak is a firm species and the tree generator only a described fallback.
- r2 (2026-11-29): as built and tuned. 29 slots with dead slots 24 to 28 derived from the living LOLIPOP trees, and keyed per-instance variation of dead trees, stumps and snags (3.1, 3.2); aspen, spruce and young spruce retired; asset shortfalls and the asset list with licences and skipped packs (3.1, 4.4). Cover as built after tune 2 and the fern pass, c8 to c11 (3.4). `COMMUNITY` shrub rows without the juniper, with the reason; natural dead through `dead_slot_of` (5.2). Credits per (title, author, changes) (6.4). Sources found per world (7.2). Tuned dead share, dead model and stump share, ground darkening, bare patches, cover under corruption, far dead impostor colour (7.4). Far tier as built (512 × 512 cells), shadows from impostor cards past LOD 0, shadow opacity 0.70, halved biome tints (8.1). Tile cap fallback rule (8.2). Measured budgets (8.3). `--at-corruption` rule, `--hud`, `--look-v3d08 far` implying `species`, key X reopening the world (9). Test ids as built, U101 to U123 and T86 to T98 (10). Acceptance results and weak points (11). Answers to the questions (17).
- r3 (2026-12-09, V3D-13 r17): far trees against their models (7.4): dead cards take the model's bark tint, the manifest tint once, a per-class card brightness; `MAP_DEAD_FAR` removed; check T170.
- As-built note (2026-12-19, no revision bump): the WOODLAND sets are CC0-1.0, credited to Outobugi with the confirmation date 2026-12-17 (6.1, 6.4, 9, and V3D-08 7.6); the licence id `author-statement` and its credits section are removed. Lead's licence note in `proposals.md` of 2026-12-17.
