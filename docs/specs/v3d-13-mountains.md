# V3D-13 Mountains: rock with form

Status: **r11, fissures round 2 (4.8) and boulder tone; r10: parts 13b round 3 (placed rock as broken terrain, 5.0b), 13c (ground kinds and rock shading) and 13k (fissures, 4.8) merged** (2026-12-07). Thirteenth stage of the 3D terrain viewer track, on top of V3D-01 to V3D-12 as built ("V3D-0n m" refers to their sections). It answers Paul's headset verdict on mountains: too big, and they "read as pretty much large flat textures"; they must become "much rougher and more interesting". The size is decided: land heights scaled **linearly to 40 %** of today's, with the generator's rules that read height rescaled with them (`proposals.md`, "Mountain height: Paul's decision, 40 %" and "the height rules scale with it", 2026-12-07). That is the lead session's generator change, not yet merged and not this stage; until it lands the viewer previews it with `--relief 0.4` (the default of `gdext/tools/vr_view.sh`). This stage is the roughness, tuned for the 40 % shape (3).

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
| **13c** | r5, brought forward before 13b: ground kinds (4.7), rock shading with seams, joints and cracks (4.8), relief on gentle rock (4.6); later: walking on and against rock (5.8), scree below crags (5.9), the quality cuts of 8 tuned on the bench | the ground first (Paul's verdict on 13a); walking needs B in place and touches the VR rig |

## 3. The central choice

| Means | At 2 m | At 50 m | At 1 km | Cost |
| --- | --- | --- | --- | --- |
| A: field layer at 4 m | ground under foot tilts into ledges and gully walls | ledges, gullies, spurs | gullies and spurs (wavelengths ≥ 160 m) and the strata (beds of 6 to 43 m, r4) as broken bands of light and shade; past about 1.5 km the clipmap samples the 16 m grid (V3D-06 3.2), so forms under 32 m vanish there | 0 frame time (same vertex count); load +25 % on rock vertices |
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

**Strata ledges (r4: irregular, tilted, broken).** r3's single 16 m step on bedding parallel to the base read, at the target, as a stack of even level terraces (a ziggurat). r4 keeps the step's shape (a ledge, then a riser 6 m across) and takes away every regularity: the beds differ in thickness and a third have no riser, the bedding dips 8° to 20° and is warped, so bands cross a face obliquely and never follow the contours round a hill, ledges start and stop, and gullies cut them.

*Dip and warp.* One dip per world from h_d = mix64(seed ^ `STRATA_KEY`): direction q = h_d >> 60, (dx, dz) = `DIR16[q]`; dip_pm = `ST_DIP_LO_PM` **141** + (h_d & 0xFFFFFFFF) mod (`ST_DIP_SPAN_PM` **224** + 1) (tan 8° to tan 20°).

```
sigma = Bd + fdiv(dip_pm * (dx * X_mm + dz * Z_mm), 1024 * 1000)
           + fdiv(ST_WARP_MM[0] * noise_octave(patch_key(seed, 21), 640, X_m, Z_m)
                + ST_WARP_MM[1] * noise_octave(patch_key(seed, 26), 416, X_m, Z_m), 32768)      ST_WARP_MM {16000, 8000}
```

*Beds.* The bedding height sigma is cut into blocks of `ST_BLOCK_MM` **128,000** mm, block j = fdiv(sigma, 128000), each of eight beds. For bed k (0 to 7) of block j: h_k = mix64(mix64(seed ^ `BEDS_KEY` ^ j·0x9E3779B97F4A7C15) + k + 1) (wrapping uint64), q_k = h_k mod 1000, weight w_k = 100 + 900·q_k²/10⁶, weak when (h_k >> 32) mod `ST_WEAK_IN` **3** = 0. The beds start at s_0 = 0 and s_{k+1} = 6000·(k + 1) + 80000·(w_0 + .. + w_k) / (w_0 + .. + w_7), so s_8 = 128,000, every bed is at least `ST_BED_MIN_MM` 6 m and the mean is 16 m. Measured over 512 blocks (seeds 0 and 42): 7.5 to 43 m, about 2.5 % over 30 m and 9 % under 9 m, 32 to 33 % weak. A vertex's bed is the k with s_k ≤ sigma − 128000 j < s_{k+1}: thickness h = s_{k+1} − s_k, u = sigma − 128000 j − s_k. `make_rock_plan` caches blocks −256 to 255 (sigma within ±32.8 km); others are computed on demand by the same function.

*The rise across the beds.* p = gdv − fdiv(⌊320·dip_pm/1000⌋·(dx·ax + dz·az), 1024²): the uphill rise of sigma on a face of drawn base gdv falling along (ax, az), in V3D-02's units (320 = 45°). On a face that falls the way the beds rise (a dip slope) p is small and the face shows no strata (smooth slabs); on the opposite face (a scarp) p is larger and the beds closer.

*The step of one bed.* E = max(`ST_LEDGE_RISE_PM` **150**, 1000 − `ST_RISE_MAX_MM` **13600**·1000/h): a riser rises at most 13.6 m, and a thick bed's ledge takes the rest (a sloping bench, not a level shelf). Lv = max(clamp(1000 − round(`ST_RISER_MM` 6000·max(0, p)·1000 / (320 h)), 350, 950), E + 100), uL = h·Lv/1000, rise = fdiv(h E, 1000):

```
T(u)   = u <= uL ? fdiv(u * E, Lv) : rise + fdiv((u - uL) * (h - rise), h - uL)       T(0) = 0, T(h) = h
d_bed  = weak ? 0 : T(u) - u                                                           (<= 0; 0 at both bed edges)
C      = fdiv(16000 * (Lv16(p) - 150), 2000)        Lv16 = Lv of a 16 m bed (r3's ledge_share): r3's mean offset, continuous in p
```

d_bed is 0 at every bed edge whatever the beds' thickness or weakness, so the surface has no step between beds; C depends only on p, so it is continuous.

*Ledges that start and stop.* ls = ls_n · fade / 1000, with

```
n      = fdiv(2 noise_octave(patch_key(seed, 27), 160, X_m, Z_m) + noise_octave(patch_key(seed, 28), 64, X_m, Z_m), 3)
ls_n   = clamp((n - LEDGE_T0) * 1000 / (LEDGE_T1 - LEDGE_T0), 0, 1000)                   LEDGE_T0 -4000, LEDGE_T1 2000
fade   = clamp((c_0 - LEDGE_GUL_LO) * 1000 / LEDGE_GUL_SPAN, 0, 1000)                     LEDGE_GUL_LO -26000, SPAN 14000
d_st   = fdiv(ls * (d_bed + C), 1000)
w_st   = min(gate(gdv; 68, 116, 381, 554), gate_p(p))      gate_p: 0 to 45, 1000 from 86 (8 and 15 deg)
```

(ls = 0 where w_st = 0.) A ledge runs 50 to 250 m along the noise and dies out; gully floors (c_0 the first gully octave below) carry none, so gullies cut through the bands. On seed 42 at 1024 (relief 0.4) about half the strata-eligible rock cells carry a ledge (6, T144); on the alpine fixture 51 % of strata vertices have ls = 0 (U212).

Riser for the shading (4.6): `riser` = not weak and u > uL.

**Gullies** (anisotropic, long down the fall line):

```
a = fdiv(-az * Xd + ax * Zd, 1024) + 2^20;  b = fdiv(fdiv(ax * Xd + az * Zd, 1024), GUL_STRETCH) + 2^20   (both >= 0)
c_i = 2 |noise_octave(patch_key(seed, 22 + i), GUL_LAMBDA_DM[i], a, b)| - 32768      (V floors, rounded spurs)
gul = fdiv(GUL_AMP_MM[0] c_0 + GUL_AMP_MM[1] c_1, 32768)
w_g = gate(gdv; 45, 86, 2000, 2000)         0 below 8 deg drawn, full from 15 deg
```

`GUL_LAMBDA_DM` {**1600**, **560**}, `GUL_AMP_MM` {**16000**, **4000**}, `GUL_STRETCH` **6** (r4; r3: {960, 400}, {9000, 2500}, 4): gullies 160 m apart and up to 16 m deep (the ±12 m clamp of R bounds them where the slope allows), running about 1 km down the fall line, as visible as the ledges at 1 km. The noise is read in the two `DIR16` frames either side of the aspect and blended by angle (r3, 8 below).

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
- **Darkening** (colour map, after `macro_rgb`, land bases only, not where the final overlay is snow with blend ≥ 128): dk = w·(`GUL_DARK` **110** (r4; r3: 60)·max(0, −c_0)/32768·w_g/1000 + `RISER_DARK` **28**·[riser]·w_st/1000·ls/1000)/1000; byte = (byte·(255 − dk) + 127)/255. Gully floors darken by up to 43 %, risers by up to 11 % where the ledge is full. Bands come from the geometry, not from colour stripes (Q-V3D-04-6).
- Terrain3D's projection on steep faces stays on (V3D-07 7.2). r5: one shader override, the generated shader with one insertion (4.8); nothing else of Terrain3D's shader changes.

**Gentle rock (r5, the bare summit dome).** r4 gates strata at gdv ≥ 68 (12° drawn) and p ≥ 45, gullies at gdv ≥ 45 (8°); a summit dome at relief 0.4 is under 8° drawn over most of its top, so it carried knobs only (±2.7 m at 64 and 24 m) and read as one smooth surface (Paul's shot 2, `--at 367 379`). On gentle rock the bedding cuts the surface at the dip (8° to 20°), so the beds outcrop as low tilted slab steps (cuestas) 30 to 300 m apart; r5 draws them. With w_lo = 1000 − gate_g(gdv) (1000 up to 8°, 0 from 15°):

```
w_st' = max(w_st, w_lo * DOME_ST_PM / 1000)        DOME_ST_PM 700: scarps up to about 9 m
w_g'  = max(w_g,  w_lo * DOME_GUL_PM / 1000)       DOME_GUL_PM 500: grooves up to about 8 m
kn'   = kn * (1000 + w_lo * DOME_KN_PM / 1000) / 1000     DOME_KN_PM 1000
```

w_st', w_g' and kn' replace w_st, w_g and kn in R, the riser flag and the darkening. The ledge strength ls runs where w_st' > 0. The coverage line and T144 keep r4's gates (they measure faces, not domes).

### 4.7 Ground kinds (r5, part 13c; r6 shares and soft boundaries; r7 scree texture, small scree, tone colours; control map, integer)

Paul's verdict on 13a (headset, 2026-12-07): from afar good; up on the rock "one consistent texture for much too long". r5 makes the ground change kind within tens of metres and again at 100 to 300 m, from the 13a layer's own fields. It runs in `control_at` at fine vertex v when the rock layer is on, the vertex's RockParts has w_k ≥ `KIND_W_MIN` **150** (r7: w_k, below), r4's base ≤ 10, and the snow overlay does not hold the vertex (overlay 12 with blend ≥ 128 is left as is). Elsewhere the control is r4's byte for byte. Textures are the repository's (r5, r6); r7 adds one, scree (below).

**r7: what r6 left (lead's review of `~/.cache/the-unmapped/out/v3d13/c2/r4/`, pictures `~/.cache/the-unmapped/out/v3d13/c3/`).** (1) Scree read as a flat sheet: tongues 60 m wide of `gray_rocks` under the alpine tint, dimmed to 280, like asphalt from 17 m and a pale blank on the dome. (2) The brown and pale tones kept their own hues (r6 scaled all three channels alike), so rock_face read as a rust patch and rock_08 as a beige one on Rock030's grey. (3) Steep walls and gully sides did not change: the kinds ran only where the relief's weight w > 0, and w is 0 within 24 m (40 m to full) of every water piece's reach, plus 74.6 m of LOD slack around ribbons; mountain gullies carry streams, so whole gullies and their walls (pose p3) had w = 0 and r4's control. Terrain3D's projection only changes the UVs on faces over 45°, not the texture, and the 4.6 darkening does not gate the kinds. (4) The teeth on the dome's tone boundary had two causes: r6's jitter J was a bedding distance (up to 1.9 m of n10 at 10 m wavelength), which is 38 m of plan where |∇σ| is 0.05, so the boundary wandered by more than its own blend width every few vertices; and where the coverage κ is partial, three shares (r4's base and two tones) compete for two slots, and the drawn tone flipped at the boundary while the colour scale (taken over all shares) under-corrected the drawn texture. (5) r6's `blend_sharpness` 0.2 for the whole terrain visibly softened biome edges (steppe against grassland at a field edge: the crisp, relief-following boundary of 0.5 became a cross-fade; `~/.cache/the-unmapped/out/v3d13/c3/nm/`).

**r7: the kinds' weight.** w_k = rk · pad · τ_k, τ_k = min(L_wet, τ_p with `KIND_GAP_MM` **11000** and `KIND_GAP_RAMP_MM` **8000** and no ribbon LOD slack (reach = the piece's half width; the slack guards the drawn ground, the kinds change only textures)). w_k ≥ w; `rock_at` forms the parts wherever w_k > 0, with R and w those of w alone (R and the field are unchanged; within 24 m of water R stays 0). Water reads and writes the ground to reach + 9 m, so the kinds never touch a vertex water uses; T139 (water bytes) is unchanged. The coverage ramp `KIND_W_FULL` is **350** (r6 450).

**r7: scree.** Its own texture slot **17** (`SCREE_ID`; Poly Haven `rocks_ground_01`, CC0, 2k, 2 m wide, drawn at 2.5 m: loose angular stones and grit, roughness map mean 0.77, so no sheen), tinted like rock 11 (map colour and tint of id 11), colour scale 1000: scree takes the colour of the rock around it. Slot 17 is a texture only, no ground type: it is only ever the overlay (when scree is the larger share it becomes the overlay and the other id the base), so cover, the macro colour and the darkening, which read the base, never see it. Smaller and broken: the gully-floor term is ramp((−c_0 − `GULLY_LOOSE_C0` **23500**)·1000/**5000**)·w_g/1000 (r6 22000, 8000), and q_L is multiplied by brk = ramp((2 n9 + n5)/3, `SCREE_BREAK_T0` **−4000**, `SCREE_BREAK_SPAN` **6000**) (n9, n5: noise at 9 m and 5 m, `patch_key` 33 and 34), so a tongue is a chain of patches with rock between. Measured (U217, the ridge fixture): runs of scree across the fall line median 8 m, p95 28 m, p99 48 m.

**r7: tones.** Each tone's colour scale is per channel, `TONE_RGB_PM` (red, green, blue per mille): 11 {1000, 1000, 1000}, 15 {480, 530, 600}, 16 {600, 780, 1000}: grey, a grey of about Rock030's lightness, a grey-brown (from the textures' sRGB means: Rock030 r/b 1.14, rock_08 1.40, rock_face 1.96). Each bed carries a lightness L = `BED_LIGHT_MIN` **800** + (h >> 20) mod 201 per mille, blended with the nearer neighbour's over `BED_LIGHT_SOFT_MM` **4000** of plan, times 1000 − `LIGHT_NOISE_PM` **120** + 120·((2 n12 + n10)/3 + 32768)/65536, so a tone patch is itself lighter and darker by bed and by place. The jitter is a plan distance: J = ((`JITTER_PLAN_MM` **7000**·n12 + **1500**·n10)/1000)·γ/32768 mm of bedding (γ = min(|∇σ|, 2000) per mille).

**r7: colour scale from the drawn pair.** After base and overlay are chosen, the colour map's scale per channel is ((1000 − o)·f(base) + o·f(overlay))/1000, o the overlay's drawn share, f(id) = F(id) for an id only the kinds write, and 1000 − κ·(1000 − F(id))/1000 for an id that is also r4's base or overlay, with F the tone's `TONE_RGB_PM`·L/1000, the patch's `LICHEN_DIM_PM` or `TURF_DIM_PM`, else 1000. So a drawn texture always meets its own scale (also where κ is partial, near water and at the coverage's edge), and the scale is 1000 at κ = 0 (continuous at the coverage's edge). `SCREE_DIM_PM` and `SCREE_FLOOR_BYTE` are gone.

**r7: blend sharpness.** Terrain3D's `blend_sharpness` stays 0.5 everywhere. The rock shader patch (4.8) replaces three lines of the generated shader (each found exactly once, else no patch and the status names the anchor): a field `unm_sharp` in Terrain3D's `material` struct, its construction in `fragment()` with fma(60, mix(blend_sharpness, `KIND_BLEND_SHARPNESS` **0.1**, s), 4), s the bilinear share of ids 11, 15, 16 and 17 over the pixel's four control words (continuous across cell edges, since on an edge only its two vertices weigh), and `accumulate_material`'s sharpness, which reads it. Rock boundaries blend with an exponent of 10, every other boundary keeps Terrain3D's 34. With `--rock-shading off` there is no patch and every boundary is drawn at 0.5.

**r6: why r5 failed (pictures `~/.cache/the-unmapped/out/v3d13/c/r6/`).** Terrain3D (v1.1.0 `main.glsl`) samples at each of a pixel's four vertices only that vertex's base (when blend < 255) and overlay (when blend > 0), and weights each sample by (bilinear weight + the id's interpolated weight + the texture's height)^34 (blend sharpness 0.5). r5 picked one kind per vertex from inputs that change from vertex to vertex (the slope ramp of Hc, which flips between ledge and riser every 4 m; the riser, weak-bed and talus flags; a 0 to 250 noise added to every loose share), so 42 % of its rock vertices had blend < 255 (r4: 8 %) and r4's alpine base (texture 9, tinted to the pale alpine colour) showed through at each such vertex as a lone spot shaped by the bilinear weights: the white diamonds. The large off-white area was rock 15 (`rock_08`) as a whole patch: its roughness map averages 0.52 (Rock030 0.69), so with its light albedo it reads as a white sheen; and the hard zigzag edges came from one id per vertex, whose boundary Terrain3D draws along the vertex grid. Also, base == overlay at blend 255 is drawn black (neither slot is sampled).

**r6: shares.** Every kind is now a share of the vertex (per mille, summing to 1000), from fields that are smooth over several vertices; the two largest are written as base and overlay with blend = 255·(overlay share)/(sum of the two) (a second share under `PAIR_MIN_PM` **40** is dropped; when r4's base is one of the two it stays the base). So a boundary between two kinds is a run of vertices holding both, the blend follows the field across them, and Terrain3D's height blend draws it along the textures' own relief, not the vertex grid. The shares, in order:

- snow S = r4's snow blend (overlay 12, blend < 128);
- coverage κ = ramp(w, `KIND_W_MIN`, `KIND_W_FULL` **450**); of the rest R = 1000 − S, U = R·(1000 − κ) goes to r4's base and overlay in r4's proportion (so at κ = 0 the control is r4's), K = R − U to the kinds;
- scree Q = K·q_L (r7: id 17; the floor term and brk above): loose share L = max(gully floor ramp((−c_0 − 22000)·1000/8000)·w_g'/1000; `WEAK_LOOSE` **380** on a weak bed; `FOOT_LOOSE` **900** in the talus band [uL − `TALUS_MM` **4000**, uL] of a bed that is not weak, gated by ramp(min(w_st', ls), 300, 300)) + 250·n24/32768, clamped 0..1000; the weak-bed and talus terms are bands of bedding read in plan (distance in bedding / |∇σ|): ramped over `BAND_SOFT_MM` **6000** at their edges and faded out where the band is narrower than `BAND_MIN_MM` **8000** (full from `BAND_FULL_MM` **16000**), so no band is a lone row of vertices on a wall; q_L = ramp(L, `LOOSE_T0` **350**, `LOOSE_T1` **650**)·(1000 − sn), sn the bilinear share of the vertex's coarse corners with the snow overlay;
- patch P = (K − Q)·p_z, id 7 (lichen) or 8 (turf): t = (4 n96 + n24)/5, shift = `LEDGE_PATCH_SHIFT` **4000**·min(w_st', ls)/1000, lichen = ramp(t, 6000 − shift, 8000), turf = ramp(−t, 8000 − shift, 8000), p_z = max(lichen, turf)·gentle·(1000 − sn), gentle = 1000 − ramp(g, `GENTLE_G0` **208**, `GENTLE_G1` **288**) on the cells' world slope g (bilinear);
- rock T = K − Q − P in tones. **Tone groups**: in each 128 m block of beds, runs of beds at least `TONE_MIN_MM` **16000** of bedding thick (a thinner last run joins the one before), each with the tone and angle of its first bed's hash h: (h >> 40) mod 20 → 11 below 8, 15 below 14, else 16; neighbouring runs of one tone merge. The group is read at σ + J, J = ((1500 + 1500 γ)·n12 + (400 + 1200 γ)·n10)/32768 mm, γ = min(|∇σ|, 2) (n10: noise at 10 m, `patch_key` 32), and the tone blends with the group across the nearer boundary over `TONE_SOFT_MM` **9000** of plan (share 500 at the boundary); where n96 > `KIND_SWAP_T` the tone steps to the next (11 → 15 → 16 → 11), blended over ±`KIND_SWAP_SOFT` **6000**. |∇σ| (per mille, at least 50) is that of the drawn base slope against the aspect plus the dip.

Kind (status and tests): with K ≥ 500, the largest of Q, P and T (scree, lichen or turf, rock); else none.

**Colour (r6; replaced in r7 by the scale from the drawn pair above).** The colour map is scaled by (S + U + Q·max(`SCREE_DIM_PM` **280**, 1000·`SCREE_FLOOR_BYTE` **72**/(mean of the vertex's r, g, b)) (texture 9 carries the pale alpine tint: at 520 scree still read off-white; the floor keeps scree on dark ground from reading black) + P·(`LICHEN_DIM_PM` **560** or `TURF_DIM_PM` **640**) + the tones' shares·(1000; `PALE_DIM_PM` **600** for 15; `BROWN_DIM_PM` **850** for 16))/1000 per mille; it is 1000 at κ = 0, so it is continuous at the coverage's edge. The macro colour and the darkening of 4.6 test r4's base, not the written one. With the ground kinds on, texture 15's roughness modifier is `PALE_ROUGHNESS_MOD` **0.3**; r6 set the material's `blend_sharpness` to 0.2 for the whole terrain (r7: per pixel on rock only, above). Every rule is integer but the roughness; the result is a pure function of (world, s, pads, seed, k). Cover reads the written base: on vertices where two kinds meet with neither r4's base, the base is a kind and cover takes none there.

**Texture rotation.** Control bits 10 to 13 (Terrain3D's UV angle, 16 steps) on these vertices where κ ≥ 500: the tone group's angle ((h >> 48) mod 16) for every kind (r6: one angle per group, so it changes only where the tone does, not along a lattice), and the same texture is turned differently from group to group and its repeat grid never lines up over a dome (Paul's shot 2). Bits 10 to 13 stay 0 everywhere else.

### 4.8 Rock shading in the shader (r5: seams, joints, cracks)

Paul (2026-12-07, through the lead): fissures and seams to break up the rock close up. One insertion into the shader Terrain3D generates, made at run time (`gdext/src/terrain/rock_shader.hpp`, `.cpp`: the text and the patch, plain C++; installed as Terrain3D's shader override after every material feature change). It runs per pixel before the normal map is formed, only where the pixel's solid-rock weight (ids 11, 15, 16; the largest over the four control corners) is above 0.01, so never on scree, soil, turf or snow:

| Feature | Rule | Fades |
| --- | --- | --- |
| **seams** | dark lines along the bedding: σ_s = y + dip·(d · xz) + 2.5 m·noise(xz / 40 m), the world's own dip and direction (4.3), lines at multiples of 6 m of which a hash drops 40 % (spacing 6 to 24 m, mostly 6 to 18); each line broken by noise along strike (about a third gaps); 0.07 to 0.45 m wide, the width varying along the line, the line wobbling by up to 0.5 m, albedo × 0.45 at the centre, a groove in the normal | 60 to 180 m |
| **joints** | a crossing set of vertical planes across the strike, 9 m apart, present between two seams only where a hash of (seam, joint) cell allows (half), so the rock reads as blocks; 0.08 m wide, albedo × 0.55 | 50 to 150 m |
| **cracks** | ridged gradient noise at 1.6 m and 0.5 m, triplanar on the drawn normal, lines under 3 to 6 cm, albedo × 0.65 | 12 to 35 m |

**Fissures (r9, Paul 2026-12-07: "larger cracks in the texture of the terrain itself", refs 2 and 4; r11, round 2).** r9's network (three warped plane sets of 3 to 5 m with per-block presence) read, in Paul's words, as ruler-straight black pen strokes with wide soft smears where a plane lay near the surface, barely showed at several poses, read as a fine net from 131 m and cost 2 to 3.5 ms of GPU time in stereo. r11 replaces it; it runs in the same insertion on the same solid-rock weight (full above 0.8, none below 0.25):

- **Sets.** Four sets of planes in 3D: two **major** sets, across the strike (vertical, mean spacing 15 m) and the bedding (12 m), drawn to 420 m (`FISSURE_FAR_FADE` 250 to 420 m); two **minor** sets, along the strike (vertical, 4.5 m) and a vertical diagonal (5.5 m), drawn to 90 m (`FISSURE_NEAR_FADE` 50 to 90 m). Each plane sits at a hashed place in its band (0.15 to 0.85 of the spacing). From afar only the major sets run: a few large joints, not a net.
- **Wander.** Each set's planes are displaced along their normal by noise of the position within the plane: ±4 m at 40 m and ±0.9 m at 9 m (major) or ±2 m and ±0.6 m (minor), ±0.25 m (minor 0.2 m) at 2.2 m, and for the minor sets within 25 m also ±0.05 m at 0.6 m; so no stretch of a trace is straight for more than about 2 to 3 m. A trace steps sideways (up to ±8 % of the spacing) where it crosses a block boundary of another set (the minor sets step at the major ones, the bedding set at the set across the strike, that one at 30 m bands of the bedding).
- **No smears.** The noise comes with its analytic derivatives, so the warped planes' gradient G is known per pixel; the distance to a plane is measured along the surface (divided by the length of G projected on the drawn normal), so a trace has its stated width whatever the angle, and a set fades out where that projected length is under 0.6 to 0.8 of |G| (the surface within about 37 to 53° of parallel to the local plane): a missing crack rather than a smear.
- **Look.** Half-width per plane and block boundary by a hash (major 0.04 to 0.22 m, minor 0.02 to 0.12 m), × 0.6 to 1.4 by a fine noise along the trace, × the strength. Strength varies along a trace by a smooth noise (40 m for the major sets, 9 m for the minor ones) with a per-plane offset, and the trace pinches out where it falls to zero (about 30 % of the length of the major sets, 20 to 25 % of the minor ones). Profile: a darkened groove 1.3 × the half-width + 3 cm (albedo × 0.5 at most, ambient occlusion × 0.55) whose slope perturbs the normal, a dark core (albedo × 0.55 more at most) only where the half-width passes 3 to 12 cm, with a crisp edge, and a worn lip on one side, about 0.6 × the groove wide, at albedo × 1.12. Thin traces are drawn at 60 % strength; lines narrower than a pixel keep their width and lose strength in proportion.
- **Joints.** With the fissures on, r5's joints (4.8 table) are not drawn: their straight vertical lines were the remaining ruler strokes, and the major set across the strike takes their place.
- **Cost.** One small texture replaces the procedural noise: 256 × 256 RGBA float, tileable over 64 gradient cells, holding a gradient noise, its two derivatives and an independent smooth value (`fissure_noise_texels`; shader parameter `unm_fis_noise`, linear filter, sampled at level 0). A set costs three texture reads (four for a near minor set), four integer hashes and some 80 operations; beyond 90 m only the two major sets run, beyond 420 m and off solid rock nothing.
- **Option.** `--rock-fissures on|off` (default on; refusal `--rock-fissures <v>: on or off`): off removes the fissures (and brings r5's joints back) for headset comparison; the water's bytes are the same either way (T139).

**Fissures round 3 (r12, Paul 2026-12-08 on round 2: "the cracks are nice but they are too thin and light, should be deeper and maybe leverage bumpmapping to make it look like they are into the terrain").** Round 2's traces read as black hairlines with no width or depth, some nearly straight like scratches, and on a lowland outcrop one long uniform line read as a drawn line or a cable. r12 keeps r11's four sets, wander, steps, angle fade and noise texture, and changes width, profile, density and the blocks; where the r11 items above (Look in particular) disagree, this paragraph rules. No geometry changes: the terrain mesh and the water's bytes are as with `--rock-fissures off`.

- **Width.** Half-width per plane and block boundary by a hash h: major `FISSURE_MAJOR_HALF_WIDTH` 0.10 to 0.40 m (full width 0.2 to 0.8 m), minor `FISSURE_MINOR_HALF_WIDTH` 0.025 to 0.10 m (0.05 to 0.2 m), mixed by h², × 0.7 to 1.3 by a fine noise along the trace, × the strength squared, so a trace tapers to a hairline where it pinches out: hairlines only as a crack's faint tail. On gentle ground (drawn normal within about 20° of up; none from 25°) a major trace is × 0.6 wide and pinches out by the 9 m noise instead of the 40 m one: short pieces that meet the minor sets in a small network, never one isolated long line.
- **Groove profile.** A trough of depth D = `FISSURE_DEPTH` × the half-width (major 1.6, minor 1.2) with a floor of 0.25 × the half-width and two walls sloping in; within 30 m each wall's edge is chipped by a noise at 0.3 m (± 30 % of the half-width, per side). The walls' slope goes into the normal, so one wall is lit and the other shaded by the sun's direction; the floor keeps the surface normal. The darkening is occlusion by depth, not flat black: albedo × (1 − c (0.35 + 0.65 (z/D)^0.8)), z the visible depth, c 0.55 for narrow traces rising to 0.8 at a half-width of 0.3 m (a wide trace's floor at about 0.2 of the rock's albedo); ambient occlusion × (1 − 0.6 of the same). A worn lip on both sides, 0.35 × the half-width + 2 cm wide, at albedo × 1.14, its normal rolling into the groove.
- **Parallax.** One analytic step, no texture marching: in the trace's cross-section the eye's ray (per view, so the two eyes differ) enters at the pixel and runs down at the across-trace slope of the view direction (clamped to ±2.5) until it meets a wall or the floor; the pixel shows what it meets, with that wall's slope and depth. So the wall facing the eye widens, the other narrows and the floor shifts as the head moves. Full to 20 m, none beyond 40 m (`FISSURE_PARALLAX_FADE`), and only where the half-width spans 2 to 5 pixels or more.
- **Sub-pixel.** A groove narrower than a pixel is drawn one pixel wide with its darkening scaled by its coverage, and its slope only where it spans 1 to 3 pixels or more, so nothing shimmers.
- **Block relief.** On either side of a major plane the two blocks differ: tone × 1 ± 8 % and a tilt of the normal of up to about 3° in the plane's own axes, each by a hash of the block. Weighted by how much nearer the pixel is to its nearest plane than to the next (full when it is 0.35 of the spacing nearer, none midway between two planes, so there is no edge without a crack) and by the trace's strength there.
- **More of them.** Spacing major 13 and 11 m (was 15 and 12), minor 4 and 5 m (was 4.5 and 5.5); the shares present: major 0.78 and 0.72 (was 0.7 and 0.65), minor 0.88 and 0.84 (was 0.8 and 0.75). Steep solid rock at 5 to 60 m always shows some; from 131 m the summit dome shows a few large joints of the major sets (no net).
- **Cost.** At most +0.7 ms GPU in stereo on the mountain path over `--rock-fissures off`, measured by alternating off and on runs (at least three each).

Status: `rock shading: seams, joints, cracks, fissures`, or with `--rock-fissures off` `rock shading: seams, joints, cracks`.

Line widths are widened to at least one pixel (`fwidth`) and their strength scaled down by the same factor, so they never shimmer. The groove normal comes from the screen derivatives of the line profile (surface gradient). The darkening multiplies Terrain3D's accumulated albedo; ambient occlusion takes the same factor at half strength. `--rock-shading off` installs no override (Terrain3D's generated shader as before); `--look-v3d12 mountains` implies it. When the generated shader lacks an anchor of the patch, no override is installed and the status says so.

Status: `rock shading: seams, joints, cracks, fissures` (r9; `rock shading: seams, joints, cracks` with `--rock-fissures off`, r11) or `rock shading: off` or `rock shading: off (anchor missing: <anchor>)`. `ground kinds: <rock> rock, <scree> scree, <lichen> lichen, <turf> turf vertices` (counts of vertices whose kind rule ran).

### 4.9 Ground relief in the shader (r13: mid-scale normals, fine normal strength)

Paul (2026-12-08): "are we using normal maps to sell the terrain roughness? ... that might make the flat part of the terrain work better." Each ground texture carries its own normal map (V3D-07 3.3, `pack_normal`), repeating every 1.5 to 20 m, and the mesh has a vertex every 4 m (fine band) or more; nothing carries relief between the two, so gentle ground reads as a smooth sheet with a fine grain. r13 adds a second insertion to the shader override of 4.8 and sets the textures' normal strength. It changes no geometry: the terrain mesh, the walking heights, the field, control and colour maps and the water's bytes are the same with it on and off (T139). Rendering only, floating point, never hashed.

**Mid-scale relief.** One tileable field, a texture made in C++ at start-up (`ground_relief_texels`, `gdext/src/terrain/ground_relief.hpp`, `.cpp`; shader parameter `unm_gr_tex`, RGBA8, 512 × 512, 16 noise cells a side, trilinear with mipmaps, repeat). Its height h (in noise cells) is gradient noise at 1, 2 and 4 cycles a cell (amplitudes 1, 0.5, 0.25) plus a ridge term 0.6·(0.35 − √(n² + 0.01)) of a fourth noise at 0.75 cycles a cell (low ridges with rounded hollows between), each octave tileable over the 16 cells. The texture stores h's gradient (scaled so its root mean square length is 1; R and G, ±3) and a cavity c = h − h blurred over about 0.4 cell, scaled to unit deviation (B, ±2.5). The shader samples it twice in world space (x, z of the pixel; no view direction, so both eyes see the same ground):

| Field | Feature wavelength (one cell) | Repeat | Turned | RMS slope at full strength |
| --- | --- | --- | --- | --- |
| A, bumps and hollows | `RELIEF_WAVELENGTH_M` 5.9 m | 94.4 m | 37° | `RELIEF_SLOPE` 0.32 |
| B, swells and low ridges | 25.3 m | 404.8 m | −71° | 0.20 |

The two wavelengths are not commensurate (ratio 4.29), each field has its own offset from the seed, and the turn between them keeps either grid from lining up. The gradient (A and B summed, each × its slope × the pixel's strength × its fade) is a gradient of height in metres over the horizontal plane; it is projected on the drawn normal and subtracted from the accumulated normal in the tangent frame, as the seams of 4.8 are, divided by the accumulated `normal_map_depth` so that item 2 below does not scale it. The cavity darkens hollows: occ = `RELIEF_OCC` (0.6 A, 0.4 B)·fade·strength·clamp(−c, 0, 1.5); albedo × (1 − 0.12·occ), ambient occlusion × (1 − 0.30·occ).

- **Strength per ground texture** (`RELIEF_STRENGTH_PM`, per mille by texture id, bilinear over the pixel's four control words with their blend): strong on rock, scree and bare ground (9, 10, 11, 15, 16, 17: 1000; 7 and 8, the stony heath and moor textures: 650), medium on mud and forest floor (2, 3: 600; 4, 5: 550) and the dry steppe (6: 450), weak on grass (1: 350) and sand (14: 300), none on snow (12) and water (13). The unknown id 0: 500.
- **Slope gate.** The field lies in the horizontal plane, so it fades on steep faces: × smoothstep(0.55, 0.80) of the drawn normal's y (full to 37°, none from 57°); steep rock has the fissures of 4.8.
- **Distance.** Each field fades by the pixel's footprint (the larger screen derivative of the world position, metres): A from 1.2 to 2.4 m, B from 5 to 12 m, so a field fades at two to five pixels a wavelength and never aliases; the mipmaps average the gradient where it is still drawn. At 1.7 m eye height A carries to some 40 to 60 m along the ground and B to a few hundred metres; from 150 m above (footprint about 0.15 m) both are drawn in full below the camera.

**Fine normal strength.** Terrain3D's per-texture `normal_depth` (r4: 1.0 for every slot) is set by slot (`ground_normal_depth`; at most 1.5, no plastic or wet look): 1.0 for Grass004 (1), coast_land_rocks_01 (7), coast_sand_rocks_02 (8), Snow006 (12) and the generated tiles (0, 13); 1.2 for mud_forest, brown_mud_03 and brown_mud_02 (3 to 5) and the rocks Rock030, rock_08, rock_face and rocks_ground_01 (11, 15 to 17); 1.25 for forest_leaves_03 (2); 1.3 for gray_rocks (9) and dry_ground_01 (10); 1.4 for grass_ground (6, steppe) and coast_sand_01 (14). Round 1 (r13, RMS slopes 0.16 and 0.10) was too faint to see at 30 m and 150 m; round 2 doubled them.

**Option.** `--ground-relief on|off` (default on; refusal `--ground-relief <v>: on or off`): off draws neither the relief nor the new normal depths (every slot 1.0), for comparison. With `--look-v3d12 mountains` or the generated textures it is off. The relief needs no rock: when `--rock-shading off` (or `--rock-relief off`) the override holds the relief alone. Status: `ground relief: on` or `ground relief: off`. The insertion has its own mark (`// UNMAPPED V3D-13 ground relief`, twice: functions and pixel code); T145 counts both marks.

**Tests.** U226 (`gdext/tests/ground_relief_test.cpp`): the strength table, the normal depths, the field texture (RMS gradient 1, tileable, gradient agrees with the stored height) and the insertion (twice marked, removable back to the generated text, no view term, alone without the rock's). The headless terrain check: with `--ground-relief off` the water's bytes and the field, control and colour hashes equal the run with it on (T139); with `--rock-shading off` T145 finds the relief alone in the override.

**Cost.** At most +0.5 ms GPU in stereo on the mountain path and on a lowland walk over `--ground-relief off`, measured by alternating off and on runs (at least three each): two texture reads and some 40 operations a pixel.

### 4.10 Trees on mountains and the snow line (r14; 4.10.3 r15)

Paul (headset, 2026-12-08, shot `out/vr/shots/20261208-130808-05.png`, pose `--at 490 493 --heading 324 --above 32.7 --pitch -9`): "the mountains are too barren, we should probably have more trees going up the mountains, becoming sparse and less common maybe for the top 1/4 of the mountain and have the snow come down a bit further as well, right now we have trees on the flatter spots going up the mountain but in real mountains you would see them up to a certain angle and height as well."

**Why the slopes were bare.** V3D-02 6.4 admits a cell only when its rock (V3D-02 4.1, from the world slope g of the 16 m cells) is below 128, i.e. a world slope under about 40°, which at `--relief 0.4` is about 19° drawn: every mountain slope steeper than that had no tree, only the "flatter spots". On top of it the density follows the world's biome and timber: the upper half of seed 42's mountains is alpine, heath and moor ground with timber 1 to 38 of 255 (measured on mountain cells, quarters of relative height: alpine 3 %, 50 %, 87 %; timber 71, 38, 4, 1), so even the admitted cells carried few trees. Snow was the coarse V3D-04 4.3 line (the world's temperature at −1 °C to −3 °C), a contour of the climate, with only the slope hold of V3D-06 9.

The rules below are viewer rules: the world file is unchanged, nothing reads a new layer and `worldgen/` is not touched. They are integer but the candidate's slope (float, the drawn field, as the V3D-11 foot). `alpine.hpp`, `.cpp` (in `unmapped_terrain_core`), tests U240 to U248 (`gdext/tests/alpine_test.cpp`).

**4.10.1 The mountain frame** (per coarse cell, at load, from the world elevation E in dm, sea and lake floors at 0): summit S = the largest E within `ALP_WINDOW` **96** cells each way (1.5 km), foot F = the smallest, each then averaged over `ALP_SMOOTH` **24** cells each way; relative height t = (E − F)·1000/(S − F); gate m = ramp(S − F, `ALP_H0_DM` **6000**, `ALP_H1_DM` **10000**) (240 to 400 m drawn at 0.4) × ramp(t, `ALP_BODY_T0` **80**, `ALP_BODY_T1` **220**), so a plain beside a mountain keeps V3D-11's rules; shelter = (mean E over 6 cells each way − E)·1000/`ALP_SHELTER_DM` **120**, clamped ±1000 (hollows positive, ridges negative); north = the uphill gradient towards +Z over two cells ·1000/`ALP_NORTH_DM` **200**, clamped 0..1000. Read bilinearly at any point (`alpine_at`). Height is therefore per mountain, relative to its own foot and summit, and the same at every relief k (drawn heights are linear in world heights above the sea).

**4.10.2 Trees up the slopes, thinning to a tree line.** The line wanders: t_eff = t + `ALP_WANDER_NOISE` **70**·n/32768 (value noise of 288 m, `patch_key` 61) − `ALP_WANDER_SHELTER` **90**·shelter/1000 + `ALP_WANDER_NORTH` **60**·north/1000: lower on exposed ridges and north (cold) aspects, higher in hollows and gullies, never a contour.

| Factor | Rule |
| --- | --- |
| height (trees) | 1000 up to t_eff `ALP_THIN_T0` **500**; falling to `ALP_SPARSE_PM` **300** at `ALP_SPARSE_T` **750** (the top quarter begins); over the sparse belt 750 to `ALP_TREE_LINE_T` **900** falling to 0 and more and more only where sheltered (× (1 − u + u·clamp(300 + shelter, 0, 1000)/1000), u the place in the belt); 0 above |
| height (shrubs, heath, tufts) | the same at t_eff − `ALP_SHRUB_LIFT` **60** and less bound to shelter |
| slope (drawn, at the trunk) | the steeper of the trunk's triangle and the central differences 3 m each way; 1000 up to 32° (`ALP_SLOPE_FULL` 625), 0 from 45° (`ALP_SLOPE_NONE` 1000); shrubs to 49° (1150) |
| density | on a cell with gate m: trees at least `ALP_TREE_Q8` **655** (100 a hectare) × m × `ALP_TYPE_PM`[type] (steppe 300, marsh and fen 600, heath and moor 800, waste 0, others 1000), shrubs at least `ALP_SHRUB_Q8` 197; the cell's own V3D-02 density where higher |
| keep | each candidate (not reeds) is kept when its draw mix64(h ^ `ALP_KEEP_KEY`) mod 1000 < keep, keep = height × slope on a cell V3D-11 refused (rock ≥ 128), and ((1000 − m)·1000 + m·height × slope)/1000 on one it admitted |
| bare ground | a candidate is left out where the drawn fine control at its nearest vertex is at least `ALP_BARE_PM` **600** rock (11, 15, 16), scree (17) or snow (12) over its two drawn ids (snow counted double, since a partial snow blend already reads as snow): no tree on a scree fan, bare slab, snow or a cliff the control draws as rock |
| water | unchanged: V3D-12 4.3's filter and the water cells (gully floors with water carry none) |
| scale | × (1000 − `ALP_STUNT_PM` **450**·ramp(t_eff, `ALP_STUNT_T0` 600, 900)/1000), blended by m: stunted toward the line |
| species | an instance on a cell with m ≥ `ALP_CLASS_GATE` 300 carries 1 + t_eff (`Instance::alpine`): place class M (montane conifers) from t_eff 250, A (alpine: fir, spruce, small pine) from 450, and from 750 (the belt) the stunted row: small pine 430, young spruce 300, dead pine 130, dead fir 60, standing dead tree 80 (dead ones count as natural dead). All from the existing 74 models |

Everything else of V3D-02 6.4 (positions, jitter, the rock footprints' margins, the thin draw, the tiers, the near cells) is unchanged, so the near tier, the far tier and the pick agree as before.

**4.10.3 Leaf litter under groups of trees (r15).** Paul (headset, 2026-12-08, pose `--at 410 394 --heading 5 --above 2.3 --pitch -15`): "the floor is leaves but there are almost no trees in this area ... you could have patches of leaves around some of the more dense trees on the mountain breaking out to rock further from the trees or maybe better if it is grass or something like that where its not rock." r14 wrote a forest-floor share wherever the rule could grow trees (min(1000, `ALP_SOIL_GAIN` 3000 × m × height × slope/10⁶)), which is close to 1000 over whole flanks whether trees stand there or not. r15 changes the soil rule; the trees are unchanged:

1. **The ground of r13 first.** The fine control (4.6, 4.7) is built without any soil: rock, ledges, fissures, scree and the ground kinds' turf and lichen (4.7) are drawn as before 4.10.
2. **The trees read the old share, not the ground.** A mountain candidate's bare-ground reading (4.10.2) discounts the rock of the drawn control by r14's share, now called the soil eligibility: bare = (rock × (1000 − eligibility)/1000 + scree) of the two drawn ids, snow counted double as before. So the tree set is the one r14 placed (to the drawn slope at the candidate instead of at the nearest vertex), while the rock under a lone tree stays drawn.
3. **Litter from the placed trees.** After the far tier is placed, every tree candidate (kinds 0 and 1, before the far tier's thinning, so the near tier's full set) that took the mountain class (`Instance::alpine` > 0) adds `LIT_KERNEL_PM` 1000 × (1 − d/r) at the fine vertices within r = `LIT_RADIUS_M` **8 m** × its scale. The sum S is broken by value noise (λ `LIT_LAMBDA_M` 10 m and 3 m, weights 2:1, `patch_key` 63 and 64) of amplitude `LIT_NOISE` **600** and gives litter = ramp(S + noise, `LIT_S0` **1000**, `LIT_S1` **2000**): a lone tree (S at most 1000 at its trunk) gets no patch or a small one where the noise lifts it, two or three trees within a few metres a broken patch, a stand a floor whose edge frays out to the ground beneath.
4. **Not on bare or wet ground.** The share is gated by the mountain (× min(1, m/`LIT_GATE_M` 300)), taken off faces by the vertex's drawn slope from 55° to 75° (as r14) and off hollows and gully floors: × (1 − ramp(hollow, `LIT_HOLLOW_MM0` 250 mm, `LIT_HOLLOW_MM1` 700 mm)), hollow = the mean of the drawn heights `LIT_HOLLOW_M` 8 m away in the four directions less the vertex's. It takes its share only from the pale alpine base (9), rock (11, 15, 16), heath and moor (7, 8: lichen and turf): never from scree (17), snow (the overlay at blend ≥ 128), water or other ground; the two largest shares are drawn (`insert_soil`). Where it is drawn over a coarse cell whose base is not forest floor, the colour map is scaled by `ALP_SOIL_RGB_PM` {860, 880, 780} × its drawn share (as r14).
5. Written into the fine control and colour maps before the import (`apply_mountain_litter`, `detail.hpp`); the trees keep their own copy of the control without it. Log: `mountain litter: <trees> trees, <v> of <m> vertices near them (<f> at least half), densest at cell <x> <y>, <ms> ms`. Not drawn with `--veg-whole-map` or without trees.

Tests: U246 (r15) the eligibility, the bare reading with its discount, the litter rule (a lone tree, a group, a hollow, a face), and `insert_soil` (scree and snow untouched); U248 the litter sums and `apply_mountain_litter` on the cone: patches under a group, rock away from it, none in a gully.

**4.10.4 The snow line comes lower.** `SNOW_LOWER_PM` **100**: the snow line comes down by a tenth of each mountain's height (S − F) as a first step (Paul may want more: one constant). Each cell's temperature for the V3D-04 4.3 line (and the alpine snow of V3D-02 4.1) is lowered by the lapse of 6.5 °C per km (the world's `climate.lapse_c_per_km`) over m × (S − F) × (`SNOW_LOWER_PM` + `SNOW_NORTH_PM` **40**·north/1000 + `SNOW_SHELTER_PM` **40**·shelter/1000)/1000, so it is lower on shaded aspects and in hollows and higher on ridges. At the fine vertex, where the snow overlay is drawn, its blend is shifted by `SNOW_HOLLOW_SHIFT` **70**·clamp(curvature/`SNOW_HOLLOW_MM` 1500 mm) (curvature: the mean of the four neighbours less the vertex, Hc) and by `SNOW_PATCH_SHIFT` **90**·n24/32768 (value noise of 24 m, `patch_key` 62), most at the line's lower edge (blend near 128; a third elsewhere), so the edge runs into gullies and hollows and breaks into patches; and it falls to none on drawn faces from 45° to 50° (`SNOW_DRAWN_FULL` 1000, `SNOW_DRAWN_NONE` 1192) on top of V3D-06's hold.

**4.10.5 Dead trees on their ground line (r15).** Paul (headset, 2026-12-08, pose `--at 324 705 --heading 330 --above 1.2 --pitch 9`): dead trees float "with only the tips of their roots touching the ground ... they need to be sunk so that the roots are just visible and the trunks are into the ground". Measured in that stand (instances within 120 m, `--foot-report`, the models' LOD 0 bark in slices): the floaters are the Quadra3D trees (`qd_dead_blighted_1`, `_2`, slot 20; `qd_dead_natural_1`, `_2`, slot 19), whose stilt roots reach 0.30 to 0.32 model units under the trunk (the model is scaled to its slot's height, 12 m, by 4.8 and 7.4: 1.4 to 2.3 m drawn), and `yg_dead_oak_1` (slot 21), whose trunk ends 1.85 units (1.6 m drawn) above its root tips. V3D-11's root test (headset feedback 3, L) finds no line in them, so they stood on the tips. Their manifest rows carry `ground_line_cm` (cm above the lowest bark point **at the slot's size**, as V3D-11 defines it): `qd_dead_natural_1` 180, `_natural_2` 145, `_blighted_1` 275, `_blighted_2` 300, `yg_dead_oak_1` 215, a little under the top of the root flare, so the trunk's foot is in the ground and the upper 0.2 to 0.4 m of the roots show. `settle_foot` buries the line's ring at or under the drawn ground at every point of it, so the downhill side is covered on a slope. LOD 0 and LOD 1 share the transform (LOD 1's roots end higher, inside the ground) and the impostor's foot (the model's y = 0) is now under the ground; the key's range becomes 0 to 400 cm. Not changed: `lp_dead_pine_*` keep the derived line (72 and 44 cm, sunk 0.7 m), and `lp_dead_birch_*`, `yg_dead_oak_2` and the stumps have no stilts and stand on their trunk's foot (sink 0.05 to 0.13 m). `make_manifest.py` writes the key from the asset list.

**Option and status.** `--tree-line on|off` (default on; refusal `--tree-line <v>: on or off`): off is V3D-11's placement and V3D-06's snow and control exactly. Status (and log): `mountain trees by height quarter (foot to summit): q1, q2, q3, q4 (mountain cells N)`, the far tier's trees on cells with m ≥ 500 by quarter of t, with `; tree line off` when off (counted on the same frame).

**Tests.** U240 the frame (a cone: foot, summit, gate, shelter, north; a flat world has none), U241 the slope rule (32° and 45°), U242 the height rule (monotone, sparse top quarter, sheltered above exposed, shrubs higher, stunting), U243 the wandering line, U244 placement on the cone (per height band, more trees up the slopes, few in the top quarter, none past 45°, on water, on a scree quadrant of the control or above the line), U245 the snow line (a tenth of the height, more snow cells, hollows hold more, none past 50°, patchy edge), U246 the soil eligibility, the bare-ground reading and the litter rule (r15), U247 class and species by relative height, U248 the litter on the cone (r15); U249 the dead trees' ground lines (4.10.5). The terrain check's water hash (T139) is unchanged with the rule on and off.

**Cost.** Added triangles on the mountain path at most about 0.5 M in stereo (trees through the existing LODs and impostors), measured with the GPU time by alternating `--tree-line off` and `on` runs.

## 5. B: placed rock (plain C++ `gdext/src/terrain/crags.hpp`, `.cpp`; scene `terrain_preview_crags.cpp`)

### 5.0 r5: coverage, not accents (the lead, after Paul's 13a session and the references)

Paul on 13a in the headset: fine from a distance; up close "one consistent texture for much too long"; more small features, more big boulders, and (second message) more fissures and seams. In ref2 to ref4 steep ground is **built from rock pieces**: angular, jointed blocks and slabs 3 to 30 m across that overlap and intersect, with sharp creases, dark gaps between them and a broken skyline. r5 changes the weight of 5.1 to 5.4; where 5.1 to 5.6 below disagree, this section rules.

1. **Coverage.** On rock ground (w of 4.3 > 0) with a drawn base slope gd ≥ 185 (30°) placed rock covers most of the surface: aim 60 to 80 % of the ground seen from a walker's eye (ref3), measured in plan as the share of steep rock points under a footprint (bench line `rock coverage`). gd 116 to 185 (20° to 30°): scattered outcrops and clusters (a ramp of the acceptance). Ridges and summits (as built: the world ground at the target relief above the mean of its four neighbours 48 m away by more than 1.5 m, or 96 m away by more than 3 m; not on snow) take crags at 800 per mille whatever the slope, also on the wider rock ground of item 7, with taller pieces that break the skyline. Snow-held ground (snow line times the drawn-slope hold of 5.0 item 6, at least 128) below 30° takes a quarter of the acceptance.
2. **Three size classes, three grids** (each square keyed as 5.2, accepted against w and gd):
   - **Crags** (large class, grid `CRAG_GRID_M` **11** m): clusters of 2 to 5 jointed blocks 5 to 22 m wide (as built; depth at most 18 m), stepped up the slope along the bedding, side blocks along the contour with joints of 0.15 to 0.6 m between them. A block's height is its corners' ground spread plus an exposure of 0.15 to 0.5 of its depth times a slope factor (0.25 on gentle ground to 1 from 30°; more on ridges), so its upslope side is buried and its downslope face stands as a riser.
   - **Boulders** (medium class, grid **20** m): clusters of 1 to 4 blocks 3 to 12 m at riser feet, on benches and in gully floors (rock_at's parts), some on the slopes below rock faces, thinly on the 30 % off-mountain rock (w carries it). Tumbled: their own tilt, not the bedding's.
   - **Small pieces** (small class, grid **6** m, LOD 0 only, to `SMALL_END` **110** m): 1 to 3 slabs, steps and broken blocks 0.5 to 3 m, so that within any 20 m of walking on rock something sticks out of the ground.
3. **Form.** At least 12 prototypes over the three classes (as built: 6 large, 4 medium, 4 small), each an assembly of convex pieces cut from a box by 3 to 6 planes with chamfered edges: **real fissures as geometry** (a crossing joint set: vertical clefts 2 to 5 % of the block wide through the whole or half the block; stepped seams along the bedding: horizontal splits whose upper part is set back), dark inside by **baked ambient occlusion** in the vertex colour (rays against the prototype's own pieces and the ground plane). Large blocks lean on the world's bedding (the up axis is the bedding normal of 4.3's dip, which this stage reads and never changes). Variety per instance: yaw (contour-aligned plus jitter, or free for boulders), stretch 0.7 to 1.4 per axis. Neighbouring blocks leave narrow dark gaps rather than merging.
4. **Seat.** Every block sinks 0.12 of its height + 0.3 m below the lowest ground under its bottom corners, so no gap shows on a slope; the shader darkens the first metre above the instance's base (contact).
5. **Instancing instead of merged meshes** (replaces 5.4's merged `ArrayMesh` nodes): one `MultiMeshInstance3D` per (chunk, prototype, LOD): LOD 0 per 256 m chunk (as built to 200 m; the small pieces, made per chunk with it, to 110 m) and LOD 1 per 512 m chunk to 600 m (as built, thinned from 1,200 m for the vr budget: the mountain path's GPU time quadrupled with LOD 1 to 1,200 m) each made while the camera is within its range; LOD 2 (one coarse hull per prototype) per 1,024 m tile from 600 m to the far end (`--crag-far-end`, default 6,000 `flat`, 4,000 `vr`), the large class and the medium pieces of 6 m or more, made at load, no shadows; LOD 1 casts shadows at quality flat only. Each instance switches LOD at its own distance with the dither of V3D-08's `lod_fade_glsl`, so a node's box never decides a switch. Instance data: transform, colour (rgb: the tint of 5.6, a: the snow weight), custom (base height, size). Memory is the instance buffers (80 bytes an instance), not merged vertices.
6. **Material** as 5.6 (triplanar rock of id 11 with its normal, tinted by the centre's rock id and the colour map, snow on up-facing parts by the cell's `snow_line` times the drawn-slope hold: full to 20°, none from 35°, since the ground's snow thins on the drawn steep), times the baked AO; the colour map is linearised before it multiplies the tint.
7. **Gives way** as 5.3 for trees, snags, shrubs and cover (the crag list joins `RockExclusion`); boulders are not dropped (as built). Water and pads (as built): crags need w > 0 at the centre; every piece's centre and bottom corners need the wider rock ground `crag_ground_w` > 0: the larger of rk and the ground's rock share, times the pad factor, outside the water gap with every reach at 24 m (ribbons included: their 98.6 m guards Terrain3D's LOD surfaces, which a piece does not touch), and drawn ground at least 2 m. l_wet is not applied to boulders and small pieces.
8. **Walking:** pieces are visual in 13b; the walker and camera stay on the ground (5.8 waits for 13c).

### 5.0a r6: bursty, varied rock (round 2, after Paul's headset verdict on r5)

Paul on r5 in the headset: "far too many and too regular ... the sameness of having it like this over all the mountains looks very alien ... bursty randomness: a tight collection geologically in one area, elsewhere much rounder, larger and more spread out." Cost of r5: own frame 3.1 to 10.7 ms, 35 to 50 ms main-thread stalls at jumps. Where 5.0 to 5.6 disagree with this section, it rules.

1. **Geology field** (`crag_geology(seed, X, Z)`, plain, keyed, k-free; no terrain input). **Districts**: the nearest of jittered sites on a 640 m grid (site at 10 to 90 % of its square), the look-up point warped by ±120 m of keyed value noise of 400 m wavelength, so districts are 300 to 1,200 m across with ragged edges. Each picks a **character** (per cent, as built: bare 18, boulder 18, buttress 22, pavement 12, jointed 13, scree 17) and a **density** (a quarter sparse, 0.1 to 0.35; the rest 0.7 to 1.6). **Pockets**: the nearest of jittered sites on a 96 m grid (40 to 150 m); each multiplies the density by 0.1 (a gap, 20 %), 0.5 (25 %), 1 (30 %) or 1.9 (a cluster, 25 %), and 22 % take another character than their district's. A pocket may hold an **A blob** (chance by character: jointed 50 %, buttress 12, scree 10, boulder and pavement 4, bare 0) of radius 14 to 38 m around its site.
2. **Families** and their weights by character (A, B, C, D, E): bare (0, .12, 0, .12, .04); boulder (0, 1, .15, .25, .2); buttress (0, .12, 1, .08, .45); pavement (0, .3, .1, 1, .12); jointed (0, .08, .7, .15, .45); scree (0, .25, .4, .1, 1). Inside an A blob A is 1 and the others × 0.3. F (bare ground) is what no family takes. Each family has its own keyed grid and gate; a square is accepted with P_f × weight × density × the rock and slope gates:
   - **A** jointed outcrop (grid 8 m; rk rock, w ≥ 150; any slope from 15°): 2 to 4 angular, tilted, fractured blocks 2 to 9 m;
   - **B** rounded boulders and tors (grid 22 m; the wider rock ground; × 0.5 above about 50°): one weathered rounded block 4 to 15 m (heavy tail), a fifth of them a tor of 2 to 3 stacked;
   - **C** masses (grid 30 m; rk rock; drawn slope ≥ 25° or a ridge; as built no riser rule, since 13a's risers are not k-free and T142 needs C k-free): one buttress (30 %, long axis down the fall line), slab (25 %) or wall 20 to 60 m long (heavy tail), plus 0 to 2 neighbour masses along its long axis; few joints, LOD 0 faces split at their centres; on a ridge the pocket decides: 45 % of pockets keep the ridge bare (× 0.1), the others carry taller masses (× 1.4) that break the skyline;
   - **D** slabs and pavement (grid 12 m; the wider rock ground; × 0.3 above 39°): 2 to 5 slabs 1 to 6 m, nearly flush;
   - **E** block fields (grid 14 m; rk rock; × 1 in gully floors, on risers and benches, × 0.6 elsewhere): 2 to 6 tumbled blocks 0.8 to 7 m (heavy tail), angular and some rounded;
   - **small** (grid 6 m, made per chunk on demand, near only): 1 to 3 pieces 0.4 to 2.4 m of the place's families.
   Off rk rock (the wider rock ground only) A, C and E are 0 and B and D × 0.35. Snow-held ground below 30° × 0.25 as 5.0.
3. **Amounts** (seed 42 at 1024, relief 0.4): placed rock covers 25 to 40 % of steep rock points overall, districts 0 to about 80 %; 20° to 30° 10 to 20 %. The status line `rock coverage` gives the share by family and the spread over districts (p10, p50, p90, max of the districts with 200 points or more). A further line `rock districts:` names the largest district of each character (its centre cell, coverage and points), for poses and the tour. As built on seed 42: 250 per mille steep, 195 at 20° to 30°, districts p10 62 to max 502.
4. **Distance.** Each piece is drawn to its own end, 55 × its size (to the LOD 1 end); pieces of 12 m or more (C and the largest B) go on as one hull per family to the far end. LOD 0 to 130 m, LOD 1 to 600 m. The fade is the per-instance dither of 5.0 item 5 with the instance's own end (custom w).
5. **Tone.** Each piece's texture weights (ids 11, 15, 16) are the shares of those ids in the imported control map (base and overlay by the blend) at nine points around it (± 0.4 of its size, at least 4 m), blended in the shader, so a piece takes the rock Terrain3D draws beneath it and changes id smoothly (`rock_variant` where the map is not kept); the colour map at its centre multiplies it as the ground's; a brightness jitter of ±6 %. The maps are copied for the rock before the import releases them (`crags_keep_maps`).
6. **Cost.** Instance buffers for near and mid chunks are made on a worker thread; the main thread makes and frees nodes within about 1 ms a frame (at least one). Bound at quality vr on the mountain path: 4.5 M triangles in view with rock (3.7 M without), draw calls within +10 %, no main-thread frame over 4 ms from rock streaming at a jump or a fast flight.
7. **Prototypes** (14): A 4 (tiered and split blocks with tilted joints and strong corner cuts), B 3 (lumpy icospheres, smooth normals, 320, 80 and 20 triangles), C 3 (buttress, wall, slab: two or three parts with one joint, stepped seams, sloped tops), D 2 (a cracked pavement plate, a tilted slab), E 2 (tumbled blocks). LOD 2 is one hull per family.

### 5.0b r7: broken terrain, not objects on terrain (round 3, after Paul's headset verdict on r6)

Paul on r6: timing fine and the far view reads as a mountain, but the pieces are "too boxy ... they stick up too far from the general outline of the mountain", "too high and large, lower flatter rounder would be better"; the jointed district on foot was best ("jut out but not so large ... broken terrain rather than big crates"); elsewhere "too aligned too regular and really too high, like ... a statue"; more texture variance, boulders unlike the ground. The lead's findings: rows and arcs (the grid and the contour-aligned chains show), the same prototype side by side, flat-faced prisms and smooth eggs, slabs as plates with a dark outline, a stipple at the fade, streaked texture on tall faces, pale older boulder models. Where 5.0 to 5.6 and 5.0a disagree with this section, it rules; 5.0a's geology field, families, amounts and cost bounds stay.

1. **Low profile.** A piece's *rise* is the height of its top above the drawn ground at its centre. Rises: mostly 0.3 to 2.5 m, a minority to 5 m; only C on ridges or the steepest ground (gd ≥ 300) may reach 7 m, and only on masses wide enough (as built: C rises 0.06 to 0.16 of its size, capped at 2.5 m or, for a fifth, 5 m; on ridges and gd ≥ 300 three in ten rise 0.1 to 0.2 of their size, capped at 7 m; small pieces at most 0.6 m). For every piece 8 m wide or more the rise is at most 0.22 of its width (the bound checked is a quarter). Every piece is **embedded**: its up axis is the ground normal tilted by the bedding (A, C, D) or by a free tumble of up to about 15° (B, E), and it is sunk so that its base lies below the drawn ground at nine footprint points by at least 0.15 m plus a tenth of its height; most of its volume is under the ground. A piece juts out as a ledge, step, rib or hump; no tower and no tor stack (r6's stacked B blocks go).
2. **No lines.** Each family square holds a cluster: a main piece at the square's jittered point, warped by keyed value noise (±35 % of the square at twice its wavelength), and 0 to 4 satellites at uniform angles (rejection sampling in a disc) at 0.35 (S0 + S) plus the reach times √u. Sizes are heavy-tailed (S = Smin + (Smax − Smin)·u³; C: u²), so neighbours differ by factors. As built, sizes and counts: A 1.5 to 8 m, 2 to 5 pieces; B 2 to 12 m, 1 or 2 to 3; C 8 to 28 m, 1 to 3; D 1.5 to 8 m, 2 to 5; E 0.8 to 5 m, 2 to 5; small 0.3 to 2 m, 1 to 3. Grids (m): A 8, B 15, C 12, D 12, E 14, small 6. Yaw: free (uniform) for B, D, E and small pieces; A and C follow the district's joint direction or its normal (two sets, 90° apart) with ±40° of jitter. No neighbour chains along a long axis. Within a cluster no prototype repeats (a stride through the family's prototypes), and the main pieces of squares side by side start from different prototypes (a colouring of the grid by gx + 2 gz). Test U221 (8.1) measures on the alpine fixture, for pieces of 1.5 m or more within each district, the nearest-neighbour direction against the local contour, the X axes against the contour, the spread of nearest-neighbour spacing and twin neighbours, with bounds that r6's placement fails (measured r6 and r7 values in its message).
3. **Shapes.** As built: `CRAG_PROTOS` **16** base prototypes (A 4, B 3, C 3, D 3, E 3) and per-instance variation in the vertex shader, not 48 meshes: the nodes are per chunk and per prototype, so 48 prototypes tripled the draw calls (shadow cascades included) past the +10 % bound. The variation is a keyed two-octave value-noise displacement of 0.04 to 0.1 of the unit size (frequency 2.2 and 5.7), radial from (0, 0.35, 0) so that corners shared by creased faces move together, with the normal bent by the noise gradient; with free yaw, tilt and heavy-tailed scale no two pieces share an outline. Each base prototype is a deformed icosphere: an ellipsoid of the family's proportions, low and high frequency value-noise displacement (lumps and chips), 3 to 9 keyed cut planes onto which outside points are pulled (chipped facets; B half-strength, rounded), bedding terraces on a third of A and on C (one or two soft steps; C's side cuts slope outward at 0.6 strength), broken rims on D; normals averaged across faces within 35° (creases stay sharp, lumps smooth); baked occlusion from concavity only (no darker lower band). LOD 0 icosphere level 3 (1,280 triangles) for C and level 2 (320) for the other families, LOD 1 level 1 (80) for all, LOD 2 the family's first prototype at level 0 (20). Closed meshes.
4. **Rooted.** No contact shade and no darker base: over the lowest 0.06 × min(width, depth) above the ground under the piece's origin (at least 0.4 m, at most 1.8 m; the ground level in unit height is instance custom x) the albedo blends into the ground's own rock textures (triplanar, so steep sides do not streak) and colour and the normal toward the piece's up axis; the footprint is the shape's irregular section through the ground.
5. **Materials.** The pieces use rock materials of their own, not the ground's: four CC0 Poly Haven materials at 1k (`dark_rock`, `dark_rock_02`, `lichen_rock`, `rock_boulder_dry`; albedo, normal, roughness; `game/assets/rock/` with its manifest and the credits), the downloaded-asset exception to Q-V3D-13-4 granted by the lead for this round. The material is chosen per piece from its family and district (two candidates per family, the district's hash picks the weight), each normalised to the ground's rock tone at the piece (its mean linear colour divided out, then 0.55 of the ground's tinted rock colour and 0.45 of the material's own hue at the ground's luminance, times a per-material tone 0.82, 0.92, 1.0 and 1.15), at 3.5 m per repeat so nothing looks pasted in; per piece a weathering value (lichen and dark streak strength 0 to 1, from a keyed noise of the material's own detail) and a brightness jitter of ±8 %. Triplanar in world space with a per-piece offset and a sharp blend (|n|⁸), no streaks: the ground's `rock_face` (id 16, streaked by its photograph) is used only at the blended base. Snow as 5.6.
6. **Fade without stipple.** No screen-space dither on pieces. A piece ends by sinking: over the last 25 % before its end its vertices descend along its up axis into the ground (to its full height at the end), at walking and flying speed unnoticed; the LOD switches (0 to 1 by size, `crag_switch`: 6/55 of the piece's end, between 30 and 100 m; 1 to the far hull at 600 m) are per-instance hard switches between meshes of the same outline (no dither).
7. **Older boulder models** on rock ground take the ground's rock tint (as built: `rock_tints_`); their brightness range is reported, not changed here unless it is a one-line change.
8. **Bench and status**: the status line `rock heights:` gives the rise p50, p90 and max and the share of pieces 8 m or wider whose rise passes a quarter of their width; U216's pattern numbers are printed by the unit test.

### 5.0c r12 (13b line): seen from afar, many forms, the district's rock (round 4, after Paul's headset verdict on r7)

Paul on r7 in the headset: the pieces "rise up out of the ground" as he flies closer (5.0b item 6's sinking end): fade them in by dither and further away; near the bigger boulders "they all suddenly disappear", a bug; the bigger boulders are too regularly round, more shapes and some angular; the textures are better, more variety from natural geology; the saw-tooth ridge on the buttress skyline stays. The lead's notes on his shots: pieces that read as flat discs on the surface (pieces half sunk by the end fade, and thin raised plates), pale flat angular patches near the skyline seen against the sun (pale material at grazing angle), single pale faces. Where 5.0 to 5.0b disagree with this section, it rules; 5.0a's geology field and amounts and 5.0b's low profile, rooting, clusters and yaw stay.

1. **The disappearing bug (cause, as found).** Godot decides a node's visibility range by the distance from the camera to the centre of the node's box; 5.4 widened each node's range by the chunk's horizontal half diagonal (181 m for a 256 m chunk, plus 16), but the box of a chunk's pieces on a mountain spans hundreds of metres in height (and reaches past the chunk by the pieces' own reach), and at quality `vr` the shader's ranges were halved (LOD scale 0.5) while the slack was not. Near a large piece the shader hands it from LOD 1 to LOD 0 (at 50 m in `vr`), and the LOD 0 node of its chunk was then outside its own visibility range: every LOD 0 piece of that chunk vanished at once. A second gap of the same kind: small pieces above 1.8 m ended LOD 0 at 30 m but were never in a LOD 1 node. **Fix:** every rock node carries an explicit box computed from its instances (`crag_node_box`: every instance's unit box, grown by the shader's largest displacement, under its transform), and its range is the LOD's widest instance range widened by that box's half diagonal (`crag_node_range`), so that a node is in range wherever any of its instances is; every piece belongs to a node of each representation its plan uses (small pieces too: the mid chunks place them).
2. **One plan per piece** (`crag_lod_plan`, plain C++, the shader holds the same numbers; metres at every quality: the rock does not read the quality's LOD scale, only its own per-instance spread of ±20 % (`LOD_SPREAD`, the shader's hash of the origin, `crag_spread`)):
   - own end E: small pieces 30 + 60 × size within 50 to 150 m; medium pieces 55 × size within **250 to 600 m**; large pieces (12 m or more) the far end (`--crag-far-end`, 6,000 m `flat`, 4,000 `vr`);
   - LOD 0 to LOD 1 at S01 = 16 × size within 10 to 120 m; large pieces LOD 1 to the far hull at S12 = **600 m**; the far hull is now each prototype's own level-0 mesh (20 or 40 triangles), so the outline does not change into another prototype's;
   - **fades by dither, no sinking**: a piece appears over the last 20 % before E (0.8 E to E), and each switch is a cross-fade over ±10 % of S01 and ±8 % of S12 in which the two LODs draw complementary halves of one threshold. The threshold is a hashed alpha test in the piece's own frame (Wyman and McGuire's hashed alpha: a hash of the fragment's position relative to the piece's origin, in cells of about one pixel chosen from the position's screen derivatives at powers of two and blended between the two nearest), so it is fixed to the rock (no swimming when the head moves), the same in both eyes but for the pixel scale, and fine (about one pixel) rather than a dot screen. Shadows fade with it.
   - Coverage (test U224): for any piece and any camera distance from 1 m to the far end, the dither intervals of its representations tile the threshold range until the fade at E begins; one representation draws, two only inside a cross-fade band, never none; each drawing representation's node exists (its chunk is within the streaming reach, which is derived from the plan) and is in range by Godot's rule (camera to box centre).
3. **Forms** (`CRAG_FORMS` 10; the 16 prototypes are forms now, not families, so the node count stays): **tor** (rounded corestone, 2 prototypes), **whaleback** (low, smooth, asymmetric dome, 2), **block** (rounded box with chamfered, worn edges and a tilted joint face, 2), **slab** (a flake: placed tilted 18 to 40° off the ground normal so one thick edge stands out, 2), **wedge** (a block with a top sloping to one edge, 2), **fin** (a narrow blade along the joints with a ragged crest, 1), **split** (a rounded boulder cut in two halves with a gap, 1), **stack** (a smaller rounded block resting on a low wide one, 1), **mass** (5.0b's ledge with bedding steps, 2), **pavement** (5.0b's plate, sunk flush, 1). Angular or slabby: block, slab, wedge, fin, mass, pavement. Each family draws a form from its table (per mille: A block 250, wedge 250, slab 200, fin 150, tor 150; B tor 350, whaleback 200, split 150, stack 100, block 120, wedge 80; C whaleback 400, tor 200, mass 200, block 100, slab 50, fin 50, and always mass on ridges (the buttress skyline stays); D pavement 250, slab 200, whaleback 300, tor 250; E block 250, wedge 150, tor 300, split 150, stack 100, slab 50; small pieces from D's or E's); every pocket has a **dominant form** (keyed by the pocket, from the family's table), which a piece takes with 400 per mille. Of the prototypes of a form a piece takes the one its square and index pick in turn. Profile as 5.0b item 1 with rises by form (tor 0.18 to 0.3, whaleback 0.08 to 0.14, block 0.15 to 0.3, slab 0.15 to 0.3, wedge 0.18 to 0.3, fin 0.25 to 0.4, split 0.22 to 0.35, stack 0.3 to 0.42 of the size, each at most 2.5 m, a tenth to 4 m; mass 5.0b's; pavement 0.06 to 0.2 m); the rise is now measured honestly, as the highest of the prototype's level-0 vertices above the drawn ground under each, and placement trims a piece to it. **No discs**: a piece whose height is under 0.15 of its size and that is tilted less than 12° off the ground rises at most 0.25 m. Bounds on pieces wider than 3 m (test U223 on the alpine fixture; the status line `rock forms:` on the world): no form above 350 per mille, angular forms 350 to 550 per mille.
4. **The district's rock** (5.0b item 5 replaced in part). Each district has a rock type, keyed by the district and weighted by its character: **granite-like** (grey, speckled: `rock_boulder_dry` greyed, tone 1.0), **basalt-like** (dark: `dark_rock`, tone 0.82), **banded sedimentary** (`dark_rock_02` with bands along the piece's up axis, ±12 % in brightness, 0.35 to 1.2 m apart), **limestone-like** (pale: `rock_boulder_dry`, tone 1.12); a quarter of the rounded pieces in granite-like and limestone-like districts take `lichen_rock` as weathering. Weights (granite, basalt, sedimentary, limestone): bare 40 30 30 0, boulder 50 15 15 20, buttress 25 35 30 10, pavement 20 0 30 50, jointed 25 30 35 10, scree 30 30 25 15. **Bounded tone**: the piece's colour is the ground's rock tone at it (5.0a item 5) with a quarter of the material's own hue, times the type's tone and the ±6 % jitter, and its luminance is held within 0.8 to 1.15 of the ground's. Specular 0.12 and roughness at least 0.9 (the pale patches were the old 0.2 specular and 0.82 roughness at grazing angle against the sun, on the pale material with 45 % of its own hue).
5. **Cost** (quality `vr`, stereo, mountain path, alternating before and after runs in one script): at most 4.6 M triangles, draw calls at most 10 % over r7's, no main-thread stall from rock streaming at tour jumps (the main thread still only makes and frees nodes within its frame budget). Godot counts every instance of a node in range, and the shader's empty interval still costs its triangles, so each LOD 0 and LOD 1 node holds its instances ordered by reach (the band's outer end plus the origin's distance from the box centre, largest first) and draws only the first ones whose reach is at least the camera's distance from the box centre less 4 m (`MultiMesh::set_visible_instance_count`; set again when the camera has moved 2 m or nodes came; 2 m for the head off the camera). Without it the longer ranges of item 2 put 6.3 M triangles on the mountain path.
6. **Tests.** U223 (forms: shares and the angular share on pieces wider than 3 m, no discs, two-part prototypes closed per part); U224 (coverage, item 2; fails on r7's ranges); U225 (item 5: no instance left out of a node's drawn count is within its band's end of the camera); T147 (the live nodes: every instance's unit box inside its node's box, the node's range holds the instance's plan widened by its distance to the box's centre, and every instance not drawn is out of reach of the camera); U206's caps become 1,280, 160 and 40 triangles; U221 and the heights line read the honest rise.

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
| `--look-v3d12 mountains` | V3D-12's ground exactly: `--rock-relief off --no-crags --rock-shading off` |
| `--rock-shading on\|off` | 4.8 (default on; refusal `--rock-shading <v>: on or off`) |
| `--ground-kinds on\|off` | 4.7 and its texture rotation (default on; refusal `--ground-kinds <v>: on or off`); off gives r4's control |

Refusals (exit 1): `--rock-relief <v>: on or off`, `--crag-density <v>: a whole number from 0 to 2000`, `--crag-far-end <v>: a whole number from 1200 to 6000`, `--look-v3d12 <v>: mountains`. Status: `rock relief: <n> vertices (<p>%), rms <m> m; built in <ms> ms` or `rock relief: off`; `rock: <c> crags, <b> bands, <s> slabs; <t> far tiles; placed in <ms> ms` or `rock: off`. Bench: `UNMAPPED-TERRAIN-BENCH: rock: relief +<ms> ms, place <ms> ms, far meshes <ms> ms; triangles LOD0 <a> LOD1 <b> far <c>; video <MB> MB; given way: trees <t>, cover <v>, boulders <o>`, and the coverage line

```
UNMAPPED-TERRAIN-BENCH: rock cover: <n> cells with rk >= 500; strata <a> permille, ledges <l> permille, gullies <b> permille; drawn slope deciles <d10> <d20> .. <d90> deg
```

over the coarse land cells with rk ≥ `COVER_RK_MIN` **500**: a = per mille with w_st = min(gate_st(gd), gate_p(p)) ≥ 500 (r4: p of 4.3 from the cell's own gd and aspect), l = per mille with w_st ≥ 500 and w_st·ls_n/1000 ≥ 500, ls_n of 4.3 at the cell's vertex (X, Z = 16 i, 16 j m; no gully fade), b = per mille with gate_g(gd) ≥ 500 (the gates of 4.3, no τ_w or pad factor); deciles of gd as whole degrees (the largest d with 320·tan d ≤ gd, from an integer table), the d-th decile the value at index ⌊d·n/10⌋ of the cells sorted by gd. Also printed in the status as `rock cover: strata <a> permille, ledges <l> permille, gullies <b> permille`. V3D-10's `--perf` lines unchanged.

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
| U199 | strata (r4): Lv of the 16 m bed at gdv 0, 56, 116, 185, 320, 554, 2000; E at 6, 16 and 36 m (150, 150, 623); for beds of 6, 11, 16, 36 and 53 m at each p: T and d_bed at u = 0, uL − 1, uL, h − 1 against own copy, T(0) = 0, T(h) = h, d_bed ≤ 0 and ≥ −13,600; the 16 m riser 6,000 ± 50 mm wide at p 56 to 554; bed blocks of seeds 0 and 42 (blocks −256 to 255): 128 m, every bed ≥ 6 m, some under 9 m and over 30 m, 28 to 39 % weak, equal to own copy; dip 141 to 365 per mille on seeds 0 to 199; gates st, g and p; the gully fade at −26000, −19000, −12000; `DIR16` unit length ±2 |
| U200 | R, c_0, ls and riser: own copy (r4: beds, dip, warp, p, ledge strength) at 64 points, seeds 0 and 42, kq 1000 and 400 |
| U201 | R: |R| ≤ 12000; R = 0 where w = 0, τ_w = 0 or the pad factor is 0; FNV-1a 64 of R on the alpine fixture at s = 4, k = 1 and 0.4, recorded |
| U202 | water untouched: on the V3D-12 water fixtures (channel, ribbon, entry, lake, pool, canyon) the water model's bytes (levels, pieces, pools, level grid, ribbon and stone buffers) equal those with `--rock-relief off`; every vertex within 24 m of a piece, pool or level vertex has R = 0; drawn = V3D-12's drawn where R = 0 |
| U203 | slope: on the alpine fixture at k 0.4, the drawn step between 4-neighbours ≤ 16,000 mm (76°) and R alone changes it by at most 10,000 mm (r4: at k 1 R alone ≤ 12,000 mm, measured 11,472) |
| U204 | relief: drawn = map(B) + R within 1 mm and Hc = B + R·1000/kq exactly; at k 0.4 and 1 the control equals on every vertex whose 3 × 3 has R = 0 |
| U205 | placement against own copy (accept, size, kind, proto, frame, priority); overlap order-free (the list equals for 1, 3 and 16 bands, and with squares visited in reverse); every exclusion of 5.2; density at w = 1000 on a 4 km² flat-rock fixture 391 ± 10 % before overlap; XZ, yaw and kind the same at k 0.4 and 1 |
| U206 | prototypes: FNV-1a 64 of every LOD's vertex bytes for seed 42 recorded; caps of 5.1; closed; no triangle of area < 1e−6; radius ≤ 1, height ≤ 1.2 |
| U207 | give way: on a fixture with one crag, trees, cover and boulders inside its footprint are dropped and outside kept; far set equal to near; `vr` a subset of `flat` |
| U208 | `rock_surface` on a box crag; step 0.59 m climbs, 0.61 m blocks; slide along X then Z; fly never blocked; flat camera above rock |
| U209 | options, refusals, status and bench texts of 6; `--look-v3d12 mountains` |
| U210 | shading: on two fixtures under the snow line whose drawn base at k 0.4 is 20° and 30° (world tan 0.910 and 1.443, 42.3° and 55.3°), with a seed whose beds rise across the face (dip direction x ≥ 724), counting vertices with w_st = ls = 1000: ledge vertices (and their 4 neighbours) snow ≥ 128 on at least 85 % at k 0.4 and 1, riser vertices rock ≥ 128 on at least 70 % (20°) and 82 % (30°) at k 0.4 (r4: thick beds have sloping ledges that shed snow and thin beds 5 m risers; measured 99 % and 88 % ledges, 75 % and 93 % risers); darkening bytes against own copy; no darkening under snow |
| U211 | height calibration: the alpine fixture at k 0.4 with `HEIGHT_CAL_PM` 1000 against the same fixture with every height above sea set to fdiv(400·B, 1000) (world elevation layer likewise) at k 1 with `HEIGHT_CAL_PM` 400: gd within ±1, rk, w_st, w_g and Lv within ±15 per mille on every cell or vertex (slope quantisation only), R within ±100 mm, the rock list's kinds and positions equal except candidates whose accept or kind test lies within 1 % of its threshold |
| U213 | gentle rock (r5): on a flat alpine fixture (gdv 0 to 40) at k 0.4, w_st', w_g', kn' against own copy; at least 30 % of vertices with w > 0 have |R| ≥ 1,000 mm and some riser vertices; on gdv ≥ 86 every R equals r4's formula (the dome terms vanish) |
| U214 | ground kinds (r6): tone groups at least `TONE_MIN_MM` thick with all three tones; on the alpine fixture at k 0.4 along 30 fall lines every control drawable (`control_drawable`), outside w >= 150 the control r4's and the scale 1000, a snow-held vertex unchanged; with the dome fixture, three rock ids and scree, lichen and turf each on at least 2 % of the kind vertices; at least 35 % of 32 m fall-line windows hold two drawn ids or more |
| U217 | scree (r7): on the ridge flank (56 x 1400 vertices), runs of scree-dominant vertices across the fall line: p95 at most 30 m, p99 at most 50 m; scree on 1 % to 25 % of the kind vertices; slot 17 never the base |
| U216 | no lone vertices (r6): on a window of the ridge flank and of the dome, at most 0.2 % of kind vertices hold an id at half or more that none of their four neighbours holds, at most 1 % have their drawn id on fewer than three of their 3 x 3, at least half of the vertices on a boundary between drawn ids hold both (0 < blend < 255), every control drawable |
| U215 | rock shader patch: applied to a stored copy of Terrain3D v1.1.0's generated shader text (projection on and off), every anchor found once, the result holds the insertion once and the original text otherwise unchanged; a text without the anchor gives no patch and names it; r7: with the kinds' sharpness the three lines are replaced once each (marked), a text without the sharpness line gives no patch and names it, and without the kinds' sharpness that line is not needed; r11: the four fissure sets, their fades, frame and noise texture parameter once each, `--rock-fissures off` gives an end distance of 0 and its status and refusal texts, the noise texture is tileable with values about ±1 and .w in 0 to 1 |
| U222 | boulders on rock ground (after 13b round 3): on a drawn-ground fixture a boulder on rock ids takes the rock tints by the drawn weights times the colour map (scree as Rock030); off rock ground it keeps its rock variant's tint |
| U212 | regularity (r4): on the alpine fixture at k 0.4, along 20 fall lines of the east flank, every line with three or more riser feet (riser, ls ≥ 500, w_st ≥ 500) has a largest spacing more than 1.2 times its smallest; of the strata vertices (w_st ≥ 500) at least 10 % carry no ledge (ls = 0) and at least 10 % a full one (measured 16 of 16 lines; 51 % and 20 %) |
| U218 to U220 | placed rock (r8 numbering of the 13b line's U213 to U215): the geology field (keyed, district and pocket sizes, every character, rare A blobs), coverage and burstiness on the alpine ridge, the triangle cap at a ridge point |
| U221 | no lines (5.0b, r10 number of the 13b line's U216): pattern and heights of the placed pieces on the alpine ridge, as 5.0b item 2 and 8 |

### 8.2 Terrain check (`gdext-terrain-check`; inside existing detail runs, adds ≤ 20 s on `linux-gcc-debug`)

| Id | Check |
| --- | --- |
| T138 | rock relief, w512 (seed 49): 288 fine vertices, at least 96 with R ≠ 0, equal the check's own drawn height (4.4) and Terrain3D's `get_height` within 1 cm |
| T139 | water: the run's water mesh, ribbon and stone buffers hash equal to a `--look-v3d12 mountains` run of the same world; **T114 to T137 pass unchanged** in their existing runs, with rock on; r11: a real-texture run with `--rock-fissures off` has the same water hash as the same run with the fissures on |
| T140 | rock nodes: per filled near cell and far tile, the count and order of rocks equal the check's own list; none with an exclusion of 5.2; LOD node ranges and shadow settings as 5.4 |
| T141 | given way: of 5,000 tree trunks of every tier and 5,000 cover instances near rock, none inside a footprint; no boulder centre inside a crag or band |
| T142 | relief 0.4: the same rock list (XZ, yaw, size, kind) as at 1; every rock's Y equals 5.2's on the drawn ground; T110 restated: control and colour equal at 0.6 and 1 on vertices whose 3 × 3 has R = 0 |
| T143 | status, bench, refusals; `--look-v3d12 mountains` gives V3D-12's field, control and colour hashes |
| T144 | **coverage at the target**: w512 (seed 49) at `--relief 0.4`, the coverage of 6 recomputed by the check: at least 200 cells with rk ≥ 500 (fewer: the check fails naming the world as unfit), strata ≥ **650** per mille, ledges **350** to **650** per mille (r4), gullies ≥ **800** per mille (measured r4: seed 49 at 512 strata 853, ledges 425, gullies 995; seed 42 at 1024 strata 897, ledges 480, gullies 984); equal to the status line. The same numbers are the bench's pass line on seed 42 at 1024. At relief 1 printed, not checked |

| T145 | rock shading (r5): with real textures the material's shader override is on and its code holds the insertion once; Terrain3D compiles it (no shader error in the log); with `--rock-shading off` the override is off; T139 (water identical with rock on and off) passes with kinds and shading on; r11: the status names the fissures only when they are on |
| T146 | controls (r6): every control word of the field drawable (r7: overlay up to 17); with the ground kinds on, lone texture spots (as U216) on at most 0.1 % of the vertices with w_k >= `KIND_W_MIN` (r7; T142 likewise compares only vertices whose 3 x 3 has w_k = 0) |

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
7. Control values keep V3D-06 invariant 6, except bits 10 to 13 (the texture angle) on the vertices of 4.7 (r5).
8. Where-rules read world slopes and heights through c(x) only; shape rules read gd only (3). Wherever strata weight is above 0 a riser is 6 m across where Lv is not clamped (Lv = 1000 − 6000·p·1000/(320·h)); a thin bed on a steep face (clamped at 350) has a riser of 0.65·h·320/p, at least 3.9 m (r4). No riser rises more than 13.6 m; R has no step at a bed edge.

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
- r4 (2026-12-07), part 13a second round (viewer engineer, the lead's decisions after r3's pictures: every mountain read as even level terraces). 4.3: beds of a per-world thickness sequence (eight to a 128 m block, 6 m minimum, mean 16 m, about 7.5 to 43 m, a third weak with no riser); a riser rises at most 13.6 m, a thick bed's ledge takes the rest; dip 8° to 20° per world (r3: 3.4°) and a warp of 640 and 416 m (±24 m at most; r3: 384 m, 9 m); p, the beds' uphill rise, replaces gdv in Lv and gates w_st (no strata on dip slopes); ledge strength from noise at 160 and 64 m, faded in gully floors; gullies {1600, 560} dm, {16, 4} m, stretch 6. 4.6: `GUL_DARK` 110, riser darkening scaled by ls. 6: the cover line gains `ledges`. 8: U199, U200, U203, U210 restated, U212 new, T144's ledges bound. Riser texture smear (walk pose): Terrain3D's projection is already on (V3D-07 7.2) and the vendored v1.1.0 has no per-texture vertical projection or threshold (its shader projects every texture on normals steeper than 45°); left for part 13c. Pictures `~/.cache/the-unmapped/out/v3d13/a2/final/` (before: `--rock-relief off`, in `a2/before/`); new pose `ledges3` (`--at 392 377 --above 12 --heading 272 --pitch 14`), tour stop 6.
- r5 (2026-12-07), part 13c brought forward (viewer engineer; Paul's headset verdict on 13a: good from afar, "one consistent texture for much too long" up close; the lead's addition: fissures and seams). 4.6: relief on gentle rock (w_lo, `DOME_*`), the cause of the bare summit dome; 4.7: ground kinds from the 13a fields (three rock tones by bed, scree and talus, lichen ground, turf and moss) with texture rotation per bed and patch, from the repository's textures; 4.8: seams, joints and cracks in one insertion into Terrain3D's generated shader; 6: `--rock-shading`, `--ground-kinds`; 8: U213 to U215, T145.
- r6 (2026-12-07), part 13c fix round (viewer engineer; the lead's defects on r5's pictures: a grid of white diamonds, a flat off-white area, zigzag boundaries, no change on steep walls). 4.7 rewritten as shares (the causes are in 4.7); tone groups of beds at least 16 m thick with jittered, blended boundaries; bands of plan width for weak beds and talus; coverage ramp `KIND_W_FULL`; colour scale from the shares (scree 280 with a floor); rock_08's roughness modifier; Terrain3D's blend sharpness 0.2 with the kinds on; `control_drawable`; 8: U214 restated, U216 and T146 new. Pictures `~/.cache/the-unmapped/out/v3d13/c2/`.
- r7 (2026-12-07), part 13c tuning round (viewer engineer; the lead's review of r6: scree a flat sheet, brown tone too saturated and flat, walls unchanged, teeth, the global blend sharpness). 4.7: the kinds' own water gap w_k (the cause of the unchanged walls), scree texture slot 17 (`rocks_ground_01`, downloaded, CC0), narrower and broken scree, per-channel tone colours and bed lightness, a plan jitter, the colour scale from the drawn pair, the kinds' blend sharpness per pixel in the rock shader patch with Terrain3D's 0.5 restored elsewhere; 8: U217 new, U214, U215 and T146 restated, T142 on w_k. Pictures `~/.cache/the-unmapped/out/v3d13/c3/`.
- r5 (13b line) (2026-12-07), part 13b (the lead, after Paul's 13a session, the reference pictures and his request for fissures and seams): new 5.0, coverage rather than accents, three size classes on three grids, prototypes with real joints, clefts and stepped seams and baked ambient occlusion, instanced nodes per chunk instead of merged meshes, pieces visual only (walking in 13c).
- r6 (13b line) (2026-12-07), part 13b round 2 (the lead, after Paul's headset verdict on r5: far too many, too regular, alien sameness; bursty randomness wanted; and its cost): new 5.0a, a keyed geology field of districts and pockets choosing among five rock families and bare ground, coverage 25 to 40 % instead of 60 to 80 %, size-based fade with a far set of the large pieces only, texture weights from the ground's rock, streaming off the main thread.
- r8 (2026-12-07), merge of the two lines (viewer engineer). Parts 13b (placed rock, section 5 and 5.0a, its r5 and r6 marked "13b line" above) and 13c (ground kinds and rock shading, 4.6 to 4.8, r5 to r7) were written in parallel from 13a's r4 and are merged unchanged. Both lines used test ids U213 to U215; the placed-rock tests are renumbered U218 (geology field), U219 (coverage and burstiness) and U220 (triangle cap), and U213 to U217 keep their 13c meaning.
- r9 (2026-12-07), part 13k (viewer engineer; Paul: larger cracks in the ground texture itself, refs 2 and 4): 4.8 adds the fissure network (three warped plane sets with jittered spacing, each present per block of the other two, dark floor, groove, worn lip, block tone; fade 140 to 320 m and by footprint); status text extended; U215 checks the fissure code and its fade.
- r7 (13b line) (2026-12-07), part 13b round 3 (the lead and Paul, after the headset verdict on r6: boxy, too high, crates and statues, rows, repeated prototypes, flat faces, dark outlines, stipple, streaks, no texture variance): new 5.0b, low embedded pieces tilted with slope and bedding, clustered placement without lines and test U216 (U221 after r10), 16 noise-deformed prototypes with per-instance shader variation (as built; 48 meshes cost too many draw calls), a base blended into the ground, four CC0 rock materials of their own (exception to Q-V3D-13-4 for this round), a fade by sinking.
- r10 (2026-12-07), merge of 13b round 3 (viewer engineer): the 13b line's r7 (5.0b, placed rock as broken terrain) merged into r9 unchanged; its test U216 (pattern and heights) is U221, since U216 is the 13c test of lone vertices; r8's renumbering (U218 to U220) stands. Placed rock on scree (id 17) keeps taking the grey tone of Rock030 (r8 merge fix).
- r11 (2026-12-08), fissures round 2 and the old boulders' tone (viewer engineer; Paul on r9: ruler-straight pen strokes, soft smears, too little at several poses, a net from afar, 2 to 3.5 ms in stereo). 4.8: four plane sets (two major to 420 m, two minor to 90 m) with wander down to 0.6 m, steps at other sets' blocks, width and strength varying along each trace and pinching out, distance measured along the surface from analytic noise derivatives and a stricter angle fade, a groove-first profile with a crisp core only where wide and a worn lip, a noise texture instead of procedural noise, r5's joints off while the fissures are on, `--rock-fissures on|off`; U215 and T139/T145 extended. The old boulder models take the drawn rock's tone on rock ground (U222).
