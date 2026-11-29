# V3D-06 Rugged ground

Status: **r2, as built; accepted by Paul on 2026-11-28** ("that looks good", after his second flight). r1 was approved by Paul on 2026-11-28 with Q-V3D-06-1, 2, 3 and 5 as recommended and Q-V3D-06-4 decided against the recommendation (pads under every place that ever stood). r2 records the build, the retune after Paul's first flight and the second tuning after his second flight; where a formula here is short, the code (`gdext/src/terrain/detail.*`, `boulders.*`, `markers3d.cpp`) is the reference. Sixth stage of the 3D terrain viewer track (`docs/handoff-3d-terrain-viewer.md`), on top of V3D-01 r3, V3D-02 r2, V3D-03 r2, V3D-04 r2 and V3D-05 r2 as built ("V3D-0n m" refers to their sections). It answers Paul's review of 2026-11-28 (`docs/design/proposals.md`, last entry, item 1): "from a distance the world looks appropriately rough, but as you get down to human level everything seems too smooth". It is the first piece of design section 7's "chunk heightmaps upsample the 16 m elevation layer and add seeded detail noise", done for the whole map at load; chunks, streaming and stitching stay later stages. It also lightens the mine beacon (Q-V3D-05-6, decided by Paul). Textures stay generated; nothing new but the boulder meshes.

**No world change.** The stage reads `world.db` through `worldgen`'s public API and writes nothing to it or to the source tree. `GENERATOR_VERSION`, the schema, every golden file, `world-hashes.sh` and its cases are unchanged; nothing under `worldgen/`, `tools/worldgen-cli/`, `game/data/` or `extern/` changes (Terrain3D is not edited). No new dependency or asset file. Owner: viewer engineer.

**Not in this stage:** streaming of terrain regions or chunks; 1 m ground; carved river channels (rivers stay painted, V3D-02 5.2); real textures (V3D-07); roads and paths (not in the world file until P6); town layouts, tree clearings in towns and nothing-in-water (Paul: wait for P6 site plans); collision; VR; the fly-across test.

## 1. Purpose

The preview draws one vertex per 16 m cell, so at human height every slope is a flat plane. This stage builds, at load, a finer height field: the 16 m heights interpolated to a spacing s (default 4 m) plus two layers of seeded detail noise (a fine layer and hummocks) whose amplitude depends on the biome, on a seeded field of rough and calm patches and on nearness to mountains, zero on water and at shores, and terraced under every settlement, ruin and site that ever stood. The control and colour maps are rebuilt at s so that borders stay soft. Boulders lie in clustered fields on rough ground near the camera. Everything that asks for ground height asks the new field. `--ground-detail off` gives V3D-05's 16 m ground.

## 2. Parts

| Area | Files | Contents |
| --- | --- | --- |
| detail (plain C++, no Godot types) | `gdext/src/terrain/detail.hpp`, `.cpp` | `GroundField`, `DetailPlan`, layouts (3), factor fields and the patch field (5), upsampling (4), noise and hummocks (6), pads and terraces (7), the field (8), fine control and colour (9), stats (14) |
| boulders (plain C++) | `gdext/src/terrain/boulders.hpp`, `.cpp` | density with the cluster field, placement, meshes, buffer (11) |
| markers (plain C++) | `markers3d.*` | `load_marker_records(reader, year, pads, N)` with the pad places of every year, `pad_radius` (7) |
| vegetation, near cells, terrain data | `vegetation.*`, `near_cells.*`, `terrain_data.*` | read the field (10); `MINE_BEACON` (12) |
| scene | `terrain_preview.*`, `terrain_preview_near.cpp`, `terrain_preview_markers.cpp` | `build_detail`, worker bands, Terrain3D settings, options, key J, status, bench (13) |
| check | `terrain_check_detail.cpp`; `terrain_check.cmake` | T41 to T53 (15.2) |
| unit tests | `gdext/tests/detail_test.cpp`, `boulders_test.cpp` | U53 to U69 (15.1) |
| docs | `gdext/README.md`, "Rugged ground (spec V3D-06)" | options, key, status, checks, screenshots, bench, the tuning record |

The plain C++ files are in `unmapped_terrain_core`, the tests in `gdext-terrain-tests`.

## 3. The central choice: whole-map upsampling at s = 4 m

Options: (a) the whole map upsampled at load to spacing s; (b) fine terrain only around the camera (streamed regions, the design's end state); (c) 16 m vertices with detail faked in the shader (silhouettes, markers, trees and the camera stay on 16 m planes). **Choice: (a) at s = 4 m at every map size** (Q-V3D-06-1, decided). The field is a pure function of (world, s, pad places, coordinates), computed in row bands, so a streaming stage can compute it per region on a worker without change.

### 3.1 Terrain3D limits (from source)

| Limit | Source | Value |
| --- | --- | --- |
| region grid | `Terrain3DData::REGION_MAP_SIZE` (`terrain_3d_data.h:19`) | 32 × 32, locations −16 to 15 |
| region size | `Terrain3D::set_region_size` (`terrain_3d.cpp:593`), enum `RegionSize` | power of 2, 64 to 2048 vertices; **as built set after `add_child` with `change_region_size`** (13.1) |
| fit | `Terrain3DData::import_images` (`terrain_3d_data.cpp:1009-1039`) | a map of V vertices centred at the origin fits iff V ≤ 32R |
| regions drawn | `Terrain3DMaterial::_max_regions` (`terrain_3d_material.h:73`, default 1024) | ≤ 1024 |
| vertex spacing | `Terrain3D::set_vertex_spacing` (`terrain_3d.cpp:799`) | [0.25, 100] |
| clipmap | `set_mesh_lods` (1 to 10), `set_mesh_size` (48), `terrain_3d_mesher.cpp` | LOD k has spacing s·2^k |
| maps | `import_images` (`:995`) | height, control and colour images of equal size, so all at s |
| instancer | `Terrain3DInstancer::CELL_SIZE` 32 vertices (`terrain_3d_instancer.h:23`) | 32·s m: 512 m at 16 m, 128 m at 4 m |
| heights | `get_height` (`terrain_3d_data.h:307`), `get_surface_height` (`terrain_3d_data.cpp:722`) | |

### 3.2 Arithmetic

L = 16N m; f = 16/s; V = N·f; R = max(256, V/16); map centred, locations −V/(2R) to V/(2R) − 1. `mesh_lods` = 7 + log2 f, `mesh_size` 48, so the outer reach stays V3D-05's and beyond about 1.5 km at s = 4 the clipmap's vertices lie on V3D-05's 16 m grid (the field there is the 16 m height plus noise; world-aligned, so the noise does not swim). r1's memory and time estimates are replaced by the measurements of 13.3.

| N | s = 8 | s = 4 | s = 2 |
| --- | --- | --- | --- |
| 512 | V 1024, R 256, 16 regions, 1.05 M vertices | V 2048, R 256, 64, 4.19 M | V 4096, R 256, 256, 16.8 M |
| 1024 | V 2048, R 256, 64, 4.19 M | V 4096, R 256, 256, 16.8 M | V 8192, R 512, 256, 67.1 M |
| 2048 | V 4096, R 256, 256, 16.8 M | V 8192, R 512, 256, 67.1 M | refused: 4 m used (status note) |

**Instancer.** The far tier's instancer cells shrink from 512 m to 128 m (W32; measured in 13.3).

**Control and colour.** Rebuilt at s (9): every fine vertex takes the bilinear mix of the four surrounding 16 m controls at a position displaced by up to 4 m of seeded warp, so biome borders become soft curves.

## 4. Upsampling (integer)

Unchanged from r1. Coarse heights in decimetres `hd(c)` = e + d where e > 0 and the lake depth d > 0, else e. Fine vertex v = (xf, yf); i = xf div f, a = xf mod f (j, b likewise); coarse indices clamped to [0, N − 1]. Catmull-Rom weights scaled by 2f³:

```
W(-1) = -a^3 + 2a^2 f - a f^2        W(0) = 3a^3 - 5a^2 f + 2f^3
W(1)  = -3a^3 + 4a^2 f + a f^2       W(2) = a^3 - a^2 f                       (sum 2f^3)
f = 4: a = 0 (0, 128, 0, 0), 1 (-9, 111, 29, -3), 2 (-8, 72, 72, -8), 3 (-3, 29, 111, -9)
S      = sum over p, q in -1..2 of W(p; a) W(q; b) hd(i + p, j + q)              (int64)
cr_mm  = fdiv(100 S + 2 f^6, 4 f^6)                                               (fdiv: floor division)
up_mm  = clamp(cr_mm, 100 min4, 100 max4)       min4, max4 over hd(i, j), hd(i+1, j), hd(i, j+1), hd(i+1, j+1)
```

The clamp removes every overshoot (coasts and lake edges cannot ring); up_mm = 100·hd at every coarse vertex.

## 5. Coarse factor fields (integer, per 16 m cell, main thread)

Chamfer distance as r1: 3 per orthogonal step, 4 per diagonal, two passes (y ascending then x ascending with neighbours (−1, 0), (−1, −1), (0, −1), (1, −1); then the reverse), sources 0, others 6N. Window cells outside the map are skipped. Integer divisions truncate (all operands ≥ 0) unless `fdiv` is written; sm(t) = t²(3000 − 2t)/10⁶.

| Field | As built | r1 |
| --- | --- | --- |
| `wet_noise(c)` | water ≠ 0, or painted > 0, or type not land | same |
| `wet_level(c)` | water ∈ {2, 3}, or type ∈ {13, 14} | same |
| `ramp(D)` | D ≤ 4: 0, else clamp((D − 3)·1000 / 6, 0, 1000) (5: 333, 6: 500, ≥ 9: 1000) | D ≤ 3: 0; the diagonal neighbour of a wet cell (D = 4) got 166, so a quad touching a wet cell was not noise free, against 8 and U57 |
| `W_noise`, `W_level` | ramp of the chamfer distance to the nearest `wet_noise`, `wet_level` cell | same |
| `p` (nearness) | clamp(1000 − D_alp·1000 / 384, 0, 1000) (`PROX_REACH` 384: 2,048 m), D_alp the distance to the nearest type 9 cell not painted | linear over 1 km (`prox`) |
| `rc` (local relief) | clamp((R9 − 80)·1000 / 1420, 0, 1000), R9 = max − min of E over 9 × 9 cells (144 m); `REL_LO_DM` 80, `REL_HI_DM` 1500 | (R9 − 50)/950 (`m_rel`) |
| `rw` (wide relief) | clamp((R49 − 600)·1000 / 7400, 0, 1000), R49 over 49 × 49 cells (784 m; `WIDE_R` 24, `WIDE_LO_DM` 600, `WIDE_HI_DM` 8000; monotonic queues, O(N²)), so a valley floor between peaks is rough | new |
| `mw` (mountain weight) | max(p·p/1000, rc, rw) | new |
| `M` | 1000 + `M_GAIN`·mw/1000, `M_GAIN` 3000: 1000 to 4000 | 1000 + m_rel + prox/2: 1000 to 2500 |
| `z` (patch value) | clamp(fdiv(600·n₂ + 400·n₁, 32768), −1000, 1000); n₂ = `noise_octave(patch_key(seed, 2), 1024, 16x, 16y)`, n₁ the same with key 1 and λ 320 (6); `patch_key(seed, k)` = uint32(mix64(seed ^ (DETAIL_KEY ^ (k << 8))) >> 32) | new |
| `P` (patch factor) | piecewise linear in z through `PATCH_KNOTS` (−450, 330), (40, 830), (240, 2000), (400, 4500), (550, 7000) (p0 + fdiv((p1 − p0)(z − z0), z1 − z0)), constant outside; then if P < 1000: P += (1000 − P)·mw/1000 (no calm patches in the mountains) | new |
| `R` (rough weight) | sm(clamp((z − `ROUGH_Z0`)·1000 / (`ROUGH_Z1` − `ROUGH_Z0`), 0, 1000)), `ROUGH_Z0` 160, `ROUGH_Z1` 400 | new |
| `Ab`, `Rb`, `Bb` | floor of the mean of `AMP_CM`, `RIDGE_PM`, `BILLOW_PM` of the land cells (types 0 to 10) of the 5 × 5 window; 0 when none | same |
| `A_cell` (fine layer, cm) | min(`A_MAX_CM` 3000, Ab·M/1000·P/1000)·W_noise/1000 | min(1200, Ab·M/1000)·W_noise/1000 |
| `H_cell` (hummocks, cm) | min(`H_MAX_CM` 2000, max(`HUM_PATCH_CM`·R/1000·tf/1000, `HUM_MOUNT_CM`·hm/1000·min(P, `HUM_MOUNT_P_MAX`)/1000))·W_noise/1000; tf = clamp(Ab·1000/200, 0, 1000) (marsh and fen keep theirs small), hm = mw(2000 − mw)/1000 (foothills get most); `HUM_PATCH_CM` 1500, `HUM_MOUNT_CM` 2000, `HUM_MOUNT_P_MAX` 4000 | new |

| Type | `AMP_CM` (r1) | `RIDGE_PM` | `BILLOW_PM` |
| --- | --- | --- | --- |
| 0 unknown | 100 | 0 | 0 |
| 1 grassland | **200** (120) | 0 | 600 |
| 2 forest floor | **300** (200) | 0 | 300 |
| 3 carr | 120 | 0 | 300 |
| 4 marsh | 40 | 0 | 0 |
| 5 fen | 60 | 0 | 0 |
| 6 steppe | 160 | 0 | 600 |
| 7 heath | 240 | 300 | 0 |
| 8 moor | 300 | 400 | 0 |
| 9 alpine (scree) | 600 | 1000 | 0 |
| 10 waste | 240 | 500 | 0 |

Grassland and forest were raised in the first build (V8: no visible swell at 2 m and 20 m at rms 0.16 m). Shares of the patch field over a 16 km square (U67): seed 42 P ≤ 1000 60 %, P ≤ 500 20 %, P ≥ 2000 21 %, R > 0 29 %; seed 7 56 %, 16 %, 24 %, 32 % (first retune: 77 to 80 %, 17 to 21 %, 7 to 8 %, 16 to 18 %).

## 6. Detail noise (integer)

The value-noise octave is r1's, in world metres from the map's corner (X_m = xf·s, Z_m = yf·s):

```
noise_octave(key, lambda, X, Z):
  L = X div lambda; t = (X mod lambda) * 65536 / lambda; K, u likewise from Z         (X, Z >= 0)
  S16(t) = (t^2 (196608 - 2t)) >> 32;  val(p, q) = int32(hash32(p, q, key) >> 16) - 32768   (hash32 of V3D-02 3.2)
  top = val(L, K)(65536 - Sx) + val(L+1, K) Sx;  bot likewise with K + 1
  n   = (top (65536 - Sy) + bot Sy) >> 32                                              (int64)
octave_key(seed, o) = uint32(mix64(seed ^ DETAIL_KEY) >> 32) ^ (0x9E3779B9 (o + 1))   DETAIL_KEY 0x64657461696C3036
lambda_o = 128, 64, 32, 16, 8, 4 m; OCT_PM {361, 252, 177, 124, 86, 60}; octave o used when lambda_o >= 2s
r_o = max(-32768, 32767 - 2|n_o|);  b_o = 2|n_o| - 32768
c_o = n_o + fdiv(ridge (r_o - n_o) + billow (b_o - n_o), 1000)                        ridge, billow per mille (8)
N_long  = fdiv(sum over lambda_o > 16 of OCT_PM[o] c_o, 1000)                         (SHORT_LAMBDA 16)
N_short = fdiv(sum over lambda_o <= 16 of OCT_PM[o] c_o, 1000)
Hum     = fdiv(sum over o in 0..2 of HUM_PM[o] (n_o + fdiv(ridge' (r_o - n_o), 1000)), 1000)
          HUM_LAMBDA {96, 48, 24} m, HUM_PM {350, 400, 250}, keys patch_key(seed, 3) ^ (0x9E3779B9 (o + 1)),
          ridge' = ridge * HUM_RIDGE_PM / 1000 (HUM_RIDGE_PM 500), no billow
```

The seed is meta `seed` (absent: 0). The short octaves keep r1's amplitude cap (`A_SHORT_CAP_CM` 1200, 8), so the steps between vertices grow less than the relief. r1's analytic slope bound is replaced by U59's measured bound: detail alone over 8 m at most 45 degrees on the mixed fixture with rough patches and foothills (8.75 m over 8 m with the sum of the two hummock terms, 7.54 m with the larger, 7.13 m before the second tuning).

## 7. Pads and terraces (flattening under markers)

**Places (Paul, Q-V3D-06-4).** `load_marker_records(reader, year, pads = true, N)` builds, for every year Y from 0 to E, that year's records (without texts) as V3D-05 3, and runs V3D-05 4 steps 1 and 2 on them (`marker_cells`: glyph offset and crowding moves among that year's records). It keeps one place per key (settlement 0 or site 1, id, model cell x, model cell y), in ascending key order (`std::map`), with the largest `pad_radius` the record had in any year. A settlement that became a ruin keeps the larger of its two radii at the same cell; a site moved by crowding in some years has a place at each cell it used. So the ground does not depend on `--year`, key M changes nothing, and `--no-markers` (the history is not read) or an absent or failed history gives no places. The loop over 6,001 years costs 46 ms at 512, 59 ms at 1024 and 139 ms at 2048 (seed 42).

**No pad** where the model cell has water 2 or 3 (lake, sea) or E ≤ 0. River cells (water 1) keep their pad: r1 refused every water ≠ 0, which left 0 pads of 129 places on seed 42 at 1024, since nearly every settlement stands on a river cell (as built 128 of 129). The river stays painted across the pad.

| Kind (`pad_radius` r0, Chebyshev metres from the anchor) | As built | r1 |
| --- | --- | --- |
| settlement kinds 4 (city) and 5 (fortress) | 16e + 40 | 16e + 24 |
| other settlements | 16e + 28 | 16e + 16 |
| ruin, old ruin | 16e + 24 | 16e + 16 |
| lair; outpost; mine | 16; 20; 24 | same |
| tower; library | 8; 20 | same |

e is V3D-05 5's slot extent (ruins: of the stub slots). Per pad, anchor (X, Z) = (16·cell x, 16·cell y) m, reach = r0 div 16 cells, the window the cells within reach (clamped to the map):

```
P      = fdiv(100 * sum hd + count / 2, count) over the window          (mm: the footprint's mean; r1: the anchor's hd)
T(up)  = |up - P| <= 8000 ? P : P + sign(up - P) * fdiv(|up - P| - 8000, 2)    TERRACE_FLAT_MM 8000, TERRACE_SLOPE_PM 500
cut    = max(|100 hi - T(100 hi)|, |100 lo - T(100 lo)|)                 hi, lo: max and min of hd over the window (mm)
fall   = clamp(3 * ceil(cut / 1000) + 8, 16, 96) m                       PAD_FALL 16, PAD_FALL_MAX 96 (r1: 48 always)
rho(d) = d <= r0 ? 1000 : d >= r0 + fall ? 0 : sm((r0 + fall - d) * 1000 / fall)
calm(d)= d <= r0 + 8 ? 1000 : d >= r0 + fall + 64 ? 0 : sm((r0 + fall + 64 - d) * 1000 / (fall + 56))   PAD_QUIET 8, PAD_APRON 64
```

d = max(|X_m − X|, |Z_m − Z|) in metres. Within 8 m of P the ground is cut or filled to P exactly; beyond, the terrace follows the slope at half of it, so a town on a hillside sits on a level terrace with embankments; the noise, hummocks and boulders fade out from r0 + 8 m to r0 + fall + 64 m. r1's partial levelling (LEVEL = 1000·60/rel) is gone: 76 of 128 pads on seed 42 at 1024 lay on ground varying by more than 6 m, so r1 kept most of the 16 m slope, and near rivers, where nearly every town stands, the noise was already zero (the wet ramp), so removing it changed nothing visible. Pads are listed per 256 m block for the per-vertex lookup.

## 8. The field

Per fine vertex, with `bil(F)` = fdiv(Σ F(corner)·w + f²/2, f²) over the corners (i, j), (i+1, j), (i, j+1), (i+1, j+1) (clamped) and weights (f−a)(f−b), a(f−b), (f−a)b, ab, and the pads of the vertex's block:

```
N_pad = 1000 - max_i calm_i(d_i)
a_mm  = 10 * bil(A_cell) * N_pad / 1000            h_mm = 10 * bil(H_cell) * N_pad / 1000
lim   = max(0, up_mm - 200)                        if a_mm + h_mm > lim: a_mm = a_mm lim / sum, h_mm = h_mm lim / sum   (sea guard on both layers)
H1    = up_mm + fdiv(a_mm N_long + min(a_mm, 12000) N_short + h_mm Hum + 16384, 32768)   (ridge = bil(Rb), billow = bil(Bb))
Ls    = sum_i rho_i(d_i);  Hs = sum_i rho_i(d_i) (T_i(up_mm) - H1)
H     = H1 + fdiv(Hs * bil(W_level), 1000 * max(1000, Ls))
height(v) = float(H) / 1000.0f                     (metres; |H| < 2^24, exact)
```

`struct GroundField { Layout layout; std::vector<float> heights; int f; }` as r1: `layout` the fine layout (n = V, spacing s, region size R, region_min −V/(2R), region_count V/R, origin −8N); f = 1 and the coarse buffer with `--ground-detail off`. **The one height query:** `ground_height(field, X, Z)` = `ground_low` (V3D-02 6.5) on the field, never above the drawn surface; `ground_top` = `ground_clamp` on the field for the camera; both thread-safe readers of an immutable field.

Properties: a_mm = h_mm = 0 on every quad touching a river, lake or sea cell, so painted rivers and shores are the upsampled 16 m surface; H = 100·hd on coarse vertices whose four quads are wet; lake quads flat at their surface; a full terrace equals T exactly where no other pad overlaps; every marker stands on the field at its anchor vertex.

## 9. Fine control and colour

The coarse control `cc` is V3D-04 4.4's, the coarse colour `cl` V3D-02 5.1's (V3D-01's with `--flat-colours`). At fine vertex v:

```
warp: wx = fdiv(64 noise_octave(warp_key(seed, 1), 32, X_m, Z_m), 32768), wz with axis 2 (1/16 m, |w| <= 4 m)
      warp_key(seed, axis) = uint32(mix64(seed ^ (DETAIL_KEY ^ axis)) >> 32)
U = 16 X_m + wx; i = clamp(fdiv(U, 256), 0, N - 1), fu = clamp(U - 256 i, 0, 255); j, fv likewise from Z_m and wz
corner weights wq = (256 - fu)(256 - fv), fu (256 - fv), (256 - fu) fv, fu fv; corners clamped
per id k in 0..16:  acc[base(cc)] += wq (255 - blend(cc));  acc[overlay(cc)] += wq blend(cc)
w1, k1 = the largest acc among ids {0..10, 13, 14} (ties: smaller id)
         if w1 = 0 (every corner fully overlaid): k1 = base of the corner of largest wq (first on ties), 0 if that is not a base id
w2, k2 = the largest acc among the other ids (ties: smaller id);   overlay = w2 = 0 ? k1 : k2
blend = w2 = 0 ? 0 : (255 w2 + (w1 + w2) / 2) / (w1 + w2)
```

r1's base for w1 = 0 was id 0 by the tie rule, so a later snow hold could reveal the magenta unknown texture. Then on land bases (0 to 10):

```
g_f    = isqrt(dx^2 + dz^2), dx = H(xf+1) - H(xf-1), dz likewise (mm, clamped), D = 2000 s
rock_f = g_f * 320 <= 224 D ? 0 : g_f >= D ? 255 : ((320 g_f - 224 D) * 255 + 48 D) / (96 D)
snow hold: if overlay = 12, blend = blend * hold / 255 with V3D-04 4.3's hold at g = g_f * 320 / D
if rock_f > blend and not (overlay = 12 and blend >= 128): overlay = look.rock ? rock_variant(xf, yf, fdiv(H, 100)) : 11, blend = rock_f
```

The fine colour is the same warped bilinear mix of the four `cl` corners per channel, (Σ wq·ch + 32768) >> 16. Placement keeps reading the coarse `GroundCells`, so a tree may stand on a crag's rock texture (Q-V3D-06-5).

## 10. Everything that samples height

| Reader | V3D-05 | Now |
| --- | --- | --- |
| Terrain3D | coarse buffers, spacing 16, region 256, LODs 7 | the field, s, R, 7 + log2 f; control and colour of 9 |
| vegetation (far and near) | `ground_low(layout, heights)` | `VegetationInputs::ground` (null: as before); Y = `ground_height`; positions, yaw, scale, tint, `thin`, T, the far set and every count unchanged bit for bit |
| far-tier transfer | 512 m instancer cells | the fine layout's 32-vertex cells (32·s m) |
| near boxes | cell's vertices, −2 m, +22 m | the field's vertices of the same area, −2 m (−4 m with boulders), +22 m |
| markers | `heights[cy·N + cx]`; ground rule on `ground_low` | the field at fine vertex (cx·f, cy·f); ground rule on `ground_height`; `jump_view` on `ground_top` |
| camera clamp, `--above`, `--at-forest`, R, N | `ground_clamp` | `ground_top` |
| `--at-peak` | peak vertex + 200 m | the field at the peak vertex + 200 m |
| HUD "above ground" | `sample_bilinear` | on the field |
| sea plane | Y = 0 | unchanged |

## 11. Boulders

Placed per near cell with the vegetation, near tier only (Q-V3D-06-3); not in Terrain3D's far tier. None with `--no-boulders`, `--no-trees`, `--veg-whole-map` or `--veg-radius 0` (status note). Density per coarse cell (Q8; 256 = one boulder per 16 m cell), as built after both tunings:

```
excluded: type not 1..10, painted > 0, water != 0, E <= 0
mb = clamp((mw - 100) * 1000 / 900, 0, 1000)                                                      BOULDER_MB0 100
K  = clamp(1000 + 2500 * noise_octave(patch_key(seed, 4), 128, 16x, 16y) / 32768, 0, 2000)       CLUSTER_LAMBDA 128, CLUSTER_GAIN 2500, CLUSTER_MAX 2000
q  = min(1024, (1024 R + 1024 mb) / 1000 * K / 1000 * W_noise / 1000 + rock * 64 / 255) * N_pad / 1000
     BOULDER_Q_PATCH 1024 (first retune 384), BOULDER_Q_MOUNT 1024, BOULDER_Q_MAX 1024 (4 per cell, 156 per hectare); N_pad from calm at the coarse vertex
```

r1's q = clamp((A_cell − 150)·192/1050, 0, 192) + rock·64/255, and the first build's threshold 200 cm (`BOULDER_A0_CM`), are gone: no boulders on calm plains (R = 0, mw ≤ 100, no rock) or within r0 + 8 m of a pad. Placement (V3D-02 6.4's keys, slot 5 = `BOULDER_SLOT`):

```
hc = mix64(hb + 320); count = (q >> 8) + ((hc & 0xFF) < (q & 0xFF) ? 1 : 0)
for k: h = mix64(hb + 321 + k); X, Z by cell_jitter of mix64(h ^ JITTER_KEY_X), mix64(h ^ JITTER_KEY_Z); the edge drop as 6.4
  tint = h & 0xFF; yaw1024 = (h >> 20) & 0x3FF; u = (h >> 30) & 0x3FF
  d_mm = ((h >> 8) mod 32 = 0) ? 4000 + 4000 u / 1023 : 300 + 3700 u^3 / 1023^3      (BOULDER_BIG_ONE 32; r1 500 + 5500 u^4 / 1023^4)
  shape = ((h >> 40) & 0xFF) % 3; tilt_x, tilt_z from bits 48..55, 56..63: (b - 127.5) * 20 / 127.5 deg
  rock id = GroundCells::rock_variant of the cell (11 when the look's rock is off)
  Y = min of ground_height at (X, Z), (X +- d/2, Z), (X, Z +- d/2)  -  0.3 * height(shape) * d
```

A near cell (256 m) holds at most 1,024 boulders; the attach budget (`max_attach_instances` 16,384 a frame, vegetation and boulders together) does not bind, as a lone cell over it is still attached. Meshes (`build_boulder_mesh(shape, lod)`): shape 0 round (icosphere, 80 triangles, ±0.15, scale (0.5, 0.4, 0.45), height 0.8), 1 slab (80, ±0.10, (0.5, 0.225, 0.375), 0.45), 2 angular (octahedron subdivided, 32, ±0.25, (0.5, 0.35, 0.425), 0.7); LOD 1 an octahedron of 8 triangles; displacement and face greys by `hash32` with `ROCK_MESH_KEY` 0x524F434B as r1; instance colour the rock id's colour × v/255, v = (216 + tint·39/255)/255. Nodes `NearBoulders`, `MultiMeshInstance3D` `b<q>s<shape>l<lod>`, LOD 0 to 250 m, LOD 1 250 to 1,200 m, fade 100 m; T and M do not hide them.

## 12. Mine beacon

`MINE_BEACON` = (214, 168, 64), 0xD6A840, the mine beacon's colour in V3D-05 6; `MARKER_MINE` (60, 60, 60) stays the headframe of a mine without founder.

## 13. Scene side

### 13.1 Load order (`open_world`)

1. Layers, coarse heights, `GroundCells`, coarse control and colour.
2. Unless `--no-markers`: `load_marker_records` with the pad places of every year (7).
3. Factor fields (5), main thread.
4. With detail: the field, fine control and colour in bands of 256 fine rows, one `WorkerThreadPool::add_native_group_task` writing the control and colour straight into the images' bytes (each band computes one extra row above and below, since the control needs the field's neighbours); no Godot call on a worker; the result is the same bytes for any band split and thread count (U66, T52). `--detail-threads 0` runs the bands in order on the main thread.
5. Terrain3D: `vertex_spacing` s and `mesh_lods` before `add_child`; **`region_size` after `add_child` with `change_region_size`** (before it Terrain3D has no data object and the setter does nothing: W30 false for the region size); then V3D-01's settings and `import_images` at (−8N, 0, −8N).
6. Far tier, near grid, markers, start view on the field; boulders with the near cells.

### 13.2 Options, key, HUD, status

| Option | Meaning |
| --- | --- |
| `--ground-detail off\|8\|4\|2` | spacing (default 4); off: V3D-05's ground; 2 on a 2048 map: 4 m with the status note |
| `--no-boulders` | no boulders |
| `--detail-threads <n>` | 0 to 16 (default 8) |

Refusals (exit 1): `--ground-detail <v>: off, 8, 4 or 2`, `--detail-threads <v>: a whole number from 0 to 16`. Key J: detail on or off by reopening the world (keeps the camera, the look and M's state). `HUD_KEYS` gains `, J detail`. Status: `ground detail: <s> m, <V> x <V> vertices in <k> regions of <R>, <p> pads; built in <ms> ms on <t> threads`; `ground detail: off (16 m, as V3D-05)`; `--ground-detail 2 is limited to maps of 512 and 1024 cells: 4 m used`; `boulders: <n> per near cell at most, near tier only` or `boulders: off (<reason>)`.

### 13.3 Bench and measurements

The bench lines are r1's but: one time for "field, control and colour"; `resident` (Linux `/proc/self/statm`); the pad places' years and time; a `view draw:` line with objects and draw calls at the bench view; the stats line adds each type's steep share on the upsampled ground alone (`(x without detail)`).

Measured (Xvfb, RTX 4090 Laptop GPU, 1600 × 900, seed 42, `linux-gcc-release`; frame times copy-bound, indicative only):

| Map | s | factors | field + control + colour (8 threads) | import | static | resident peak | GPU peak | view mean | draw calls |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 512 | 4 | 17 ms | 112 ms | 75 ms | 211 MB | 0.90 GB | 0.43 GB | 17.2 ms | 564 |
| 1024 | off | | | 18 ms | 455 MB | 1.28 GB | 0.43 GB | 19.0 ms | 233 |
| 1024 | 4 (retuned) | 133 ms | 452 ms | 315 ms | 769 MB | 1.73 GB | 0.71 GB | 19.0 ms | 2,129 (2,096 without boulders) |
| 2048 | 8 | 336 ms | 375 ms | 313 ms | 1,605 MB | 2.90 GB | 0.97 GB | 20.4 ms | 873 |
| 2048 | 4 (retuned) | 604 ms | 1,701 ms | 1.56 s | 2,660 MB | 4.25 GB | 1.70 GB | 22.5 ms | 2,346 |

The 512, 2048-at-8 and GPU columns predate the retune. W32: the far tier's 128 m instancer cells raise the draw calls at the bench view about nine-fold (233 to 2,096 at 1024); the view's frame time under Xvfb did not change measurably (19.0 against 18.8 ms; the 1000 m/s flight 23.0 against 23.8 ms), so the fallback (own 512 m multimeshes) is not built. Paul's two flights on the laptop's display held its 60 frames per second with detail on and off. Boulders near the camera: about 85,000, at most 1,008 in a near cell, 115 to 128 µs a cell on the worker. Bench stats (rms by type at 1024): grassland 0.93 m, forest 1.32, steppe 2.24, heath 2.88, moor 2.84, alpine 4.43 m (first retune).

## 14. Stats (plain C++, for the bench)

`detail_stats(plan, field, cells)`: per land type t, over fine vertices whose coarse corner (i, j) has type t, W_noise = 1000 and N_pad = 1000: `rms` = median over the 64 m windows (at least 128 such vertices) of the standard deviation of H − up_mm; `steep` = per mille of those vertices with rock_f > 0, and the same on up_mm alone. Double precision, printed only.

## 15. Tests

### 15.1 Unit tests (`gdext-terrain-tests`, no Godot)

| Id | Test (as built) |
| --- | --- |
| U53 | Catmull-Rom weights for f = 2, 4, 8 (4) |
| U54 | upsampling: exact at coarse vertices, within the corner range, flat stays flat, ramp, lake quad, clamped edges |
| U55 | noise: the test's own copy at fixed vertices for seeds 0 and 42 and each ridge and billow setting; octave selection by s |
| U56 | factor fields: chamfer against brute force; `ramp` at D = 3, 4, 5, 6, 9; reliefs, nearness, mw, M, Ab; `A_cell` and `H_cell` caps and zero on wet cells and within one cell |
| U57 | field: noise free on every vertex of a quad touching a wet cell; the sea guard; FNV-1a 64 of the alpine fixture's field at s = 8 and 4, seed 42, recorded (integer only; GCC, Clang, MSVC alike) |
| U58 | pads: `pad_radius` per kind of 7; P the footprint's mean; no pad on lake or sea or E ≤ 0, a pad on a river cell; overlapping pads continuous |
| U59 | detail alone over 8 m at most 8,000 mm (45 degrees) and steep vertices at most 10 per mille on the mixed fixture with patches and foothills |
| U60 | fine control and colour (9), including the fully overlaid base |
| U61, U62 | boulder placement (counts, exclusions, jitter, diameters, lowest point under ground, `place_candidates` unchanged) and meshes |
| U63 to U66 | `ground_height`/`ground_top`; options and constants; fine layouts; bands byte-identical for 1, 3 and 16 bands |
| U67 | patch field: own copy, range, skew (shares of 5), steps between 16 m cells at most 1,500 per mille (1,000 before the second tuning) |
| U68 | terraces: level exactly at P where the ground is within 8 m of it; embankments no steeper than the ramp plus 1.5·cut/fall |
| U69 | boulder fields: K's gaps and dense fields; dense fields at least 3 per cell and three times the sparse ones |

The plain-grassland stats case's bound is 0.40 m (0.30 before the second tuning: the fixture's median window rose from 0.23 to 0.33 m).

### 15.2 Terrain check (`gdext-terrain-check`; additions)

Every V3D-01 to V3D-05 run gains `--ground-detail off --no-boulders` and passes unchanged (but for T33's mine beacon colour). New runs: `w512` (seed 49, detail 4, boulders, markers), `--detail-threads 0`, `--ground-detail 8`, `--ground-detail 2 --no-trees` (V = 4096), `--no-markers` (detail, `--no-trees`), `--ground-detail off` with boulders, `w1024 --no-trees` (detail 4), two refusals and a headless bench. `--veg-threads 0` moved from the 1024 world to `w512 --instance-cap 50000` (still a split far tier). A detail run checks T41 to T53 in place of T1 to T16 (which pin the 16 m ground):

| Id | Check |
| --- | --- |
| T41 | Terrain3D spacing, region size, LODs, the centred regions |
| T42 | height image bit for bit; `get_height` at 288 fine vertices |
| T43 | control and colour against the check's own copy of 9 at 4,096 fixed vertices and four 64 × 64 windows; bits valid, base ∉ {11, 12, 15, 16} |
| T44 | lake quads, wet-only vertices, lone terraces at the check's own height (own copy of 7), every marker's Y |
| T45 | far tier X, Z, yaw, scale, tint, T and S_far equal the 16 m placement, Y on the field; near counts equal |
| T46 | markers T31 to T34 on the field; house parts on level pads at P |
| T47 | `NearBoulders` nodes and buffers per filled cell (along the V3D-03 path in the default detail run, statically elsewhere); none on an excluded cell or within a full pad |
| T48 | camera and HUD on the field |
| T49 | `--ground-detail off`: images byte-equal to V3D-05's buffers |
| T50 | key J (default run only) |
| T51 | status, HUD and bench lines; refusals |
| T52 | field, control and colour equal one band on one thread |
| T53 | the mine beacon |

Time: 56 to 59 s in `linux-gcc-release` (37.5 s before), about 150 s in `linux-gcc-debug` (158 s before the trimming above: `--veg-threads 0` moved, `--no-trees` on two runs); each step prints its seconds; the timeout stays 300 s.

### 15.3 Screenshots and judgements

Command form (`X`, `$OUT`) as V3D-04 10.3. The first build's set (`$OUT/v3d06/`; G (660, 320), F (284, 300), L (431, 500), R (339, 600), a slope at (375, 400), the town `--at 881 432 --above 40 --pitch -25 --no-trees`) met V9 and V11 to V14 and failed V8 (grass barely changed at 2 m and 20 m, rms in range) and V10's steep bound, which cannot hold as worded: the 16 m ground itself has 837 per mille of heath vertices above 35 degrees on seed 42 at 1024; detail adds at most 1.2 per mille. **V10 restated:** detail adds at most 10 per mille of steep vertices to non-alpine land (U59). V14: mean |Δ luma| 0.62, 0.7 % of pixels over 24.

**Retune after Paul's first flight** (2026-11-28: "difference pretty minor", "uniform when it should be burstier", "dramatically more rough towards the mountains", "not noticing that towns are in flatter spaces"): the patch field, the hummocks, the mountain weight ×1 to ×4 with the 784 m relief, the fine cap 12 → 30 m with the short octaves held at 12 m, the terraces with larger radii, the boulder fields (5 to 7, 11); why the first pads went unseen is in 7. **Second tuning after his second flight** ("rough patches should be rougher and more common"): `PATCH_KNOTS`, `ROUGH_Z0`/`ROUGH_Z1`, `HUM_PATCH_CM` 1500, `BOULDER_Q_PATCH` 1024, `HUM_MOUNT_P_MAX` 4000 with the hummocks the larger of the two terms; the two test bounds of 15.1 loosened. Paul accepted the result on 2026-11-28.

Spots (seed 42 at 1024, a 256 m square around each; rms = median std of field − upsampled ground over 64 m windows; r1 → first retune → second tuning):

| Spot | rms (m) | Notes |
| --- | --- | --- |
| calm plain (584, 232) | 0.22 → 0.28 → 0.38 | a patch now reaches its north edge; (584, 240) 0.32 |
| rough patch (664, 440) | 0.21 → 1.28 → 2.69 | range over 64 m 1.0 → 6.1 → 12.3 m; P 7,000; 120 boulders per hectare |
| second rough patch (832, 328) | 2.40 | 70 boulders per hectare |
| foothill (568, 392) | 0.27 → 3.41 → 3.77 | a patch lies on it (P 3,625) |
| valley floor (584, 496) | 0.25 → 1.84 → 2.47 | |
| alpine (312, 328) | 2.21 → 4.96 → 4.96 | step between 4 m vertices from detail 5.4 m (53 degrees; the 16 m layer has 8 to 10 m steps there) |
| town on a 20 m slope (602, 600) | footprint within 2.4 m of P (r1: 9.8 m) | |

Land cells with mw ≤ 100 on seed 42 at 1024: 51 % (74 % before the second tuning), with P ≥ 2000 27 % (10 %); median rms of plain windows at P ≤ 1000 0.19 m, at P ≥ 2000 2.32 m. The 3 m aim at a patch core was not reached (2.69 m with hummocks of 15 m, the top of the asked range). At 2 m a patch is hummocky ground with scattered rocks, at 20 m rolling swells with boulders; from 300 m the patches do not show (Open after r2, 1). Screenshot sets `$OUT/v3d06b/` and `$OUT/v3d06c/` (README).

### 15.4 By hand on a GPU (Paul)

| Id | Look for | Outcome |
| --- | --- | --- |
| G29 | at 2 m over grassland, forest, heath and mountains the ground is not planar; mountains clearly rougher; plains gentle | met after the second tuning |
| G30 | no shimmer or popping at the clipmap rings flying low at 200 m/s | none seen |
| G31 | towns on level ground; places seated; nothing floats | met after the retune (terraces) |
| G32 | J toggles detail within a few seconds; far views as before | met |

Paul flew twice on 2026-11-28; the display held 60 frames per second with detail on and off.

## 16. Invariants

1. The preview opens `world.db` read-only and writes nothing but `--screenshot`'s file; nothing in `worldgen/`, `tools/`, `game/data/`, `extern/`, the schema or a golden file changes.
2. The field is a pure function of the world file, s, the pad places (every year: so of `--no-markers`, not of `--year`) and the seed; identical for any thread count, run and platform.
3. Coarse vertices of wet-only quads keep the 16 m height; lake quads are flat at their surface; quads touching river, lake or sea cells carry neither noise layer; up_mm stays within its quad's corner range.
4. Vegetation positions, yaw, scale, tint, the far set, `Far`, `Extra` and all counts are V3D-05's bit for bit in every mode; only Y follows the field (markers on, off or absent change vegetation Y within pads only).
5. Every instance, boulder and marker anchor is placed on `ground_height` or `ground_top` of the field Terrain3D draws.
6. Every control value has base in {0..10, 13, 14}, overlay in 0..16, blend in 0..255, other bits 0.
7. `--ground-detail off --no-boulders` gives V3D-05's preview but for the mine beacon's colour and the HUD key line.

## 17. Determinism notes

The field, factor fields, patch and cluster fields, pads, fine control, fine colour and boulder placement are integer arithmetic (`uint32`/`uint64` wrapping hashes, `int64` products, `fdiv` written out, `isqrt64`). The only float steps are the final mm-to-metre division (exact), `ground_low`, the boulders' tilt and yaw (rendering only) and the stats (printed only). Band order and thread count cannot change a value. The pad places come from a `std::map` in key order; no unordered container.

## 18. To verify (outcomes)

| Id | Assumed | Outcome |
| --- | --- | --- |
| W30 | `region_size` and `mesh_lods` set before `add_child` are honoured | false for `region_size` (set after `add_child` with `change_region_size`); true for `vertex_spacing` and `mesh_lods` |
| W31 | an 8192² import works in under about 3 s | true: 1.4 s |
| W32 | 128 m instancer cells cost under 1 ms a frame more at 2048 | draw calls ×9 at the bench view; no frame-time change measured under Xvfb or seen at the display's cap; fallback not built |
| W33, W34 | reach kept; no shimmer | true (Paul's flights) |
| W35 | `add_group_task` from the extension runs headless and on Windows | true (`add_native_group_task`) |
| W36 | 2048 at 4 m under 15 s and 6 GB | true: detail built in about 3.3 s, 2.7 GB static, 1.7 GB video |
| W37 | `get_height` equals the field at fine vertices | true |

## 19. Questions for Paul (decided 2026-11-28)

| Id | Decision |
| --- | --- |
| Q-V3D-06-1 | 4 m at every size |
| Q-V3D-06-2 | as recommended, then retuned twice on his flights (5, 15.3) |
| Q-V3D-06-3 | boulders and rugged ground |
| Q-V3D-06-4 | pads under every place that ever stood (7) |
| Q-V3D-06-5 | rock from the detailed slope |

**Open after r2.**

1. Relief does not read from the air: from 300 m the rough patches are invisible, and from 20 m the foothills look alike with detail on and off. The heights are there (15.3); the ground texture is one even colour under high, soft light, so the eye has nothing to read slope from. V3D-07 (real textures and a lighting pass) addresses it.
2. The check's debug time of about 150 s leaves little room under the 300 s timeout on Windows CI's slower runners.
3. W32's draw calls were judged only by frame time at the display's 60 Hz cap; an uncapped or VR measurement is still to come.
4. CI: runs 46182768045 and 46188837012; 46202078642 (the second tuning) pending.

## Revision notes

- r1 (2026-11-28): first draft for Paul's approval.
- r2 (2026-11-28): as built, accepted by Paul. 3.1 and 13.1 the region size after `add_child` (W30); 5 `ramp` zero to D = 4, nearness over 2,048 m, the 9 × 9 and 49 × 49 reliefs and the mountain weight, M ×1 to ×4, the patch field and rough weight, the fine cap 30 m, the hummock amplitude, grassland 200 and forest 300; 6 the long and short split with the short cap, the hummock octaves; 7 rewritten: places of every year (Q-V3D-06-4), pads on river cells, the radii, terraces at the footprint's mean with half the slope beyond 8 m, the fall from the cut, the calm fade; 8 the two layers and the shared sea guard; 9 the warp keys and the base of a fully overlaid point; 11 the boulder density with the patch, mountain and cluster fields, up to 4 a cell, the new diameters; 13.3 the measurements; 15 U67 to U69, the loosened bounds, the check runs as built, V10 restated, the tuning record; 18 outcomes; 19 decisions; Open after r2.
