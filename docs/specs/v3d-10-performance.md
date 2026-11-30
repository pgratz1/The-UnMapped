# V3D-10 Performance for VR

Status: **r2, as built, 2026-11-30.** r1 (2026-11-29) was approved by Paul the same day with the recommendation on all seven questions of section 17. r2 records what was built in part 1 and reduction rounds 1 and 2 (`gdext/README.md`, "Performance for VR", "Reduction round 1", "Reduction round 2"; `docs/design/proposals.md`, the three V3D-10 entries) and the final real-display results (10.1). Every target of 10 is met at `vr` on the real display; the open items are in 18. The Steam Link resolution and refresh rate are still not given, so the assumed 90 Hz and 2064 × 2208 per eye stand. Tenth stage of the 3D terrain viewer track (`docs/handoff-3d-terrain-viewer.md`), on top of V3D-09 r2 and V3D-08 r4 ("V3D-0n m" refers to their sections). It prepares the viewer for V3D-11, a VR viewer on a Quest 3 streamed through Steam Link from SteamVR (OpenXR) on Paul's Linux laptop.

**No world change.** The stage reads `world.db` through the `worldgen` public API as before and writes nothing to it or to the source tree at run time. Nothing under `worldgen/`, `tools/worldgen-cli/`, `game/data/` or the schema changes. Every position, yaw, scale, tint, species and variant of every instance is V3D-09's. A quality level may draw a keyed subset of the instances; it never moves one. The one change in what is drawn at every level is the reed rule of 11.3 (cover c10), which Paul asked for. Owner: viewer engineer.

**Track rules that bind the stage.** C++ only, no GDScript. Changes only under `gdext/` and `game/` (not `game/data/`), and the build files those need. Godot 4.7.2 and Terrain3D 1.1.0 as vendored: no patch to either. Nothing generated in the source tree. No network in the build. CI jobs `gdext-linux` and `gdext-windows` stay green.

**Not in this stage:** OpenXR, the SteamVR runtime, controllers, the launch script and the SteamVR entry (V3D-11); towns, roads, carved rivers; new assets; any change to the 2D viewer.

## 1. Purpose

VR needs 90 frames a second, two eye views, and more pixels than the flat screen. Before this stage the flat viewer held the display's 60 fps cap (V3D-03 16, Paul's flight), but its uncapped frame time on the real display had never been measured. Every GPU figure before it came from Xvfb, which copies each frame and shares the GPU with whatever else runs, so the figures move by 1 to 2 ms between runs (V3D-08 8, V3D-09 8.3). This stage does three things:

1. **Measure, repeatably.** An uncapped bench on fixed camera paths, run by Paul on the real display with one command, and a stereo proxy that renders two eye views at a VR resolution on the flat screen, so headroom can be measured without a headset.
2. **Reduce, by measurement,** until the targets of 10 are met at the `vr` level.
3. **Quality levels**, so that VR can trade look for time while the flat default keeps V3D-09's picture.

## 2. Current load (from V3D-08 and V3D-09, Xvfb, RTX 4090 Laptop)

The load before this stage. The measured baseline and the final figures are in 10.1.

| Item | Value |
| --- | --- |
| triangles, 1024 forest at 2 m | 7.98 M (V3D-09 fern pass) |
| draw calls, 1024 forest / rough / 2048 forest | 3,025 / 2,791 / 3,933 |
| GPU time at 1600 × 900 | 3.6 to 3.9 ms at tune 2; fern pass not comparable (10 to 12 ms on a loaded machine) |
| GPU time at VR pixels | never measured before this stage |
| frame time, real display, uncapped | never measured before this stage |
| CPU time per frame (main thread, render thread) | never measured before this stage |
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
| perf core (plain C++, `unmapped_terrain_core`) | `gdext/src/terrain/perf.hpp`, `.cpp` | the paths (5) with `nearest_usable` and `fly_frames`, nearest-rank `percentile`, `perf_line`, `perf_summary_line`, `perf_verdict` (6.3), the quality table `quality_settings` and `resolve_quality` with the parsers and refusals (8), `picture_diff` (9.2) |
| stereo proxy | `stereo_proxy.hpp`, `.cpp` (plain C++: eyes, frusta, projections, blit rectangles); `stereo_proxy_interface.*` (`StereoProxyInterface`, an `XRInterfaceExtension`) | 7 |
| scene | `terrain_preview_perf.cpp` (the `--perf` run, key P, the proxy's setup, `--picture-diff`, the `perf diag` lines), `terrain_preview.cpp` (options, applying a level), `terrain_preview_near.cpp` (node budget, lazy tiles, prewarm, cover lead) | 6, 8, 11 |
| script | `gdext/tools/perf_bench.sh` | Paul's one command (6.4); writes only under the build root |
| project | `game/project.godot`: `xr/shaders/enabled=true` | Godot compiles the multiview shader variants only with it (7.3) |
| tests | `gdext/tests/perf_test.cpp` (U124 to U131), `cover_test.cpp` (U132, U121a); `terrain_check_perf.cpp` (T99 to T103, T105) | 13 |

## 4. Work plan

The stage ran in steps. Each step ended with a result the next one read.

| Step | Work | Who | Ends with |
| --- | --- | --- | --- |
| 1 | Build the bench (6), the proxy (7) and the quality switches (8) with every level equal to V3D-09 | engineer | baseline lines under Xvfb (indicative) and **Paul's baseline on the real display** |
| 2 | Ablation: the same paths with one item at a time turned off or reduced (11.1, column "switch") | engineer under Xvfb, then Paul once on the real display | a table of cost per item, in ms of GPU and CPU time at the proxy resolution |
| 3 | Reductions, in order of gain per visual cost (11.2) | engineer | each reduction measured on the paths; the `vr` level filled in |
| 4 | Picture check of the `flat` level (9) and Paul's bench of the `vr` level | engineer, Paul | 10's targets met, or the miss reported |

**Round cap.** Step 3 has at most **4 rounds** of Paul's real-display bench (one run of the script each). If the `vr` targets are still missed after round 4, the engineer reports the miss with the ablation table and stops; Paul decides (fall back to 72 Hz, Q-V3D-10-3, or accept more loss, Q-V3D-10-4).

**As built.** The ablation of step 2 was replaced by the `perf diag` lines (6.5), which showed that the misses were CPU-side node work and pipeline compiles during streaming, not GPU time; the reductions of 11.3 followed from them. **Three real-display rounds were used of the cap of four.** The third (2026-11-30, 10.1) met every target at `vr`.

## 5. Camera paths (normative)

A path is a pose as a function of the frame index k, at a nominal step of 1/90 s, **not** of wall time. Every run draws the same poses in the same order, whatever the frame rate. Positions are given in cells of a 1024 map; on a map of N cells multiply by N / 1024. Heights are above `ground_top` at the camera's point. Eye height is 1.7 m.

| Id | Path | Start | Motion | Frames |
| --- | --- | --- | --- | --- |
| P-walk | forest walk | `--at-forest` start (V3D-03), eye height | 2.0 m/s along the forest path's heading; yaw = heading + 60° sin(2π t / 8 s); pitch -5° + 10° sin(2π t / 5 s) (head turns) | 3,600 (40 s) |
| P-rough | rough ground | cell (664, 440), heading 300 (V3D-09 8.3's rough view), eye height | as P-walk | 3,600 |
| P-mountain | mountain | foothill (568, 392), 20 m up, looking at the range (heading toward `--at-peak`'s peak cell) | stands; yaw = heading + 90° sin(2π t / 20 s); pitch 15° - 10° cos(2π t / 20 s) (5° to 25°) | 1,800 |
| P-far | far view | (512, 700), 2,500 m altitude, pitch -35 | one full yaw turn in 30 s | 2,700 |
| P-fly | fly-across | south edge (row N - 1) of the forest column x* (V3D-03), at max(ground + 60, 60) m | north at 200 m/s for 5,400 frames, then 800 m/s to the north edge or 2,700 frames, pitch -8 | **5,892 at 1024, 7,735 at 2048** (3,680 at 512) |

Before frame 0 each path waits for the near tier and the cover to settle at the start (at most 30 s, as `--screenshot`), then draws 120 warm-up frames at the start pose. P-fly is the streaming test: it does not wait during the flight.

The worlds are seed 42 at 1024 and seed 42 at 2048, default history. P-rough, P-mountain and P-far move off sea, lake (water depth) and rock (rock 128 or more) to the nearest usable cell (ties: smaller row, then smaller column); the result line names the cell used (6.3).

## 6. The bench (`--perf`)

### 6.1 Option

`--perf <paths>` where `<paths>` is `all` or a comma list of `walk`, `rough`, `mountain`, `far`, `fly`. It runs the paths in that order, prints one line per path and a summary line, then quits. It sets vsync off (`VSYNC_DISABLED`) and `Engine.max_fps` 0 for the run and restores neither (the process quits). It combines with `--quality`, `--stereo-proxy` and every option that changes what is drawn; it refuses `--screenshot`, `--gpu-view`, `--bench`, `--check` and the start options (`--at`, `--at-forest`, `--at-peak`, `--at-marker`, `--at-wood`, `--at-corruption`, `--alt`, `--above`, `--heading`, `--pitch`), since the paths fix the camera. The existing `--bench` and `--gpu-view` lines are unchanged.

Added as built: `--perf-frames <n>` caps each path's frames (for T103); `--perf-display real|virtual` sets what the line prints (the script sets it).

### 6.2 What is measured, per frame

| Figure | Source |
| --- | --- |
| frame time | `Time::get_ticks_usec()` between successive `frame_post_draw` signals, in µs |
| GPU time | `viewport_get_measured_render_time_gpu` of every viewport drawn (the root, or the proxy's), summed |
| CPU time, render | `viewport_get_measured_render_time_cpu` plus `get_frame_setup_time_cpu` |
| CPU time, main thread | **as built:** the time from the scene tree's `process_frame` to the renderer's `frame_pre_draw` of the same frame (every node's process, the near tier's and the cover's attach and node work). r1 named `Performance::TIME_PROCESS`, which is the largest process time of the last second, refreshed once a second, so it cannot give per-frame percentiles |
| draw calls, triangles, objects | `RENDERING_INFO_TOTAL_DRAW_CALLS_IN_FRAME`, `_PRIMITIVES_`, `_OBJECTS_` |
| memory | `Performance::MEMORY_STATIC` at the end of the path; GPU memory by the script (6.4), since the engine reads 0 with the NVIDIA driver |
| streaming | near and cover cells filled, late cells (V3D-03 12), largest attach time in one frame |

W61 held: GPU and render CPU times are plausible on the real display with vsync off (16).

### 6.3 Result line (normative)

Percentiles are nearest rank on the sorted integer µs values: p(q) = value at index ceil(q × n / 100) - 1, n the frame count. Printed in ms with one decimal, truncated.

```
UNMAPPED-PERF v1: <path> map <N> quality <level> view <w>x<h>[ stereo <ew>x<eh>] display <real|virtual> gpu "<adapter>" driver "<version>" refresh <hz>: frames <n>; frame median <a>, p95 <b>, p99 <c>, max <d> ms, over 11.1 <e>, over 13.9 <f>, over 22.2 <g>; gpu median <h>, p95 <i> ms; render cpu median <j>, p95 <k> ms; main median <l>, p95 <m> ms; calls max <o>, triangles max <t>, objects max <u>; memory static <MB> MB; cells late <L>, attach max <us> us; cell (<x>, <y>)[ moved from (<x>, <y>)]
UNMAPPED-PERF v1: summary <quality> <view>: walk p95 <b1>, rough p95 <b2>, mountain p95 <b3>, far p95 <b4>, fly max <d5>, over 22.2 <g5>; verdict <met|missed: ids>
```

As built: the path line ends with the cell used (5). `fly max` and `over 22.2` in the summary, and V3, leave out frame 0. The verdict judges V1 to V4 at `vr` and V6 at `flat` over the paths run; a `flat` stereo run is judged by V6's bound. `display` is `virtual` when the script ran under Xvfb (its `--virtual` flag), else `real`. Adapter, driver and refresh rate come from `RenderingServer::get_video_adapter_name`, `get_video_adapter_api_version` and `DisplayServer::screen_get_refresh_rate`.

### 6.4 Paul's one command

```
gdext/tools/perf_bench.sh [--preset linux-gcc-release] [--quality flat|vr|all] [--virtual] [--build-dir DIR]
```

It builds nothing. It checks that the preset's build tree has the extension and Terrain3D, generates `seed42-1024.db` and `seed42-2048.db` under `~/.cache/the-unmapped/out/perf/` if missing, and runs the preview with `--perf all --hud off --quality <level>` for each requested level, mono (the 1600 × 900 window) and stereo (`--stereo-proxy`), at both sizes. When `nvidia-smi` exists it reads the GPU's name and memory before and after each run and starts the viewer with PRIME render offload and `__VK_LAYER_NV_optimus=NVIDIA_only` (Q-V3D-10-1), so every line names the discrete adapter. It writes the full log to `~/.cache/the-unmapped/out/perf/<date>-<time>.log` and prints only the `UNMAPPED-PERF` lines and one `gpu memory` line per run, so Paul pastes those lines. `--virtual` wraps each run in `xvfb-run` as in `gdext/README.md`; agents use only that form. `GODOT=<editor>` in the environment names another editor.

Run time as built: roughly 25 to 35 minutes for `--quality all` on the real display (about 150,000 frames plus settling), above r1's aim of 10; `--quality vr` alone takes about half. Under Xvfb the eight runs took 4,819 s.

Before the run the script prints a reminder: plug the laptop in, close other GPU programs, set the power profile to performance. It does not change any system setting.

### 6.5 Diagnosis lines (added as built)

After each path's result line the bench prints `TerrainPreview: perf diag` lines: the frames whose main + render cpu exceed 5 ms with the mean of each part, the 12 longest frames with every part (main, render cpu, GPU, nodes made and freed, **`pipelines`**: pipeline compilations in that frame from `RENDERING_INFO_PIPELINE_COMPILATIONS_*`), and the late cells by state. `UNMAPPED_PERF_SPLIT=1` in the environment also prints, during the warm-up, the triangles and draw calls without each part of the scene. These lines are diagnostics, not part of the normative result line.

## 7. Stereo proxy (`--stereo-proxy`)

### 7.1 Option

`--stereo-proxy [<ew>x<eh>]`: draw two eye views of `<ew>` × `<eh>` pixels each, default **2064 × 2208** (the Quest 3 panel per eye; Q-V3D-10-2 may change it), refresh target 90 Hz. The window shows both views side by side, scaled down to fit; the views themselves are drawn at full size off screen. Width and height: 512 to 4096 each, else `--stereo-proxy <v>: <w>x<h>, each 512 to 4096`. `--screenshot` with the proxy saves both eye layers side by side at full size (4,128 × 2,208).

### 7.2 Eyes

- Head pose: the camera pose of the path (or of the fly camera when no `--perf`).
- Eyes: ± 31.5 mm along the head's right axis (IPD 63 mm), parallel view directions.
- Projection per eye: horizontal 104° (56° outer, 48° inner), vertical 98° (49° up and down), in Godot's `set_frustum` layout (interim reading of the Quest 3's field of view; V3D-11 takes the real one from the runtime, W64).
- Near plane and far plane: the preview's camera values.
- The global shader parameter `unmapped_camera` (the LOD dither distance, V3D-08 second round) is the **head centre**, not either eye, so both eyes pick the same LOD per instance. The near tier, the cover and every distance rule also use the head centre.

### 7.3 Two routes

| Route | How | Faithful to VR | Cost |
| --- | --- | --- | --- |
| A (built) | an `XRInterfaceExtension` in C++ (godot-cpp) that reports two views with the poses and projections of 7.2 and a render target of `<ew>` × `<eh>`; the preview's window viewport gets `use_xr` and draws in Godot's multiview path, as an HMD would; `_post_draw_viewport` blits both eye layers into the window with `add_blit` | yes: one cull and one shadow pass for both eyes, multiview draws, the same post effects as with OpenXR | some engine work; no OpenXR |
| B (not built) | two `SubViewport`s, each with its own `Camera3D` at one eye | no: shadows, culling and every draw call are done twice | small |

**Route A works** on Godot 4.7.2 with godot-cpp 10.0.0 (W62): shadows, fog, the grade and both eyes' cover and models draw. It needs `xr/shaders/enabled=true` in `game/project.godot`. SSAO in multiview was not judged (it is off at `vr`). Route B was not needed, and no line says `stereo-b`.

## 8. Quality levels (`--quality`)

### 8.1 Option and levels

`--quality flat|vr` (default `flat`). `--look-v3d09 all` draws V3D-09's code paths and settings exactly: V3D-09's whole node set (no lazy tiles), V3D-09's reed rule, no setting changed by this stage. `--look-v3d09 reeds` restores only V3D-09's reed rule (11.3). Refusals: `--quality <v>: flat or vr`; `--look-v3d09 <v>: all` (as built, also `reeds`); `--look-v3d09 all cannot be combined with --quality vr`.

| Level | Meaning |
| --- | --- |
| `flat` | V3D-09's picture, within the tolerance of 9, but for the reed rule of 11.3. Carries the reductions that pass 9: node budget, lazy tiles (with Paul's leave, 2026-11-29), custom AABB, pipeline prewarm |
| `vr` | `flat`'s reductions plus the visible items of 8.2's `vr` column, which Paul accepted for VR (Q-V3D-10-4) |
| `--look-v3d09 all` | V3D-09 as built, the reference of 9 |

A third level (`flat-high`) is not built (Q-V3D-10-6: no).

### 8.2 Settings table (normative names and values, as built)

Each item is also an option of its own. An explicit option wins over the level.

| Item | Option | `flat` | `vr` |
| --- | --- | --- | --- |
| shadow distance | `--shadow-distance <m>` (200 to 3,000) | 1,500 | 400 |
| shadow splits | `--shadow-splits 1\|2\|4` | 4 | 2 |
| what casts | `--veg-shadows on\|cards\|off` (V3D-08's option, gains `cards`) | on (LOD 0, then the class cards) | `cards`: LOD 0 casts, the cards past LOD 0 are dropped (the option's name reads the other way; kept) |
| SSAO | `--ssao on\|off` | on | off |
| cover radius (drawn) | `--cover-radius <m>` | 128 | 64 |
| cover lead (streamed beyond the drawn radius) | none (`COVER_LEAD_VR`) | 0 | **48 m** |
| cover density | `--cover-density <per mille>` | 1000 | 500 |
| near radius | `--veg-radius <m>` | 2,048 | 1,536 |
| far budget | `--instance-cap <n>` | 2,000,000 | 1,000,000 |
| far end of impostors | `--far-end <m>` (1,000 to 6,000) | 6,000 | 4,000 (snags keep 3,000) |
| LOD switch distances | `--lod-scale <per mille>` (100 to 2,000) | 1000 | **500** (r1: 700) |
| fog | `--fog` | on | on |
| 3D render scale | `--render-scale <per mille>` (500 to 1,000) | 1000 | 1000 |
| foliage edge | `--alpha-edge scissor` | scissor | scissor (`a2c` is refused: not built, not needed) |
| node budget (11.3) | none | on | on |
| lazy LOD 0 and 1 tile nodes (11.3) | none | on | on |
| pipeline prewarm at load (11.3) | none | on | on |
| reed rule (11.3) | `--look-v3d09 reeds` for the old rule | open wet ground only | open wet ground only |

`--lod-scale` divides the distance in the models' LOD dither by the global shader parameter `unmapped_lod_scale` (exactly 1 at `flat`, so the picture is unchanged) and scales the near tier's node ranges and the cover's LOD switch alike; boulders and V3D-08's far ids keep theirs. The `vr` thinning is keyed: the cover at 500 per mille keeps a subset of the 1,000 per mille instances (U132); the near tier's cells are whole cells of the same instances.

The status gains `quality: <level>[; overrides <items>]`. Key **P** cycles the level (`flat`, `vr`) and applies the light, environment, render and LOD scale at once and rebuilds the near tier and the cover (they refill over the next frames); the far budget and far end wait for the next open (`quality: vr from the next open` until key G or a reopen). `HUD_KEYS` gains `, P quality`.

## 9. Picture check of the flat level

### 9.1 Views

Seed 42 at 1024 unless named: `forest-2` (`--at-forest --above 2 --pitch -8`), `forest-120`, `calm-2`, `rough-2`, `rough-300`, `foot-20`, `far` (`--at 512 700 --alt 2500 --pitch -35`), `corruption` (`--at-corruption --pitch -20`), and `forest-2` at 2048. Each with `--hud off --fog on`, 1600 × 900, screenshot taken as `--screenshot` (settled, then 2 s).

### 9.2 Metric (normative)

For each view, compare `--quality flat` with `--look-v3d09 all`, pixel by pixel, on 8-bit sRGB RGB:

- mean absolute difference over all channels and pixels ≤ **1.0** (of 255), and
- pixels with any channel differing by more than 16: ≤ **0.5 %** of the image.

The metric is plain C++ (`perf.cpp`, `picture_diff`), so the test and the engineer compute the same thing; `--picture-diff <a.png> <b.png>` (repeatable) prints it for each pair, no world needed. A view that fails it makes the reduction that caused it a `vr`-only item unless Paul accepts it for `flat`. Screenshots under Xvfb are valid for this check (pixels, not times).

**Reed rule.** Since the reed rule of 11.3 changes `flat` on purpose (Paul, 2026-11-29), the check compares `--quality flat --look-v3d09 reeds` with `--look-v3d09 all`. Plain `--quality flat` differs from V3D-09 at `forest-2` by the reeds alone (mean 5.05, 14.6 % over 16); that difference is intended, not a failure.

## 10. Acceptance targets

| Id | Target | Measured by |
| --- | --- | --- |
| V1 | `vr` level, stereo proxy at the eye size of Q-V3D-10-2 (default 2064 × 2208), P-walk on Paul's laptop on the real display: frame time p95 ≤ **9.0 ms** (80 % of 11.1, leaving room for Steam Link's encoder and the compositor) and p99 ≤ **11.1 ms** | Paul's script, 1024 and 2048 |
| V2 | the same for P-rough, P-mountain and P-far: p95 ≤ 9.0 ms, p99 ≤ 11.1 ms | Paul's script |
| V3 | `vr`, stereo proxy, P-fly: no frame over **22.2 ms** (two VR frames, so at most one reprojected) after frame 0, and at most **0.5 %** of frames over 11.1 ms | Paul's script |
| V4 | `vr`, stereo proxy, P-walk: GPU p95 ≤ 8.0 ms and main thread p95 ≤ 6.0 ms, so neither side alone is at the limit | Paul's script |
| V5 | if Paul chooses 72 Hz (Q-V3D-10-3): V1 to V3 with 11.1 for 9.0, 13.9 for 11.1 and 27.8 for 22.2 | not needed: 90 Hz met |
| V6 | `flat` level at 1600 × 900, every path: frame p99 ≤ 16.7 ms on the real display (no worse than V3D-09's baseline from step 1 where that is already over) | Paul's script |
| V7 | `flat` passes 9.2 at every view of 9.1 | T104 run by hand under Xvfb, and the engineer's screenshots |
| V8 | `--look-v3d09 all` sets every value of 8.2's `flat` column and builds the node set of V3D-09 (names and counts); `flat` draws the same pixels | T100 |
| V9 | placement unchanged: the far tier's stored instances and the near and cover buffers at the check's camera points equal V3D-09's at `flat`; at `vr`, every drawn cover and near instance is one of `flat`'s | T99, T101 |
| V10 | `gdext-terrain-check` on `linux-gcc-debug`, run alone, under **250 s**; `gdext-headless-check` unchanged | CI and by hand |
| V11 | `gdext-linux` and `gdext-windows` green; `git status` clean after the check and after `perf_bench.sh --virtual` | CI |
| V12 | load time at `vr` no longer than at `flat`; memory static at `vr` ≤ `flat`'s | bench lines |

### 10.1 Results as built (real display, 2026-11-30)

RTX 4090 Laptop GPU, Vulkan driver 1.4.329, `linux-gcc-release`, display refresh 60 Hz (vsync off). `vr` figures from the final run (log `20261130-073324.log`, `--quality vr`); `flat` figures from the run before it (`20261130-065109.log`; its 2048 `flat` stereo run hung and printed no line, 18 (b), and its 2048 `vr` runs were not reached).

`vr`, stereo proxy 2064 × 2208, frame time in ms:

| Path | 1024 p95 / p99 / max | 2048 p95 / p99 / max |
| --- | --- | --- |
| P-walk | 7.0 / 7.4 / 8.5 | 6.8 / 7.1 / 8.6 |
| P-rough | 4.9 / 5.7 / 8.0 | 8.4 / 8.7 / 9.0 |
| P-mountain | 4.2 / 4.7 | 4.3 / 4.5 |
| P-far | 4.5 / 5.0 | 4.4 / 4.6 |
| P-fly | max 11.2; 1 of 5,892 frames over 11.1, 0 over 22.2 | max 13.3; 8 of 7,735 over 11.1, 0 over 22.2 |

P-walk GPU p95 6.8 / 6.7 ms and main p95 0.7 / 0.5 ms (1024 / 2048). Late cells 0 on every path. Memory static 748 / 1,977 MB at P-walk (`flat`: 794 / 2,462).

`flat`, mono 1600 × 900, frame p99 in ms (walk, rough, mountain, far, fly; fly max): 1024 6.3, 6.6, 6.3, 6.4, 6.3, max 11.4; 2048 6.1, 7.1, 4.3, 4.2, **9.7, max 13.1**. For information, `flat` stereo at 1024 (no target): walk p95 12.1, rough 9.3, mountain 8.7, far 8.4, fly max 13.6.

| Target | Result |
| --- | --- |
| V1, V2 | met: every p95 ≤ 8.4, every p99 ≤ 8.7 |
| V3 | met in the final run (fly max 11.2 / 13.3; 0.02 % and 0.10 % over 11.1). The earlier run had one 28.2 ms frame at 1024: 18 (a) |
| V4 | met |
| V5 | not needed |
| V6 | met (largest p99 9.7, 2048 P-fly) |
| V7 | met with the reed reading of 9.2 at the five views run (`forest-2`, `rough-2`, `far`, `calm-2`, `forest-2` at 2048: mean 0.000, 0 px over 16); the other four views of 9.1 were not shot, since no reduction changes pixels at `flat` |
| V8, V9 | met (T99, T100, T101) |
| V10 | met: 227 s on `linux-gcc-debug` run alone (88 s release) |
| V11 | met |
| V12 | memory met at both sizes; load time not reported separately |

Virtual-display figures (indicative only) are in `gdext/README.md`.

## 11. Reductions

### 11.1 Candidates and their switch for the ablation

The r1 candidate list, with the outcome as built. "Visible" says whether the reduction can pass 9 at `flat`.

| Id | Candidate | Switch | Visible | Outcome |
| --- | --- | --- | --- | --- |
| R1 | shadow distance and split count | `--shadow-distance`, `--shadow-splits` | yes | at `vr` (8.2); in route A one shadow pass serves both eyes |
| R2 | what casts: drop the impostor shadow cards past LOD 0 | `--veg-shadows` | yes | at `vr` (`cards`) |
| R3 | SSAO off | `--ssao` | yes | at `vr` |
| R4 | near LOD 1 per 256 m cell instead of per 64 m tile | none | no | **not built**: the lazy tiles of 11.3 removed the tile nodes' cost where they are not drawn |
| R5 | own far multimeshes instead of Terrain3D's per-cell ones | none | no | **not built**; W65 not checked |
| R6 | cover radius and density | `--cover-radius`, `--cover-density` | yes | at `vr` (64 m, 500), with the cover lead of 11.3 |
| R7 | tighter LOD distances | `--lod-scale` | yes | at `vr`: 500 |
| R8 | alpha-to-coverage | `--alpha-edge` | a2c changes edges | **not built**; `a2c` refused |
| R9 | occlusion culling | `--occlusion` | no | **not built**; no option |
| R10 | far tier budget and far end | `--instance-cap`, `--far-end` | yes, beyond fog | at `vr` |
| R11 | terrain shader cost | `--look-v3d06 macro,projection` (exists) | yes | not used |
| R12 | streaming spikes: attach budget | `--attach-budget` | no | **replaced** by the node budget of 11.3; no `--attach-budget` option |
| R13 | render scale | `--render-scale` | yes | option built, 1000 at both levels (Q-V3D-10-5: V3D-11's lever) |
| R14 | fewer material variants per tile | none | no | not examined |

### 11.2 Order (normative rule)

In step 3 the engineer applies reductions in order of measured gain per visual cost: invisible ones first, then visible ones at `vr` only. He stops as soon as V1 to V4 hold. Each reduction is one commit with its before and after lines.

As built, the measurements of 6.5 showed that the `vr` stereo misses were in streaming (P-fly), caused by engine-object work and pipeline compiles, so the reductions taken were those of 11.3, which r1 did not list. The visible `vr` items of 8.2 were in place from step 1.

### 11.3 Reductions as built (normative)

Measured on Xvfb before and after in `gdext/README.md` (rounds 1 and 2).

1. **Node budget** (`node_ops_frame`, `terrain_preview_near.cpp`), every level. A cell's near-tier, boulder and cover nodes are queued when the cell attaches and made in attach order, at most **128 a frame**; while a backlog drains, an eighth of it a frame, at most **384** once the tiers have settled after an open. A dropped cell's nodes leave the tree at once and are freed under a budget: once settled at most **64 a frame** (at least 16), and frees stop when the frame's node work has taken **2.5 ms**. `near_settled()` and `cover_settled()` also wait for the queue, so screenshots and checks see whole cells. Reason: a `MultiMesh` node costs about 5 to 7 µs to make, about 20 µs of render CPU when first drawn and 5 to 70 µs to free; a near cell has a few hundred.
2. **Lazy LOD 0 and 1 tile nodes** (`near_tiles_frame`), every level except `--look-v3d09 all`. A filled cell's LOD 0 and 1 tile nodes (vegetation and rocks) are made only while the cell's box is within their largest drawn range plus 192 m and freed beyond that range plus 128 m; farther out the cell keeps only its impostor and LOD 2+ nodes, the only ones drawn there. At `flat` this changes nodes, not pixels (Paul's leave, 2026-11-29).
3. **Custom AABB before buffer**: `MultiMesh::set_custom_aabb` is called before `set_buffer`, which otherwise walks every instance for the AABB.
4. **`vr` LOD scale 500** (from 700): at the 2048 rough spot LOD 1 tile nodes were 4.5 M of 5.7 M triangles; P-rough's triangle maximum fell from 8.26 M to 6.89 M.
5. **Pipeline prewarm at load** (`prewarm_open()`), every level. For the first 3 frames after an open, before anything can settle, every near model LOD, impostor, shadow card, placeholder and cover material is drawn once at a thousandth of its size 12 m in front of the camera, so Godot compiles their pipelines (multiview and shadow variants included) before a flight meets them. A 2048 P-fly under Xvfb went from 42 to 45 compilations to 0. The `perf diag` lines count them (`pipelines`, 6.5).
6. **Cover lead at `vr`**: the `vr` cover streams 48 m beyond its drawn radius (`cover_params(radius, COVER_LEAD_VR)`), so its cells are computed and attached before they come into view at 800 m/s. Late cells at `vr` P-fly fell from 27 and 58 to 0.
7. **Reeds on open wet ground only** (cover c10; Paul, 2026-11-29; not a performance item, made in the same round), every level except `--look-v3d09 all` and `--look-v3d09 reeds`. No reeds on the wood ground types (forest floor 2, carr 3, at the tile or its coarse cell) and none within **5 m** (`REED_CANOPY_M`) of a tree (a candidate of kind 0 or 1 of the near tier's placement); marsh, fen and open lake and river margins keep them. Placement of every other cover kind is unchanged. Test U121a.

## 12. What V3D-11 will need from this stage

- **The `vr` quality level**, selectable by `--quality vr`, with every value of 8.2 fixed. Its look (tree cards from about 50 m at LOD scale 500) waits for Paul's judgement in the headset, 18 (c).
- **The stereo proxy figures** at the `vr` level on Paul's laptop (10.1), so V3D-11 knows the headroom left for the runtime, the compositor and Steam Link's encoder: about 2 ms at P-walk and at least 0.6 ms at P-rough 2048 against the 9.0 ms bound.
- **The bench**: `--perf`, the `perf diag` lines and `perf_bench.sh`, which V3D-11 extends with a headset mode (the same paths with the runtime's frame timing).
- **Route A's interface** (7.3), which works: V3D-11 replaces it with OpenXR's and keeps the rest of the scene.
- **The head-centre rule** (7.2): LOD, near tier and cover distances from the head centre, not an eye.
- **The streaming rules of 11.3**: node budget, lazy tiles and pipeline prewarm at load. The game's streaming should follow them (proposals, V3D-10 rounds 1 and 2).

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
| U132 | `vr` thinning: every cover and near instance kept at `vr` is one of `flat`'s, keyed, and the same on two runs (`cover_test.cpp`) |
| U121a | reeds (11.3 item 7): none on forest floor or carr, none within 5 m of a tree; open wet ground keeps them; `--look-v3d09 reeds` gives V3D-09's rule (`cover_test.cpp`) |
| U133 | **not built**: it tested merged node layouts (R4, R5), and neither merge was built |

### 13.2 Terrain check (no new run; V10)

New checks ride in existing runs. As built: 227 s on `linux-gcc-debug` run alone.

| Id | Run | Check |
| --- | --- | --- |
| T99 | a | `--quality flat` (the default) in force: the far tier's stored instances and the near and cover buffers at P0 equal those of the same run's earlier record (V3D-09's T86 to T89 pass); the lazy tiles at `flat`. T88 skips tile nodes of cells whose tiles are not made yet |
| T100 | b (`--look-v3d09 all`, folded into V3D-08's run b) | every value of 8.2's `flat` column on the `Sun`, `Environment` and nodes; `--look-v3d09 all` builds the V3D-09 node set (`lazy_tiles_on()` false), names and counts; `flat` draws the same pixels (T104) |
| T101 | a, last, key P | `vr`: every value of 8.2's `vr` column on the `Sun`, `Environment`, viewport and global, the near radius, the cover's radius and density; near and cover instances a keyed subset of `flat`'s; status `quality: vr`; key P back |
| T102 | a | the stereo proxy: route A's interface present, two views, render target size, eye offsets, projections and `unmapped_camera` at the head centre |
| T103 | own process | `--perf walk --perf-frames 30` headless on the elevation-only world: the line of 6.3 with every field and the summary (times not checked) |
| T104 | by hand | 9.2 at the views of 9.1 with the reed reading of 9.2 (needs a display; Xvfb is enough) |
| T105 | own process | the refusals of 6.1, 7.1 and 8.1 |

No golden hash: nothing here reaches a world file, and frame times are not repeatable.

## 14. Determinism

Paths are poses by frame index (5), so every run draws the same frames. Percentiles are integer nearest rank. The `vr` level's thinning uses V3D-02's keyed `thin` and `cover_keep` on `mix64`, never a frame-dependent choice, so the subset is the same on every run. The reed rule (11.3 item 7) is a function of the cover tile's ground type and the near tier's keyed tree candidates, not of the frame. The node budget, lazy tiles and prewarm change when nodes exist, not what a settled frame draws: `near_settled()` and `cover_settled()` wait for the queue, so screenshots and checks see whole cells. Placement, species, variants and corruption are untouched. Frame times, GPU times and memory figures are measurements and vary by machine and load; they are reported, never compared byte for byte. Nothing reaches a world file.

## 15. Risks

| Risk | Outcome |
| --- | --- |
| Godot's GPU timer reads wrong or 0 with vsync off on the real display | did not happen (W61) |
| an extension XR interface cannot drive multiview in Forward+ | did not happen: route A works (W62) |
| the laptop runs Godot on its integrated GPU on the real display | the script forces the discrete GPU; every line names it |
| thermal throttling on a laptop makes runs differ | the reminder of 6.4; runs differ by up to about 1 ms at p95 (P-walk 1024 `vr` stereo 6.7 and 7.0) |
| draw calls are bound by Terrain3D's per-cell multimeshes | not the limit; R5 not needed |
| SSAO and other screen effects behave differently in multiview | SSAO not judged (off at `vr`) |
| the debug check passes 250 s | did not happen (227 s) |
| Steam Link's encoder costs GPU time not seen in the proxy | the 9.0 ms bound leaves 2.1 ms; V3D-11 measures the real figure |
| unexplained single long frames, or a hang, on the real display | seen once each: 18 (a) and (b) |

## 16. To verify

| Id | Assumed | Outcome |
| --- | --- | --- |
| W61 | `viewport_get_measured_render_time_gpu` and `_cpu` give plausible values on the real display with vsync off | held (X11, NVIDIA, PRIME offload) |
| W62 | a C++ `XRInterfaceExtension` reporting two views makes a viewport with `use_xr` render in multiview in Forward+ on 4.7.2, with shadows, SSAO, fog and the grade working | held for shadows, fog and the grade, with `xr/shaders/enabled=true`; SSAO not judged |
| W63 | `scaling_3d_mode` FSR 1 works with that viewport | not checked (render scale stays 1000) |
| W64 | Quest 3 per-eye field of view through Steam Link is about 104° × 98° | for V3D-11 |
| W65 | Terrain3D 1.1.0's instancer cell size is fixed | not checked (R5 not built) |

Further findings, recorded in proposals: a screenshot of a multiview viewport is a layered texture (`RenderingServer::texture_2d_layer_get` per eye works; `DisplayServer::screen_get_image` returned nothing under Xvfb); headless, `global_shader_parameter_get` reads nothing, so checks compare the preview's own value.

## 17. Questions for Paul

All seven were answered on 2026-11-29 with the recommendation. Q-V3D-10-2's figures (Steam Link's resolution and refresh) are still not given; 90 Hz and 2064 × 2208 stand. The new question of r2, Q-V3D-10-8, was answered on 2026-11-30.

| Id | Question | Recommendation |
| --- | --- | --- |
| Q-V3D-10-1 | Your laptop's GPU. Earlier stages measured on an "RTX 4090 Laptop GPU" under Xvfb; is that the machine for VR? Does it also have an integrated GPU, and should the viewer be forced onto the NVIDIA one (for example with `--gpu-index` or PRIME offload in the script)? | Yes, force the discrete GPU in the script, and print the adapter in every line so a wrong one shows at once (decided; built) |
| Q-V3D-10-2 | The render resolution and refresh rate you use in Steam Link for the Quest 3 (72, 90 or 120 Hz; SteamVR's resolution percentage or the per-eye pixels it shows) | 90 Hz; proxy at 2064 × 2208 per eye until you tell us SteamVR's figure (figure still to come) |
| Q-V3D-10-3 | Is 72 Hz acceptable as a fallback target if 90 Hz is not reached within the round cap? | Yes as a fallback (V5), with 90 Hz the goal (decided; not needed) |
| Q-V3D-10-4 | How much visual loss you accept at the `vr` level: shadows to 400 m in 2 splits (from 1,500 m in 4), ground cover to 64 m at half density (from 128 m), no SSAO, far trees to 4 km | Accept those as the starting point; the fog hides most of it; you judge the `vr` pictures at the end of step 3 (decided; with LOD scale 500 the judgement is in the headset, 18 (c)) |
| Q-V3D-10-5 | Is foveated or reduced-resolution rendering through the runtime acceptable (Steam Link's own foveated encoding, SteamVR's resolution below 100 %, Godot's variable rate shading in V3D-11)? | Yes, but as V3D-11's lever; this stage meets the target at full proxy resolution first, so the runtime's savings are headroom (decided) |
| Q-V3D-10-6 | Do you want a third level, `flat-high`, above V3D-09 (longer shadows, farther cover, MSAA) for screenshots? | No, not in this stage; `flat` stays V3D-09's picture (decided) |
| Q-V3D-10-7 | Does the round cap of 4 real-display bench runs suit you, each run about 10 minutes of your time? | Yes (decided; 3 used; a run of `--quality all` takes 25 to 35 minutes) |
| Q-V3D-10-8 | **Decided by Paul, 2026-11-30: the recommendation.** A frame over 22.2 ms is excused, and reported separately, when the viewer's own measured time in it (main plus render CPU, and GPU) is under 11.1 ms; the headset run of V3D-11 is the real check. The bench does not yet apply the rule by itself. As asked: One `vr` stereo P-fly frame at 1024 took 28.2 ms in the 06:51 run (V3 bound 22.2), while in that frame main was 0.4 ms, render CPU 1.5 ms and GPU 3.4 ms, with no work of ours; the repeat at 07:33 had none (max 11.2). How should V3 treat such a frame? | The lead recommends: a frame over 22.2 ms is excused, and reported separately, when the viewer's own measured time in it (main + render CPU, and GPU) is under 11.1 ms. The cost is that an unmeasured stall is excused too. The headset run of V3D-11 is the real check |

## 18. Open items

- **(a) The 28.2 ms frame** (Q-V3D-10-8). `vr` stereo 1024 P-fly, run of 2026-11-30 06:51: one frame of 28.2 ms (1 over 22.2, 1 over 13.9, 3 over 11.1 in 5,892) whose measured parts were main 0.4 ms, render CPU 1.5 ms and GPU 3.4 ms: none of the viewer's own work explains it. Not seen in the repeat. Paul decided on 2026-11-30 that such a frame is excused (Q-V3D-10-8); V3 counts as met.
- **(b) The hang.** The `flat` stereo 2048 run of `perf_bench.sh` (2026-11-30 06:51, the sixth run) hung once after its P-walk and printed no result line; cause unknown. 
  **Outcome (lead, 2026-11-30):** cause not found. A review of the path switch found no wait of ours that can block for ever (the settle phase ends by the clock after 30 s; the hung main thread slept in `poll`, which no code of ours calls), and three virtual-display runs of the same option set finished. The likeliest cause is the driver's present on Xwayland with V-Sync off; not proven. Added: the bench watchdog `terrain::PerfWatchdog` (commit 1c8ffcb): when no frame completes for 60 s after the first measured frame it prints `UNMAPPED-PERF v1: hang path <name> phase <settle|warm|run> in <process|draw|between frames> frame <n>` and ends the process with exit code 3, so `perf_bench.sh` records the run as failed and goes on. Later the same day the hang was caught under a debugger on the real display (it came in three of five full-path runs of that case, always in the rough path, never in rough alone): the main thread is blocked in `poll` inside the NVIDIA driver library (`libnvidia-glcore.so.595.99.02`), called from the engine's renderer; no code of ours is on the stack. It is a driver or Xwayland fault, outside this track. The `vr` level at the same size has not shown it in four runs. Godot's native Wayland window (`--display-driver wayland`) does not avoid it: two of four runs hung, both at frame 822 of the rough path. The kernel log shows no driver error. Open: what in the `flat` scene at headset resolution triggers it.
- **(c) The look of `vr`.** At LOD scale 500 tree cards show from about 50 m. Whether that is acceptable waits for Paul's judgement in the headset in V3D-11.

## Revision notes

- r1 (2026-11-29): first draft for Paul. Approved the same day, with every recommendation of section 17.
- r2 (2026-11-30): as built. 3 and 6: parts, the main-thread measure, `--perf-frames`, `--perf-display`, the cell on the line, fly max without frame 0, the `perf diag` lines with `pipelines` (6.5), the script's GPU forcing and run time. 5: P-fly frame counts and P-mountain's motion fixed. 7: route A built, `xr/shaders/enabled`. 8.2: `vr` LOD scale 500 (from 700), 48 m cover lead, `cards` meaning, far end snags, `a2c` refused, the rows of 11.3. 9.2 and T104: the reed reading. 10.1: final real-display results, every target met. 11: outcomes of R1 to R14 and the reductions as built (11.3): node budget, lazy tiles at both levels, custom AABB, LOD scale, pipeline prewarm, cover lead, reed rule. 13: U121a added, U133 not built, T99, T100, T101, T103, T105 as built. 15 and 16: outcomes. 17: Q-V3D-10-8. 18: open items.
