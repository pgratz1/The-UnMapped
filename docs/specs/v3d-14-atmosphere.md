# V3D-14 Atmosphere

Status: **r21, follow-ups from Paul's headset run of 2026-12-19 (second): drops that never rise and that reach the drawn ground and rock everywhere, the drop map made on a worker (8.4 r21); r20, follow-ups from Paul's headset run of 2026-12-19: snow drawn as flakes, drops that fall to the ground on slopes (8.4), cloud drift 1.5 times as fast (5.11); r19, follow-ups from Paul's headset run of the weather build (2026-12-18): the clouds drift with the wind (5.11), auto weather by region and new shares (8.1), the snowstorm (8.2, 8.4), shorter trace state lines (10.5); r18, part 4 as built; r17, part 4 restated for building; r16, hard lines in the mist; r15, the low mist sampled on world-fixed planes (7.11; Paul's headset run of 2026-12-18); r14, sway by kind of tree and the dark dwarf pine as built (7.10; 2026-12-18); r13, follow-ups from Paul's flat-screen run as built (7.9: the haze's edge at the horizon, mist drift, sway values; 2026-12-17); r12, part 3 as built (7.8: wind in the plants and the low mist, values tuned on pictures, costs measured; 2026-12-17); r11, part 3 restated against the code and the swirling low mist added (7), for the engineer (2026-12-17); r10, one reed belt at the shore (6.12) and stone wakes on streams (6.15), a darker night, plants that glowed, more fireflies and the haze checked on the flat screen (6.16), as built (2026-12-17, Paul's flat-screen review); r9, reed colour and density falloff (6.12) and boulder base (6.13), and fairy motes with a lighter fairy haze (6.14), as built (2026-12-16); r8, water and bog plants (6.12) and shadow noise and near boulders (6.13) as built (2026-12-15); r7, part 2 follow-ups from Paul's headset review (2026-12-14); r6, part 2 as built and the clouds refined (2026-12-13); r5, part 1 follow-ups (2026-12-13); r4, part 1 as built (2026-12-13); r3, part 0 as measured (2026-12-13); r2, Paul's decisions (2026-12-12); r1, draft for Paul (2026-12-12).** Fourteenth stage of the 3D terrain viewer track, on top of V3D-13 r21 and V3D-12 ("V3D-0n m" refers to their sections). It answers Paul on the dead-wood forest ("we'll need some more atmospherics like fog and darkness in daytime to sell it if this is meant to be an evil forest") and on wind ("probably only sway stuff immediately around the player ... we may need to tune that threshold"), and the design doc's biome signatures (design 535: "fog in the fens, wind and long sight lines on the steppe, low cloud on the moor, dim green light under forest canopy").

**No world change.** The stage reads `world.db` through the `worldgen` public API and writes nothing to it or to the source tree. Nothing under `worldgen/`, `tools/worldgen-cli/`, `game/data/` or the schema changes. C++ only, no GDScript; Godot 4.7.2, godot-cpp 10.0.0 and Terrain3D 1.1.0 as vendored, unpatched (Terrain3D's generated shader is text-patched as V3D-13 already does); no new dependency. New texture files, if any, are CC0 or AI-generated (Paul, 2026-12-01) and recorded as V3D-07 4 records assets; none is required by this spec (the sky, stars and clouds are procedural). Owner: viewer engineer.

**Not in this stage:** weather that changes by itself over time; a running clock (time advances only by option, key or button); seasons and a calendar; moon phases; clouds that form, change shape or build up (r19: the clouds drift with the wind, 5.11, Paul's request of 2026-12-18); wet ground, puddles, snow cover that grows or snow lying on the ground, rocks or trees (a later stage); gameplay effects (visibility to creatures, cold, slowing); sound; light motes or other fairy particles (r9 brings fireflies and sparkles in fairy places, 6.14); god rays and volumetric light shafts; anything written to the world file; any change to the 2D viewer.

## 1. Purpose

Give the 3D preview a sky that changes with the time of day (a moving sun, dawn and dusk colours, a moon and stars at night, haze), place moods that make corrupted ground, fens, moors, steppe, forest floor, high ground and faerie land feel different, wind that sways the vegetation near the player, and weather (overcast, rain, storm, snow high up) chosen from the world's climate. Each is a pure function of the world file, the options and the camera position, has an off switch, holds a cost cap stated in milliseconds at 2048 in VR, and is comfortable in the headset. Before any of it, part 0 wins back frame time, since the 2048 headset run of 2026-12-12 already reached its p99 budget.

## 2. Parts and order

Each part is built, measured and shown to Paul in the headset before the next starts (gate G0 to G4). A part that misses its cost cap after two reduction rounds is reported with its figures, not looped on.

| Part | Contents | Files (new unless marked) |
| --- | --- | --- |
| 0 | frame budget: measure, win back headroom (4) | as the reductions require; `perf.*`, `frame_trace.*` (existing) |
| 1 | sky state and day/night (5) | core `gdext/src/terrain/atmosphere.hpp`, `.cpp` (plain C++, `unmapped_terrain_core`, no Godot types); scene `terrain_preview_atmosphere.cpp`; `terrain_preview.cpp` (existing: options, `apply_fog`, keys) |
| 2 | place moods (6) | `atmosphere.*`; `terrain_preview_atmosphere.cpp`; reads `corruption.hpp`'s grid (existing) |
| 3 | wind and the swirling low mist (7; r11) | core `wind.hpp`, `.cpp`; scene `terrain_preview_wind.cpp`; existing: the cover shader (`COVER_SHADER`, `terrain_preview_cover.cpp`), the leaf shader and a sway variant of `model_shader_code` (`terrain_preview_models.cpp`), the low-fog pass (`LOW_FOG_SHADER`, `atmosphere.cpp`; `low_fog_update`, `terrain_preview_atmosphere.cpp`), options and keys in `terrain_preview.cpp` |
| 4 | weather (8) | `atmosphere.*`; `terrain_preview_atmosphere.cpp` |
| VR controls | 10.3 | `vr_move.hpp`, `.cpp` and `terrain_preview_vr.cpp` (existing) |
| tests | 12 | `gdext/tests/atmosphere_test.cpp` (U305 to U318); `gdext/src/terrain/terrain_check_atmosphere.cpp` (T179 to T195); part 3: `gdext/tests/wind_test.cpp` (U312, U400 to U406), `gdext/src/terrain/terrain_check_wind.cpp` (T188 to T190, T260 to T266) |

## 3. Rules for every part

| Id | Rule |
| --- | --- |
| R1 | **Pure function.** What is drawn depends only on the world file, the options (and the keys and buttons pressed, which change option values), the head centre's position and, for moving things, the wind clock of R4. No wall-clock time, no frame-rate dependence, no randomness other than keyed draws on V3D-02's `mix64`. |
| R2 | **Integers in the core where a test pins a value:** mood indicators, kernel weights and mood weights (per mille), weather choice, wind strength (per mille), lightning schedule. The sun's direction and the light table are doubles in the core (viewer-side, as V3D-11 5.3), tested to 1e-6. Nothing reaches a world file. |
| R3 | **Off switches.** Every effect has an option (10.1); `--look-v3d13 all` (or the environment variable `UNMAPPED_ATMOSPHERE=off`, for launches through `vr_view.sh` and Steam) draws exactly V3D-13 r21's picture: the fixed sun 210/39 at 0.83, V3D-08's depth fog, the procedural sky, no sway, no weather. |
| R4 | **Wind clock.** Every moving shader reads the global shader parameter `unmapped_wind_time` (seconds), never Godot's `TIME`. Interactive runs: seconds since open. `--perf` and `--replay`: frame index / 90 (V3D-10 5's nominal step). `--screenshot`, `--shot-sequence`, `--check` and every terrain check run: frozen at `--wind-time <s>` (default 0). No shader of this stage, and no sky shader, contains the token `TIME` (T188). |
| R5 | **Head centre.** Mood weights, the sway fade and the precipitation anchor read the head centre (V3D-10 7.2: `unmapped_camera`, the same for both eyes), so both eyes see the same state. |
| R6 | **Comfort.** No fog, particle or overlay is a child of the camera or head: fog is per pixel in world space; particles are world-anchored (8.4). The one exception is the brief jump fade of 4.4 item 3, if Paul allows it (Q-V3D-14-4). No effect flickers faster than 1 Hz in brightness over more than 2 % of the view; lightning follows 8.5. Night stays readable (5.6). Mood transitions are continuous in position (6.3), never a switch on a cell boundary. |
| R7 | **One shadowed directional light** at a time (the sun, or the moon at night: 5.5), so the shadow cost of V3D-07 9.1 and V3D-10 8.2 does not double. |
| R8 | **Status.** Every change of time, weather or mood prints one line `TerrainPreview: atmosphere: ...` (10.4), also in `--vr` runs where there is no HUD, and the frame trace's log gets the frame number (10.5). |

## 4. Part 0: frame budget

### 4.1 Where it stands (run of 2026-12-12, seed 42 at 2048, `--vr`, quality `vr`)

Own time (V3D-11 10) median 6.4 ms, p99 11.1 ms of the 11.1 ms budget; at 1024 median 5.2. Slow frames have two sources: (a) **bursts after a tour jump** (V3D-11 tour, right B): the near tier, cover, placed rock and stones refill at the new place; (b) **heavy poses looking down along a stream bank**: GPU 12.8 ms at cell 910 1627 (walking the bank of the wide stream there on the r21 build, from the pose `--at 910 1627 --heading 54`). V3D-13 r21's steep-face shader adds about +0.5 ms close up (+0.3 at the bench poses).

### 4.2 Measurements (normative; each reported before and after every reduction)

| Id | What | How |
| --- | --- | --- |
| M1 | headset own time | the `UNMAPPED-VR v1` line (V3D-11 10) and the frame trace summary of a session repeating the 2026-12-12 route (`--tour` with the same file, then free walking and one fly), seed 42 at 2048 |
| M2 | bench paths | `perf_bench.sh --quality vr` at 2048 (V3D-10 6.4: walk, rough, mountain, far, fly), stereo proxy |
| M3 | trace poses | the 2026-12-12 trace's worst still poses (its incident list), replayed `--replay <trace> --replay-speed frames --stereo-proxy --quality vr`, GPU ms |
| M4 | the bank pose | `--at 910 1627 --heading 54` and its pitch of the incident, `--stereo-proxy --quality vr --gpu-view`, GPU ms |
| M5 | tour bursts | from the trace: per tour step, own time of the frames in the 3 s after the step (`tour step` field of the record): p95, max, count over 22.2 ms |

GPU figures on the shared laptop GPU are noisy (proposals, "V3D-13 frame cost in the headset"): window 640 × 360 with the eyes unchanged, the 10th percentile per run, the median of four alternating rounds. Each figure is printed with its method.

### 4.3 Target (gate G0, before part 1)

| Figure | Now | Target |
| --- | --- | --- |
| M1 own median, 2048 | 6.4 ms | **≤ 5.4 ms** |
| M1 own p99, 2048 | 11.1 ms | **≤ 9.6 ms** |
| M1 as counted | with the tour's frames | without the frames in the 1 s after a tour step (r2); part 0 first restates the "now" column on that count from the trace of 2026-12-12 (`20261212-110305.trace`) |
| M4 GPU | 12.8 ms | ≤ 9.0 ms |
| M5 after each tour step | 10 to 29 frames over 16.7 ms | reported, no gate; aim at most 5 frames over 16.7 ms if lever 3's cheap change is built |
| V3D-10 V1 to V4 at `vr`, 2048 | | still met |

The caps of parts 1 to 4 sum to 1.5 ms (11). The p99 headroom won (1.5 ms) equals that sum; the median headroom (1.0 ms) is less, so after the stage M1 is at most 6.9 / 11.1 ms: the median up to 0.5 ms above today's, p99 at today's.

### 4.4 Levers (candidates, each with an off switch; cheapest in look first)

1. **The bank pose**: r18 B is decided and built (V3D-12 r21: wide fast streams lie in a carved bed; Paul, 2026-12-12), and the 12.8 ms was measured on that build. Find what the pose costs now (the white sheet grew from about 197,000 to 244,000 vertices at 2048 with r21; overdraw of sheet, ribbon and bank stones looking down the stream) and cut it without changing r21's look.
2. **Steep shader near the camera**: patch the projection into Terrain3D's function body instead of looping around its four calls (V3D-13 20.4 cost note: the loop alone is about 0.1 to 0.15 ms); aim +0.2 ms.
3. **Tour jump** (low priority; Paul, 2026-12-12): a teleport is rare outside testing, and a short stutter of a couple of frames is acceptable and better than a black pause. No fade to black. The bursts are measured (M5) and kept out of M1's targets (frames in the 1 s after a tour step are not counted). Today's bursts run 10 to 29 late frames over about 0.5 s: only if a cheap change (capping attaches per frame after a cut as during walking) brings that to a few frames is it built in this stage; prefilling the destination is not.
4. Quality `vr` settings of V3D-10 8.2 (shadow distance 400 → 300 m, `--lod-scale` 500 → 450), only if 1 to 3 do not reach the target, each shown to Paul.

Result of part 0: a revision note with M1 to M5 before and after, and which levers were built.

### 4.5 Part 0 as measured (r3, 2026-12-13)

Every figure below except M1 is a **proxy figure**: the stereo proxy (two eyes of 2368 × 2536 in a 640 × 360 window under Xvfb, quality `vr`, seed 42 at 2048, world `seed42-2048-s21.db`) on the shared laptop GPU; GPU ms of `--gpu-view` as the 10th percentile of a run's 300 frames, the median over the rounds named. Paul confirms M1 in the headset. Logs, scripts and pictures: `~/.cache/the-unmapped/out/v3d14/p0/`.

| Id | Method | Before | After | Note |
| --- | --- | --- | --- | --- |
| M1 | headset trace of 2026-12-12, counted frames | own median 6.5, p95 9.2, p99 11.2 ms (the summary line rounds to 6.4 / 11.1) | headset run by Paul | GPU-bound throughout: GPU median 6.5 |
| M1 as counted (r2) | the same, without the 1 s after each of the 10 tour steps (13,105 frames) | own median 6.5, p95 8.8, p99 11.0 ms; 102 frames over 11.1 | headset run by Paul | 5,900 of the frames stand at the stream bank (cells 904 to 919, 1616 to 1627), 4,000 at the gully |
| M2 | `--perf all`, GPU median / p95, one run | walk 5.7 / 6.2, rough 5.9 / 6.1, mountain 5.1 / 6.2, far 5.5 / 5.6, fly 6.0 / 8.1 | the same (no lever built changes the GPU work) | frame times under Xvfb are not meaningful (about 15 ms) |
| M3 | replay of the trace, `--replay-speed frames`, GPU median / p95 | 34.0 to 38.5 s (bank, on foot) 5.6 / 7.5; 145.0 to 148.5 s (bank, flying) 6.5 / 7.0; 60.5 to 62.5 s (gully) 4.2 / 4.8 | the same | headset at 37.4 s: GPU 12.8, so headset ≈ 1.6 × proxy at these poses |
| M4 | `--at 919 1619 --heading 58 --above 1.1 --pitch -29` (the incident pose), 6 rounds | 8.72 ms | 8.72 ms | `--at 910 1627 --heading 54 --above 1.2 --pitch -7`: 5.08 |
| M5 | proxy VR session (`UNMAPPED_VR_PROXY_TEST`, eyes 1024 × 1024) through the six tour places, frames in the 3 s after the steps, two runs each | own over 11.1: 13, 11; interval over 16.7: 20, 23; main + render CPU max 14.9, 14.6 ms | own over 11.1: 4, 2; interval over 16.7: 10, 7; max 18.0, 12.8 ms | headset, before: 27, 2, 8, 2, 19, 10, 11, 0, 10, 0 frames over 16.7 after the ten steps |

**What the bank pose costs** (M4 pose, by hiding nodes and by substituting the water shader's text, one round each): the inland water costs 3.35 ms of 8.7 (without it 5.39), almost all in the transparent pass (3.1 ms). Three water layers cover the stream there, each partly visible: the pool (alone +0.75), the white sheet (alone +1.1, low opacity under the others) and the ribbons (alone +1.4); the stones along it add 0.4 in the opaque pass. Inside the water: blending and vertices 0.4, Godot's lighting 1.25 (of which the sun's shadow 0.6), the foam 1.0, the flow normals 0.45, the rest 0.3. The ribbons' and sheet's soft edges over the dry bank are not the cost: an exact early stop for pixels of opacity 0 (thickness at most 0 with no white, faded vertices, the ragged edge's cut) was built, measured at 8.73 against 8.72, and removed; at the incident pose every layer has opacity above 0 (pictures `shots/cond-*`, `alpha-*`). No reduction that keeps r21's look was found: removing a layer, the foam, the flow or the water's shadows each changes the picture.

**Steep faces** (`--at 811 1566 --heading 81 --above 1.2`, `--at 866 1496 --heading 318 --above 4.5`, one or two rounds): Terrain3D's own projection 4.17 and 3.38; one projection per pixel through r21's loop 4.38 and 3.57; r21 5.10 to 5.14 and 3.77 to 3.81. So r21 adds 0.93 and 0.41 ms, of which the loop and the choice are about 0.2 and the second and third projections' samples near the camera the rest. Built and measured: the loop inside Terrain3D's function around its projection and texture reads, the four calls straight (5.38, 3.91: worse by 0.24 and 0.12), and one loop over call and projection with a single copy of the function (5.61, 4.17: worse); the near band narrowed to 10 to 18 m (no saving: at the close poses the steep faces lie within 10 m; picture unchanged) and to 5 to 10 m (visible: 0.6 % of pixels change by more than 24 of 255). Lever 2 is not built; r21 stays.

**Quality** (lever 4, measured, not proposed): shadow distance 300 m and `--lod-scale` 450 give 8.69 at M4 (8.71), 5.00 at the bank pose (5.09), 5.11 at the steep pose (5.11); shadow distance 300 alone changes M2 by at most 0.2. Too little to propose.

**Built:** lever 3 only, the cap on node making after a jump (`terrain::node_ops_make` and `jump_cap_frames` in `perf.hpp`; `JUMP_CUT_M` 100 m, `JUMP_CAP_FRAMES` 270): within 3 s of a move of the head farther than 100 m in one frame, a frame makes at most `NODE_OPS_PER_FRAME` (128) nodes, as walking does, instead of up to `NODE_OPS_MAX` (384); `UNMAPPED_JUMP_CAP=off` restores the old drain. Still pictures are unchanged by it. Test U320 (`perf_test.cpp`; U319 is left unused, since 12.1 gives U305 to U318 to parts 1 to 4). Engineer's aids: the p10 in the `view gpu` line, `UNMAPPED_GPU_PASSES=1` (the renderer's timestamps; Godot 4.7.2 captures only the viewport's, so Godot's `--gpu-profile` gave the pass times instead), `UNMAPPED_SHADER_DUMP=<file>`, `UNMAPPED_TERRAIN_SUB=<file>` and `UNMAPPED_WATER_SUB=<file>` (text substitutions in the shaders, for measuring a part's cost), `UNMAPPED_STEEP=off`.

**Gate G0 is missed** on GPU: the targets need about 1 ms off the median and 1.5 ms off p99 over the whole route, whose frames are GPU-bound at the bank and the gully, where the cost is the three stacked water layers and the steep blend near the camera, both part of the approved look. Options for Paul are in `proposals.md` ("V3D-14 part 0: the bank's cost is three water layers").

## 5. Part 1: sky state and day/night

### 5.1 Time of day

Integer minutes t in [0, 1440) of local solar time. `--time HH:MM` or a preset name; the presets, in cycle order:

| Preset | t | Sun elevation (approx.) | Use |
| --- | --- | --- | --- |
| `dawn` | 06:00 | +3.6° | low warm light from the east |
| `morning` | 09:00 | +29.7° | |
| `noon` | 12:00 | +42.5° | |
| `afternoon` (default) | 13:32 | 38.8°, azimuth 210.0° | V3D-07's sun within 0.3° (5.2) |
| `dusk` | 18:00 | +3.6° | low warm light from the west |
| `twilight` | 18:50 | −4.1° | blue hour, sun below the horizon |
| `night` | 23:00 | −32° | moon and stars |

Refusals: `--time <v>: HH:MM (00:00 to 23:59) or dawn, morning, noon, afternoon, dusk, twilight, night`. Key Y (flat) and the VR button of 10.3 step to the next preset in cycle order (from a non-preset time: the next preset later in the day); Shift+Y the previous.

### 5.2 Sun and moon direction (normative)

Constants `SUN_LAT_DEG` 52, `SUN_DECL_DEG` 4.5 (a fixed, season-less day; Q-V3D-14-1). Hour angle H = 15° × (t / 60 − 12). With φ, δ:

- sin e = sin φ sin δ + cos φ cos δ cos H; e the elevation.
- Azimuth A (0 north, clockwise, as V3D-07) = atan2(−cos δ sin H, sin δ cos φ − cos δ sin φ cos H) in degrees, taken into [0, 360).
- Sunrise and sunset at H0 = acos(−tan φ tan δ) (05:37 and 18:23).
- `sun_direction(t)` is the unit vector toward the sun in the viewer's frame (−Z north, +X east, +Y up), as V3D-07's `sun_direction(azimuth, elevation)`.
- **Moon** = −`sun_direction(t)` (a full moon opposite the sun; no phases, no calendar).

At 13:32 this gives A = 210.0°, e = 38.8° (V3D-07 r2: 210/39). U305 pins the values.

### 5.3 Light table (contract shape normative; values are starting points, tuned on pictures and recorded in the revision note)

Rows by sun elevation e; between rows every value is interpolated linearly in e (doubles); below −18° the −18° row, above 60° the 60° row. Colours are sRGB triples.

| e | Sun energy | Sun colour | Ambient energy | Ambient colour | Sky zenith | Sky horizon (= fog colour) |
| --- | --- | --- | --- | --- | --- | --- |
| −18 | 0 | | 0.22 | (0.30, 0.36, 0.52) | (0.010, 0.014, 0.030) | (0.035, 0.045, 0.075) |
| −8 | 0 | | 0.26 | (0.34, 0.38, 0.55) | (0.030, 0.040, 0.090) | (0.10, 0.10, 0.16) |
| −3 | 0 | | 0.38 | (0.50, 0.48, 0.60) | (0.10, 0.13, 0.25) | (0.45, 0.33, 0.30) |
| 0 | 0.15 | (1.00, 0.55, 0.32) | 0.50 | (0.62, 0.58, 0.64) | (0.18, 0.24, 0.40) | (0.78, 0.52, 0.38) |
| 6 | 0.45 | (1.00, 0.78, 0.58) | 0.65 | (0.68, 0.70, 0.78) | (0.24, 0.36, 0.58) | (0.74, 0.66, 0.60) |
| 20 | 0.72 | (1.00, 0.93, 0.84) | 0.78 | (0.70, 0.74, 0.82) | (0.30, 0.42, 0.62) | (0.66, 0.66, 0.68) |
| 39 | **0.83** | (1, 1, 1) | **0.8** | **(0.70, 0.74, 0.82)** | the procedural sky's top colour (W90) | **(0.6463, 0.6558, 0.6708)** |
| 60 | 0.86 | (1, 1, 1) | 0.8 | (0.70, 0.74, 0.82) | as 39 | as 39 |

The bold values are V3D-07 9.1 and V3D-08's `SKY_HORIZON_RGB`, so the 39° row reproduces today's light. `ambient_light_sky_contribution` stays 0.4. The sun's energy reaches 0 at −3°; the `Sun` node is hidden below −6°.

### 5.4 Sky

A sky shader (`shader_type sky`, a C++ string `atmosphere_sky_shader_code()`) replaces the `ProceduralSkyMaterial` when the sky item is on:

- Gradient zenith → horizon by the view direction's elevation (5.3's two colours), the ground below the horizon as V3D-08 `apply_fog` sets it (sea mixed toward the fog colour), so the sea and fog still meet the sky with no edge (T195).
- Sun disc (0.55° radius, soft edge) and a warm glow around it scaled by (1 − e/20) for e in [0, 20]; moon disc (0.6°) with a fixed CC0-free procedural mottling (value noise on the disc), visible when the moon's elevation > −2°.
- **Stars**: a hash of the view direction quantised on a cube of 1024 cells per face (`mix`-style integer hash in GLSL on `ivec3`), one star per cell with probability 6 %, brightness from the hash, a soft disc of radius 0.035° (about 1.4 pixels of the Quest 3 eye at 2368 px over 104°, so no star is sub-pixel and none twinkles under head motion); faded in from e = −6° to −12°. Overcast weather hides them by its cloud cover.
- **Clouds** (static, R4): two octaves of value noise on a plane 2,000 m above the camera, projected by the view ray; cover per weather (8.2) plus the moor mood (6.4); lit by the sun colour from the sun side, grey beneath. No drift (r19: they drift with the wind, 5.11).
- **Haze**: the depth fog of V3D-08 (`FOG8_*`) stays, its colour now the horizon colour of 5.3 times the weather and mood terms (6.5, 8.2); begin, end and density from 6.5.
- The sky radiance is updated only when time, weather or mood changes (`Sky.process_mode` automatic with no `TIME` in the shader, W91), never per frame.

### 5.5 Lights

`Sun` (existing) takes 5.2's direction, 5.3's energy and colour × the weather and mood factors. A new `DirectionalLight3D` "Moon": direction 5.2, colour (0.62, 0.70, 0.92), energy 0.10 × (smoothstep from moon elevation 0° to 10°) × weather factor. **Shadows (R7):** the sun casts while e > −2°; below, the moon casts with the sun's shadow settings; the other has `shadow_enabled` false. The global `unmapped_sun_toward` (V3D-13 18.2) follows the light that casts.

### 5.6 Night is readable (acceptance)

At `night`, clear weather, at the check's pose (12.2 T182) the picture's mean luma is in [18, 70] of 255 and the 10th percentile above 6; `twilight` is brighter than `night`, `dusk` brighter than `twilight`. The flat window and the headset use the same values (no exposure adaptation: auto exposure is off).

### 5.7 Stereo

Sky, sun, moon and stars are at infinity: each eye samples its own view direction, with no disparity. Fog is per pixel from each eye's depth. Lights and shadows are shared by both eyes (one shadow pass, V3D-10 7.3).

### 5.8 Cost cap (part 1)

**≤ +0.4 ms own median and ≤ +0.4 ms p99 at 2048 in VR** (M1 and M2 against G0's build). The sky shader draws once per eye per frame at full resolution; if over the cap, Godot's quarter-resolution sky pass (`AT_QUARTER_RES_PASS`, W92) for clouds and stars is the first cut.

### 5.9 Part 1 as built (r4, 2026-12-13)

Pictures, logs and scripts: `~/.cache/the-unmapped/out/v3d14/p1/` (`sheet-forest.png`, `sheet-mount.png`, `sheet-pool.png`, `sheet-rock.png`; `round*.txt`; `bench/`).

**Readings.**

- The default sun. The formula of 5.2 gives 210.0/38.8 at 13:32; the viewer draws `afternoon` at exactly V3D-07's 210/39 (`sun_angles_shown`), every other time at the formula's angles, so the default picture is byte-identical to the part-0 build at all four check poses (forest start, mountain, pool, stream bank; `same.py`, 0 pixels differ).
- The sky shader's first branch (`atm_on` false, the default afternoon) is Godot 4.7.2's `ProceduralSkyMaterial` shader text as the engine generates it, with `render_mode use_debanding`; the scene's procedural material's parameters are copied into it at start. The second branch is 5.4's gradient, glow and (part 4) clouds.
- The sun disc, the moon disc and the stars are drawn outside the radiance pass (`!AT_CUBEMAP_PASS`): the ambient light and reflections never see them. The moon light is `SKY_MODE_LIGHT_ONLY`, so it never enters the sky shader's light list.
- **Stars** (as built, changed from 5.4): one star in 0.12 % of the cube's cells (about 1,300 a face, against 6 % in r1, which read as a dense field of large dots); brightness 0.08 + 0.62 b⁴ (few bright stars, none saturating); a point exp(−k²) of radius `STAR_RADIUS_DEG` 0.035° in VR and at least 0.7 pixel in a flat window (`STAR_MIN_PIXELS`); anchored to the view direction (no screen-space term), so they do not crawl when the head turns.
- **Horizon** (non-default presets only): the sky's lowest 2° (EYEDIR.y 0 to 0.035) blend down to the far sea as the depth fog draws it, mix(sea as lit, horizon colour, `FOG8_DENSITY`) computed in linear colour as Godot's fog does, and the sky's ground below the horizontal takes the same colour (uniforms `atm_far_sea`, `atm_fog_density`, `atm_horizon_blend`, the last 0 with the fog off). The uniforms `ground_*_color` stay the sRGB mix of T195. At night the raised horizon colour of the −18 and −8 rows (below) gives a low glow that the fogged far land shares, so the horizon reads against moonlit ground.
- **The sky step** of the default picture (a hard horizontal edge about a sixth of the way down at the mountain pose, in V3D-13's picture too): the procedural sky switches at the horizontal (`step(0.0, EYEDIR.y)`) from its horizon colour to the ground colour, while the sea plane below it reaches nearly to the horizontal under the depth fog, which stops at `FOG8_DENSITY` 0.75 and mixes in linear colour; so the far sea is always lighter or darker than the sky just above it, and a raised camera shows the edge. Left as it is in the default picture (no change allowed there); removed at the other presets by the blend above.
- **The dusk streak** (a bright column below the low sun on the mountain sheet): the sun's GGX highlight on the sea behind the far coast (`SPECULAR = 0.25` in the water shader; with it set to 0 the column goes and nothing else changes). It is on water, so it stays; its lower end is cut by the coastline, which is why it seemed to stand on land.
- **Night light values** (rows of 5.3 as built; columns e, sun energy, ambient energy, ambient colour, zenith, horizon): −18: 0, 0.85, (0.44, 0.52, 0.73), (0.022, 0.030, 0.062), (0.13, 0.15, 0.22); −8: 0, 1.05, (0.50, 0.55, 0.76), (0.035, 0.045, 0.100), (0.16, 0.16, 0.23); −3: 0, 1.15, (0.58, 0.55, 0.68), (0.10, 0.13, 0.25), (0.45, 0.33, 0.30); 0: 0.15, 0.95, (0.62, 0.58, 0.64), (0.18, 0.24, 0.40), (0.78, 0.52, 0.38). The rows from 6 up are 5.3's. `MOON_ENERGY` 0.45 (5.5's 0.10 left the night unreadable). Ambient energy above 0.8 at twilight is the blue hour's light: without it twilight was darker than night under the moon at the steep-rock pose. (r10, 6.16: ambient −18 0.55, −8 0.80, −3 1.05, `MOON_ENERGY` 0.30.)
- **T182, T183 and T194 by hand** (the headless check runs on the dummy renderer and cannot measure brightness), seed 42, 1600 × 900, `--hud off`:

| Pose | dusk | twilight | night | noon |
| --- | --- | --- | --- | --- |
| T182 pose (1024, start) | 69.3 | 38.6 | **27.0** (p10 13.9) | 91.9 |
| forest start (2048) | 50.2 | 32.6 | 28.4 (p10 19.2) | 78.6 |
| `--at 787 1643 --heading 288 --above 82` | 73.2 | 48.8 | 42.5 (p10 15.2) | 107.9 |
| `--at 811 1566 --heading 81 --above 1.2` (steep rock) | | 21.1 | 20.2 (p10 10.3) | 50.5 |
| `--at 901 1713 --heading 150 --above 1.2` (pool) | 28.9 | 22.9 | 19.4 (p10 4.6) | 49.2 |

  T182 passes with margin (27.0 in [18, 70], p10 13.9 > 6; night about 29 % of noon); twilight > night and dusk > twilight at every pose. T183: horizon R/B at dawn and dusk 1.23 × noon's (≥ 1.15). T194: `--bench` on the 1024 world prints `UNMAPPED-TERRAIN-BENCH: atmosphere: base 33.4, +sky 33.5, +moods -, +wind -, +weather - (300 frames each, mean; max 50.7)` (five figures; the parts not yet built print `-`; Xvfb frame times, not a cost measure).

**Cost** (5.8; stereo proxy, quality `vr`, seed 42 at 2048, GPU ms, the 10th percentile of each still run's 300 frames or the GPU median of each `--perf all` path, the median of four alternating rounds; "before" is the part-0 build's run copy, the faithful baseline, not `UNMAPPED_ATMOSPHERE=off`):

| Pose | before | afternoon | dusk | night | worst − before |
| --- | --- | --- | --- | --- | --- |
| stream bank `--at 910 1627 --heading 54 --above 1.2` | 5.98 | 5.96 | 6.01 | 5.94 | +0.03 |
| forest start | 4.48 | 4.47 | 4.43 | 4.50 | +0.02 |
| `--at 787 1643 --heading 288 --above 82` | 5.04 | 5.03 | 5.04 | 5.12 | +0.08 |
| `--at 811 1566 --heading 81 --above 1.2` | 5.12 | 5.09 | 5.08 | 5.12 | +0.00 |
| path walk | 5.70 | 5.70 | 5.70 | 5.70 | +0.00 |
| path rough | 5.80 | 5.80 | 6.00 | 5.90 | +0.20 |
| path mountain | 4.80 | 4.80 | 4.80 | 4.90 | +0.10 |
| path far | 5.40 | 5.40 | 5.50 | 5.40 | +0.10 |
| path fly | 4.85 | 4.85 | 4.90 | 4.90 | +0.05 |

Every figure is within the cap of +0.4 ms (the paths' medians are printed to 0.1 ms, so their +0.1 and +0.2 are one or two steps of that rounding); part 1 uses at most half its cap, so Q-V3D-14-5's showing to Paul is not triggered. M1 (headset own time) is Paul's to measure.

**W items of part 1.** W90: the procedural sky's top colour is (0.385, 0.454, 0.55), Godot 4.7.2's default, used as the 39 and 60 rows' zenith. W91: the shader has no `TIME` and no `POSITION`, and the sky runs in `PROCESS_MODE_AUTOMATIC`; the radiance is redrawn when a uniform or a light changes (time steps), not per frame. W92: `AT_QUARTER_RES_PASS` was not needed (cost within the cap) and is not used. W97: the water shader reads no sky or sun uniforms; water is lit by Godot's lights and reflects the radiance cubemap, so at dusk the sea shows the sun's highlight (the streak above) and the warm sky, at night the pools turn blue-grey under the moon with small moon glints, and neither stars nor the moon disc appear in water (they are outside the radiance pass). Acceptable for part 1; a reflected moon would need the disc in the radiance pass or the water shader to draw it. W98: the left X is read as `ax_button` on the left controller (`terrain_preview_vr.cpp`); only the headset can confirm it under SteamVR.

### 5.10 Part 1 follow-ups (r5, 2026-12-13, Paul's headset review)

Pictures, logs and scripts: `~/.cache/the-unmapped/out/v3d14/p1b/` (`sheet-a-shadow.png`, `sheet-b-glints.png`, `sheet-c-clouds.png`, `r1` to `r4`, `scripts/`).

- **Sparkle on the snow's shadows (A).** Not a time-varying dither: with a still camera two frames are identical before and after (max pixel difference 0, flat and stereo proxy, morning snow pose). Godot 4's soft directional filter turns its sample disc per pixel by `quick_hash(gl_FragCoord.xy + taa_frame_count)`, and `taa_frame_count` is 0 without TAA (in the multiview path it is never set). The pattern is fixed to the screen, so in the headset it slides over the world with every small head movement and differs between the two eyes, which reads as sparkle. As built: `--shadow-filter auto|soft|hard` (default auto: the hard filter, one bilinear comparison with no per-pixel term, in stereo, headset or proxy; the flat window keeps the project's soft filter, so the default flat pictures are unchanged). The cost goes down. Trade-off: shadow edges in the far split show texel steps (world-fixed, stable); `--shadow-filter soft` restores the old look for comparison. (r8: the hard filter in stereo is withdrawn; the remaining noise was the fit far from the origin, 6.13.)
- **The straight band (A).** A true shadow: the snow ridge behind the viewer (morning sun at azimuth 126°, behind the camera at heading 337) whose crest is a straight facet edge of the terrain; the tree whose shadow lies above the band stands on that ridge, so its trunk shadow starts at the band's edge. It stays with `--veg-shadows off`, and it is gone at noon. Not changed.
- **Glints in shadow (B).** At twilight the moon casts (sun at −4.1°, moon at +4.1°, energy 0.18); its shadows are about 14 times the height of the caster, so the trees that should shade the pool stand 100 to 200 m away, past LOD 0, where the vr quality drops the trees' shadow cards (`--veg-shadows cards`, V3D-10 8.2). Shadows to 1,500 m in 4 splits keep the glints; `--veg-shadows on` removes most of them. Its cost (stereo proxy, GPU p10, three alternating rounds): pool at twilight 5.31 → 5.57 ms (+0.26), stream bank at dusk 6.02 → 6.18 ms (+0.16), measured before the GPU was taken for other use, over the +0.1 ms cap, so nothing is changed. The highlights already scale with the light's energy (Godot's GGX term times the moon's 0.18); they are bright because the water is smooth, as a real moon glade is. At night (moon high in the south) the pool shows none.
- **Clouds (C).** Static fair-weather clouds drawn by the sky shader in the view only (`!AT_CUBEMAP_PASS`), so they cast no shadow and change neither the ambient light nor reflections: three octaves of value noise on a plane 2,000 m up seen by the view direction (cells of 1,000 m; at infinity, so no swimming with the head and no disparity between the eyes; no `TIME`); the finest octave fades out toward the horizon; alpha 0 below 5° (y < 0.087), full by 9.8°, and their colour sinks into the horizon colour toward the horizon. Lit from the light's side (the sun while it casts, else the moon) by a second sample toward the light; lit colour the sun's colour × (0.55 + 0.43 × sun energy/0.83) by day, the horizon × 1.15 plus the moon's colour by night, warmed by the low-sun glow; shade 0.6 × horizon + 0.3 × zenith. The one parameter part 4's weather table drives is the cover, `CLOUD_COVER_FAIR` 0.30 (the share of the sky above the threshold, `cloud_threshold(cover)` from the noise's measured distribution); measured share in a picture at pitch 60: 32.8 to 33.7 % at every time. The default afternoon now has clouds (the lead's decision): against the part-0 pictures only the sky rows differ (rows 0 to 77 of 900 at all four check poses); with `--clouds off` all four are byte-identical. 8.2's clear row (cover 0.15) is to be restated by part 4.
- **Cost (C and the whole of part 1):** not measured: the machine's GPU was taken for other use during the bench, so its figures are invalid; to be run by the lead with `scripts/bench.sh` (the part-0 build as before).

### 5.11 Clouds that drift with the wind (r19, Paul's headset run of 2026-12-18)

Paul: "the clouds above don't ever move, they probably should move in the direction the wind takes them." The cloud layer of 5.4 (clouds, the overcast's coarse texture) moves on its plane toward the wind's direction (7.1's D8 direction, the way the rain slants and the mist drifts) at **v_c = 12 + 36 s / 1000 m/s** on the plane 2,000 m up (r20, Paul: "too slow, increase it by 50%"; r19 was 8 + 24 s / 1000), s the wind's strength at the head (7.1, with the moods). At the moods' zero weights: clear 21 m/s, light clouds 22.8, overcast 26.4, rain 33.6, storm and snowstorm 48, snow 24.6; overhead that is 0.6° a second in clear weather and 1.4° in a storm. Normative:

- The offset o (km on the plane, the sky shader's unit) is summed on the CPU over the stage clock t (R4): a step forward adds dir v_c Δt / 1000; a clock that stands or is set back (and the first frame) sets o = dir v_c t / 1000. So a change of strength (a weather step, a mood) changes the speed, never the place: no jump. `cloud_drift_step` (`weather.hpp`).
- v_c is 0 with the sway off (`--wind off`, Alt+Z, `--look-v3d13 wind`): the clouds stand. With a fixed clock (`--wind-time`, scripted pictures, every check) o = dir v_c t stays put; at t = 0 (checks, screenshots without `--wind-time`) it is 0, so every earlier picture is unchanged.
- The offset is the global shader parameter `unmapped_cloud_off` (vec2), set when it changes; the sky shader samples the cloud field at p − o. Clouds are drawn in the view only (5.10), and a global parameter changes no material, so the radiance is never redrawn for the drift (W91) and the cost is one vec2 subtraction. Both eyes read the same global: identical in stereo.
- The look at any instant is r5's (the light side, rim and thickness are computed on the shifted field), so the pink dusk clouds of clear and light clouds stay as they are.



### 6.1 Moods and their sources

The shown year Y is V3D-05's (the year corruption already uses). Biome keys are those of table `biome` (P1-04).

| Mood id | Indicator I(cell), per mille | Source |
| --- | --- | --- |
| `corrupt` | max(c, 600 on `blighted_waste`) | c: the corruption grid of V3D-09 7.3 (0 when key X turns corruption off, or with no history) |
| `mist` | 1000 on `marsh` and `fen`; 700 on `wet_woodland` | layer `biome` |
| `moor` | 1000 on `highland_moor` | layer `biome` |
| `steppe` | 1000 on `steppe` | layer `biome` |
| `canopy` | 1000 on `temperate_forest` and `wet_woodland` | layer `biome` |
| `high` | 1000 on `alpine` | layer `biome` |
| `fairy_standin` | max(350 on every cell of a region held at Y by a civilization of race `faerie`; for each settlement standing at Y owned by a faerie civilization or with a faerie share ≥ 500 per mille in `settlement_race`: 1000 × `corruption_fall`(d, 150, 700) / 1000) | tables `region_control`, `settlement`, `settlement_race` through the timeline (`region_holder`, `settlement_races`; the exact reader calls to be confirmed by the engineer, W93) |

**`fairy_standin` is a stand-in.** The world file has no enchantment layer; faerie presence is read from who holds the land and who lives in a settlement. Its status text, option name and code names carry `standin` until the generator writes such a layer (proposals entry "an enchantment or mood layer", 2026-12-12). A world without faeries at Y gives `fairy_standin: none`.

### 6.2 Kernel weight per cell (integer, normative)

R = `--mood-radius` in metres (default 160, 64 to 512). For a cell c and every cell q with centre distance d = isqrt((16 Δx)² + (16 Δy)²) m < R: weight w = R − d. K_m(c) = Σ w I_m(q) / Σ w, int64, truncating; cells outside the map are left out. Visited in row-major order of q.

### 6.3 Mood weight at the head (integer, normative)

Head position (X, Z) in mm; cell centres at 16000 (x − N/2) mm (V3D-12 3.1). i0 = floor((X + 8000 N) / 16000) (integer floor division; the cell whose centre is at or west of X), clamped to [0, N − 2]; likewise j0 from Z; fx = X − centre(i0), fz likewise, each clamped to [0, 16000]. With S = 16000:

W_m = (K(i0, j0)(S − fx)(S − fz) + K(i0+1, j0) fx (S − fz) + K(i0, j0+1)(S − fx) fz + K(i0+1, j0+1) fx fz) / S², int64, truncating.

Altitude terms, with a = the head's height above the drawn ground in mm (`ground_top`):

- ground factor g = 1000 for a ≤ 40 m, 0 for a ≥ 300 m, linear between (integer, truncating); `corrupt`, `mist`, `moor`, `steppe`, `fairy_standin`: W' = W × g / 1000.
- canopy factor h = 1000 for a ≤ 12 m, 0 for a ≥ 35 m; `canopy`: W' = W × h / 1000.
- `high`: W' = max(W, 1000 − g) (flying high is clear).

K is cached per cell (at most 16 cells kept) and computed on the main thread only when the head enters a new cell: 4 cells × at most 441 terms. W' is continuous in position (bilinear of fixed values) and changes by at most 1000 × 16 / R per 16 m (R6).

### 6.4 Mood targets (values are starting points, tuned on pictures; shape normative)

| Mood | Fog end V_m | Fog begin | Fog colour | Sun × | Ambient × | Saturation Δ | Other | Wind Δ (per mille) |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `corrupt` | 1,100 m | 40 m | (0.26, 0.28, 0.25) | 0.50 | 0.62 | −0.18 | | −150 (r13: −105) |
| `mist` | 900 m | 20 m | horizon × 1.08 (lighter) | 0.85 | 1.00 | −0.05 | height fog 6.6 | −100 |
| `moor` | 2,500 m | 150 m | horizon toward grey (0.60, 0.62, 0.64) | 0.75 | 1.00 | −0.06 | cloud cover +0.5 | +100 |
| `steppe` | extends: × 1.6 | × 1.6 | base | 1.00 | 1.00 | 0 | | +300 |
| `canopy` | 1,800 m | 60 m | (0.42, 0.50, 0.38) | 0.80 | 0.85, ambient colour toward (0.55, 0.68, 0.50) | −0.03 | | −200 (r13: −115) |
| `high` | extends: × 1.5 | × 1.5 | toward zenith colour by 0.2 | 1.05 | 1.00 | +0.04 | | +200 |
| `fairy_standin` | 3,000 m | 100 m | (0.80, 0.82, 0.70) | 1.00 | 1.10, ambient colour toward (0.80, 0.86, 0.74) | +0.10 | `fog_sun_scatter` 0.25 | 0 |

### 6.5 Combination (normative)

Base values come from time (5.3) and weather (8.2): fog end V_b, begin B_b, colour C_b, factors 1. With w_m = W'_m / 1000:

- Reducing moods (`corrupt`, `mist`, `moor`, `canopy`, `fairy_standin`): V_r = min(V_b, min_m lerp(V_b, V_m, w_m)); B likewise with B_m. Order-independent.
- Extending moods (`steppe`, `high`): V = V_r × (1 + max_m w_m (k_m − 1)); B likewise.
- Sun and ambient factors: products of lerp(1, f_m, w_m) over every mood (order-independent).
- Colours (fog, ambient tint): lerp in the fixed order corrupt, mist, moor, canopy, fairy_standin, high, each by w_m.
- Saturation: the grade's `GRADE_SATURATION` + Σ w_m Δ_m, clamped to [0.35, 0.85].
- **Readability floor**: the ambient energy never falls below the night row of 5.3 (0.22), whatever the moods.

The fog's density stays `FOG8_DENSITY`, its curve `FOG8_CURVE`; only begin, end and colour move, so the far sea and sky ground take the same mix as now (`apply_fog`).

### 6.6 Ground mist (mist mood)

Godot's height fog (expected to apply in depth mode as in exponential, W94): `fog_height` = the drawn ground under the head + 6 m, `fog_height_density` = 0.08 × w_mist (0 when w_mist is 0). It thickens fog on ground below that level wherever it is in view, so low fen ground reads as lying in mist while rises stand out.

### 6.7 Fog techniques compared (the default is the cheap one; the choice stays measurable)

| Technique | What it gives here | Stereo | Cost in VR at 2048 (expected; measured in part 2) |
| --- | --- | --- | --- |
| Depth fog (today's, `FOG_MODE_DEPTH`) with mood-driven begin, end and colour | one fog for the whole view, set by where the head is; continuous as you walk | per pixel per eye from depth: correct | ≈ 0 (a few ALU in every material) |
| Height fog (Godot's `fog_height`, same pass) | ground-hugging mist in hollows and fens | correct | ≈ 0 |
| Volumetric fog (`volumetric_fog_enabled`, froxel grid) with `FogVolume` boxes over mist and corrupted cells near the head | real local fog banks seen from outside, light shafts | froxels per view (W95): cost about doubles | 1.5 to 4 ms; at quality `vr` likely over the whole stage's headroom |

**Default: depth fog plus height fog** (`--fog-mode depth`). `--fog-mode volumetric` builds the third (FogVolume boxes of 64 m over cells with K_mist or K_corrupt ≥ 500 within 400 m of the head, re-placed on cell change, world-anchored; `volumetric_fog_length` 400 m) so its look and cost can be measured once at G2 and shown to Paul; it is not on at `vr` unless Paul chooses it.

### 6.8 Stereo and comfort

All mood state is from the head centre (R5) and changes the environment's parameters, which every pixel of both eyes reads at its own depth: no fog plane or card is locked to the head. In fly mode the ground factor clears ground moods with altitude, so looking down from 300 m shows no mist over everything.

### 6.9 Cost cap (part 2)

**≤ +0.3 ms own median and ≤ +0.3 ms p99** at 2048 in VR with `--fog-mode depth`. The volumetric mode is measured and reported, not capped.

### 6.10 Part 2 as built (r6, 2026-12-13)

Pictures, logs and scripts: `~/.cache/the-unmapped/out/v3d14/p2/` (`sheet-corrupt.png`, `sheet-mist.png`, `sheet-moor.png`, `sheet-canopy.png`, `sheet-steppe.png`, `sheet-high.png`, `sheet-fairy.png`, `sheet-border.png`, `sheet-clouds.png`; rounds `r1` to `r4`; `scripts/`, among them `bench.sh` for the cost, not yet run). Code: `gdext/src/terrain/moods.{hpp,cpp}` (plain C++: 6.1 to 6.5, the options, the status text, the volumetric boxes), `terrain_preview_atmosphere.cpp` (the scene side), `apply_light` and `apply_fog` in `terrain_preview.cpp`.

**Readings.**

- **Where the moods act.** The weights W' are computed every frame at the head centre (`unmapped_camera`, R5) from 16 cached cell kernels; the environment is re-applied only when a weight has moved by at least `MOOD_APPLY_STEP` 4 per mille since the last application, or has reached 0 or 1000 (so the base is restored exactly), at most once a frame. Each application sets the casting light's energy (sun, or moon at night: "Sun ×" acts on whichever casts), the ambient light, the fog's begin, end, colour, height fog and sun scatter, the grade's saturation and the moor's cloud cover; the sky's ground and far-sea colours and the cloud cover are pushed to the sky material only when they change (every sky parameter change redraws the radiance), the cover only by steps of 0.01.
- **Zero weights are the old picture.** With every weight 0 the combination returns the base exactly (U311), and `apply_light`/`apply_fog` set the same floats as before: `--moods off` gives byte-identical pictures to the 4c73b872 build at the four check poses (forest start, mountain, pool, stream bank) with `--clouds off` at the default afternoon (`p2/ident/`, 0 pixels differ).
- **Smoothness.** W' is bilinear in the four cell kernels, so it never jumps on a cell edge. Measured with the engineer's aid `UNMAPPED_MOOD_WALK` (0.25 m steps at R 160): at most 2 per mille per 0.25 m, about 6 to 8 per mille per metre, across the moor-to-steppe border (746 m, `1058 1146` to `1098 1122`) and the forest-to-moor border by the start (644 m); 6.3's bound is 6.25 per metre plus 1 per mille of rounding a step. A full change from 0 to 1 takes about 300 m.
- **The mood colours of 6.4 are day colours.** Absolute fog colours (corrupt, moor, canopy, fairy) are scaled by the light level, the smaller of the horizon's luma over the 39° row's and `sea_light_factor` (r6 reading: otherwise a mood lightens the fog at dusk and night, since Godot's fog is unlit); mist's (horizon × 1.08) and high's (toward the zenith) follow the time already.
- **Ambient floor** is `AMBIENT_FLOOR` 0.22 (13 invariant 7), not the night row's ambient (0.85 as built in r4).
- **`blighted_waste`** has no cell on seed 42 at 2048 (the biome render counts 0); the dead wood by the start (`901 1713`, `852 1666`) is temperate forest under corruption from history (V3D-09), so `corrupt` there comes from the grid (0.73 at the pool), together with canopy 1.0. The 600 per mille of 6.1 is built and tested (U308) but not seen on this world.
- **Corruption reaches wide** around the start: the moor and forest next to it carry corrupt 0.6 to 0.8 (the lairs and ruins of the area, V3D-09 7.2). The tour's clean mood places are away from it.
- **W93.** The fairy stand-in reads `Timeline::region_holder` with `HistoryView::civilization_info(civ)->race` against the race of key `faerie`, and for each settlement `Timeline::settlement_state` (exists and ending 0 at Y; its owner) and `Timeline::settlement_races` (share ≥ 500). It comes from the corruption load (one history load; `load_corruption(..., FairyFacts*)`), or from its own load when key X has corruption off. Seed 42 at 2048 has 13 faerie-held regions and 27 faerie settlements at the end year (three faerie realms in two areas); the check world (seed 43 at 512) 1 region and 4 settlements.
- **W94.** Godot 4.7.2 applies the height fog in `FOG_MODE_DEPTH`: its amount is 1 − exp(−density × depth below `fog_height`), independent of distance, so a level 6 m above the ground put the walker's own feet in 38 % fog (`r1/fen-on.png`, the ground washed out). As tuned: `fog_height` = the drawn ground under the head + 2.5 m, density 0.05 × w_mist: about 12 % at the feet, about half in a hollow 10 m down.
- **6.7.** `--fog-mode volumetric` builds `FogVolume` boxes (64 m square, 24 m high, `FogMaterial` density 0.04 × K/1000) over the 4 × 4-cell blocks within 400 m of the head whose centre cell has K_mist or K_corrupt ≥ 500, re-placed when the head's nearest cell changes, children of the preview; the environment's volumetric fog is on with length 400 m and density 0 (only the boxes). It builds and draws (`r5/vol-cmp.png`: grey banks in the middle distance at the fen, darker than the depth fog since Godot lights the froxels); its look in the headset and its cost are not judged in this round (W95: the GPU was not available for timing); `bench.sh` measures it at the fen and the pool.
- **Status** (10.4) as built: `atmosphere: time 13:32 (afternoon, sun 210/39); moods corrupt 0.73, mist 0.00, moor 0.00, steppe 0.00, canopy 1.00, high 0.00, fairy (stand-in) 0.00; fog depth to 1800 m` (no wind or weather items until parts 3 and 4); `moods off` (`--moods off` or key I); `moods as V3D-13` (`--look-v3d13 moods`); `fairy (stand-in) none` with no faerie land.
- **Options and keys** as 10.1 and 10.2: `--moods on|off|<ids to turn off>`, `--mood-radius 64..512`, `--fog-mode depth|volumetric`, key I. `UNMAPPED_ATMOSPHERE=off` and `--look-v3d13 moods` turn the moods off.
- **Bench line:** `+moods` is not yet split out (it still prints `-`); `bench.sh` gives the cost against the 4c73b872 run copy (kept at `p2/game-4c73b872/`) and against `--moods off`.

**Values as tuned** (6.4 unless named; two render rounds for the moods): fog colour of `canopy` (0.44, 0.49, 0.42) (draft (0.42, 0.50, 0.38): far hills read green); ground mist 2.5 m and 0.05 (draft 6 m and 0.08, above); every other value as drafted. Mood on over off, mean luma, 1600 × 900 (`scripts/luma.py`):

| Place (tour stop) | Weights | afternoon | other time |
| --- | --- | --- | --- |
| dead wood pool `901 1713` (3) | corrupt 0.73, canopy 1.00 | 0.70 | noon 0.72 (T185: in [0.55, 0.85]) |
| fen `932 1301` (4) | mist 1.00 | 1.03 | morning 1.06 |
| moor `1058 1146` (5) | moor 1.00 | 0.94 | dusk 0.98 |
| forest `746 1730` (6) | canopy 1.00 | 0.84 | morning 0.85 |
| steppe `1098 1122` | steppe 1.00 | 1.00 (only the far distance changes) | dusk 1.00 |
| faerie wood `1700 1196` (7) | fairy 0.99, canopy 0.94 | 1.04 | dusk 1.25 (pale warm haze; 1.51 before the light-level reading) |
| mountain view `787 1643` (2) | high 1.00 | 0.98 | noon 0.98 |

**Clouds refined (r6, Paul's review of r5's "smooth blobs").** Five octaves of value noise (weights 0.42, 0.25, 0.17, 0.10, 0.06 at scales 1, 2.13, 4.71, 9.83, 20.3); the three finer ones are sampled on a frame turned by 37° and stretched 2.2 times along one axis, so edges break into streaks and wisps rather than round lobes or crumbs; each fine octave fades to its mean where its cells would be finer than about 0.3 pixel at that elevation (by the elevation only: fixed to the direction, no shimmer), which also thins the cover toward the horizon; alpha squared at the edges, × (0.55 + 0.45 smoothstep(0.10, 0.40, y)). Light: a coarse two-octave sample toward the light; thick cores take up to 0.8 of the shade colour × 0.9 (a darker base), thin edges on the sun's side a rim up to 1.35 × the lit colour. Still static, no `TIME`, view only, no shadow or light change; `--clouds off` unchanged. The cover stays the one parameter: `cloud_threshold` re-measured on the new noise (`scripts/cover2.py`); measured cloud share in pictures at pitch 60 (`r4/sky60*.png` against r5's `--clouds off`): 31.3 % afternoon, 32.1 % dusk, 30.4 % night (r5: 32.8 to 33.7 %). The moor's +0.5 drives the same parameter (0.80 at w 1).

**Tests.** U308 to U311 and U318's mood items in `gdext/tests/atmosphere_test.cpp`; T184, T186, T187 (no faerie land) on the 1024 check world's `--time night` run, and T184, T185 (fog end), T187 (seed 43 at 512, faerie land) on a new 512 run `--time noon`, with the refusals of `--moods`, `--mood-radius` and `--fog-mode`. The part-1 checks T180, T181, T195 now expect the light, fog colour and cloud cover as 6.5 combines them with the weights at the start. T185's luma ratio is measured by hand (table above), as T182 is.

**Only the headset can judge** (HA2): whether the dead wood reads as evil and still readable, whether mist, moor cloud, forest gloom and steppe distance are noticeable without tiring, whether the stand-in looks deliberate, and whether a mood change while walking is felt as smooth. Tour: `~/.cache/the-unmapped/out/vr/tours/moods-2048.txt`.

### 6.11 Part 2 follow-ups (r7, 2026-12-14, Paul's headset review of part 2)

Pictures, logs and scripts: `~/.cache/the-unmapped/out/v3d14/p2b/` (`sheet-1-shadow.png`, `sheet-2-clouds.png`, `sheet-3-deadwood.png`, `sheet-4-fen.png`, `sheet-4b-moor-fairy.png`; `hitch/`, `ident/`, `bench/`, `scripts/`). Tour: `~/.cache/the-unmapped/out/vr/tours/moods2-2048.txt`.

**1. Shadows that crawl on the snow (cause found; corrected and reduced in 6.13, r8).** The branch streaks are tree shadows (`--veg-shadows off` removes them) and the jagged edge is the boulder's. Godot's directional fit (`_light_instance_setup_directional_shadow`) takes the split's radius as the largest distance from its centre to the frustum corners, in world-space float, and snaps the map's origin to `unit = 4·(radius + expand)/texture_size`. At the snow pose (about 3.7 km and 10 km from the origin) the float rounding of `radius` changes `unit` by one ulp-order step when the head moves; multiplied by about 70,000 units, the grid moves by a fraction of a texel. Evidence: (a) a sub-pixel sway (`UNMAPPED_SWAY_SCALE=0.001`: 0.04 mm and 0.0015°) changes 0.9 to 1.1 per mille of the pixels by more than 12 levels, all on the branch streaks and the boulder's edge (`s2/diffmap-snow.png`), against 0.11 to 0.28 per mille at `--at 1024 1024` (near the origin) and about 0.3 per mille with vegetation shadows off; (b) a float32 simulation of Godot's fit (`scripts/fit.py`) gives up to 0.2 texel of grid shift for that sway, and for head movements of headset size a shift of up to 1.57 cm on the ground (median 0.28 cm) at the snow pose against 0 at the origin. Nothing in the extension removes it: a light roll fixes one axis only; a smaller first split or a 4096 atlas does not help (`UNMAPPED_SHADOW_FIT="0.25,4096"`: 1.5 to 2.2 per mille, worse; `"0.25,8192"`: 1.0 to 1.35); Terrain3D cannot be translated, so a floating origin is not possible. The shadow settings stay as built; the hard filter stays (5.10). The aids `UNMAPPED_SWAY_SCALE` (scales the sway) and `UNMAPPED_SHADOW_FIT="<split 1>,<atlas>"` stay for the next attempt. Fix to decide (proposals): a two-line engine patch (fit computed camera-relative) or a floating origin once Terrain3D allows it.

**2. Clouds.** Cover and colours as built. The rings came from the lit rim and the thickness following the full detail field, whose contour lines the rim drew; thickness and rim now follow the coarse field only (`tc = t − 0.165`, thickness `smoothstep(tc+0.02, tc+0.22, c0)`, rim `1 − smoothstep(tc−0.06, tc+0.14, c0)`), the core shade 0.60 (was 0.80). The overhead smear came from three fine octaves all stretched 2.2× along one direction; each now has its own direction (37°, 98°, 151°) and stretch 1.6. Two render rounds.

**3 and 4. Low-lying fog and sky haze.** Technique: a full-view transparent pass (one quad, `depth_test_disabled`, `fog_disabled`, priority 127) that reads the depth buffer, rebuilds each pixel's world position for each eye and integrates an analytic layer fog along the view ray: density × min(1, exp(−(y − top)/5 m)), with `top` = the 250 per mille quantile of the ground within the mood radius (a hollow's floor) + 5 m, clear for the first 6 m and ramped over the next 14 m, alpha at most 0.92. Chosen because it is world-anchored (no froxel grid, so nothing swims when the head turns), costs one full-screen pass, needs no sky parameter change (no radiance redraw), and shows fog lying in hollows and over water at 10 to 200 m while the ground at the feet stays clear; the volumetric mode costs 1.5 to 4 ms in stereo and its view-space froxels swim, and fog sheets show as planes in stereo. Godot's height fog is now 0 for every mood (the pass replaces it). Sky pixels take a haze in the same pass: `sky_haze` = the combined mood's extra depth-fog share at 1,500 m over the base share, rescaled to 0..1, times a vertical profile (1 at the horizon, 0.60 overhead, falloff 0.25), so the sky, sun and clouds haze with every mood that brings fog. Values: low fog 0.012 (mist), 0.011 (corrupt), 0.003 (moor), 0 otherwise. The corrupt mood: fog end 700 m, fog colour (0.36, 0.37, 0.27), the sun tinted (0.97, 1.00, 0.74), the ambient pulled toward (0.60, 0.66, 0.50), applied last in the colour order. Murky water: the water shader reads the corruption grid as an R8 texture (`murk_tex`, set only when the corrupt mood is on); a cell above about 200 per mille turns the water to (0.33, 0.325, 0.22) shallow and (0.15, 0.15, 0.095) deep, depth of sight 0.25 m, alpha at least 0.75, roughness 0.20, specular 0.18; water elsewhere is unchanged. Two tuning rounds of six.

**5. Hitch on a time step.** Cause: `apply_light` set the soft shadow filter quality on every time step, and Godot re-creates every scene pipeline on that call (about 30 ms render CPU in the headset log two frames after each step); the sky's radiance redraw is not it. It is now set only when the choice changes (`shadow_filter_sets()` counts it). Stereo proxy, 7 steps at the pool (`hitch/`): before, each step 14 to 19 ms frame interval and 9 to 12 ms render CPU two frames later, 2 frames over 11.1 ms; after, 0 frames over 11.1 ms, render CPU 1 to 2 ms.

**Identity.** With `--moods off --clouds off` at the default afternoon the four check poses are byte-identical to 28d5c9e0 (`ident/`).

**Cost** (stereo proxy, `scripts/bench.sh`, 2 rounds, median GPU ms):

| pose | before | after (moods on) | --moods off | after - before | after - moods off |
| --- | --- | --- | --- | --- | --- |
| water | 5.56 | 5.85 | 5.57 | +0.29 | +0.28 |
| forest | 4.19 | 4.17 | 4.17 | -0.02 | -0.00 |
| mount | 4.85 | 5.17 | 4.86 | +0.33 | +0.32 |
| rock | 4.82 | 4.83 | 4.81 | +0.01 | +0.02 |
| fen | 3.11 | 3.31 | 3.13 | +0.21 | +0.18 |
| pool | 4.50 | 4.81 | 4.52 | +0.31 | +0.29 |
| walk | 5.50 | 5.65 | 5.60 | +0.15 | +0.05 |
| rough | 5.60 | 5.70 | 5.60 | +0.10 | +0.10 |
| mountain | 4.70 | 5.05 | 4.80 | +0.35 | +0.25 |
| far | 5.30 | 5.40 | 5.40 | +0.10 | +0.00 |
| fly | 4.80 | 4.80 | 4.80 | +0.00 | +0.00 |

Before is 28d5c9e0 with its moods. Part 2 in total (after minus moods off) is over +0.15 ms at water, mount, fen, pool and mountain, and at mount +0.32 ms it is 0.02 ms over the +0.3 cap, within the two-round noise (about ±0.05). Nearly all the rise is the low-fog pass, which is drawn whenever a mood brings sky haze; a half-resolution pass, or a pass drawn only above a haze threshold with a fade, is the remedy if Paul's budget needs it.

**Checks.** T180 expects the sun colour times the corrupt tint; T186 expects Godot's height fog at 0, the pass drawn with the mist's low fog and a sky haze above 0.2, and no pass at zero weights; T196: murky water on with the corrupt mood and off when it is masked; T197: the seven time presets set the shadow filter at most once. Unit tests in `atmosphere_test.cpp` (r7 case): no fog, haze or tint at zero weights; haze grows with each fogging mood's weight; the low-fog table; the quantile; the pass's shader reads depth and has no `TIME`.

**Only the headset can judge:** whether the snow shadows' crawl is tolerable until the engine fix; whether the low fog reads as lying in the hollows and is comfortable in stereo; whether the dead wood now reads as evil and its water as foul; whether the fen sky is hazed enough.

### 6.12 Water and bog plants (r8, 2026-12-15, as built; Paul's headset review of part 2)

Paul: "more water/bog plants alongside the water wherever it's not running fast", and then "more grasses growing out of the water itself to disguise the straighter edges ... in the more still, slower moving water and towards the edges, not the deepest parts". The emergent margin comes first, the bank second. Pictures, logs and scripts: `~/.cache/the-unmapped/out/v3d14/bog/` (`sheet-1024.png` with the tour's stops and a fast mountain stream at `452 337`, `sheet-2048-a.png`, `sheet-2048-b.png`; rounds `r1` to `r5`; `ident/`, `bench/`, `scripts/`). Tour: `~/.cache/the-unmapped/out/vr/tours/bog-1024.txt`. Code: `gdext/src/terrain/bog.{hpp,cpp}` (plain C++), called from `cover_candidates_v9` (`cover.cpp`); `WaterFilter::piece_edge` (`water.cpp`).

**Plants.** No new assets: reed beds are the cover kind c10 (`sc_reeds`, its four atlas cells), sedges and rushes the tall grass c7 (`lp_tall_grass`) at 0.85 of its size. They are extra draws of their own (key `v3d-bogp`, appended after the ordinary cover of a cover cell), so `--bog-plants off` leaves cover byte for byte as before.

**Where (per 2 m cover tile, `bog_weight`).** Read at the tile centre: the ground (cover's `cover_ground_at`), the drawn slope, the rock relief, `rocky_at`, the depth of level water (lake, pool, channel), the distance to the nearest lake or pool edge (a 3-4 chamfer distance over the level grid's vertices with water over their drawn ground, outlets excluded, per cover cell with a margin of 14 m), and for the nearest ribbon and the nearest channel the distance past its wet edge, its white share q and its wet half width (`piece_edge`). Then:
- none on painted cells, rocky cells, scree, rock, snow and the rock bands (ids 9, 11, 12, 15, 16), a rock or snow overlay from blend 128, a rock overlay (11, 15, 16) from blend 64, rock relief of 100 mm or more;
- none within the reach of a stream or channel with q at least 0.45; a ramp from q 0.25 (slow water is q under 0.25: a calm strip's riffles reach 0.2);
- the **margin** (weight 3.0): in level water up to 0.40 m deep for reeds (full to 0.15 m) and 0.15 m for sedges (full to 0.05 m); in a slow stream up to min(1.2 m, 0.4 of its wet half width) in from the edge for reeds (full to half of it), 0.6 of that for sedges; or dry within 1.0 m of the edge. Margin banks may be steep (full to 0.25 m per m, none from 0.45); the ground factor is at least 800 (reeds) and 700 (sedges) in water, 500 and 700 on the dry edge;
- the **bank** behind (weight 0.7, full to 1.5 m, gone at 6 m plus 8 m times the marsh, fen and moor share of the 5 x 5 coarse cells around), ground factors per id (reeds: marsh and fen 1000, moor 850, grassland 450, heath 350, steppe 150, waste 80, none on forest floor and carr; sedges: fen and moor 1000, marsh 900, carr 600, grassland and heath 550, forest floor 250), slope full to 0.12, none from 0.30;
- times 1 + 0.5 x that wet share (fen and moor water gets the most).

**Draws.** Q8 per tile at weight 1000: reeds 300, sedges 260; times the weight, a clump factor (`cover_patch_keyed`, lattices 9 m and 6 m: 0 below 380, 1000 at 520, 2200 from 850: clumps with gaps, about two fifths bare) and `--cover-density`. A margin draw tries up to four keyed jitters and takes the first on the waterline (in level water within its kind's depth, in a stream within its kind's margin and not fast, or dry within 0.7 m of water); none on the line: no draw, so the margin's plants straddle the water's edge. A bank reed is not drawn within 5 m of a tree (the reed rule); a margin reed is. The water filter's cover and reed rules (which keep plants out of water) are not applied to these draws; boulders and water stones still exclude them. Each stands on `ground_height` - 0.05 m (the drawn ground or bed). Corruption: a draw is dropped with 0.3 x the dry share (ordinary reeds 0.7, so enough stay to hide the edge), browned by the dry share + 0.25 and shrunk by a quarter of the dry share.

**Option.** `--bog-plants on|off` (default on; refused otherwise with ": on or off"); off also with `--look-v3d09` and without the V3D-12 water (no filter).

**Identity.** `--bog-plants off` with `--moods off --clouds off` at the four part-1 check poses (forest start, mountain, pool, stream bank) is byte-identical to bad17c86 (`ident/`, 0 pixels differ).

**Cost** (stereo proxy, `scripts/bench.sh`, 2 rounds, GPU p10 median, on minus `--bog-plants off`): see the table below. All within the +0.3 ms cap and within the two-round noise.

| world | pose | on | off | on - off |
| --- | --- | --- | --- | --- |
| 1024 | fen stream `530 263` | 4.34 | 4.42 | -0.08 |
| 1024 | slow stream `449 707` | 4.53 | 4.57 | -0.04 |
| 1024 | lake shore `605 253` | 3.19 | 3.17 | +0.02 |
| 1024 | fen stream `565 252` | 4.09 | 4.12 | -0.03 |
| 1024 | calm river `890 414` | 4.55 | 4.63 | -0.08 |
| 2048 | water (stream bank) | 5.82 | 5.95 | -0.13 |
| 2048 | forest | 4.29 | 4.31 | -0.02 |
| 2048 | fen | 3.37 | 3.41 | -0.04 |
| 2048 | pool | 4.92 | 4.91 | +0.01 |
| 2048 | corrupted stream `853 1665` | 4.81 | 4.78 | +0.04 |

The plants add a few hundred card and tall-grass instances in view, below what two rounds resolve. Another engineer was benching shadows on the same GPU during the 2048 runs, so those figures may be disturbed (the negative differences are noise); the 1024 runs show the same picture.

**Tests.** U330 (`cover_test.cpp`): the rule at a point (margin and bank weights, the reach and the wet share, depths in level water, a slow and a fast stream in and beside it, a pool beside a fast and a slow channel, rock, scree, snow, rock bands, rocky cells, rock relief, overlays, steep and painted ground, forest floor, no water, the clump factor). U331 (`water_test.cpp`): on a pool fixture (PitStream), draws twice equal, every root at or under the drawn ground, every reed in water at most 0.40 m deep and sedge 0.15 m, some in the shallows, none in the pool's middle, none when off, none on rock, snow or scree ground, fewer on steppe than fen.

**Readings.** The red, steep banks of the stream at `910 1627` are not rock cover (no rock relief, no rock overlay at the water's foot), so reeds stand at the water's edge under them in the calm pool below the rapid; the rapid itself has none. The dead-wood "pool" at `901 1713` is a stream with a white rapid below it, so only its calm upper margin gets plants. The fen at `932 1301` was already a reed bed; the change there is small.

**Only the headset can judge:** whether the straight water edges now read as broken (Paul's dawn shot at `853 1665`), whether the margin is dense enough without looking like a hedge, whether the dull corrupted tussocks read as dead, and whether reeds standing in water look rooted.

**As built r9 (2026-12-16, Paul's headset review at 1024: "a bit too bright for the first stop"; "the clumps are a bit clumpy ... more sparse as they get further from the shore").** Pictures, logs and scripts: `~/.cache/the-unmapped/out/v3d14/reeds/` (`sheet-reeds-1024.png`, `sheet-boulders.png`, rounds `r1` to `r5`, `ident/`, `scripts/`; the 0153ca24 run copy `game-0153/`).

- **Why the reeds glowed (measured).** Not the light: moods, canopy shade and shadows reach the cards as they reach the ground. A plant's colour is the cover tint row of its tile's ground id, and a bog draw in the water stood on id 13 (water), which has no ground colour of its own: its tint row is white (luminance 1.0). The fern pass gives reeds their atlas hue times (ground luminance / atlas luminance)^(1/3), so on id 13 a reed was lifted 1.66 times (the atlas mean is 0.22; on fen 0.29 it is 1.10, on carr 0.096 it is 0.76), and a sedge (tall grass, ground colour times 1.15 over its mean) more. At the fen stream `565 252` the bank is carr: the reeds were 1.66 / 0.76 = 2.2 times too bright for the place. Fix at the cause: `BogPoint::tint`, the ground a plant takes its colour from, is the base, but on water the most common land ground of the 5 x 5 coarse cells around (ties: the lower id; none: shore 14). No global darkening: on open ground the tint row is the same as before. At `565 252` the reeds' 90th-percentile luma fell from 152 to 103 (the forest floor beside them 56 to 82); at the lake shore `605 253` and the grassland stream `449 707` (tint grassland) the change is small.
- **Density falls with distance from the waterline, both ways.** On the dry side the place weight is 3.0 x line + 0.7 x bank x (1 - line), line = 1 - smooth(`BOG_LINE_FULL_M` 0.25, `BOG_LINE_END_M` 1.8, distance past the edge) (before: 3.0 to 1.0 m, then a step to 0.7); the margin's ground floors scale with the line. In level water the weight falls with the distance in from the edge, `BogPoint::inward` (a second 3-4 chamfer distance on the level grid, to the nearest vertex with no water over its drawn ground; an outlet counts as water; none within the reach reads as far out): full to `BOG_IN_FULL_M` 0.8 m, gone at `BOG_IN_END_M` 6 m (before: by depth only, so a wide flat shallow bed grew lone tufts far out). Streams keep their margin rule (narrow). The closeness to the line (`BogWeight::reed_near`, `sedge_near`, per mille: the place weight over 3.0, times the depth factor in water) sets three things: the clump contrast, the clump size and the plant size. `bog_clump_factor`: the patch value mixes the coarse lattice (9 m reeds, 6 m sedges) with a fine one (3.5 m, 2.5 m; keys `v3d-bfnr`, `v3d-bfns`) by the closeness, through a soft factor (250 below 300, 1000 at 520, 1800 from 850; before 0 below 380 and 2200 from 850, two fifths bare), whose contrast fades to an even 1000 at the outer limit. So the line is a full belt with denser and thinner stretches and no bare gaps, behind and beyond it smaller, looser groups, and at the outer limit scattered single plants at `BOG_FAR_SIZE_PM` 700 of their size. The deep middle, fast water and rock stay as before.
- **Instances.** Bog draws in the cover cells loaded at the four stops, r8 rule against r9 in the same build (reeds + sedges): fen stream `565 252` 1,108 to 1,060, slow stream `449 707` 801 to 699, lake shore `605 253` 1,039 to 731 (the lake's far shallows thinned; the belt in view is about the same), fen `530 263` 1,957 to 1,949; in all 4,905 to 4,439 (-9.5 %). Draw calls unchanged (the same per-cell kinds). Not benched (the lead's quiet-machine run).
- **Identity.** `--bog-plants off --no-boulders` at `565 252` and `605 253` (1024, the default afternoon, moods and clouds on) is byte-identical to 0153ca24 (`ident/nb-*`, 0 pixels differ). Without `--no-boulders` 14 and 20 pixels differ near the horizon: distant boulders settled by 6.13 r9.
- **Tests.** U330 restated (full on the line, falling behind it; in water with `inward`; the soft clump factor); U340 (`cover_test.cpp`): the weight and the closeness fall steadily onto the bank to nothing at the reach and out into level water to nothing at 6 m or with no edge in reach, no step at the margin's dry end, deeper water lowers the closeness, the clump factor in full on the line, an even 1000 at the outer limit, its contrast halved at half closeness, and a lone peak away from the line far below one on it. U331's check of the pool's middle now reads the depth there (over the reeds' 0.40 m) and keeps reeds 2 m from it (before 4 m: with no bare gaps between clumps the shallows inside the depth rule get plants nearer the middle).

**Only the headset can judge (r9):** whether the reeds now sit in the dim stream's light without going dull on open shores, whether the belt still hides the straight edges, and whether the thinning away from the line reads as natural rather than as a fence of reeds along the line.

**As built r10 (2026-12-17, Paul's flat-screen review of r9 at 611 253: "looks like they were cleared from that space for some reason").** Pictures, logs and scripts: `~/.cache/the-unmapped/out/v3d14/shore/` (`sheet-shore.jpg`, rounds `r1` to `r6`, `scripts/`; the 46bd97b0 run copy `game-before/`).

- **What cleared the strip (found by reading and confirmed in pictures).** Two placement rules met at the shore. The bog belt (this section) starts at the drawn waterline and thins by 1.8 m. The ordinary cover's edge reeds (`reed_edge_q8`, `cover.cpp`) come from the coarse rings of `fresh_water_near`: ring 1 (the 16 m cells next to a lake's or river's coarse cell) at 3 reeds per tile, rings 2 and 3 at 0.55 and 0.2, and none on the coarse water cell itself (its tiles are id 13 or shore 14, outside ids 1 to 8). Where the drawn lake is smaller than its coarse cells, the land inside them is a bare strip between the waterline's belt and a dense second belt that starts at the next cell's edge; the rings' squares give its straight landward edges. The hard grass edge in the strip is the ground painting (shore 14 against grassland), not cover.
- **Fix.** With the bog plants on, the coarse rings' edge reeds are not drawn (`!in.bog`); the reeds at a water's edge are the bog rule's alone, one belt from the drawn waterline. The ground's own reed beds (marsh 512, fen 307, carr 77) and the slow strips' bank band are unchanged. In the bog rule: the dry side's line falls over `BOG_LINE_END_M` 3.0 m (r9 1.8), so the belt thins up the bank instead of ending in a row; a keyed patch field (`v3d-bstr`, 13 m, `bog_stretch_pm`: 600 to 1500 per mille) stretches the line's, the bank's and the shallows' distances, so the belt's inner and outer limits wander (capped at the reach the distances are computed to: 14 m for still water, 8 m for a stream); a dry tile in a coarse water cell (id 13) takes the larger ground factor of its own and the land around (`BogPoint::tint`), so a marsh lake's belt does not thin at the cell's edge. Engineer's aids: `UNMAPPED_BOG_R9=1` (the r9 shore reeds, for counting in one build), `UNMAPPED_COVER_COUNT=1` (reeds and tall grass per cover cell built).
- **Instances** (reeds c10 + tall grass c7 in the cover cells loaded at each place; r9 rule with `UNMAPPED_BOG_R9=1` in the same build, `r4/`, against r10, `r6/`): lake 611 253 3,331 to 2,360 (reeds 1,546 to 535); lake 605 253 2,903 to 1,922 (1,515 to 501); fen stream 565 252 3,017 to 3,076 (+2.0 %); slow stream 449 707 2,086 to 2,177 (+4.4 %); the `--at-water lake` shore 1,894 to 1,556. No place rises by more than 10 %; the lakes lose the second belt.
- **Tests.** U372 (`water_test.cpp`): with the bog plants on, every ordinary reed left is the ground's own bed or the bank band (none from the rings). U373 (`cover_test.cpp`): the stretch's range, the weight monotone in it and smooth across it, full on the line whatever it is, never past the computed reach; a dry id-13 tile beside marsh takes marsh's factor. T241 (`terrain_check_water.cpp`): at up to 40 lake shore cover cells, reeds per dry tile in 2 m bands past the waterline to 10 m (the distances come in the level grid's steps, so some bands are empty): no non-empty band above 1.15 times the non-empty one before it, the first above the last. On the check world: 2 to 4 m 309 reeds in 1,012 tiles, 6 to 8 m 2 in 716, 8 to 10 m 0 in 255.

**Only Paul's eye can judge (r10):** whether the single belt is dense enough by the lakes now that the second belt is gone (reed counts at the lake shores fell by about two thirds), and whether the thinning up the bank reads as natural.

### 6.13 Shadow noise far from the origin (r8, 2026-12-15, Paul's headset review of bad17c86)

Pictures, logs and scripts: `~/.cache/the-unmapped/out/v3d14/shadow/` (`sheets/shadow-1024.png`, `sheets/shadow-2048.png`, `sheets/boulder.png`, `r1` to `r5`, `scripts/`). Replay: the recorded head motion of Paul's traces (`20261215-183059.trace` from t 327.5 s, `20261214-071112.trace`) drives the stereo proxy one record per frame (the engineer's aid `UNMAPPED_SWAY_TRACE=<file>@<t0>`, with `UNMAPPED_SWAY_TRACE_HOLD=1` holding record 0 and `UNMAPPED_SWAY_TRACE_RELATIVE=1` applying the motion at the `--at` pose). Measure: the share of tree-shadowed pixels that change by more than T levels from one frame to the next, counting only pixels that change by at most 4 in the same replay with `--veg-shadows off` (so plain reprojection of the ground is not counted).

**Cause (measured).** The noise is the shadow map's texel grid moving under the world from frame to frame. Godot's directional fit (6.11 item 1) snaps the split's origin to a grid anchored at the world origin, computed in float32 from a radius whose last bits change with any head motion. A float32 port of the fit (`gdext/src/terrain/shadow_fit.cpp`, `godot_split_fit`) fed with Paul's recorded head motion at his snow pose (10.7 km out) moves the grid by a random fraction of a texel in 90 % of frames, median 0.25 texel, on both light axes (the second trace's pose). It is the same at 5.3 km, half the frames at 2.6 km, about none at 1 km. Holding the exact pose gives 0 changed pixels: the noise needs motion, and late frames (larger motion per frame) do not change its size, only its rate. It is not the V3D-14 look: it was there in the base build a022d34c (2048, afternoon, its soft filter: 42.8 % of tree-shadowed pixels change at T 4), and it is there on the 1024 world (6.3 km out at 880 660, morning, the setup of bad17c86: 55.8 % at T 4, 7.5 % at T 12). Near the origin (450 m out) the floor is 12.8 % and 0.4 %. What made it worse with V3D-14: the hard filter (r5) shows each texel step at full contrast, and the low morning sun makes long branch shadows whose thin lines break into dashes when the grid moves.

**Corrections.** 6.11 item 1 was wrong on two points: its simulation (`fit.py`) looked at one axis and a synthetic sway; with real head motion both axes move. And "a smaller first split does not help" holds only at the 4096 atlas: the jitter is at most half a texel, so a finer texel bounds it. 5.10's choice of the hard filter in stereo is withdrawn (below): it fixed the screen-fixed sparkle of the soft filter, but showed the grid jitter at full contrast.

**Fix (as built).**
1. The vr quality's first split 0.05 of the shadow distance (20 m, against 40 m) and a directional atlas of 8192 (`QualitySettings::shadow_split1`, `shadow_atlas`; the flat qualities keep 0.1 and 4096): the texel near the head goes from 3.4 cm to 0.86 cm across the light and 1.7 cm along it, so the jitter is at most about 4 mm on the ground.
2. The casting light is rolled about its own direction so that its coarse axis (y, half the texels in a two-split atlas) is perpendicular to the head's position: `roll = atan2(y·head, x·head)`, kept while the head stays within `SHADOW_ROLL_HOLD_M` 64 m of the line it was set on, then set again (`shadow_roll_next`; one basis change, no visible jump since the light's direction does not change). This removes the jitter on that axis (U335); the other axis cannot be rolled away.
3. `--shadow-filter auto` is the project's soft filter in stereo too: with texels four times smaller its disc and its screen-fixed pattern are four times narrower.
Option `--shadow-roll on|off` (default on). The aid `UNMAPPED_SHADOW_FIT="<split 1>,<atlas>"` still overrides 1.

**Numbers (share of tree-shadowed pixels changing per frame, 16 to 24 frames of the replay, T 4 / T 12).**

| Place | before (bad17c86) | after | reference |
| --- | --- | --- | --- |
| 1024, forest 6.3 km out, morning | 55.8 % / 7.5 % | 7.9 % / 0.0 % | near the origin (2048, 450 m): 12.8 % / 0.4 % |
| 2048, snow 10.7 km out, morning | 79.9 % / 28.4 % | 20.5 % / 0.6 % | |
| 2048, snow, afternoon | 98.7 % / 24.5 % | 9.0 % / 0.1 % | base a022d34c: 42.8 % / 0.2 % |

After is at or below the base build at the same pose and time and below the origin floor at 1024. Round 2 showed which part does what at the snow, morning: split 0.05 with 4096 or split 0.1 with 8192 halve the T 12 change; both together quarter it; the soft filter on a 4096 map is calm (T 12 1.5 per mille) but blurs the branches into smudges. On the picture the branch shadows are continuous lines with fine stair steps where they were dashes.

**Cost (GPU ms, stereo proxy, quality vr, the run's p10, median of 2 rounds; another engineer's bench shared the GPU during the first set).** Before is bad17c86's setup, after is r8's default.

| Pose | before | hard filter, split 0.05, 8192, roll | soft, split 0.05, 4096 | after (soft, 8192) |
| --- | --- | --- | --- | --- |
| 1024 `--at-forest` | 5.11 | 5.22 (+0.11) | 5.50 | 5.63 (+0.52) |
| 1024 forest 880 660 | 5.43 | 5.53 (+0.10) | 5.76 | 5.92 (+0.49) |
| 1024 rock 400 330 (first set) | 5.23 | | | 5.54 (+0.31) |
| 2048 snow 792 1649 (first set) | 5.16 | | | 5.50 (+0.34) |

The soft filter is most of it (+0.3 to +0.4 ms); the finer texels and the roll +0.1 ms. After is over the +0.2 ms the brief allows. The cheaper choice is `--shadow-filter hard` with the same texels: +0.1 ms, and at the 1024 forest 19.8 % / 1.5 % of tree-shadowed pixels change per frame (before 55.8 % / 7.5 %, soft 7.9 % / 0.0 %, origin floor 12.8 % / 0.4 %): much better than before, but not at the origin's level. Kept soft as the default because only it reaches the floor; the choice is the lead's (one line in `shadow_filter_hard`).

**Not fixed (inferred cost).** An exact fix needs the fit computed relative to the camera: in Godot about three lines (`_light_instance_setup_directional_shadow`), but a custom engine build, which this project does not make. A floating origin in the extension would need Terrain3D to move (it forces its own transform to identity, so a source patch or a re-import per shift) and every world-space placement and world-hashed shader (grass, plants, boulders, water, fog, wind) to take an offset: weeks, not days. Recorded in `proposals.md`.

**Near boulders (r8).** The rock shader multiplies in a world-space triplanar detail of the dry boulder texture (1.25 repeats a metre, strength 0.65, faded out between 6 and 18 m; `ROCK_DETAIL_*` in `boulders.hpp`; `--rock-detail on|off`, default on), so the rock keeps a grain at arm's length where its 1k texture is stretched over a 2 to 4 m model. The brightness is the rock's albedo, not the light: at Paul's fen pose the lit top is 2.3 times the ground's luminance in the render and 2.5 times in his shot, with the same light on both. Not changed. The loose triangles at a boulder's foot are the model's underside: 116 of `boulder_01`'s 4,000 triangles face downward in its lowest 15 cm, and a tilt of up to 20° on a slope lifts one side above the ground; flat-shaded and in shadow they read as loose pieces. Not changed here (a deeper sink on the tilted side, or a model with no underside, is the fix).

**Boulder base (r9, 2026-12-16, Paul's headset review).** The models are wider than the placement assumed: scaled to their slot's diameter, `boulder_01` is 0.73 d high with its rim up to 0.67 d from the centre, `rock_moss_set_01` 0.53 d and 0.64 d, `namaqualand_boulder_02` 0.57 d and up to 0.95 d, while `place_boulders` sinks by 0.3 x the placeholder shape's height x d (0.135 to 0.24 d) under the lowest ground at five points 0.5 d apart. A tilt of up to 20° per axis (about 28° in all) lifts such a rim by up to 0.45 d, and on a slope the downhill rim stands over lower ground. Fix (`settle_boulder`, `boulders.hpp`): after that placement, b.y is lowered until every sample point of the boulder's draw set (`RockShapes`, `rock_samples` of the model the boulder is drawn with, via `boulder_set`) in its lowest `BOULDER_UNDERSIDE_SHARE` 0.15 of the height lies `BOULDER_UNDERSIDE_BURY_M` 0.02 m under the drawn ground at its own place, with the boulder's yaw, tilt and size. If that needs more than `BOULDER_TILT_SINK_MAX` 0.12 d below the placed height, the tilt is reduced to 0.7, 0.4 and 0 of itself in turn and the first that fits is kept; with no tilt the extra sink is capped at that bound. b.y never rises, so the old guarantee (the lowest point under the ground at the five points) holds. Placement, footprints (cover and trees give way), collision and picking read the settled boulder, since all of them call `place_boulders` (`BoulderInputs::shapes`, set with `rock_shapes_open`). Counted over the boulders placed at the two check poses (1024 `475 449`, 2048 `933 1297`): about half sink deeper, by 0.031 to 0.033 d on average (p90 0.10 d, at most 0.96 m on an 8 m boulder), 14 % have their tilt reduced (4 % to none), 2 to 3 % reach the bound (their underside may still show on steep ground). Test U341 (`rock_footprint_test.cpp`): on flat and 0.25 m per m ground with a wide synthetic piece, never raised, never past the bound, the tilt only shrunk by a listed step, the band under the ground whenever the bound is not reached, deterministic, an untilted piece on flat ground unchanged, no samples no change.

### 6.14 Fairy motes and a lighter fairy haze (r9, 2026-12-16, as built; Paul's headset review of part 2)

Paul: "I think [the haze] generally works in the evil scary areas. Maybe in the fairy areas not so much. Maybe we need some particle effects to really sell it there. Like fireflys at night and sparkles." So the fairy stand-in's haze is lighter and two kinds of world-anchored particles carry the place: **fireflies** at night (fewer at dusk and twilight) and pale **sparkles** by day. Still a stand-in (6.1): the option is `--fairy-motes`, the code `motes.*` reads `fairy_standin`. Pictures, logs and scripts: `~/.cache/the-unmapped/out/v3d14/fairy/` (`sheet.jpg`: wood before and after at noon, dusk and night, twilight, the 2048 wood, two frames a second apart at night and at noon, the stream and the shore; rounds `r1` to `r3` and `r5`, `final/`, `ident/`, `bench/`, `scripts/`). Tour: `~/.cache/the-unmapped/out/vr/tours/fairy-1024.txt`. Fairy places used: seed 42 at 1024, the faerie realm round Veetia Hollow (settlement 101 at cell 296 848, birch wood), its coast `285 868` and its stream `285 856`; seed 42 at 2048, the faerie wood `1700 1196`.

**Lighter haze (6.4's fairy row as tuned).** Fog end 3,000 → 7,000 m, begin 100 → 250 m, `fog_sun_scatter` 0.25 → 0.15, ambient × 1.10 → 1.06, saturation +0.10 → +0.06; the fog colour (0.80, 0.82, 0.70) and the ambient tint (0.80, 0.86, 0.74) stay, so the place keeps a slight warm glow. At weight 1 the depth fog's share at 500 m falls from 0.085 to 0.020 and at 1,500 m from 0.337 to 0.117; the sky haze of 6.11 from 0.31 to 0.08 (U355).

**Anchoring (reusable by part 4's precipitation, 8.4).** The world's 16 m cell grid. The head's cell is the one whose centre is nearest the head centre (R5: `unmapped_camera`, the same for both eyes); the cells within 2 of it (5 × 5, 80 m) hold items. An item is a keyed draw `anchor_key(kind, cell, id) = mix64(mix64(kind_key ^ (uint32(x) << 32 | uint32(y))) ^ id)` (V3D-02's `mix64`); its place in the cell is bits 0 to 15 and 16 to 31 of the key scaled to 16,000 mm. An item's place and existence depend on its cell, id and kind only, so when the head enters another cell the items of the shared 20 cells are the same and stay where they are; the set is rebuilt (on the main thread, at most 25 cells) only on a cell change, a time step or a mood change. Functions: `anchor_head_cell`, `anchor_cells`, `anchor_key`, `anchor_offset_mm`, `anchor_corner_mm` (`gdext/src/terrain/motes.hpp`); rain and snow would add their own kind keys and a shader.

**Which motes (integer, normative).** Time factors from the shown sun elevation e in centidegrees, linear and truncating: fireflies 1000 at e ≤ −8°, 0 at e ≥ +6°; sparkles 0 at e ≤ +2°, 1000 at e ≥ +14°. The presets: night fireflies 1000; twilight 721; dusk and dawn 171 (and sparkles 133); morning, noon and afternoon sparkles 1000. Ids per cell: `FIREFLY_PER_CELL` 18 and `SPARKLE_PER_CELL` 14 times the factor / 1000 (night 18 fireflies, twilight 12, dusk 3 with 1 sparkle, day 14 sparkles). Id k of a cell exists when r = (uint32(key >> 32) × 1000) >> 32 is below the **fairy weight at its own place**: 6.3's bilinear of K_fairy at the four cells round it, without the altitude terms (`fairy_weight_at`, kernels kept for 64 cells). So the number fades in with the weight (there is no border), a mote's existence does not depend on where the head is, and a higher weight only adds motes (U352). None with `--fairy-motes off`, `--moods off`, `--moods fairy_standin`, key I, `--look-v3d13 moods`, in a world without faeries, or with the head more than 30 m above the drawn ground. Heights above the support (the highest of the drawn ground, a water surface and the sea at the place and 1 m to each side): fireflies 0.25 to 1.75 m, sparkles 0.6 to 3.0 m (bits 48 to 63 of the key). At weight 1 the 25 cells hold 450 fireflies at night or 350 sparkles by day; between a quarter and a third of them are within the drawn radius at once, and a firefly is lit about two fifths of its time.

**Drawing.** One `MultiMeshInstance3D` "FairyMotes", a child of the preview (never of the camera or head, R6), made the first time a fairy place has motes and hidden whenever none are in reach, so **outside fairy places nothing is drawn and nothing costs**. One draw: a 1 × 1 quad per mote, the mote's place in the instance transform and (kind, three phases) in the custom data. The shader (`motes_shader_code`: spatial, `unshaded`, `blend_add`, `depth_draw_never`, `fog_disabled`, `skip_vertex_transform`; render priority 127, the low-fog pass moved from 127 to 126) turns the quad to each eye about the one world point, so both eyes see the mote at the same place and depth (no screen-space trick); it is depth-tested, so trees and ground hide it. Motion is a function of the stage clock and the phases only: a firefly wanders on two slow loops a side (periods 9 to 23 s, about 0.3 m/s, at most about 0.8 m from its place, 0.22 m up and down) and blinks on its own period of 3.5 to 7.5 s (a rise over 0.12 and a fall over 0.18 of the period); a sparkle drifts on loops of 17 to 30 s (0.45 m, 0.3 m up and down) and twinkles, a soft peak every 2.5 to 5 s over a glint of 0.3. No brightness changes faster than about 1 Hz (R6). Drawn to `MOTE_RADIUS_M` 24 m from the head centre, faded over the last 6 m; none within 0.5 m of the head centre, full from 1.0 m. Quads 8 cm (firefly) and 5 cm (sparkle) across with a soft round falloff, never smaller than 2.5 pixels (0.0011 rad in the headset; in a flat window 2.5 of its pixels, as the stars of 5.4), the light kept constant when the quad is widened, so a far mote dims instead of flickering below a pixel. Colours (linear) firefly (0.80, 1.00, 0.22) × 3.0, sparkle (1.00, 0.96, 0.86) × 4.0; added light, so a sparkle is faint on sunlit ground and stands out in shade without a shade test. The low-fog layer of 6.11 dims each mote by the pass's own integral to its distance (the motes are drawn after the pass, which reads only the opaque depth). No real lights.

**The stage clock (R4).** Built here, since part 3 is not: the global shader parameter `unmapped_wind_time` (seconds), set once a frame when it changes; interactive runs the seconds since open, `--perf` and `--replay` frame / 90, `--screenshot`, `--bench` and checks frozen at 0, and `--wind-time <s>` (0 to 3600; refused with `: 0 to 3600`) fixes it in every run. The motes' shader is its first reader.

**Options.** `--fairy-motes on|off` (default on; refused with `: on or off`); `--wind-time` as above. The log prints `TerrainPreview: fairy motes: <f> fireflies, <s> sparkles in the 5 x 5 cells round the head` when a kind appears or goes, and `fairy motes: none` when all go.

**Identity.** With `--fairy-motes off` and with it on, outside fairy places (the four poses of tour `r8-1024.txt` on seed 42 at 1024: the far forest at the default afternoon, the fen stream at night, the slow stream at dusk, the boulders), the pictures are byte-identical to 0153ca24 (`ident/`, 0 pixels differ in all eight). Inside fairy places the lighter haze changes the picture whether the motes are on or off.

**Cost** (stereo proxy, quality vr, seed 42 at 1024, the merged r9 build on a quiet machine, 2026-12-17; 4 rounds with the variants alternating, median of the `--gpu-view` runs' GPU p10, ms; "before" is 0153ca24):

| pose | before | r9 | r9, `--fairy-motes off` |
| --- | --- | --- | --- |
| forest 880 660 | 5.87 | 5.88 | |
| fen stream 565 252 | 4.50 | 4.52 | |
| slow stream 449 707 | 4.96 | 4.93 | |
| lake shore 605 253 | 3.52 | 3.51 | |
| boulders 475 449 | 4.97 | 4.95 | |
| fairy wood at noon (348 sparkles in reach) | 6.50 | 6.47 | 6.47 |
| fairy wood at night (449 fireflies in reach) | 6.42 | 6.42 | 6.46 |

Runs of one variant agree within about 0.1 ms, so the motes cost less than that and the +0.15 ms target is met; the rest of r9 (6.12, 6.13) costs nothing measurable either. Outside fairy places the node does not exist or is hidden.

**Under trees the haze hardly changes.** The nearest fog end wins, and the canopy mood's 1,800 m is nearer than the fairy row's before and after r9, so the longer fog end shows only in open fairy land.

**Tests.** U350 (anchoring), U351 (the time factors and caps at every preset), U352 (placement, nesting, the weight from the field, continuity across cells), U353 (the clock and `--wind-time`), U354 (the shader: no `TIME`, no `SCREEN_UV`, depth-tested, additive), U355 (the lighter haze) in `gdext/tests/motes_test.cpp`. T220 (terrain check, the 512 world at noon): at the first faerie settlement sparkles and no fireflies at noon, fireflies and no sparkles at night, fewer fireflies at twilight than at night, none 2 km from faerie land, none with `--fairy-motes off`; the refusals of `--fairy-motes` and `--wind-time` join 10.1's.

**Only the headset can judge:** whether the motes read as fireflies and magic rather than dust or bugs at their size and number; whether the count is right (sparse enough to see one by one, enough to sell the place); whether the wander is slow enough to be comfortable when many are near; whether a sparkle by day is subtle enough in sun and visible enough in shade; and whether the lighter haze still feels different.

### 6.15 Stone wakes on streams (r10, 2026-12-17, as built; Paul's flat-screen review: "agreed on the white water there, too bright")

Paul's twilight shot at the fairy stream `278 859` (18:50) shows two hard-edged, nearly white rectangles round a stone. **Cause (reproduced, then each water node shown alone with `UNMAPPED_WATER_ONLY`):** the rectangles are on the ribbon, not the white sheet. Since r6.4 an in-stream stone wrote q = 1 into the white share of every ribbon vertex within r + 0.25 hw across and one diameter downstream (`white`). A ribbon has five vertices across and sections about 1 m apart, so on a riffle (q 0.2 to 0.36 there) those vertices became full, opaque foam (albedo 0.9) and the foam's thresholds turned the interpolation into straight edges along the section lines and the ±hw lines. Capping q at 0.36 in the shader (`UNMAPPED_WATER_SUB`) left dimmer rectangles; specular off changed nothing; they showed at noon and night too.

**Fix.** The stone no longer touches `white` (a section's white share is one value across again). It writes a wake into the ribbon's COLOR.b (unused on ribbons before; the sheet keeps its own stone rim): `stone_wake` (`water.hpp`), a soft oval, 1 to 0.3 of its size and 0 at its outline, reaching r + 0.15 m upstream, r + 0.25 hw + 0.25 m across and 2 r + 0.9 m downstream; the section simplification keeps sections where the wake changes. The shader (`v_stone`, ribbons only) cuts the interpolated wake with world-anchored value noise at 0.37 and 1.1 m, so the outline is ragged and never a triangle's edge, and draws at most 0.55 (riffle) to 0.9 (white, q 0.7) foam: never full white. No new pass, texture or vertex attribute. The sheet, and white water by day, are unchanged.

**Brightness of the hour (measured, not changed).** At the white stream `546 588` (linear luminance, foam against the bank beside it): noon foam 0.209, ground 0.063 (3.3 : 1); 18:50 foam 0.062, ground 0.010 (5.9 : 1); 22:00 7.0 : 1. The foam follows the light (it is lit like the ground) but falls less than the dark bank. The ratio is the same with specular off (5.9), SSAO off (5.9) and moods off (6.0), so it is not a water term; it is the light's make-up at dusk (sky light against a low sun) on a bright surface against a dark one. Left for the night-light work (another engineer at the same time); a dimmer foam at dusk would change the approved day look.

**Tests.** U370 (`water_test.cpp`): the wake is 1 at the stone, 0 at and past its outline in all four directions, longer downstream, symmetric across, falling along rays by at most 0.35 per 5 cm. U371: on 2 m streams from white to riffle, the wake channel has a value per vertex in [0, 1], wakes over 0.3 exist, every vertex with a wake lies within 3 m of a stream stone, the white share is one value across every section, LOD 1 has no wake. T240 (`terrain_check_water.cpp`): on the LOD 0 mesh of the world's white ribbon pieces, the wake channel is per vertex, in [0, 1], with wakes, and no section's white share varies across without a white joint.

**Only Paul's eye can judge:** whether the soft wake round a stone in a riffle is enough, and whether white water at dusk still looks too bright (see the measurement above).

### 6.16 Darker night, plants that glowed, more fireflies, haze on the flat screen (r10, 2026-12-17, as built; Paul's flat-screen review of r9)

Paul: "the whole place looked a bit too bright for nighttime"; one pine at `572 246` and the grass seed heads frosted white at night while the neighbouring trees were dark, strips of the far hillside too light, a few yellow-green tufts at the lake far too bright by day; fireflies "30-40% more"; no haze seen in the flat viewer. Pictures, logs and scripts: `~/.cache/the-unmapped/out/v3d14/night/` (`sheet.jpg`: before 46bd97b0 and after at the meadow `572 246` heading 165 at night, twilight and noon, the lake `611 253` heading 270 at morning and night, the fairy stream `278 859` heading 45 at twilight and night; `final/`, `r0` to `r2` the diagnosis rounds, `haze/`, `scripts/`). Seed 42 at 1024 (`seed42-1024-s27.db`), 1600 × 900, quality vr unless stated.

**1. Night (5.3 rows as built).** The night was lit mostly by the ambient term: the −18 row's ambient energy 0.85 was above the day's 0.8, only bluer. As built: ambient −18 0.85 → **0.55**, −8 1.05 → **0.80**, −3 1.15 → **1.05**; `MOON_ENERGY` 0.45 → **0.30**. The rows from 0° up, the sky colours of every row (zenith, horizon, so the fogged far land and the clouds' night colour), stars, moon disc and the clouds' light (normalised by `MOON_ENERGY`) are unchanged, so dusk, dawn and the day presets keep their light. Mean luma before → after: T182 pose night 26.7 → **21.1** (p10 14.1 → 8.4; 5.6's [18, 70] and p10 > 6 still hold), twilight 35.2 → 33.3, dusk 60.5 → 60.0 (the c7 cap only), noon 87.1 → 86.3; meadow night 43.7 → 35.4, lake night 48.1 → 37.4, fairy stream night 33.8 → 25.0 and twilight 37.0 → 33.9. Twilight now sits between dusk and night by a larger step at night's end. A variant with ambient 0.48 and moon 0.26 (T182 19.8) turned the far sea black (`sea_light_factor` follows the ambient) and was not taken. The pool pose of 5.9 (19.4 before) is now below 18; 5.6's acceptance is the T182 pose only.

**2. Plants that glowed.** Measured by turning one term off at a time (`r1`, `r2`: specular, sky reflections, backlight, ambient, one cover kind hidden):

- *The pine* (not a silver species: the pine's crown is dark green with specular off). Its crown at night: mean luma 36.5 (p90 58.7); with the sky reflection off 36.4, backlight off 36.5, **specular off 24.4**. Cause: the moon's direct GGX highlight. The crown's normals are bent up (`up_bend` 0.45) and flipped toward the viewer, so a crown seen against a low light shows them at grazing view, where Godot's visibility term grows and the Fresnel f90 (16.5 × F0) lifts the highlight; any crown between the viewer and the moon (or the sun by day) went silver. As built: `FOLIAGE_SPECULAR` 0.1 (0.3 before; F0 and f90 nine times lower) in the leaf, card and class-impostor shaders. Crown after: 24.1 (p90 35.8), as dark as its neighbours. By day the same sheen went (pine box at noon 119 → 107); the day pictures change only on foliage: 8 to 12 % of pixels, mean luma −0.5 to −1.5 %.
- *The seed heads and the lake tufts* are both c7 (`lp_tall_grass`, hidden with it). The kind tint maps the atlas's alpha-weighted mean onto the ground colour (× 1.15), and this atlas is two-toned: green blades at 0.64 × its mean luminance (median) and pale seed heads at 3 to 3.5 × on 9 % of its texels (the other cover atlases: under 1 % above 3 ×). The heads land at 3 to 4 times the ground's albedo, day and night. As built: the cover shader holds a texel's luminance to `luma_cap` = `COVER_LUMA_CAP[c]` × the atlas mean luminance, 1.8 for c7 and none for every other kind (`cover_luma_cap`). The near-field bright tail at night (p99.5 of the lower half) fell from 112.8 to 101.2 with c7 hidden; with the cap the heads stay lighter than the blades but no longer glow.
- *The far hillside strips* are a pale ground (cream by day): their luminance over the meadow's is 1.21 at noon and 1.26 at night, so nothing night-specific; specular off leaves them unchanged. Not changed; darker with the night as a whole. If the strip still reads too light, the cause is that ground type's colour, not the night.
- Cover specular (0.2) moved the night meadow by 1 % (`r1`); unchanged.

**3. Fireflies.** `FIREFLY_PER_CELL` 18 → **24**: ids a cell at night 18 → 24 (+33 %), twilight 12 → 17 (+42 %; r9's 12 was 12.98 truncated, +31 % against that), dusk and dawn 3 → 4 (+33 %). In the 5 × 5 cells at the fairy stream: night 295 → 392, twilight 195 → 280. Size, motion, colour and sparkles unchanged.

**4. Haze on the flat screen.** At the strongest corrupt place, `--at 551 678 --heading 0 --above 1.7` (corrupt 1.00, canopy 1.00, fog depth to 700 m; `--at-corruption`), moods on against `--moods off`, mean |difference| per channel and the luma contrast kept: flat window `--quality flat` 17.1 and 0.754, flat window `--quality vr` 17.0 and 0.765, stereo proxy (eyes 1024 × 1096) 17.2 and 0.812 (its wider eye field holds more near trunks). They agree, so nothing is changed: the haze does not depend on quality or on stereo, and r9's flat tour simply had no strongly hazed stop (corrupt at most 0.10, mist at most 0.25; the strongest mist on this world is 0.25 at the fen `565 252`).

**Tests.** U360 (firefly caps +30 to +45 % at night, twilight and dusk; sparkles 14 and 1), U361 (the night rows and `MOON_ENERGY`, twilight between dusk and night, the rows from 0° up and the night sky colours unchanged, the clouds' night light independent of the moon's energy), U362 (`FOLIAGE_SPECULAR`, `cover_luma_cap`) in `motes_test.cpp` and `atmosphere_test.cpp`; T230 (the leaf, card and class-impostor shaders use `FOLIAGE_SPECULAR`, no 0.3), T231 (each cover material's `luma_cap` is `cover_luma_cap` of its kind: c7 above 0, the others 0).

**Cost.** No new pass, texture or draw; one uniform branch in the cover shader. Not benched (the lead measures on a quiet machine).

**Only Paul's eye or the headset can judge:** whether the night is now dark enough and still walkable; whether the moon's light on open ground reads after the lower moon; whether the c7 heads at 1.8 × are right or want lower; whether the trees by day lost a sheen he liked; whether 24 fireflies a cell is the right count.

## 7. Part 3: wind

r11 (2026-12-17) restates this part against the code at 142c7450 and adds the swirling low mist (7.5; Paul, 2026-12-17: "some swirling, low-lying mist in some places"). The clock `unmapped_wind_time` and `--wind-time` are built (6.14); nothing else of this part is. Code: core `gdext/src/terrain/wind.hpp`, `.cpp` (new, plain C++: 7.1, the CPU mirror of 7.3, 7.5's cell channels and time factors, options, status); scene `terrain_preview_wind.cpp` (new: globals, mist window, noise texture); the shaders named in 7.2 and the low-fog shader (`LOW_FOG_SHADER`, `atmosphere.cpp`).

### 7.1 Direction and strength (integer core)

- Direction `dir`: the unit vector of the `climate` row's `wind_toward` D8 code (P1-03; 0 east to 7 north-east), `scene_.wind_toward` as V3D-12 reads it. The scene reads the row also when the water is not built. No row: NE (code 7), status `wind direction assumed`.
- Strength s, per mille, int64: s = clamp(B_w + (Σ_m W'_m × Δ_m) / 1000, 0, 1000), the sum over 6.4's wind column in mood order, one division truncating toward zero. **B_w = `wind_base_pm`, the one wind input part 4 sets** from 8.2's wind base; until then 250 (clear's row). `--wind-strength n` replaces s.
- Global shader parameters, added in `_ready` with `unmapped_wind_time` and set only on change: `unmapped_wind_dir` (vec2, x east, y south: world X, Z), `unmapped_wind_strength` (s / 1000 with sway on, else 0), `unmapped_wind_radius` (D, m), `unmapped_wind_shadows` (1 or 0). The head centre is the existing `unmapped_camera` (R5).

### 7.2 What sways

| Drawn by (material) | A at s = 1000 | h₀ | f |
| --- | --- | --- | --- |
| cover shader, c0 grass, c1 dry grass, c7 tall grass, c10 reeds, c11 silver grass (with 6.12's bog draws) | tip 0.14 m (r13: 0.28 m) | 0 | 1.3 Hz (r13: 0.78 Hz) |
| cover shader, c2 fern, c6 meadow herbs, c8 bracken, c9 ferns | tip 0.08 m (r13: 0.16 m) | 0 | 1.3 Hz (r13: 0.78 Hz) |
| leaf shader (`foliage_shader_code(false)`) and bark of trees (kinds 0, 1) | bough 0.015 × H; leaves add a flutter of 0.02 m (r13: 0.16 m) | 0.25 | bough 0.35 Hz, flutter 1.8 Hz (r13: `FLUTTER_HZ` 0.7) |
| leaf and bark of shrubs (kind 2) | bough 0.04 × H; flutter 0.015 m (r13: 0.10 m) | 0 | 0.6 Hz, flutter 1.8 Hz (r13: 0.7 Hz) |
| bark of dead trees (`DEAD_KIND`) | bough 0.006 × H | 0.25 | 0.35 Hz |
| still: cover c3 litter, c4 twigs, c5 stones (`STONE`); snags (kind 4), stumps; boulders, crags, rock; placeholders and hulls (`vegetation_scene`); impostor cards (`foliage_shader_code(true)`, `impostor_class_shader_code`), shadow-only class cards, the far tier | 0 | | |

Bark gets the block through a new variant `model_shader_code(two_sided, snow, sway)` (both sidednesses); rocks keep the variant without it. Per material, uniforms `sway_amp` (cover: metres at the tip; models: per metre of H), `sway_h0`, `sway_freq`, `leaf_flutter` (leaf shader), `sway_height` (models: the top of the asset's LOD 0 mesh in local units; cover: `cover_height`, W96 answered) and `sway_reach` (below). H = `sway_height` × length(MODEL_MATRIX[1].xyz), the instance's height in metres.

**Reach.** `sway_reach` = min(D, R_imp), R_imp the nearest distance at which the slot can be drawn by an impostor: `lod_switch(slot, 2)[0]` × lod scale × (1 − `LOD_SPREAD`/2) × (1 − `LOD_SOFT`) (vr: trees 56.4 m, shrubs 30.1 m; flat 112.8 and 60.2); cover has no impostor (R_imp = cover end). So nothing that sways is ever swapped for a still card. At vr LOD 1 of trees begins at about 15 m and of shrubs at 11 m, so LOD 0 and LOD 1 both sway (r1's "LOD 1 never sways" would have made every tree between 15 and 30 m jump at its dither swap).

### 7.3 Sway displacement (vertex shader, normative)

In `vertex()`, after the existing shape edits (cover: after `lean`, before `VERTEX *= s`; models: before the LOD block); `TAU` = 2π, t = `unmapped_wind_time`, all world-space metres:

```
mat3 B = mat3(MODEL_MATRIX); vec3 O = MODEL_MATRIX[3].xyz; vec3 P = O + B * VERTEX;
bool shadow = PROJECTION_MATRIX[3][3] > 0.5;          // the directional splits are the only orthographic pass (R7, W100)
float R = sway_reach;
float fade = R > 0.0 ? 1.0 - smoothstep(max(R - 9.0, 0.0), R, distance(O, unmapped_camera)) : 0.0;
float ws = unmapped_wind_strength * (shadow ? unmapped_wind_shadows : 1.0);   // not `s`: the cover shader has one
if (fade > 0.0 && ws > 0.0) {
  float h = clamp((VERTEX.y / sway_height - sway_h0) / (1.0 - sway_h0), 0.0, 1.0);   // cover: hfrac
  float x = dot(P.xz, unmapped_wind_dir);
  float u = <instance hash in [0,1)>;                   // cover: cover_shift; models: h1 + 0.5 of the existing hx
  float g = 0.75 + 0.25 * sin(TAU * (0.11 * t - x / 37.0));          // gusts travel downwind at 4.1 m/s
  float b = 0.35 + 0.65 * sin(TAU * (sway_freq * t - x / 8.0 + 0.5 * u));
  float c = 0.30 * sin(TAU * (1.7 * sway_freq * t + u));
  float w = ws * A * g * fade * h * h;                  // A: sway_amp (cover), sway_amp * H (models)
  vec3 d = vec3(unmapped_wind_dir.x, 0.0, unmapped_wind_dir.y) * (w * b) + vec3(-unmapped_wind_dir.y, 0.0, unmapped_wind_dir.x) * (w * c);
  d.y += ws * leaf_flutter * fade * clamp(VERTEX.y / sway_height, 0.0, 1.0) * sin(TAU * (1.8 * t + dot(P, vec3(0.9, 0.6, 1.3))));  // leaf shader only
  VERTEX += transpose(B) * d / dot(B[0], B[0]);       // B = k·Q (W99); else inverse(B) * d
}
```

- **Anchoring.** Below h₀ (and at h = 0) the offset is exactly 0: plant feet, roots in water and the lower quarter of trunks never move. Vertices below the local origin clamp to h = 0.
- **Swap.** The offset depends only on P, O, H, u, t and material constants, so LOD 0 and LOD 1 of one instance (one transform, one leaf and one bark material across LODs; W99 confirms) move together through the dither crossfade, and cover LOD 0 and 1 alike. Leaves and the branches they sit on take the same bough offset; only the flutter (≤ 2 cm, vertical) is the leaves' own.
- **Bound:** |d| ≤ 1.05 × s × A + s × `leaf_flutter`. At s = 0, D = 0 or `--wind off` the block adds exactly 0.
- **Shadows.** Only LOD 0 trees and shrubs cast (V3D-10; cover and LOD 1 do not, past LOD 0 a still class card casts), so those shadows sway with their plants when `unmapped_wind_shadows` is 1; a tree drawn at LOD 1 within the reach sways over a still card shadow (accepted: centimetres on a shadow 15 m or more away).
- **Both eyes.** No `CAMERA_POSITION_WORLD`, `VIEW_INDEX` or `EYE_OFFSET` in the block (the fade uses the head centre, the same in both eyes and in the shadow pass, where `CAMERA_POSITION_WORLD` is the light's).
- **Collision and picking** (V3D-15 6, V3D-11 picking) read the unswayed instances. That is exact where it matters: trunk circles sit at stem feet, where trees do not move (h₀); shrubs, reeds and cover do not block; boulders do not sway. Picking is off by at most the offset (centimetres). VR has no collision yet (Q-V3D-15-5).

### 7.4 Sway and the shadow noise (6.13)

- **Updates.** Godot 4.7.2 redraws the directional splits every frame (W101), so moving casters add no update; the cost is the block in the vertex shader of LOD 0 casters, once per split per frame, not per eye.
- **Noise.** Swaying casters move their shadows on purpose. 6.13's measure (tree-shadowed pixels changing per frame in the head-motion replay) is taken at a frozen clock, where it must stay at r8's figures within the two-round noise (MW2). The same replay with `--replay` (clock frame / 90) at `--wind-strength 1000` is reported with `--wind-shadows on` and `off`: the share that the sway adds, for Paul.
- **Comparison switch:** `--wind-shadows on|off` (default on) sets `unmapped_wind_shadows`; plants still sway, their shadows hold the rest pose.

### 7.5 Swirling low mist

**Techniques compared** (VR, 2048):

| | (a) wisps marched inside the low-fog pass (6.11) | (b) world-anchored soft sheets or particles near the head | (c) `FogVolume` with animated noise (6.7) |
| --- | --- | --- | --- |
| stereo | per pixel per eye from depth, world positions: correct | horizontal sheets correct, camera-facing ones turn with the head and swim | froxels per view swim (6.11) |
| reads as | 3-D patches that churn, thick and thin | flat cards seen edge-on at eye height | soft banks, low detail |
| head passes through | density fades in over 0.3 to 2 m: wisps round the legs, never a wall | a sheet crossing the near plane veils the view at once | correct |
| overdraw | none added: the pass already exists | 3 to 6 blended layers over much of the view | none |
| cost | march of 8 steps, 3 fetches each, on pixels below the mist ceiling: +0.05 to 0.15 ms where the pass is drawn; the pass itself (part 2: 0.2 to 0.3 ms) where only mist draws it | 0.3 to 0.8 ms | 1.5 to 4 ms |

**Chosen: (a).** It adds no geometry, no blending layer and no screen-fixed pattern, and it meets the existing low fog in one place.

**Cell channels** (integer per mille, per 16 m cell): bog = I_mist (6.1: 1000 marsh, fen; 700 wet woodland), 0 with the mist mood masked; evil = clamp(2 × (I_corrupt − 250), 0, 1000) (6.1's I_corrupt: full from 750), 0 with the corrupt mood masked or key X off; water = 1000 × n / 9, truncating, n the count of the cell's nine points (centre, corners, edge midpoints) where lake or pool level water stands over the drawn ground (not ribbons, sheets or channels); floor = the drawn ground at the centre, or the level-water surface there when higher (m).

**Time factors** (per mille, from e in centidegrees, linear between, truncating): f_bog 1000 at e ≤ 600, 600 at e ≥ 1400; f_evil 1000; f_water 0 at e ≤ −1200, 1000 from −600 to 600, 0 at e ≥ 1400. Presets: dawn, dusk, twilight: bog 1000, water 1000; night: bog 1000, water 0; morning, noon, afternoon: bog 600, water 0. Evil 1000 at every time.

**Place weight** at a point, per mille: m = max(bog × f_bog, evil × f_evil, water × f_water) / 1000 × (1000 − W'_fairy_standin) / 1000 × M_w / 1000, with **M_w = `mist_weather_pm`, the one mist input part 4 sets** (default 1000). Fairy places stay clear (Paul, 2026-12-15); this also keeps the motes, which the wisps do not dim, out of mist. The shader takes the channels bilinearly from the window texture, so m is continuous: no edge appears at a cell or biome boundary.

**Window.** `mist_tex`, RGBA16F, 128 × 128 texels, one per cell (R bog, G evil, B water as fractions; A floor − `mist_base_y`), linear filter, clamped, the head's cell at its centre; values outside the map 0. Built in a `WorkerThreadPool` task at load and when the head's cell is more than 32 cells from the centre, on key X, a mood-mask change and Alt+G or Alt+J; the old window serves until the new one is ready (shared cells give equal values). A time step changes only uniforms. `mist_noise`: RG8, 64 × 64, repeat, linear, no mipmaps; texel (x, y) = the top byte and the next of `mix64(MIST_NOISE_KEY ^ (y << 32 | x))`, `MIST_NOISE_KEY` 0x6D69737477697370 ("mistwisp").

**Density** at a world point p, per metre (floats in the shader; v = 0.25 + 1.0 × s/1000 m/s; ⊥ = the perpendicular of `dir`):

```
q  = p.xz - dir * v * t;     qw = p.xz - dir * 0.6 * v * t + perp * 0.15 * v * t
wv = textureLod(mist_noise, qw / 23.0 + vec2(0.0, 0.013 * t), 0.0).rg - 0.5       // the swirl: a warp that drifts slower and sideways
qq = q + 9.0 * wv
n  = 0.7 * textureLod(mist_noise, qq / 17.0, 0.0).r + 0.3 * textureLod(mist_noise, qq / 5.0 + vec2(0.31 * p.y, 0.0), 0.0).g
hh = p.y - (mist_base_y + floor(p.xz));  thick = MIST_TOP_M * (0.6 + 0.8 * n)          // 1.8 to 4.2 m
rho_W = MIST_DENSITY * m(p.xz) * smoothstep(-0.5, 0.4, hh) * (1.0 - smoothstep(0.35 * thick, thick, hh))
        * smoothstep(0.62 - 0.22 * m, 0.87 - 0.22 * m, n) * smoothstep(0.3, 2.0, s_ray) * (1.0 - smoothstep(0.6 * MIST_RANGE_M, MIST_RANGE_M, s_ray))
```

Starting values: `MIST_TOP_M` 3, `MIST_DENSITY` 0.07, `MIST_RANGE_M` 48, `MIST_STEPS` 8. Patches 5 to 15 m across with clear gaps, denser and wider where m is high; they drift downwind at 0.25 to 1.25 m/s and churn as the warp moves against them.

**March and the low fog without doubling.** When `mist_on` and the ray from the eye meets the slab below `mist_ceiling` (the highest floor in the 7 × 7 cells round the head + 1.4 × `MIST_TOP_M`) within [0.3 m, min(depth, `MIST_RANGE_M`)], take `MIST_STEPS` samples at s_i = a + (b − a)((i + 0.5)/N)² over that segment, each weighted by its interval. τ_W = Σ max(0, ρ_W − ρ_L) Δs, ρ_L the existing layer's density at the sample (density × min(1, exp(−(y − top)/falloff)) × its clear-and-ramp factor). The layer's own integral stays analytic as now, so the mist adds only where it is denser than the layer: the sum is max(ρ_L, ρ_W) along the ray. Colour = (τ_L × `fog_colour` + τ_W × `mist_colour`)/(τ_L + τ_W); α = 1 − exp(−(τ_L + τ_W)); sky haze and `max_alpha` as now. Steps are not dithered on screen. With `mist_on` false or nothing to march, the pass runs today's code exactly.

**Night.** `mist_colour` = the combined fog colour (6.5, already scaled by the light level) × (0.6 + 0.4 × `mood_light_level`), so blending can only move a pixel toward a colour at or below the night fog's. Acceptance: at night, lower-half mean luma with mist on over off ≤ 1.03 at the fen and the dead wood.

**Drawn when.** The pass is shown when part 2 needs it or when mist_near > 0 (the largest m over the 7 × 7 cells round the head, CPU, integer); elsewhere nothing is drawn and nothing costs. Alt+F (fog off) removes the pass and the mist with it.

**Status:** `mist 0.80 (bog)` (m at the head, truncated; the source with the largest weighted channel: `bog`, `evil`, `water`), `mist none`, `mist off`; printed as the moods are (10.4).

### 7.6 Stereo and comfort

Sway and mist are functions of world positions, the head centre, the clock and options: both eyes see the same plant and the same wisp at their own depth. Nothing moves the ground or the horizon; small parts move at 0.35 to 1.8 Hz by centimetres, which is motion, not R6's brightness flicker; mist moves at most 1.25 m/s and fades in over 2 m of the eye.

### 7.7 Cost cap (part 3) and measurement

**≤ +0.3 ms own median and p99** at 2048 in VR, shared: **sway ≤ 0.15 ms** (forest start, `--wind-strength 1000`, shadows on), **mist ≤ 0.15 ms** (fen `932 1301` at dusk and dead-wood pool `901 1713` at night, where part 2 already draws the pass; and on 1024 the lake `611 253` at dusk, where only the mist draws it). Whole part: fen at dusk with `--wind-strength 1000`. Method as 6.14 (stereo proxy, quality vr, `--gpu-view` p10, 4 alternating rounds), variants: default, `--wind off`, `--wind-shadows off`, `--mist off`, base 142c7450. MW1 is that table; MW2 the 6.13 replay of 7.4. Anything over 0.15 ms in all is shown to Paul (Q-V3D-14-5). Cuts in order: sway — no sway in shadows, then D 30 → 20 m (shown to Paul, since he chose 30); mist — `MIST_STEPS` 8 → 5, then `MIST_RANGE_M` 48 → 32 m.

### 7.8 Part 3 as built (r12, 2026-12-17)

Code as 7's head names it, plus `terrain_check_wind.cpp` (T188, T190, T260, T262 to T264, T266) and `tests/wind_test.cpp` (U312, U400 to U406). Built as written except:

- **W99:** cover bases are yaw × uniform scale (`cover_buffer`) and tree and shrub bases uniform (`instance_floats`), so cover uses the transpose form; dead trees (`varied_slot`: per-axis scale ±15 %, lean to 4°, mirror) are bark of a swaying kind, so models use `inverse(B) * d`. LOD 0 and LOD 1 materials are distinct duplicates (`with_switch`); they take equal sway uniforms per asset. A swaying material is one per asset (its `sway_height` and `sway_reach`), so a pack has up to two materials per asset where it had two; T86 is restated so. **W100:** `--wind-shadows off` changes only the shadows on pictures (MW2's runs). **W101:** Godot redraws the splits every frame (6.13's per-frame noise); the V3D-02 kind-3 reed clump is drawn by a placeholder (`placeholder[3]`) and stays still.
- **Reach (correction):** the LOD 1 to 2 switch scales by `unmapped_impostor_scale` (0.8 at vr, `perf.cpp`), not the lod scale, so R_imp at vr is 90.2 m for trees and 48.1 m for shrubs (flat 112.8 and 60.2, as written). Built as the material's `sway_reach` = R_imp at scale 1 and the shader's `min(unmapped_wind_radius, sway_reach * unmapped_impostor_scale)`, so a quality change needs no new material.
- **Noise scale (reading):** the divisors of 7.5 are read as metres per noise texel (uv = q / (k × 64)); as normalised coordinates they would make 17 m the whole texture's period, white noise at 27 cm. The uniform `mist_scale` holds them.
- **Fairy clearing (reading):** per cell, from 6.1's I_fairy_standin baked into the window ((1000 − I)/1000), since the mist is anchored to the world; the head's W' is not used.
- **`--wind off`, `--mist off`** build the shaders without the block or the march (T260: part 2's texts exactly); Alt+Z and Alt+N switch a built run at once.
- **Mist values, tuned on pictures in four rounds** (`~/.cache/the-unmapped/out/v3d14/wind/shots/t1` to `t4`): r11's starting values drew an even grey veil over the whole near field (patches of 17 m texels are wider than the view, and a ray inside a 3 m slab averages them). Built: `MIST_TOP_M` 1.5 (wisps 0.9 to 2.1 m, mostly below the eyes), `MIST_DENSITY` 0.16, patch 4 m, detail 1.2 m, warp 7 m per texel, the gate smoothstep(0.64 − 0.20 m, 0.88 − 0.20 m, n) (was 0.62, 0.87, 0.22), and the night factor `mist_colour` = fog × (0.3 + 0.7 × light level) (was 0.6 + 0.4: the dead wood at night came out at 1.13 × the luma with the mist). Range and steps cut by 7.7 to 32 m and 5 (MW1).
- **Bench** (10.5): `atmosphere: base, +sky, +moods, +wind, +mist, +weather -`, +wind at strength 1000.
- **Status at open** reads the strength from the moods as applied and builds the first mist window before the first line.

**Measured** (1024, seed 42, `seed42-1024-s27.db`; pictures `~/.cache/the-unmapped/out/v3d14/wind/`, sheets `sway-sheet.jpg`, `mist-sheet.jpg`):

- **MW1** (stereo proxy, quality vr, `--gpu-view` p10 ms, median of 4 alternating rounds, `--wind-time 100`; another agent's headless Godot ran on the CPU throughout, no other viewer on the GPU). Sway, forest `880 660` at `--wind-strength 1000`: default 6.42, `--wind off` 6.19, `--wind-shadows off` 6.48, base 142c7450 5.97: **sway +0.23 ms, over its 0.15 ms cap**; still shadows save nothing measurable, so the first cut does not help, and the second (D 30 → 20 m) is Paul's to decide (not applied). Mist at 8 steps to 48 m: fen `565 252` dusk +0.53 (5.20 against `--mist off` 4.67, base 4.54), dead wood `551 678` night +0.64, lake `611 253` dusk +0.74 (only the mist draws the pass there); whole part at the fen with strength 1000 +0.65 against `--wind off --mist off`. With both cuts of 7.7 applied (5 steps, 32 m; built): fen +0.39 (4.94 / 4.55, base 4.51), dead wood +0.38 (5.04 / 4.66, base 4.63), lake +0.59 (4.26 / 3.67, base 3.65): **still over the 0.15 ms cap**, shown to Paul (Q-V3D-14-5).
- **MW2** (6.13's replay, relative head motion of `20261215-183059.trace` at t 327.5 s, 16 frames, forest `880 660` morning, per mille of pixels changing per frame where tree shadows are off and still; T 4 / T 12): wind off 19.3 / 0.20, frozen clock at strength 1000 20.9 / 0.84, running clock 21.3 / 0.93, running with `--wind-shadows off` 21.6 / 0.92. The frozen figure stays at r8's (7.9 % of tree-shadowed pixels at T 4 there, 8.0 % here with the wind off, 8.6 % on). The measure also counts the plants' own motion, so the shadows' share cannot be separated: `--wind-shadows off` changes nothing measurable.

- **Default wind (0.25) seen standing** (flat window 1600 × 900, 75°, 586 px/rad; headset about 20 px/°): meadow `572 246` (s 0.25): a grass tip moves about 3.4 cm (r13, 7.9: about 6.8 cm at 0.78 Hz) end to end along the wind, 10 px at 2 m (headset about 19), 2 px at 10 m (about 4); 20 % of the picture's pixels change between t 10 and 10.4. Forest `880 660` (canopy 1.00, s 0.05): ferns 0.7 cm, 2 px at 2 m, under a pixel at 10 m; a 20 m tree's top about 1.5 cm; 0.2 % of pixels change: the default forest is still to the eye.
- **Mist** (on against off, whole picture luma; lower half): fen dusk 1.048 (1.011), fen night 0.982 (0.999), dead wood noon 1.332 (1.512), dead wood night 1.002 (0.996), lake `611 253` dawn 1.008 (1.000), lake noon 1.000 (no mist, as 7.5's factors). Night acceptance (≤ 1.03) met at both places.

### 7.9 r13: Paul's flat-screen run of 2026-12-17, as built

- **Haze edge at the horizon (picture 01, 477 454, afternoon, moor 0.42).** Cause: the low fog pass (6.11) integrates its layer along each pixel's ray; the far land and lake just under the horizontal lie in the layer along kilometres of ray (alpha up to 0.92 of the fog colour), the sky just over it not at all, so the haze ended in a line where the sky's own colour (brighter and bluer than the moor's fog colour) began. Built: the sky takes the layer's haze of a ray `LOW_FOG_HORIZON_DIP` 0.01 (dir.y) under the horizontal, as far as the sky (6,000 m), fading out with smoothstep over `LOW_FOG_HORIZON_SPAN` 0.10 of dir.y (about 6 degrees) above it (`horizon_dip`, `horizon_span` in `LOW_FOG_SHADER`); nothing changes where no mood gives low fog. Measured (960 x 540, `--clouds off`, pitch 0, median luma of the rows 2 degrees above and below the horizontal, and the largest step between rows within 4 degrees; `~/.cache/the-unmapped/out/v3d14/r13/haze/`): at 477 454 heading 214 the step fell from 24.4 to 2.9 (afternoon), 31.8 to 3.1 (dusk), 3.6 to 0.7 (night), above minus below from +25.9 to +7.1, +55.3 to +14.3, +6.6 to +1.9; the evil wood from 40 m (551 678) 34.1 to 28.2 and 46.2 to 36.3 (its horizon is partly hills); the fen from 25 m and 477 454 heading 300 from 30 m unchanged within 4 (hills on the horizon). The accepted r10 tour stops stand at 1.7 m with trees or hills on their horizon.
- **Mist that jumps while running (the fen).** Cause: the wisps' drift was `mist_speed` x the wind clock in the shader, and the speed follows the wind's strength, which follows the moods round the head (applied in steps of 4 per mille): every step moved the whole noise field by the change of speed times the clock (0.001 m/s x 300 s = 0.3 m per step, more the longer the run). In the evil wood the moods, so the strength, are constant. Built: the drift is summed on the CPU each frame (speed x the clock's step) and passed as `mist_off` and `mist_off_w`; a clock that stands or is set back starts again at speed x clock (screenshots and checks as before). Measured (Movie Maker at 60 frames a second, `UNMAPPED_MIST_DEBUG`, 565 252 at dawn, clock started at 300 s, 300 frames sprinting, a 60 degree turn, 300 more): the frame-to-frame change of the mist field above the median of its neighbours, on the 35 frames where the strength changed, 0.95 before and 0.11 after (0.08 elsewhere); frames with such a jump above 2.0: 18 before, 12 after (the rest are the turn and trunks passing the eye). Also: mist reads no texel off its window (a stale window after a jump drew its edge's).
- **Mist text after a tour jump.** Only the status line printed with the jump was stale (it read the head's mist before the frame's update; the drawn mist of a stale window was cut by the ceiling, which is none off the window). Built: a flat tour step brings the moods, the wind and the mist window to the new place at once (`atmosphere_after_jump`, the window built on the main thread) before the line.
- **Sway (Paul: grass "a bit slower but bend more", leaves "barely visible").** Grass and herbs at 0.6 x the frequency (1.3 to 0.78 Hz) and 2 x the bend (0.14 to 0.28 m, 0.08 to 0.16 m): a meadow grass tip at strength 0.25 travels about 6.8 cm (was 3.4) over a period of 1.28 s (was 0.77); the travelling phase (x / 8 m) and the gusts unchanged. Leaves flutter 0.16 m on trees and 0.10 m on shrubs (were 0.02 and 0.015) at `FLUTTER_HZ` 0.7 (was 1.8): at 0.25 a crown's top moves about 4 cm each way (was 0.5) over 1.43 s (was 0.56); boughs and trunks unchanged (0.015 per metre of height above a quarter of it). Closed canopy: the wind column's canopy delta −200 to −115 and corrupt −150 to −105, so a closed wood (880 660, canopy 1.00) has 0.13 (was 0.05): a fern tip there about 2.0 cm (was 0.4) at 1.28 s; the evil wood (corrupt 1.00, canopy 1.00) 0.03 (was 0). Pictures (two shots 0.7 s apart on the wind clock and their difference x 4, `~/.cache/the-unmapped/out/v3d14/r13/sway/*-diff.jpg`): pixels changed by more than 8 per mille: meadow 106, lake shore 78 (reeds; its trees stand beyond the 30 m reach), closed wood 5, evil wood 12.

### 7.10 r14: sway by kind of tree, and the dark dwarf pine (Paul's flat-screen run of 2026-12-18), as built

Paul (pictures `20261218-081938-01.png`, cell 578 242, and `-082028-02.png`, cell 574 245): a small, nearly black conifer in a lakeside meadow among birches "seems maybe out of place in this biome", and "the way the leaves are moving doesn't match how it should for this kind of tree ... less movement than the more dangly birch style trees ... mostly a slight swaying of the tree overall, leaves following the trunk, mostly at the top of it and less as the trunk gets thicker". The tree of picture 01 is a small pine (slot 13, `wl_small_pine`), that of 02 a dwarf pine (slot 14, `wl_pine_shrub`); both use the same WOODLAND needle atlas.

**Sway kinds.** Every species slot has a kind (`slot_sway_kind`, `wind.hpp`); a material's 7.2 row is its kind with its size (`slot_sway_class`), set per asset as r12 set it, so no material is added:

| Kind | Slots | Row (7.2) | A per m of H | h₀ | f | flutter | rigid |
| --- | --- | --- | --- | --- | --- | --- | --- |
| stiff conifer, tree | 2 spruce, 3 pine, 4 young spruce, 13 small pine, 18 fir | `conifer` | 0.010 | 0 | 0.25 Hz | 0 | 1 |
| stiff conifer, shrub | 6 juniper, 14 dwarf pine | `conifer_shrub` | 0.020 | 0 | 0.40 Hz | 0 | 1 |
| dangly broadleaf | 1 aspen, 17 silver birch | `tree` (r13) | 0.015 | 0.25 | 0.35 Hz | 0.16 m | 0 |
| broadleaf | 0 oak, 16 maple (`tree`); 5 bush, 7 low shrub, 15 snowberry, 23 lilac (`shrub`) | r13 | 0.015 / 0.04 | 0.25 / 0 | 0.35 / 0.6 Hz | 0.16 / 0.10 m | 0 |
| dead | 19 to 21, 24 to 28 | `dead` (r13) | 0.006 | 0.25 | 0.35 Hz | 0 | 0 |
| still | 8, 9 snags, 22 stump, 10 to 12 rocks | none | | | | | |

The dangly and the other broadleaves keep r13's values (Paul: the rest "seems about right"); the kinds are separate so that they can be tuned apart. **Rigid:** one new uniform of the model block, `sway_rigid`; the travelling phase and the gust read `mix(P, O, sway_rigid)`, so a conifer's needles move with the stem at their height and the whole tree bends as one from its foot (h₀ 0: the offset grows with the square of the height, zero at the foot). Cover is unchanged (its block has no `sway_rigid`). The double mirror (`SwayLook::rigid`, `sway_offset`) follows.

**Figures** (strength 0.25, the default; travel along the wind end to end at a gust peak, U450's measure; mid = half the height):

| | top | mid | period | flutter |
| --- | --- | --- | --- | --- |
| 10 m conifer | 3.2 cm | 0.8 cm | 4.0 s | none |
| 2 m dwarf pine | 1.3 cm | 0.3 cm | 2.5 s | none |
| 10 m birch (r13) | 4.9 cm | 0.5 cm | 2.9 s | ±4 cm vertical at the top, 1.4 s, a phase per leaf |

So a conifer moves about two thirds as far as a birch of its height, slower, and as one piece; the birch's crown also churns (the travelling phase over 8 m and the flutter). Picture `~/.cache/the-unmapped/out/v3d14/r14s/sway-pair-s1000.jpg` (and `-s250`): a birch and a pine 6.6 m apart, frames 2 s apart (half the conifer's period), difference × 4.

**Collision (7.3):** a conifer's foot now moves by h² × A (0.25 mm at 1 m on a 10 m tree at strength 0.25); collision still reads the unswayed stems.

**Placement of conifer shrubs** (`meadow_shrub`, `species.hpp`). Paul's meadow is class C (60 cells of the sea, the "lake" is a sea inlet), and open grassland is H wherever it is not near the sea, since grassland has poor timber (`poor` 217 there); C's shrub row is half and H's nine tenths dwarf pine. Rule: a shrub instance on grassland (ground 1) outside the mountain rule (`alpine` 0) whose class is C or H takes the shrub row of L (bush 950, lilac 50). The class itself, the province key and the stand draw are unchanged, so dwarf pines and junipers stay on heath, moor and steppe (H), on mountains (A, M and the mountain rule), on the coast's other grounds and in wood (forest floor). Only those shrubs' species change: no position, count, tree or cover changes, and the tile caps keep trees and shrubs apart (`tile_cap`), so no tree is remapped. Trees are not touched: a small pine stays possible in C's tree row (100 per mille), as a young coastal pine. No terrain-check hash or count moved (T86 to T94 and T188 pass unchanged).

**The near-black crown.** The WOODLAND needle atlas has a mean of (0.056, 0.054, 0.028) linear, green below red, so the foliage shader's per-texel leafy test (g / max(r, b) from 1.04) read almost all of it as bark, and it took the bark tint: lit, it was about 0.66 of the other conifers'. Built (`terrain_preview_models.cpp`, where the other tints are set): a leaf atlas whose mean is no greener than its red or blue (`needle_atlas`: only `wl_small_pine` and `wl_pine_shrub`; the birch at 1.02 and every other atlas keep the per-texel test) takes the foliage tint on every texel (`bark_tint` = `tint`, and its impostor's bark = its tint); and a stiff conifer's foliage takes the needles' map colour (`MAP_NEEDLES`) whatever its size, so the dwarf pine (a shrub, `MAP_SHRUB`) is not lifted to twice the other conifers. Mean foliage albedo luminance as drawn (opaque texels, the shader's mix): small pine and dwarf pine 0.037 before, 0.056 after; `lp_pine_large` 0.056, `lp_fir_1` 0.057, `lp_birch_1` 0.079. Lit, the small pine's crown pixels of view 01 go from 0.028 to 0.041 (linear luminance, +45 %). Source art unchanged. Pictures (`~/.cache/the-unmapped/out/v3d14/r14s/`): `view1-before-after.jpg` (the small pine, afternoon), `view2-before-after.jpg` (dawn: the dwarf pine is a bush now).

**Checks.** U450 (the kind table, conifer rows, rigid offset equal across the crown, h² profile, top travel under 0.75 of a birch's, shader text), U451 (no conifer shrub on grassland in C or H over 40,000 draws, the heath keeps them, trees untouched); T188 also compares `sway_rigid`; T300 (the whole map of the run: no conifer shrub where `meadow_shrub` holds, some elsewhere when any shrub is not a meadow shrub). Engineer's aid: `UNMAPPED_SPECIES_NEAR="cx cy r"` prints each tree and shrub candidate within r cells with its slot, ground, class and place flags.

### 7.11 r15: mist that moved with the head (Paul's headset run of 2026-12-18), as built

Paul (VR, the fen): the mist looks right standing still, "but when I move and especially when I run, the mist seems to move faster like its tied to my movement". Cause: not the drift (7.9: summed per frame, world-fixed) nor the density, which is a function of world positions only, but the march of 7.5: its `MIST_STEPS` 5 samples lay at fixed distances from the eye (0.3 to 32 m, quadratic: about 0.3, 2.9, 8, 16 and 26 m), each standing for up to 11 m of ray, against patches of 4 m and detail of 1.2 m. Moving the eye slid every sample through the noise at the head's speed, so the drawn pattern was the noise on shells round the head and travelled with it (6 m/s running). Flat runs have the same layout; it is most visible in VR.

Built: the march samples world-fixed planes. Three families: x = k `MIST_SLICE_M` and z = k `MIST_SLICE_M` (2.5 m; at most `MIST_STEPS`, now 14, each, which covers the 32 m range), y = k `MIST_SLICE_Y_M` (0.4 m; at most `MIST_SLICE_Y_CAP` 10). A ray takes the planes it meets in [a, b] of 7.5, each sample weighted by the ray's length between two planes (spacing / |dir component|); family weights are dir⁴ less `MIST_SLICE_W_CUT` 0.02, normalised, so a ray mostly marches one family and the blend between them is continuous; a family's capped plane fades as clamp(cap − u, 0, 1) (u its index from a), so a cap never pops. Density, fades and the layer subtraction are unchanged (`mist_rho`, `mist_planes`, `mist_tau` in `wind.cpp`; uniform `mist_slice`). A sample is now a point of the world: moving towards it or past it, it stays where it is; only the wind's drift moves the mist. `mist_march_samples` (`wind.hpp`) is the shader's layout in C++.

Test U441 (`gdext/tests/walk_r6_test.cpp`): two eyes 4 m apart on one ray towards a world point: every sample of the shared 25.7 m is at the same world point with the same weight (15 of 15; the r12 layout 0 of 5), a world-fixed field integrates to the same value from both, every sample lies on its family's plane, and the weights sum to the ray's length within one spacing. Cost: about 7 to 14 samples where the march runs (r12: 5); the pass is drawn only where mist_near > 0 (7.5), so places without mist do not pay it.

### 7.12 r16: hard lines in the mist (Paul's headset run of 2026-12-18, second), as built

Paul (VR, after r15): the mist "now seems to have hard lines/edges", in the evil wood, the fen and over the lake (a straight V crease across the water seen from 17 m up); new with r15. Cause: r15's samples were points on the planes, each weighing a whole spacing of ray (2.5 m / |dir component|, up to 4.3 m). Wherever a plane met the end of the ray (the ground, the water: the depth `dist`) or the slab's floor or top, a whole spacing's weight appeared or vanished at once, so every plane x = k 2.5, z = k 2.5 drew a hard contour on the ground and on the slab (straight lines converging on the water: the V; terraces in the wood). The y family's cap and the dir⁴ blend were continuous; the steps were not.

Built (`wind.cpp`: `mist_seg`, `mist_planes`, `mist_tau`, `mist_column_mean`; uniforms `mist_slice`, `mist_blend`): the march integrates over **intervals** between world-fixed planes. Each interval meeting [a, b] is clipped to it; it takes the place weight m, the floor and the noise at the point where the ray meets its half-plane (k + ½) L (a point of the world: from any eye the same), and the **exact mean of the column profile** over the heights its clipped part spans (`smoothstep(−0.5, 0.4, h) − smoothstep(0.35 t, t, h)`; the smoothstep's integral is a quartic; equal to r11's product of the two within 1e-4: the ramps overlap only for the thinnest patches), times its clipped length; the near and far fades and the layer subtraction are taken at the clipped part's middle. So the end of the ray, the ceiling and the slab move every weight continuously: no step anywhere. Planes: x or z every `MIST_FINE_M` 2 m up to `MIST_SPLIT_M` 8 m from the eye and every `MIST_COARSE_M` 6 m beyond (the split cuts one interval in two, so it is continuous too); y every `MIST_SLICE_Y_M` 0.5 m (at most `MIST_SLICE_Y_CAP` 16, faded: 8 m of height below the ceiling, which is the highest floor round the head; at r15's 4 m the y planes stopped above water lower than its shore, and from 17 m up the lake's mist lost two thirds of its depth). A ray takes the y planes when it is steep (|dir.y| from `MIST_Y_FROM` 0.14 to `MIST_Y_FULL` 0.24, blended: there the slab is crossed within a few y planes, so its noise is sampled where the ray is in it), else the x or the z planes by its larger horizontal part, blended over ±`MIST_XZ_BLEND` 0.15 of |dir.x| − |dir.z| (r15 blended by dir⁴ and so ran two or three families on most rays). About 5 to 9 intervals on a level ray, up to 16 y intervals (most of them one texture fetch above the slab) on a steep one (r12: 5 samples; r15: 7 to 38). `mist_march_samples` is the layout in C++.

Test U441 (r16): two eyes 4 m apart on one ray share every whole interval of the shared part (same world interval, sample point and weight); every sample is on its family's half-plane; each family's intervals tile [a, b] and the family weights sum to 1; the column mean equals the profile's numerical mean (within 1e-3); and the optical depth of a world-fixed field changes smoothly with the ray's end and the floor: its change for 0.1 mm is a tenth of that for 1 mm (measured 0.00088 and 0.000088 for the ray end on a near-level ray; the r15 layout jumps 1.785 for either, a step).

Measured (stereo proxy 2368 by 2536, `--quality vr`, dusk, 1024 check world seed 42; left eye of the mist-only debug picture, `UNMAPPED_MIST_DEBUG`; edge = largest neighbour difference of its red channel, 0 to 255; pixels with edge above 4 and 8, and the mean red R as the mist's amount):

| View | r15 edge >4 / >8, p99.9, R | r16 edge >4 / >8, p99.9, R |
| --- | --- | --- |
| evil wood `551 677`, 1.2 m, pitch −7 | 3,382 / 1,771, 8, 75.2 | 1,263 / 976, 1, 72.8 |
| fen `565 252`, 1.7 m, pitch −5 | 32,136 / 24,843, 76, 68.0 | 24,442 / 14,064, 48, 66.1 |
| lake `611 253`, 17 m, level | 892 / 240, 3, 11.2 | 11 / 1, 2, 16.6 |
| lake from 17 m, pitch −35 | 11,072 / 5,816, 13, 7.6 | 25,775 / 14,721, 22, 16.7 |

The edge pictures show what is left: r15's straight plane lines (terraces in the wood, bars across the water) are gone; what remains are the outlines of reeds, plants and the crest against the mist, which grow with the mist's amount (the lake's R is up by 2.2 times with the 8 m y cap, so its reed outlines are stronger). Cost, GPU of the whole view, mean of two runs, mist on against off (the noise is about ±0.2 ms): r16 fen +0.25, lake 0.0, wood 0.0 ms; r12's five samples fen +0.25, lake −0.05, wood −0.15 ms; r15 (one run) fen +0.1, lake +0.4, wood +0.1 ms. The march costs no more than r12's within the noise of this bench.

## 8. Part 4: weather

### 8.1 Kinds and the choice

`--weather auto|clear|light-clouds|overcast|rain|storm|snow` (default `auto`). r17: the kinds are a spectrum, clear, **light clouds** (Paul, 2026-12-18), overcast, then rain, storm and snow. Alt+U (the flat walk; bare U in the VR mirror window) and the VR control of 10.3 step through clear, light clouds, overcast, rain, storm, snow, then back to clear; Alt+Shift+U backward. Stepping leaves `auto`.

**`auto` (normative, integer):** at open, the start cell's kernel means (6.2 with R = 480 m) of `rainfall` r (mm/yr) and `temperature` T (tenths of °C) choose the weather once for the run:

- u = (uint32(mix64(world_seed_hash ^ WEATHER_KEY ^ (start_x << 16 | start_y))) × 1000) >> 32, with `WEATHER_KEY` = 0x7765617468657221 ("weather!") and world_seed_hash the `meta` seed key's hash as V3D-02's other keyed draws use it (to be confirmed by the engineer).
- Band by r: < 500, 500 to 899, 900 to 1499, ≥ 1500. Shares per mille (clear, overcast, rain, storm): (600, 300, 100, 0), (400, 350, 200, 50), (250, 350, 300, 100), (150, 300, 400, 150). The kind is the first whose cumulative share exceeds u.
- r17 (light clouds): the shares become (clear, light clouds, overcast, rain, storm): (400, 250, 250, 100, 0), (250, 200, 300, 200, 50), (150, 150, 300, 300, 100), (100, 100, 250, 400, 150); each band still sums to 1000, and the fair kinds (clear and light clouds together) keep r1's clear share less 50 per mille, given to light clouds out of overcast.
- Rain or storm with T ≤ 0 becomes snow (a storm keeps its wind).

`rainfall` and `temperature` are annual means (P1-03 3); the viewer reads them as the day's tendency (proposals entry (c)). Without either layer, `auto` gives clear and says so.

**r19 (Paul's headset run of 2026-12-18: "storm" at every stop of the weather tour).** Cause: not a fault of the key. The choice was made once per run at the start cell (as specified above) and kept across tour jumps, and the start, meadow `572 246`, drew u ≥ 950 in the 500 to 899 mm band (5 %, storm). Every stop then showed the start's storm and its means (818 mm, 9.1 °C). Replaced (normative):

- **Area.** A place takes the weather of its **area**: the land region holding its cell (layer `region`, id > 0), else (the sea, id 0, or no region layer) the block of 64 × 64 cells (1,024 m) holding it. u = (uint32(mix64(seed ^ `WEATHER_KEY` ^ 0x7265670000000000 ^ id)) × 1000) >> 32 for a region, the formula above with (start_x, start_y) replaced by the block (bx, by) for a block. r and T are the area's means (sums over its cells divided by their count, truncating; the region sums are made once, one pass over the map). So the weather is one kind over a whole region and the same at a place in every run.
- **When.** At open (the start) and at every jump (tour step, VR's back-to-start, `--at`-style jumps) while the weather is `auto`; walking across a region border keeps the weather (no change in view; a blend between weathers is later work). Stepping the weather still leaves `auto` for the run.
- **Shares (clear, light clouds, overcast, rain, storm), per mille:** < 500 mm (450, 300, 180, 70, 0); 500 to 899 (330, 280, 220, 130, 40); 900 to 1499 (220, 230, 250, 220, 80); ≥ 1500 (120, 150, 250, 330, 150). The fair kinds are the most common below 1500 mm and storm is under 10 % there.
- With T ≤ 0, rain becomes snow and **storm becomes snowstorm** (8.2 r19; it was snow with the storm's wind).
- The status names the area: `weather overcast (auto: region 6, 627 mm, 6.5 C)`.
- Check T193 prints the distribution over a 20 × 20 grid of places and fails if an area holds two kinds, all places have one kind, or storm and snowstorm reach 10 % of the places outside the wettest band.

### 8.2 Weather values (starting points, tuned on pictures)

| Weather | Sun × | Ambient × | Shadow opacity | Cloud cover | Fog end V_b | Fog begin B_b | Wind base | Precipitation |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| clear | 1.00 | 1.00 | 1.0 | 0.15 | 16,000 m (`FOG8_END`) | 400 m | 250 | none |
| light clouds (r17) | 0.95 | 1.00 | 0.90 | 0.50 | 14,000 m | 400 m | 300 | none |
| overcast | 0.30 | 1.15 | 0.35 | 0.95 | 9,000 m | 300 m | 400 | none |
| rain | 0.20 | 1.00 | 0.25 | 1.00 | 5,000 m | 200 m | 600 | rain |
| storm | 0.12 | 0.85 | 0.20 | 1.00 | 3,000 m | 100 m | 1000 | heavy rain, lightning (8.5) |
| snow | 0.25 | 1.10 | 0.30 | 1.00 | 2,500 m | 100 m | 350 | snow |

Under full cloud cover the sky shader greys the gradient toward the horizon colour × 0.9 and hides sun disc, moon and stars; the sun's light keeps its direction (shadows soften by the opacity).

r17 columns added (starting points, tuned on pictures): **grey** g, the share by which the sky, the clouds and the fog colour turn to an even grey (clear and light clouds 0: their clouds keep r5's look with the pink at dusk Paul likes; overcast, rain, storm and snow 1); **sky ×**, the grey sky's brightness against the horizon's (overcast 0.90, rain 0.75, storm 0.55, snow 0.95); **mist ×**, `mist_weather_pm` of 7.5 (clear, light clouds 1000; overcast 900; rain 600; storm 250; snow 500); **saturation −** (0, 0, 0.10, 0.14, 0.18, 0.12). The grey hides the sun disc, the moon and the stars by (1 − g) and the warm glow by (1 − g); cover ≥ 0.95 draws the cloud shader over the whole sky above 5°, so the overcast sky keeps the clouds' coarse texture in grey. `--look-v3d13 weather` keeps r16's picture: cover `CLOUD_COVER_FAIR` 0.30 and every factor 1.

**r19, snowstorm (Paul, 2026-12-18: snow "could be heavier in a snowstorm").** A seventh kind, last in the step order (clear, light clouds, overcast, rain, storm, snow, snowstorm, then clear; `--weather snowstorm`): sun × 0.15, ambient × 1.00, shadow opacity 0.22, cover 1.00, fog end 1,500 m, begin 60 m, wind base 1000, mist × 250, grey 1, sky × 0.75, saturation − 0.15, precipitation **blizzard** (8.4 r19), no lightning. Plain snow is unchanged. Snow lying on the ground, rocks or trees is not in this stage.

### 8.3 Snow high up

With rain or storm, precipitation at the head falls as snow where the local temperature is low: T_h = the `temperature` layer bilinear at the head (6.3's interpolation), less 6.5 °C per km of the head's height above that cell's drawn ground (the layer is at the surface; this term only matters when flying). Snow share σ = clamp((10 − T_h) / 20, 0, 1) in tenths of °C, i.e. full snow at −1.0 °C and below, full rain at +1.0 °C and above, mixed between (both systems at their shares). `--weather snow` sets σ = 1 everywhere.

### 8.4 Precipitation particles (world-anchored)

One `GPUParticles3D` "Precipitation" per kind (rain, snow), **never a child of the camera or head**, `local_coords` false. Its emission box is 80 × 80 m and 4 m deep, centred on the 16 m world grid cell that holds the head (snapped), 14 m above the drawn ground at that cell's centre; it moves only when the head enters another cell, and particles already falling stay where they are. Rain: thin streaks (12 mm × 0.5 m, aligned with velocity), 7 m/s down slanted by the wind (s × 3 m/s along dir), unshaded, alpha 0.25, no depth write; amount 6,000 (rain) or 12,000 (storm) × (1 − σ). Snow: soft discs 15 mm, 0.9 m/s with a drift of s × 1.5 m/s, amount 5,000 × σ. `visibility_aabb` the box plus the fall height. Both are off with `--precip off`.

Particles are not a pure function of the inputs (GPU simulation timing). Every picture the terrain check hashes or measures is taken with `--precip off`; the precipitation checks (T191) read the node's properties and position, never pixels.

**r17, as to be built (replaces the `GPUParticles3D` above):** precipitation is drawn like the fairy motes (6.14), one `MultiMeshInstance3D` per kind ("Rain", "Snow"), children of the preview, never of the camera or head. Each 16 m world cell (`anchor_cells`, 5 × 5 round the head's anchor cell, so 80 × 80 m) holds a fixed list of drops at keyed places (`anchor_key(RAIN_KEY or SNOW_KEY, cell, id)`), each with its own phase; a drop falls down a fixed column from 16 m above the drawn ground at its place to the ground, its height `fract(phase + t v / 16)` of the column on the stage clock t (R4), drifted downwind by the time it has fallen. So every drop is a function of its world place, the clock and the options only: it does not move with the head, both eyes see the same drops, and a picture at a fixed `--wind-time` is repeatable (no GPU simulation). The buffer is rebuilt only when the head enters another anchor cell; the amount (rain 1 − σ, snow σ, times the canopy factor) is a uniform, each drop drawn when its own keyed threshold is under it, so the drops of a lighter rain are a subset of a heavier one's and nothing is rebuilt when σ or the canopy changes. Per cell at the full amount: rain 240, storm 480, snow 200 (8.4's 6,000, 12,000 and 5,000 over the 25 cells), halved at quality `vr` (8.7's first cut, taken from the start). Rain streaks 12 mm × 0.5 m along the velocity (7 m/s down, s × 3 m/s along the wind), alpha 0.25, drawn to 40 m from the head centre and faded over the last 12 m; snow flakes 15 mm soft discs, 0.9 m/s down, drift s × 1.5 m/s and a keyed wobble of 0.3 m, to 28 m. Neither is drawn nearer than 0.3 m to the head centre; both are never smaller than 1.5 pixels of the eye (the light spread wider, as the motes). Unshaded, depth tested, no depth write, fogged; their colour follows the light level of 5.3 and the weather's grey.

**r19, the blizzard.** The snow of a snowstorm, and the snow share σ of a storm (at height or in frost, 8.3), falls as a blizzard: 2,000 drops a cell (1,000 at `vr`; plain snow 400 and 200) with flakes 60 mm across (plain 40 mm), 2.0 m/s down (plain 0.9) and driven s × 3.5 m/s along the wind (plain s × 1.5), so a storm's flakes slant at about 60° and travel about 28 m while they fall, like plain snow's 27 m. Same keys, flakes, wobble, radius and fade as snow; the fall speed is a uniform set with the amount. Cost through the stereo proxy in 8.7 r19.

**Canopy:** under trees the amount is times (1 − 0.75 × W'_canopy / 1000) at the head (6.3's canopy weight, 0 at its 35 m height), so under a dense wood about a quarter of the rain still drips through; a drop is not tested against individual crowns. **Height:** with the head more than 40 m above the drawn ground nothing is drawn (flying over the land; 8.3's σ still holds below). `--precip off` hides both. Because drops are a function of the inputs, the terrain check may take pictures with precipitation on; the default checks keep `--precip off`.

**r20 (Paul's headset run of 2026-12-19, as built).** Two faults:

- **Drops that did not reach the ground on slopes** (at 519 and 520, 501 of seed 42 at 1024: steep ground with large rocks, storm with snow 0.45 there, then snow). Cause: each drop's column stood on the drawn ground at the drop's keyed place, but the drop drifts downwind while it falls (rain s × 3 m/s for 2.3 s, up to 7 m; snow s × 1.5 m/s for 17.8 s and a blizzard s × 3.5 m/s for 8 s, up to 27 and 28 m), so it ended at the height of the ground where it started, metres from where it was: down a slope in the wind's direction it stopped in mid-air (up to 28 m over the ground on a 45° slope), up a slope it passed into the ground, and over a big rock or down a slope from one nothing fell in front of the rock. It was not the snow share or the canopy factor. **Rule:** a drop's height is its height over the ground under its place at that moment: y = ground(x, z) + 16 (1 − f), with x and z after the drift, the wobble and the flutter. The ground is a height map (`RGF`, 1 m a texel) over the drops' 5 × 5 cells and a margin of 32 m for the drift, made on the CPU when the head enters another anchor cell (one pass shared by rain and snow, `precip_height_map`): red the ground a drop ends on (the drawn ground, a water surface or the sea, as the columns' ends before), green the rise of a rock's drawn top over it from the walk's collision cells where they are built (the walk and VR; 0 in the fly view and scripted pictures); the shader samples it at each drop's place, and a drop whose height over the ground is below the rock's rise there has landed on the rock (top or side) and is not drawn. So a drop follows the ground's shape like air near the ground does (driven up a slope it rises with it), reaches the ground under it uphill and downhill on any slope, and never stands under it (but for the 1 m texel's interpolation against the drawn ground). The CPU mirror `drop_place` gains a form with a ground function; U462 adds a 45° slope with a blizzard's drift both ways (every drop between the ground and 16 m over it, and reaching it).
- **Flakes, not dots** (Paul: "plain round dots, some large"). A snow flake's size is 0.45 + 1.3 w² times the flake size (w its keyed wobble phase: many small, a few large; mean 0.88); near, its shape is a soft six-armed star (arms of a keyed thickness, a soft core) or an irregular clump of three soft lobes (half each, keyed), turning about the view axis at a keyed speed and fluttering (seen edge-on now and then: its width times 0.3 to 1.0 on a keyed beat), with a quick flutter of 0.04 m on top of the 0.3 m wobble (`SNOW_FLUTTER_M`); as it gets smaller on screen it fades into the soft speck of r18 (full shape at 4 or more times the 1.5-pixel floor, the speck at 1.5 or less). No texture: all in the shader (a few multiplies and three exponentials a fragment, only on the near flakes' few pixels). Snow and snowstorm alike.

Pictures: `~/.cache/the-unmapped/out/v3d14/r20/before/` and `after/`, `sheet-flakes.png` (375 499, afternoon, snow and snowstorm, near with a 4 × zoom of the centre, and far) and `sheet-slope.png` (520 501 heading 55 pitch −32 and 519 501 heading 51, afternoon, rain, storm, snow). Cost through the stereo proxy at the meadow: no measurable change (8.7 r20).

**r21 (Paul's second headset run of 2026-12-19, as built).** Two faults at 521 516 and 519 501 of `seed42-1024-s27`:

- **Snow that came down and shot back up** over a steep ridge. Cause: r20 put a drop at the ground under its drifted place plus the column times (1 − f), so where the drift climbed a slope faster than the fall (snow 0.9 m/s against a drift of up to 3.5 m/s on a 2:1 ridge) the drop rose; a change of wind strength also moved every drop at once. **Rule (normative):** a drop's life T = 16 m / v; it ends at its keyed place (x_e, z_e) at the end of its life and starts upwind by the drift times T, x(f) = x_e − d (1 − f) T (plus the snow wobble, evaluated at the place's own time). Its height falls in a straight line from top = max(end + 16 m, the highest surface under its path at 8 samples + 0.5 m) to end = the surface at (x_e, z_e): y = top − (top − end) f, so it never rises. A drop is hidden from the first sample where it would be below the surface (more than 0.02 m) to the end of its life, so it never reappears within a life. The drift (`PrecipDrift`: a, b and the switch time) is taken anew only at a drop's life boundary, so a wind change never moves a falling drop; its next life starts at the top. The vertex shader follows `drop_place` in `weather.cpp` term for term.
- **Drops that stopped short** of the ground beside rocks and upwind of the head. Causes: drops started at their place and drifted up to 28 m downwind, so upwind of the head nothing ended within the radius; the rock tops came only from the walk's cells (built within a few metres) and were read through the linear sampler, so drops stood in the air beside a rock. **Rule:** drops end at their keyed place (above); the surface is the max of the ground (bilinear) and a rock map (nearest texel) made from the drawn rock, boulder and marker triangles within `PRECIP_ROCK_REACH_M` 52 m: a texel's rock is the lowest of 3 × 3 vertical hits and counts only when all nine hit above the ground (conservative, so a drop never stands beside a rock).
- **The map on a worker.** The map (ground and rock, 145 × 145 texels round the head's anchor cell) is made by a `WorkerThreadPool` task when the head enters a new anchor cell; until it is ready the old map stays (drops are hidden when it is more than one cell from the head). A scripted run makes it inline. The rock triangles (the walk's boulder and crag sets) are now loaded whenever `--precip` is on, not only when walking or in VR. Time (release, a worker): 0.9 ms with no rock near, 115 to 118 ms with 104,000 rock triangles in reach on the slope at 519 501, 206 ms with 230,000; the main thread only uploads the 145 × 145 texture.

Test **U472** (`gdext/tests/weather_test.cpp`): over a ridge of slope 2.5 with a box rock, maps of two neighbouring anchor cells, snow and rain blowing up and down it, the wind turning at t = 11 s: no drop rises (0), none jumps (0), none is shown again after hidden within a life (0), each is born shown, top ≥ end + 16 m, below the surface by more than 0.5 m in under 5 % of shown samples (1.6 %), the map and the shader's emulation agree, more than half the lives land, and the end error is under 0.01 m. U462 restated (x between the place minus drift × T and the place).

Pictures: `~/.cache/the-unmapped/out/v3d14/r21/before/` (r20) and `after/`, `sheet.png` (521 516 at 33.2 m heading 259 pitch −43 and at 16.5 m heading 264 pitch −33, 519 501 heading 176 at 2.6 m pitch 19, 520 501 heading 55; snowstorm, snow, storm, afternoon) and `sheet-seq.png` (six frames 0.25 s apart over the ridge).

### 8.5 Lightning (storm only; rare and soft)

Off with `--lightning off`; on by default in storms (Q-V3D-14-7). Schedule on the wind clock: the k-th flash at t_k = t_{k−1} + 45 + (mix64(world_seed_hash ^ LIGHTNING_KEY ^ k) mod 76) seconds (45 to 120 s; t_0 = 20 s), `LIGHTNING_KEY` 0x6C696768746E696E ("lightnin"). A flash raises the ambient energy by at most +0.35 and the sky's brightness by +0.3: a rise of 0.15 s, a hold of 0.1 s, a fall of 0.6 s (smoothstep), never a white screen; no second flash within 45 s; no thunder (no sound in this stage). With a frozen wind clock (every check run) no flash occurs. r17: the flash raises the environment's ambient energy by 0.35 × f and its background energy multiplier by 0.3 × f (f the envelope, 0 to 1), so the sky brightens without a redraw of its radiance and no pixel goes to white; with `--wind-time` given the clock is fixed and no flash occurs either.

### 8.6 Stereo and comfort

Rain and snow are world objects seen by both eyes at their true depth; the emitter does not follow small head motion, so rain does not "stick" to the view. Lightning lights the whole scene equally in both eyes and fades over 0.85 s.

### 8.7 Cost cap (part 4)

**≤ +0.5 ms own median and ≤ +0.5 ms p99** at 2048 in VR in a storm (heaviest case); clear and overcast ≤ +0.1 ms. First cut: amounts halved at `vr`; second: streak length 0.5 → 0.35 m.

**r18, as built (part 4):** `gdext/src/terrain/weather.{hpp,cpp}` (no Godot types) and `terrain_preview_weather.cpp`. Tuned on pictures (`~/.cache/the-unmapped/out/v3d14/r18/p1/sheet-*.png`, snow `p3/sheet-snow.png`): snow 400 drops a cell (200 at `vr`; 200 read as a few dots), flakes 40 mm (15 mm were under two pixels at 10 m), the flake's soft edge `exp(-1.2 r²)`; rain as in 8.4 r17. Grey weather turns the sky's gradient branch on (`atm_on`), so an afternoon overcast is grey and not Godot's procedural blue. The terrain check runs earlier checks with `--weather clear --precip off`, and T190's expected strength starts from the weather's wind base.

Cost through the stereo proxy (2368 × 2536 an eye, `--quality vr`, 1024 world, GPU mean of `--gpu-view`, two runs each; Paul's SteamVR may have been running, so indicative): meadow `572 246` storm 7.45 ms against 6.95 with `--precip off` (+0.5, at the cap; p10 +0.7), rain 7.35, snow 7.4, clear 7.5; fen `565 252` at dusk with mist on: storm 6.85 against 6.95 off (no difference within noise), rain 6.85, snow 7.0, clear 6.7; dense wood `880 660` (canopy 0.25 of the drops): storm 6.7 against 6.7 off. Overcast and light clouds change only uniforms (no measurable cost). The second cut of 8.7 (streaks 0.35 m) is not taken.

**r19 cost of the blizzard** (stereo proxy 2368 × 2536 an eye, `--quality vr`, 1024 world, `--gpu-view`, three runs each at `375 499` heading 180, afternoon; sheet `~/.cache/the-unmapped/out/v3d14/r19/sheet-r19.png`): snowstorm 7.1, 7.1, 7.6 ms against 7.7, 7.6, 7.7 with `--precip off`; storm 7.1, 7.1, 7.0 against 7.6, 7.1, 7.1. The runs fall in two groups (about 7.1 and 7.6 ms) whatever the weather, so the blizzard's 25,000 flakes at `vr` add nothing measurable within that noise; the cap of 0.5 ms holds. Cloud drift is one global vec2 a frame: no measurable cost.

**r20 cost** (stereo proxy 2368 × 2536 an eye, `--quality vr`, 1024 world `seed42-1024-s27`, `--gpu-view`, meadow `572 246` heading 200, afternoon, three runs each; the Steam client was open but idle, no SteamVR, the GPU otherwise idle; before runs 1 and 2 had a debug build compiling alongside): before (r19) storm 7.8, 7.6, 7.1 ms, snowstorm 7.1, 7.9, 7.0, `--precip off` 7.1, 7.6, 7.1; after (r20: the height map read in the vertex shader, the flake shape) storm 7.6, 7.5, 7.0, snowstorm 7.5, 7.7, 7.1, off 7.5, 7.4, 7.5. The runs fall in the same two groups (about 7.1 and 7.5 to 7.8 ms) whatever the weather: no measurable change. The height map (145 × 145 texels) is made on the CPU at each anchor-cell change; its time is printed once at open (`precip: height map ... in N ms`; 0.9 ms at 520 501 in the fly view, release build).

**r22 hitches** (Paul: one frame of 26.7 ms main and one of 111.7 ms render CPU when rain or snow first started in an area; tour jumps of 24 to 45 ms main). As built: (1) the drops' shader is made once at open and shared by rain and snow; both materials and multimeshes are made then too and drawn for the first `PRECIP_WARM_FRAMES` (12) frames with one drop and a 1 × 1 stand-in height map, so the pipelines are compiled before the first rain; (2) the drops of the 25 cells round the anchor are laid out on the worker that builds the height map, at the most a cell can hold for both kinds (rain and snow), and kept per cell (at most 64 cells); a rebuild copies the first `per_cell` drops of each cell (drops are keyed by id, so a smaller count is a prefix), and lays a missing cell out at once only as a fallback; (3) the low-fog pass (`low_fog_make`) is made at open and drawn as a no-op during the same warm-up; (4) after a tour jump the mist window is built on a worker (the old window does not reach the new place, so there is no mist for those frames); scripted runs and checks still build it at once; (5) the tour panel is made at the start with every printable character, drawn far below for 0.3 s, so a jump's text needs no new glyphs; (6) the tour's placement waits for its collision cells (V3D-15 16.11). Measured in a drawn proxy run (Xvfb, release, `523 500` heading 357; the event's frame and the 8 after, worst main and render CPU, ms): first rain 24.6 / 2.5 before, 3.2 / 2.3 after; storm step 15.6 / 2.1, 5.0 / 1.9; snowstorm 11.6 / 2.2, 3.4 / 2.4; tour stop 1 32.0 / 3.7, 5.5 / 3.9; stop 3 (storm) 30.6 / 3.2, 6.3 / 3.1; stop 4 8.5 / 2.7, 4.3 / 3.5; second round of the tour 4.0 to 7.8 main, at most 4.4 render. The render-thread spike of 111.7 ms was not reproduced locally (at most 5.5 ms before). Left over 4 ms: the storm step's 5.0 (the drops' amounts, 2.4 ms of it the snow layer built for the first time) and the jumps' near-tier frames (up to 7 ms: the new place's terrain and cover), which predate this round. The trace writes a `drops` state line when the drop count changes by itself (from or to 0, or by a quarter, at most every 0.5 s); after the stop-3 jump in storm the drops come back two frames later (`drops: precip 6000`).

Trace v2, example lines (proxy run with the trigger hook at frames 200 and 320):
`UNMAPPED-VR-TRACE: state 1 at frame 198 (weather step): quality vr (lod scale 0.50, impostor scale 0.80, cover radius 88 m, near radius 1536 m, far end 4000 m, shadows 400 m, 2 splits, first 50 per mille, atlas 8192, plant shadows, no ssao, render scale 0.87 set, viewport scale 0.87 bilinear, msaa off, screen aa off, taa off), eye 1024 x 1024 (vr proxy), time 13:32, weather rain, wind 0.60, motes 0/0, precip 2904`;
`UNMAPPED-VR-TRACE: worst own 2 at 5.02 s: own 7.2 ms (...); calls 2012, primitives 0.95 M, objects 2130, motes 0/0, precip 5808, state 2`.

## 9. Interplay with earlier stages

- `apply_fog` (V3D-08) becomes the one place that sets fog, sky ground colour and grade from 5.3, 6.5 and 8.2; key F keeps switching the distance fog (with fog off, moods still change light and colour, and the status says `fog off`).
- Key L (V3D-07 9.2) still restores V3D-06's light; with L at V3D-06, time of day does not move the sun (status note).
- Water (V3D-12): the water shader's sky and sun inputs must follow the moving sun and sky colour (to be confirmed by the engineer which uniforms it reads, W97); its waves keep their direction from the same wind row; wave speed does not change with weather in this stage.
- Far cards' backlight (V3D-13 18.2) reads `unmapped_sun_toward`, which now follows the casting light.
- Corruption (V3D-09 7) is unchanged; the `corrupt` mood reads its grid and follows key X.
- r11, part 3: the low-fog pass (6.11) carries the mist (7.5) and is drawn also where only mist needs it; the fairy motes (6.14) are drawn after it and dimmed by the layer only, which is why mist is held off fairy land; V3D-15's collision reads unswayed stems (7.3); the 6.13 noise measure is taken at a frozen clock (7.4).

## 10. Options, keys, VR controls, status

### 10.1 Options

| Option | Values | Default |
| --- | --- | --- |
| `--look-v3d13 <list>` | `all`, or a comma list of `sky`, `time`, `moods`, `wind`, `mist`, `weather`: those items as V3D-13 r21 (`wind`, `mist`: shaders built without the sway block or the march) | none |
| `--time` | 5.1 | `afternoon` |
| `--weather` | 8.1 | `auto` |
| `--moods` | `on`, `off`, or a comma list of mood ids to turn off (6.1) | on |
| `--mood-radius <m>` | 64 to 512 | 160 |
| `--fog-mode` | `depth`, `volumetric` | `depth` |
| `--wind` (r11) | `on`, `off`: sway on or off (the mist still drifts with s) | on |
| `--wind-strength` | `auto` (7.1) or 0 to 1000 (`: auto or 0 to 1000`) | auto |
| `--wind-radius <m>` (r11: was 0 to 200) | 0 to 60 (`: 0 to 60`); each material sways to min(D, R_imp), 7.2 | 30 |
| `--wind-shadows` (r11, 7.4) | `on`, `off` | on |
| `--wind-time <s>` (r9, 6.14) | 0 to 3600 | interactive clock (R4) |
| `--mist` (r11, 7.5) | `on`, `off` | on |
| `--precip` | `on`, `off` | on |
| `--lightning` | `on`, `off` | on |
| `--stars`, `--clouds` | `on`, `off` | on |
| `--shadow-filter` (r5, r8) | `auto` (the project's soft filter, flat and in stereo since r8; r5 had hard in stereo), `soft`, `hard` | `auto` |
| `--shadow-roll` (r8, 6.13) | `on`, `off` | on |
| `--rock-detail` (r8, 6.13) | `on`, `off` | on |
| `--fairy-motes` (r9, 6.14) | `on`, `off` | on |

Environment: `UNMAPPED_ATMOSPHERE=off` = `--look-v3d13 all`. Refusals follow V3D-07's pattern (`--<option> <v>: <allowed values>`, exit 1); `--look-v3d13 <v>: all, or a comma list of sky, time, moods, wind, mist, weather` (r11: `mist` added). Every option is accepted with `--vr` (V3D-11 6.1) and with `--perf` (the paths' camera is fixed, the atmosphere is not).

### 10.2 Keys (flat window)

Y next time preset, Shift+Y previous; U next weather, Shift+U previous; I moods on and off; Z wind on and off. These letters are unused today (the preview binds W, A, S, D, E, Q, R, T, G, J, K, L, V, X, C, O, F, P, M, N, B, H). `HUD_KEYS` gains `, Y time, U weather, I moods, Z wind`.

r11: V3D-15 4 put every look key behind Alt (I is Alt+I there; Alt+R, T, G, J, K, L, V, C, F, X, P, O, I, M are taken). Part 3 binds **Alt+Z** sway on and off and **Alt+N** mist on and off (each prints its status line); a bare Z or N press behaves as V3D-15's bare look letters (`view keys need Alt: Alt+Z wind`; bare N stays the marker jump). `HUD_ALT_KEYS` gains `, Z wind, N mist`. Part 4's U follows the same rule when built. No new VR control: Paul compares variants by launch options (12.4). r17 (part 4): **Alt+U** next weather, **Alt+Shift+U** previous, in the flat walk; bare U and Shift+U in the VR mirror window (its keys are bare); a bare U in the walk shows `view keys need Alt: Alt+U weather`. `HUD_ALT_KEYS` gains `, U weather`. Each step prints the status line (R8).

### 10.3 VR controls

Existing (unchanged): left stick walk, left grip run, right stick x snap turn, right stick y up and down in fly mode, right A fly toggle, right B the tour's next place, left Y screenshot (V3D-11 5.2 and its feedback rounds).

| Input | Action |
| --- | --- |
| **left X** (`ax_button` on the left controller), press edge | next time preset (5.1) |
| **left trigger** (`trigger` on the left controller) rising above 0.8, re-armed below 0.3 | next weather (8.1) |

The right trigger stays free (the design's point-and-trigger casting). Both new inputs are ignored while the session is not focussed (V3D-11 3.3), and each change prints its status line (R8) so the mirror window and the log show it. That Godot's default action map gives `ax_button` and `trigger` on the left Touch controller under SteamVR is to be confirmed (W98). `VrInput` gains `x_left` and `trigger_left`; `VrEvents` gains `time_step` and `weather_step`. r17: `VrState` gains `trigger_armed` (true at the start): the step happens when the trigger rises above 0.8 while armed, which disarms it; it re-arms below 0.3. Test hook (the time's twin): `UNMAPPED_VR_TEST_WEATHER=<n>[,<m>...]` holds the left trigger at 1 in those frames.

### 10.4 Status line

`atmosphere: time 13:32 (afternoon, sun 210/39), weather rain (auto: 1130 mm, 6.4 C), wind 0.60 toward NE to 30 m; moods corrupt 0.62, mist 0.00, moor 0.00, steppe 0.00, canopy 0.41, high 0.00, fairy (stand-in) 0.00; fog depth to 1100 m` (weights as two-decimal fractions, truncated, as `corruption_fraction`). Variants: `atmosphere: V3D-13 (--look-v3d13 all)`; `fairy (stand-in) none` with no faerie land; `wind direction assumed`. Printed at open, on every key or button change, and when any mood weight crosses a multiple of 0.25 (not every frame).

r17, the weather item after the time: `weather rain (auto: 1130 mm, 6.4 C)`, `weather rain (auto: no climate layers)` (then clear), `weather overcast` (stepped or given), `weather as V3D-13` (`--look-v3d13 weather`); with rain or storm and σ > 0 at the head `, snow 0.40 here`; `, precip off` and, in a storm, `, lightning off` when switched off. σ crossing a multiple of 0.25 prints the line as the moods do.

r11, part 3 items after the weather: `wind 0.35 toward NE to 30 m` (s / 1000 truncated, D), `, shadows still` with `--wind-shadows off`, `wind off`; then `mist 0.80 (bog)`, `mist none` or `mist off` (7.5); a mist value crossing a multiple of 0.25 prints the line as the moods do.

### 10.5 Trace and bench

The frame trace record format is unchanged (V3D-12 trace v1); each atmosphere change adds a log line `UNMAPPED-VR-TRACE: atmosphere at frame <n>: <status>`, so a replay can be run with the same options. `--bench` gains one line in V3D-07 10.3's form: `UNMAPPED-TERRAIN-BENCH: atmosphere: base <ms>, +sky <ms>, +moods <ms>, +wind <ms>, +mist <ms>, +weather <ms> (300 frames each, mean; max <ms>)` with weather storm for the last (r11: `+mist` added; `+wind` at `--wind-strength 1000`; a part not built prints `-`).

**r17, the headset trace's state lines (Goal: explain the headset's 12 to 13.5 ms GPU at tour place 8 against the proxy's 7.7 ms).** The trace record becomes version 2, 100 bytes: v1's 80 bytes, then the frame's draw calls, primitives (triangles drawn) and objects in frame (Godot's `RENDERING_INFO_TOTAL_*_IN_FRAME`, read once a frame), the index of the state line in force, the fireflies and sparkles drawn and the precipitation drops in reach (16-bit each). v1 files still read (the new fields 0). A **state line** `UNMAPPED-VR-TRACE: state <k> at frame <n> (<why>): quality vr (lod scale 0.50, impostor scale ..., cover radius 88 m, near radius ... m, shadows 1500 m, 2 splits, first 50 per mille, atlas 8192, render scale 1.00 set, viewport scale 1.00 bilinear, msaa 2x, screen aa fxaa, taa off), eye 2368 x 2536 (the XR interface's render target), time 13:32, weather clear, wind 0.25, motes 0/0, precip 0` is printed at the start, at every tour arrival and every time or weather step, and kept in memory; 90 frames after each (one second at 90 Hz) a **sample line** `UNMAPPED-VR-TRACE: sample <k> at frame <n> (<why> + 90 frames): gpu mean 7.71 ms, max 9.10 ms; calls 2210, primitives 3.42 M, objects 1890 (means of the 90 frames)` follows. At the end, each `worst own` and `worst interval` line of the summary gains `; calls ..., primitives ... M, objects ..., state <k>`, and the summary lists the state lines again, so a headset log and a proxy log of the same tour compare line by line. Cost: three counter reads and a few stores a frame (well under 10 µs); the strings are built only at the events.

**r19, shorter state lines (Paul's headset log of 2026-12-18 repeated the full quality text 80 times).** The record format is unchanged (the states are not in the file; v1 and v2 files read as before). State 0 is printed in full at the start; every later state line, during the run, prints only the items that changed since the state before it (`UNMAPPED-VR-TRACE: state 2 at frame 2761 (time step): time 18:00, precip 5688`; `no change` when none did). The items are those of the full line: each quality item, the eye, time, weather, wind, motes and precip. The summary at the end lists state 0 in full and then only the states a `worst` line names, each as its changes since the state listed before it (`state 7 (since state 2): time 23:00, precip 4210`), so the chain is exact without the states between.

## 11. Budget summary (2048, VR, own time)

| Part | Median cap | p99 cap |
| --- | --- | --- |
| 0 | wins ≥ 1.0 ms | wins ≥ 1.5 ms |
| 1 sky and day/night | +0.4 | +0.4 |
| 2 moods (depth fog) | +0.3 | +0.3 |
| 3 wind (storm strength) and mist (r11: sway ≤ 0.15, mist ≤ 0.15; 7.7) | +0.3 | +0.3 |
| 4 weather (storm) | +0.5 | +0.5 |
| **after the stage** | **≤ 6.9 ms** | **≤ 11.1 ms** |

Load time added: ≤ 0.2 s at 2048 (faerie facts and the first kernel cells). Memory added: ≤ 8 MB static, ≤ 16 MB video (part 3: the mist window 128 KB, the noise 8 KB; a window build on a worker ≤ 5 ms).

## 12. Tests

### 12.1 Unit tests (`gdext-terrain-tests`, `gdext/tests/atmosphere_test.cpp`, no Godot)

| Id | Test |
| --- | --- |
| U305 | sun: at 12:00 azimuth 180 and e = 90 − 52 + 4.5; at 13:32 within 0.3° of 210/39; sunrise 05:37 and sunset 18:23 to the minute; e rises monotonically from 00:00 to 12:00 and falls after; morning and afternoon symmetric about south; moon = −sun; vectors unit length to 1e-9 |
| U306 | time: `HH:MM` parsing and every refusal text; presets give their minutes; next and previous cycle (from a non-preset time, the next later preset; wrap at night → dawn) |
| U307 | light table: exact at every row; continuous between rows; clamped beyond −18 and 60; the 39° row equals V3D-07 9.1's sun and ambient and `SKY_HORIZON_RGB` |
| U308 | mood indicators: hand grids of biome keys and corruption values give 6.1's indicators; `blighted_waste` 600; X off gives corrupt 0 |
| U309 | kernel: K on a hand grid against a brute-force sum (cells outside the map left out, R − d weights, truncation); bilinear W exact at cell centres, continuous across cell edges, clamped at the map edge; altitude factors at 0, 40, 170, 300 m and canopy at 12, 23.5, 35 m; `high` at altitude |
| U310 | fairy stand-in: hand facts (a faerie region, a faerie settlement, a mixed settlement at 499 and 500 per mille, a non-faerie world) give 350, the fall of 150 to 700 m, and none |
| U311 | combination: min rule order-independent (every permutation of the reducing moods gives the same V); extension; factor products; colour order fixed; saturation clamp; ambient floor 0.22 |
| U312 (r11, `wind_test.cpp`) | wind: the eight D8 codes give their unit vectors; no row gives NE and the flag; s = 250 with no moods, plus mood deltas with one truncating division, clamped at 0 and 1000; `--wind-strength` replaces it; `wind_base_pm` moves it one for one |
| U313 | weather auto: u from the key; the four bands at their edges (499, 500, 899, 900, 1499, 1500 mm); cumulative choice; T ≤ 0 turns rain and storm to snow; no layers gives clear |
| U314 | snow share σ at T_h −1.0, 0, +1.0 °C and with height above ground |
| U315 | lightning: gaps within [45, 120] s for k up to 1000, reproducible; envelope peak ≤ +0.35, total length 0.85 s; frozen clock gives none |
| U316 | precipitation anchor: emitter centre is the head's 16 m cell centre; moving within a cell does not move it; crossing an edge moves it by exactly 16 m |
| U317 | VR inputs: left X press edge steps time once per press; left trigger hysteresis (0.85, 0.5, 0.85 gives one step; 0.85, 0.2, 0.85 gives two); unfocused ignored; right A, right B and left Y keep their events (V3D-11 U134 to U140 and the feedback tests still pass) |
| U318 | options and status: every option of 10.1 and its refusal text; `--look-v3d13` lists; `UNMAPPED_ATMOSPHERE=off`; the status line of 10.4 on a hand state, with and without faerie land |
| U460 (r17, `gdext/tests/weather_test.cpp`; U460 to U467) | the weather table of 8.2 with light clouds: names, parse and refusal (`--weather x: auto, clear, light-clouds, overcast, rain, storm, snow`), step forward and back through six kinds, every row's values; `--look-v3d13 weather` gives r16's base |
| U461 | 8.1 r17 shares: each band sums to 1000, the band edges, the cumulative choice at u 0, 399, 400, 649, 650, 999 in the first band |
| U462 | the precipitation drop: its place is a function of cell, id, clock and wind only (two head positions give the same world point for every drop of a shared cell, as U441); falling within the column; drift downwind; the amount threshold gives subsets |
| U463 | the canopy factor and the height cut-off; counts per cell at flat and vr |
| U464 | the VR trigger hysteresis of 10.3 (0.85, 0.5, 0.85: one step; 0.85, 0.2, 0.85: two; unfocused: none) |
| U465 | the status items of 10.4 r17 |
| U466 | the trace v2 record: encode and decode round trip; a v1 file still reads; the summary's incident lines carry calls, primitives, objects and state |
| U467 | the state and sample line texts on hand values |
| U330 to U333 (r8, `gdext/tests/shadow_fit_test.cpp`) | the light roll zeroes y·head and keeps the axes orthonormal; it holds within 64 m and is set again past it; Godot's float fit at a still head 10 km out moves the grid more than 0.05 texel in more than half of 120 frames, near the origin in none; with the roll the y grid does not move at four times and four places |
| U334 (r8) | the vr quality has two splits, atlas 8192 and first split 50 per mille, with texels under 1 cm and 2 cm at the snow pose; the flat qualities keep 4096 and 100 |
| U400 (r11, `wind_test.cpp`; U400 to U406) | sway mirror of 7.3 in doubles: fade 1 to R − 9, 0 from R, monotone, R = min(D, R_imp) with R_imp 56.4 / 30.1 m (vr) and 112.8 / 60.2 m (flat) from `lod_switch`; offset exactly 0 at s 0, D 0, h ≤ h₀ and h = 0; bound 1.05 s A + s × flutter over 10,000 keyed samples; g(x + 4.07 Δt, t + Δt) = g(x, t); the same offset for two meshes sharing O, H, P (the swap) |
| U401 | shader text: cover, leaf and bark-sway shaders hold the block once, read `unmapped_camera`, `unmapped_wind_*` and `PROJECTION_MATRIX[3][3]`, and contain none of `TIME`, `CAMERA_POSITION_WORLD` (inside the block), `VIEW_INDEX`, `EYE_OFFSET`; `STONE`, rock, crag, impostor, class-impostor and `--look-v3d13 wind` variants hold no block; 7.2's per-kind uniforms |
| U402 | mist channels from hand grids (bog 1000 / 700, evil from I_corrupt 250, 500, 750, water 0 to 9 points, floor on land and water); masks (mist mood, corrupt mood, key X) |
| U403 | mist time factors at e = −1200, −600, 600, 1400 cd and the seven presets (7.5's table); place weight with fairy 0, 500, 1000 and `mist_weather_pm` 0, 500, 1000; bilinear head value exact at cell centres and changing by ≤ 1000 × 0.25 / 16 + 1 per 0.25 m |
| U404 | the noise texture: bytes from `MIST_NOISE_KEY`, equal on two builds (a hash of the 8,192 bytes pinned in the test), wraps at 64 |
| U405 | window: the rebuild rule (32 cells), shared cells equal across a rebuild, outside the map 0 |
| U406 | options, refusals and status of 10.1, 10.2 and 10.4 (r11 items); `--look-v3d13` with `mist`; Alt+Z, Alt+N and the bare-letter hint |

### 12.2 Terrain check (`gdext-terrain-check`; adds ≤ 40 s on `linux-gcc-debug`)

Every existing run gains `--look-v3d13 all`, so earlier checks keep their numbers (T14, T59 and the light and fog checks still hold). New runs use `--wind-time 0 --precip off` unless stated; pictures at the check's usual size.

| Id | Run | Check |
| --- | --- | --- |
| T179 | w1024, `--look-v3d13 all` | the environment, sun, sky material and fog equal V3D-13's (V3D-07 T59's values, V3D-08's fog); no `Moon` light; no shader carries `unmapped_wind_` |
| T180 | w1024, each preset | `Sun` −Z equals `sun_direction(t)` within 1e-5; energy and colour from 5.3; `Moon` opposite; exactly one directional light with shadows on, the right one per 5.5; `unmapped_sun_toward` follows it |
| T181 | w1024 | the sky shader holds the star, moon and cloud code, no `TIME`; the sky material's parameters at each preset and weather equal the core's values |
| T182 | w1024 `--time night`, start pose | mean luma in [18, 70], p10 > 6; `twilight` > `night`, `dusk` > `twilight` (means) |
| T183 | w1024 `dawn`, `noon`, `dusk` | horizon pixels' R/B at dawn and dusk ≥ 1.15 × noon's |
| T184 | w1024 at `--at-corruption`, a fen cell, an alpine cell, a steppe cell, a forest cell (the check finds each by biome) | the viewer's mood weights equal the check's own computation of 6.2 and 6.3 (its own kernel), exactly |
| T185 | w1024 `--at-corruption`, noon | luma with moods on over moods off in [0.55, 0.85]; fog end equals 6.5's |
| T186 | w1024 at the fen cell | fog end ≤ 1,200 m; height fog density 0.08 × w; `--moods mist` (off) restores the base; r7: Godot's height fog density 0, the low-fog pass drawn with density `MOOD_LOW_FOG` × w and a sky haze above 0.2, no pass at zero weights |
| T187 | a check world with a faerie realm at Y (engineer chooses the seed, named in the check), and w1024 | weight > 0 on faerie land, 0 at a cell 2 km from it; status says `fairy (stand-in)`; on a world without faeries `none` |
| T188 (r11) | w1024 | the cover, leaf and tree and shrub bark materials use shaders with the sway block and 7.2's uniforms; rock, crag, stone, snag, stump and impostor materials do not; no shader of the preview contains `TIME`; `unmapped_wind_time` is 0 in the run |
| T189 (r11) | w1024 forest start, `--wind-strength 1000` at `--wind-time 0` and `0.7` | pixels differ in ≥ 0.5 % of the view; none whose depth is beyond D + 2 m (a mask render with every material's reach); `--wind off` and `--wind-radius 0` give pictures identical to each other and to `--look-v3d13 wind` |
| T190 (r11) | w1024 | `unmapped_wind_dir` equals the climate row's D8 vector; strength per 7.1 with the check's own sum; the four globals set |
| T260 (r11) | the four check poses of 6.10 (forest start, mountain, pool, stream bank), w1024 | with `--wind off --mist off` byte-identical to 142c7450; with `--look-v3d13 wind,mist` no shader holds the block or the march (U401's tokens) |
| T261 | w1024 forest start, `--wind-strength 1000`, t 0.7 | `--wind-shadows off`: `unmapped_wind_shadows` 0, plants' pixels as with on, and the picture differs from on (the shadows); the shadow pass of the LOD 0 casters is the only change (pixels outside a mask of plants and their shadows equal) |
| T262 | w1024 fen cell (T184's) at `--time dusk` | pass drawn with `mist_on`; status `mist ... (bog)`; mist on against off differs in ≥ 1 % of pixels, none beyond 48 m; `--wind-time 0` and `5` differ (drift); at `--time night` lower-half mean luma on / off ≤ 1.03 |
| T263 | w1024 a lake shore (`--at-water lake`) | `dusk` and `twilight`: water mist > 0 and the pass drawn with no mood haze; `noon` and `night`: `mist none` and no pass; the T187 faerie world's faerie settlement: `mist none` |
| T264 | w1024 | a cell 2 km from any bog, evil or still water with no mood haze: no `LowFog` drawn; walking 0.25 m steps across a fen edge, the status value changes by ≤ 17 per mille a step |
| T265 | w1024 `--bench` | the bench line has six figures (T194 restated) |
| T266 | w1024 | moving the head 40 cells rebuilds the window once; the mist at the shared cells is equal before and after |
| T191 | w1024 `--weather rain` and `snow`, `--precip on` | the precipitation node exists, is not under the camera or XR head, `local_coords` false, its position the head cell's snapped centre, amounts per 8.4; at an alpine pose under rain σ > 0; no pixel hash taken |
| T192 | w1024, each weather | `auto` gives the check's own choice at the start cell; env values of 8.2 |
| T193 | own process, `--vr` fallback (V3D-11 T106) with `--time night --weather rain` | accepted; status line printed; quality `vr` |
| T194 | w1024 `--bench` | the atmosphere bench line is printed with five figures |
| T195 | w1024 each preset, fog on | the sky's ground colour equals the sea mixed toward the fog colour by `FOG8_DENSITY` (no edge at the horizon) |
| T196 | w1024 at the corruption peak | murky water on (`murk_on`, `murk_tex`) with the corrupt mood; off with it masked |
| T197 | w1024, the seven time presets | the shadow filter quality is set at most once |
| T205 (r8) | w1024, the seven time presets | the casting light's y axis is within `SHADOW_ROLL_HOLD_M` + 1 m of perpendicular to the camera's position |

### 12.3 Pictures (engineer, Xvfb, `--hud off`, `~/.cache/the-unmapped/out/v3d14/`)

Seed 42 at 1024 and 2048: each preset at the forest start; the dead wood (`--at-corruption`) at noon with moods on and off; a fen, a moor, a steppe and an alpine view at afternoon; each weather at the forest start; a faerie view on the T187 world. Side by side with `--look-v3d13 all`.

Part 3 (r11), every picture at a fixed `--wind-time`: the forest start and a reed shore at `--wind-strength 1000`, t 0, 0.25, 0.5, 0.75 (a strip) and a difference image against `--wind off`; the same with `--wind-shadows off`; mist at the fen at dusk and night, the dead wood at noon and night, the lake `611 253` (1024) at dusk and noon, each against `--mist off`; t 10 and 11 (drift in a second); a pose inside a patch, looking down and level; a fairy place at dusk (no mist). `--sway` frame series stay as V3D-12 made them.

### 12.4 Headset checklist (Paul, one session per part)

| Id | Part | Check |
| --- | --- | --- |
| HA0 | 0 | the 2026-12-12 route feels smoother; tour jumps no longer stutter (or the fade is acceptable) |
| HA1 | 1 | left X steps the time; dawn and dusk read as such; night is dark but walkable; stars steady, not shimmering |
| HA2 | 2 | the dead wood feels evil by day (fog, dim light) and still readable; fen mist, moor cloud, forest gloom, steppe distance noticeable but not tiring; the fairy stand-in looks deliberate |
| HA3 (r11) | 3 | One session, sway, mist and shadows together, tour `~/.cache/the-unmapped/out/vr/tours/wind-mist-1024.txt` (forest start, reed shore, fen at dusk, dead wood, a lake at dawn, a faerie wood), launched in turn as: default; `--wind-shadows off`; `--wind-strength 1000`; `--wind-radius 20` and `45`; `--mist off`; `--time night`. Judge: grass, reeds and crowns sway near you and nothing far moves; no edge where sway stops; feet and trunks stay put; the default (clear, s 0.25) is visible but calm; swaying shadows against still ones, and against the shimmer of 6.13 (Q-V3D-14-12); mist reads as drifting, swirling patches, not a layer or cards; walking through a patch is comfortable; mist does not glow at night; fairy places stay clear; dead wood feels evil |
| HA4 | 4 | left trigger steps the weather; rain does not feel stuck to the face; snow high up; lightning soft enough |

## 13. Invariants

1. With `--look-v3d13 all`, no node, material parameter or global parameter differs from V3D-13 r21's (T179).
2. Mood weights are in [0, 1000] and equal 6.2 and 6.3 exactly for any head position.
3. No shader of the preview reads `TIME`; every moving shader reads `unmapped_wind_time`.
4. Exactly one directional light casts shadows.
5. No atmosphere node is a descendant of the camera, `VrOrigin`'s head or a controller.
6. Impostor cards, far-tier instances and anything at or beyond its material's `sway_reach` never sway; the reach never exceeds the distance at which an impostor can replace the model (r11: LOD 0 and LOD 1 sway alike, 7.2).
7. The ambient energy is never below 0.22.
8. Nothing is written to the world file or the source tree.
9. (r11) The sway offset is 0 at and below h₀ of every instance, and a function of world position, instance, clock and options only; the mist is a function of world position, clock, options and the head centre's weights only: both eyes see the same.

## 14. Determinism notes

Nothing reaches a world file. The core's integer parts (6.2, 6.3, 7.1, 8.1, 8.5) are exact on every platform; the sun and light table are doubles evaluated in a fixed order and compared with tolerances. Pictures are a function of the inputs because the wind clock is an input (R4), the sky has no `TIME` and its radiance updates on change only, stars and clouds are hashed from directions and positions, and particles are left out of every hashed or measured picture. Lightning depends only on the wind clock and a keyed draw. VR head motion is not repeatable and need not be.

r11, part 3: wind strength, cell channels, time factors and the head's mist value are integers (7.1, 7.5); the noise texture is keyed (`MIST_NOISE_KEY`, U404); the shaders are float functions of world positions and the clock, so a scripted picture at a fixed `--wind-time` is repeatable on one machine (not compared across GPUs). Float range: the clock is float32, so after 1 h a step is 0.24 ms (0.003 rad at 1.8 Hz) and after 10 h 2 ms (0.02 rad): no visible step. World x up to 16 km over an 8 m wave gives 2,000 cycles, resolved to about 0.001 rad; noise coordinates (p − drift)/17 m stay under 2,000, 0.01 texel. The march has no screen-space dither, so nothing differs between the eyes.

## 15. To verify (engineer, first)

| Id | Assumed |
| --- | --- |
| W90 | the preview's sky is `ProceduralSkyMaterial` with Godot 4.7's default top colour; read the value for 5.3's 39° row |
| W91 | a sky shader without `TIME` in `Sky.PROCESS_MODE_AUTOMATIC` updates its radiance only when a uniform changes; else use `PROCESS_MODE_QUALITY` with updates driven by the viewer |
| W92 | `AT_QUARTER_RES_PASS` works in the multiview (stereo) path |
| W93 | the public calls that give a region's holder and its race at Y, and a settlement's races at Y (`Timeline::region_holder`, `settlement_races`, as `corruption_facts` reads camps) |
| W94 | height fog (`fog_height`, `fog_height_density`) applies with `FOG_MODE_DEPTH` |
| W95 | volumetric fog works under OpenXR multiview in 4.7.2 and its cost per view |
| W96 | the per-vertex relative height for cover blades and leaf cards. **r11: answered**: cover `hfrac` (VERTEX.y / `cover_height`); models VERTEX.y / `sway_height`, the asset's LOD 0 top (7.2) |
| W99 (r11) | cover and near-model instance bases are a rotation times a uniform scale (mirrored allowed), so `transpose(B) * d / dot(B[0], B[0])` is B⁻¹d; and LOD 0 and 1 of an asset share their leaf and bark materials (or take equal sway uniforms) |
| W100 (r11) | in 4.7.2 the directional shadow splits are drawn with an orthographic projection and the eye views never are, so `PROJECTION_MATRIX[3][3] > 0.5` selects the shadow pass in `vertex()` |
| W101 (r11) | 4.7.2 redraws the directional splits every frame (no caster cache), so swaying casters change no update count; and whether the V3D-02 kind-3 reed clump is drawn by a placeholder in the default look (if so, it stays still in this part, reported) |
| W97 | which uniforms of V3D-12's water shader carry the sky and sun |
| W98 | the left Touch controller's X and trigger arrive as `ax_button` and `trigger` in Godot's default action map under SteamVR |

## 16. Questions for Paul: decided 2026-12-12

| Id | Question | Decision |
| --- | --- | --- |
| Q-V3D-14-1 | The sun's path: a fixed northern day (latitude 52°, a spring day, sunrise 05:37, noon sun 42.5°), no seasons. Enough for now? | As recommended: Yes; seasons and a calendar come with the game's clock |
| Q-V3D-14-2 | Start at `afternoon` (today's light), or at another preset? | As recommended: `afternoon`, so every earlier picture still compares |
| Q-V3D-14-3 | Sway only within 30 m of you (its own radius, much smaller than the near tier's 1.5 km), fading over the last 9 m; `--wind-radius` to tune | As recommended: Yes, 30 m |
| Q-V3D-14-4 | If prefilling cannot stop the stutter after a tour jump, may the view fade to black for 0.25 s around the jump? | **No fade.** A transient stutter of a couple of frames on a jump is fine; teleports are rare outside testing (4.4 lever 3) |
| Q-V3D-14-5 | The stage ends with own p99 at the 11.1 ms budget at 2048 if every part uses its cap. Roads, props and buildings come later and need room too. Win back more in part 0 (p99 ≤ 9.0 ms), or accept the caps as ceilings and review at each gate? | As recommended: Review at each gate: a part that uses more than half its cap is shown to Paul with its cost |
| Q-V3D-14-6 | The fairy stand-in: a pale warm haze with a glow toward the sun and a little more colour, read from faerie-held land and settlements; motes and sparkles later, with a real enchantment layer | As recommended: Yes |
| Q-V3D-14-7 | Lightning in storms: at most one soft flash every 45 to 120 s, no thunder; or none in VR | As recommended: On, soft, as specified; `--lightning off` |
| Q-V3D-14-8 | Weather at start: `auto` (from the world's rainfall and temperature where you start) or always clear unless asked | As recommended: `auto` |
| Q-V3D-14-9 | Night: moonlit and walkable (mean picture brightness about a quarter of day), or truly dark until torches exist | As recommended: Moonlit and walkable |
| Q-V3D-14-10 | Controls: left X steps the time of day, left trigger steps the weather (the right trigger kept for casting later) | As recommended: Yes |

## 17. Open items

1. The enchantment or mood layer, a biome mood field, the dead wood's intent and the clock (proposals entries of 2026-12-12, V3D-14).
2. Volumetric fog stays measurable but off unless Paul chooses it at G2.
3. A running clock, moving clouds and changing weather are later work; the wind clock (R4) is the seam they will use. Part 4 scales part 3 through `wind_base_pm` (7.1) and `mist_weather_pm` (7.5) only.
4. **Q-V3D-14-11 (r11, open): mist over still water where nothing else draws the fog pass.** By a lake at dawn, dusk or twilight with no mood haze, only the mist turns on the full-view pass, which part 2 measured at about 0.2 to 0.3 ms; mist and sway there may pass the part's 0.3 ms. Keep water mist there at that cost, or keep mist to bogs, evil land and water that already has a mood's fog? *Recommendation:* build it, measure at `611 253` (7.7); if it is over 0.15 ms after both mist cuts, keep it only at dawn and dusk with that cost shown, and let Paul see it in HA3 before deciding.
5. **Q-V3D-14-12 (r11, open): plant shadows sway by default?** Swaying shadows are true, but in VR they move every tree shadow within 30 m at 0.35 to 1.8 Hz on top of 6.13's grid shimmer. *Recommendation:* on by default, judged in HA3 against `--wind-shadows off`; off if Paul finds the shadows busier.

## Revision notes

- r1 (2026-12-12): first draft for Paul.
- r2 (2026-12-12): Paul's decisions on Q-V3D-14-1 to 10 (all as recommended, except Q4: no fade to black on a tour jump; the bursts are reported, not gated, and kept out of M1); the bank pose restated after V3D-12 r21.
- r3 (2026-12-13), part 0 as measured (viewer engineer): 4.5 with M1 restated from the trace, M2 to M5 before and after as proxy figures, what the bank pose costs, the steep path's parts and the variants tried; lever 3 built (the cap on node making after a jump, U320); levers 1, 2 and 4 not built (no reduction found that keeps the look; the quality settings gain at most 0.1 ms); G0 missed on GPU.
- r4 (2026-12-13), part 1 as built (viewer engineer): 5.9 with the readings (the default sun drawn at 210/39, the default sky Godot's procedural shader text with debanding, disc, moon and stars outside the radiance pass), the night light values (5.3's rows −18 to 0 and `MOON_ENERGY` 0.45 as built), thinner point stars (0.12 % of cells), the horizon blend to the fogged far sea at the non-default presets, the causes of the default picture's sky step and of the dusk streak (the sea's sun highlight), T182, T183 and T194 measured by hand, the cost against the part-0 build (at most +0.2 ms), and W90, W91, W92, W97 and W98.
- r5 (2026-12-13), part 1 follow-ups from Paul's headset review (viewer engineer): 5.10 with the cause of the shadow sparkle (Godot's screen-fixed per-pixel disc rotation) and `--shadow-filter` (hard in stereo), the band read as the true shadow of the ridge behind the viewer, the glints in shadow traced to the trees' dropped shadow cards past LOD 0 (fix +0.16 to +0.26 ms, over its cap, not built), and static fair-weather clouds in the view only with `CLOUD_COVER_FAIR` 0.30; the cost bench not measured (GPU in other use).
- r6 (2026-12-13), part 2 as built and the clouds refined (viewer engineer): 6.10 with the moods built as 6.1 to 6.8 (W' every frame, the environment re-applied on a 4 per mille step), the zero-weight identity, the smoothness measured (at most about 8 per mille per metre), the mood colours scaled by the light level, ground mist at 2.5 m and 0.05 (W94: Godot's height fog is depth-independent), canopy fog colour, W93, the volumetric mode built and off, no `blighted_waste` on seed 42 at 2048; the clouds with five octaves, stretched fine octaves, rim and darker base, the cover re-measured.
- r7 (2026-12-14), part 2 follow-ups from Paul's headset review (viewer engineer): 6.11 with the cause of the shadow crawl far from the origin (Godot's float fit; engine patch or floating origin proposed), the clouds' rim and thickness from the coarse field and the fine octaves in three directions, the low-fog and sky-haze pass replacing Godot's height fog, the stronger corrupt mood and murky water by corruption, the time-step hitch removed (the shadow filter set only on change), T186 changed, T196 and T197 added.
- r8 (2026-12-15), shadow noise far from the origin and near boulders (viewer engineer): 6.13 with the cause measured in a replay of Paul's head motion (Godot's float fit, both axes, on the 1024 world too and in the base build), the vr quality's first split 0.05 and atlas 8192, the light roll (`--shadow-roll`), `auto` soft in stereo again, the rock detail (`--rock-detail`); 5.10's hard filter in stereo and 6.11 item 1 corrected; U330 to U334 and T205.
- r9 (2026-12-16), follow-ups from Paul's headset review at 1024 (viewer engineer): 6.12 as built r9 (the reeds' glow measured to the white tint row of water, id 13, now the land's ground; density falling with the distance from the waterline both ways, soft clumps by the closeness, smaller plants far out; U330 restated, U340), 6.13 boulder base (settle_boulder: the model's underside under the ground for its tilt, the tilt reduced past 0.12 d; U341).
- r9 (2026-12-16), fairy motes and a lighter fairy haze (viewer engineer): 6.14 with the fairy row of 6.4 lightened (fog end 7,000 m, begin 250 m, scatter 0.15, ambient × 1.06, saturation +0.06), world-anchored fireflies and sparkles in one MultiMesh draw placed by cell and id and the fairy weight at each mote's place, the anchoring for part 4's precipitation, the stage clock `unmapped_wind_time` and `--wind-time` of R4, `--fairy-motes`, the low-fog pass at render priority 126; U350 to U355 and T220.
- r10 (2026-12-17), follow-ups from Paul's flat-screen review of r9 (viewer engineer): 6.12 as built r10 (the bare strip and straight belt measured to the coarse rings' edge reeds meeting the bog belt; the rings off with the bog plants on, the dry line to 3.0 m, the keyed stretch, the land's factor on id-13 tiles; U372, U373, T241), 6.15 stone wakes (the white rectangles measured to stones writing q = 1 on ribbon vertices; `stone_wake` in COLOR.b cut by noise in the shader; dusk brightness measured; U370, U371, T240).
- r10 (2026-12-17), follow-ups from Paul's flat-screen review of r9 (viewer engineer): 6.16 with the night rows of 5.3 lowered (ambient −18 0.55, −8 0.80, −3 1.05) and `MOON_ENERGY` 0.30, the frosted pine traced to the moon's GGX highlight on bent-up crown normals (`FOLIAGE_SPECULAR` 0.1, was 0.3), the glowing seed heads and lake tufts traced to c7's two-toned atlas (`COVER_LUMA_CAP` 1.8 for c7), the far hillside strips read as a pale ground with the same share by day, `FIREFLY_PER_CELL` 24, and the haze measured equal in the flat window at both qualities and the stereo proxy at the corrupt place `551 678`; U360 to U362, T230 and T231.
- r11 (2026-12-17), part 3 restated for the engineer (spec writer), with the swirling low mist Paul asked for: 7 rewritten. Corrected against the code at 142c7450: LOD 1 of trees and shrubs begins at 11 to 15 m at vr (lod scale 0.5), inside the 30 m sway zone, so LOD 0 and 1 sway alike and each material's reach stops short of its impostor (`--wind-radius` 0 to 60, was 0 to 200); bark of trees and shrubs sways with its leaves (a variant of `model_shader_code`), so leaves stay on their branches, and trunks are still below a quarter of their height; amplitudes of trees scale with their height; the fade uses the head centre (`unmapped_camera`), not `CAMERA_POSITION_WORLD`, which is the light's in the shadow pass and differs per eye; gusts travel downwind (r1's phase sign sent them upwind); the fade band is the last 9 m (Paul); cover casts no shadows and trees cast from LOD 0 only, so only those shadows sway; the clock is built (6.14). Added: `wind_base_pm` and `mist_weather_pm` for part 4, `--wind-shadows`, `--mist`, Alt+Z and Alt+N (V3D-15's Alt rule), status and bench items, mist marched inside the low-fog pass (techniques compared in 7.5), the cap split 0.15 / 0.15, U312 restated, U400 to U406, T188 to T190 restated, T260 to T266, HA3 restated, W96 answered, W99 to W101, Q-V3D-14-11 and 12.
- r12 (2026-12-17), part 3 as built (viewer engineer): 7.8 (W99 to W101 answered; R_imp at vr from the impostor scale, 90.2 and 48.1 m; noise divisors read as metres per texel; the fairy clearing per cell; the mist's values tuned on pictures, `MIST_TOP_M` 1.5, `MIST_DENSITY` 0.16, texels 4, 1.2 and 7 m, gate 0.64/0.88/0.20, night factor 0.3; T86 restated for one swaying material per asset; MW1 (sway +0.23 ms, mist +0.38 to +0.59 ms after both cuts: over the caps), MW2 and the default wind's visibility measured).
- r13 (2026-12-17), Paul's flat-screen run (viewer engineer): 7.9 (the haze's edge at the horizon, the mist's drift summed on the CPU, the status after a tour jump, sway values).
- r15 (2026-12-18), Paul's headset run (viewer engineer): 7.11 (the mist's march on world-fixed planes; U441).
- r16 (2026-12-18), Paul's second headset run (viewer engineer): 7.12 (the march integrates over world-fixed intervals: no hard lines; U441 restated; edges and cost measured).
- r17 (2026-12-18), part 4 restated for building (viewer engineer, Paul's decisions of 2026-12-18): light clouds between clear and overcast (8.1, 8.2), the new shares, the grey, sky, mist and saturation columns, precipitation as world-anchored keyed drops on the stage clock instead of `GPUParticles3D` (8.4), the canopy factor and height cut-off, the flash on ambient and background energy (8.5), Alt+U (10.2), the trigger's arming (10.3), the weather status items (10.4), the trace's v2 record with state and sample lines for the headset's GPU puzzle (10.5), U460 to U467.
- r19 (2026-12-18), Paul's headset run of the weather build (viewer engineer): the clouds drift with the wind (5.11, Paul's request; the "not in this stage" list amended), auto weather by area at every jump with new shares (8.1: the storm at every stop was the start's one draw kept for the run), the snowstorm kind and the blizzard (8.2, 8.4; Paul: heavier snow in a snowstorm), state lines as changes (10.5); T193; U468.
- r20 (2026-12-19), Paul's headset run at 520 501 (viewer engineer): drops stand on the ground under their place after the drift (8.4 r20; they ended in mid-air down a slope and in the ground up it), on rock tops where the walk's cells are built; snow as flakes with size, shape, turn and flutter (8.4 r20); cloud drift 12 + 36 s / 1000 m/s (5.11; Paul: 50 % faster); U462 extended, U468's speeds.
- r21 (2026-12-19), Paul's second headset run (viewer engineer): drops that never rise or jump, end at their place and reach the drawn ground and rock (8.4 r21; U472), the drop map on a worker.
- r22 (2026-12-19), Paul's third headset run (viewer engineer): the hitches of a first rain, a weather step and a tour jump (8.7 "r22 hitches": the shared, warmed drops' shader, drops laid out on the worker, the low-fog pass made at open, the jump's mist window on a worker, the tour panel's glyphs at the start) and the trace's `drops` line.
- r18 (2026-12-18), part 4 as built (viewer engineer): snow density and flake size tuned on pictures, grey weather on the sky's gradient branch, costs measured through the stereo proxy, trace v2 example lines (8.7).
