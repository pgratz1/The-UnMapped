# V3D-09 Vegetation variety and corrupted woods

Status: **r1, 2026-11-29, approved by Paul on 2026-11-29 with the recommendations of Q-V3D-09-1 to 6 accepted, except that lilac is 5% of lowland shrubs, not 10% (Q-V3D-09-6: the lowland shrub weights of 6.x read L 950/50/0/0).** Ninth stage of the 3D terrain viewer track (`docs/handoff-3d-terrain-viewer.md`), on top of V3D-08 r3 and its second tuning round as recorded in `gdext/README.md`, "Real models and ground cover" ("V3D-0n m" refers to their sections). It answers Paul's flight of V3D-08 (2026-11-29): "we'll need more variety; in particular we should see different types of trees in different places", and his addition: "some of these dead and uglier trees could be placed in more evil areas showing the corruption of those places".

**Paul's rulings this stage rests on (2026-11-29).** No WOODLAND texture (its model shapes may stay for now; Q-V3D-09-3). The game is open source, never sold; code stays MIT. Assets may be **CC0, CC BY or CC BY-SA**, each recorded per asset, with a credits file. Still rejected: non-commercial, no-derivatives, licences forbidding redistribution, anything derived from a commercial game, AI-generated assets (the 27-species "AI-generated under direction" pack is rejected), and Tree It trees whose texture origin is unknown. Paul viewed the LOLIPOP previews and approved them all.

**No world change.** The stage reads `world.db` (geography layers, and the history through the `worldgen` public API as V3D-05 already does) and writes nothing to it or to the source tree at run time. Nothing under `worldgen/`, `tools/worldgen-cli/`, `game/data/` or the schema changes. Every position, yaw, scale and tint of trees, shrubs, reeds, snags and boulders is V3D-08's; this stage changes which species and variant is drawn at each instance, adds cover kinds, and adds corruption. Owner: viewer engineer.

**Not in this stage:** towns, houses, site models; roads; carved rivers and water; wind; seasons (the LOLIPOP packs carry spring, autumn and winter atlases; only summer is committed, the rest is noted for a seasons stage); ivy (needs placement on trunks and walls; later); a year bar in 3D (corruption follows `--year` at open, V3D-05); VR itself (costs stated, 9); a tree generator (described as a fallback, 4.3).

## 1. Purpose

Three things. **Variety by place**: real, consistent tree and shrub sets (mainly LOLIPOP, CC BY 4.0) with several variants each, placed by community rules at three scales (region, stand, instance) from altitude, aspect, wetness, poverty, slope and distance to the coast, so that crossing the map one meets oak-maple lowland woods, birch along rivers and fens, pine heath, fir and spruce on mountain flanks, and stunted pine at the tree line. **Corrupted woods**: a corruption value per place from what the history records (lairs, living monsters, blight, undead, lost holds, evil-held land) turns living trees into dead and gnarled ones, thins shrubs, dries grass and darkens the ground, and recovers as the shown year moves past the cause. **Licences in practice**: CC BY fields in the manifests, licence texts beside the assets, and a generated `CREDITS.txt` kept in step by a test. All of it without more draw calls than V3D-08.

## 2. Parts

| Area | Files | Contents |
| --- | --- | --- |
| species (plain C++) | `species.hpp`, `.cpp` | the new slots (3.1), variants (3.2), `place_class` (5.1), `species_draw_v9` (5.3), the tile cap (8.2), manifest checks for CC BY (6) |
| corruption (plain C++) | new `corruption.hpp`, `.cpp` | sources from the history (7.2), the grid (7.3), effects (7.4) |
| cover (plain C++) | `cover.*` | kinds c6, c7 and atlas cells (3.4); corruption swaps (7.4) |
| credits (plain C++) | new `credits.hpp`, `.cpp` | `credits_text(manifests)` (6.4), used by U-tests only |
| scene | `terrain_preview_models.cpp`, `_cover.cpp`, `_pick.cpp`, new `terrain_preview_corruption.cpp` | far classes (8.1), materials per pack, the colour-map tint, key X, info text |
| prep (manual) | `gdext/tools/vegetation_prep/`: `prep_pack.py` (new), `prep_card.py`, `make_manifest.py`, new `make_credits.py` | 6.1 |
| assets | `game/assets/vegetation/`, `game/assets/CREDITS.txt`, licence texts | 3, 6 |
| tests | `gdext/tests/species_test.cpp`, new `corruption_test.cpp`, `credits_test.cpp`; `terrain_check_models.cpp` | U98 to U114, T77 to T88 (10) |

## 3. The species set

### 3.1 Slots

V3D-08's 16 slots stay; empty ones are filled and slots 16 to 23 are added (`SPECIES` grows to 24). LP = LOLIPOP (`lolipop_1707`, Sketchfab, CC BY 4.0); WL = WOODLAND shapes with CC0 textures (V3D-08 second round); PH = Poly Haven.

| Slot | Kind | Species | Source pack | Variants committed (at most) | Height target (m, largest variant) |
| --- | --- | --- | --- | --- | --- |
| 0 | broadleaf | oak | LP "Oak trees pack (17var, LODs, seasons, gameready)" | 6 (large to sapling) | 20 |
| 16 | broadleaf | maple | LP "Maple trees pack" | 5 | 18 |
| 17 | broadleaf | silver birch | LP "Five Birch trees pack" | 5 | 17 |
| 1 | broadleaf | aspen | WL Aspen (kept; Q-V3D-09-3) | 1 | 14 |
| 3 | conifer | pine | LP "Pine trees pack" | 6 | 18 |
| 18 | conifer | fir | LP "Realistic fir trees pack" | 4 | 22 |
| 2, 4, 13 | conifer | spruce, young spruce, small pine | WL (kept; Q-V3D-09-3) | 1 each | 18, 4, 3.5 |
| 19 | dead (natural) | standing dead tree, plain | Quadra3D "Dead Trees Demo" (CC BY 4.0), the straight, grey subset | 4 | 12 |
| 20 | dead (blighted) | gnarled dead tree | Quadra3D, the twisted subset | 4 | 12 |
| 21 | dead (blighted) | dead fantasy oak | Yag1z "3 English Oak Set" (CC BY 4.0) | 3 | 14 |
| 22 | dead | stump | That's Cool Jack "Scanned Stump Collection" (CC BY 4.0) | 4 | 0.8 |
| 5 | shrub | broadleaf bush (hazel, hawthorn stand-in) | LP "Bush models pack" | 6 (large, medium, small) | 2.5 |
| 23 | shrub | lilac (flowering shrub) | LP "Lilac bush pack" | 3 bushes | 3 |
| 6, 14 | shrub | juniper, dwarf pine | WL (kept) | 1 each | 1.5, 1.2 |
| 7 | shrub (low) | none | | | |
| 8, 9 | snag | fallen trunks | PH (unchanged) | 1 each | 7, 5 |
| 10 to 12 | rock | unchanged | PH | | |
| 15 | | unused (V3D-08 dropped snowberry) | | | |

The engineer divides Quadra3D's 40 trees into slots 19 and 20 by the viewing rule (V3D-08 7.1) and records each choice in the manifest (`group = "natural"` or `"blighted"`). A pack whose `license.txt` is missing is not used until its page is checked (6.2).

### 3.2 Variants

Each slot has 1 to 6 variants, each its own glb in the slot's folder with its own `height_m` and `weight` (per mille, summing to 1000 per slot; saplings and small trees weigh less). The variant's height is scaled at load so that the **largest** variant meets the slot's target and the others keep their size relative to it; V3D-02's instance scale then multiplies (so a sapling stays a sapling). Variants of one pack share one bark and one leaf material (8.2, D1).

### 3.3 What still has no source

| Gap | This stage | Later |
| --- | --- | --- |
| bracken | **filled**: cards baked from the CC0 scan "Bracken" (Sketchfab ffishAsia-and-floraZia, CC0), a second atlas cell of c2 | |
| reed | **filled**: the V3D-02 reed clump (kind 3) gets a real model, cards baked from the CC0 scan of common reed (*Phragmites australis*, same account); LOD 0 ≤ 400 triangles, then the 6-triangle impostor | |
| fern | kept (PH `fern_02`) | |
| heather | waits: no CC0, CC BY or BY-SA source found; heath keeps its grass and stones | own photo cards |
| alder, willow | stand-ins: wet woods are birch and aspen | generated trunks (4.3) |
| ash, lime, larch, yew | wait | generated trunks (4.3) |
| hawthorn, gorse | hawthorn stand-in: the LP bush; gorse waits | |
| mushrooms | wait (only 130k to 300k face scans) | decimated scans |

A CC0 scan is used if its Sketchfab API record reads "CC0 Public Domain" (recorded in `[[asset.source_file]]`). If the bracken or reed bake fails the viewing rule, its slot keeps V3D-08's state (fern only; placeholder reeds) and a `[[substitution]]` row says why.

### 3.4 Ground cover additions

| Kind | Contents | Made from | LOD 0 / 1 triangles |
| --- | --- | --- | --- |
| c2 fern (extended) | atlas cells: 0 fern (PH), 1 bracken (CC0 scan) | the arch grid of V3D-08 5.4, one mesh, the cell chosen per instance | 72 / 18 |
| c6 meadow herbs and flowers | atlas cells: 0 daisy, 1 flowering clover, 2 clover, 3 dandelion, 4 plantain, 5 prickly lettuce, 6 broadleaf plant | LP Daisy, Clover, Undergrowth and Broadleaf plants packs, each baked once from the side into one 2048 × 1024 atlas (`prep_card.py clumps`), one card mesh | 10 / 4 |
| c7 tall grass | LP Grass pack, the 6 tall models | the pack's own cards, merged into one clump mesh per LOD | ≤ 74 / ≤ 28 |

The atlas cell is `INSTANCE_CUSTOM.z = cell / 8` (V3D-08 5.2's free channel), drawn as `cell = (h >> 56) mod n` among the cells allowed on the ground type (table below), so one kind is one multimesh per cell and LOD however many plants it shows. The LP small grasses are not used: the PH clump cards of V3D-08's second round stay for c0 and c1.

Density (Q8 per 2 m tile, as V3D-08 4.1) and allowed cells:

| Ground type | c6 density | c6 cells | c7 density | c2 cells |
| --- | --- | --- | --- | --- |
| 1 grassland | 205, times the meadow factor m | 0 to 6 | 154 where the patch value ≥ 650, else 0 | |
| 2 forest floor | 51 | 4, 6 | 0 | 0, 1 |
| 3 carr | 26 | 6 | 102 | 0 |
| 4 marsh, 5 fen | 0 | | 410 | |
| 6 steppe | 26 | 3, 4, 5 | 0 | |
| 8 moor | 51 | 1, 2, 4 | 0 | 1 |
| others | 0 | | 0 | as V3D-08 |

Meadow factor m (per mille) from V3D-08's `cover_patch` value p: 0 below 300, rising linearly to 2,000 at 500, falling to 0 at 700: flowers gather in the sward between bare spots and thick stands. All modifiers of V3D-08 4.2 apply. Key: kind index 6 and 7 continue 4.3's loop (`j = 0..7`), so c0 to c5 draws are unchanged.

## 4. Assets and the prep

### 4.1 Prep (by hand, as V3D-08 7.3 as built)

Portable Blender 4.5.16 in background mode; each archive extracted into its own new directory outside the tree (untrusted data; scripts in `gdext/tools/vegetation_prep/`). `prep_pack.py <job.json> <out>`: imports glTF (preferred) or FBX/blend, picks per variant the pack's LODs that fit the budget (8.3) or makes them, takes the pack's billboards only if they fit V3D-08's 3-card impostor layout, else rebakes impostors with Cycles; resizes and re-encodes textures; writes glb files with no images. Of each pack's two archives (underscore name: Sketchfab's glTF with `license.txt`; hyphen name: the author's upload), the engineer picks the better per pack and records which in `[[asset.source_file]]`. Only converted glb and re-encoded textures are committed; never an archive, FBX, blend or the intermediate glTF. `.gdignore` stays; loading stays `GLTFDocument::append_from_buffer` from bytes (V3D-08 7.4).

### 4.2 Budget

Proposed: **keep 160 MB** for `game/assets/vegetation/` (Q-V3D-09-4). Estimate (to be replaced by the manifest's sizes):

| Group | Per pack (estimate) | Packs | Total (estimate) |
| --- | --- | --- | --- |
| V3D-08 as built (rocks, snags, cover, WL shapes) | | | 21.7 MB |
| LP trees: bark 1024 × 2048 ×3 maps, branch atlas 2048² ×3, impostor atlas share, glb of 4 to 6 variants | 9 MB | 5 | 45 MB |
| dead trees and stumps: 2K maps reduced to 1K, glb | 5 MB | 3 | 15 MB |
| LP shrubs | 4 MB | 2 | 8 MB |
| cover atlases (c6, c7, bracken), reed | 2.5 MB | 4 | 10 MB |
| licence texts, credits | | | < 0.1 MB |
| | | | **about 100 MB** |

Per-species limits (checked by U80's extension, U98): trees LOD 0 ≤ 24,000 triangles per variant (LP's "double" 37k oak is excluded), LOD 1 ≤ 6,000, impostor 6; dead trees LOD 0 ≤ 8,000, LOD 1 ≤ 1,500; shrubs LOD 0 ≤ 4,000, LOD 1 ≤ 800; stumps ≤ 1,500; branch atlas ≤ 2048 × 2048, bark ≤ 1024 × 2048; impostor cell 256 × 512 (8.1); at most 6 variants per slot; every file under 50 MiB.

### 4.3 Fallback route for missing genera (described, not built)

EZ-Tree (MIT, GLB export with LODs) or Blender's Sapling add-on can grow trunks and branch frames for ash, lime, alder, willow and larch, dressed with the LP pack atlases (credited as their pack) or CC0 cards. Not built in this stage; it is the route for the gaps of 3.3 in a later stage.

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

### 5.2 Communities (per mille; `COMMUNITY` in `species.cpp`)

Trees (slots 0 oak, 16 maple, 17 birch, 1 aspen, 3 pine, 18 fir, 2 spruce, 4 young spruce, 13 small pine):

| Class | oak | maple | birch | aspen | pine | fir | spruce | y. spruce | s. pine |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| W | 50 | 0 | 550 | 300 | 0 | 0 | 100 | 0 | 0 |
| A | 0 | 0 | 50 | 0 | 50 | 250 | 250 | 200 | 200 |
| C | 250 | 0 | 150 | 0 | 500 | 0 | 0 | 0 | 100 |
| M | 0 | 50 | 100 | 50 | 50 | 400 | 300 | 50 | 0 |
| H | 0 | 0 | 250 | 0 | 550 | 0 | 0 | 50 | 150 |
| L | 450 | 300 | 150 | 50 | 50 | 0 | 0 | 0 | 0 |
| X | dead trees only: slot 19 600, 20 250, 22 150 | | | | | | | | |

Shrubs (slots 5 bush, 23 lilac, 6 juniper, 14 dwarf pine): W 1000/0/0/0; A 0/0/300/700; C 500/0/500/0; M 400/0/300/300; H 100/0/700/200; L 950/50/0/0; X none drawn.

Natural dead: in classes L, W, M and H, a tree instance with `(uint32(mix64(h ^ 0x6E61746465616421) >> 32) * 1000) >> 32 < 20` ("natdead!") is slot 19 (2 % standing dead everywhere woods grow). Slot 22 (stumps) takes 1 % the same way with the next 10 per mille of that draw.

### 5.3 The draw (normative; `species_draw_v9`)

```
w[s]   = COMMUNITY[class][s], only slots with a mesh (renormalised as species_draw)
w[s]  *= 2 if s is of the instance's V3D-02 kind (broadleaf or conifer)       keeps V3D-02's conifer share
w[fav] *= 3   fav = weighted draw of w with uint32(mix64(region_key ^ class) >> 32),
              region_key = mix64(seed ^ 0x70726F76696E6365 ^ region id)       ("province"; region layer at the cell)
w[dom] *= 8   dom = weighted draw of w with the stand hash (V3D-08 STAND_DOMINANCE, 288 m stands)
slot   = weighted draw of w with uint32(mix64(h ^ SPECIES_KEY) >> 32)
variants of the stand = 3 drawn without replacement from the slot's variants by weight,
                        keys mix64(stand ^ 0x76617269616E7421 ^ slot) + k   ("variant!"; all if fewer than 4)
variant = weighted draw among those with uint32(mix64(h ^ 0x76617269616E7421) >> 32)
```

Weights are integers (per mille times the factors, `uint64`); a weighted draw is "the first entry whose running sum exceeds (r × total) >> 32", entries in ascending slot order. Then the natural-dead rule of 5.2, then corruption (7.4), then the tile cap (8.2). Snags, reeds and rocks keep V3D-08's draw.

## 6. Licences in practice

### 6.1 Manifest fields

Every asset keeps V3D-08 7.2's fields. Licence ids: `CC0-1.0`, `CC-BY-3.0`, `CC-BY-4.0`, `CC-BY-SA-3.0`, `CC-BY-SA-4.0`, and `author-statement` (WOODLAND shapes only, as V3D-08 7.6). A CC BY or BY-SA asset also needs:

```toml
licence = "CC-BY-4.0"
title = "Oak trees pack (17var, LODs, seasons, gameready)"
author = "LOLIPOP"
author_url = "https://sketchfab.com/lolipop_1707"
page = "https://sketchfab.com/3d-models/oak-trees-pack-17var-lods-seasons-gameready-a5e4e64f9f1d4089bdcc6170a9333393"
attribution = "This work is based on \"Oak trees pack (17var, LODs, seasons, gameready)\" (<URL>) by LOLIPOP (https://sketchfab.com/lolipop_1707) licensed under CC-BY-4.0 (http://creativecommons.org/licenses/by/4.0/)"
changes = "Converted to glb; variants selected; LODs reduced; impostors rebaked; textures resized and re-encoded; summer atlas only."
modified = true
ai_generated = false
licence_source = "license.txt in the Sketchfab glTF download, sha256 <hex>"
```

`attribution` is copied verbatim from the pack's `license.txt` (each Sketchfab glTF download carries one). `modified` must be true for every converted, simplified or rebaked file (all of them in practice). `model_manifest_problem` refuses: a licence id outside the list; any `NC`, `ND` or unknown id; a CC BY or BY-SA asset without each field above; `ai_generated` absent or true; a `[[asset.source_file]]` set without the `license.txt` it names; a CC BY-SA asset outside `game/assets/vegetation/by-sa/`.

### 6.2 Licence texts and share-alike

The manifest's `licence_file` becomes a list `[[licence]] { id, file, sha256 }`: `LICENSE-CC0-1.0.txt` (kept), `LICENSE-CC-BY-4.0.txt`, and `LICENSE-CC-BY-SA-4.0.txt` (or 3.0) only when such an asset exists, each the Creative Commons legal code. A BY-SA asset lives under `by-sa/<name>/` with its licence beside it, so its terms never mix with the MIT code or with BY assets. No BY-SA asset is planned in this stage.

### 6.3 Where the credits are

`game/assets/CREDITS.txt`, written by `make_credits.py` from every `manifest.toml` under `game/assets/` (today `terrain/` and `vegetation/`). The prep's last step runs it; the engineer commits it with the manifests.

### 6.4 Credits format (normative, so the test can rebuild it)

```
Credits for the assets under game/assets/. Generated from the manifests by make_credits.py; do not edit.

Attribution required
--------------------
<attribution> Modified: <changes>
  Used as: <asset names joined by ", ", ascending>
(one entry per distinct (title, author), entries ascending by title then author, bytes compared, a blank line between)

Used under the author's statement
---------------------------------
<source>: <set names> (statement of <statement_date>, quoted in the manifest)

CC0 1.0 (no attribution required; listed with thanks)
-----------------------------------------------------
<source>: <asset names joined by ", ", ascending>
```

LF line ends, UTF-8, one trailing newline; a section with no entries is left out. U112 builds the text with `credits_text` from the committed manifests and compares it byte for byte with `CREDITS.txt`; a manifest change without a new credits file fails it.

## 7. Corrupted woods

### 7.1 What counts as evil (interim reading; Q-V3D-09-1)

Lairs, living monsters, blight, undead and lost holds count fully; land held by an evil people lightly; ordinary sacked, starved, abandoned or fled ruins not at all.

### 7.2 Sources, read through the public API (normative)

The history is loaded once with `worldgen::history::load_history` and `worldgen::inspect::MarkerIndex::load`, as V3D-05 does. Y = V3D-05's shown year. Each source has a strength s(Y) (per mille), a full radius r0 and an end radius r1 (metres), at a cell:

| # | Source | Read through | Place | s(Y) | r0 | r1 |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | open lair (site kind 1) whose monster is alive and awake, monster kind `wake` 1 | `Timeline::sites_existing`, `site_at`, `monster_at`, `HistoryView::monster_kind_row` | site x, y | 800 | 200 | 1,200 |
| 2 | the same, monster asleep | same | site | 500 | 150 | 800 |
| 3 | the same, monster kind `wake` 2 (undead, risen in a ruin) or 3 (deep horror) | same | site | 1,000 | 300 | 1,600 |
| 4 | open lair whose monster is dead, or none | same | site | 200 | 100 | 400 |
| 5 | living monster with no open lair | `monster_at` | `MarkerIndex::event_place(born_event)` | 400 | 150 | 800 |
| 6 | event `blight` (kind key, through the stored catalogue) with year ≤ Y | `HistoryView::events`, `catalogue` | `event_place(event)` | 1,000 × (400 − (Y − year)) / 400, ≥ 0 | 400 | 2,000 |
| 7 | event `hold_lost` with year ≤ Y | same | `event_place` | 900 while the event's monster participant is alive at Y; after its death 900 × (300 − (Y − died)) / 300, ≥ 0 | 300 | 1,500 |
| 8 | ruin with ending 2 (overrun) | `SettlementState::ending`, `MarkerIndex::ruined_year` | settlement x, y | 400 × (500 − (Y − ruined)) / 500, ≥ 0 | 150 | 600 |
| 9 | ruin with ending 3 (plague) | same | settlement | 200 × (200 − (Y − ruined)) / 200, ≥ 0 | 100 | 400 |
| 10 | region held at Y by a civilization whose race has camp 2 (evil) | `Timeline::region_holder`, `HistoryTables::civilizations`, `races` | every cell of the region (region layer), no falloff | 100 | | |

Integer division truncates. Not used, and why: endings 1 sacked, 4 famine, 5 left, 6 fled (not evil, 7.1); `monster_raid` events (on every frontier; would grey the whole map); beasts (not evil).

**Needs a reader, for the lead session** (proposals note, 12): (a) the renaming rule of a `region_name` row (a `ravage` rename names a region after a horror; the row holds only its event, and recovering the rule would copy the renaming code); (b) the extent of a blight (only its place and deaths are recorded; a radius stands in for its land); (c) a per-cell or per-region "ravaged at year" record, should the history later model land damage itself.

### 7.3 The grid (normative)

One `uint16` per map cell (16 m), per mille, computed on a worker at open: for each cell centre P and each source i, d = isqrt of the squared distance in metres (int64) to the source's cell centre; fall(d) = 1000 for d ≤ r0, 0 for d ≥ r1, else (r1 − d) × 1000 / (r1 − r0); contribution = s(Y) × fall(d) / 1000; source 10 contributes s at its region's cells. c(P) = min(1000, max over i). Sources are visited in table order, then ascending id; the **nearest source** recorded for the info click is the one giving the maximum, ties to the earlier visited. Only cells within r1 of a source are visited (its bounding box). Sum is not used: overlapping sources do not add up.

Per instance, stands give ragged edges: if c > 0, `c_eff = clamp(c + (int((stand >> 40) & 0xFF) − 128) × 150 / 128, 0, 1000)`; else 0, so peaceful land stays clean.

### 7.4 Effects (per mille; `CORRUPTION_EFFECT`)

| Effect | Formula in c = c_eff (0 to 1000) | At c = 300 | At 600 | At 1000 |
| --- | --- | --- | --- | --- |
| living tree becomes dead | dead = 0 below 100, else min(950, (c − 100) × 950 / 700) | 271 | 678 | 950 |
| dead model | c < 500: slot 20 700, 22 300; c ≥ 500: slot 20 450, 21 450, 22 100 | | | |
| shrub drawn | keep = 1000 − c × 7 / 10 | 790 | 580 | 300 |
| grass c0 drawn as dry c1 | dry = min(1000, c × 3 / 2) | 450 | 900 | 1000 |
| bare patches | cover_patch threshold for "bare" raised by c / 4 | +75 | +150 | +250 |
| flowers c6 | keep = max(0, 1000 − c × 5) | 0 | 0 | 0 |
| ground colour map (land cells) | RGB × (1000 − 180c/1000, 1000 − 220c/1000, 1000 − 240c/1000) / 1000 | darker | | (209, 199, 194) of 255 |

Each yes/no uses its own keyed draw on the instance hash: `r = (uint32(mix64(h ^ 0x636F727275707421 ^ e)) * 1000) >> 32` ("corrupt!", e the effect's row number), true if r < the share. Trees and shrubs keep position, yaw, scale and tint; a dead tree takes the dead slot's variant by 5.3's variant rule. Cover keeps positions; a swapped instance moves to its new kind's multimesh; a dropped one is not drawn. The colour map is V3D-02 5.1's, multiplied at its land cells; lakes, rivers and sea are untouched. Natural dead trees (5.2) stay slot 19 and are never counted as corrupted.

## 8. Draw calls and performance

### 8.1 Far tier by class

Terrain3D mesh ids become **far classes**, not slots: 0 broadleaf, 1 conifer, 2 dead standing, 3 fallen and stumps (four ids, V3D-08 has eight). Each class's impostors share one atlas of 256 × 512 cells (side view in the left half, top view in the right, as V3D-08) in a 4096 × 2048 texture (32 cells per class), and one 6-triangle mesh; the instance's cell index is written into Terrain3D's per-instance colour (W57) and read by the foliage shader. The model LODs (0 and 1) move entirely into the near tier's 64 m tiles, out to the LOD 1 end plus V3D-08's dither band (W48's recorded fallback route). The crossfade of V3D-08's second round stays: both tiers use `lod_fade` on the instance origin.

### 8.2 Rules that hold the count

| Id | Rule |
| --- | --- |
| D1 | one bark and one leaf material per pack; all variants and LODs of a pack share them |
| D2 | far tier: four mesh ids (8.1) |
| D3 | **tile cap**: per 64 m tile of the world grid, at most 8 (slot, variant) tree sets and 4 shrub sets. Over the cap, sets are ranked by instance count (descending, ties by slot then variant ascending); an instance of a dropped set takes the kept set of its own slot with the most instances, else the kept set with the most instances of the same group (living broadleaf, living conifer, dead, shrub). Computed per tile from its candidates, so the near cell and the whole-map far tier agree |
| D4 | cover: c6 and c2 draw any number of plants as one kind (atlas cells, 3.4); a kind with no instance in a cell makes no node |
| D5 | stands draw 3 variants of a slot, not all (5.3) |

Estimate (labelled): tiles within 214 m about 35; at most 15 sets × 2 LODs each, typically under half filled, so about 500 near model calls before shadows; far calls fall by about half with four ids instead of eight.

### 8.3 Budgets (flat screen, RTX 4090 Laptop, Xvfb, `--gpu-view`, 300 frames)

The baseline B is V3D-08 as merged, measured at the start of this stage with `--look-v3d08 all` on the same machine and build at the bench views `forest-2` and `rough-2` at 1024 and `forest-2` at 2048 (the second round's figures were 6.0, 5.3 and 7.0 ms; 10.6, 7.7 and 10.9 M triangles; 3,755, 3,228 and 5,643 draw calls; the first round's 9.9 to 11 ms and 2,951 to 4,854 calls were measured under other load).

| Item | Budget |
| --- | --- |
| draw calls per frame | ≤ B at every view; target 3,000 at 1024 `forest-2` |
| triangles per frame | ≤ B; target 8 M |
| GPU time at 1600 × 900 | ≤ B + 0.5 ms |
| GPU time at 4032 × 2240 (the VR proxy: two 2016 × 2240 views, **VR at 90 Hz**, 11.1 ms a frame) | ≤ 9.0 ms; Xvfb started with a 4032 × 2240 screen so the proxy can at last be measured |
| GPU memory | ≤ B + 300 MiB |
| load | models ≤ B + 2.0 s; corruption grid ≤ 300 ms at 2048 (bench) |
| tile cap | instances remapped by D3 ≤ 2 % at the bench views (bench line) |

If draw calls miss: shrub sets per tile 4 → 3, then tree sets 8 → 6, then variants per stand 3 → 2. If the VR proxy misses: V3D-08 10's levers.

## 9. Options, keys, info click

| Option | Meaning |
| --- | --- |
| `--corruption on\|off` | default on; off: no effect of 7.4, colour map as V3D-08 |
| `--look-v3d08 <list>` | `all`, or a comma list of `species` (V3D-08's slots and `species_draw_at`), `cover` (c0 to c5 only), `corruption`, `far` (eight far ids): drawn as V3D-08 |
| `--at-wood <W\|A\|C\|M\|H\|L\|X>` | start 2 m above the stand site nearest the map centre whose class is that and that has at least 60 trees within 150 m |
| `--at-corruption` | start 40 m above the cell of largest c (ties: lowest index) |

Refusals: `--corruption <v>: on or off`, `--look-v3d08 <v>: all, or a comma list of species, cover, corruption, far`, `--at-wood <v>: one of W, A, C, M, H, L, X`; `--at-wood` and `--at-corruption` cannot be combined with each other or with `--at`, `--at-forest`, `--at-marker`. `--look-v3d07 all` implies `--look-v3d08 all`. No history (or `--no-markers`): corruption is 0 everywhere, status `corruption: none (no history)`.

Key **X**: corruption on or off (rebuilds the near sets and the colour map; positions unchanged). If X is taken, the next free letter, recorded. `HUD_KEYS` gains `, X corruption`.

**Info click** (right mouse held, left click on a model; V3D-08 second round): `<species> (<variant name>), asset <name>; "<title>" by <author>, <licence id>` (CC0: `<source>, CC0-1.0`; WOODLAND: `WOODLAND shape, author's statement; CC0 textures`), then `; corruption 0.62 from <source text>, <D> m <bearing>` or `; corruption 0`, and `; natural dead` or `; dead by corruption` for dead trees. Source texts: `lair <site name> of <monster name> (<kind name>)`, `blight of <year>`, `hold lost in <year>`, `ruin of <settlement name> (overrun|plague, <year>)`, `land of <civilization name> (<race plural>)`, `<monster name> abroad`.

Status: `species: <n> slots, <v> variants from <p> packs; tile cap remapped <r> per mille`; `corruption: <k> sources at year <Y>, <a> km² above 0.3, largest <c> at <name>` or `corruption: off`. Bench: `UNMAPPED-TERRAIN-BENCH: corruption: sources <k>, grid <ms> ms; species: sets per tile mean <m>, max <M>, remapped <r>`.

## 10. Tests

### 10.1 Unit tests (`gdext-terrain-tests`, no Godot)

| Id | Test |
| --- | --- |
| U98 | the shipped manifest with CC BY assets: every field of 6.1, the budgets of 4.2, licence files and hashes; refusals: NC id, missing `attribution`, `ai_generated = true`, `modified = false`, BY-SA outside `by-sa/`, a pack without `license.txt` |
| U99 | `place_class`: each row of 5.1 at hand-made places, and the order (a wet alpine cell is W) |
| U100 | coast BFS on a 16 × 16 map against the test's own copy |
| U101 | `COMMUNITY` rows sum to 1000; `species_draw_v9` equals the test's own copy at 10^4 instances per class; shares over 10^5 draws without stands within ±2 % of the weights with factors |
| U102 | variants: stand subsets of size min(3, n), no repeats; instance shares within ±2 % |
| U103 | natural dead 20 ± 2 per mille, stumps 10 ± 1.5, in L, W, M, H; none in X beyond its own weights |
| U104 | tile cap: hand-made tiles with 12 sets give 8, the remap rule and its ties; same result from a near cell's candidates and the whole-map list |
| U105 | placement untouched: positions, yaw, scale, tint of every instance of a 512 test world equal V3D-08's with species and corruption on |
| U106 | corruption sources from a hand-built `LoadedHistory` fixture (one source of each row of 7.2) at years before, at and after each event: s(Y) as the table |
| U107 | the grid: fall at r0, between, r1; max not sum; nearest source and its tie; bounding boxes give the same grid as a full scan |
| U108 | `c_eff`: 0 stays 0; range and clamp |
| U109 | effects: each share of 7.4 at c = 0, 100, 300, 600, 1000, measured over 10^5 instances within ±1.5 % |
| U110 | cover: c6 and c7 densities and cells per ground (3.4), meadow factor; c0 to c5 draws byte-identical to V3D-08's (kinds 6, 7 come after in the loop) |
| U111 | options and refusals of 9; `--look-v3d07 all` implies `--look-v3d08 all` |
| U112 | `credits_text` of the committed manifests equals `game/assets/CREDITS.txt` byte for byte; a fixture with one CC BY, one CC0 and one statement asset gives the format of 6.4 |
| U113 | info text: each source text, licence forms, natural and corrupted dead |
| U114 | variety over a 1024 test world (seed 42, no GPU): the measures of A1 to A3 from `species_draw_v9`'s output |

### 10.2 Terrain check (additions; no new run)

The check takes 228 s of 300 s in debug (V3D-08 12.2), so runs are not added: run `a` gains T77 to T85, run `c` T86, the refusals T87; every earlier run gains `--look-v3d08 all` and passes unchanged (T88).

| Id | Check |
| --- | --- |
| T77 | models: one mesh set per (slot, variant) with an asset; triangles per LOD equal the manifest; one material pair per pack |
| T78 | Terrain3D: four far ids; each instance's id and atlas cell equal the check's own draw |
| T79 | near tiles: sets per tile ≤ 8 and 4; buffers equal the check's own (V3D-08 T65 with variants) |
| T80 | cover c6, c7 and c2's cell index in custom data equal the check's own |
| T81 | corruption grid equal to the check's own `corruption_grid` from the same history, byte for byte |
| T82 | at the check world's strongest source (by 7.3's order) and at a peaceful forest cell (c = 0, farthest from every source among forest cells), the dead shares of A8 and A9 |
| T83 | key X: off restores V3D-08's near sets and colour map bytes; on again equal to the first |
| T84 | `--year`: at a year before every source, the grid is all 0 |
| T85 | status, HUD, bench and info lines (9) |
| T86 | run `c` (manifest only): placeholders, fallback line, corruption still computed |
| T87 | refusals of 9 |
| T88 | `--look-v3d08 all` gives V3D-08's far ids, near sets and cover buffers |

## 11. Acceptance criteria

Windows for A1 to A3: on seed 42 at 1024, the 512 m squares of the map whose cells are at least half forest-bearing land (types 1 to 10 with trees), all of them; "dominant" is the slot with the most tree instances in the square.

| Id | Criterion |
| --- | --- |
| A1 | at least 7 distinct dominant tree slots over the windows; each of oak, birch, pine and fir (or spruce) dominant in at least 5 windows |
| A2 | no tree slot holds more than 30 % of all tree instances on the map; no shrub slot more than 50 % |
| A3 | neighbouring windows differ: at least 35 % of horizontally adjacent window pairs have different dominants |
| A4 | wet woods: among tree instances of class W, birch and aspen together ≥ 70 %; class A: fir, spruce and the two small conifers ≥ 80 %; class L: oak and maple ≥ 60 % (with stands and provinces on) |
| A5 | the two tiers agree: no instance changes slot or variant between near and far (T78, T79) |
| A6 | old look: `--look-v3d08 all` gives V3D-08's screenshot of `forest-2` byte for byte in the ground region (taken with the merged V3D-08 build) |
| A7 | performance: every row of 8.3 at 1024 and 2048, VR proxy included |
| A8 | corruption near a source: within r0 of the check world's strongest source (T82), the share of dead trees ≥ 60 % (on seed 42 at 1024 as well, recorded) |
| A9 | peace far away: in a 1 km square around the peaceful cell of T82, dead trees ≤ 3 % (the natural share is 2 %) |
| A10 | recovery: at a blight's year + 400 (or a hold lost's monster death + 300), its contribution is 0 (U106, and recorded for one world event) |
| A11 | assets: U98 and U112 pass; total ≤ Paul's budget (Q-V3D-09-4); every asset CC0, CC BY or the WOODLAND statement; no AI-generated or unknown-texture asset |
| A12 | checks: T1 to T88 and U80 to U114 pass on Linux and Windows CI; `git status` clean after the check and after a prep run |
| A13 | Paul's flight (G42 to G45) |

By hand (Paul): **G42** walking and flying across seed 42 at 1024, different woods are recognisable in different places; **G43** the info click names species, author and licence; **G44** corrupted woods read as sick, not as a texture error, and the change is gradual at their edge; **G45** no pop between near and far trees, frames held as V3D-08.

## 12. Notes for the lead session (proposals, to append)

"3D terrain V3D-09: readers wanted for corrupted woods (2026-11-29)": (a) the renaming rule of a `region_name` row, so a `ravage` rename can mark its region; (b) the land a blight touched (cells or a radius), now stood in by a fixed radius around its place; (c) optionally a record of ravaged land by year. None blocks this stage. Also: the design's scatter sets in each biome's TOML (Q-V3D-02-6) should in time take over `COMMUNITY` and `CORRUPTION_EFFECT`, which are C++ constants here.

## 13. Views Paul will fly

`X` as V3D-08 12.3, `W` seed 42 at 1024. The engineer records the coordinates each option resolved to in the README.

```
X $W --at-wood L --pitch -4         X $W --at-wood W --pitch -4         X $W --at-wood H --above 20 --pitch -10
X $W --at-wood M --above 40 --pitch -15   X $W --at-wood A --above 20 --pitch -10   X $W --at-wood C --above 20
X $W --at-corruption --pitch -20    X $W --at-corruption --corruption off --pitch -20
X $W --at 512 700 --alt 2500 --pitch -35  (variety from the air)     X $W --at-forest --above 2 --look-v3d08 all
X $W --at-corruption --year 0       (before every source: a healthy wood)
```

## 14. Risks

| Risk | Mitigation |
| --- | --- |
| LP trees and WL shapes look like two styles side by side | Q-V3D-09-3: retire WL trees where LP covers them |
| far atlas cell in Terrain3D's instance colour not possible (W57) | far ids per class and variant group (at most 8, V3D-08's count), the cell from a hash of the origin in the shader |
| moving model LODs out of the far tier raises near cost | D3 and the levers of 8.3; measured against B |
| corruption greys too much of an orc-heavy or monster-heavy world | source 10 light (100, under the dead threshold), max not sum, the bound of A9; `--corruption off` |
| the Quadra3D "Demo" is a sample of a paid set | its record is CC BY 4.0; kept with its `license.txt`; if the page says otherwise, slots 19 and 20 fall back to Yag1z oaks and stumps |
| LP's `license.txt` covers the model; the oak pack's extra textures came from the author's file-sharing folder | the glTF download's `license.txt` covers every texture used (the summer set is in it); the other seasons are not committed |
| check time in debug | no new run (10.2) |

## 15. Determinism

All species, variant, place, tile-cap and corruption arithmetic is integer on V3D-02's `mix64`, in row-major order with ties by index; the coast BFS and the grid are visited in a fixed order and use max, which does not depend on order. The history is read through the public API only, as V3D-05. Rendering parts (atlases, colour-map multiply in floats at upload, shaders) are compared with tolerances. Nothing reaches a world file.

## 16. To verify (engineer, before building on it)

| Id | Assumed | If false |
| --- | --- | --- |
| W57 | Terrain3D's instancer keeps a per-instance colour that our foliage shader on its mesh can read (`COLOR` or `INSTANCE_CUSTOM`) | 14's fallback |
| W58 | the LP glTF downloads hold LOD meshes as separate nodes with shared materials, and their textures are the summer set | the hyphen archive's upload format |
| W59 | Terrain3D accepts four ids with a single impostor LOD and the dither margin | two LODs with the impostor twice |
| W60 | the colour map can be multiplied at open without reimporting (V3D-02 5.1's image) | a shader uniform grid texture over the map |

## 17. Questions for Paul

| Id | Question | Options | Recommendation |
| --- | --- | --- | --- |
| Q-V3D-09-1 | Which history counts as evil for corrupted woods | (a) lairs, living monsters, blight, undead ruins, lost holds fully; orc and goblin land lightly; ordinary sacked ruins not; (b) as (a) with sacked ruins too; (c) monsters and blight only | (a), as 7.1 and 7.2 |
| Q-V3D-09-2 | Which gaps to fill now | (a) bracken and reed from CC0 scans now; heather, alder, ash, lime, larch, yew, willow, gorse, mushrooms later; (b) also try generated trunks with LP atlases for ash and alder now; (c) none now | (a) |
| Q-V3D-09-3 | WOODLAND shapes once better trees exist | (a) retire aspen, spruce and young spruce if LP birch, fir and pine pass the viewing rule (slots 1, 2, 4 then drawn by their community neighbours); keep small pine, juniper and dwarf pine, which have no replacement; (b) keep all six; (c) retire all six now | (a) |
| Q-V3D-09-4 | Budget for `game/assets/vegetation/` | (a) keep 160 MB (estimate about 100 MB); (b) 250 MB, room for the seasonal atlases later; (c) 100 MB, 1K branch atlases | (a) |
| Q-V3D-09-5 | Flowers and herbs in meadows | (a) yes, one card-atlas kind (c6) in meadow patches, gone under corruption; (b) no flowers, herbs only; (c) none | (a) |
| Q-V3D-09-6 | Lilac is a garden shrub | (a) use it as a flowering shrub at 10 % of lowland shrubs; (b) leave it out | (a) |

## Revision notes

- r1 (2026-11-29): first draft for Paul. The LOLIPOP oak pack is present with its `license.txt` (coordinator, 2026-11-29), so oak is a firm species and the tree generator only a described fallback.
