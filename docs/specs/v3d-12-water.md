# V3D-12 Water

Status: **r2, approved by Paul on 2026-12-02** (Q-V3D-12-1 rejected and replaced by the rules of r2; Q2 to Q8 accepted as recommended). r2: narrow streams are ribbons at their true width that start as 0.4 m trickles (3.3, 3.8).

Twelfth stage of the 3D terrain viewer track, on top of V3D-11 r1 and its headset feedback rounds ("V3D-0n m" refers to their sections). It answers Paul in the headset: "right now the water is fully opaque so most of the beach/riverside is just obscured with water color", his earlier "water looks strange in VR without detail", and his ruling on r1: "we'll need some way to show the beginnings of rivers on the mountains as being little trickles not 8m wide rivers."

**No world change.** The stage reads `world.db` through the `worldgen` public API and writes nothing to it or to the source tree. Nothing under `worldgen/`, `tools/worldgen-cli/`, `game/data/` or the schema changes. C++ only; Godot 4.7.2, godot-cpp 10.0.0 and Terrain3D 1.1.0 as vendored, unpatched; no new dependency and no new asset file (the normal texture is generated, 5.3). Owner: viewer engineer.

**Not in this stage:** waterfalls and rapids; foam, surf and breaking waves; caustics; refraction; the view from under water (7); swimming and diving; boats; tides; weather, rain and ice; splashes and sound; standing pools in fen and marsh ground (design: "standing water"); river names; any change to the 2D viewer.

## 1. Purpose

Draw sea, lakes and rivers as water over ground. Today the sea is an opaque unshaded plane at 0 m (V3D-02 7, V3D-04 6), a lake is the height field raised to its surface and painted with the lake colour, and a river is ground paint over whole 16 m cells. After this stage: lake beds and river channels are part of the ground, a transparent water surface lies over them, its opacity grows with the water's thickness so shallows show sand, silt and gravel and the deep reads as solid colour, the shore line has no hard edge, the surface moves (waves with the wind, rivers with their flow) and reflects the sky and the sun, and trees stay out of the water. Streams too narrow for the ground mesh to carve are thin ribbons of clear running water on the ground at their true width, beginning as trickles at their sources. The same techniques serve flat screen and VR, at a cost VR can bear.

## 2. Parts

| Area | Files | Contents |
| --- | --- | --- |
| water core (plain C++, `unmapped_terrain_core`) | `gdext/src/terrain/water.hpp`, `.cpp` (new) | tables of 3.3; widths, tracing, levels and carving (3.3 to 3.6); the level grid and its query (3.7); ribbon geometry (3.8); lake rules (3.2); the vegetation filter (4.3); camera floors (7); `water_alpha` and the colour table (5.2); the normal texture (5.3); `--at-water` (8.2); option parsing and status text |
| ground | `detail.*`, `ground.*`, `terrain_data.*` | lake beds (3.2), carving inside the bands, bed paint and wet band (4.1, 4.2) |
| scene | `terrain_preview_water.cpp` (new), `terrain_preview.cpp` | the sea material, the inland water and ribbon meshes, the shader, key O, status, bench, HUD |
| perf | `perf.*`, `gdext/tools/perf_bench.sh` | paths P-shore, P-river and P-stream (6.4) |
| tests | `gdext/tests/water_test.cpp`; `terrain_check_water.cpp` | U146 to U161, T114 to T122 (9) |

## 3. What is water

### 3.1 Data read

Layers (P1-02 3): `water` (0 dry, 1 river, 2 lake, 3 ocean), `water_depth` (dm), `flow_dir` (D8, 8 on ocean), `flow_accum` A (u32 cells, new to the viewer: order of 3.5 and width of 3.3), `river` (class 1 to 15), `lake` (u32 id, new to the viewer); `elevation` e (dm); the `climate` row's `wind_toward` (D8 code). Every layer is optional as today: without `water` nothing of this stage is drawn but the sea; without `river`, `flow_dir` or `flow_accum` rivers stay painted as V3D-02 5.2; without `lake` lakes are grouped by 4-connected `water` 2 cells of equal e + d (e + d is constant per lake, P1-02 invariant 11). Without the wind, waves move toward NE (code 7) and the status says so.

**River threshold T** (cells; P1-02 4, `river_min_area_m2` 125000 gives 489) is not in the world file. The viewer takes T = the smallest A over cells of `river` class 1 (W81). A river cell has T ≤ A, so this is T or a little above it.

Coordinates in this section are integers: positions in mm (cell (x, y) centre at (16000 (x − N/2), 16000 (y − N/2)), as `cell_to_world` × 1000), heights in mm. Heights are **world heights before `--relief`**; every height written to the field or a mesh is mapped by `Relief::map` last (V3D-11 relief preview), so lakes and rivers scale with their land and every classification reads world heights. s is the fine field spacing in mm (4000 by default, `--ground-detail`).

### 3.2 Sea and lakes

- **Sea:** surface Y = 0 (sea level, never scaled), the existing 800 km plane with the material of 5. Its extent is unchanged; the shore line is where the drawn ground crosses 0.
- **Lake beds:** coarse heights under lakes become the bed: `hd(c) = e` everywhere (was e + d where e > 0 and d > 0; V3D-06 4, V3D-01 5.2). The lake's level is L = 100 (e + d) mm, one value per lake. Every land cell next to a lake has e ≥ L / 100 (P1-02 H3's flood level), so the upsampled ground crosses L between a lake cell and its land neighbours and gives the shore line. Lake quads keep V3D-06's rule of no detail noise.
- **Lake surface:** a fine vertex v belongs to lake ℓ when any coarse cell (i + di, j + dj), di, dj ∈ {−1, 0, 1, 2}, with (i, j) = v's upsampling cell (V3D-06 4), is a cell of ℓ (several lakes: lowest id). Its level W(v) = L_ℓ. Lakes win over rivers.

### 3.3 River tables and widths (normative)

| Class c | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 to 15 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| hydraulic width at the class's lower bound A = T 2^(c−1) (dm) | 20 | 28 | 40 | 57 | 80 | 113 | 160 | 226 | 320 | 453 | 640 |
| centre depth D (mm) = min(2500, 400 + 150 (c − 1)) | 400 | 550 | 700 | 850 | 1000 | 1150 | 1300 | 1450 | 1600 | 1750 | 1900 to 2500 |
| flow speed v (m/s) = min(1.2, 0.3 + 0.07 c) | 0.37 | 0.44 | 0.51 | 0.58 | 0.65 | 0.72 | 0.79 | 0.86 | 0.93 | 1.0 | 1.07 to 1.2 |

**Width is continuous, not per class** (r2), so it never steps where a class changes:

```
wA(A)  = min(64000, isqrt(floor(4 000 000 * A / T)))            mm, int64; wA(T) = 2000
w(node) = 400 + floor((wA(A_node) - 400) * min(U_node, 1 500 000) / 1 500 000)   mm
```

**Taper.** U is the stream length from its farthest source, in mm, computed in the order of 3.5 pass 1: a source has U(C_k) = 0; U(O_k) = max over k's in-nodes of U(I) + h(in-node → C_k) + h(C_k → O_k), with h = 8000 for an orthogonal half step and 11314 for a diagonal one (a source: U(O_k) = h(C_k → O_k)); an in-node from river cell u has U(O_u), from a lake U = 1 500 000 (lake outlets are full width). A_node: A_u at in-node from river cell u, A_k at O_k and at a source's C_k; a lake in-node uses A_k. So every stream begins as a **0.4 m trickle** and reaches its hydraulic width 1.5 km downstream. On the hydrology data: a source drains A ≥ T, 0.125 km², whose hydraulic width is 2 m; the taper, not a lower table, gives the trickle, so wide rivers keep r1's widths. w never falls downstream (A rises strictly, U never falls). Width along a piece at fraction f = (j b + a) / (4 b) (3.5): w = w(I) + floor((w(O) − w(I)) (j b + a) / (4 b)); half width hw = floor(w / 2).

**Ribbon or channel** (per piece, 3.4): a **channel** (carved, 3.5 to 3.7) when w(I) ≥ 2 s (8 m at the default spacing; the channel then spans two vertices); else a **ribbon** (3.8). Since w never falls, a stream is ribbon down to one node and channel from there on. The first channel piece downstream of a ribbon piece (its in-node from a river cell whose pieces are all ribbons, or a source) is an **entry piece**.

### 3.4 Tracing (normative)

For each river cell k (`water` 1, class c ≥ 1) in index order, with downstream cell d = k + D8[`flow_dir`[k]] and centre C_k:

1. Out-node O_k = (C_k + C_d) / 2.
2. In-nodes: for each 8-neighbour u in D8 code order whose `flow_dir` points to k and whose `water` is 1 or 2, I = (C_u + C_k) / 2. With none, k is a source and I = C_k.
3. One **piece** per in-node: the quadratic Bézier I, C_k, O_k flattened to the five points P_j = ((4 − j)² I + 2 j (4 − j) C_k + j² O_k) / 16, j = 0 to 4 (exact: all coordinates are multiples of 8000 mm). Pieces are numbered in (k, u) order. A piece carries c and D of cell k, w(I) and w(O) (3.3), its kind (ribbon, channel, entry), and a **stained** flag (5.2) when the ground type of k is marsh (4) or fen (5).
4. A piece whose in-node comes from a lake cell starts with opacity 0 and reaches full opacity at P_2; a piece whose d is ocean or lake ends with opacity falling to 0 from P_2 to P_4 (mouths and inlets: the sea or lake surface takes over without two surfaces blending, 3.7).

### 3.5 Levels (normative; channel pieces only)

S_meas(P) = (minimum of the uncarved world field over fine vertices within hc + 2000 mm of P) − 300 mm, hc = w(P) / 2, read from the field function (V3D-06 8 is a pure function of coordinates, so it is computed on the main thread before the bands; pads included).

- **Pass 1**, cells in ascending `flow_accum`, ties ascending index, cells with at least one channel piece: S(O_k) = min(S_meas(O_k), S(I) of each channel piece's in-node), where an in-node from river cell u has S(O_u) when u has a channel piece, S_meas(I) + 300 when not (**entry**: no freeboard, so the channel starts at the ground the ribbon runs on), from lake cell u has L_u; a source has S(C_k) = S_meas(C_k) + 300.
- **Pass 2**, the reverse order, the same cells: S(O_k) = max(S(O_k), base), base = 0 if d is ocean, L_d if d is a lake cell, else S(O_d); then an in-node level S(I) of k that is not an earlier S(O_u) = max(S(I), S(O_k)).

Result: levels never rise downstream, a mouth is at 0 and an inlet at its lake's level. Level along a piece at segment j (P_j to P_{j+1}) and projection a / b (a = (X − P_j)·(P_{j+1} − P_j), b = |P_{j+1} − P_j|², a clamped to [0, b]): S = S(I) + floor((S(O) − S(I)) (j b + a) / (4 b)).

### 3.6 Carving (normative, integer, inside each band; channel pieces only)

For fine vertex v and piece p: r = the distance in mm from v to p's polyline (for each segment, r² = |v − P_j|² − floor(a² / b) when 0 < a < b, else the squared endpoint distance; r = isqrt of the smallest), j and a of the nearest segment; hc = w / 2 at that point (3.3). Depth: De = D, or on an entry piece De = floor(D · min(2 (j b + a), 4 b) / (4 b)) (0 at I, full from P_2). Target and cut:

```
bed  (r <= hc):  t = S - floor(De (hc² - r²) / hc²)
bank (r >  hc):  t = S + (r - hc)                       (45 degree bank)
taper:  tau = 1024 for r <= hc + 2000;  floor(1024 (hc + 8000 - r) / 6000) up to hc + 8000;  0 beyond
new_p(v) = up_mm(v) - floor(max(0, up_mm(v) - t) tau / 1024)
```

up_mm is the field after noise and pads; the carved field is min over every channel piece within hc + 8000 mm of v (a piece index per coarse cell finds them), which does not depend on piece order or band split. Ribbons cut nothing. Carving runs only with ground detail on (f > 1). With `--ground-detail off` rivers stay painted (V3D-02 5.2), no ribbons are drawn, and only lakes and sea change.

### 3.7 Inland water surface

**Level grid.** W(v) for a fine vertex: its lake level (3.2), else, when the nearest channel piece p* (smallest r, ties lower index) has r ≤ hc* + s, S of p* at v (3.5), else none. Stored sparsely, per 64 m tile, int32 mm.

**Meshes.** Tiles of 512 m. LOD 0: every fine quad split along the (i, j)-(i + 1, j + 1) diagonal as Terrain3D's mesher; a triangle is emitted when its three vertices have W and none of them has an uncarved field below 0 (the sea's ground). Vertex Y = Relief::map(W). LOD 1: the same on the 16 m sub-grid (every f-th vertex), drawn beyond 1,200 m (Godot visibility range on the tile nodes, 50 m margin). Mesh edges lie at r ≈ hc + s on banks above the level, so the ground hides them. Vertex data: CUSTOM0 = (flow x, flow z, speed m/s, kind) with kind 0 lake, 1 river, 2 stained lake, 3 stained river, 4 ribbon, 5 stained ribbon, flow the unit tangent of p*'s nearest segment (lakes: the wind direction and 0.05 m/s); COLOR.a = the piece's opacity of 3.4 step 4 (lakes 1).

**Query.** `water_level(X, Z)`: on the triangle of the LOD 0 grid under (X, Z) when all three vertices have W, the plane through them; else 0 when the drawn ground there is below 0 (sea); else none. **Water depth** = level − `ground_drawn` (V3D-11); water exists where it is above 0. Ribbons have no level: they are shallow by definition (4.3 uses their distance instead).

### 3.8 Ribbons: narrow streams (normative)

A ribbon is a strip mesh on the drawn ground along the ribbon pieces' polylines P_0 to P_4, at true width.

1. **Sections along the path.** On each segment P_j to P_{j+1}: a section at P_j, at every point where the segment crosses a fine grid line (X or Z a multiple of s from the field origin, or the mesher's diagonal), and in between so that no two sections are more than 1,000 mm apart (equal parts of each gap); positions in integer mm, rounded toward P_j. Crossing every grid line puts the centreline on the drawn triangles exactly, so it neither floats nor cuts in along its length. P_4 is the next piece's P_0 and is emitted once.
2. **Across.** Five vertices at offsets −(hw + 150), −hw, 0, +hw, +(hw + 150) mm along the left normal of the segment (the normal of the joint's mean tangent at a P_j). COLOR.a 0, 1, 1, 1, 0 times the opacity of 3.4 step 4 and of rule 5: a soft edge 150 mm wide, no hard line.
3. **Height.** Each vertex Y = `ground_drawn` at that vertex (drawn metres, relief applied) + **lift 0.03 m**. Cross slope: each vertex follows its own ground, so the ribbon tilts with the bank, except that a vertex higher than the centre by more than 0.5 × its offset is lowered to centre + 0.5 × offset (at most a 1:2 tilt): the strip never climbs a bank as a wall; the part lowered below the ground is hidden by it and reads as the bank. Vertices are never raised above ground + lift, so a ribbon never floats over a hollow.
4. **Steep ground.** No special case: the ribbon follows the ground as a thin fast run. Speed in CUSTOM0 = min(3.0, v(c) + 4 g) m/s, g = |Δ ground_drawn| / Δ length between the section and the next; roughness rises with it (5.3). Waterfalls are out of the stage.
5. **Ends.** A section is dropped when its centre lies under another water surface: `water_level` (lake, sea or channel) ≥ its centre Y − 0.03 m. COLOR.a falls linearly to 0 over the last 4 m before a dropped section. So a ribbon runs into a lake, the sea or a channel it joins as a tributary down the bank and ends under that surface. **Into its own channel:** the ribbon continues over the entry piece from P_0 to P_2 with COLOR.a falling from 1 to 0 (cross-fade) while the channel's water deepens from 0 at I (3.6 De, 3.5 entry level): at I the ribbon is w(I) wide at ground + 0.03 m, the channel 2 hc = w(I) wide at level S(I), which is the cut ground there, so neither width nor level steps (T122). Rule 5's drop does not apply on the entry piece.
6. **LOD and distance.** Tiles of 512 m, one mesh per tile and width band. LOD 0 as above within 300 m of the camera; LOD 1 beyond: sections at P_j only, three vertices (−(hw + 150), 0, +(hw + 150), COLOR.a 0, 1, 0), lift 0.10 m. Visibility (Godot visibility range per node, 50 m margin):

| Band (w at the piece's out-node) | `flat` | `vr` |
| --- | --- | --- |
| below 1 m | 600 m | 400 m |
| 1 to 3 m | 1,500 m | 800 m |
| 3 m to 2 s | 2,500 m | 1,200 m |

Beyond its range a stream shows as its bed and wet-band paint (4.1, 4.2). A 1 m stream at 800 m is about 2 pixels wide in the `vr` eye; narrower ones would shimmer.

## 4. Ground under and beside water

### 4.1 Beds

| Water | Ground under it | Colour (sRGB) |
| --- | --- | --- |
| sea | shore type 14 (sand, as today) | unchanged, 0xB8A878 |
| lake | type 13, now the silt bed | 0x6B6250; stained lake 0x4A3F2E |
| channel, r ≤ hc | base id 13 in the fine control, gravel | 0x7A7264; stained 0x5A4C36 |
| channel bank, hc < r ≤ hc + 2000 | overlay 13 at blend 128 on the land ground | as above |
| ribbon, r ≤ max(hw, s / 2) | overlay 13 at blend floor(128 min(w, s) / s) on the land ground | as above |

Rivers are no longer painted with the river colour over whole cells when ground detail is on: the coarse `river_paint` is not used by the fine control and colour, and the bed band replaces it. A ribbon's bed paint is a faint gravel line as wide as one field spacing, since the control is per fine vertex; its strength grows with the stream.

### 4.2 Wet band

Fine vertices with an uncarved world height h within 800 mm above a sea (0) or lake level L, or within hc + 2000 mm of a channel, multiply their colour by m / 255: m = 191 at h ≤ level + 300 mm (and every bank vertex), linear to 255 at level + 800 mm; colour byte = (byte · m + 127) / 255. Near a ribbon (r ≤ hw + s / 2): m = 255 − floor(64 min(w, s) / s); several sources: the smallest m. The control image is unchanged by it.

### 4.3 What stays out of the water

At each instance point, with depth = `water_level` − `ground_drawn` (none counts as dry) and r the distance to the nearest channel or ribbon piece:

| Kind | Dropped when |
| --- | --- |
| trees, shrubs, snags, dead trees and stumps (every tier and the far impostors) | depth > −500 mm (within 0.5 m above the water), or r < hc + 1500 mm from a channel, or r < hw + 600 mm from a ribbon |
| cover c0 to c11 but reeds | depth > 0, or r < hw from a ribbon |
| reeds | depth > 600 mm, or on the sea (unchanged rule), or r < hw / 2 from a ribbon |
| boulders | never (stones in streams and on beds stay) |

So trees may lean over a trickle and keep 1.5 m back from a river. The filter runs after placement and is the same at `flat` and `vr`, so V3D-10 V9 (every `vr` instance is one of `flat`'s) still holds. Markers stand at max(field at the anchor, `water_level`) so a marker in a channel is not under water.

## 5. The look

### 5.1 Techniques (normative)

One `ShaderMaterial` shader for the sea plane, the inland meshes and the ribbons: `blend_mix`, `depth_draw_never`, `cull_back`, lit (not unshaded), `hint_depth_texture` only. **Not used:** `hint_screen_texture` (refraction), screen-space reflection (the environment's SSR stays off), reflection probes, planar reflections, vertex displacement, tessellation. Thickness t = the distance along the view ray from the surface to the depth buffer's surface behind it, in metres, per pixel and per eye (each eye reads its own depth layer, so both eyes agree on geometry; W75).

### 5.2 Opacity and colour (normative constants; `water_alpha` mirrors them in C++)

a(t) = 1 − exp(−t / L_k); colour = mix(shallow_k, deep_k, a); ALPHA = clamp(a + 0.6 F · smoothstep(0, 0.4, t), 0, 1) · COLOR.a, with F = Schlick Fresnel, F0 0.02 (SPECULAR 0.25). Since a(0) = 0 and the Fresnel term is faded to 0 at t = 0, opacity rises from 0 at the shore line: no hard line. **Ribbons** (kinds 4, 5) are thin by definition and do not read t: colour = shallow_k of river (stained), ALPHA = clamp(0.30 + 0.6 F, 0, 1) · COLOR.a, so they read as clear water over the bed with a sheen.

| Kind | shallow | deep | L_k | a at 0.3 / 1 / 3 m |
| --- | --- | --- | --- | --- |
| sea | 0x5B9C94 | the ocean record's colour (`sea_colour`, as today) | 3.0 m | 0.10 / 0.28 / 0.63 |
| lake | 0x4F8478 | 0x1C3440 | 2.0 m | 0.14 / 0.39 / 0.78 |
| river | 0x5E8A7A | 0x24403F | 1.5 m | 0.18 / 0.49 / 0.86 |
| stained (marsh or fen) | 0x6E6844 | 0x2A2216 | 1.0 m | 0.26 / 0.63 / 0.95 |

Stained lake: more than half of the distinct land cells 8-adjacent to its cells are marsh or fen. Beyond the map the sea has no ground behind it, so t is large and the sea is its deep colour. **Far sea:** from 4 km to 8 km from the camera the sea's lit output blends to ALBEDO 0, SPECULAR 0, EMISSION = the deep colour, so beyond 8 km it is exactly the unshaded colour of V3D-04 6 and meets the fog and sky ground with no band.

### 5.3 Surface normals and motion

Normal texture: 256 × 256 RGBA8, generated at load by `water_normal_texture()` (integer hash value noise, three octaves on a 256-periodic lattice, central differences), mipmapped, anisotropic filtering, repeating. Two samples in world XZ:

| Kind | Layer 1 (scale, speed) | Layer 2 | Direction | Strength |
| --- | --- | --- | --- | --- |
| sea | 7 m, 0.35 m/s | 19 m, 0.20 m/s, turned 30° | toward `wind_toward` | 0.30 |
| lake | 7 m, 0.05 m/s | 19 m, 0.03 m/s, turned 30° | toward the wind | 0.15 |
| river | 5 m, v(c) | 13 m, 0.6 v(c) | along CUSTOM0's flow | 0.25 |
| ribbon | 1.5 m, CUSTOM0 speed | 4 m, 0.6 × that | along CUSTOM0's flow | 0.35 |

Strength is faded linearly to 0 between 300 m and the fade end (6.2), and multiplied by smoothstep(0, 0.4, t) at the shore (not for ribbons). ROUGHNESS 0.06 sea, 0.04 lake, 0.10 river; ribbon 0.10 rising linearly to 0.22 as the speed goes from v(c) to 3 m/s; all raised to the level's minimum (6.2). Sky reflection is the environment's radiance on a smooth dielectric and the glint is the sun's specular; both are ordinary per-pixel lighting, the same in both eyes. Time: `TIME`, or the fixed `--water-time`.

## 6. VR and cost

### 6.1 Rules

No per-eye mismatch: nothing reads another pixel's colour, every term is a function of the pixel's own view ray, depth and world position. The depth copy Godot makes for `hint_depth_texture` is the one extra pass; its cost is part of the budget. Specular aliasing is the VR risk (sparkle on small normals): handled by the distance fade, the roughness floor and the ribbons' width bands (3.8 rule 6), judged in the headset (HW5, HW8).

### 6.2 Settings per quality level (V3D-10 8.2 gains two rows; ribbon ranges in 3.8)

| Item | Option | `flat` | `vr` |
| --- | --- | --- | --- |
| normal fade end | `--water-fade <m>` (300 to 3,000) | 1,500 | 800 |
| roughness floor | `--water-glint sharp\|soft` | sharp: none | soft: 0.10 |

### 6.3 Budget (normative)

At `vr`, stereo proxy at the default eye (2368 × 2536, render scale 870), seed 42 at 1024 and 2048: P-shore, P-river and P-stream GPU median at most **0.8 ms** above the same path with `--look-v3d11 water`, frame p95 ≤ 9.0 ms and p99 ≤ 11.1 ms (V3D-10 V1); P-walk, P-rough, P-mountain and P-far GPU median within 0.3 ms of before. In the headset: own p99 ≤ 11.1 ms at `--at-water beach`, `river` and `stream` (today's run: own median 5.1, p99 7.0 ms). Load: levels, meshes, ribbons and the extra carving add at most 1.5 s at 1024 on Paul's laptop (bench line, 8.3). Ribbons in view are cheap by construction: about 5 vertices a metre within 300 m and 1.5 a metre beyond, and tiny screen area; their vertices drawn at the P-stream start are printed by the bench line and must stay under 60,000 at `flat`.

### 6.4 Bench paths (V3D-10 5 gains three; `all` is unchanged)

| Id | Start | Motion | Frames |
| --- | --- | --- | --- |
| P-shore | `--at-water beach`, eye height | stands; yaw = heading + 70° sin(2π t / 12 s); pitch −8° + 6° sin(2π t / 7 s) | 1,800 |
| P-river | `--at-water river`, eye height | as P-shore | 1,800 |
| P-stream | `--at-water stream`, eye height | as P-shore, pitch −15° + 6° sin(2π t / 7 s): a mountain headwater, ribbons near and far, the slope behind | 1,800 |

`--perf shore,river,stream` runs them (also `--perf water`); `perf_bench.sh --water` runs `--perf water` at `vr` and `flat`, mono and stereo, at both sizes.

## 7. Cameras, wading and the view from under water

Under water is not drawn: the surface is single-sided and every camera is kept above it. Flat camera and VR fly: eye ≥ `water_level` + 0.3 m wherever a level exists. VR on foot: the rig stands on max(`ground_drawn`, `water_level` − 1.4 m), so the walker wades up to the chest and in deeper water floats with the eyes about 0.3 m above the surface (Q-V3D-12-2). A head lowered below the surface by crouching sees the bed without water; accepted. Ribbons change no camera rule.

## 8. Options, keys, status

### 8.1 Options

| Option | Meaning |
| --- | --- |
| `--look-v3d11 water` | the water of V3D-11 exactly: opaque unshaded sea, lakes at their surface, painted rivers, no carving, no ribbons, no filter |
| `--at-water beach\|river\|lake\|mouth\|stream\|join` | start place of 8.2, eye height (with `--above`/`--alt` as other starts) |
| `--water-time <s>` | 0 to 3,600: water motion frozen at that time (screenshots, checks) |
| `--water-fade <m>`, `--water-glint sharp\|soft` | 6.2 |

Accepted with `--vr` (V3D-11 6.1). Refusals: `--look-v3d11 <v>: water`; `--at-water <v>: beach, river, lake, mouth, stream or join`; `--water-time <v>: 0 to 3600`; `--water-fade <v>: 300 to 3000`; `--water-glint <v>: sharp or soft`; `--at-water cannot be combined with --at, --at-forest, --at-peak, --at-marker, --at-wood or --at-corruption`.

### 8.2 `--at-water` places (normative; ties: smaller row, then smaller column, distance to the map centre squared)

| Place | Cell | Camera |
| --- | --- | --- |
| beach | land cell with an ocean 8-neighbour and e ≤ 30 dm, nearest the map centre | cell centre; heading to the first ocean neighbour in D8 order |
| river | river cell with a channel piece and class ≥ 5 (else of the largest class) nearest the centre | C_k moved hc + 6 m to the left of the flow (looking downstream); heading to C_k |
| lake | land cell 4-adjacent to the largest lake (most cells, ties lowest id) nearest the centre | cell centre; heading to its first lake neighbour in order E, S, W, N |
| mouth | river cell with ocean downstream, largest class, then largest `flow_accum`, then lowest index; from it 5 steps upstream (the upstream river neighbour of largest `flow_accum`, ties lower D8 code) | that cell's centre; heading to the mouth cell |
| stream | source cell of largest e (ties lowest index); from it 6 steps downstream, stopping early at a cell with a channel piece or a non-river downstream cell | that cell's C_k moved hw + 3 m to the left of the flow; heading to the source's centre (looking upstream) |
| join | cell k holding an entry piece whose in-node is from a river cell u, nearest the centre | C_u moved hw + 6 m to the left of the flow; heading to C_k |

The start line prints `TerrainPreview: at-water <place>: cell (x, y), heading <h>`. Without the needed water: `at-water <place>: none in this world` and the default start.

### 8.3 Key, status, HUD, bench

Key **O**: water of this stage or `--look-v3d11 water`, reopening the world (as keys G, J, X). `HUD_KEYS` gains `, O water`. Status: `water: sea, <l> lakes, <p> river pieces (<q> channel, <r> ribbon; classes <a> to <b>), wind toward <code name>[ (assumed)]`, or `water: v3d11 look`, or `water: rivers painted (ground detail off)`; the existing `no water layer` and `no water_depth layer` lines stay. HUD: the above-ground line gains `, water <d.d> m deep (<sea|lake|river class c>)` when depth > 0 under the camera, else `, stream <w.w> m wide` when within hw of a ribbon. Bench: `UNMAPPED-TERRAIN-BENCH: water: pieces <p>, levels <ms> ms, carve <ms> ms, meshes <ms> ms, ribbons <ms> ms, vertices <v>, triangles <t>, ribbon vertices <rv>`.

## 9. Tests

### 9.1 Unit tests (`gdext-terrain-tests`, no Godot)

| Id | Test |
| --- | --- |
| U146 | tables of 3.3 for every class; wA at A = T, 2T, 16T, 1024T, 2^32 − 1; 2 s at s = 2000, 4000, 8000 |
| U147 | tracing on hand grids: source, straight, bend, confluence, lake outlet and inlet, mouth; nodes and P_j exact; piece order; piece kinds; opacity ends |
| U148 | levels: both passes on the hand grids, ribbon cells skipped, entry level S_meas + 300; never rising downstream; mouth 0; inlet L; along-piece formula |
| U149 | carving: bed, bank and taper values at chosen r; entry depth ramp; ribbons cut nothing; min over pieces unchanged by piece order; bands byte-identical for 1, 3 and 16 bands; untouched beyond hc + 8000; FNV-1a 64 of the alpine fixture's field at s = 8 and 4 re-recorded (U57) |
| U150 | lake beds: hd = e; the shore crossing exists between every lake cell and its land neighbours on a fixture |
| U151 | level grid, lake over river, triangle rule (sea vertices drop it), `water_level` and depth, LOD 1 sub-grid |
| U152 | bed and bank control ids and colours, ribbon bed blend; wet band bytes, ribbon m; control image unchanged by the band |
| U153 | the filter of 4.3 per kind, ribbon set-backs, boulders kept, reeds to 0.6 m, `vr` instances a subset of `flat`'s |
| U154 | camera floors and the wading support of 7 |
| U155 | `water_alpha` and colours against 5.2's table (a at 0.3, 1, 3 m to ±0.005), ribbon alpha, stained rule, far-sea blend weights |
| U156 | options and refusals of 8.1; `--at-water` on hand grids, ties included, `stream` and `join` too; status and HUD texts |
| U157 | normal texture: periodic edges, unit-length normals ±1/127, FNV-1a 64 recorded |
| U158 | taper: U on hand grids (orthogonal and diagonal steps, confluence max, lake outlet 1.5 km); w = 400 at a source, wA at U ≥ 1.5 km; w never falls downstream; T from the smallest class 1 A |
| U159 | ribbon sections on a hand field: one at every grid-line and diagonal crossing, none more than 1,000 mm apart, P_4 once; centre vertices on `ground_drawn` + 0.03 m exactly |
| U160 | ribbon across: offsets, COLOR.a, the 1:2 high-side cap on a cross slope, no vertex above ground + lift; speed on a 1:1 slope = 3.0 m/s |
| U161 | ribbon ends: drop under a lake, the sea and a channel with the 4 m fade; entry cross-fade P_0 to P_2; at I ribbon width = 2 hc and ribbon Y − channel level ≤ 0.03 m; LOD 1 and the width bands of 3.8 |

### 9.2 Terrain check (`gdext-terrain-check`, inside existing detail runs; adds at most 20 s on `linux-gcc-debug`, which stays under 250 s)

| Id | Check |
| --- | --- |
| T114 | the sea's, the inland meshes' and the ribbons' material is the shader of 5.1 with `hint_depth_texture` and no screen texture; SSR off; mesh tiles and counts match the status line |
| T115 | at 48 channel points: Terrain3D `get_height` at the centreline ≤ level − De / 2 (entry pieces past P_2), at r = hc + 2 m ≥ level; levels never rise along 20 traced rivers |
| T116 | each lake's deepest cell: ground = its mapped bed within 2 cm; surface Y = mapped L; at `--relief 0.6` too (replaces T110's lake item) |
| T117 | every tree, shrub and cover instance of the filled cells passes 4.3 |
| T118 | stereo proxy screenshot at `--at-water beach --water-time 0`: the two eyes' mean colour over the water pixels of a central 400 × 400 box differ by ≤ 3 of 255 per channel |
| T119 | `--look-v3d11 water`: field, control and colour hash as built by V3D-11's code path; sea material unshaded and opaque; no ribbon node |
| T120 | refusals of 8.1; `--at-water` on seed 49 at 512 prints the cell for each place |
| T121 | headwater, `--at-water stream` on seed 42 at 1024: the source's ribbon is 0.4 m wide; along 20 traced streams width never falls; at 500 ribbon triangle centroids Y − Terrain3D `get_height` is in [−0.06, +0.15] m, also at `--relief 0.6`; no ribbon vertex under a lake, sea or channel level |
| T122 | at every entry node of the world: ribbon and channel widths equal within 1 mm, ribbon Y and channel surface Y within 0.05 m, ribbon COLOR.a 0 at the entry piece's P_2 |

Earlier checks that change with intent: T7 and T14 (the sea plane: same size and place, new material), T44 (lake quads are now flat beds without noise, not flat surfaces), U54 (lake quad case), U57 (hash), T110 (lake item moves to T116).

### 9.3 Screenshots (engineer, Xvfb, seed 42 at 1024, `--hud off --water-time 0`, 1600 × 900, each also with `--look-v3d11 water`; to `~/.cache/the-unmapped/out/v3d12/`)

`beach-2` (`--at-water beach --pitch -10`), `river-2` (`--at-water river --pitch -15`), `lake-2` (`--at-water lake --pitch -10`), `mouth-40` (`--at-water mouth --above 40 --pitch -25`), `above-300` (`--at-water mouth --above 300 --pitch -60`), `stream-2` (`--at-water stream --pitch -15`), `stream-60` (`--at-water stream --above 60 --pitch -35`), `join-8` (`--at-water join --above 8 --pitch -30`), `far` (V3D-10 9.1), and `beach-2` with `--stereo-proxy`. The engineer states for each: sand, silt or gravel visible under the first metre of water; deep water solid; no hard shore line; no tree in water; no seam where a river meets sea or lake; for `stream-*`: the trickle at the source under a metre wide, no floating or buried stretch on the slope; for `join-8`: no step in width or level where the ribbon becomes a channel.

### 9.4 Headset checklist (Paul, one session)

| Id | Check |
| --- | --- |
| HW1 | beach at eye height: the sand shows through the shallows, the sea turns solid further out, no line along the shore |
| HW2 | river bank: bed and banks show through the water; the flow direction reads |
| HW3 | lake shore and a river mouth seen from 40 m: they read as water over ground |
| HW4 | both eyes agree on the water (no flicker, no ghosting, no difference at the view's edges) |
| HW5 | sky reflection and sun glint look natural and do not sparkle when moving the head |
| HW6 | wading into a river and a lake keeps the eyes above the surface |
| HW7 | `UNMAPPED-VR` line at beach, river and stream starts pasted back; own p99 ≤ 11.1 ms |
| HW8 | mountain headwater (`--at-water stream`): the stream begins as a trickle and widens downhill, lies on the ground (neither floating nor sunk), runs fast on the steep part, trees close beside it; distant streams do not shimmer |
| HW9 | `--at-water join`: the stream grows into a carved river with no visible step |

Round cap: one headset session; defects go to V3D-12a. No golden hash: nothing reaches a world file.

## 10. Determinism

Nothing reaches a world file. Widths, tracing, levels, carving, the level grid, ribbon section positions, the filter and the normal texture are integer (positions and heights in mm, int64 products; floor division written out for negatives), so the field, control and colour hashes are the same on GCC, Clang and MSVC and for any band split and thread count (U149, T52). Shader terms, ribbon heights (`ground_drawn` is float) and mesh positions are floats, viewer side only. Water motion depends on time; screenshots and checks use `--water-time`.

## 11. To verify (engineer, first, against the running build)

| Id | Assumed |
| --- | --- |
| W75 | `hint_depth_texture` in a spatial shader works in Godot 4.7.2 Forward+ under multiview (stereo proxy route A and OpenXR), each eye reading its own layer. **Verify first, in a one-hour spike; if it fails, stop and report to the lead before building the rest** |
| W76 | the layers `lake` (u32) and `flow_accum` (u32) read through the existing optional-layer path |
| W77 | the `climate` row's `wind_toward` is reachable through the `worldgen` public API; if not, NE is assumed (3.1) and the lead is told |
| W78 | transparent surfaces receive the sun's shadows and take the depth fog in Forward+ |
| W79 | with `blend_mix` the alpha also scales the specular (glint fades in shallows); if not, the shader multiplies SPECULAR by the alpha |
| W80 | the depth copy's cost at the proxy's eye size is under 0.3 ms GPU (bench diagnosis lines) |
| W81 | the smallest `flow_accum` over class 1 cells is within 2% of T (489) on seed 42 at 1024 and 2048 (print both in the bench line); the world file holds no tuning value, and `worldgen` exposes `river_threshold_cells` but not the record. If it is further off, the lead is told |
| W82 | `ground_drawn` matches the triangles Terrain3D draws at LOD 0 (V3D-11), so rule 1 of 3.8 puts the centreline on them; and ribbon meshing of a 1024 world fits the 1.5 s load budget |
| W83 | beyond 300 m Terrain3D's coarser clipmap differs from `ground_drawn` by less than LOD 1's 0.10 m lift on most of a ribbon; where `stream-60` or `far` shows a buried or floating far ribbon, the engineer lowers the ranges of 3.8 and reports the values |
| W84 | Godot's back-to-front sort of the ribbon tile and the channel tile at an entry piece gives no visible blending error in the cross-fade (both are thin and nearly clear) |

## 12. Questions for Paul

Decided (Paul, 2026-12-02, on r1):

| Id | Question | Ruling |
| --- | --- | --- |
| Q-V3D-12-1 | Rivers narrower than 8 m drawn 8 m wide at the default spacing? | Rejected: "8m is pretty big, we'll need some way to show the beginnings of rivers on the mountains as being little trickles not 8m wide rivers." Replaced by the ribbons and the taper of r2 (3.3, 3.8) |
| Q-V3D-12-2 | Floating with the eyes 0.3 m above water deeper than 1.4 m | Accepted |
| Q-V3D-12-3 | Lakes and rivers in marsh and fen peat-brown and darker | Accepted |
| Q-V3D-12-4 | From 2 km small rivers show as a dark notch, not a blue line | Accepted (r2: streams below 8 m show as a faint bed line beyond their range, Q7) |
| Q-V3D-12-5 | Sea waves move with the prevailing wind | Accepted |
| Q-V3D-12-6 | Trees kept 1.5 m back from river channels and 0.5 m above lake and sea level | Accepted (r2: 0.6 m beyond the water's edge for ribbons) |

Open:

| Id | Question | Recommendation |
| --- | --- | --- |
| Q-V3D-12-7 | Ribbons are drawn to 600 m (under 1 m wide), 1,500 m (1 to 3 m) and 2,500 m (wider) on flat screen, 400, 800 and 1,200 m in VR; beyond that a stream shows only as its faint gravel and wet line. Accept? | Accept: farther, a thin strip is under a pixel and shimmers in the headset Decided by Paul, 2026-12-02: accepted as recommended. |
| Q-V3D-12-8 | Every stream starts as a 0.4 m trickle and reaches its full width 1.5 km downstream, lowland springs as well as mountain sources. Right? | Yes: one rule; a lowland source is a spring too Decided by Paul, 2026-12-02: accepted as recommended. |

## 13. Open items (interim readings taken)

- Order of passes uses `flow_accum` (strictly larger downstream), not a graph sort; it is in the world file and equal on every platform.
- The 0.3 m freeboard and the disc minimum of 3.5 put the water below both banks on a cross slope, so no surface hangs over lower ground; a deep cut on the high bank is accepted.
- A settlement's pad on a river cell is cut by the channel (carving runs after pads): the river runs through the town. A ribbon crosses a pad on its drawn ground.
- At `--ground-detail 2` (s = 2000) channels start at 4 m, at 8 (s = 8000) at 16 m: the threshold follows what the mesh can carve.

## Revision notes

- r1 (2026-12-02): first draft for Paul.
- r2 (2026-12-02): Paul's ruling on r1. Continuous width from `flow_accum` with a 0.4 m start and a 1.5 km taper (3.3); ribbons for streams narrower than 2 s, channels from there with an entry piece that deepens from 0 (3.5, 3.6, 3.8); ribbon bed, wet band and set-backs (4); ribbon look and speed on slopes (5.2, 5.3); P-stream, places `stream` and `join`; U158 to U161, T121, T122, screenshots, HW8, HW9; W81 to W84; questions 1 to 6 decided, 7 and 8 added.


Note for the engineer (lead, 2026-12-02): V3D-11 feedback round 3 took the unit test numbers U146 to U151 and the terrain check T114 after this spec was written. Number this stage's tests and checks from the next free numbers and keep their order; the spec's numbers are then names only.

## r3: headset feedback 1

Paul's first headset session with this water (Quest 3 through SteamVR, eye 2368 × 2536) found five faults: the sea's texture jumping, at worst at about 45 degrees to the shore; mountain streams vanishing into the ground at straight hard edges; water hugging the floor of a hollow and running uphill out of it; a hard edge where a river meets the sea; and (part 2's W84) a straight edge where a stream becomes a carved channel. These rules replace the text above where they differ. Constants are in `water.hpp`.

**A. Thickness from data (5.1, 5.2).** The cause was the opacity's t, read along the view ray from the depth texture: it changes with the view angle, differs between the eyes, is noisy at grazing angles and moves with Terrain3D's clipmap under the camera (the shallows' bed is drawn by geomorphing LODs). No water reads the depth texture any more (`hint_depth_texture` is gone; T115 checks its absence). t is the vertical thickness: inland vertices carry it (UV.x = the level less the drawn ground at the vertex, exact on the shared fine grid); the sea reads it from an RG8 texture over the map at the fine spacing (every second vertex past 4,096 a side; R = sqrt(depth / 16 m) of the drawn ground under 0 m, mipmapped). Absorption uses 1.6 t (a constant slant, about 50 degrees from the vertical, which keeps part 2's depth of colour); the shore fade and the normals' shore weight use t. The normal scroll is wrapped to one period of the periodic texture (`fract`), with gradients from world XZ, so its offsets stay small whatever `TIME` is; roughness grows with the change of the wave slope across a pixel (`fwidth`, at most 0.5) against sparkle. Float precision of the wave coordinates was checked and is not a cause (0.03 texel at 8 km). Godot's `TIME` still rolls over after 3,600 s, which moves the waves once an hour.

**B. Ribbons on the drawn ground (3.8 rules 2 to 4).** `ground_drawn` is Terrain3D's LOD 0 surface (T109, 0.0 cm); the faults were (1) rule 3's 1:2 cap, which cut a strip into a bank along a straight line, (2) strips crossing a fold of the ground between their vertices, and (3) Terrain3D's coarser clipmap rings, which lie above a valley floor. Now: the centre lies at max(level, ground) + lift and each side at max(ground_s, min(level_c, ground_s + 0.15)) + lift (no cap); every triangle is sampled at its barycentric quarters and its corners are lifted until it is at least 0.01 m over the drawn ground; and each vertex carries in CUSTOM1 how far it lies under the LOD 1 to 4 surfaces (bilinear on every 2^k-th vertex, plus 0.03 × 2^k), which the vertex shader adds for the LOD Terrain3D draws there (ring k to 96 × 2^k vertices, Chebyshev from the head, morphing to k + 1 from 52 × 2^k). T122's bound becomes [-0.02, 0.25] m at triangle centroids.

**C. Levels never rise; pools (3.5, 3.8).** Every ribbon and entry piece gets a level at each LOD 0 section, in world mm: L_i = max(g_i, L_i+1), the last section taking the successor's first (g: the drawn triangulation of the field carved by the channels). A run of sections with L > g whose deepest point is more than 0.15 m under L is a hollow; shallower dips are bridged (the strip floats at most 0.15 m). From the hollow's deepest vertex a priority flood (4-connected, lowest first, ties by index) finds its true spill: the level W of the region so far, stopping when the next vertex is lower than W or W reaches L. If the region stays within 40 m across, it is a pool at W: the vertices under W and the ring round them enter the level grid at W, flagged as still water (drawn with the lake look, thickness from data); ribbon sections inside it are dropped (rule 5, with the 4 m fade before and a new 2 m fade back in after). Past the 40 m cap the basin under the level reached before the cap is the pool (when more than 0.15 m deep); else, and when the flood meets other water, the sea or the map's edge, the hollow drains: the level is the least ground so far. Going downstream the level stays at the pool's (or drained) level D until the ground falls to D, never above L and never rising, carried from piece to piece; where the ground stands above it, the field is cut to the level less 0.05 m within hw + 1.5 s of the centre line, falling off over 2 m (`WaterModel::carve_mm`). A stream that flows into a channel is never drained below the channel's level where it joins. Seed 42 at 1024: 331 pools, 187 hollows past the cap.

**D. The river mouth (3.7, 5.1).** For each channel vertex, dm is its distance along the river to the mouth (O of the last river cell before the sea). Over dm 0 to 24 m the river's COLOR.a falls from 1 to 0 and the sea's weight (the sea texture's G) rises from 0 to 1; from 24 to 88 m up the river takes the sea's colours, absorption length, roughness and wind-driven normals (UV.y). The sea is drawn first (`render_priority` −1) with alpha a w / (1 − a + a w), so the two layers compose to one surface; under any other drawn inland water G is 0 and the sea is not drawn (no double layer where a carved bed lies below 0 m). Channel vertices over ground below 0 m are kept only inside the cross-fade.

**E. The join (3.8 rule 5).** The channel's surface fades in over an entry piece (COLOR.a × 2q, 0 at P_0), as the entry's ribbon fades out; the upstream ribbon is not dropped where its nearest channel piece is an entry before P_1, so the two strips meet at P_0 with no gap. The straight edge was the upstream strip's drop at the edge of the entry's level area, not the level grid's resolution.

**F. Cost.** At LOD 0 a section is kept only where a straight strip from the last kept one would miss it by more than 0.02 m in height (0.05 m across, 0.03 in alpha), so the strip's length follows curvature and slope; strips under 1 m wide have four vertices across (no centre). The depth texture copy is gone. Seed 42 at 1024: ribbon vertices 885,809 to about 374,000, all water triangles 1.85 M to about 1.04 M.

- r3 (2026-12-03): headset feedback 1 (A to F above).

## r4: headset feedback 2

Paul's second session (shots 1 to 15) found six faults. These rules replace the text above where they differ; constants are in `water.hpp`. Seed 42 at 1024.

**A. Thickness per pixel (finding 2: hard pool edges, sheets on hillsides, water over a mound, the seam between tiles).** The thickness t is now taken per pixel from the drawn ground: a ground atlas (`ground_atlas`) holds, for every 64 m tile that has a level vertex or a ribbon, the drawn heights at the fine spacing ((16 + 1)² values, RF texture, 64 tiles a row) with an index texture of slot + 1 per tile; the shader (`ground_px`) interpolates them on Terrain3D's triangles (diagonal (i, j) to (i + 1, j + 1)), so t = (Y − CUSTOM1 lift) − ground, signed. Inland vertices carry a signed thickness; the inland mesh has a one-vertex margin, and every vertex with an undrawn 8-neighbour lies at min(level, ground) (`inland_edge_level`), so no mesh edge stands above its ground and the water ends where the ground reaches its surface. A ribbon's section: L = max(level, ground_c) + `ribbon_depth_m(w)` (0.06 + 0.03 w, at most 0.25 m); a vertex at offset o lies at ground_o + min(L − ground_o, (L − ground_c) taper_o) with taper 1 at the centre, 0.5 at ±hw (1 on a four-vertex strip) and −0.3 at the soft edge, so a strip fills a hollow and thins out up a bank instead of hanging over it; its alpha also falls with smoothstep(0, 0.04, t). The per-triangle raise of r3 B is gone (it lifted the shared sections of two pieces differently: the seam). CUSTOM1's lift is measured from max(Y, ground). A tributary (a ribbon piece that is not its cell's main piece) ends at P_2 at its own width, fading over its last 3 m (it ran on beside the main strip to P_4 as a second sheet).

**B. Flow along the stream (finding 1).** The chevrons were per-vertex flow directions times a large time: neighbouring vertices with different directions shear the pattern without bound. Rivers and ribbons now use a flow map with two phases half a period apart (period 1.5 s, cross-faded), so the offsets stay within one period. A ribbon's coordinates are (offset across, s along the slope) in metres, CUSTOM0.xy, with s = `piece_s0` + the 3D length along P_0 to P_4 (`piece_seg`), unbroken from piece to piece downstream; channels use world XZ along their tangent. The same scale along and across, no stretching in bends.

**C. Carving (finding 3).** Banks are cut at most `CUT_MAX_MM` 2 m above the level (`cut_allowance_mm`), the allowance falling 1:1 past the bank's top, so a carved face is at most 1:1 steeper than the ground it was cut from. A river's bed (r ≤ hc) is still cut to its full profile (a deeper cut is a short steep run at the bed's edge, not a long stretched wall); a ribbon's cut stops at 2 m and a section whose ground stays more than 0.10 m above its level is not drawn (`dry_sections`, 862). The pool cap is 96 m across (40 m before): 344 pools (338), 92 hollows past the cap (180). Steepest carved slope 4.74 (9.50 before), on ground already that steep.

**D. The spring (finding 4).** A source ribbon's width and alpha grow from 0 over its first `SPRING_M` 3 m. Three to five stones of 0.3 to 1 m (`spring_stones`, keyed by the seed and the cell through `mix64`) lie round the uphill side of each source, a fifth of their size bedded, drawn with the placeholder boulder meshes (one MultiMesh per 1,024 m tile, within 800 m); the wet band is at most 191 + 64 d / 2.5 m within `SPRING_WET_MM` 2.5 m of the source (a small wet patch).

**E. The river over its bank (finding 5).** The flat sheet was the ribbon and inland edge rules of A (sides hung at the level over a falling bank; mesh edges above the ground); no separate rule.

**F. The sea (finding 6).** The sea was an 800 km two-triangle plane: its attributes interpolated across the whole screen lost precision, so the waves stuck and jumped while the land moved smoothly (measured: 90 frames under Xvfb with a small head sway at the beach, sea d2 11.17 against land 19.57 but with the sea's series sticking and jumping). The sea is now a fixed grid (`sea_grid`): 128 m cells (or side/128) over the map and 2 km beyond, growing 1.5 times a step out to 400 km; 76,832 triangles, the PlaneMesh kept only for `--look-v3d11 water`. After: the sea's frame-to-frame change follows the sway like the land's (d1 mean 3.33, max 4.50, was 6.53 and 17.25; d2 4.81, was 11.17).

**Cost.** Water vertices 668,744 to 660,570 (ribbons 373,599 to 364,122), triangles 1,038,281 to 1,024,776 plus the sea grid's 76,832 (1.12 M, +8 %); water nodes 725 to 735 plus the spring stone nodes; atlas 6,351 tiles (7.3 MB of RF).

**Checks changed.** T115 (the sea is an ArrayMesh with the water shader; spring nodes are skipped), T122 (section centres, not triangle centroids, measured from max(level, ground), band [−0.10, 0.27] m: the sides may lie under a bank by design), T123 (the ribbon's Y at the entry includes its depth). Unit tests U156 and U167 rewritten for C and A, U159, U166 and U175 adjusted, U179 to U184 new.

- r4 (2026-12-03): headset feedback 2 (A to F above).

## r5: headset feedback 3

Paul's third session (shots 1 to 11, relief 0.4) found nine faults. These rules replace the text above where they differ; constants are in `water.hpp`. Seed 42 at 1024, relief 0.4.

**A. Streams on slopes (finding 1).** Cause: a ribbon about 4.7 m wide on a diagonal path down a V gully; its level sections meet Terrain3D's 4 m triangles in a run of diamonds, and the depth test hides the water wherever the ground stands above it (the pinched necks and zigzags). Every section of a ribbon of band 1 or more is now marked cut where its ground is at most `CUT_MAX_MM` above its level, so its bed is carved under the strip (`carve_mm`: the cut reaches width/2 + one spacing and falls over `CUT_SIDE_RUN` times the allowance beyond). A section's cross profile is level (taper 1 at ±hw, −0.3 at the soft edge).

**B. Joins and outlets (finding 2).** The ribbon no longer fades over 4 m ahead of other water nor refades after a pool. Each section takes its cover from the water beneath (`water_cover`: the level and a visibility, 0 at a pool's fade vertices): cover = vis · clamp(under / `RIBBON_XFADE_M` 0.30 m). Its alpha and depth fall by (1 − cover) and its level blends to the water's; a section with cover at least 0.999 is dropped; the dry rule applies only to uncovered sections.

**C. Pools (findings 3 and 4).** Cause of the dome and the water up the rock (shots 10, 11): two pools at different levels (235.8 and 215.9 m) shared ring vertices; a vertex took the higher level and the edge rule lowered the spill vertex to the ground, so triangles sloped. Now a pool's member wins over another pool's ring, two rings take the higher, a ring vertex whose ground is under the level (an outlet) gets no level, and a member at the pool's edge is a fade vertex (level flag bit 1, alpha 0). A pool vertex is never lowered to the ground, and no triangle mixes a pool's level with another (`inland_tile`, `level_query`): every pool triangle is flat. A hollow shallower than `POOL_KEEP_MM` 0.4 m is no pool (its ribbon is cut through it). Angular edges (shot 2): the shore of a level surface on the 4 m ground triangles is a chain of straight 4 m segments; not changed (see Open).

**D. Spring stones (finding 5).** Three or four stones of 0.2 to 0.5 m, drawn with the boulder rock model (the model slots' LOD 1 with its own material copy) scaled by its box to the size; the grey placeholder only without models.

**E. The trickle (finding 6).** A narrow ribbon (fewer than five vertices across) at LOD 0 seeks the low ground within ±`RIBBON_SEEK_M` 1.5 m (13 samples, a cost of 0.05 per metre off the line, smoothed three times, zero within 2 m of a piece's ends) plus a wobble of up to 0.30 m (`trickle_wobble_m`); its width is 0.70 of the ribbon's and varies by ±25 % along s (`trickle_width_factor`); its alpha is 0.70 times.

**F. Swimming (finding 7).** `swim_support(ground, level, eye)` = max(ground, level − `WADE_DEPTH_M`, level + `SWIM_EYE_M` − eye) with `SWIM_EYE_M` 0.25 m: the eye stays 0.25 m above the water where it is deeper than standing depth.

**G. The sea in the middle distance (finding 8).** Each wave layer fades by the pixel's footprint: weight 1 − smoothstep(scale/120, scale/30, footprint), footprint sqrt(|dX/dx| |dX/dy|); the lost detail moves the roughness toward 0.16.

**H. Relief (finding 9).** `vr_view.sh` appends `--relief 0.4` when no `--relief` is given; an explicit one wins (check T126).

**Checks.** T122 measured from the level kept over the ground at the line; T127 every pool triangle is flat; T128 no gap over 1 m next to water along a ribbon (sampled every 0.5 m); T129 the drawn centre of a band ≥ 1 ribbon never rises more than 0.03 m along a piece and into its successor. Unit tests U167, U168 and U184 adjusted, U185 to U187 new.

**Open.** On the check world (seed 49 at 512) T128 finds 4 and 7 gaps over 1 m next to other water in its two runs (longest 4.5 m, at X 766.7 Z −1083.7) and T129 7 rises of the drawn centre of more than 3 cm (largest 0.149 m, at X −394.1 Z −1286.1; 26 and 0.634 m before the joins were excluded and the trickle kept to its line over water); both checks hold these as bounds until they are found. Angular pool shores follow the 4 m ground triangles (C); a finer ground mesh near still water would be the remedy, a Terrain3D question. The trickle's line and width are drawn only: its carved bed and wet band still follow the piece's centre; over other water it keeps to its line. A trickle's vertices cost: ribbon vertices 364,122 to 488,305 (+34 %), water triangles 1.02 M to 1.21 M (+18 %), pools 344 to 158 (seed 42 at 1024, relief 0.4); the frame cost was not measured on the real display. 

- r5 (2026-12-04): headset feedback 3 (A to H of r5).

## r6: rapids and rocks (approved by Paul, 2026-12-04)

Paul's fourth session (2026-12-04, evening; shots 1 to 10) and three rounds of fixes showed the limit of the design for steep streams: a clear, level sheet laid against 4 m ground triangles shows every joint, and clear water shows every fault in it. Paul: water coming down a mountain "should be like a rapids"; and the ground needs roughness where water meets it. This section changes how steep water is drawn and adds stones along water. It replaces r5 A for steep sections and adds to 3.8, 4.3, 5.2 and 5.3. The four plain bugs of that session (vertical water edge, rise in mid-river, seam line, dry gaps) are fixed separately (r7) and are not excused by this section.

### r6.1 White share (normative)

Every ribbon section and every channel node has a drawn gradient g = fall of the drawn water line per metre of path to the next section (relief applied; 0 when it does not fall). Its **white share** is

```
q = smoothstep(0.05, 0.22, g)        ribbons   (0 below 1 in 20, 1 above about 1 in 4.5)
q = 0.5 * smoothstep(0.03, 0.12, g)  channels  (riffles only: a wide river never turns wholly white)
```

smoothed along the path with weights 1, 2, 1 twice, so white water starts and ends over a few metres. Downstream of a section with q ≥ 0.5, q decays by 0.15 per metre instead of falling at once: foam runs out into the pool or slow reach below a rapid. q goes to the shader in CUSTOM0.

### r6.2 A steep section lies on the ground (normative; replaces r5 A where q ≥ 0.5)

Where q ≥ 0.5 a ribbon section is **draped**, not level: each of its vertices takes its own drawn ground + lift 0.06 m (3.8 rule 3 with the 1:2 limit), and no bed is carved under it. Between q 0.2 and 0.5 the section blends from r5 A's level, carved form to the draped one. A draped section has no waterline against the ground, so the 4 m triangles cannot cut it into diamonds or pinch it. Level, clear water is kept for pools, lakes, the sea and reaches with q < 0.2.

### r6.3 The look of white water (normative)

A foam texture, 256 × 256 R8, generated at load beside the normal texture (integer hash noise, stretched 1 : 4 along the flow, thresholded into streaks), sampled twice along the flow at 1.2 m and 3.1 m scales, scrolling at the section's speed and 0.6 of it. With f its value in 0 to 1:

- foam = smoothstep(1 − q, 1 − 0.6 q, f): no foam at q 0, nearly all foam at q 1;
- colour = mix(water colour of 5.2, 0xE6ECE8, foam); ALPHA = max(ALPHA of 5.2, 0.92 foam) · COLOR.a; ROUGHNESS = mix(as 5.3, 0.65, foam); normal strength 0.35 rising to 0.6 with q;
- the soft edge of 3.8 rule 2 widens from 150 mm to 150 + 350 q mm, and COLOR.a there is multiplied by a second foam sample, so the edge of white water is ragged, not a straight line.

White water does not show the bed. No screen texture, no particles, no vertex motion: the rules of 5.1 and 6.1 stand, and both eyes see the same surface.

### r6.4 Stones along water (normative; viewer placement, keyed and repeatable)

Stones use the boulder models (as the spring stones of r5 D), as MultiMesh instances per 512 m tile, keyed by the world seed, the piece and an index, so two runs agree.

| Where | Count | Size | Position |
| --- | --- | --- | --- |
| banks of a ribbon or channel on rock, scree or alpine ground | (0.10 + 0.60 q) per metre of path, each bank | 0.3 to 1.2 m | on the water's edge ± 0.5 m, sunk by a third |
| banks on other ground (soil, grass, forest) | (0.02 + 0.40 q) per metre, each bank | 0.2 to 0.8 m | as above |
| in the stream, where q ≥ 0.3 and the width ≥ 1 m | 0.12 q per metre | 0.3 to 0.25 × width | within the middle half, sunk by half; foam = 1 for one stone length downstream |
| shore of a pool | one at every corner of the shore line (the 4 m ground vertices where it turns by more than 20°), and one more each 3 m on rock, scree or alpine ground | 0.5 to 1.8 m | on the shore, sunk by a third |
| springs | 6 to 9 instead of 3 to 4, two of them in the line of the trickle | 0.2 to 0.6 m | as r5 D |

Stones at the corners are the point: they cover the angular joints the coarse ground makes. Plants give way to them by the footprint rule of V3D-11 feedback 3. Shown within 150 m at `vr`, 300 m at `flat`. Cap: 60,000 stones in a world of 1024; when over, the count columns are scaled down together and the status line says so.

### r6.5 Cost

The frame budget of 6.3 is unchanged. Measured in the headset on 2026-12-04: own median 3.8 ms, p99 6.1 ms of 11.1 ms. The engineer reports stone count, vertices and the bench paths P-river and P-stream before and after.

### r6.6 Tests

Unit: q for both forms at the four bounds; decay below a rapid; foam(q, f) monotone in both; stone placement repeatable, inside its offsets, counts within the table for a fixed piece. Terrain check: no ribbon section with q ≥ 0.5 is level or carved; no stone's lowest point is above its ground; stone count under the cap; every pool shore corner over 20° has a stone within 1 m.

### r6.7 Questions for Paul (all three decided 2026-12-04: the recommendation taken)

- **Q-V3D-12-9 Spray.** Paul asked for foam and spray. Spray means particles or mist cards, which cost in VR and need care to look the same in both eyes. Recommended: foam and stones first; judge in the headset; add mist at the steepest drops in a later round if it is still missed.
- **Q-V3D-12-10 Riffles on wide rivers.** Channels get at most half white (r6.1). Recommended: yes, light riffles; a wholly white wide river would read as a flood.
- **Q-V3D-12-11 Stone density.** The counts of r6.4 are a first guess. Recommended: build them, then set by eye in the headset.

## r7: headset feedback 4, four bugs (built, commit 146faea4)

Paul's fourth session found four plain faults beside the design change of r6. As built:

- **Edge wall (shots 2, 3).** A water surface never ends with a visible side face. A ribbon's edge reaches one step past the bank and lies under the ground, or thins to alpha 0 where there is no bank; pool and lake edges stay at the water level and fade out where the ground is lower.
- **Rise in mid-river (shot 5).** The ribbon surface (`rl_surf`, per section) is level across, never rises downstream and is never under the ground. T129 allows no rise above 1 cm; channel levels none above 10 mm.
- **Seam line (shot 4).** A piece ends on its successor's first section, so joined pieces share their meeting vertices.
- **Dry gaps (shots 1, 6 to 9).** No dry rule where a surface exists; a ribbon fades only where other water covers it; pool and lake water is at least 0.30 opaque. T128 allows no gap anywhere along a stream.

Open: a faint line at the pose of shot 3 (unconfirmed, possibly grass); the brown stained colour at the pose of shot 5.

- r6 (2026-12-04): rapids and rocks, approved by Paul with Q-V3D-12-9 to 11 decided as recommended.
- r7 (2026-12-04): headset feedback 4, four bugs.
- r8 (2026-12-04): r6 as built.
- r19 (2026-12-10): pools on the drawn ground, canyon ends that narrow to their stream (V3D-13 water round, Paul's 2048 headset run); T174, U290 to U293.
- r20 (2026-12-11): streams on the drawn valley's low line (V3D-13 stream round, Paul's gully shots on the 2048 world); the deepest pool reported as drawn; T176, U294 to U296.
- r21 (2026-12-12): wide streams in a carved bed whatever their q (r18 B, decided by Paul: carve a bed), the white sheet on the sunk surface and clipped at the soft edge, beds that run out at a join, the level side capped over a low bank; the water model's field cache (load time); T178, U302 to U304.

## r8: r6 as built

Built on `v3d/12-water` (2026-12-04). r6 stands as written but for these deviations:

- **q's channel.** q reaches the shader in COLOR.r, not CUSTOM0: CUSTOM0's four slots are taken, and packing q into one of them would mix between kinds in a triangle that joins two kinds. COLOR.g marks a ribbon's soft edge (1), its ±hw vertices (0.5) and its centre (0).
- **q's gradient** is the fall of the never-rising level (relief applied) over at least 2 m of path. The decay is carried across pieces through the net's order. Channels get no decay, and their foam is aligned to the flow only by swapping axes.
- **Draping.** A draped section's centre lies exactly on the never-rising surface (`rl_surf`), so T129 holds unchanged. The cut of r3 C, where the ground rises above the never-rising level along the path, is kept under draped sections. Without it the line would rise. On the check world 43 and 71 of the white sections keep that cut; on seed 42 at 1024 it is 326 of 30,727. No bed of r5 A is carved where q ≥ 0.5. A draped side takes the highest ground of three points 0.5 m apart along the path, and lies high enough that the line from the centre clears the ground half way. Each side's half width varies along the path by up to ±25 % of the drape weight (`drape_width_factor`), so white water has no straight edge.
- **Look.** The foam's band is smoothstep(1 − q, 1 − q + max(0.4 q, 0.15), f), not (1 − q, 1 − 0.6 q): at a low q the 0.4 q band gave hard white flecks. Foam ends raggedly between half way to hw and the middle of the soft edge. The troughs of the foam are grey-green (0.70, 0.76, 0.75), not one flat white.
- **Stones.**
  - Size and height: in-stream stones are at most 2 m. A stone is drawn 0.9 d high: at 0.5 d they read as flat specks.
  - Sinking: bank stones sink by a fifth of their height, stream and pool stones by a third.
  - Base: the base plane follows the ground's slope up to 0.4 (`stone_rest`).
  - Drawing: per 512 m tile, one MultiMesh per shape, with the model shader's own distance fade (150 m at `vr`, 300 m at `flat`).
  - Cap: spring stones count inside it.
  - Foam: channel stones get no foam behind them.
  - Plants: only the near tier of plants gives way. The far tier is placed before the stones exist.

**Measured** (seed 42, 1024, relief 0.4):
- Sections and pieces: 30,727 of 157,334 stream sections are white (q ≥ 0.5); 39 channel pieces have riffles (q ≥ 0.1, the most 0.34).
- Stones: 31,414 of the 60,000 cap (27,743 bank, 1,578 stream, 430 pool, 1,663 spring) in 852 nodes.
- Water vertices: 818,710 before, 842,668 after. Ribbon vertices: 527,524 before, 551,482 after.
- Triangles: 1,267,951 before, 1,306,369 after.

**Checks.** T130 to T133 as r6.6 asks; T131 measures each stone's base plane against the drawn ground. Unit tests U188 to U193.

**Open.**
- Clear pools and slow reaches still meet the ground along the 4 m triangles (the angular shores open since r5): stones cover the sharper corners, not the straight runs between them.
- The stone models are brown against grey rock.
- The near part of the white water is opaque enough to hide a sunk in-stream stone's base.
- The stone density is still a first guess (Q-V3D-12-11), to set in the headset.

## r9: headset feedback 5

Built on `v3d/12-water` (2026-12-05), seed 42 at 1024, relief 0.4. Pictures: `~/.cache/the-unmapped/out/v3d-12/fb5/` (`b0-*` before, `r5-*` after, `v-s06*` the last fix); tour `out/vr/tours/water-fb5.txt`.

**What changed.**
- **White sheet (items 1, 2).** At LOD 0 a white strip 1 m or wider is no longer a draped ribbon. Its sections (`WhiteSec`) are drawn as a sheet on a 1 m subdivision of the ground's own triangles, with the ground's diagonal (`white_sheet_tile`). The sheet lies `SHEET_LIFT_M` 0.06 m above the drawn ground inside the water and falls linearly from 0.4 m inside the half width to 0 at h + 0.35 e. Past that it goes down to `SHEET_DIVE_M` 0.12 m under the ground, so its edges go into the ground. Each vertex takes the nearest segment whose two cross lines bracket it (found by bisection). A vertex that no segment brackets gives no cell: such vertices drew rings in look round 2 and streaked fans in round 4. The strip fades out as the sheet fades in (`sheet_weight`, drape 0.6 to 0.9). The sheet never collapses; it fades from 280 to 300 m. `drape_side_y` is now the vertex's own ground plus the lift, without fill.
- **Foam (items 2, 4).** The foam is a coarse band times a soft fine layer (no threshold in the texture). It is densest and opaque along both edges (COLOR.g) and round stones in the stream (COLOR.b, `SHEET_STONE_RIM_M` 0.7 m).
- **Stones (item 5).**
  - Height: 0.55 of the width.
  - Sizes, u²-skewed: bank 0.5 to 2 + q m on rock, 0.3 to 1.3 m elsewhere; stream 0.4 to 0.8 of the half width (at most 3 m); pool 0.8 to 2.8 m.
  - Sinking: bank stones sink a third of their height, stream and pool stones 0.4 of it.
  - In-stream rate: 0.45 q.
  - A new `scatter` kind on rock, scree and alpine ground, thinning over `SCATTER_M` 30 m (density falls with the cube root), 5 % of them 1.6 to 2.6 m; also 10 to 15 round a rocky spring.
  - Tint: each stone takes the hue of the ground under it, with its brightness moved by at most 25 % (per-instance colour).
- **Lowland stream (item 6).**
  - `WaterFilter::bank_band`: on non-rock ground beside a ribbon 6 m wide or less with q < 0.15, reeds and tall grass reach a floor density. The floor is full to 1.5 m past the edge and falls by smoothstep to the ground's own cover at 13 m.
  - Clearance from a strip: cover keeps 0.9 m past its half width, reeds 0.4 m (reeds no longer stand in the outer half of a stream).

**Measured.**
- Stones: 51,549 of the 60,000 cap, before 31,414 (bank 36,833, stream 5,958, pool 430, spring 1,663, scatter 6,665).
- White sheet: 97,761 vertices and 145,574 triangles, from 19,917 sections.
- Water: 863,375 vertices (842,668 before) and 1,334,005 triangles (1,306,369 before), measured before the last fix, which removed about 7,400 sheet vertices. Ribbon vertices: 467,048 (551,482 before).
- Bench (`perf_bench.sh --water --virtual --quality vr --size 1024`, GPU median and p95, mono then stereo):

  | Path | Before | After |
  | --- | --- | --- |
  | P-river mono | 9.3 / 10.1 ms | 9.4 / 10.2 ms |
  | P-river stereo | 11.6 / 12.4 ms | 11.9 / 12.5 ms |
  | P-stream mono | 7.9 / 8.3 ms | 8.9 / 9.3 ms |
  | P-stream stereo | 10.1 / 10.6 ms | 10.2 / 10.7 ms |

**Checks.**
- T130: no sheet vertex above its ground by more than the lift, and every edge vertex under the ground.
- T134 (new): no undraped section has a vertex more than 5 cm above its centre.
- T115 counts the sheet's nodes.
- T123 accepts a white entry whose last section is the sheet's (weight 0).
- Unit tests U193 (with a stream 2 m wide) and U194 (the sheet's profile, sampling and sizes).

**Open.**
- Item 3: the pool at shot 6 is flat (T127, T134). The peak was the draped ribbon climbing beside it, which the sheet replaced. Where a rapid runs into that pool, the sheet's end is a straight cut.
- The sheet's edge is notched by the 1 m cells where no segment brackets a vertex (inside bends, at the ends of white runs).
- Item 4: up close the foam still reads as streaks stretched along the flow, not as layered patches.
- Item 7: the faint straight line across the river was not traced; it is probably where a strip meets another surface at a cross line.
- On flat ground the water of the shot-8 stream is pale and shallow-looking from above.

## r10: headset feedback 6

Built on `v3d/12-water` (2026-12-05), seed 42 at 1024, relief 0.4. Paul: "the water should be more or less horizontal, not have edges (except where it is tumbling down the mountain)". Pictures: `~/.cache/the-unmapped/out/v3d-12/fb6/` (`b0-*` before, `r5-*` after; `fin2-*` the further places); tour `out/vr/tours/water-fb6.txt`.

**What changed.**
- **No visible mesh edge (item 1).**
  - The white sheet reaches under a pool or lake: a section fully covered by other water keeps its centre and q for the sheet, and the whiteness carries upstream into the clear water for a few metres (`rl_white_up`, decay `SHEET_UP_DECAY_PER_M` 0.12 per m; sheet weight from smoothstep(`SHEET_UNDER_Q0` 0.05, `SHEET_UNDER_Q1` 0.5)). The sheet's end caps are sampled in the end section's frame and are no longer cut out of the cells. Sheet nodes draw first (`sorting_offset` -10000), so a pool lies over them.
  - A ribbon strip ends on its first fully covered section, drawn at alpha 0, never on a cut edge at the last partly covered one.
  - The soft edge vertices of a draped section (alpha 0) always lie `RIBBON_EDGE_UNDER_M` under the ground.
  - Every edge vertex of a channel or lake has alpha 0 (`inland_edge_alpha`); a pool's outlet ring is marked in COLOR.b and the shader thins it there.
- **Slow streams sink into their bed (items 2 and 3).** A ribbon section of band 1 or more (1 m wide or more) with q under 0.5, not in a pool's hollow and not where the ground stands more than half `CUT_MAX_MM` over the level, sinks by sigma = 1 - drape_weight(q): its surface lies `SINK_FREEBOARD_M` 0.15 m under the lower of its level and its banks (the lowest ground at the half width plus `SINK_BANK_MM` 1.5 m). The lowering is kept apart from the level (`rl_sink_mm`, so the level still never rises downstream, T122). The bed is carved `sink_depth_m(w)` = clamp(0.3 + 0.075 (w - 1 m), 0.3, 0.6) m under the surface out to max(hw, 0.6 s) and rises at 1:2 to sloped banks (`WaterModel::sunk_bed`). A stream into other water (an entry, channel, lake or the sea) rises out of its bed over its last `SINK_END_M` 8 m. The bed is painted silt within the floor and wet to its wet half width plus 1 m; opacity follows the real depth (the shader blends the ribbon's alpha to the inland one by sigma, carried in the kind's fraction).

**Measured.**
- Visible boundary edges (T135) on seed 42 at 1024: 12,358 before (channel 1,532, pool/lake 214, ribbon 4,722, sheet 5,890), 1,037 after of 256,021 (pool/lake 182, ribbon 644, sheet 211); none within 40 m of Paul's four poses but two sheet-end fades at shot 3.
- Water: 938,320 vertices (855,995 before), 1,455,195 triangles (1,319,495 before); ribbon vertices 533,016 (467,048).
- Bench (`perf_bench.sh --water --virtual --quality vr --size 1024`, GPU median and p95):

  | Path | Before | After |
  | --- | --- | --- |
  | P-river mono | 9.5 / 10.3 ms | 9.5 / 10.4 ms |
  | P-river stereo | 11.5 / 12.5 ms | 11.5 / 12.4 ms |
  | P-stream mono | 8.8 / 9.2 ms | 8.9 / 9.3 ms |
  | P-stream stereo | 10.2 / 10.7 ms | 10.1 / 10.5 ms |

**Checks.**
- T135 (new, `water_edges.hpp`): every boundary edge of the LOD 0 water (inland, ribbon and sheet meshes together) lies under the ground, has alpha 0, or meets another surface within 3 cm, at three samples. The aim is 0; the bound as built is at most 1 in 200 boundary edges. The residue: pool outlets and sheet ends whose fade spans a bank rising within one 4 m cell, and soft ribbon edges whose two ends lie under a convex bank with the middle above it.
- T122: the centre check skips a strip's alpha-0 end section over other water and allows a sunk section its sink depth.
- U168 skips that end section; `inland_edge_alpha` is 0 on every edge vertex.
- Unit tests U195 (the edge report) and U196 (`sink_depth_m`).

**Open.**
- The T135 residue above.
- At shot 3 the wide clear stream on flat sand is sunk and fainter, but its bed paint and the shallow wash still spread wider than the water reads.
- T134 still fails on seed 42 at 1024 in one section (X -1848, Z -2776, 0.26 m), as before this round; the check world passes.

## r11: headset feedback 7

Seed 42 at 1024, relief 0.4; pictures and scripts in `~/.cache/the-unmapped/out/v3d-12/fb7/` (`b0-*` before, `r5-*` after), tour `out/vr/tours/water-fb7.txt` (9 places).

1. **Stretched ground on cut banks (shot 1).** The streaks were a wall of 60 to 70 degrees left by r10's sunk bed: its 1:run banks were unbounded, climbed the hillside and stopped at the piece index's reach (8.5 m cut at X 606, Z -1586). Fixed by the cut's shape, not by projection: the sunk bed keeps its wet profile and above the wet edge removes at most `CUT_MAX_MM`, the allowance falling 1:1 (as r4's cuts). The ground now follows the hillside there.
2. **The V of a gully through white water (shots 2, 7).** `sheet_fill` takes the lowest ground across a section (`gmin`) and the lower bank top; the fill is `d = min(lower bank - gmin, 0.3 x width, 1 m)` (none under 5 cm). `sheet_vertex` raises the sheet to `min(ground, gmin) + d + lift` over the middle (falling to the plain offset past the edge), never above that where a bank stands higher, so edges dive into the banks; where the ground falls below the section's floor the level follows it. Stream stones under the fill are raised with it (`WaterStone::fill`). T130 allows the lift plus the vertex's fill; T131 subtracts a stone's fill.
3. **Reeds and tall grass between model and billboard (shots 3 to 5).** Each 32 m cell switched as a whole at about 8 m measured to the cell's centre, and the far LOD of kinds 6, 7, 10 and 11 was a different, sparser mesh. Now those kinds keep their LOD 0 mesh in both nodes, the nodes' ranges overlap by `COVER_LOD_SOFT` (0.2) plus half the cell's diagonal, and each plant dithers between them by its own distance (`lod_in`, `lod_out`, `lod_soft` of `lod_fade_glsl`), so a plant does not flip with a small head movement.
4. **Humped lowland river; muddy water (shot 6).** The never-rising surface lifted a sunk reach back to the plain level of the unsunk reach below it (an undrawn shallow hollow, piece 2961 under 2941). A sunk surface now runs on downstream and lowers each later section to it, its bed carved (`cut` 3, `sink_carried`), until white water, a drawn pool's hollow, a non-ribbon piece or a lower own surface ends it; the last section into a channel keeps its level (T123). Slow sunk water away from white water takes the stained colour and alpha at least 0.55.
5. **Hitches.** On Xvfb (indicative only; every frame interval is over 22 ms there, so only the GPU tail says anything) P-river and P-stream at a4727862, 2ee73c44 and r11 show no difference: GPU p99 12.8 to 13.3 ms (river) and 10.8 to 11.3 ms (stream), no frame over median + 3 ms in any quiet run. The one run of 2ee73c44 made while a build ran beside it had 73 to 125 such spikes and GPU max 22.7 ms, so load from other processes reproduces the headset's pattern; nothing r10 added per frame was found. `perf diag` lines now print the GPU p99, max and both counts.

**Open.** At junctions in some gullies (seed 42, X -3782, Z -1354) the white sheet's sections overlap as light tiers with hard edges. The muddy water reads as wet mud with little reflection. T134 fails as before in its one section.

## r12: headset feedback 8

Seed 42 at 1024, relief 0.4. Paul: "everything looks great except for those two images" (white water on steep, rugged gullies; he suggested deepening the rapids). Pictures and scripts in `~/.cache/the-unmapped/out/v3d-12/fb8/` (`b0-*` before, `r4-*` after, `cmp-*` side by side); tour `out/vr/tours/water-fb8.txt` (9 places).

**Cause.** r11's fill was worked out per vertex from its own cross line, level across it, and the sheet dived under any ground that stood above that level, so on a steep path with uneven ground across the width the bed showed through in bands and tongues ("fingers"), with a straight edge where the cross line was skewed. A short, flatter step between two rapids of one piece had q near 0, so the sheet faded out there and the clear strip, at its own level, showed the bed as a dark gap between two white stretches (shot 1). At a run's end, and past the width where the level stood over a low bank, the fill hung level (the ledge and the square corner), and cells were drawn only round vertices of weight above 0, so the outline at a run's end could stand in the open.

**What changed.**
- **Level per section** (`white_sheet_levels`, stored in `WhiteSec::lv`, `hgl`, `hgr`): r11's fill d over the low point gmin, raised to cover the highest ground of the middle half of the width by `SHEET_COVER_M` 0.12 m, but at most `SHEET_HANG_MAX_M` 0.45 m over the lower bank, and at most 0.6 of the width or 1.6 m over gmin. The depth is smoothed along the run (maximum over five sections, then 1-2-1 twice, never below the section's own), the ceiling the same way downwards; a level more than `SHEET_HUMP_M` 0.12 m over its neighbours' mean is lowered. A run ending where the next piece's run starts shares one level. Between cross lines the level is interpolated, so the surface slopes with the path.
- **Vertex** (`sheet_vertex`): the level where it is over the ground, under the ground at 1:2 where not, so the waterline follows the ground's contour; in the middle half of the width and 0.75 m beyond, never under the ground + the lift. From h - 0.4 m it comes down to the ground, over `SHEET_FALL_SLOPE` 1.5 times its hang where the level stands over the bank, and the same along the path past a run's end.
- **Bridging**: a clear stretch of at most `SHEET_BRIDGE_M` 24 m between two white sections of one piece is drawn by the sheet (weight the lower of the two, q 0.7 of the lower).
- **Outline**: a cell is also drawn beside any corner standing over its ground (three rings), so the sheet's edge always ends under the ground.

**Checks.** T136 (new): along every white run, centre points every 0.5 m with no sheet cell (holes) and middle-half points every 0.25 m with the ground over the surface (where that half width is 1 m or more), both bound 0; the steps (depth changing by more than 0.25 m in 0.5 m) are reported, not gated. T137 (new): sheet boundary edges visible in the open, bound 0. Seed 42: holes 0, bare points 3 of 259,159 (worst 5 mm), steps 31 of 56,882 (worst 0.37 m at X -1599.7, Z -3072.3, a lip where the ground knees between sections); T137 0 (T135's sheet count 191 before). U197: a synthetic rugged gully of two joined runs.

**Open.** The steps above. Two rapids with a darker clear stretch between them that is not bridged (X -1854, Z 3247). Close to a steep rock bank (the accepted rapid into the pool) the waterline is still stepped by the 1 m mesh.

## r13: headset feedback 9

Seed 42 at 1024, relief 0.4. Paul: a slow stream across open upland ground "humped up in the middle, the water should be flat horizontally". Pictures and scripts in `~/.cache/the-unmapped/out/v3d-12/fb9/` (`b0-*` before, `r4-*` after; `s1` to `s6` six further slow streams on forest floor, heath, moor and steppe), tour `out/vr/tours/water-fb9.txt` (10 places).

**Cause.** Not the ground kind: r10's sunk bed has no ground-kind limit, and Paul's stream (heath, 1.1 m wide) was sunk. The never-rising surface (`stream_surfaces`, a running maximum from the mouth up) carried a higher surface up from 150 m downstream, where a pool perched on a ridge of the fine ground stands 2.6 m over the stream's level; the whole reach above hung 2.1 to 2.6 m over its bed, its soft edges running down to the ground on both sides: a ridge of water, translucent, shadowed on one side (the dark wall) with the pale silt of its bed showing through on the other. The same lift, smaller, stood over many reaches (5,142 slow sections lifted more than 0.15 m over their own surface; trickles too, up to 0.65 m).

**What changed.**
- **Capped at the banks.** A slow section (q under 0.5, any width) is never lifted over its banks: where the surface carried from downstream stands over the lower side's highest ground within the soft edge's reach (as `ribbon_across` searches it), the section keeps its own surface and the run starts again from it (`rl_capped`). The drawn centre then rises from that section to the one below: a sill. T129 counts such rises apart, reported, not gated (104 on seed 42, largest 0.30 m).
- **Lowered to the banks.** A clear section (no sink, not draped) whose own surface stands over its banks (a tributary's end inside the main stream's sunk bed, a level above ground on a cross slope) is lowered to its lower bank, never under the water below it nor under its own ground + depth (2,326 sections).
- **Clear water off soft ground.** r11's muddy colour of sunk slow water now belongs only to ribbons over grassland, carr, marsh, fen or shore (`SurfaceKind::muddy_ribbon` 6, and the stained 5); on heath, moor, forest floor, steppe or rock sunk water keeps the clear river colours (`ribbon_surface_kind`, `Piece::ground`).
- **Paint at the waterline.** The sunk bed's bank paint stops where the carved ground stands more than `SINK_PAINT_OVER_MM` (0.1 m world) over the water's surface, and its wet band is graded by the bank's height over the surface (4.2), not drawn out to a fixed distance: the pale scalloped rim and the dark band beyond the water are gone.

**Checks.** T134 measures what Paul saw: in every undraped LOD 0 section 1 m or wider, no visible point (alpha over 0.05, over the ground, not under another stream's water) lies more than 0.05 m above the centre or more than the water's depth + 0.05 m below it; draped sections and trickles are reported. r9's measure (vertices above the centre, alpha ignored) passed the hump; its one failing section (X -1848, Z -2776) was an alpha-0 edge vertex beside the white sheet and no longer counts. Seed 42 at 1024: 2,808 sections off level before, 635 after (1 over 1 m, 6 of 0.5 to 1 m, 78 of 0.2 to 0.5 m, the rest under 0.2 m); trickles 1,025 to 148. The aim is 0; the bound as built is at most 1 in 20 such sections (seed 42 at 1024: 1.5 %; the check world: 294 of 6,549, 4.5 %), so T134 now passes on both.

**Open.** The 635: the climb up the perched pool's ridge below Paul's reach (X -3685, Z -2357, 1.0 m: the ground rises 2 m in 5 m across a level that cannot be cut deeper than `CUT_MAX_MM`), strips fading beside the white sheet (X -3779, Z -1358), and short soft edges on cross slopes. The sills: the water steps up over them (at most 0.30 m). A narrow pale strip of silt still shows along the near edge at Paul's pose.

**Frame trace** (recorded here for the tour's last place). Every `vr_view.sh` run writes `<root>/out/vr/<date>-<time>.trace` beside its log; `--no-trace` leaves it out.
`--replay <file.trace>` replays the recorded head poses in the flat or stereo-proxy viewer; `gdext-trace summary|dump <file>` reads a trace without Godot.
See `gdext/README.md`, the paragraph "The frame trace".

## r14: headset feedback 10 (as built; the open items of round 10b are closed or changed by r15)

Seed 42 at 1024, relief 0.4. Pictures and scripts in `~/.cache/the-unmapped/out/v3d-12/fb10/` (`b0-*` before, `f-*` and `fx-*` after); tour `out/vr/tours/water-fb10.txt`.

**1. Water never runs uphill.** r13's sills are gone: T129 has no sill class. After the never-rising surface, `hold_surfaces` walks each stream from its source and holds every section at or under the surface coming in (`surf_held`). Where the ground stands over a held section, a small canyon is cut (`rl_canyon_mm`, `piece_canyon`): a floor the strip's depth under the surface, at least `CANYON_FLOOR_MM` or 1.5 ground spacings beyond the half width, and walls of about 1:1 (steeper only past `CANYON_REACH_MM`). Each canyon reaches two sections past its run. A pool above the held stream is perched: it is lowered to the stream's level and its outlet recomputed (`pools_lowered`). A pool counts as not perched when it lies at or within 1 cm over the stream coming in, or over that stream's held surface within 8 m upstream. A run into a channel, lake or sea is not held, because it meets that water at its level (T123). Where the stream coming in already lies under that water, the rise is left and reported (`rises_into_higher`, `piece_into_higher`). This is a reported class of T129, not a bound.

**2. White meets clear.** Joints where white water (q at least `DRAPE_FULL_Q`) meets a pool or clear running water (`white_joints`) give foam on the pool or channel within `JOINT_FOAM_M` (6 m) with a noisy front, and seven keyed stones each (`joint_stones`). The strip's white is the larger of its own q and the white coming from upstream. A tributary past P_2 paints no bed, and a sunk floor is painted only up to `SINK_PAINT_OVER_MM` over the water.

**3. Mud blends.** Each ribbon section carries a mud weight (`rl_mud`): stained or muddy ground times the sink, faded out with the white. It is smoothed along the path by a forward and a backward exponential filter over `MUD_SMOOTH_M` (14 m), and passed to the shader in UV2.x (LOD flag + `MUD_UV_SPAN` times mud). The straight line in Paul's shot 4 was a jump in q at a piece joint (0 to 0.22) that switched the mud off. The tilt was the same edge seen at an angle. A sunk stream rises out of its bed over `SINK_END_M` before a drawn pool.

**Round 10b (as built).** Pictures and scripts in `~/.cache/the-unmapped/out/v3d-12/fb10b/` (`r3-*`, `r4-*` Paul's poses and the accepted places, `r4x-*` further places, `probe-*` probes).
- **Canyon floors are water to their walls.** The 920 off-level sections were not ground poking up: the canyon floor lies the strip's depth under the held surface out to the floor's width, wider than the strip, and the soft edge found no bank within its reach, so it thinned down to the floor half way (Y about 0.2 m under the centre with alpha above 0.05). A section with a canyon now searches for its bank at least to the floor's width plus twice the strip's depth plus 0.5 m, so the water fills the floor to the 1:1 wall.
- **A ceiling at the held surface.** Where the drawn ground at a section's centre stands over the held surface less the depth (a canyon floor between grid vertices, 3 cm), the strip is drawn at the held surface over a thinner layer (at least `RIBBON_TOP_MIN_M`, 1 cm), not higher (LOD 0 sections not over other water and not moved off the line).
- **Backwater.** A run into a channel, lake or sea is still not held at its end; where a rise was left there (into higher water, or a held reach inside the piece), the receiving level is carried back up the stream through main pieces until the stream's own held surface reaches it (`surf_backed`; check world 416 sections, seed 42 2,063). T129's class "into higher water" is now 0 on both worlds (rises over 0.01 m; 13 and 52 sections were affected). An attempt to skip r13's bank cap on such runs instead was taken back: it moved T122 samples.
- **Gravel fades under white.** A ribbon's gravel overlay fades out from q `DRAPE_FROM_Q` to `DRAPE_FULL_Q` (white covers its own bed). This did not remove shot 3's grey triangle (below).
- **Joint foam on strips.** The joints' foam (`joint_foam`) is applied per vertex to LOD 0 ribbon strips too, as on pools and channels.

**Open (round 10b).**
- The check world fails two items. T129: 1 rise of 0.010 m (piece 727, X -2105.3 Z 9.3, the first section of a piece). T122: 6 of 500 section centres out of [-0.10, 0.27] m (bound 1 %, 5): strips partly over other water whose blended level stands up to 1 m over the stream (pieces 244, 368, 388; alpha 0.53), sampled since the canyon reach changed which section is the middle one (piece 361 of the same kind was there before). T134 passes: 299 of 6,447 (bound 322; r13 294).
- Seed 42: T129 2 rises (pieces 929, 0.046 m, and 1466, 0.030 m), both at strip sections inside a drawn pool (alpha 0.1 and 0) where the pool was kept up to the held surface within 8 m upstream (`POOL_LOOK_M`) rather than lowered; T136 3 points 0.005 m (unchanged by this round). T134 957 of 43,635.
- Shot 3: the grey triangle stays. It is not a boulder (still there with `--no-boulders`) and not the gravel paint of the vertex at X -3808 Z -1504 (faded). The stepped white edge where the sunk reach of ribbon 2666 (surface 199.49) meets the rapid of 2686 (198.95) is a 0.54 m drop: the rapid's sheet comes out from under the reach's level along 4 m ground triangles.
- The accepted place "rapid into the pool" (`--at 551 413 --heading 127`): the white front at the pool is sharper than in `b0-a3`; not traced to one r14 change.

## r15: headset feedback 11

Seed 42 at 1024, relief 0.4. Paul's run 20261206-075440 on r14 (efbe2615). Pictures and scripts in `~/.cache/the-unmapped/out/v3d-12/fb11/` (`b0-*` before, `r1-*` to `r5-*` the rounds, `t*`/`e*` further places), tour `out/vr/tours/water-fb11.txt`.

**1. A stream joining a larger one comes down to it** (shot 1). Cause: a tributary's last piece runs from its last node beside the receiver to the join; its level is measured at its nodes on the uncarved ground, so where the receiver's bed or canyon had cut the ground away (seed 42: 2 m), the tributary's strip hung over the river's floor at its own level, widening toward the receiver's width at the join: a dome of water standing on the river. r14's hold kept it there. Now (`drop_tributaries`, after the surfaces and canyons): walking up from each join, every section whose surface stands more than its depth, its sink and `DROP_HANG_M` (0.1 m) over its drawn ground is lowered to D, the never-rising surface of the drawn ground from the receiver's surface up (D_i = max(g_i + depth_i, D_{i+1}), D at the join the receiver's surface); the walk stops at the first section that does not hang. Lowered sections leave their sunk bed and take the white share of their new fall (6.1), so the drop is a short rapid into the river. Seed 42: 9 tributaries, 49 sections. The strip keeps its own width (`w_in`) to P_2 as before. Plants are kept out of a held stream's canyon floor (its water reaches the walls, round 10b), so no grass stands in it.

**2. Stones never float** (shot 2). r11 raised every stream stone in white water by the sheet's fill of its V, so with the eye at the waterline the stones hung in the water over the bed. The raise is removed: every stone rests on the drawn ground, bedded by its sink; T131 no longer excuses the fill (seed 42: 0 of 53,716 stones above the ground; the check world 0 of 11,486).

**3. Foam without a repeat** (shot 3). Each foam layer (1.2 m and 3.1 m) is now two samples, the second at 1.37 times the scale, turned 14 degrees and shifted, blended by value noise over 3 to 4 periods with the contrast kept (divided by the weights' norm), on coordinates warped by noise of 2.3 periods (`foam_mixed` in the shader). The streaks still run with the flow.

**4. White water into a lake, the sea or a pool fades within a few metres** (shots 4 and 5). Cause: over the other water the white sheet ran on at full white (q 1, weight 1) on the bed under the surface, and on a bar at its own level over the water: a white slab with a hard outline. Now over other water the sheet carries the white arriving at the shore (the larger of its own q and the last q before the water) and fades it with the path run over the water (`JOINT_FADE_M`, 4 m) and the water's depth (0.3 to 1.2 m); the shader's foam noise gives the front. A sheet vertex the other water covers never stands above that water's surface (`WhiteSec::top`, 2 cm under it).

**5. Checks.**
- T122 (6 of 500 on the check world): strips under a higher water that is only partly drawn (a pool's outlet fading, cover about 0.5) were lifted toward that water's level by the cover, up to 1 m into the air. A strip now meets other water's level only downward; under a higher water it keeps its own surface, full depth, and its draped form is capped at that surface.
- T129: the rises came from a perched pool lowered in r14 while its outlet sections kept the old level, and from pools kept up to the stream within 8 m upstream. A last never-rising pass (`surfaces_settle`) lowers any such section to the surface above it; where the drawn ground stands over the lowered surface (a pool's rim) a canyon is cut to the stream's depth under it, as r14's hold does. A run into a channel, lake or sea is left (T123).

**6. Windows build.** `frame_trace.cpp` opens the trace with `_fsopen(path, "wb", _SH_DENYWR)` under MSVC (C4996 on `fopen`; `fopen_s` would lock out the trace's own reader) and `std::fopen` elsewhere; its test appends with `std::ofstream`. `world_fixture.hpp`'s `getenv` was already guarded by `_dupenv_s`.

**7. `gdext-vr-script-check` on Linux CI** (run 47265144868, branch `v3d/11-terrain` at 786ecd6b): `vr_view.sh` adds `--vr-shot-dir` after `--vr` since V3D-11 feedback 4, and the check there still expected `--vr --at-forest` adjoining (T108). This branch has the fix since r5 (54e58b59: the parts are checked apart); it reaches `v3d/11-terrain` with the merge.


**8. Round 2 (finishing).** T129's last rise (check world, piece 110, 0.011 m) was the draped form of a white section (q 0.4) standing at its ground plus the drape lift over the held surface at a perched pool's rim; `top` capped only the level strip. The held surface (at least 1 cm over the centre's ground) is now the draped centre's ceiling too. All four release entries pass; Paul's five poses are pixel-identical. Open on seed 42: T123's two entry nodes (4182, 5769; 0.088 m) come from `surfaces_settle` settling and cutting a canyon in a tributary's sections past P_2 (not drawn), down to the channel's entry node; the fix (stop at P_2, as `hold_surfaces` does) is not yet built. T136's 3 points of 0.001 m are curvature between sheet and ground triangles, not a snap; left.

## r16: headset feedback 12 (foam repeat at distance)

Paul's shot 20261207-062759-02 on ade3aefb (`--at 276 422 --heading 160 --above 1.1`, a steep white tributary seen along its length): the foam repeated in a pattern from 20 to 100 m. Pictures in `~/.cache/the-unmapped/out/v3d-12/fb12/` (`b0-*` before, `r1-*`, `r2-*` the rounds, `after-*`; `*x-*` with the far fade off, the headset's worst case).

**Cause.** The pattern that reads is the fine foam layer (1.2 m tile), which shades the white (`fine`, 0.6 to 1 of the foam and the grey-green to white of its colour). r15's warp (noise over 2.3 periods) and blend (over 3.1 periods) vary slowly against the tile, so neighbouring tiles showed nearly the same part of the texture: a lattice of alike dabs down the stream, resolved until the pixel footprint reaches a tenth of the period (`far`), which in the headset's eye resolution lies 25 to 50 m out and further than on the flat screen.

**Change** (`foam_mixed` and the foam block of the water shader in `gdext/src/terrain/water.cpp`):
1. Each of a layer's two samples is shifted by a hashed offset (`foam_offset`) picked per index of a value noise over 2 periods times 7; the second (rotated, 1.37 times the scale) takes the next index's offset, and the two are blended by the index's fraction, contrast kept as in r15. Neighbouring tiles never show the same part of the texture; where the index changes, the samples blend. Texture reads per pixel are unchanged (the old fixed shift is replaced).
2. A third, much larger scale: value noise over 9 m across and 23 m along the flow varies the fine layer's contrast (0.75 to 1.15) and the even share it fades to far away (0.38 to 0.62), so far white water is patchy, never a grid.

The near look, the coarse layer, the ragged edge, `far`, colours and every geometry are unchanged.

## r17: headset feedback 13 (the edge fringe on the canyon walls)

Paul, on r16: "I'm talking about the foam on the side of the river going up the canyon edges. That foam pattern on the rock is repeating." His shots 20261207-065742-01 (`--at 275 422 --heading 111 --above 1.4`, pitch -34) and 20261207-062759-02 (`--at 276 422 --heading 160 --above 1.1`, pitch -28). Pictures in `~/.cache/the-unmapped/out/v3d-12/fb13/` (`b0-*` before, `r1-*` to `r4-*` the rounds, `after-s1`, `after-s2` a side view from about 20 m with `b0-s*` before, `cmp-*` before above after, `dbg-r2.png` the edge value painted: red 0.44 to 0.70, yellow 0.70 to 0.745, white from 0.745).

**What the fringe is.** The ragged cut of a ribbon's or the white sheet's soft edge (`ragged` in the water shader, which multiplies ALPHA). It was the foam texture sampled at a fixed 0.7 m tile in the ribbon's flow coordinates (`fract(fp / 0.7)`), with no offset, and the cut reached nothing only at an edge value of 1.

**Why it repeated, and the slab.** (1) A line along the bank keeps one offset across, so it read the same texture row every 0.7 m along the stream: the same clumps of holes at even spacing. (2) The white sheet's edge value is 0.72 where the sheet lies on a bank or wall inside its half width (ground above its level) and 0.75 where it meets the ground past the width, so the cut kept most of the white there: a flat white slab with holes on the wall, ending at the sheet's straight dive into the ground.

**Change** (`gdext/src/terrain/water.cpp`):
1. Shader: `edge_mask`, value noise on world XZ on an integer lattice hash (`edge_hash`, exact at any world coordinate), at 0.83 and 2.7 m (the shape of the edge) and 0.29 and 0.11 m (the flecks; the 0.11 m one fades out before it aliases, by the pixel footprint), each turned and shifted; the mix moves from the coarse to the fine noise as the edge value grows. The threshold rises with the edge value: whole up to 0.44 (88% of the half width), about 15% left at 0.72 (the waterline), nothing from 0.735. The cut applies at full strength from q 0.3 (it was scaled by q). The interior foam of r16 is unchanged.
2. `sheet_vertex`: above the waterline (ground over the level, u < 0) the edge value grows with the height over the level, 0.72 at the waterline to 0.745 at 0.5 m (`0.72 + 0.025 smoothstep(0, 0.5, -u)`), still below 0.75 so T130 and the sheet tests read it as before. So the white thins to flecks within about 0.3 m above the water and stops, instead of lying on the wall.

Frame cost unchanged (`perf_bench --water --virtual`, stereo VR quality: frame median before/after shore 29.5/29.4, river 32.7/32.4, stream 29.9/30.0 ms; GPU 10.0/10.0, 11.5/11.3, 10.2/10.2 ms). Still visible: where a white run ends across the stream (a run's cap at a joint, `a3` upper right) the white still stops at a straight cross line; that is the run's end, not this fringe.

## r18: the 2048 headset run (V3D-13 r17; viewer engineer, 2026-12-09)

Paul's first flight over seed 42 at 2048 (run log `out/vr/20261209-204925.log`, shot 3 `--at 911 1627 --heading 298 --above 1.1 --pitch -24`): a birch stood in a stream, the water there had hard square corners and a transparent flat sheet lay over the near bank; the log said `stones 60000 of 138871`.

**A. Trees on a ribbon's level surface (4.3 amended, normative).** Measured at the shot: the stream is a white ribbon 7.3 m wide (hw 3.64 m, q 0 to 1) on ground that is flat across, its surface (`rl_surf`) 0.6 to 0.75 m over the drawn ground at the centre. By r6 A the strip's sides run level past ±hw until the ground reaches the surface, up to `RIBBON_REACH_MM` (2.5 m) out, so on such a low bank the drawn water reaches hw + 2.5 m; 4.3's tree rule kept trees from r ≥ hw + 600 mm, and trees at hw + 0.9 to 1.2 m stood 0.24 to 0.44 m deep in drawn water. Not a 2048 rule and not V3D-13 4.10 (its candidates pass the same filter): the filter read the strip's half width, not its drawn extent. The rule gains a row; the others are unchanged:

| Kind | Also dropped (nearest ribbon, rise = its drawn surface at the hit less the drawn ground at the point; a sunk stream's surface is its bed's, r10) |
| --- | --- |
| trees, shrubs, snags, dead trees and stumps | r < wet half + `RIBBON_REACH_MM` + `RIBBON_REACH_CLEAR_MM` (600 mm) and rise > −0.5 m (the inland depth rule) |
| cover c0 to c11 but reeds | r < wet half + `RIBBON_REACH_MM` and rise > 0 |

Removed (all tree, shrub and snag candidates, before the far tier's thinning): seed 42 at 2048, 38,591 of 5,830,281 (broadleaf 15,320, conifer 6,601, shrubs 16,670; the filter dropped 113,501 before and 152,092 now); at 1024, 6,426 of 1,251,531 (2,344, 1,317, 2,765; 19,126 before, 25,552 now). Test U261. The terrain check's water hash (T139) hashes the water meshes only and does not move; the tree and cover counts and the near nodes do.

**B. The flat sheet over the bank and its square corners (cause; decided by Paul, 2026-12-12: carve a bed; built in r21).** Mapped on a 0.5 m grid round the shot: the transparent sheet is the same strip's level side over the low bank (LOD 0 and LOD 1 layers, the white sheet over them where q is high), 0.2 to 0.7 m over flat ground for up to 2.5 m past ±hw on both sides, so the water stands 12 m wide over a 7 m stream; it ends where the ground meets it or at the reach, and the white sheet adds whole 1 m sub-cells (r12's three rings) and section-wise reach steps, which read as straight edges and square corners. It is r6 A working as written on an uncarved wide stream: a white strip (q ≥ 0.5) is never sunk (r10 sinks slow streams only) and its centre lies a full `ribbon_depth_m` over its ground. How common: of the LOD 0 section sides whose soft edge lies at least 2 m out, the side's ±hw vertex stands more than 0.4 m over the drawn ground on 149,760 of 1,884,462 sides at 2048 (7.9 %) and 24,743 of 374,788 at 1024 (6.6 %); more than 0.2 m on 43 % and 37 %. Fixing it changes the ribbon's cross-section (a redesign of a water piece), so it is left for a decision. **Proposal:** give a wide strip (2 m or more) a carved bed whatever its q: sink it by r10's rule with the white sheet lying on the sunk bed, so the surface sits in the ground rather than on it; or, smaller, cap a side's level run past ±hw at the height over the ground at ±hw (the side falls to the ground at 1:`RIBBON_EDGE_RUN` from ±hw instead of running level), and clip the white sheet's ring cells to the strip's soft edge. Either changes T125 to T130's expectations and the water hash.

**C. Stones per area (6.4 amended).** `STONE_CAP` 60,000 is now the cap of a map of 1024 cells a side, scaled with the map's area (`stone_cap_for(n)` = 60,000 n²/1024², 240,000 at 2048): seed 42 at 2048 wanted 138,871 and kept 60,000 (43 %, so its banks had less than half of 1024's stones a kilometre), it now keeps them all; 1024 is unchanged (53,694 of 53,694). The density along water is the world's own and so the same per area at both sizes (2048 wants 0.65 of 1024's per square kilometre). Each stone node is a 512 m tile and shape, drawn to `STONE_RANGE_VR_M` (`STONE_RANGE_FLAT_M` flat) plus the tile's half diagonal by Godot's visibility range (`water_apply_quality`), so the stones drawn in a frame depend on the water near the camera, not on the map's count (the 2048 count rises from 3,743 to 3,977 nodes, 7,439 spring stones in 2,428 nodes). The status line names the cap (`stones N of M (cap C)`); T132 checks it; U260 the scaling.

## r19: pools on the drawn ground, canyon ends (V3D-13 water round; viewer engineer, 2026-12-10)

Paul in the headset on seed 42 at 2048 ("the big thing"): inland water in flat slabs with ruler-straight edges and square corners, two levels meeting in a step, a flat sheet over the bank. Poses `--at 900 1712 --heading 208/150/252` and `--at 910 1627 --heading 54`.

**Cause.** Mapped on 1 m and 2 m grids and rendered with each water node alone (`UNMAPPED_WATER_ONLY`):

1. *Pools flooded on the ground before carving (p1 to p3).* r3 C floods a pool on the uncarved ground; canyons (r14), cut beds (r3 C) and sunk beds (r10) are carved afterwards. Where a carve crosses a pool's ring, the pool's flat level stands over the drawn ground at its edge (up to 2 m), and where a stream is held lower through it (a canyon, 1.3 m lower at p2) the pool stands over the stream. r5's fade over the last triangle then shows a straight 4 m fade line and a step between the two levels. Seed 42: of the pool edge vertices (a pool vertex with a neighbour of another level, not beside an outlet), 1,249 of 4,708 at 2048 (26.5 %) stood more than 0.10 m over the drawn ground and 771 more than 0.30 m, in 275 of 320 pools; at 1024 98 and 37 of 1,674 after r19's first pass (r18 not measured separately).
2. *Canyon floors that end in a square cross wall (p3).* r14's floor is hw + max(0.6 m, 1.5 s) wide along the whole run and stops at once, so a canal's end is a flat slab of water against a straight wall. 225 canyon runs (1,182 sections) at 2048, 119 (920) at 1024.
3. *The bank sheet (p4)* is r18 B, the level side of a wide ribbon over a low bank. Not changed (see below).

**Rule 1: pools on the drawn ground (normative, 3.5 amended).** After the surfaces are settled and the canyons are known, each pool (8-connected vertices of one level that are drawn as the pool, not a lake's or a channel's) is re-levelled on the drawn ground (`pools_on_ground`, `water.hpp`):

- A canyon stream held more than `POOL_DRAIN_TOL_MM` (50 mm) under the pool, in a carved bed through it, drains it: the level becomes that stream's surface + `POOL_OVER_STREAM_MM` (20 mm), so the pool still covers it.
- At every non-outlet pool vertex whose drawn ground lies under the level, each neighbour outside the pool limits the level to the larger of its drawn ground and any other water there (another pool, a channel, a lake, a stream at or over the level). A neighbour toward a stream whose bed reaches it (within half + s + `CUT_SIDE_RUN` × `CUT_MAX_MM`) and that runs lower is the pool's own outflow: the vertex becomes an outlet (r5: it fades out toward the stream) and the level stays.
- Neighbours whose drawn ground stands at or over the level join the pool's ring at the new level (the shore lies where the level meets the ground); a pool left with less than `POOL_MIN_DEPTH_MM` of water is removed.
- A level only ever falls: never rising downstream holds.

**Rule 2: canyon ends (r14 amended).** Each canyon section carries its path distance to the nearer end of its canyon run (`rl_canyon_end_m`, along the network both ways). The floor's half width is hw + `CANYON_FLOOR_MM` + smoothstep(0, `CANYON_TAPER_M` 12 m, distance) × (max(`CANYON_FLOOR_MM`, 1.5 s) − `CANYON_FLOOR_MM`): the canal narrows to its stream into a funnel at both ends (`WaterModel::canyon_half_mm`, used by the carve, the ribbon's reach and the water filter).

**Checks.** T174 (terrain check, two parts): pool edge vertices more than 0.10 m over their drawn ground at most 6 % of the edges (the check world: r18 74 of 629, 11.8 %, fails; r19 28 of 668); at every canyon run end the floor's half width is hw + `CANYON_FLOOR_MM` (bound 0). T143's pinned field hashes for `--look-v3d12` change (the carved canyon ends). Unit tests U290 to U293 (`pools_on_ground` on small grids: a bowl unchanged, a trench through the ring, a pool dried, an outlet, a moved shore, other water as rim, a canyon drain, the outflow; the canyon taper). The preview prints the counts (`r19:` and `r19 pool edges` lines); `UNMAPPED_WATER_R18=1` restores r18 for comparison.

**Not changed: the bank sheet (r18 B).** At p4 the remaining sheet is the wide white strip's level side over the low bank (rendered alone with `UNMAPPED_WATER_ONLY=Ribbons`; no inland water there after rule 1). Its fix changes a ribbon's cross-section and stays the decision r18 B asks for.

## r20: streams on the drawn valley's low line (V3D-13 stream round; viewer engineer, 2026-12-11)

Paul in the headset on seed 42 at 2048, a white stream in a rock gully (`--at 835 753`; the head of shot 1 at X -3016.5 Z -4329.6, heading 314; shot 2 at X -3021.0 Z -4333.3, heading 184): (1) "the water is disconnected and there is a gap between the water surface and the rock below"; (2) "the stream is unnaturally not at the lowest point in the gully which is on the left side of the gully going down, instead its on the right which is a bit higher than the left".

**Cause.** Measured on a 1 m grid across the gully (`UNMAPPED_GROUND_PROBE`, `UNMAPPED_WATER_PROBE`):

1. *The path is the 16 m cells' (3.4).* The pieces run on Bézier curves through the cells' centres; the drawn ground is a field of s = 4 m (2 m at 1024) whose valley low line lies anywhere in the cell. Below the gully's pool the stream (2.5 m wide, q 1) ran along the cell column X -3024 while the gully's floor ran along X -3020: its centre stood 0.9 to 1.2 m over the floor, 4 m up the side wall, for 80 m. Above it the path crossed a spur diagonally (X -3008 to -3024 over 32 m), which flooded a 7.5 m pool on the uncarved ground behind the spur and cut an 8.7 m canyon through it. No carve or canyon applies on such a run: the stream is white, so it is draped on its ground (r6.2) and never cut (r10); the rock relief is 0 within 24 m of water (V3D-13 4.2) and plays no part.
2. *The floating, broken water is the white sheet on that side wall.* r12's sheet takes a level across the strip from its lower bank; on a cross slope of 1:1.5 its uphill half passes under the wall (only the downhill half is drawn, in pieces where the wall's bumps rise through it) and its downhill side runs level out over the wall falling to the floor, a ledge with the floor visible under it. Not the LOD lift: Terrain3D's LOD 0 reaches 384 m at 2048.

How common (r19, before; the measure of T176 below, on the drawn ground): of the ribbon sections not under other water, off their valley's low line by more than 0.25 m 2,838 of 739,316 at 2048 (1,198 of them 1 m or wider; 919 by more than 0.5 m) and 1,753 of 152,611 at 1024 (1,012; 507), nearly all white water on steep ground; white sheet sections hanging more than 0.30 m over a bank 2,919 of 34,818 and 2,308 of 20,857.

**Rule 1: the centres move to the valley's low (3.4 amended, normative).** Before the levels, the centre C of every cell whose pieces are all ribbons and whose cell below is a river cell without a channel (so a channel's level nodes, measured at its O and an entry's I, never move, and nothing at a lake or the sea) moves across its flow (from the main in-node's cell to the cell below; at a source from the cell itself) to the lowest point of the uncarved field (sampled every `VALLEY_STEP_MM` 250 mm, as the mesher's triangles) within `VALLEY_SEEK_MM` (6 m), when that low lies at least `VALLEY_RISE_MM` (1 m) inside the search, the ground beyond it rises at least `VALLEY_WALL_MM` (250 mm) over it, and it lies at least `VALLEY_GAIN_MM` (100 mm) under the centre's ground; a cost of `VALLEY_COST_PER_M` (10 mm a metre) prefers the nearer of equal lows. Every piece's I = (C_u + C) / 2, C and O = (C + C_d) / 2 are made from the moved centres (`valley_centres`, `water.hpp`), so the pieces still join and everything that reads the pieces (levels, pools, canyons, stones, filters, paint) follows.

**Rule 2: the valley floor under the strip (3.6 amended, normative).** What rule 1 leaves (the curve between two centres, a cell beside a channel, a low it could not reach): at each ribbon section whose valley low (rule 1's test across the section's own direction) lies outside the strip's half width with the centre more than `VALLEY_FLOOR_TOL_MM` (100 mm) over it, the carve lowers every vertex within hw + s of the path to the low less `RIBBON_CUT_BED_MM` (50 mm), at most `VALLEY_FLOOR_MAX_MM` (2 m) under the centre, the removal falling 1:`CUT_SIDE_RUN` past hw + s (`valley_floors`, `WaterModel::valley_floor_mm`). The levels are measured on that ground, so they still never rise.

**The status line's deepest pool** is the deepest as drawn (the most water over the drawn ground at a pool vertex, after r19's re-levelling); the flood's depth before carving follows in brackets. The 7.5 m of r19's log was the flood behind the spur at cell (835, 751): the canyon cut through the spur held the stream 7.4 m under that level, so r19's drain rule lowered the pool to the stream's surface + 20 mm (393.75 m), a pool 0.1 to 0.8 m deep beside the canyon, which is right (the ground cannot hold it: its rim is cut through). With rule 1 the path follows the gully round the spur and no such flood forms there.

**Result.** At Paul's two poses the stream lies in the gully's floor in one piece (`out/v3d13/aa/cmp-s1.png`, `cmp-s2.png`). Seed 42 at 2048 (1024): centres moved 273 (149), sections on a valley floor 20,178 (10,573; capped 297 and 150); off the low line by more than 0.25 m 1,868 (1,084), 1 m or wider 660 (590), by more than 0.5 m 331 (176); white sheet sections hanging more than 0.30 m 2,149 of 35,754 (1,588 of 21,273). What is left is mostly white water within 0.25 to 0.45 m on steep ground, where a profile crossed at a slant to the drawn fall line reads part of the fall as a low.

**Checks.** T176 (terrain check): the sections off their valley's low line by more than `STREAM_LOW_TOL_M` (0.25 m, the low outside the strip with a wall past it) are at most 3 per mille at `--relief 1` (the check world: 4.2 per mille before r20, 2.0 with it; at `--relief 1.5` shown, not bounded: 4.4). Unit tests U294 (`valley_low_offset_mm`: a V valley, the low already under the centre, past the search, a side slope, a plain, a dip under `VALLEY_GAIN_MM`), U295 (a stream 4 m off its valley's low: the pieces follow it and still join, T176's measure before and after, levels never rising), U296 (the deepest pool as drawn). T139's water bytes change and T143's pinned field hashes are re-recorded (`75fe7274d8ff7ab1 248c18b882ace287 d6e6bd9c0a3c7e2e`). Cost: GPU time unchanged (2048 at 984 1726: 3.9 to 4.4 ms before, 3.8 to 3.9 after; 1024 at 374 769: 4.2 to 4.8 before, 4.2 after; three rounds each). `UNMAPPED_WATER_R19=1` builds the water without rules 1 and 2; `UNMAPPED_LOW_LIST=N` lists every N-th section off its low line.

## r21: wide streams in a carved bed (V3D-13 water round; viewer engineer, 2026-12-12)

Paul decided r18 B: **carve a bed**. Before r21 a white strip (q >= 0.5) was never sunk; its centre lay a full `ribbon_depth_m` over its ground and its level side ran out over a low bank (12 m of water over a 7 m stream at `--at 910 1627`), and the white sheet's ring cells ended there in straight edges and square corners.

**Rule 1: the bed (3.6, r10 amended, normative).** In `stream_levels` every ribbon section of width w gets the wide-bed weight `wide_bed_weight(w, fall)` = clamp((w - `WIDE_BED_FROM_MM` 1500) / 500, 0, 1) x (1 - smoothstep(`BED_FALL_FROM` 0.15, `BED_FALL_TO` 0.35, fall)), where fall is the drawn level's fall per metre over `BED_FALL_RUN_M` (16 m) of path centred on the section. Its sink weight is the larger of r10's (1 - drape_weight(q)) and this one, so a strip 2 m or wider on ground falling less than 0.15 is sunk fully whatever its q, by r10's own S = min(level, bank) - freeboard; kept sections and sections whose ground stands over the level by more than half `CUT_MAX` are still left. r10's ramps (into other water, before a pool) apply unchanged, and one more: where a stream runs on into a ribbon whose first section is sunk less, the weight comes down to that one over the last `SINK_END_M` (no wall across a bed at a join). The r11 carry takes wide white sections as it takes slow ones, and the never-rising surface (r11, r13) runs over the sunk surfaces as before, so levels never rise downstream. r20's valley floor and this bed are one carve: `carve_mm` takes both from the uncarved height and keeps the lower result per vertex, so neither cuts into the other. Trees, rocks and bank stones are placed on the carved (drawn) field as before, so they follow the bed; the rock relief's water gap (V3D-13 4.2) is measured from the same water and still holds (the terrain check passes).

**No canals on steep rock.** The share of the bed actually carved is `SunkBed::scale` = 1 - drape_weight(q) x (1 - sigma): a white section with a partial weight (a fall of 0.15 to 0.35) gets that share of r10's cut, and a fall of 0.35 or more none (r6's drape on its own rock, the cascade). The profile is r10's (floor and 1:`CUT_SIDE_RUN` walls blended by sigma), never steeper; a partial bed is shallower, not narrower. The wet half width a sheet and a strip run out to is the carved share's (floor + run x scale x depth).

**Rule 2: the drape and the sheet on the sunk surface (3.8, r6.2, r12 amended).** `drape_form(q, sigma)` = drape_weight(q) x (1 - sigma) replaces drape_weight in the surfaces, canyon holds, tributaries and settling: a sunk white section lies level on its sunk surface. `ribbon_drape` with the sink weight moves the side vertices to that surface and the soft edges out to the level form's (where the bank reaches the surface), each at most `RIBBON_EDGE_UNDER_M` under its ground. The white sheet's level moves to the sunk surface by sunk = sigma x scale, its half width to the wet half, and its fall to the ground starts at the wet half instead of `SHEET_FALL_IN_M` inside it. **Clip:** past the soft edge (a > h + e) or past a run's end by more than e the sheet lies `SHEET_DIVE_M` under its ground, so no ring cell beyond the strip shows as a square.

**Rule 3: the level side over a low bank (r18 B's smaller fix, as well).** At LOD 0, a side of an unsunk strip whose soft edge finds no bank within its reach keeps each side vertex at most the stream's depth over its own ground.

**Load time.** r20's valley search sampled the plan's field (`field_mm`, about 0.5 us a vertex) millions of times: the model took 8.1 s at 2048 on a quiet machine (31.7 s under load, 24 s of it in `valley_floors`). `build_water_model` now wraps the field in a lazy cache of 16 x 16 vertex tiles for its own run (s < 16 m), with identical values. Water and field hashes with the cache equal those without it (2048 19e233b649e4be8e / 220b17fec6784b48, 1024 3251d782b59fcf83 / 57403120a11fa5da, r20 rules); `UNMAPPED_WATER_R20=1` still gives them. The status line prints the model's phases.

**Result.** Seed 42, 2048 (1024), r20 against r21 (`UNMAPPED_WATER_HASH=1` status lines, `out/v3d13/ab/counts/`): wide white sections in a bed 0 -> 11,124 (7,832), 9,544 (6,559) of them shallower on a fall; white sheet sections hanging more than 0.30 m over a bank 2,149 of 35,754 -> 2,084 of 35,700 (1,588 of 21,273 -> 1,548 of 21,252); white sheet sides whose level stands over the land 0.5 m past the soft edge by more than 0.2 m 5,609 of 64,042 -> 5,111 of 63,892 (3,525 of 39,340 -> 3,024 of 39,294); ribbon sides the same 9,240 -> 8,845 (2,020 -> 1,878). r18 B's ±hw measure rises a little (449,397 of 501,286 -> 453,165 of 503,320 sides with the soft edge 2 m out): in a bed the ±hw vertex stands the water's depth over the carved floor, which is the point; the measure past the soft edge is the one that sees water over the bank. Model 2.4 s at 2048 and 0.52 s at 1024 (quiet machine). GPU time (`--quality vr --stereo-proxy`, three rounds) unchanged: 1024 `374 769` 4.4 ms both, 2048 `984 1726` 4.0 -> 4.1 ms, the fault pose 5.4 -> 5.2 ms (116,000 fewer triangles). At the fault poses the foam follows the bank (`cmp-f1.png`, `cmp-f2.png`); the cascade at `--at 835 753` keeps its drape (`cmp-c1.png`, `cmp-c2.png`); the keep poses and the lake are unchanged.

**Checks.** T178 (terrain check): wide beds under white water exist and the white sheet's level stands more than 0.2 m over the land past its soft edge on at most 100 per mille of its sides; the strips' measures are reported. The bound guards against water standing over its land; what fails the r20 build is that it has no wide beds, since the stand measure alone does not separate the two: on the check world r21 measured 66 and 72 per mille (`--relief 1` and `1.5`) at generator 0.42.0 and 73 and 82 at 0.44.0, whose history moved the terraced pads (65 and 65 without pads, `--no-markers`), and r20 (`UNMAPPED_WATER_R20=1`) 97 and 103 at 0.44.0 (80 and 73 without pads). The first bound of 80 left no margin; 100 is about a fifth over the worst r21 measure. T130's "no bed cut" counts r5 A's cut only and still holds; T136 holds with the beds running out at joins. T143's pinned field, control and colour hashes are re-recorded (the carve changes the field). Unit tests U302 (`wide_bed_weight`, `drape_form`), U303 (a 4 m white stream falling 1 in 7 on flat banks lies fully sunk with its surface under the land, not before; falling 1 in 1 it keeps its drape; the surface never rises), U304 (`ribbon_drape` sunk lies level on the surface out to the banks; `sheet_vertex` clipped past the soft edge).

**Open.** The sheet-over-the-bank measures fall by about 10 % only: most of what is left are white sections on falls of 0.15 or more, where the bed is partial or absent by the canal rule, and pool hollows (kept sections are not sunk). At `--at 910 1627` the near pool's straight edge is the Ribbons layer over a kept pool, not the sheet, and is unchanged.


## r22: straight edges in fen water (V3D-14 r22 round; viewer engineer, 2026-12-19; as built)

Paul, in the flat view at `--at 400 631` (seed 42 at 1024, `seed42-1024-s27`): fen water that ends in a hard straight edge. Pictures in `~/.cache/the-unmapped/out/v3d14/r22/d/` (`before/`, `after2/`; `t40` is 40 m straight down at the cell, `top` 120 m).

**Which water.** The stream there is a channel piece, drawn by the inland grid (4 m), not a ribbon. Two causes, both general:
1. *The stained kind per piece (5.2).* Pieces 6072 and 6108 of that stream are stained (more than half their neighbouring land cells marsh or fen) and 6084 and 6095 are not: along a fen's edge the flag alternates from piece to piece. Each vertex carried its piece's kind (river 1 or stained river 3) and the shader chose the colours by a threshold on the interpolated kind, so the colour switched in a straight line half way between two rows of vertices at every joint where the flag changed; on a triangle that mixed the two kinds the value passed through 2 and those pixels took the stained *lake* branch (other ripples and wind). 96 such joints on the map.
2. *The level grid ended too close (3.7).* A channel's level reached only r ≤ hc + s, while the edge test (r10) looks at all eight neighbours, one of them a diagonal step (s √2) away; so a vertex inside the bed could be an edge vertex, drawn with alpha 0, and the surface faded out across open water along the grid's lines. 2,512 such vertices on the map (channel edge vertices with alpha 0 where the level stands more than `OPEN_EDGE_M` 0.05 m over the carved ground), 2,289 of them inside the bed.

**Rules (3.7 and 5.2 amended).**
1. Every channel vertex has kind river (1); its stained share is a weight (UV2.y of the inland mesh, `channel_stain`), the piece's flag smoothed along the net as the white share is (r6: two passes of 1/4, 1/2, 1/4 over the main upstream and the downstream piece, then the joint values at P_0 and P_4, linear along the piece). The shader mixes the river and the stained colours and lengths by the weight. The weight is continuous at every main-stem joint (largest step 0); at a confluence the tributary keeps its own.
2. The inland mesh draws a channel's level out to r ≤ hc + `channel_level_reach_mm(s)` (1.5 s, more than a diagonal step), on vertices that hold no lake or pool (`inland_vertex`); so every vertex of the bed has all eight neighbours drawn and the alpha-0 edge vertices lie past the bed, under the bank. The level grid itself (`water_level`, `water_cover`, the ribbons' meeting with other water, the stones) keeps hc + s: a first build that widened the grid ended ribbons early under the faded ring (T128: a 3.0 m gap at X 981.4 Z -2021.4 on the 512 check world). The pool measures of r19 are unchanged (1,751 edges, 81 over the ground by more than 0.10 m), as are the ribbon vertices (542,921) and the stones (54,238).

**Measures** (printed at load: `water: r22 channel edge vertices faded over open water ...; channel joints where the stained flag changes ...`). Straight colour lines at joints: 96 before, 0 after on main stems. Edge vertices faded over open water: 2,512 (2,289 in the bed) before, 380 (178 in the bed) after. The 178 left are at the ends of channels where the next vertices have no level at all (an end that runs into a ribbon or fades out), and the 202 past the bed are where the uncarved ground beyond the bank lies under the river's level (a river above its flood plain); neither is at `400 631`. T135's count of visible boundary edges is unchanged in kind (it counts an edge at alpha 0 as hidden, so it never saw these). Water surface vertices 985,320 against 979,396 (+0.6 %, all in the inland mesh; inland tiles 202 against 193).
