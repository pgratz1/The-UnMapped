# V3D-13 Mountains: rock with form

Status: **r3, part 13a as built** (2026-12-07). Thirteenth stage of the 3D terrain viewer track, on top of V3D-01 to V3D-12 as built ("V3D-0n m" refers to their sections). It answers Paul's headset verdict on mountains: too big, and they "read as pretty much large flat textures"; they must become "much rougher and more interesting". The size is decided: land heights scaled **linearly to 40 %** of today's, with the generator's rules that read height rescaled with them (`proposals.md`, "Mountain height: Paul's decision, 40 %" and "the height rules scale with it", 2026-12-07). That is the lead session's generator change, not yet merged and not this stage; until it lands the viewer previews it with `--relief 0.4` (the default of `gdext/tools/vr_view.sh`). This stage is the roughness, tuned for the 40 % shape (3).

**No world change.** Viewer only: `gdext/` and `game/` (not `game/data/`). Nothing under `worldgen/`, `tools/worldgen-cli/`, `game/data/` or `extern/` changes; no schema, golden file or `world-hashes.sh` change; no new dependency; no new downloaded asset (Q-V3D-13-4). Owner: viewer engineer.

**Not in this stage:** the generator's height change; caves, overhangs and arches (a height field cannot hold them; placed meshes hold no interiors); climbing; rock falls; paths over passes (Open 3); new textures.

## 1. Purpose and the gap

At human scale a mountain is a smooth cone with a rock texture laid over it (`~/.cache/the-unmapped/out/v3d11/relief/mountain-k0.6.png`, `-k1.0.png`): one smooth skyline, no ledge, crag or gully, the only rocks small boulders at its foot. V3D-06 gave alpine ground 4.4 m rms of value noise, which reads as lumps, not rock.

| Reference | What it shows | What the viewer lacks |
| --- | --- | --- |
| ref1 (real peak) | knife ridges radiating from the summit; deep couloirs between spurs; snow on every ledge and gully, steep faces bare and dark; a notched skyline | ridges and gullies at 50 to 500 m; snow and rock split by slope at ledge scale; a broken skyline |
| ref2 (game crags) | grey jointed blocks of 5 to 30 m with vertical joints and cracks; conifers in the gaps; layered outcrops in the haze at 1 km | rock masses as geometry; trees between rocks; faces at arm's length that are real shapes |
| ref3 (game peak) | tilted slab stacks all leaning on one dip up to the summit; snow on top faces and in hollows; small rocks at the base | stacked slabs with one dip; snow on rock tops; crags rising out of snow |
| ref4 (game ridge) | a sloping foliated slab under foot on a ridge, trees on it, rock bands on the mountain behind | walkable rock slabs; layering; bands seen from afar |

The stage adds three things, each named by a letter in what follows: **A**, a rock relief layer in the height field; **B**, placed rock geometry (crags, cliff bands, slabs) with far meshes; **C**, shading that goes with them.

## 2. Parts (each shown to Paul in the headset)

| Part | Contents | Why in this order |
| --- | --- | --- |
| **13a** | A (4) and C on the terrain (6.1): strata ledges, gullies and knobs on rock ground, snow on ledges, dark gullies | the whole mountain changes at every distance; no new node, asset or walking rule; the one risk (water) is guarded by a byte-equality test |
| **13b** | B (5) and C on rock meshes (6.2): generated crags, bands and slabs, far tiles, plants giving way | the strongest gain at 2 to 300 m; new meshes, LODs and budget |
| **13c** | walking on and against rock (5.8), scree below crags (5.9), the quality cuts of 8 tuned on the bench | needs B in place; touches the VR rig |

## 3. The central choice

| Means | At 2 m | At 50 m | At 1 km | Cost |
| --- | --- | --- | --- | --- |
| A: field layer at 4 m | ground under foot tilts into ledges and gully walls | ledges, gullies, spurs | gullies and spurs (wavelengths ≥ 96 m) and the 16 m strata as bands of light and shade; past about 1.5 km the clipmap samples the 16 m grid (V3D-06 3.2), so forms under 32 m vanish there | 0 frame time (same vertex count); load +25 % on rock vertices |
| B: placed rock | jointed faces, edges, joints, something to stand on | crags, cliff bands, slab fields, trees in the gaps | crag silhouettes on ridges and their shadows | instances, triangles, draw calls (7) |
| C: shading | no smearing on faces (meshes triplanar; terrain keeps V3D-07's projection); snow on top faces | dark gullies, lighter ledges, snow on ledges | the snow pattern breaks the cone | colour map bytes; three projections on rock pixels |

**Choice: all three, A first.** A alone cannot show form under 8 m (4 m vertices: a riser must span at least one quad) and loses forms under 32 m past 1.5 km; B alone leaves the cone under the crags. C costs least and is mostly a by-product of A (snow on ledges falls out of V3D-04's slope hold applied to the new field, 4.6).

**Design target.** Today's worlds at `--relief 0.4` and the coming worlds at relief 1 draw the same shape; **that shape is what this stage is tuned for**, and every gate, amplitude and example below is stated for it. Today's worlds at relief 1 (the look being abandoned) must pass every invariant and test but need not look tuned. Slope unit (V3D-02 4.1): g = 320·tan θ, linear in tangent. At the target the drawn slope is 0.4 × today's world slope in tangent:

| Today's world slope | 27° (g 163) | 35° (224) | 45° (320) | 55° (457) | 60° (554) | 70° (879) | 75° (1194) |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Drawn at the target | 11.5° (65) | 15.6° (90) | 21.8° (128) | 29.7° (183) | 34.7° (222) | 47.7° (352) | 56.2° (478) |

V3D-04 4.3 measured 57 % of alpine cells on seed 42 at 1024 steeper than 55° today, so more than half of them are steeper than 30° drawn at the target; the rest of the distribution is unmeasured (the bench prints its deciles, 6, and the 13a engineer reads them first, W89).

**Which slope a rule reads.** One rule, three readers:

| Reader | Reads | Constants | Same at every k? |
| --- | --- | --- | --- |
| *Where* rock is: rk and s_t (4.1), band or crag (5.2), exclusions, scree | the world's own slope g and heights | calibrated on today's worlds; each passes through c(x) = (x·`HEIGHT_CAL_PM` + 500) / 1000 | yes |
| *What shape* it has: w_st, w_g, the ledge share Lv (4.3), h_c's slope term (5.2) | the drawn base slope gd = g·kq/1000 | drawn units, never scaled | no (follows k) |
| *Colour*: rock and snow on the ground (4.6) | Hc, the world-equivalent field (4.4) | V3D-04 and V3D-06's, today's calibration | yes |

`HEIGHT_CAL_PM` is the world's height scale against today's: 1000 for every world file today, 400 for worlds with the lower heights (15). Today's world at k 0.4 and a lowered world at k 1 then have the same gd (0.4·g = g'), the same calibrated where-test (g against c(x) at 1000 is g' = 0.4·g against c(x) at 400) and, once the colour constants of 15 take the same factor, the same colour. U211 tests the first two now.

**Relief and size (Q-V3D-13-5, settled).** Rock forms keep their **drawn** size at every k: a 16 m stratum or a 20 m crag is 16 or 20 m in the headset (scaling them by k flattens ledges into back-sloping shelves). Once worlds are lower the question is gone: the default relief is 1, drawn equals world, and k ≠ 1 is only a preview.

## 4. A: the rock relief layer (plain C++, integer)

New `gdext/src/terrain/rock_relief.hpp`, `.cpp` (in `unmapped_terrain_core`). Units: mm (int64), per mille (int32), `fdiv` floor division, `sm`, `bil`, `noise_octave`, `patch_key` and `mix64` as V3D-06. kq = relief in per mille, `round(100 k)·10` (k has at most two decimals; 1000 when absent). `HEIGHT_CAL_PM` and c(x) as in 3 (a function of the world file, 1000 for every world today).

### 4.1 Rock weight per coarse cell (main thread, after V3D-06 5)

| Field | Formula (tuning values in **bold**) |
| --- | --- |
| g | V3D-02 4.1's slope of the cell from the world elevation (320 = 45°) |
| `s_t` | clamp((g − c(**224**))·1000 / (c(**457**) − c(224)), 0, 1000): a where-rule (3), 35° to 55° of today's world, 15.6° to 29.7° drawn at the target, the band where V3D-06's rock texture already shows |
| `a_t` | **600** on type 9 (alpine), else 0 |
| `m_t` | max(**300**, clamp((mw − **150**)·1000 / **350**, 0, 1000)): steep ground outside the mountains gets 30 % (Q-V3D-13-6) |
| `rk` | max(s_t, a_t)·m_t / 1000; 0 on cells not land (type > 10), painted, water ≠ 0 or E ≤ c(**200**) dm |
| `L_wet` | ramp of the chamfer distance D to the nearest `wet_level` cell (lake, sea): 0 for D ≤ **12** (4 cells), (D − 12)·1000/12 to 1000 at D ≥ 24 |
| `aspect` | per cell, unit downslope vector ×1024: gx, gz = central differences of the 3 × 3 mean of hd; L = isqrt(gx² + gz²); (−gx·1024 / L, −gz·1024 / L), (1024, 0) when L = 0 |
| `gd` | the drawn base slope: g·kq / 1000 (the shape rules' input, 3) |

Stored per cell: `rk`, `L_wet` (int16), `aspect` (2 × int16), `g` and `gd` (int16).

### 4.2 The water gap (main thread, after the water model of V3D-12 3.4 to 3.7 and its pools)

τ_w(v) per mille at fine vertex v = min(L_wet bilinear, τ_p), where τ_p = clamp((r − reach − **24000**)·1000 / **16000**, 0, 1000) over every channel piece (reach hc), ribbon piece (reach hw) and pool box (reach 0, r the distance to the box) whose influence square meets v's coarse cell; 1000 when none. An index per coarse cell, built like V3D-12 3.6's piece index with the reach widened by 40 m, finds them. So R = 0 within 24 m of every stream, river, pool, lake and sea, which covers every vertex water reads or writes (S_meas hc + 2 m, carving hc + 8 m, canyons hc + 9 m, ribbon sections, stones, wet band) with at least 15 m to spare. U202 and T139 enforce it.

### 4.3 The layer at fine vertex v

```
w      = bil(rk) * pad_noise_factor(v) / 1000 * tau_w(v) / 1000          (omega, per mille)
B      = H12(v)                                     the V3D-12 field: noise, pads, carving, sinks, canyons (world mm)
Bd     = B > 0 ? fdiv(B * kq, 1000) : B             drawn base
gdv    = bil(gd);  (ax, az) = bil(aspect) renormalised: L = isqrt(ax^2 + az^2), ax = ax*1024/L, az = az*1024/L
Xd, Zd = 10 X_m, 10 Z_m                             decimetres from the map corner (>= 0, < 2^19 at 2048)
X_mm, Z_mm = 1000 X_m, 1000 Z_m
```

**Strata ledges.** One dip per world: index q = (mix64(seed ^ STRATA_KEY) >> 60) (0 to 15), (dx, dz) = `DIR16[q]` (unit vectors ×1024 at 22.5° steps, an integer table in the header).

```
sigma = Bd + fdiv(ST_DIP_PM * (dx * X_mm + dz * Z_mm), 1024 * 1000)
           + fdiv(ST_WARP_MM * noise_octave(patch_key(seed, 21), 384, X_m, Z_m), 32768)
u     = sigma - hs * fdiv(sigma, hs)                                       (0 <= u < hs)
Lv    = clamp(1000 - fdiv(ST_RISER_MM * gdv * 1000, 320 * hs), ST_LEDGE_MIN_PM, ST_LEDGE_MAX_PM)
uL    = hs * Lv / 1000
T(u)  = u <= uL ? fdiv(u * E, Lv) : fdiv(hs * E, 1000) + fdiv((u - uL) * (1000 - E), 1000 - Lv)
d_st  = T(u) - u + fdiv(hs * (Lv - E), 2000)               (mean 0 over a band; within ±hs(950 - E)/2000 = ±6400 mm)
w_st  = gate(gdv; 68, 116, 381, 554)        0 below 12 deg drawn, full 20 to 50 deg, 0 from 60 deg (trapezoid, linear)
```

hs = `ST_STEP_MM` **16000**, `ST_RISER_MM` **6000**, `ST_LEDGE_MIN_PM` **350**, `ST_LEDGE_MAX_PM` **950**, E = `ST_LEDGE_RISE_PM` **150**, `ST_DIP_PM` **60**, `ST_WARP_MM` **9000** (r3; r2: 6000). T(0) = 0 and T(hs) = hs, so d_st is continuous across bands, and continuous in space because Lv follows the bilinear gdv.

**Forms on gentle bases.** r1's fixed ledge share (650) made the riser a fixed share of a band, so on a gentle base it became a wide, gentle bank: a farm terrace. r2 fixes the riser's **width** instead: Lv is chosen so that every riser is `ST_RISER_MM` 6 m across (1.5 quads, above the one-quad floor) and rises (1 − E)·hs = 13.6 m, a 66° rock step at every base slope; the ledge takes the rest of the band. Lv reaches `ST_LEDGE_MIN_PM` at gdv 554, exactly where w_st reaches 0, so the riser never falls below 6 m where strata show. Band width hs/t, t = tan of the drawn base:

| Drawn base (gdv) | 10° (56) | 20° (116) | 30° (185) | 45° (320) |
| --- | --- | --- | --- | --- |
| band across | 90.7 m | 44.0 m | 27.7 m | 16.0 m |
| Lv | 934 | 865 | 783 | 625 |
| riser | 6.0 m, 13.6 m up, 66° | same | same | same |
| ledge | 84.7 m at 1.6° | 38.0 m at 3.6° | 21.7 m at 6.3° | 10.0 m at 13.5° |
| w_st, w_g | 0, 268 | 1000, 1000 | 1000, 1000 | 1000, 1000 |
| r1's riser (L 650) | 31.8 m at 23° | 15.4 m at 41° | 9.7 m at 55° | 5.6 m at 68° |

- **Step height stays 16 m.** A 13.6 m riser is a cliff at human scale; a smaller step gives a smaller cliff, a larger one wider ledges, and W87's aliasing argument is unchanged.
- **Ledge rise E stays 150**: ledges tilt 2° to 6° outwards at the target, never back.
- **Below 12° no strata:** ledges would pass 60 m and the slope would read as a staircase of fields.
- **Amplitude does not grow with slope.** At the target bases are gentle, so a fixed 6 m gully or 3 m knob is relatively larger there, which is what makes it read; on steep bases `ROCK_MAX_MM` and the strata's 60° gate already bound it.

**Gullies** (anisotropic, long down the fall line):

```
a = fdiv(-az * Xd + ax * Zd, 1024) + 2^20;  b = fdiv(fdiv(ax * Xd + az * Zd, 1024), GUL_STRETCH) + 2^20   (both >= 0)
c_i = 2 |noise_octave(patch_key(seed, 22 + i), GUL_LAMBDA_DM[i], a, b)| - 32768      (V floors, rounded spurs)
gul = fdiv(GUL_AMP_MM[0] c_0 + GUL_AMP_MM[1] c_1, 32768)
w_g = gate(gdv; 45, 86, 2000, 2000)         0 below 8 deg drawn, full from 15 deg
```

`GUL_LAMBDA_DM` {**960**, **400**}, `GUL_AMP_MM` {**9000**, **2500**} (r3; r2: 6000), `GUL_STRETCH` **4**. r3: the noise is read in the two `DIR16` frames either side of the aspect and blended by angle (8 below). Along the fall line the gully floor undulates with wavelengths 384 and 160 m, a gradient of roughly 2·6/192 + 2·2.5/80 ≈ 0.125 (7°) at most; the 8° start keeps gullies to bases steeper than that, so their floors keep falling and do not read as pits.

**Knobs** (broken rock surface): kn = fdiv(Σ_i KN_AMP_MM[i]·(32767 − 2|n_i|), 32768), n_i = noise_octave(patch_key(seed, 24 + i), λ_i, Xd, Zd), λ {**640**, **240**} dm, `KN_AMP_MM` {**1800**, **900**} (r3; r2: 3000, 1500).

```
R(v) = clamp(fdiv(w * (fdiv(w_st * d_st, 1000) + fdiv(w_g * gul, 1000) + kn), 1000), -ROCK_MAX_MM, ROCK_MAX_MM)
```

`ROCK_MAX_MM` **12000**. R is a drawn-metre quantity. It depends on k only through Bd and gdv.

### 4.4 What each reader sees

```
drawn(v) = Relief::map(B / 1000) + R / 1000                   (float metres; Terrain3D, ground_drawn, ground_top, ground_height)
Hc(v)    = B + fdiv(R * 1000, kq)                             (world-equivalent mm; fine control, colour and stats)
```

At k = 1 both are B + R. Hc's slope is the drawn slope divided by k, so the colour rules, calibrated on world slopes, see ledges and risers at every k (4.6). This is all the relief machinery the stage needs; at k = 1 Bd = B, Hc = drawn and `world_equiv` = drawn, so it is a no-op (15). `GroundField` gains `rock`: R per fine vertex, stored sparsely in 64 m tiles (16 × 16 vertices at s = 4, int32 mm; absent tile = 0), and `world_equiv(X, Z)` = unmap(drawn − R) + R / k by the same triangle as `ground_drawn`. Cover's slope and reed edge and every other caller of `relief.unmap` on the field call `world_equiv` instead (a grep for `unmap(` in `gdext/src/terrain/` lists them).

### 4.5 Order in the band (`build_detail_band`)

1. H12 as now (V3D-06 8, V3D-12 3.6 and its later rounds), **unchanged**; the water model, levels, pools and canyon cuts are computed from it before the bands as now, never from R.
2. R (4.3) on every vertex with w > 0, plus the band's extra rows.
3. Control and colour from Hc (4.6).
4. Heights out: drawn (4.4). This replaces "apply relief after control and colour" in `band_task`.

With `--rock-relief off`, `--ground-detail off` or `--look-v3d12 mountains`, R = 0 everywhere and every output equals V3D-12's bit for bit.

### 4.6 Terrain shading (C on the ground)

- **Rock and snow.** V3D-06 9's g_f, rock_f and snow hold run on Hc instead of H. At the target (k 0.4) on a 20° drawn base a ledge (3.6° drawn) has Hc tan 0.158, g ≈ 51 (9°: snow holds fully under the snow line) and a riser (66° drawn) Hc tan 5.7, g ≈ 1,810 (80°: past `SNOW_HOLD_NONE_G` 627 and rock_f's full point, bare rock); on a 30° base the ledge has g ≈ 89 (15.5°), the riser the same. g_f's 8 m window spans a 6 m riser and 2 m of ledge, still g_f ≥ D. This is the snow on ledges of ref1, with no new rule.
- **Darkening** (colour map, after `macro_rgb`, land bases only, not where the final overlay is snow with blend ≥ 128): dk = w·(`GUL_DARK` **60**·max(0, −c_0)/32768·w_g/1000 + `RISER_DARK` **28**·[u > uL]·w_st/1000)/1000; byte = (byte·(255 − dk) + 127)/255. Gully floors darken by up to 24 %, risers by up to 11 %. Bands come from the geometry, not from colour stripes (Q-V3D-04-6).
- Terrain3D's projection on steep faces stays on (V3D-07 7.2). No Terrain3D shader override.

## 5. B: placed rock (plain C++ `gdext/src/terrain/crags.hpp`, `.cpp`; scene `terrain_preview_crags.cpp`)

### 5.1 Prototypes (generated in code, Q-V3D-13-4)

`CRAG_PROTOS` **16** crags, `BAND_PROTOS` **4** bands, `SLAB_PROTOS` **8** slabs per world, prototype p keyed by hp = mix64(seed ^ CRAG_KEY ^ (p + 1)·0x9E3779B97F4A7C15). Unit space: Y up, front (−Z) faces downslope; footprint radius ≤ 1, height ≤ 1.2.

- **Block**: the box [−w/2, w/2] × [0, h] × [−d/2, d/2] clipped by `CUTS` 3 to 6 planes (normals from `DIR26`, a table of the 26 axis, edge and corner directions, each jittered by ±0.15 per component from the hash and normalised; each plane cuts 8 to 30 % of the box along its normal), then each vertical edge chamfered by a plane at 45° cutting 4 to 10 %. Convex clipping is Sutherland-Hodgman per face plus a cap face, in a fixed face and vertex order.
- **Crag**: 1 to 3 tiers; tier t holds 1 to 4 blocks side by side with gaps of 0 to 4 % (the joints); slab-like blocks (h/w 0.3 to 0.8); each tier set back by 10 to 30 % of its depth and up by 70 to 95 % of the tier below (overlapping). The whole is tilted by the world's dip (rotation about the axis normal to `DIR16[q]`, angle 6 to 14° from the hash), so every crag in a world leans the same way (ref3).
- **Band**: one tier of 4 to 8 blocks along X, length 3 to 4 units across, depth 0.4, height 0.3 to 0.6.
- **Slab**: one flat block (h/w 0.12 to 0.25), tilted 10 to 25°.
- **LOD 0**: every face of every block split as a fan around its centroid, the centroid pushed along the face normal by ±3 % of the block size (hash): fractured faces. **LOD 1**: the blocks without fans or chamfers. **LOD 2**: one box per tier clipped by that tier's first two cut planes; slabs have none.
- Caps (U206): triangles LOD 0/1/2 crag and band ≤ 1,200/300/36, slab ≤ 160/24/0; closed (every edge used by exactly two triangles); flat face normals.
- Arithmetic: float with + − × ÷ and `sqrt` only, from integer hash fields, fixed order; no `std::sin`/`cos` (rotations come from integer direction tables and `isqrt`-normalised vectors).

### 5.2 Placement (integer, keyed, whole map at load)

Candidate grid: squares of `CRAG_GRID_M` **32** m for crags and bands, `SLAB_GRID_M` **16** m for slabs, from the map corner. Per square (gx, gz) and kind κ (0 crag/band, 1 slab): h = mix64(seed ^ CRAG_KEY ^ (κ << 56) ^ (gx << 28) ^ gz).

```
point     = square corner + jitter (h bits 0..9, 10..19 scaled to the square, mm)
w         = omega of 4.3 at the point's nearest fine vertex, computed with tau_w (k-independent: rk, pads and water gap only)
accept    = (h >> 20 & 0xFFFF) < 65536 * P_kappa * w / 10^6        P_0 = CRAG_P_PM 400, P_1 = SLAB_P_PM 300
u         = h >> 36 & 0x3FF
crag size = 6000 + 24000 u^3 / 1023^3 mm (6 to 30 m);  band length 20000 + 40000 u / 1023;  slab 2000 + 6000 u / 1023
kind      = kappa = 1 ? slab : (g >= c(457) and (h >> 46 & 3) = 0 ? band : crag)       a where-rule: g the world slope (55° today, 29.7° drawn at the target)
proto     = (h >> 48) mod the kind's count
frame     = front along aspect, turned by ROT9[(h >> 56) mod 9] (integer cos, sin x 1024 for -20 .. +20 deg in 5 deg steps); bands along the contour
priority  = mix64(h) >> 32
```

**Overlap** (order free): an accepted crag or band is dropped when an accepted crag or band of a square within 2 squares has a footprint circle overlapping its own by more than 40 % of the smaller radius and a larger priority (ties: smaller (gz, gx)). Slabs are dropped inside any kept crag's or band's footprint circle. **Exclusions** (any → dropped): w < `CRAG_W_MIN_PM` **200** at the centre; τ_w < 1000 or pad factor < 1000 at the centre or at any of 8 points on the footprint circle; a water level (V3D-12 3.7) within the circle; drawn base ≤ 2 m.

**Height and seat** (drawn, so per k): h_c = max(proto height × size, size·gd/320·0.5 + 3 m), gd the cell's drawn base slope (a shape rule: an outcrop on a slope still shows above its upslope side; on a 20° drawn base a 30 m crag gets at least 8.5 m); Y = the lowest `ground_drawn` at the centre and the 8 points at 0.8 of the radius, minus `CRAG_SINK_PM` **250** × h_c / 1000. Everything but h_c and Y is the same at every k.

Arithmetic per world: at w = 1000 the crag grid gives 977 × 0.4 = 391 candidates a km², about 300 after overlap; slabs 3,906 × 0.3 = 1,172 a km² before crag footprints. Seed 42 at 1024: about 25 % of the 268 km² carries w > 0 with a mean near 600, so about 12,000 crags and bands and 47,000 slabs (the bench prints the real figures).

The list is sorted by (kind, gz, gx), computed in row bands on workers (each band evaluates the squares of its rows and reads its neighbours' candidates for the overlap rule) and is byte-identical for any band split (U205).

### 5.3 Footprints and what gives way

Each kept rock gets a footprint as V3D-11's `BoulderFootprint` (16 directions, outline of the LOD 1 mesh above the drawn ground, `rock_footprint.hpp`). `RockExclusion` gains the crag list; `RockIndex` answers crags as it answers boulders. **The rock stays, the other gives way**, decided after keyed placement so that every draw is unchanged:

| Kind | Dropped when |
| --- | --- |
| trees, snags, shrubs, dead trees, stumps of every tier, far impostors included | trunk inside a crag, band or slab footprint widened by `TREE_ROCK_MARGIN_M` |
| cover | inside a footprint + `COVER_ROCK_MARGIN_M` |
| boulders | centre inside a crag or band footprint (inside slabs they stay) |
| markers, pads | never: no rock reaches a pad (5.2) |
| water | never: no rock reaches the water gap (4.2) |

The far tier filter reads the whole-map list, so far and near agree; `vr` instances stay a subset of `flat`'s (V3D-10 V9).

### 5.4 Meshes and nodes

| Range | Node | Contents |
| --- | --- | --- |
| 0 to `CRAG_LOD0_END` **250** m | per 256 m near cell, one merged `ArrayMesh` | LOD 0 of the cell's crags, bands and slabs (slabs to `SLAB_END` **400** m) |
| to `CRAG_LOD1_END` **1,200** m | per near cell, one merged mesh | LOD 1 |
| to the far end (V3D-10 8.2, 6,000 m `flat`, 4,000 `vr`; `--crag-far-end`) | per 1,024 m far tile, built at load | LOD 2 of crags and bands |

Built on the near cell's worker task (as boulders) and at load for far tiles, in list order. Vertex data: position, normal, COLOR (rgb: the rock tint of 6.2; a: the snow weight), CUSTOM0 (the rock's centre x, z and its radius). Switches are per rock, not per node: each shader dithers a fragment out by the camera's distance to CUSTOM0's centre over a 40 m band at each LOD end (scaled by `unmapped_lod_scale`), and node visibility ranges are widened by the node's half diagonal (Godot measures to the box's centre: proposals, V3D-11 feedback 2). Shadows: LOD 0 casts; LOD 1 casts at `flat`; far never.

### 5.5 Arithmetic: triangles, calls, memory (seed 42 at 1024, standing in the range)

With ρ = 300 crags a km² at w = 1000, mean w 0.6 and rock on at most half the view's ground: LOD 0 0.196 km² → 18 crags × 1,200 = 21 k triangles, plus slabs to 400 m 150 × 160 = 24 k; LOD 1 4.3 km² → 387 × 300 = 116 k plus slabs 29 k; far 108 km² → 9,700 × 36 = 350 k (`vr`, to 4,000 m: 46 km², 150 k). Before frustum culling that is 540 k (`flat`) and 300 k (`vr`) triangles; a 100° view draws about a third. Draw calls: about 69 near cells within 1,200 m and about 60 far tiles with rock, plus shadow passes over about 20 nodes: under 250 (`flat`), 150 (`vr`), against V3D-06's 2,129. Memory: far meshes about 1 KB a crag (12 MB at 1024, 48 MB at 2048); near meshes in the 1,200 m ring about 35 MB; R tiles 13 MB at 1024 and 54 MB at 2048; the list under 2 MB.

### 5.6 Material (C on rock meshes)

One `ShaderMaterial` for all rock nodes (shader text kept as the water shader's is), using the textures already in `game/assets/terrain/` (V3D-07's rock ids 11, 15, 16 and snow 12):

- **Triplanar** in world space: weights |n|⁴ normalised; albedo and normal from the rock id's images at the terrain's `uv_scale`; normals by the whiteout blend. Nothing is stretched on any face.
- **Tint**: COLOR.rgb = the `albedo_color` of the rock id that `rock_patch` gives at the rock's centre × `macro_rgb` there, so a crag meets the ground in the same rock.
- **Snow**: COLOR.a = `snow_line` of the centre's coarse cell (V3D-04 4.3); snow albedo where normal.y > 0.65 − 0.25·a/255, its edge broken by the rock's height map; none when a < 64.
- LOD 2 drops the normal map. `--textures generated`: the generated rock tiles in the same projection.

### 5.7 Relief

Placement, footprints and prototypes are the same at every k (they read world heights and the k-free w). Only h_c and Y follow the drawn ground. Sizes are drawn metres (3).

### 5.8 Walking and the camera (part 13c; interim reading of Q-V3D-13-2)

`rock_surface(X, Z, y_max)`: the highest point of any rock's LOD 1 triangles under (X, Z) not above y_max (a vertical ray through the `RockIndex` entries near (X, Z)); none if no hit.

- **VR walk**: the ground the rig follows (`follow_ground`) is max(`ground_drawn`, `rock_surface`(X, Z, foot + `VR_STEP_M` **0.6**)). A move whose new foot point has rock above foot + 0.6 m is **blocked**: the X and Z parts of the move are tried alone, in that order, and the first that is free is kept (sliding along a face); neither free: no move. Fly mode is never blocked; its floor is max(ground, rock surface) + 0.3 m.
- **Flat camera** (`ground_top` clamp, `--above`, R, N): max(`ground_top`, `rock_surface`(X, Z, +∞)) + the existing margins, so the camera never enters rock.
- `--at...` starts keep their cells; a start inside rock rises onto it.

### 5.9 Scree (part 13c)

Below each crag and band: coarse cells whose centre lies within 2·h_c of the rock's centre, within ±30° of its downslope direction and beyond its footprint, get boulder density q += fdiv(`SCREE_Q` **512**·(2 h_c − d), 2 h_c), d the distance to the rock's centre (V3D-06 11's q, cap 1024). Boulder draws stay keyed; only counts change.

## 6. Options, status, bench

| Option | Meaning |
| --- | --- |
| `--rock-relief on\|off` | A (default on) |
| `--no-crags` | no B (no rock nodes, nothing gives way, no scree) |
| `--crag-density <per mille>` | scales `CRAG_P_PM` and `SLAB_P_PM` (0 to 2000; default 1000 `flat`, slabs 500 at `vr`) |
| `--crag-far-end <m>` | 1,200 to 6,000 |
| `--look-v3d12 mountains` | V3D-12's ground exactly: `--rock-relief off --no-crags` |

Refusals (exit 1): `--rock-relief <v>: on or off`, `--crag-density <v>: a whole number from 0 to 2000`, `--crag-far-end <v>: a whole number from 1200 to 6000`, `--look-v3d12 <v>: mountains`. Status: `rock relief: <n> vertices (<p>%), rms <m> m; built in <ms> ms` or `rock relief: off`; `rock: <c> crags, <b> bands, <s> slabs; <t> far tiles; placed in <ms> ms` or `rock: off`. Bench: `UNMAPPED-TERRAIN-BENCH: rock: relief +<ms> ms, place <ms> ms, far meshes <ms> ms; triangles LOD0 <a> LOD1 <b> far <c>; video <MB> MB; given way: trees <t>, cover <v>, boulders <o>`, and the coverage line

```
UNMAPPED-TERRAIN-BENCH: rock cover: <n> cells with rk >= 500; strata <a> permille, gullies <b> permille; drawn slope deciles <d10> <d20> .. <d90> deg
```

over the coarse land cells with rk ≥ `COVER_RK_MIN` **500**: a = per mille with gate_st(gd) ≥ 500, b = per mille with gate_g(gd) ≥ 500 (the gates of 4.3 on the cell's own gd, no τ_w or pad factor); deciles of gd as whole degrees (the largest d with 320·tan d ≤ gd, from an integer table), the d-th decile the value at index ⌊d·n/10⌋ of the cells sorted by gd. Also printed in the status as `rock cover: strata <a>‰, gullies <b>‰`. V3D-10's `--perf` lines unchanged.

## 7. Budget (reference machine: RTX 4090 Laptop, eye 2368 × 2536, 90 Hz; today 4.2 ms median, 6 to 7.5 ms p99)

| Item | `flat` | `vr` |
| --- | --- | --- |
| added frame time, P-mountain and P-rough, median / p99 | ≤ 1.5 / 2.0 ms | ≤ **1.0 / 1.5 ms** |
| V3D-10 V1, V2 (p95 ≤ 9.0, p99 ≤ 11.1 ms), every path | (V6: p99 ≤ 16.7 ms) must still hold | must still hold |
| rock triangles drawn per view (shadows included) | ≤ 1.2 M | ≤ 600 k |
| rock draw calls (shadows included) | ≤ 400 | ≤ 250 |
| load time added, 8 threads | ≤ 0.6 s at 1024, 2.0 s at 2048 | same |
| memory added, static / video | ≤ 150 / 150 MB at 1024; 400 / 300 MB at 2048 | same |

**Cut first, in this order** (each a setting of 6 or a constant, at `vr` first): 1. slabs: `SLAB_END` 400 → 200 m and density 500 → 250; 2. LOD 1 shadows off (already at `vr`); 3. far end 4,000 → 2,500 m; 4. `CRAG_LOD1_END` 1,200 → 800 m; 5. far rock tiles off (A still carries the far look). A costs no frame time and is never cut.

## 8. Tests

Numbers continue the series (next free; if V3D-12a takes some first, renumber and keep the order).

### 8.1 Unit tests (`gdext-terrain-tests`, no Godot; `rock_relief_test.cpp`, `crags_test.cpp`)

| Id | Test |
| --- | --- |
| U198 | rock weight of 4.1 against the test's own copy on hand grids: rk at g 223, 224, 340, 457; m_t floor; 0 on wet, painted, low and non-land cells; L_wet at D 12, 18, 24; aspect at flat (1024, 0) and on four slopes |
| U199 | strata: Lv at gdv 0, 56, 116, 185, 320, 554, 2000 (clamps at both ends); T and d_st at u = 0, uL − 1, uL, hs − 1 for each; d_st continuous across band edges (|d_st(hs − 1) − d_st(0)| ≤ 2 mm) and between neighbouring vertices of a gdv ramp; range [−6400, 6400]; the riser of 4.3's table 6,000 ± 50 mm wide at gdv 56 to 554; gates at 68, 116, 381, 554 and 45, 86; `DIR16` unit length ±2 |
| U200 | gullies and knobs: own copy at 64 points, seeds 0 and 42, kq 1000 and 400 |
| U201 | R: |R| ≤ 12000; R = 0 where w = 0, τ_w = 0 or the pad factor is 0; FNV-1a 64 of R on the alpine fixture at s = 4, k = 1 and 0.4, recorded |
| U202 | water untouched: on the V3D-12 water fixtures (channel, ribbon, entry, lake, pool, canyon) the water model's bytes (levels, pieces, pools, level grid, ribbon and stone buffers) equal those with `--rock-relief off`; every vertex within 24 m of a piece, pool or level vertex has R = 0; drawn = V3D-12's drawn where R = 0 |
| U203 | slope: on the mixed and alpine fixtures, the drawn step between 4-neighbours ≤ 16,000 mm (76°) and R alone changes it by at most 10,000 mm |
| U204 | relief: drawn = map(B) + R within 1 mm and Hc = B + R·1000/kq exactly; at k 0.4 and 1 the control equals on every vertex whose 3 × 3 has R = 0 |
| U205 | placement against own copy (accept, size, kind, proto, frame, priority); overlap order-free (the list equals for 1, 3 and 16 bands, and with squares visited in reverse); every exclusion of 5.2; density at w = 1000 on a 4 km² flat-rock fixture 391 ± 10 % before overlap; XZ, yaw and kind the same at k 0.4 and 1 |
| U206 | prototypes: FNV-1a 64 of every LOD's vertex bytes for seed 42 recorded; caps of 5.1; closed; no triangle of area < 1e−6; radius ≤ 1, height ≤ 1.2 |
| U207 | give way: on a fixture with one crag, trees, cover and boulders inside its footprint are dropped and outside kept; far set equal to near; `vr` a subset of `flat` |
| U208 | `rock_surface` on a box crag; step 0.59 m climbs, 0.61 m blocks; slide along X then Z; fly never blocked; flat camera above rock |
| U209 | options, refusals, status and bench texts of 6; `--look-v3d12 mountains` |
| U210 | shading: on two fixtures under the snow line whose drawn base at k 0.4 is 20° and 30° (world tan 0.910 and 1.443, 42.3° and 55.3°), ledge vertices have snow ≥ 128 and riser vertices rock ≥ 128, at k 0.4 and 1; darkening bytes against own copy; no darkening under snow |
| U211 | height calibration: the alpine fixture at k 0.4 with `HEIGHT_CAL_PM` 1000 against the same fixture with every height above sea set to fdiv(400·B, 1000) (world elevation layer likewise) at k 1 with `HEIGHT_CAL_PM` 400: gd within ±1, rk, w_st, w_g and Lv within ±15 per mille on every cell or vertex (slope quantisation only), R within ±100 mm, the rock list's kinds and positions equal except candidates whose accept or kind test lies within 1 % of its threshold |

### 8.2 Terrain check (`gdext-terrain-check`; inside existing detail runs, adds ≤ 20 s on `linux-gcc-debug`)

| Id | Check |
| --- | --- |
| T138 | rock relief, w512 (seed 49): 288 fine vertices, at least 96 with R ≠ 0, equal the check's own drawn height (4.4) and Terrain3D's `get_height` within 1 cm |
| T139 | water: the run's water mesh, ribbon and stone buffers hash equal to a `--look-v3d12 mountains` run of the same world; **T114 to T137 pass unchanged** in their existing runs, with rock on |
| T140 | rock nodes: per filled near cell and far tile, the count and order of rocks equal the check's own list; none with an exclusion of 5.2; LOD node ranges and shadow settings as 5.4 |
| T141 | given way: of 5,000 tree trunks of every tier and 5,000 cover instances near rock, none inside a footprint; no boulder centre inside a crag or band |
| T142 | relief 0.4: the same rock list (XZ, yaw, size, kind) as at 1; every rock's Y equals 5.2's on the drawn ground; T110 restated: control and colour equal at 0.6 and 1 on vertices whose 3 × 3 has R = 0 |
| T143 | status, bench, refusals; `--look-v3d12 mountains` gives V3D-12's field, control and colour hashes |
| T144 | **coverage at the target**: w512 (seed 49) at `--relief 0.4`, the coverage of 6 recomputed by the check: at least 200 cells with rk ≥ 500 (fewer: the check fails naming the world as unfit), strata ≥ **650** per mille, gullies ≥ **800** per mille; equal to the status line. The same numbers are the bench's pass line on seed 42 at 1024. At relief 1 printed, not checked |

Earlier checks that change with intent: U57 and U149's field hash (only when the fixture has rock weight; else equal), T110 (restated in T142), T45 and T47 (trees and boulders give way), T117 (passes unchanged: rock never reaches water).

### 8.3 Screenshots and judgements (engineer, Xvfb, seed 42 at 1024, `--hud off`, 1600 × 900; each at `--relief 0.4` and `1`, and each also with `--look-v3d12 mountains` as "before"; to `~/.cache/the-unmapped/out/v3d13/`)

Judged at 0.4 (the target); the relief 1 shots only show that nothing breaks. Poses are rules, cells chosen at k 0.4 and kept at 1; ties go to the smaller row, then the smaller column. P is `peak_view`'s peak cell (V3D-04 9.1).

| Pose | Rule | A judge must see |
| --- | --- | --- |
| `peak-1km` | from P, the first of the 16 directions clockwise from 210° whose point 1,000 m out has a clear line from 20 m above its ground to P's top (field sampled every 8 m); camera there at 20 m, heading to P, pitch to P's top | ridges and gullies on the flanks, crags on the skyline, snow on ledges with dark risers; no smooth cone. **Metric:** the skyline over P's width (topmost non-sky pixel per column) has at least 3 × as many slope sign changes as before |
| `face-50` | the land cell within 3 km of P with the most crags and bands in its 64 m square; camera 50 m from its centre along its aspect, 1.7 m above ground, heading to it | jointed, tilted blocks leaning one way; ledges and risers in the ground; no smeared texture; no gap under a rock, no rock floating or cut by the ground's corners |
| `face-2` | the same cell's nearest crag; camera 4 m from its footprint along its aspect, 1.7 m, heading to it, pitch +10 | a rock face at arm's length: fractured facets, joints, crisp texture; the base sits in the ground |
| `ledges` | the cell within 5 km of P with `snow_line` ≥ 200, 18° ≤ gd ≤ 35° at k 0.4 (gd 104 to 224) and w ≥ 800, nearest P; camera 60 m down its aspect, 20 m up, heading to it | snow on the ledges and rock tops, bare dark risers, darker gullies |
| `range-20` | V3D-10's P-mountain start (568, 392), 20 m, heading to P | compare with `mountain-k0.6.png`: the range reads as rock with form, trees standing between crags on the lower slopes |
| `stream` | `--at-water stream --pitch -15` | identical to before within 1 % of pixels (no rock within 24 m of water) |
| `town` | the settlement pad nearest P, `--above 40 --pitch -25` | no rock on the pad or its apron |

**Roughness metric** (bench, printed): over the 512 m square around `face-50`'s cell, the share of fine vertices whose drawn slope differs from the 64 m-window mean slope by more than 15°; must be ≥ 20 % and ≥ 3 × before at k 0.4; at k 1 printed and ≥ before.

### 8.4 Headset checklist (Paul, one session per part)

| Id | Part | Check |
| --- | --- | --- |
| HM1 | 13a | from the foothills and from 1 km, the mountains read as ridged and gullied rock with snow on ledges, at relief 0.4 |
| HM2 | 13a | walking on a rocky slope: ledges and gully walls underfoot; no stair-step artefacts or flicker |
| HM3 | 13a | streams, rivers, lakes and towns exactly as before |
| HM4 | 13b | crags at 2 m, 50 m and 1 km: rock with form, blocky enough (Q-V3D-13-1); no popping at LOD switches |
| HM5 | 13b | no tree inside rock; no rock in water or on a town |
| HM6 | 13c | stepping onto low rock and being stopped by tall rock feels right (Q-V3D-13-2); `UNMAPPED-VR` p99 ≤ 11.1 ms at `range-20` |

Round cap: one session per part; defects go to V3D-13a.

## 9. Invariants

1. The world file is opened read-only; nothing in `worldgen/`, `tools/`, `game/data/`, `extern/`, the schema or a golden file changes.
2. With `--look-v3d12 mountains` every field, control, colour, placement and water byte is V3D-12's.
3. R = 0 within 24 m of every channel, ribbon, pool and water-level vertex and on every lake or sea quad; the water model, its meshes, stones and levels are byte-identical with rock on and off; levels never rise downstream (V3D-12 3.5, unchanged).
4. R = 0 where the pad factor is 0; no rock footprint meets a pad's apron, the water gap or ground at or below 2 m.
5. The field, R, the rock list and the prototypes are pure functions of (world, s, pads, seed, k), identical for any band split and thread count; the rock list's XZ, yaw, size and kind do not depend on k.
6. Every rock, tree, cover instance, boulder and marker stands on `ground_drawn` or `ground_height` of the field Terrain3D draws; no plant stands inside a rock footprint.
7. Control values keep V3D-06 invariant 6.
8. Where-rules read world slopes and heights through c(x) only; shape rules read gd only (3). Wherever strata weight is above 0 a riser is at least 6 m across (Lv ≤ 1000 − 6000·gdv·1000/(320·hs), unclamped below gdv 554).

## 10. Determinism notes

R, the gates, τ_w, placement, priorities, exclusions and the give-way decisions are integer (wrapping `uint64` hashes, `int64` products, `fdiv`, `isqrt64`); the rock list is a sorted vector, never an unordered container. Prototype meshes and footprints use float with + − × ÷ and `sqrt` only, from integer inputs, in fixed order, under the project's `-ffp-contract=off` and `/fp:precise`: the same on every run and compiler. The drawn conversion (mm to metres, `Relief::map`) is V3D-11's. Rendering-only floats (dither, triplanar, snow edge) never feed placement. The viewer is outside the world-file contract; reproducibility from the seed is what is required and tested (U201, U205, U206).

## 11. To verify (engineer, first)

| Id | Assumed | If false |
| --- | --- | --- |
| W89 (**first**) | at the target (k 0.4) on seed 42 at 1024 and on w512 seed 49, coverage strata ≥ 650 and gullies ≥ 800 per mille (6, T144); read with the deciles before any other 13a work | move the gates' lower points down, w_st's start and full points by up to 4° each (not below 8° and 14°), w_g's by up to 3° (not below 5°), and record the values here; still short: report the deciles to the lead; never lower the coverage numbers without the lead |
| W85 | a per-fragment dither on 4 to 8 rock shaders costs under 0.2 ms at `vr` | per-node switches with fade, as boulders |
| W86 | merged near meshes build in under 2 ms per cell on a worker and attach within the node budget (V3D-10 11.3) | split LOD 0 into its own lazy step |
| W87 | where the clipmap samples the 16 m grid (beyond about 1.5 km) the 16 m strata do not alias into stripes | raise `ST_STEP_MM` to 24 m (the field is one for all distances, so it cannot fade with the camera) |
| W88 | snow on ledges at `SNOW_HOLD_*` as they are reads as ref1 | tune the holds on Hc only |

## 12. Questions for Paul (interim reading = the recommendation)

| Id | Question | Recommendation |
| --- | --- | --- |
| Q-V3D-13-1 | How blocky: jointed, angular blocks (ref2, ref3) or weathered, rounded masses (ref1's lower rocks)? | jointed blocks with chamfered edges, all tilted on one dip per world, between ref2 and ref3; the cut and chamfer ranges of 5.1 move it either way |
| Q-V3D-13-2 | May crags be walked onto, and do tall ones block? | yes: step onto rock up to 0.6 m, tall faces block and you slide along; flying passes over |
| Q-V3D-13-3 | Snow on ledges and rock tops above the snow line? | yes, as 4.6 and 5.6; steep faces stay bare |
| Q-V3D-13-4 | Rock meshes: generated in code, CC0 scans or AI-generated? | generated in code (5.1): one dip per world, no licence, exact LODs, any number of variants. Fallback for close range: CC0 scans already vetted in `docs/reviews/v3d-model-sources-cc0.md` (Poly Haven boulders already in `game/assets/vegetation/`; Yughues' "Free Photogrammetric Rock" and "Rock Cluster", OpenGameArt, label CC0); check per asset: the licence label on its own page recorded in the credits, triangles ≤ the caps of 5.1 after reduction, a closed mesh, a ground line, no baked light. AI-generated: allowed by policy but messy topology and unclear scale; not recommended |
| Q-V3D-13-6 | Rock on steep ground outside the mountains (river bluffs, steep heath)? | yes, at 30 % of the mountain's weight |

Q-V3D-13-5 (r1: do rock forms keep their size at relief below 1?) is settled by the height decision: forms keep their drawn size (3), and once worlds are lower the default relief is 1, where the question does not arise.

## 13. Asks of the generator (for the lead; not assumed here)

1. A geology or rock-type layer (for example hard crystalline, layered sedimentary, volcanic), per region or cell, so that blockiness, dip and colour follow the land instead of one seeded dip per world.
2. The mountain height change, decided by Paul on 2026-12-07 (`proposals.md`): land heights scaled linearly to 40 % of today's, the generator's rules that read height rescaled with them; the lead session's work, not yet merged. What the viewer does when it lands: 15. The lead should give the viewer a way to tell lowered worlds from today's (a `meta` key with the height scale, or the generator version that lowered them) for `HEIGHT_CAL_PM`.

## 14. Open items

1. Passes: crags may fall on a pass's cells; keeping them off needs the viewer to read table `pass` (P1-01). Interim: none.
2. 13c's walking rule is the first collision-like rule in the viewer; the game's runtime will need a real one (proposals entry for the lead).
3. Ridge crests are sharpened only by knobs and crags; a crest-aware term (from curvature of the 16 m field) is left for a round after Paul's first session.
4. `proposals.md` entries for 13 (asks) and 14.2 are for the lead to add; this spec writes no other file.

## 15. When worlds carry the lower heights

Done in the change that lands the generator's 40 % heights (or the viewer change right after it), not in 13a to 13c:

1. **`HEIGHT_CAL_PM` = 400** for lowered world files, 1000 for older ones, read from the world (13 item 2). This stage's where-constants then follow by c(x): s_t 224, 457 → 90, 183; band choice 457 → 183; E floor 200 → 80 dm.
2. **The earlier viewer constants calibrated on today's world slopes or heights take the same c(x)**, so that colour and placement keep the preview Paul approved: V3D-04 `SNOW_HOLD_FULL_G` 457 → 183, `SNOW_HOLD_NONE_G` 627 → 251, `ROCK_BAND_DM` 450 → 180; V3D-06 9's rock_f ramp, 224 to 320 in g units → 90 to 128; and every other comparison of world slope g or g_f or of world elevation in metres in `gdext/src/terrain/` (V3D-02 4.1's slope readers, cover's slope and reed edge, tree and boulder slope limits; a grep for `g >=`, `g <`, `g_f` and `_DM` lists them). Temperature, snow line and biomes come from the world's layers, rescaled by the generator: nothing to do. Drawn-side constants (w_st, w_g, `ST_*`, `GUL_*`, `KN_*`, h_c, every size) never change.
3. **`--relief` returns to 1**: `vr_view.sh` stops adding `--relief 0.4`. At k = 1 Bd = B, Hc = B + R and `world_equiv` = drawn, so the relief branches are no-ops; they stay only for `--relief` ≠ 1 as a preview option and go when that option goes (for the lead to decide).
4. Today's world files stay viewable at `HEIGHT_CAL_PM` 1000 and relief 0.4 with the same look.
5. Re-run T144 and the bench's coverage line on a lowered seed 42 at 1024; they must match today's at k 0.4 within U211's tolerances.

## Revision notes

- r1 (2026-12-07): first draft.
- r2 (2026-12-07), after Paul's decision (linear 40 %, height rules rescaled) and the lead's review (r1's ledges and gullies barely showed at relief 0.4): the 40 % shape is the design target, with its slope table (3); one rule for which slope each gate reads (where: world slope through c(x) and `HEIGHT_CAL_PM`; shape: drawn gd; colour: Hc); strata with a fixed 6 m riser width instead of a fixed ledge share (`ST_RISER_MM`, `ST_LEDGE_MIN_PM`, `ST_LEDGE_MAX_PM` replace `ST_LEDGE_PM`), with the arithmetic at 10°, 20°, 30° drawn; gates w_st (68, 116, 381, 554) and w_g (45, 86); h_c reads gd; 4.6's example, U199, U210, the `ledges` pose and the roughness metric restated for the target; coverage line and deciles in the bench and status, check T144, test U211, to-verify W89 (first); invariant 8; Q-V3D-13-5 settled; 13 item 2 updated; new section 15.
- r3 (2026-12-07), part 13a as built (viewer engineer). **W89:** coverage passes with r2's gates, no fallback: seed 42 at 1024, relief 0.4: 81,127 cells with rk >= 500, strata 965 per mille, gullies 984, drawn-slope deciles 23 25 27 29 32 34 37 41 45 deg (relief 1: strata 413, gullies 996); w512 (seed 49) at 0.4: 35,817 cells, strata 853, gullies 995, deciles 25 29 32 36 40 44 48 52 57. **Changes:** (1) gullies blended over the two fixed `DIR16` frames either side of the aspect (`gully_frames`: the nearest frame by dot product, its neighbour on the aspect's side, weights from the two cross products, continuous): r2's rotation by each vertex's own aspect turns world coordinates about the origin, so on a curved slope vertices 4 m apart read the noise up to a wavelength apart, and the first pictures showed spikes; (2) three tuning rounds on the pictures: knobs {1800, 900}, gullies 9000, warp 9000; (3) `ledge_share` rounds to the nearest (the floor left the riser at gdv 56 57 mm short, outside U199's 50); U199's continuity bound reads (1000 − E)/(1000 − Lv) + 2 mm at the band edge (the riser's own slope over 1 mm); (4) `gate_g` is one-sided (0 at 45, 1000 from 86 on, no upper ramp); (5) the water gap of pieces other than channels is max(`GAP_MM`, 16 s · 1.415 + 8 m) (98.6 m at s 4), because the ribbons and the white sheet read the drawn ground through Terrain3D's LOD 1 to 4 surfaces (V3D-12 r3 B, `lod_surface`), whose lattice reaches 16 s from the vertex; level boxes are kept per level tile; (6) status and bench texts say `permille` (ASCII only); (7) `world_equiv` follows `ground_height`'s triangle (exactly the old reader where R = 0); (8) the existing detail checks run with `--look-v3d12 mountains`, T143 compares that run's field hashes with recorded V3D-12 values, T142 compares control and colour with a rock-off copy of the same band; (9) U203 checks the 16 m drawn step at 0.4 only (the fixture's base alone steps 11 m at k 1), U210 checks riser rock at 80 % on the 20 deg base (a_t 600 leaves some 8 m risers under snow) and 95 % on the 30 deg base, at 0.4. **Judgement** (pictures `~/.cache/the-unmapped/out/v3d13/a/final/`): the cone is gone at every distance and snow lies on ledges with bare risers (HM1 in part), but the strata dominate: from the foothills the range reads as regular terraces, and gullies and spurs are faint; a following round should vary the step (a second strata frequency or a step height drawn per band) and strengthen gullies against strata, which the three rounds here did not reach.
