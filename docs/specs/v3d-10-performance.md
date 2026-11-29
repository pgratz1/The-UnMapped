# V3D-10 Performance for VR

Status: **r1, 2026-11-29, approved by Paul (2026-11-29); he took the recommendation on all seven questions of section 17. The Steam Link resolution and refresh rate are not yet given, so the assumed 90 Hz and 2064 × 2208 per eye stand.** Tenth stage of the 3D terrain viewer track (`docs/handoff-3d-terrain-viewer.md`), on top of V3D-09 r2 and V3D-08 r4 ("V3D-0n m" refers to their sections). It prepares the viewer for V3D-11, a VR viewer on a Quest 3 streamed through Steam Link from SteamVR (OpenXR) on Paul's Linux laptop. Where a current value is not known, the text says "to be measured in step 1".

**No world change.** The stage reads `world.db` through the `worldgen` public API as before and writes nothing to it or to the source tree at run time. Nothing under `worldgen/`, `tools/worldgen-cli/`, `game/data/` or the schema changes. Every position, yaw, scale, tint, species and variant of every instance is V3D-09's. A quality level may draw a keyed subset of the instances; it never moves one. Owner: viewer engineer.

**Track rules that bind the stage.** C++ only, no GDScript. Changes only under `gdext/` and `game/` (not `game/data/`), and the build files those need. Godot 4.7.2 and Terrain3D 1.1.0 as vendored: no patch to either. Nothing generated in the source tree. No network in the build. CI jobs `gdext-linux` and `gdext-windows` stay green.

**Not in this stage:** OpenXR, the SteamVR runtime, controllers, the launch script and the SteamVR entry (V3D-11); towns, roads, carved rivers; new assets; any change to the 2D viewer.

## 1. Purpose

VR needs 90 frames a second, two eye views, and more pixels than the flat screen. Today the flat viewer holds the display's 60 fps cap (V3D-03 16, Paul's flight), but its uncapped frame time on the real display has never been measured. Every GPU figure so far comes from Xvfb, which copies each frame and shares the GPU with whatever else runs, so the figures move by 1 to 2 ms between runs (V3D-08 8, V3D-09 8.3). This stage does three things:

1. **Measure, repeatably.** An uncapped bench on fixed camera paths, run by Paul on the real display with one command, and a stereo proxy that renders two eye views at a VR resolution on the flat screen, so headroom can be measured without a headset.
2. **Reduce, by measurement,** until the targets of 10 are met at the `vr` level.
3. **Quality levels**, so that VR can trade look for time while the flat default keeps V3D-09's picture.

## 2. Current load (from V3D-08 and V3D-09, Xvfb, RTX 4090 Laptop)

| Item | Value |
| --- | --- |
| triangles, 1024 forest at 2 m | 7.98 M (V3D-09 fern pass) |
| draw calls, 1024 forest / rough / 2048 forest | 3,025 / 2,791 / 3,933 |
| GPU time at 1600 × 900 | 3.6 to 3.9 ms at tune 2; fern pass not comparable (10 to 12 ms on a loaded machine) |
| GPU time at VR pixels | never measured (the Xvfb screen is 1600 × 900; V3D-08's `--resolution` option was never built) |
| frame time, real display, uncapped | never measured |
| CPU time per frame (main thread, render thread) | never measured |
| GPU memory | 1,397 MiB at 1024 after V3D-07; later stages not recorded (`RENDERING_INFO_VIDEO_MEM_USED` reads 0 with the NVIDIA driver) |
| shadows | directional, 4 splits to 1,500 m, opacity 0.70; trees cast from LOD 0, then their class impostor card |
| SSAO | on, half size, radius 3.0, intensity 1.5 (V3D-07 9.1) |
| ground cover | c0 to c11, within 128 m (V3D-09 3.4) |
| near tier | 256 m cells within 2,048 m; model LOD 0 and 1 per 64 m tile; impostors per cell |
| far tier | Terrain3D instancer, 4 mesh ids, up to 2,000,000 instances, impostors to 6,000 m |
| fog, grade | depth fog 400 m to 16 km; colour grade (V3D-08 second round) |
| anti-aliasing | none set in `game/project.godot` (Forward+ defaults) |

## 3. Parts

| Area | Files | Contents |
| --- | --- | --- |
| perf core (plain C++) | `gdext/src/terrain/perf.hpp`, `.cpp` | the paths (5), the pose at frame k, percentiles, the result line (6.3), the quality table and its parser (8), the picture metric (9.2) |
| stereo proxy | `gdext/src/terrain/stereo_proxy.hpp`, `.cpp` | the proxy of 7 |
| scene | `terrain_preview_perf.cpp` (the `--perf` run), `terrain_preview.cpp` (options, applying a quality level), the files of the reductions chosen in step 3 | 6, 8, 11 |
| script | `gdext/tools/perf_bench.sh` | Paul's one command (6.4); writes only under the build root |
| tests | `gdext/tests/perf_test.cpp`; `terrain_check_perf.cpp` | U124 to U133, T99 to T105 (13) |

## 4. Work plan

The stage runs in steps. Each step ends with a result the next one reads.

| Step | Work | Who | Ends with |
| --- | --- | --- | --- |
| 1 | Build the bench (6), the proxy (7) and the quality switches (8) with every level equal to V3D-09 | engineer | baseline lines under Xvfb (indicative) and **Paul's baseline on the real display** |
| 2 | Ablation: the same paths with one item at a time turned off or reduced (11.1, column "switch") | engineer under Xvfb, then Paul once on the real display | a table of cost per item, in ms of GPU and CPU time at the proxy resolution |
| 3 | Reductions, in order of gain per visual cost (11.2) | engineer | each reduction measured on the paths; the `vr` level filled in |
| 4 | Picture check of the `flat` level (9) and Paul's bench of the `vr` level | engineer, Paul | 10's targets met, or the miss reported |

**Round cap.** Step 3 has at most **4 rounds** of Paul's real-display bench (one run of the script each). If the `vr` targets are still missed after round 4, the engineer reports the miss with the ablation table and stops; Paul decides (fall back to 72 Hz, Q-V3D-10-3, or accept more loss, Q-V3D-10-4).

## 5. Camera paths (normative)

A path is a pose as a function of the frame index k, at a nominal step of 1/90 s, **not** of wall time. Every run draws the same poses in the same order, whatever the frame rate. Positions are given in cells of a 1024 map; on a map of N cells multiply by N / 1024. Heights are above `ground_top` at the camera's point. Eye height is 1.7 m.

| Id | Path | Start | Motion | Frames |
| --- | --- | --- | --- | --- |
| P-walk | forest walk | `--at-forest` start (V3D-03), eye height | 2.0 m/s along the forest path's heading; yaw = heading + 60° sin(2π t / 8 s); pitch -5° + 10° sin(2π t / 5 s) (head turns) | 3,600 (40 s) |
| P-rough | rough ground | cell (664, 440), heading 300 (V3D-09 8.3's rough view), eye height | as P-walk | 3,600 |
| P-mountain | mountain | foothill (568, 392), 20 m up, looking at the range (heading toward `--at-peak`'s peak cell) | stands; yaw sweeps ±90° over 20 s, pitch +5° to +25° | 1,800 |
| P-far | far view | (512, 700), 2,500 m altitude, pitch -35 | one full yaw turn in 30 s | 2,700 |
| P-fly | fly-across | south edge of the forest column x* (V3D-03), 60 m above ground, never below sea + 60 m | north at 200 m/s for 60 s, then 800 m/s to the north edge or 30 s, pitch -8 | to be fixed in step 1 (about 8,100 at 1024) |

Before frame 0 each path waits for the near tier and the cover to settle at the start (at most 30 s, as `--screenshot`), then draws 120 warm-up frames at the start pose. P-fly is the streaming test: it does not wait during the flight.

The worlds are seed 42 at 1024 and seed 42 at 2048, default history. Positions that fall in the sea or on rock at 2048 are moved to the nearest land cell (ties: smaller row, then smaller column); the result line names the cell used.

## 6. The bench (`--perf`)

### 6.1 Option

`--perf <paths>` where `<paths>` is `all` or a comma list of `walk`, `rough`, `mountain`, `far`, `fly`. It runs the paths in that order, prints one line per path and a summary line, then quits. It sets vsync off (`VSYNC_DISABLED`) and `Engine.max_fps` 0 for the run and restores neither (the process quits). It combines with `--quality`, `--stereo-proxy` and every option that changes what is drawn; it refuses `--screenshot`, `--gpu-view`, `--bench`, `--check` and the start options (`--at`, `--at-forest`, `--at-peak`, `--at-marker`, `--at-wood`, `--at-corruption`, `--alt`, `--above`, `--heading`, `--pitch`), since the paths fix the camera. The existing `--bench` and `--gpu-view` lines are unchanged.

### 6.2 What is measured, per frame

| Figure | Source |
| --- | --- |
| frame time | `Time::get_ticks_usec()` between successive `frame_post_draw` signals, in µs |
| GPU time | `viewport_get_measured_render_time_gpu` of every viewport drawn (the root, or the proxy's), summed |
| CPU time, render | `viewport_get_measured_render_time_cpu` plus `get_frame_setup_time_cpu` |
| CPU time, main thread | `Performance::TIME_PROCESS` (holds the near tier's attach and the cover's) |
| draw calls, triangles, objects | `RENDERING_INFO_TOTAL_DRAW_CALLS_IN_FRAME`, `_PRIMITIVES_`, `_OBJECTS_` |
| memory | `Performance::MEMORY_STATIC` at the end of the path; GPU memory by the script (6.4), since the engine reads 0 with the NVIDIA driver |
| streaming | near and cover cells filled, late cells (V3D-03 12), largest attach time in one frame |

Whether Godot 4.7.2 reports GPU and render CPU time with vsync off on the real display is W61.

### 6.3 Result line (normative)

Percentiles are nearest rank on the sorted integer µs values: p(q) = value at index ceil(q × n / 100) - 1, n the frame count. Printed in ms with one decimal, truncated.

```
UNMAPPED-PERF v1: <path> map <N> quality <level> view <w>x<h>[ stereo <ew>x<eh>] display <real|virtual> gpu "<adapter>" driver "<version>" refresh <hz>: frames <n>; frame median <a>, p95 <b>, p99 <c>, max <d> ms, over 11.1 <e>, over 13.9 <f>, over 22.2 <g>; gpu median <h>, p95 <i> ms; render cpu median <j>, p95 <k> ms; main median <l>, p95 <m> ms; calls max <o>, triangles max <t>, objects max <u>; memory static <MB> MB; cells late <L>, attach max <us> us
UNMAPPED-PERF v1: summary <quality> <view>: walk p95 <b1>, rough p95 <b2>, mountain p95 <b3>, far p95 <b4>, fly max <d5>, over 22.2 <g5>; verdict <met|missed: ids>
```

The verdict names the targets of 10 that the run misses. `display` is `virtual` when the script ran under Xvfb (its `--virtual` flag), else `real`. Adapter, driver and refresh rate come from `RenderingServer::get_video_adapter_name`, `get_video_adapter_api_version` and `DisplayServer::screen_get_refresh_rate`.

### 6.4 Paul's one command

```
gdext/tools/perf_bench.sh [--preset linux-gcc-release] [--quality flat|vr|all] [--virtual]
```

It builds nothing. It checks that the preset's build tree has the extension and Terrain3D, generates `seed42-1024.db` and `seed42-2048.db` under `~/.cache/the-unmapped/out/perf/` if missing, reads `nvidia-smi --query-gpu=name,memory.used` before and after each run when `nvidia-smi` exists, and runs the preview with `--perf all` for each requested level, flat and stereo, at both sizes (`--quality all`: flat at 1600 × 900, then `vr` with the stereo proxy). It writes the full log to `~/.cache/the-unmapped/out/perf/<date>-<time>.log` and prints only the `UNMAPPED-PERF` lines with the GPU memory figures, so Paul pastes those lines. `--virtual` wraps each run in `xvfb-run` as in `gdext/README.md`; agents use only that form. Run time: to be measured in step 1 (aim: under 10 minutes for `--quality all`).

Before the run the script prints a reminder: plug the laptop in, close other GPU programs, set the power profile to performance. It does not change any system setting.

## 7. Stereo proxy (`--stereo-proxy`)

### 7.1 Option

`--stereo-proxy [<ew>x<eh>]`: draw two eye views of `<ew>` × `<eh>` pixels each, default **2064 × 2208** (the Quest 3 panel per eye; Q-V3D-10-2 may change it), refresh target 90 Hz. The window shows both views side by side, scaled down to fit; the views themselves are drawn at full size off screen. Width and height: 512 to 4096 each, else `--stereo-proxy <v>: <w>x<h>, each 512 to 4096`.

### 7.2 Eyes

- Head pose: the camera pose of the path (or of the fly camera when no `--perf`).
- Eyes: ± 31.5 mm along the head's right axis (IPD 63 mm), parallel view directions.
- Projection per eye: horizontal 104°, vertical 98°, asymmetric with 8° more on the outer side (interim reading of the Quest 3's field of view; V3D-11 takes the real one from the runtime, W64).
- Near plane and far plane: the preview's camera values.
- The global shader parameter `unmapped_camera` (the LOD dither distance, V3D-08 second round) is the **head centre**, not either eye, so both eyes pick the same LOD per instance. The near tier, the cover and every distance rule also use the head centre.

### 7.3 Two routes

| Route | How | Faithful to VR | Cost |
| --- | --- | --- | --- |
| A (preferred) | an `XRInterfaceExtension` in C++ (godot-cpp) that reports two views with the poses and projections of 7.2 and a render target of `<ew>` × `<eh>`; a `SubViewport` with `use_xr` draws in Godot's multiview path, as an HMD would | yes: one cull and one shadow pass for both eyes, multiview draws, the same post effects as with OpenXR | some engine work; no OpenXR |
| B (fallback) | two `SubViewport`s, each with its own `Camera3D` at one eye | no: shadows, culling and every draw call are done twice, so it overstates CPU and shadow cost | small |

Step 1 builds route A. If W62 fails (an extension interface cannot drive multiview in Forward+ on 4.7.2), the engineer builds route B, and the result line says `stereo-b`; the targets of 10 then hold for route B's GPU time minus its second shadow pass, measured separately with `--stereo-proxy` and shadows off in one eye.

## 8. Quality levels (`--quality`)

### 8.1 Option and levels

`--quality flat|vr` (default `flat`). `--look-v3d09 all` draws V3D-09's code paths and settings exactly: no merged node, no culling, no setting changed by this stage. Refusals: `--quality <v>: flat or vr`; `--look-v3d09 <v>: all`; `--look-v3d09 all cannot be combined with --quality vr`.

| Level | Meaning |
| --- | --- |
| `flat` | V3D-09's picture, within the tolerance of 9. Carries only reductions that pass 9 (merges, culling, cheaper shaders with the same result) |
| `vr` | the reductions of 11.2 that Paul accepts for VR (Q-V3D-10-4); its table is filled in step 3 |
| `--look-v3d09 all` | V3D-09 as built, the reference of 9 |

Whether a third level (`flat-high`, above V3D-09: longer shadows, farther cover, MSAA) is wanted is Q-V3D-10-6; it is not built in r1.

### 8.2 Settings table (normative names; `vr` values are interim, to be set in step 3)

Each item is also an option of its own, so the ablation of step 2 can change one at a time. An explicit option wins over the level.

| Item | Option | `flat` | `vr` (interim) |
| --- | --- | --- | --- |
| shadow distance | `--shadow-distance <m>` (200 to 3,000) | 1,500 | 400 |
| shadow splits | `--shadow-splits 1\|2\|4` | 4 | 2 |
| what casts | `--veg-shadows on\|cards\|off` (V3D-08's option, gains `cards`) | on (LOD 0, then cards) | cards beyond LOD 0 dropped (to be measured) |
| SSAO | `--ssao on\|off` | on | off |
| cover radius | `--cover-radius <m>` (exists) | 128 | 64 |
| cover density | `--cover-density <per mille>` (exists) | 1000 | 500 |
| near radius | `--veg-radius <m>` (exists) | 2,048 | 1,536 |
| far budget | `--instance-cap <n>` (exists) | 2,000,000 | 1,000,000 |
| far end of impostors | `--far-end <m>` | 6,000 | 4,000 |
| LOD switch distances | `--lod-scale <per mille>` (100 to 2000, on every model LOD distance) | 1000 | 700 |
| fog | `--fog` (exists) | on | on (it hides the shorter ranges) |
| 3D render scale | `--render-scale <per mille>` (500 to 1000; Godot's `scaling_3d_scale`, bilinear, or FSR 1 if W63 holds) | 1000 | 1000 (VR resolution is decided by the runtime, Q-V3D-10-5) |
| foliage edge | `--alpha-edge scissor\|a2c` | scissor (as built) | to be measured: a2c needs MSAA |

The status gains `quality: <level>[; overrides <items>]`. Key **P** cycles the level (`flat`, `vr`) without reopening where every changed item is a node or environment property; items that need a reopen (far budget, far end) say `quality: vr from the next open` until key G or a reopen. `HUD_KEYS` gains `, P quality`.

## 9. Picture check of the flat level

### 9.1 Views

Seed 42 at 1024 unless named: `forest-2` (`--at-forest --above 2 --pitch -8`), `forest-120`, `calm-2`, `rough-2`, `rough-300`, `foot-20`, `far` (`--at 512 700 --alt 2500 --pitch -35`), `corruption` (`--at-corruption --pitch -20`), and `forest-2` at 2048. Each with `--hud off --fog on`, 1600 × 900, screenshot taken as `--screenshot` (settled, then 2 s).

### 9.2 Metric (normative)

For each view, compare `--quality flat` with `--look-v3d09 all`, pixel by pixel, on 8-bit sRGB RGB:

- mean absolute difference over all channels and pixels ≤ **1.0** (of 255), and
- pixels with any channel differing by more than 16: ≤ **0.5 %** of the image.

The metric is plain C++ (`perf.cpp`, `picture_diff`), so the test and the engineer compute the same thing. A view that fails it makes the reduction that caused it a `vr`-only item unless Paul accepts it for `flat`. Screenshots under Xvfb are valid for this check (pixels, not times).

## 10. Acceptance targets

| Id | Target | Measured by |
| --- | --- | --- |
| V1 | `vr` level, stereo proxy at the eye size of Q-V3D-10-2 (default 2064 × 2208), P-walk on Paul's laptop on the real display: frame time p95 ≤ **9.0 ms** (80 % of 11.1, leaving room for Steam Link's encoder and the compositor) and p99 ≤ **11.1 ms** | Paul's script, 1024 and 2048 |
| V2 | the same for P-rough, P-mountain and P-far: p95 ≤ 9.0 ms, p99 ≤ 11.1 ms | Paul's script |
| V3 | `vr`, stereo proxy, P-fly: no frame over **22.2 ms** (two VR frames, so at most one reprojected) after frame 0, and at most **0.5 %** of frames over 11.1 ms | Paul's script |
| V4 | `vr`, stereo proxy, P-walk: GPU p95 ≤ 8.0 ms and main thread p95 ≤ 6.0 ms, so neither side alone is at the limit | Paul's script |
| V5 | if Paul chooses 72 Hz (Q-V3D-10-3): V1 to V3 with 11.1 for 9.0, 13.9 for 11.1 and 27.8 for 22.2 | Paul's script |
| V6 | `flat` level at 1600 × 900, every path: frame p99 ≤ 16.7 ms on the real display (no worse than V3D-09's baseline from step 1 where that is already over) | Paul's script |
| V7 | `flat` passes 9.2 at every view of 9.1 | T104 run by hand under Xvfb, and the engineer's screenshots |
| V8 | `--look-v3d09 all` sets every value of 8.2's `flat` column and builds the node set of V3D-09 (names and counts) | T100 |
| V9 | placement unchanged: the far tier's stored instances and the near and cover buffers at the check's camera points equal V3D-09's at `flat`; at `vr`, every drawn cover and near instance is one of `flat`'s | T99, T101 |
| V10 | `gdext-terrain-check` on `linux-gcc-debug`, run alone, under **250 s**; `gdext-headless-check` unchanged | CI and by hand |
| V11 | `gdext-linux` and `gdext-windows` green; `git status` clean after the check and after `perf_bench.sh --virtual` | CI |
| V12 | load time at `vr` no longer than at `flat`; memory static at `vr` ≤ `flat`'s | bench lines |

## 11. Reductions

### 11.1 Candidates and their switch for the ablation

Costs are "to be measured in step 1" unless stated. "Visible" says whether the reduction can pass 9 at `flat`.

| Id | Candidate | Switch for step 2 | Visible | Notes |
| --- | --- | --- | --- | --- |
| R1 | shadow distance and split count | `--shadow-distance`, `--shadow-splits` | yes | V3D-07 9.3 estimated 1 to 2 ms in VR. In route A one shadow pass serves both eyes |
| R2 | what casts: drop the impostor shadow cards past LOD 0, or past a distance | `--veg-shadows` | yes | V3D-09 8.1: cards replaced 25 M triangles of LOD 1 shadows |
| R3 | SSAO off, or quarter size | `--ssao` | yes (small: V3D-07 measured 0.5 % darkening at the foothill) | V3D-07 9.3 estimated 2 to 4 ms in VR |
| R4 | fewer draw calls: near LOD 1 per 256 m cell instead of per 64 m tile (LOD 1 starts at 30 to 40 m, so tiles only matter for LOD 0) | none (build both, compare) | no, if each instance keeps its LOD rule (the switch is per instance in the shader) | the largest call count is near tiles: (slot, variant) × LOD × tile |
| R5 | fewer draw calls in the far tier: Terrain3D makes one multimesh per mesh id per instancer cell; with Terrain3D unpatched, the only levers are fewer ids (4 now) or moving the far impostors to our own multimeshes per 1 km cell | build both, compare | no | Terrain3D's cell size is fixed in 1.1.0 (to check, W65) |
| R6 | cover: one node per kind per cell already (D4); fewer cover cells by larger cover cells | `--cover-radius`, `--cover-density` | density and radius yes; cell size no | cover is about 40,000 to 70,000 instances at the bench views |
| R7 | tighter LOD distances and cheaper LOD 1 meshes (LOLIPOP LOD 1 up to 6,000 triangles) | `--lod-scale` | yes | a cheaper LOD 1 is a prep change (new meshes), out of scope; `--lod-scale` only |
| R8 | alpha-tested foliage overdraw: alpha-to-coverage with MSAA 2x or 4x at `vr`, or a stricter scissor threshold; Forward+ already draws a depth prepass for opaque and scissor materials | `--alpha-edge` | a2c changes edges | measure overdraw as V3D-08 8.1 (`VIEWPORT_DEBUG_DRAW_OVERDRAW`) |
| R9 | occlusion or horizon culling behind mountains: Godot's occlusion culling with an occluder built from the coarse height field (a `ArrayOccluder3D` per region, from 64 m cells, kept below the ground) | `--occlusion on\|off` | no, if the occluder stays under the ground | only helps at P-mountain and low views; occluder build time counts in load |
| R10 | far tier budget and far end | `--instance-cap`, `--far-end` | yes, beyond fog | 2,000,000 instances at 2048 |
| R11 | terrain shader cost: the colour-map multiply, macro and projection lookups | `--look-v3d06 macro,projection` (exists) | yes | Terrain3D's material is vendored; only its documented switches and our colour map |
| R12 | streaming spikes: attach budget per frame (4 cells or 16,384 instances), cover attach, Terrain3D `update_mmis` | `--attach-budget <instances>` | no | V3D-03 had attach max 0.6 ms; cover and models came later, to be measured in step 1 |
| R13 | render scale (`scaling_3d_scale`) with bilinear or FSR 1 | `--render-scale` | yes | in V3D-11 the runtime sets the resolution; this is a fallback only (Q-V3D-10-5) |
| R14 | fewer material variants per tile (V3D-09 D1: one bark and one leaf material per pack already) | none | no | likely nothing left; checked in step 2 by counting materials per frame |

### 11.2 Order (normative rule, interim order)

In step 3 the engineer applies reductions in order of measured gain (ms of GPU or CPU time at P-walk with the stereo proxy, whichever is the limit) per visual cost: invisible ones first (R4, R5, R9, R12, R14), then visible ones at `vr` only (R3, R1, R2, R6, R10, R7, R8, R13, R11). He stops as soon as V1 to V4 hold. Interim order before measurement: R4, R12, R3, R1, R2, R6, R9, R5, R10, R7, R8. Each reduction is one commit with its before and after lines.

## 12. What V3D-11 will need from this stage

- **The `vr` quality level**, selectable by `--quality vr`, with every value of 8.2 fixed and its pictures shown to Paul.
- **The stereo proxy figures** at the `vr` level on Paul's laptop: the summary lines for 1024 and 2048, and the ablation table of step 2, so V3D-11 knows how much headroom is left for the runtime, the compositor and Steam Link's encoder.
- **The bench**: `--perf` and `perf_bench.sh`, which V3D-11 extends with a headset mode (the same paths with the runtime's frame timing).
- **Route A's interface** (7.3): if it works, V3D-11 replaces the proxy interface with OpenXR's and keeps the rest of the scene. If only route B works, V3D-11 learns the multiview cost first.
- **The head-centre rule** (7.2): LOD, near tier and cover distances from the head centre, not an eye.

## 13. Tests

### 13.1 Unit tests (`gdext-terrain-tests`, no Godot)

| Id | Test |
| --- | --- |
| U124 | paths: the pose at frames 0, 1, 900 and the last of each path against the test's own formulas of 5, at 1024 and 2048 (scaled cells) |
| U125 | P-fly's frame count and its end at the north edge; the sea and rock moves of 5 on a hand-made map |
| U126 | percentiles: nearest rank of 6.3 on hand lists (n = 1, 2, 100, 3,600; ties; unsorted input) |
| U127 | the result line: every field of 6.3 in order, truncation to one decimal, the verdict for each target |
| U128 | quality table: `flat` and `vr` columns of 8.2, an override wins over the level, `--look-v3d09 all` gives V3D-09's values |
| U129 | option parsing and refusals of 6.1, 7.1 and 8.1 |
| U130 | stereo eyes: positions, projections and the head centre of 7.2 |
| U131 | `picture_diff` of 9.2 on hand images (equal; one pixel off by 17; a uniform shift of 1) |
| U132 | `vr` thinning: every cover and near instance kept at `vr` is one of `flat`'s, keyed, and the same on two runs |
| U133 | each invisible reduction that changes node layout (R4, R5 if built): the merged buffers hold exactly the instances of the separate ones, in a defined order |

### 13.2 Terrain check (no new run; V10)

The check has no headroom: 225 s after V3D-09's tune 2, the fern pass not recorded. New checks ride in existing runs; if the fern pass's time plus this stage's passes 250 s, the engineer trims first (as V3D-09 10.2).

| Id | Run | Check |
| --- | --- | --- |
| T99 | a | `--quality flat` (the default): the far tier's stored instances and the near and cover buffers at P0 equal those of the same run's earlier record (V3D-09's T86 to T89 pass unchanged) |
| T100 | b (`--look-v3d09 all`, folded into V3D-08's run b) | every value of 8.2's `flat` column on the `Sun`, `Environment` and nodes; the node names and counts of V3D-09 |
| T101 | a, key P | `vr`: every value of 8.2's `vr` column applied; near and cover instances a subset of `flat`'s; status `quality: vr` |
| T102 | a | the stereo proxy headless: route A's interface present, two views, render target size, eye offsets and `unmapped_camera` at the head centre; or route B's two `SubViewport`s of the right size |
| T103 | a | `--perf walk` headless for 30 frames: the line of 6.3 is printed with every field (times not checked) |
| T104 | by hand | 9.2 at every view of 9.1 (needs a display; Xvfb is enough) |
| T105 | refusals | the refusals of 6.1, 7.1 and 8.1 (one process, as V3D-09's T96) |

No golden hash: nothing here reaches a world file, and frame times are not repeatable.

## 14. Determinism

Paths are poses by frame index (5), so every run draws the same frames. Percentiles are integer nearest rank. The `vr` level's thinning uses V3D-02's keyed `thin` and `cover_keep` on `mix64`, never a frame-dependent choice, so the subset is the same on every run. Placement, species, variants and corruption are untouched. Frame times, GPU times and memory figures are measurements and vary by machine and load; they are reported, never compared byte for byte. Nothing reaches a world file.

## 15. Risks

| Risk | Plan |
| --- | --- |
| Godot's GPU timer reads wrong or 0 with vsync off on the real display | W61; frame time is the target figure in any case |
| an extension XR interface cannot drive multiview in Forward+ | W62; route B |
| the laptop runs Godot on its integrated GPU on the real display | the line prints the adapter; Q-V3D-10-1 |
| thermal throttling on a laptop makes runs differ | the script prints the reminder of 6.4; Paul runs twice and pastes both |
| draw calls are bound by Terrain3D's per-cell multimeshes, which cannot be changed without a patch | R5's own far multimeshes; else accept the far tier's calls |
| SSAO and other screen effects behave differently in multiview | W62 checks each effect in route A |
| the debug check passes 250 s | no new run; trims as V3D-09 |
| Steam Link's encoder costs GPU time not seen in the proxy | the 9.0 ms bound leaves 2.1 ms; V3D-11 measures the real figure |

## 16. To verify

| Id | Assumed |
| --- | --- |
| W61 | `viewport_get_measured_render_time_gpu` and `_cpu` give plausible values on the real display with vsync off (Wayland or X11, NVIDIA) |
| W62 | a C++ `XRInterfaceExtension` reporting two views makes a `SubViewport` with `use_xr` render in multiview in Forward+ on 4.7.2, with shadows, SSAO, fog and the grade working |
| W63 | `scaling_3d_mode` FSR 1 works with that viewport |
| W64 | Quest 3 per-eye field of view through Steam Link is about 104° × 98° (V3D-11 reads it from the runtime) |
| W65 | Terrain3D 1.1.0's instancer cell size is fixed and not set from the outside |

## 17. Questions for Paul

| Id | Question | Recommendation |
| --- | --- | --- |
| Q-V3D-10-1 | Your laptop's GPU. Earlier stages measured on an "RTX 4090 Laptop GPU" under Xvfb; is that the machine for VR? Does it also have an integrated GPU, and should the viewer be forced onto the NVIDIA one (for example with `--gpu-index` or PRIME offload in the script)? | Yes, force the discrete GPU in the script, and print the adapter in every line so a wrong one shows at once |
| Q-V3D-10-2 | The render resolution and refresh rate you use in Steam Link for the Quest 3 (72, 90 or 120 Hz; SteamVR's resolution percentage or the per-eye pixels it shows) | 90 Hz; proxy at 2064 × 2208 per eye until you tell us SteamVR's figure |
| Q-V3D-10-3 | Is 72 Hz acceptable as a fallback target if 90 Hz is not reached within the round cap? | Yes as a fallback (V5), with 90 Hz the goal |
| Q-V3D-10-4 | How much visual loss you accept at the `vr` level: shadows to 400 m in 2 splits (from 1,500 m in 4), ground cover to 64 m at half density (from 128 m), no SSAO, far trees to 4 km | Accept those as the starting point; the fog hides most of it; you judge the `vr` pictures at the end of step 3 |
| Q-V3D-10-5 | Is foveated or reduced-resolution rendering through the runtime acceptable (Steam Link's own foveated encoding, SteamVR's resolution below 100 %, Godot's variable rate shading in V3D-11)? | Yes, but as V3D-11's lever; this stage meets the target at full proxy resolution first, so the runtime's savings are headroom |
| Q-V3D-10-6 | Do you want a third level, `flat-high`, above V3D-09 (longer shadows, farther cover, MSAA) for screenshots? | No, not in this stage; `flat` stays V3D-09's picture |
| Q-V3D-10-7 | Does the round cap of 4 real-display bench runs suit you, each run about 10 minutes of your time? | Yes |

## Revision notes

- r1 (2026-11-29): first draft for Paul. Approved the same day, with every recommendation of section 17.
