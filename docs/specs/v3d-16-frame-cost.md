# V3D-16 Frame cost

Status: **r3, part 0 as built (2026-12-20); r1 draft, r2 answers; r4 to r17 see the revision notes.** Sixteenth stage of the 3D terrain viewer track, on top of V3D-14 r22 and V3D-15 r11 ("V3D-1n m" refers to their sections). It answers Paul's expectation that the frame "will get significantly worse as we go to adding towns, animals, NPCs", and the design's targets: 90 Hz in VR with no dropped frames while streaming, 60 Hz or better on the flat screen (design 8), and about 1.5 ms of the VR frame for atmosphere (design 12, "Clock, sky and weather"; proposals, "The digest of 2026-12-20 applied to the design doc").

**No world change.** The stage reads `world.db` through the `worldgen` public API and writes nothing to it or to the source tree. Nothing under `worldgen/`, `tools/worldgen-cli/`, `game/data/` or the schema changes. C++ only, no GDScript; Godot 4.7.2, godot-cpp 10.0.0 and Terrain3D 1.1.0 as vendored and unpatched; no new dependency. Owner: viewer engineer.

**Not in this stage:** new visual features; towns, buildings, animals and NPCs themselves (later stages: this stage only makes room for them); a change to a look Paul accepted, unless a part says so and shows him pictures and a headset session first; seasons, the running clock and the sky table (P6-08d); table `land_mood` (P6-08a, schema 33); any change to the 2D viewer.

## 1. Purpose

Win GPU and CPU headroom in the VR frame before settlements and creatures arrive, and remove the remaining hitches. The typical headset frame is fine today; some places sit at or over the budget, and primitive count alone does not explain which (2.2). So the stage first **measures and attributes** (part 0), and only then changes what the numbers point at (parts 1 to 7, candidates). Every change keeps an off switch and is measured before and after.

## 2. Where it stands

### 2.1 Headset sessions (Paul, RTX 4090 Laptop, SteamVR, eye 2368 × 2536 at render scale 0.87, quality `vr`, seed 42 at 1024)

| Log | Seconds | GPU median / p95 | Own p99 | Own over 11.1 | Interval over 16.7 (per minute) | Max interval |
| --- | --- | --- | --- | --- | --- | --- |
| `20261218-220802` (fairy visit) | 347 | 4.4 / 6.4 | 7.3 | 6 | 18 (3.1) | 42.0 |
| `20261219-073507` | 566 | 5.0 / 8.7 | 10.8 | 245 | 66 (7.0) | 41.9 |
| `20261219-111735` | 384 | 5.5 / 7.5 | 10.1 | 8 | 18 (2.8) | 74.0 |
| `20261219-132535` | 419 | 5.8 / 9.2 | 10.7 | 151 | 44 (6.3) | 164.3 |
| `20261219-172301` | 344 | 5.6 / 8.3 | 10.3 | 10 | 21 (3.7) | 21.5 |
| `20261219-193231` | 261 | 5.5 / 8.7 | 10.3 | 15 | 87 (20.0) | 30.3 |

Main thread median 0.2 to 0.3 ms, p95 0.5 to 1.3 ms; render CPU median 1.3 to 2.2 ms. The typical frame is GPU-bound.

### 2.2 Heavy places (seed 42 at 1024)

| Place | Pose (from the logs) | GPU | Primitives |
| --- | --- | --- | --- |
| fen stream, noon | `--at 401 608 --heading 322 --above 5.3`, pitch −33 (`172301`); `407 618` heading 293 (`193231`) | 10 to 11.8 ms (samples 10.06 mean, worst 11.6) | 3.6 to 4.9 M |
| fairy stream | `--at 278 859 --heading 54 --above 2.9`, pitch −19 (2026-12-18) | 12 to 13.5 ms; proxy 7.7 ms; never explained | not recorded |
| mountain forest, flying 40 m/s | cells 459 to 489, row 502, heading 90 (`073507`) | 8.8 to 10.9 ms, main 2.3 to 3.6, render CPU 3.2 to 5.5; about 200 frames over budget | 4.9 to 5.1 M |
| ridge forest, flying | cells 390 to 393, 438 to 452 (`132535`) | 12.0 to 12.5 ms (103 frames over 11.1 in 2 s); about 9 ms standing | 3.5 to 4.4 M |
| rocky slope (contrast) | `--at 519 501 --heading 52 --above 2.4` (`111735`) | about 5 ms | 4.8 to 5.1 M |

The rocky slope draws as many primitives as the ridge forest at less than half the GPU time. What the heavy places share is still to be found; candidates are transparent water layers (V3D-14 4.5: three stacked water layers cost 3.35 ms of 8.7 at the 2048 bank pose, of which lighting 1.25, foam 1.0 and the sun's shadow on the water 0.6), alpha-tested reeds and bog plants, near-tree shadow casters and the vertex cost of LOD 0 crowns.

### 2.3 Hitches seen

- Tour jumps: worst main-thread frame 4 to 8 ms in proxy runs after V3D-15 r11 (V3D-14 8.7 r22); in the headset, intervals of 21 to 30 ms still at jumps and at the start, and at the first tour place main 38 to 60 ms (`073507`, `111735`, `132535`).
- A 9 to 12 ms frame now and then while crossing cells.
- The weather step to storm: 5.0 ms of main thread (bound 4; 2.4 ms of it the snow layer built for the first time).
- First use: one frame of 97.3 ms GPU at `512 896` 38 s into `132535` (state 0, no step); one frame of 111.7 ms render CPU when rain first started (not reproduced locally).
- Desktop (i5-9600KF, RTX 2080 Ti): collision cells built on the main thread took up to 42 ms (11 of 501 cells).

### 2.4 Reference machines

| Id | Machine | Role |
| --- | --- | --- |
| RL | laptop, RTX 4090 Laptop GPU, Quest 3 through Steam Link and SteamVR at 90 Hz | the VR targets; Paul's headset sessions |
| RD | desktop, i5-9600KF (6 cores, 6 threads), RTX 2080 Ti 11 GB, 3440 × 1440 at 60 Hz, Linux | the flat-screen targets; the better proxy for an average player. Paul found the flat view "quite smooth"; no frame times recorded |

## 3. Parts and order

| Part | Contents | Status in r1 |
| --- | --- | --- |
| 0 | measurement and attribution (5); ends with the findings table and gate F0 | **committed** |
| 1 | water, fen and reed overdraw and transparency (6.1) | candidate |
| 2 | vegetation by a budget per view (6.2) | candidate |
| 3 | shadow cost (6.3) | candidate |
| 4 | the mist and fog pass (6.4) | candidate |
| 5 | streaming while flying fast (6.5) | candidate |
| 6 | hitches (6.6) | candidate |
| 7 | a lower quality level for weaker machines (6.7) | candidate |
| 8 | LOD 1 of trees keeps LOD 0's trunk and main limbs (6.8; added in r14 from the headset session of 2026-12-22) | built (prep and three budgets; the models wait for a published art archive) |

Parts 1 to 7 are **candidates, listed by expected gain, not commitments.** At gate F0 the lead and Paul confirm, reorder or drop each from part 0's findings. A part that misses its target after **two reduction rounds** is reported with its figures, not looped on (as V3D-14 2). Each built part is measured before and after on the measures of 5.1 and gets a headset session (9.3).

## 4. Targets (proposals for Paul, Q-V3D-16-1)

All VR figures: seed 42 at 1024, quality `vr`, machine RL, counted as V3D-11 10 (own = max(main + render CPU, GPU)), on the measured tour of 5.2 at `--time noon --weather clear` unless stated, **without the frames in the 1 s after a tour step** (V3D-14 4.3 r2). The p95 bound of 9.0 ms is V3D-10 V1's (80 % of 11.1 ms, leaving room for Steam Link's encoder and the compositor).

### 4.1 Headroom (VR)

| Id | Figure | Today | Target | Reserve it leaves |
| --- | --- | --- | --- | --- |
| H1 | tour, GPU median | 5.0 to 5.8 (whole sessions) | **≤ 4.5 ms** | |
| H2 | tour, GPU p95 | 7.5 to 9.2 (whole sessions) | **≤ 6.5 ms** | **≥ 2.5 ms** below 9.0 for settlements and creatures |
| H3 | tour, own p99 | 10.1 to 10.8 | **≤ 9.0 ms** | ≥ 2.1 ms below 11.1 |
| H4 | each heavy stop (5.2 stops 3 to 8), 30 s still dwell, GPU mean / p95 | 10 to 13.5 | **≤ 7.5 / ≤ 8.5 ms** | ≥ 0.5 ms at p95 where the land is densest |
| H5 | control stops (5.2 stops 1, 2) | not recorded per stop | no worse than part 0's baseline + 0.2 ms | |

Reasons: settlements bring buildings, props and lights; creatures bring skinned meshes and CPU work. Neither is costed yet. A reserve of 2.5 ms at p95 over ordinary ground is a quarter of the frame; a town placed in a fen still gets 0.5 ms. H1 to H3 are measured in a full headset session (9.3 HF0, HF9); H4 from the trace's still dwells. Part 0 restates the "today" column on the tour itself (5.6).

### 4.2 Hitches (VR, and the proxy for counts)

| Id | Where | Target | Today |
| --- | --- | --- | --- |
| J1 | tour jumps: the 3 s after each step | **reported only, not a goal (Paul, 2026-12-21, r8):** ≤ 3 frames with interval over 16.7 ms; none over 33.4 ms; main ≤ 8 ms | 21 to 30 ms intervals; first stop main 38 to 60 ms |
| J2 | start: from 5 s after the first focussed frame | no frame over 33.4 ms (own or interval) | 41.9 to 164.3 ms max intervals |
| J3 | flying at 20 m/s and over (the trace's `by speed` bucket `20+`) | interval over 16.7 ≤ 0.2 % and own over 11.1 ≤ 0.5 % of the bucket's frames | late 0.3 % to 2.8 %, own over 11.1 up to 1.8 % |
| J4 | whole session | interval over 16.7 ms ≤ 2 per minute | 2.8 to 20.0 per minute |
| J5 | time and weather steps: the step frame and the 8 after | main ≤ 4 ms; 0 pipeline compiles | storm step 5.0 ms |
| J6 | after warm-up, anywhere | no frame with GPU or render CPU over 22.2 ms | 97.3 ms GPU, 111.7 ms render CPU |
| J7 | collision cells | 0 built on the main thread while moving or at a placement (V3D-15 16.3, 16.11 already wait for the workers); on RD no main-thread frame over 16.7 ms from a cell build | up to 42 ms on RD |

Decision of Paul (2026-12-21, r8): a short hitch right after a tour jump matters little ("Players won't be jumping around much if at all"). J1's two jump-window targets (no jump over 33 ms; at most 3 late frames a jump) are dropped as goals and stay as reported figures only. Hitches while walking or flying (J3, J4, D3) still count.

### 4.3 Flat screen (machine RD)

| Id | Figure (quality `flat`, 3440 × 1440, vsync on at 60 Hz, the flat tour run of 5.5) | Target |
| --- | --- | --- |
| D1 | own p95 | ≤ 13.3 ms (80 % of 16.7) |
| D2 | own p99 | ≤ 16.7 ms |
| D3 | late frames (interval over 25.0 ms, 1.5 refreshes) | ≤ 1 per minute; the fly segment ≤ 1 % of its frames |
| D4 | the same run with vsync off | reported only: what is left above 60 Hz |

If RD misses D1 or D2 at `flat` after the parts chosen at F0, part 7 is taken (Q-V3D-16-5).

### 4.4 Atmosphere share

| Id | Figure | Target |
| --- | --- | --- |
| A1 | GPU mean at each tour stop, default against `--look-v3d13 all`, in the stop's weather and once in storm at stop 1 (proxy, locally; and the headset session HF0b) | ≤ **1.5 ms** at every stop |
| A2 | review rule (V3D-14 Q5) | a stop where A1 exceeds 0.75 ms (half of 1.5) is shown to Paul with its cost and the part of the atmosphere responsible (sky, moods, mist, sway, precipitation by their switches) |

Later atmosphere work (seasons, running clock, the sky table) must fit inside A1; this stage does not spend the share elsewhere.

## 5. Part 0: measurement and attribution

No change to any picture in part 0. Everything new is a measuring tool with no effect unless its option is given.

### 5.1 Measures

| Id | What | How |
| --- | --- | --- |
| M1 | headset session | Paul runs the tour of 5.2 with `vr_view.sh`; the log's `UNMAPPED-VR v1` line, the trace summary (`worst own`, `worst interval`, `sample`, `by turn rate`, `by speed`) and the trace file |
| M2 | proxy tour | the same tour through the stereo proxy (`--stereo-proxy 2368x2536 --quality vr`, 640 × 360 window, Xvfb) as a flat tour run (5.5): per-stop GPU median and p95 |
| M3 | attribution at a pose | `--attribute` (5.3) at each stop's pose, proxy, four alternating rounds, p10 of 300 frames, median over rounds (V3D-14 4.2's method) |
| M4 | pass times | `UNMAPPED_GPU_PASSES=1` (V3D-14 4.5: the renderer's pass timestamps; or Godot's `--gpu-profile`) at each heavy stop: opaque, transparent, shadow, sky, post |
| M5 | CPU attribution | the main-thread split of 5.4 and render CPU, per frame, in the trace (v3) and in `perf diag` |
| M6 | hitches | from the trace: per tour step, the 3 s after it (p95, max, count over 16.7 and 22.2), with the step's pipelines, nodes made and main-thread cells (5.4) |
| M7 | desktop flat run | the flat tour run on RD (5.5), vsync on and off |
| M8 | headset against proxy | the ratio of M1's still-dwell GPU mean to M2's at each stop (5.6) |

GPU figures on the shared laptop are noisy (V3D-14 4.2). Every figure is printed with its method, machine and whether other GPU programs ran; figures from a shared machine are marked so.

### 5.2 The measured tour

File `gdext/tools/tours/frame-cost-1024.txt` (new; the first tour kept in the repository, so that the stage's runs are repeatable). The grammar is today's, unchanged (`vr_move.cpp` `parse_tour`: `<label>: --at <cx> <cy> [--heading <deg>] [--above <m>]`, `#` comments). Pitch and the fly are given in the label for Paul and by the run's options for the flat run (5.5). World: seed 42 at 1024 from the current generator; the first line names the generator version. If a later generator moves the places, the lead re-picks them from the same logs.

```
# V3D-16 measured tour, seed 42 at 1024, generator <version>. Launch with --time noon --weather clear. At each stop: stand still 30 s facing the heading, looking at the pitch given, then look around slowly for 30 s, then press B.
1 Control, meadow: still, level: --at 572 246 --heading 200 --above 1.7
2 Control, dense wood: still, level: --at 880 660 --heading 90 --above 1.7
3 Fen stream, looking down 33 deg: --at 401 608 --heading 322 --above 5.3
4 Fen stream, upstream, down 13 deg: --at 407 618 --heading 293 --above 4.4
5 Fairy stream, down 19 deg: --at 278 859 --heading 54 --above 2.9
6 Ridge forest, standing, up 26 deg: --at 393 438 --heading 3 --above 1.7
7 Ridge forest from the air, level: --at 392 449 --heading 14 --above 21.6
8 Mountain forest: after the still minute, fly east at full speed to cell 489 502: --at 459 502 --heading 90 --above 15
9 Rocky slope, down 7 deg (many primitives, cheap): --at 519 501 --heading 52 --above 2.4
10 Weather: still 20 s, then step the weather to storm (left trigger to storm), stand 30 s: --at 572 246 --heading 180 --above 1.7
```

Stops 1 and 2 are the controls; 3 to 8 the heavy places of 2.2; 9 the contrast; 10 the weather step (J5). A session is about 12 minutes. The headset session also covers J1 (ten jumps) and J2 (the start).

### 5.3 GPU attribution by class (`--hide`, `--attribute`)

**`--hide <list>`** (new; names to be confirmed by the engineer): hides one or more classes after they are built, by visibility (and, for `casters-*`, by turning shadow casting off) so that streaming, node counts and CPU work are unchanged and only the GPU's share moves. Classes:

| Class | What | Existing switch that rebuilds instead (kept for comparison) |
| --- | --- | --- |
| `terrain` | Terrain3D's mesh | none |
| `water` | sea, lake and pool surfaces | `--look-v3d11 water` (a different water, not off) |
| `whitewater` | the white sheet, ribbons and stone wakes (V3D-12, V3D-14 6.15) | none |
| `rocks` | crags, slabs, scree, boulders, stones | `--no-crags`, `--no-boulders` |
| `near` | LOD 0 and LOD 1 vegetation models | `--no-trees` |
| `cover` | ground cover | `--cover-density`, `--cover-radius` (whether 0 is accepted is to be confirmed) |
| `bog` | reeds and bog plants (V3D-14 6.12) | `--bog-plants off` |
| `impostors` | far cards and class impostors | `--far-end` (range only) |
| `markers` | marker models | `--no-markers` |
| `casters-near`, `casters-rocks`, `casters-terrain` | the class stays drawn but casts no shadow | `--veg-shadows off\|cards` |
| `shadows` | no directional shadow at all | `--shadow-distance`, `--shadow-splits 1\|2\|4` |
| `lowfog` | the low-fog and mist pass | `--mist off`, `--moods off`, `--fog off` |
| `sky` | sky, clouds and stars | `--clouds off`, `--stars off` |
| `precip` | rain and snow | `--precip off` |
| `motes` | fireflies and sparkles | `--fairy-motes off` |
| `sway` | sway blocks set to strength 0 | `--wind off` (rebuilds shaders) |

Shadows by split: Godot draws the splits in one pass. Split 1 alone is measured as `--shadow-splits 1` at the split-1 distance of the `vr` level (50 per mille of 400 m), against the level's two splits; M4's shadow pass time gives the total. Refusal: `--hide <v>: a comma list of <classes>`. `--hide` is accepted with `--stereo-proxy`, `--gpu-view`, `--attribute`, the flat tour run and `--vr`.

**`--attribute <label>`** (new): settles at the start pose as `--gpu-view` does, then for each class in the order of the table: measure 300 frames with nothing hidden, hide the class, wait 30 frames, measure 300 frames, show it again; four rounds, each in reversed class order from the last, so that drift is shared. One line per class:

`UNMAPPED-ATTRIB v1: <label> class <c>: gpu base <a>, without <b>, saves <a−b> ms (p10, median of 4 rounds; means <m1>, <m2>); calls <n1> -> <n2>, primitives <p1> -> <p2> M; passes opaque <o>, transparent <t>, shadow <s> ms`

and a closing line with the sum of savings against the base (classes overlap; the sum is not expected to equal the base). Overdraw: `--debug-draw overdraw` (Godot's `Viewport::DEBUG_DRAW_OVERDRAW`; whether it works in the multiview path is to be confirmed) saves a screenshot per stop for the findings, with the fraction of pixels drawn four times or more.

### 5.4 CPU attribution

The main thread's frame is split into named spans, timed with `Time::get_ticks_usec` at span edges: `near` (near tier attach and node work), `cover`, `rocks`, `collision`, `precip`, `mist window`, `moods`, `water`, `trace`, `other`. Render CPU stays `viewport_get_measured_render_time_cpu` plus `get_frame_setup_time_cpu` (V3D-10 6.2). Per frame also: pipelines compiled (`RENDERING_INFO_PIPELINE_COMPILATIONS_*`, as `perf diag`), nodes made and freed, collision cells built on the main thread, near and cover cells attached.

**Trace v3.** The record grows from 100 to 112 bytes: v2's fields, then, 16-bit each, pipelines compiled, nodes made, main-thread collision cells, cells attached, and the two largest spans' ids and µs. v1 and v2 files still read (the new fields 0). The summary's `worst own` and `worst interval` lines gain `; pipelines <n>, nodes <m>, main cells <k>, spans <name> <us>, <name> <us>`. `gdext-trace summary` prints the same. A new `gdext-trace stops <file>` prints one line per tour place: frames, still-dwell GPU mean and p95 (the first 30 s after arrival less the first second), own p95, primitives mean, and the jump window's counts (M6). Recording cost stays under 10 µs a frame (today mean 3.7 µs).

### 5.5 The flat tour run (`--tour-run`)

**`--tour-run <tour file>`** (new; name to be confirmed): a scripted, non-interactive run of a tour on the flat screen or through the stereo proxy. Poses are functions of the frame index at the nominal step of 1/90 s (V3D-10 5), not of wall time, so two machines draw the same poses. At each place: jump as the tour's B does; wait for the near tier, cover and collision cells to settle (at most 10 s; frames counted in the jump window, not the dwell); 30 s still at the heading and the pitch of `--tour-pitch <place> <deg>` (repeatable; default 0); 30 s of a slow look: yaw = heading + 60° sin(2πt / 10 s), pitch = p + 15° sin(2πt / 6 s). `--tour-fly <place> <heading> <m/s> <s>` (repeatable) adds, after the look, a flight at that speed and heading at the place's height above ground. `--tour-step <place> <weather>` steps the weather 20 s into the place's still dwell. The script of 5.7 gives stop 3 to 9's pitches, stop 8's fly (heading 90, 40 m/s, 12 s) and stop 10's storm.

At the end it writes the trace (v3, same file format as the VR trace, so `gdext-trace` reads it) and prints a summary line with the fields of `UNMAPPED-VR v1` in the same order:

`UNMAPPED-FLAT v1: map <N> quality <level> view <w>x<h>[ stereo <ew>x<eh>] refresh <hz> vsync <on|off> gpu "<adapter>" display <real|virtual>: frames <n>, seconds <s>; interval median <a>, p95 <b>, p99 <c>, max <d> ms; own median <e>, p95 <f>, p99 <g> ms; gpu median <h>, p95 <i> ms; main median <j>, p95 <k> ms; render cpu median <l>, p95 <m> ms; own over <B> <o>; interval over <1.5B> <p>, over <2B> <q> (excused <x>)`

with B = 1000 / refresh in ms, one decimal truncated (16.6 at 60 Hz; under the stereo proxy B is 11.1 and the thresholds are VR's 11.1, 16.7 and 22.2, so a proxy run and a headset log compare line by line). Then the trace's usual `worst`, `by turn rate` and `by speed` lines, and the `stops` lines of 5.4. It refuses the start options, `--perf`, `--screenshot`, `--gpu-view`, `--attribute`, `--check` and `--vr`. Percentiles are nearest rank, as V3D-10 6.3.

### 5.6 Headset against proxy

The fairy stream measured 12 to 13.5 ms in the headset and 7.7 ms through the proxy; at the 2048 bank the ratio was about 1.6 (V3D-14 4.5). M8 gives the ratio at all ten stops. If the ratio spreads by more than 20 % between stops, part 0 finds why before any part is chosen, since a target met on the proxy must hold in the headset. Candidates to test, in this order: what `viewport_get_measured_render_time_gpu` covers under OpenXR (SteamVR's distortion and reprojection work, the mirror window), the laptop GPU's clocks and temperature over a session (a 60 s still dwell at stop 1 at the start and the end of HF0), the render target actually used against the proxy's, and the eyes' field of view (the proxy's 104° × 98° against the runtime's).

### 5.7 Desktop command

`gdext/tools/frame_cost.sh [--preset linux-gcc-release] [--build-dir DIR] [--stereo] [--virtual] [--vsync on|off|both]` (new), in the manner of `perf_bench.sh` (V3D-10 6.4): builds nothing; generates `seed42-1024.db` under `<root>/out/perf/` if missing; runs `--tour-run gdext/tools/tours/frame-cost-1024.txt --time noon --weather clear --quality flat --fullscreen` with 5.5's per-place options (and, with `--stereo`, a second run with `--stereo-proxy 2368x2536 --quality vr` as an estimate for a weaker VR machine); writes the full log under `<root>/out/perf/frame-cost-<date>-<time>.log` and prints only the `UNMAPPED-FLAT` lines, the `stops` lines and the adapter. With `nvidia-smi` it starts the viewer as `perf_bench.sh` does. Paul runs it once on RD and once on RL and pastes the printed lines.

### 5.8 Findings and gate F0

Part 0 ends with a revision of this spec (r2) holding:

1. The table of the "today" columns of 4.1 to 4.4 restated on the tour (M1, M2, M7).
2. Per heavy stop, the attribution table (M3, M4): class, saves (ms), primitives, calls; and the overdraw fraction.
3. The CPU table: span means and p99 per stop; the jump windows with their causes (M5, M6).
4. The headset-to-proxy ratios and, if spread, the cause (M8).
5. For each candidate part: the expected gain restated from these numbers, kept or dropped, and the order.

The lead and Paul read it and choose the parts (gate F0). No part starts before F0.

## 6. Candidate parts

Each part: what it changes, the expected gain and how it is known, the risk to accepted looks, its checks. Gains below are **expectations to be confirmed by part 0**, not measurements, except where a source is named. Every change has an off switch (`--look-v3d15 <item>`, name to be confirmed, drawing the r22 picture for that item) so the before picture stays one option away.

### 6.1 Part 1: water, fen and reed overdraw and transparency

- **Changes (to be decided from M3 and M4):** where two or three water layers overlap (pool, sheet, ribbons), draw the lower ones cheaper (fewer lights, no shadow receiving, no foam under an opaque-enough top) or merge them into one layer per pixel; alpha-tested (scissor) against blended for reed, bog-plant and white-water edges; a depth prepass for alpha-tested foliage (Godot's `depth_prepass_alpha`) where overdraw is high; render priority and draw order of the transparent layers (front to back where the result does not change).
- **Expected gain:** up to 1.5 to 2 ms at the fen and fairy streams if water dominates there as it did at the 2048 bank (3.35 ms of 8.7; V3D-14 4.5). Known when M3 at stops 3 to 5 gives `water` + `whitewater` + `bog`.
- **Risk:** high. V3D-14 4.5 found no lossless reduction at the bank: every layer, the foam and the water's shadows changed the picture. So any change is shown to Paul in pictures (side by side, with `picture_diff` figures of V3D-10 9.2) before the headset session (Q-V3D-16-6).
- **Checks:** T307 counts; pictures at stops 3 to 5 and the 2048 bank; HF1.

### 6.2 Part 2: vegetation by a budget per view

- **Changes:** instead of fixed radii (`--veg-radius`, `--lod-scale`, `--impostor-scale`, `--cover-radius`), a budget per view: the near tier and cover sum the instances (or primitives) in the view frustum at LOD 0 and LOD 1; above the budget, the LOD switch distances shrink for that view band, with hysteresis (a change at most every 0.5 s and by at most 10 %) so that nothing pops back and forth; in sparse places the distances may grow back to today's, never beyond. Impostors take over nearer in dense places.
- **Expected gain:** at the ridge and mountain forests (3.5 to 5.1 M primitives, 9 to 12.5 ms) perhaps 1 to 2 ms, **only if** M3 shows `near` as the main cost there. The rocky slope (4.8 M primitives at 5 ms) says primitive count alone is not the cost, so the budget's unit (instances, primitives, or LOD 0 crown pixels) is chosen from M3 and M4.
- **Risk:** medium: visible LOD changes and thinner far forest in dense places. Measured as LOD changes per second in a still dwell (must be 0 after 2 s) and pictures at stops 2, 6, 7, 8.
- **Checks:** U485, T307, T309; HF2.

### 6.3 Part 3: shadow cost

- **Changes:** casters per split (no cover, no small plants and no LOD 1 trees in split 2), plant shadows within a shorter range than terrain and rock shadows, the 400 m range by speed (shorter while flying), and the water's shadow receiving (0.6 ms at the bank; V3D-14 4.5).
- **Expected gain:** V3D-14 4.5 measured only 0.2 ms from 400 m to 300 m on the bench paths; the caster set has not been measured. Known from M3's `casters-*` and `shadows` rows.
- **Risk:** medium: shadow detail at distance; the sway shadows (V3D-14 7.4) and the shadow roll (6.13) must still hold.
- **Checks:** T205 and T261 still pass; pictures; HF3.

### 6.4 Part 4: the mist and fog pass

- **Changes:** skip the full-view low-fog pass where every weight is 0 (already: T264) and also where the mist lies wholly behind nearer opaque ground; draw it at lower resolution if `AT_QUARTER_RES_PASS` or an equivalent works in multiview (V3D-14 W92, to be confirmed); an early stop by depth.
- **Expected gain:** at most the pass's 0.2 to 0.3 ms (V3D-14 Q-V3D-14-11), only at fens, bogs, dead wood and lakes at dusk. Counts against A1.
- **Risk:** low to medium: the mist's soft edges (V3D-14 7.12's hard lines must not return).
- **Checks:** T262 to T264 still pass; pictures at the fen at dusk; HF4 may be merged into HF1.

### 6.5 Part 5: streaming while flying fast

- **Changes:** a rate limit per frame on cell builds, attaches and uploads, set by measured main-thread and render-CPU time, not only by the node count (`NODE_OPS_PER_FRAME` 128 today); lower detail while flying fast (above 20 m/s: smaller cover radius, LOD scale and near radius, restored smoothly within 2 s of slowing); prefetch along the flight direction on the workers.
- **Expected gain:** J3 met. Evidence: at 20 m/s and over, `073507` had 45 late frames and 61 over 11.1 in 5,235, `132535` 18 and 123 in 6,947; the mountain-forest frames had main 2.3 to 3.6 and render CPU 3.2 to 5.5 ms with GPU 8.8 to 10.9 ms, so both sides move.
- **Risk:** low on foot (no change below 20 m/s); while flying, coarser near ground (Q-V3D-16-3).
- **Checks:** T305, T309; the fly segment of the tour run; HF5.

### 6.6 Part 6: hitches

- **Changes, each from M6's causes:** first-use shader and pipeline compiles (extend V3D-10 11.3's prewarm and V3D-14 r22's warm-up to every material a tour can reach, measured as 0 compiles after warm-up; find the 97.3 ms GPU frame); node creation at jumps (pools of reusable nodes instead of new ones); collision cells never built on the main thread (V3D-15 6.4's late builds become a hold, as in VR, also in the flat walk); the storm step (build both precipitation layers at open on a worker so the step only changes counts: J5).
- **Expected gain:** J1, J2, J4 to J7. The storm step is 5.0 ms today, 2.4 ms of it the first snow layer (V3D-14 8.7 r22).
- **Risk:** low (no picture change); a hold in the flat walk is felt as a pause of a few frames at worst.
- **Checks:** T304, T305, T306; HF6.

### 6.7 Part 7: a lower quality level for weaker machines

- **Changes:** a third level, `low` (name to be confirmed), built from part 0's attribution table: the classes with the best saving per visible change. It is chosen by the player; nothing is detected automatically in this stage.
- **Expected gain:** D1 to D3 on RD if `flat` misses them; unknown until M7.
- **Risk:** none to `flat` and `vr`, which stay as they are.
- **Checks:** U486, T310; DF1.

### 6.8 Part 8: LOD 1 keeps LOD 0's trunk and main limbs (r14)

**The fault** (Paul in the headset, 2026-12-22, `--vr-lean`, where LOD 0 ends at about 14 m): at the switch between LOD 1 and LOD 0 a tree's trunk moved sideways and its limbs changed places; the dithered crossfade showed two trees.

**Cause: the prepared models, not the viewer.** Both LODs of an instance are drawn from one instance buffer (the same transform, scale, yaw, lean and tint), each asset's LODs are scaled by one factor, and the sway uniforms of LOD 0 and LOD 1 are equal (V3D-14 7.2). In `prep_pack.py`:

1. each LOD was stood on the centre of **its own** lowest wood vertices (`placement`), and the pack's lower LOD has other vertices at its foot, so LOD 1 stood beside LOD 0: 1.69 m for `lp_maple_large_1`, 1.11 m `lp_oak_big_2`, 0.86 m `lp_oak_large_2` and `lp_dead_oak_1`, 0.68 m `lp_oak_big_1` and `lp_dead_oak_2`, 0.48 m `lp_maple_medium_2`, 0.30 m `lp_maple_medium_1` and `lp_dead_maple_2`, 0.19 to 0.22 m the firs, 0.06 to 0.12 m the birches; 25 of the 36 LOLIPOP trees and derived dead trees by 5 cm or more;
2. a derived dead tree pruned each LOD with its own random draws, so LOD 1 carried limbs LOD 0 does not have (LOD 1 wood up to 2.4 m from any LOD 0 wood);
3. the pack's lower LOD of `Acer_small_2` (`lp_maple_small`) is another shape altogether.

The Quadra3D and Yag1z dead trees, the stumps, the snags, the rocks and the WOODLAND shrubs are not affected (their LOD 1 is decimated from LOD 0 in place: at most 4 cm).

**The rule.** With the job key `lod1_wood = "lod0"` (the five LOLIPOP tree jobs and the five derived dead-tree jobs of `pack_jobs.py`):

- LOD 1's wood is LOD 0's finished wood. Loose wood parts thinner than 4 cm (`MAIN_WOOD_M`; thickness = area / (pi x the diagonal of the part's box)) are dropped, the smallest area first, until the triangles of the pack's own lower LOD are reached (so the frame costs about what it did) or the budget, whichever is less. Every part LOD 1 keeps is LOD 0's vertex for vertex.
- Where the main wood and the cards are still over the budget, the cards are thinned to 60 % at most, then the wood is collapsed to 60 % at most; what is left over is that model's LOD 1 count and the slot's budget is raised to hold it.
- The pack's lower LOD gives the leaf cards alone. It is first moved onto LOD 0 (`align_lod1`: a translation refined by nearest points on LOD 0's wood from three starts). When 90 % of its wood does not come within 5 cm, it is not used and LOD 1's cards are LOD 0's (`lp_maple_small`).
- A derived dead tree no longer reads the pack's lower LOD.

LOD 0, the impostors and every map are unchanged (the rebuilt glb files' `lod0`, `lod2` and `lod3` nodes equal the old ones vertex for vertex), so `--glb-only` rebuilds without the bake.

**Budgets raised** (`species.cpp`, LOD 1): oak (slot 0) 6,000 to 7,200 (`lp_oak_large_1` 7,079, `lp_oak_large_2` 6,573), dead oak (24) 1,500 to 3,000 (`lp_dead_oak_1` 2,858), dead birch (26) 1,500 to 2,200 (`lp_dead_birch_2` 2,103).

**The measure** (`measure_lod_shift.py`, metres of the model): the trunk centres' distance at 0.1 m and at breast height, LOD 1's wood vertices to LOD 0's wood surface (95th percentile, largest), LOD 0's main wood (at least max(4 cm, a quarter of the trunk width) thick) to LOD 1's wood, and the share of that wood farther from LOD 1 than half its thickness. After: every trunk offset is at most 3 mm, every 95th percentile at most 11 mm (the collapsed models; 0 for the 28 others), no main wood lost.

**Not changed:** `--vr-lean`, any switch distance, the crossfade. **Not done:** the bushes and lilacs (`lp_bush_*`, `lp_lilac_*`; hard switch at 30 m, `lp_lilac_3` stands 9 cm beside its LOD 0).

**Delivery.** The 36 rebuilt glb files are art, so they need a new version of the vegetation archive and the manifest's `tris`, `bytes` and `sha256` rows, which the lead publishes; until then the checkout's manifest and the fetched archive are unchanged and a local run takes the models with `--model-root` (README, "part 8").

### 6.9 Part 9: LOD 1 and the impostor card look like LOD 0 (r15)

**The fault** (Paul in the headset, 2026-12-22, after part 8): the lower levels carry less foliage, more sky shows through the crowns, and woods look lighter in the middle and far distance than near the player.

**The measure: the LOD study** (`UNMAPPED_LOD_STUDY`, `lod_study.*` and `terrain_preview_study.cpp`; README "part 9"). One model stands alone before the sky, drawn by the near tier's own meshes, materials and shadow casting, at its four switch distances (LOD 0 to LOD 1 and LOD 1 to card, at quality `vr` and under `--vr-lean`: trees 20, 14, 120 and 90 m) and from four sides. Each picture is compared with the same view without the model, which gives the model's pixels exactly. Per picture: the **crown cover** (the model's pixels in the upper 70 % of LOD 0's box over that rectangle) and the **crown luminance** (their mean linear luminance). 54 models: every tree, dead tree and shrub with an impostor cell.

**Causes found** (before, `models-r3`; relative to LOD 0; the 35 living LOLIPOP trees and bushes / the 19 others, which are the dead trees and three WOODLAND shrubs):

1. *Mipmaps: not a cause.* The leaf maps' mipmaps keep their cover (`pack_foliage`, V3D-08): LOD 0 covers the same share at 120 m as at 20 m.
2. *LOD 1's cards were the pack's own lower LOD*, with another crown and a quarter to a half of the cards at the same size: cover median -4.9 %, worst -38.9 % (the birches -17 to -39 %, the firs -5 to -21 %, the maples -8 to -15 %); luminance median +9.5 %, worst +39.5 %.
3. *At `vr` LOD 1 casts no shadow* (LOD 0 does, on itself), so even an oak whose cover was right drew 10 to 17 % brighter.
4. *The card's side picture was the mean of four sides*: a blurred, left-right even blob whose thin parts fall under the alpha threshold. Cover median -20.6 % for the living trees and -50.7 % for the others (a dead birch was a bare pole: -86 %); luminance median -24.7 % (the lone card is darker than the lone model, not paler; in a wood it reads paler because LOD 1 in front of it is thin and the card is a solid slab).

**The rules** (prep; job keys of `pack_jobs.py`):

- `lod1_leaf = "lod0"` (the five LOLIPOP tree jobs, the bushes and the lilacs): LOD 1's cards are a spread choice of **LOD 0's own cards**, as many triangles as LOD 1's cards had, made larger about their centres until LOD 1 (its wood and these cards) covers what LOD 0 covers (`cards_like_lod0`: the cards by the cell of a grid of a tenth of the crown's box, the cells in turn giving their largest card left; the scale by bisection on the mean cover of six orthographic views, 1.00 to 1.96, median 1.34).
- `lod1_align` (bushes and lilacs): the pack's lower LOD is moved onto LOD 0 as in part 8; its wood is otherwise the pack's.
- `impostor_views = 1` and `impostor_shade` (every pack job): the card's side picture is one side, the one of the four whose covered share is nearest their mean, with the crown's own shading baked into the colour (a light from above and an even sky; each channel's covered mean stays the unlit bake's).

**The two shades** (viewer; manifest keys per asset, per mille, 300 to 3000, absent = 1000; `shades.py` makes them from a study table):

- `lod1_shade`: LOD 1's leaf material times this where LOD 0 alone casts (`--veg-shadows cards`, the `vr` level: `lod1_shade_share`, the global `unmapped_lod1_shade`); not with `on` (LOD 1 stands in its class card's shadow) or `off`. Measured 656 to 1020, median 852.
- `card_shade`: the card's tints times this. Measured 582 to 2758.

**After** (`models-r1`, the same measure; living / others): LOD 1 cover median 2.0 % (worst 6.0 %) / 8.1 % (26.6 %); LOD 1 luminance 1.4 % (5.0 %) / 3.5 % (17.2 %) at `vr`, 3.1 % (6.8 %) under `--vr-lean`; card cover 7.9 % (71.2 %) / 11.8 % (57.3 %); card luminance 2.1 % (36.0 %) / 13.1 % (36.2 %). LOD 1 triangles over the 45 rebuilt models: 134,323 against 134,362 (-0.03 %). LOD 0 is unchanged in every file. Part 8's measure: the 36 trees keep at most 1 mm and 11 mm; the bushes and lilacs now stand within 5 cm (`lp_lilac_3` 1.3 cm, was 9 cm; `lp_bush_medium_2` 5.0 cm).

**Misses against the bounds** (LOD 1 within 5 % and 5 %, card within 10 % and 8 %):

- *Dead trees, LOD 1* (ten models, cover -8 to -27 %): their LOD 1 drops twigs and has no cards to enlarge; not changed in this part.
- *LOD 1 cover just over* (+5.1 to +6.9 %): `lp_pine_large`, `lp_bush_large_2`, `lp_bush_small_2`, and under `--vr-lean` `lp_fir_1`, `lp_fir_2`, `lp_oak_large_1`. One shade cannot serve both distances: three living models are 5.8 to 6.8 % bright at 14 m.
- *Card cover* (22 models): one side stands for four, so a model whose sides differ misses (`lp_birch_1` -29 %, `lp_birch_5` -21 %, `lp_pine_medium_1` -20 %); `lp_pine_small` +71 % (LOD 0 of a 4 m pine thins to a few pixels at 120 m); thin dead wood (`qd_dead_blighted_2` -57 %, `lp_dead_fir_2` -48 %).
- *Card luminance of the six pines and the dead trees* (-10 to -36 %): **a fault of the last calibration step, not of the method.** `shades.py` took their cards for models the shade does not reach (the round before had also changed the card's side) and set `card_shade` back to 1000. The tool is corrected; the four rounds allowed were used, so the values were not measured again. One more study and `shades.py` run closes it.

**Open for Paul** (pictures in README "part 9"): the card shades were measured on a lone tree, as asked. In a wood the far cards of birch and fir now read brighter than the trees in front of them, since models in a wood shade each other and cards barely do. `models-r1-plain-cards/` is the same root without `card_shade`. And with `--veg-shadows on` LOD 1 gets its class card's shadow at 6 triangles a tree; then `lod1_shade` is off and LOD 1 is 6.1 % (median) off LOD 0.

**Part 9b (r16): three faults Paul saw in the headset on 2026-12-23 with `models-r1`**, and the card shades left open above. Model root `~/.cache/the-unmapped/out/v3d16/part9b/models-r2/`; three rounds of prep and study were allowed and used.

1. *A grey box around the foot of birches 15 to 40 m away.* The birch pack draws each trunk's foot (118 or 180 triangles, one or two a tree) with the leaf atlas, so it was a "card": `cards_like_lod0` chose it first in its cell, as the largest, and made it 1.5 to 1.7 times larger about its centre. Not in part 8's models, whose LOD 1 cards were the pack's own at their own size. Rule: a part of the leaf material that is a tube (11 of 12 level rays from the centre of one of its four slices by height hit the part itself) is always kept and never made larger (`SKIN` lines in the log). As built the test also takes 3 to 17 curved leaf strands a birch (29 triangles each), which then stay at LOD 0's size; LOD 1's cover is still within 4.7 % for the five birches. A narrower test is open.
2. *A bare tree changes its shape as one comes near.* Two causes. (a) LOD 1 of a dead tree dropped twigs to a budget of 1,500 to 3,000 triangles and its cover was 8 to 27 % short. Now a dead tree derived from a living one draws **all of LOD 0's wood as LOD 1** (935 to 5,319 triangles; budget 5,400 for slots 24 to 28): cover and luminance 0.0 % off. Quadra3D's four take a LOD 1 budget of 4,000 (slots 19 and 20): three go from 15 to 27 % short to 0.9 to 4.5 %; `qd_dead_blighted_2` collapses to sheets (+66 %) or drops too much (-25 %) at 4,000 and stays at 1,500 and 15 % short. (b) The card drew no twig thinner than a texel (4 cm), since such a texel's opacity is under the scissor's one half. Job key `impostor_thin` (dead trees, 0.35): a texel covered by that share at least is drawn. The cover is then over for some (see the misses).
3. *The card of a living tree has another outline than the tree.* Variant key `impostor_cover` (per mille; table `IMPOSTOR_COVER` of `pack_jobs.py`, measured with the study as the shades are): the side picture's opacity is raised or lowered about a threshold so that the share over one half is the four sides' mean covered share times the value, and the side baked is the one nearest that cover (`lp_birch_1`'s sides cover 0.218 and 0.297 of the frame; part 9 took the narrow one). Birches: card cover -29 to -4 % before, within 4.3 % now. Pines: within 4.3 % but `lp_pine_big_2` (-11.3 % at `vr`, -9.0 % lean) and `lp_pine_small` (+19 % at 120 m, -18 % at 90 m: one card cannot serve both distances).
4. *The card shades.* `shades.py` gained `--bare <text>` (a dead tree has no leaves: its `lod1_shade` stays) and `--max-step`; two study rounds set the shades of the pines and dead trees (1,114 to 3,000).

**After 9b** (the same measure, `gaps-9b.tsv`; part 9 in brackets; 54 models): LOD 1 cover median 1.3 % (2.1), over 5 %: 7 models (16); card cover median 2.7 % (7.9), worst 21.8 % (71.2), over 10 %: 11 models (23); card luminance median 4.3 % (4.8), worst 30.1 % (36.2), over 8 %: 17 models (20). The 35 living LOLIPOP models: card cover median 1.8 %, worst 19.2 %. LOD 1 triangles over the 51 rebuilt models: 164,981 against 143,320 (+15.1 %), all of it the dead trees' (46,544 against 24,891); LOD 0 unchanged. At cell 386 599 (heading 287, 26.6 m up, `--vr-lean`, stereo proxy) the frame is 1,380,845 primitives against 1,377,597. Part 8's measure: the 36 trees keep at most 1 mm and 11 mm.

**Misses after 9b**:

- *Card cover over 10 %*: dead trees whose twigs the card now draws (`lp_dead_oak_1` +22 %, `lp_dead_birch_2` +18 %, `lp_dead_fir_2` +18 %, `lp_dead_oak_2` +17 %, `qd_dead_blighted_2` +19 %, `lp_dead_pine_2` +14 %, each at one of the two distances), `yg_dead_oak_2` -21 % (its opacity is at the floor), `lp_pine_small`, `lp_pine_big_2`, `lp_bush_medium_1` (+12 % at 80 m), `wl_juniper` (not rebuilt).
- *Card luminance over 8 %*: the dead firs (-30 to -11 %), `lp_pine_big_2` (-21 %), `lp_pine_medium_2` (-13 %) and others of the dead trees (-9 to -16 %); `lp_pine_medium_1` and `lp_pine_small` are at the key's limit of 3,000.
- *The card's outline from between its two planes.* Both planes of the card carry the one side picture, so a leaning tree (the dead birch of Paul's pictures) is a narrower, even shape on the card from most headings whatever its cover. The cure is a second side picture on the second plane; the viewer's far tier reads the map's left half alone (`terrain_preview_species.cpp`), so it needs a viewer and manifest change (proposals).
- *LOD 1 cover just over 5 %*: as in part 9 (`lp_pine_large`, `lp_fir_1`, `lp_fir_2`, `lp_oak_large_1`, two bushes).

**The switch distance** (stereo proxy, virtual display, primitives exact, times not measured; `--vr-lean` with `--lod-scale` after it; frame / shadow pass, M primitives):

| Stop | `vr` default (500) | 350, models-r3 | 350 | 250 | 180 |
| --- | --- | --- | --- | --- | --- |
| 5 fairy stream | 7.37 / 3.39 | 5.25 / 1.53 | 5.24 / 1.53 | 5.16 / 1.51 | 5.08 / 1.38 |
| 6 ridge forest | 2.34 / 0.94 | 1.91 / 0.80 | 1.91 / 0.80 | 1.88 / 0.74 | 1.79 / 0.74 |
| 8 mountain forest | 4.24 / 0.47 | 3.30 / 0.44 | 3.30 / 0.44 | 3.08 / 0.32 | 2.93 / 0.26 |

LOD 0 then ends at 14, 10 and 7.2 m. Below 350 the saving is small (1.6 to 3.1 % at stop 5, 6 to 11 % at stop 8) and tree shadows end with LOD 0. No default is changed.

**Delivery.** 45 glb files and 102 impostor maps are art (a new vegetation archive, and the manifest's rows with the two shade keys, which the lead publishes); a manifest with the keys needs this code. Until then a local run takes `--model-root`.

## 7. Rules that carry over

| Id | Rule |
| --- | --- |
| R1 | C++ only, no GDScript. Nothing generated inside the source tree; logs, worlds and pictures under `<root>/out/`. No network in the build. |
| R2 | Every automated check runs headless under a virtual display (Xvfb). VR code paths are exercised only through the existing stereo proxy and `UNMAPPED_VR_PROXY_TEST=1`; never a real headset or SteamVR in an automated run. |
| R3 | GPU timings from a shared machine are marked as such; GPU figures use V3D-14 4.2's method (p10 of 300 frames, median of alternating rounds). |
| R4 | CI bounds count work, not milliseconds: hosted runners are slow (a 15 ms bound failed at 15.5 ms; a 120 s step timed out). CI checks draw calls, primitives, objects, pipelines compiled after warm-up, nodes made in a frame and cells built on the main thread. Millisecond targets are checked in local runs and Paul's sessions. |
| R5 | Pictures are compared at a frozen clock (`--wind-time`, `--water-time`), particles off (V3D-14 14). |
| R6 | No change to an accepted look without pictures and a headset session shown to Paul first (Not in this stage). |

## 8. Tests

### 8.1 Unit tests (`gdext-terrain-tests`, no Godot)

| Id | Test |
| --- | --- |
| U478 | `--tour-run` schedule: frame index to pose for settle, still, look and fly phases on a hand tour; poses depend on the frame index only; the 1 s after an arrival and the settle frames are excluded from the counts; `--tour-pitch`, `--tour-fly`, `--tour-step` parse, their ranges and refusal texts |
| U479 | trace v3: encode and decode round trip; v1 and v2 files read with the new fields 0; the summary's added fields on a hand list |
| U480 | `UNMAPPED-FLAT v1` line: every field in order on a hand list; B from refresh 60 (16.6), 144 (6.9) and the proxy (11.1); the excused rule as V3D-11 U140 |
| U481 | `gdext-trace stops`: the still-dwell window, mean and p95, the jump window's counts on a hand trace |
| U482 | `--hide`: the class list, `--hide <v>` refusal text, duplicates, combination with `--attribute` and `--vr` |
| U483 | `UNMAPPED-ATTRIB v1` text and the arithmetic (p10, median of four rounds, reversed order per round) on hand values |
| U484 | main-thread spans: nesting refused, every µs in exactly one span, `other` the rest; the two largest spans chosen with ties by fixed span order |
| U485 | (part 2, if built) the view budget's rule: distances shrink above budget and grow below, at most 10 % per change and one change per 0.5 s, never beyond today's distances |
| U486 | (part 7, if built) the `low` level's settings table and refusal text (`--quality <v>: flat, vr or low`) |

### 8.2 Terrain check (`gdext-terrain-check`, Xvfb; adds ≤ 60 s on `linux-gcc-debug`)

| Id | Run | Check |
| --- | --- | --- |
| T301 | w1024, `--tour-run` of a three-place check tour with `--perf-frames 300` | prints one `UNMAPPED-FLAT v1` line with every field, three `stops` lines, writes a v3 trace that `gdext-trace summary` reads; nothing written in the source tree |
| T302 | w1024 forest start, `--hide <c>` for each class | the class's visible instance count is 0 (or casting off for `casters-*`); every other class's count unchanged; node counts made and freed equal the run without `--hide`; the picture differs from the base; `--hide` with an empty effect gives a picture byte-identical to the base |
| T303 | w1024, `--attribute check` with `--perf-frames 60` | one line per class and the closing line, in order |
| T304 | w1024 stereo proxy, quality `vr`, the check tour through every time preset and weather kind | after the warm-up, pipelines compiled = 0 in every frame (counted, R4) |
| T305 | w1024, `--tour-run` with a fly of 40 m/s for 600 frames | collision cells built on the main thread = 0, during the fly and at each placement |
| T306 | w1024, weather steps clear → storm → snow | in the step frame and the 8 after: no `MultiMesh`, `ShaderMaterial` or `Shader` created; nodes made ≤ 8 |
| T307 | w1024, stops 1 to 10's poses, stereo proxy, `--gpu-view` with 60 frames | draw calls and primitives at each pose ≤ the values recorded at F0 + 5 % (a regression guard; the values are kept in the check, restated when a part lowers them) |
| T308 | own process, `UNMAPPED_VR_PROXY_TEST=1`, the check tour | the VR trace is v3, its summary has the added fields and `stops` lines; the state lines of V3D-14 10.5 are unchanged |
| T309 | (parts 2 and 5, if built) w1024, a 5 s still dwell after settling | LOD distance changes = 0 after 2 s; at 40 m/s the reduced detail is in force and restores within 2 s of stopping |
| T310 | (part 7, if built) w1024, `--quality low` | every setting of the table applied; `flat` and `vr` unchanged (T307's counts at `flat` and `vr` equal) |

Earlier checks keep their numbers; a part that changes a check's expected value says so in its revision note.

### 8.3 Local measurements (engineer, not CI)

Before and after every part: M2 and M3 at every stop, the A1 differences, and the tour run's `UNMAPPED-FLAT` line through the proxy, each with its method (R3). Logs and scripts under `<root>/out/v3d16/<part>/`.

### 8.4 Sessions for Paul

| Id | Machine | Session | Judge |
| --- | --- | --- | --- |
| HF0 | RL headset | the tour of 5.2, launched `--time noon --weather clear`, about 12 minutes, on the build current when part 0 starts (needs no new code) | nothing to judge; send the log and trace. It is the baseline for 4.1 to 4.2 |
| HF0b | RL headset | stops 1, 3, 5 and 10 only, launched with `--look-v3d13 all` | nothing to judge; gives A1 in the headset |
| DF0 | RD flat | `frame_cost.sh` once (about 10 minutes, hands off), then 5 minutes of free walking and flying | paste the printed lines; note any stutter felt |
| HF1 to HF7 | RL headset | per built part, the same tour twice in one sitting: once with the part's off switch (before), once without (after) | at the stops the part touches: does anything look different (name what), is it smoother; for part 5, fly stop 8 at full speed in both |
| DF1 | RD flat | `frame_cost.sh` after the parts, with `--quality low` too if part 7 is built | paste the lines; is `low` acceptable to look at |
| HF9 | RL headset | the tour of 5.2 at the end of the stage | the before/after session at the heavy places: confirms 4.1 to 4.4 |

## 9. Invariants

1. With every `--look-v3d15` item given, the picture at a frozen clock equals V3D-14 r22's (byte-identical at the check poses of V3D-14 T260).
2. `--hide`, `--attribute`, `--tour-run`, the spans and trace v3 change no picture and no node count when not given.
3. A tour run's poses are a function of the tour file, the run options and the frame index only.
4. No collision cell is built on the main thread after part 6 (T305).
5. Nothing is written to the world file or the source tree.

## 10. Determinism notes

Nothing reaches a world file. The tour run's poses follow the frame index, not wall time, so two machines and two runs draw the same frames in the same order; the timings differ and are measured, not compared byte for byte. The view budget of part 2, if built, decides from counts with hysteresis on the frame index, so a still view settles to one state; its picture is repeatable on one machine at a frozen clock. Thread timing may change which frame a worker's cell lands in; pictures are taken only after settling (as `--screenshot`).

## 11. Dependencies and order

1. The lead moves the art out of the repository into archives within one to two days. **No code of this stage starts before that lands.** Part 0 changes no art, so its findings stay valid across the move.
2. HF0 and DF0's free walk need no new code and may run on the current build before the art move; the tour file is data and goes in with the first code commit.
3. Part 0's tools (5.3 to 5.7), then HF0b, M2 to M8, the findings (r2) and gate F0.
4. The chosen parts in F0's order, each with its session.
5. P6-08a (table `land_mood`, schema 33) and P6-08d (the sky table) come later; this stage reads neither.

## 12. To verify (engineer, first)

| Id | Assumed |
| --- | --- |
| W110 | node visibility off removes a class from both the colour and the shadow passes in 4.7.2, and per-instance `cast_shadow` off removes it from the shadow pass only |
| W111 | `Viewport::DEBUG_DRAW_OVERDRAW` draws in the multiview path |
| W112 | `RENDERING_INFO_PIPELINE_COMPILATIONS_*` counts every compile, including those on the render thread at first draw |
| W113 | the existing option names in 5.3's third column, and whether `--cover-density 0` is accepted |
| W114 | what `viewport_get_measured_render_time_gpu` includes under OpenXR with SteamVR (5.6) |

## 13. Questions for Paul (decided 2026-12-20)

Paul answered all six on 2026-12-20: "Yes to all recommendations". So: the targets of 4 are the goal (Q-V3D-16-1; a target that needs a change to an accepted look comes back to him with its cost); the desktop is the flat-screen reference and the laptop the VR one (2); lower detail above 20 m/s is allowed (3); a vegetation budget per view at `vr` only, if part 0 shows near vegetation is the cost, with pictures first (4); a `low` level only if the desktop misses D1 or D2 after the other parts (5); the white-water look at fens is decided later on side-by-side pictures with their cost (6). The table is kept as asked.

| Id | Question | Recommendation |
| --- | --- | --- |
| Q-V3D-16-1 | The targets of 4: over the tour GPU median ≤ 4.5 ms and p95 ≤ 6.5 ms (a reserve of 2.5 ms for towns and creatures), heavy places p95 ≤ 8.5 ms, the hitch bounds J1 to J7, the desktop bounds D1 to D3 | Accept as the goal; part 0 restates them on the tour, and a target that part 0 shows to be out of reach without changing an accepted look comes back to you with the cost of each choice |
| Q-V3D-16-2 | The desktop (RTX 2080 Ti, 3440 × 1440, 60 Hz) as the flat-screen reference, and the laptop for VR | Yes: the desktop is closer to an average player's machine |
| Q-V3D-16-3 | Lower detail while flying fast (above 20 m/s: smaller cover and near radius, nearer impostors, restored within 2 s of slowing) | Yes: flying at 40 m/s is a test tool today, and the ground goes by too fast to see the difference; judged in HF5 |
| Q-V3D-16-4 | A budget per view for vegetation: dense places may show impostors nearer and slightly thinner far forest at `vr` | Yes at `vr` only, if part 0 shows near vegetation is the cost; shown at stops 6 to 8 before the headset session |
| Q-V3D-16-5 | A third quality level `low` for weaker machines | Only if the desktop misses D1 or D2 at `flat` after the other parts |
| Q-V3D-16-6 | If part 0 shows the stacked water layers dominate at the fen and fairy streams, may the white water there look slightly different (merged or less lit lower layers)? | Decide on side-by-side pictures with their cost, then in HF1 |

## Revision notes

- r1 (2026-12-20): first draft for the lead and Paul: targets as proposals, part 0 (measured tour, attribution by class, CPU spans, trace v3, the flat tour run, the desktop command), candidate parts 1 to 7, tests U478 to U486 and T301 to T310, sessions HF0 to HF9, DF0 and DF1, questions Q-V3D-16-1 to 6.
- r2 (2026-12-20): Paul's answers to Q-V3D-16-1 to 6 recorded in 13 (yes to every recommendation). No other change.
- r3 (2026-12-20): part 0 as built (viewer engineer). Where it differs from 5 and 8:
  - Trace v3 records are 116 bytes, not 112 (v2's 100 plus eight 16-bit fields). The `trace` span is timed in `frame_post_draw`, outside the main window, and added to the next record's spans; `other` is main plus trace less the named spans. The headless trace still takes its records from process frames.
  - `--hide` hides by render layer mask 0, not by visibility (visibility would stop the near tier's own bookkeeping and Terrain3D rebuilds its instancer when hidden): `terrain` is Terrain3D's `render_layers` 0, `casters-terrain` its `cast_shadows` 0, `impostors` the near tier's impostor nodes plus Terrain3D's `instancer_mode` 0 (the far cards), `sky` the background as a colour with ambient and reflected light still from the sky, `shadows` the lights' shadow switch, `sway` the wind strength 0. `bog` is the cover kinds of reeds and sedge (10 and 7); `whitewater` the ribbons, sheets, stones and springs; the near tier's shadow-only cards belong to `casters-near`, not to `near`. New nodes made while a class is hidden are hidden as they are made; placed rocks are swept every 15 frames.
  - `--attribute`'s line prints the passes as base -> without; round 0 also prints a census line per class and the run a settled line (nodes made and freed before the first step), which T302 reads. `--perf-frames n` shortens measures to n frames and waits to at most n (checks).
  - `--tour-run` counts poses by phase and frame index; the settle phase ends when the near tier, cover and node work are done (at most 900 frames), so its length depends on the machine and it is never counted. It moves the fly camera (no walk), with the collision cells streamed as in the walk. `--perf-frames` caps the still, look and fly phases. `--vsync on|off` is an option of the run (the script's `--vsync`). The weather step prints `tour run: place <n> step to <weather>`.
  - `frame_cost.sh` takes `--world FILE` and `--extra`; its default world is `seed42-1024-g<generator version>.db`, since `seed42-1024.db` under `out/perf/` is an old world (generator 0.29.0) that the current reader may refuse.
  - The part-0 checks are U478 to U484 and T301, T302 (counts only; its pictures were taken by hand under Xvfb), T303 and T308. T304 to T307, T309 and T310 belong to later parts.
- r4 (2026-12-20): after the owner's headset run (viewer engineer). `frame_cost.sh --attribute [<stops>]` (default 2,3,5,6,7,8) runs `--attribute` at each stop's pose and pitch, noon, clear, quality `vr` through the stereo proxy at 2368 x 2536, vsync off, and prints per stop the base GPU time (mean and p10), the class lines sorted by saving and the total line (README, "GPU cost by class at the expensive stops"); about an hour. It passes Godot's `--gpu-profile`, without which no pass timestamps are captured and the lines' `passes` fields read 0.00 (as they did in r3's runs). No viewer option was added: `--pitch` and the pose options already combine with `--attribute`, which turns vsync off itself. Under the stereo proxy at vsync on and 60 Hz the GPU time read about 5.9 ms at almost every stop, so it does not follow the load; the attribution runs with vsync off for that reason. The `UNMAPPED-FLAT` line under the stereo proxy now counts `interval over` at 1.5 and 2 periods of the run's own refresh when that refresh is not 90 Hz (at 60 Hz r3 counted against 16.7 ms, about 44% of frames, which said nothing); at 90 Hz or an unknown refresh it stays 16.7 and 22.2, and `own over 11.1` is unchanged (U480 updated). Shadow cost against colour cost per class is read from `casters-*` against the class line (5.3); `cover` and `bog` have no caster class.
- r5 (2026-12-21): part 1, the fixes that change no pixel, as built (viewer engineer; figures from the virtual display on the RTX 4090 Laptop, means of p10 over rounds, direction only; the real-display run is the lead's).
  - **Tools (5.3).** `--hide terrain` now hides the ground: Terrain3D's mesher keeps its own copy of the render layers from its setup, so `render_layers` 0 alone changed nothing (r4's "saves 0.00"); the preview now sets the mesh levels away and back after the change, which sets the mesher up again with the new layers. Hiding the ground uncovers the sea plane and the sky, so the class's figure is net: at the meadow (stop 1) the opaque pass falls 4.70 -> 2.98 ms but the transparent pass rises 1.14 -> 3.04. New: `--attribute-only <list>` (the measured classes; refusal `--attribute-only <v>` + the `--hide` list, and `--attribute-only needs --attribute`), and the closing `passes` line (every pass Godot names, mean over the base frames). The floor, meadow (stop 1, virtual, ms): depth pre-pass 1.36, shadows 0.58 (setup 0.10, directional 0.48), opaque 4.83 (of it the ground about 1.7), sky 0.34, depth copy 0.25, transparent 1.22 (of it the low fog's sky haze about 0.8), tonemap 0.38; resolve, volumetric fog and the compositor effects 0.00; the stereo proxy's copy to the window comes after the viewport's last stamp and is not timed by them (the gap between the stamps' sum, 9.0, and the frame's mean GPU time, about 9.0, leaves no room for more than a few tenths). The dense wood (stop 2): 1.21, 0.59, 5.52, 0.23, 0.19, 1.26, 0.25.
  - **6.4, the low fog.** At stops 1, 2, 6 and 8 the pass draws the sky's haze (`sky_haze` > 0 from the canopy mood) with no layer density; it is not empty (hidden, 30 to 35 % of the pixels change). Drawing it on the sky pixels only (triangles at the far plane under the depth test) gave pictures equal to the byte at every stop and no saving (stop 2 transparent pass 1.30 -> 1.28 ms, within noise), so the cost is not the shaded pixels; not kept. With the mist up (fen at dusk, stops 3 and 4) the pass costs 0.7 to 1.7 ms. Candidate (a look decision): fold the sky haze into the sky shader and draw the pass only while the layer has density or mist, about 0.7 to 1.0 ms at wooded stops.
  - **6.1, the white water's primitives.** The million primitives of `whitewater` at stops 6 and 7 are the stones along water (`UNMAPPED_WATER_ONLY`: sheet and ribbons 0.00 M, stones 1.01 M): one MultiMesh per 512 m tile and shape, drawn out to 512 m, each stone past its range collapsed by its shader. They are now in 64 m tiles with a range that covers every stone the shader draws (README; U489). Primitives 4.06 -> 3.26 M (stop 6), 4.17 -> 3.31 M (stop 7); base GPU at stop 6 about 0.5 ms lower. `--look-v3d15 whitewater` draws them as before (the r22 tiles).
  - **Impostor draw calls.** `UNMAPPED_COST_IMPOSTORS`: the near tier's class impostors cost nothing measurable (calls 2162 -> 2147 at stop 3); all of it is Terrain3D's far cards (2162 -> 640 calls, 3281 -> 971, saves 1.27 and 1.28 ms): Terrain3D's instancer makes one MultiMesh instance per 32 m cell, mesh and LOD, each with its own visibility range. Fewer calls need larger cells (a vendored change to `Terrain3DInstancer::CELL_SIZE`) or the far cards drawn by the preview in its own larger tiles; either moves the range cut and the hand-over from the near tier to cell-sized steps, so it is a trade, not built. Estimated saving 0.8 to 1.2 ms at stops 3, 5, 8 for 128 m cells (16 times fewer calls), with the cut 6 km out moving by up to 90 m.
  - Tests U487 (`--attribute-only`, the pass tally), U488 (`--look-v3d15`), U489 (`stone_node_range`).
- r6 (2026-12-21): part 1b, what the ground's shading spends (viewer engineer; tools only, no pixel change). `--cost-ground <list>` and `--attribute-ground <list>` (README, "part 1b") turn one part of the ground shader off at a time by text substitution in its override, or halve Terrain3D's `mesh_size`; tests U490, U491. One sweep, `--attribute-only terrain --attribute-ground all` at stops 2, 6, 7, 8, `--perf-frames 120`, four rounds each, virtual display (Xvfb on the RTX 4090 Laptop): **direction only**; single parts move by 0.3 ms run to run, so only figures of about 0.5 ms or more are read. Saves, ms (p10 median of rounds), stops 2 / 6 / 7 / 8:
  - whole ground hidden 0.96 / 1.69 / 3.75 / 1.68; `flat` (fragment shading only, vertex and raster kept) 1.76 / 2.58 / 3.51 / 3.32: nearly all of the ground's cost is its fragment shading; `mesh` (half the mesh size) 0.20 / 0.32 / 0.95 / 0.73.
  - `bilerp` (one control cell, not four) 1.07 / 1.12 / 2.04 / 1.85, the largest part: the four cells' texture sets (up to 16 anisotropic reads per projection) and the smooth-normal height reads.
  - `steep` (top-down only) 0.23 / 0.35 / 1.47 / 0.78; `steep-next` about 0; `normal-tex` -0.15 / 0.57 / 0.93 / 1.47; `second` -0.34 / -0.08 / 0.45 / 1.32; `fissures` and `relief` about 1 at stop 8 only (not confirmed by the mean, read as noise until repeated); `aniso`, `detile`, `sharpness`, `colormap`, `rock`, `seams`, `crest` at most 0.4 anywhere.
  - Screen share of the ground (pixels that change with `flat`, 1600 x 900 flat pictures): stop 2 29 %, stop 6 61 %, stop 7 43 %, stop 8 73 %. The mountain stops are dearer because the ground covers two to two and a half times the pixels and their steep faces take the side projections (two or three texture passes); stop 7's view from 21.6 m adds distant slopes in the bilinear range.
  - `colormap-once` (Terrain3D reads the colour map at a mip and then, in the bilinear branch, again at four texels, discarding the first) gives pictures equal to the byte at stops 1, 2, 3, 5, 6, 7, 8 at noon, but no measurable saving (-0.25 to 0.18 ms); not built.
  - Candidates (none built): the bilinear blend only near (`region_mip` threshold, Terrain3D's 4.0, lower, or one cell past a distance; up to 1 to 2 ms at stops 7 and 8; changes the look at range); side projections only within a range or a single pass beyond it (up to 1.5 ms at stop 7; changes the look of distant cliffs); normal textures dropped or read at a coarser mip past a distance (0.5 to 1.5 ms; changes the look, mostly lighting at range); one texture per cell past a distance (up to 1.3 ms at stop 8; changes the look); a coarser ground mesh (0.2 to 1 ms; changes the silhouette slightly). Each needs a real-display measurement and pictures for Paul before a part is chosen.
- r7 (2026-12-21): part 2a, a cheaper ground blend past a distance (viewer engineer; an option, **off by default at every quality level**; with it off the shader text is untouched and pictures are equal to the byte with 6c2b745e at stops 2 and 8). `--ground-blend-far <m>` (0 off, else 10 to 2000): past D metres from the eye the ground takes Terrain3D's one-cell path (one control cell's texture set instead of four, no control blend) through Terrain3D's own branch, so pixels past D really skip the other three cells' reads; smooth normals and the bilinear colour map are kept. From 0.75 D to D the four cells' weights fade into that cell's, so at D both paths give the same material and no line shows. `--ground-blend-far-pick dither|floor` chooses the one cell: `floor` is Terrain3D's (the floor cell; texture edges then follow the cell grid in sawtooth steps, plainly visible at 80 to 160 m on rock and grass edges), `dither` (the default) draws one of the four by a hash of the world position on a 0.25 m lattice with the bilinear weights as chances (edges keep their course as a fine speckle, fixed to the ground). `--attribute-ground-far <list>` measures each distance as a class `ground:far<D>`. Tests U492, U493; U481 extended. README, "part 2a".
  - Saves (stereo proxy 2368 x 2536, vsync off, virtual display: **direction only**; `--attribute`, 300-frame measures, p10 median of 4 rounds), ms, stops 2 / 6 / 7 / 8 / 9: D 40 -0.19 / 0.21 / 1.56 / 1.65 / 0.25; D 80 -0.12 / 0.27 / 1.50 / 1.59 / 0.16; D 160 -0.03 / -0.09 / 1.51 / 1.23 / 0.13 (floor); dither D 80 at stops 7 / 8: 1.55 / 1.52, D 160 1.54 / 1.09. Only the open mountain views (7 and 8, where most ground pixels are far) gain; the wood and the near slope (2, 6, 9) gain nothing measurable. A first sweep at 120-frame measures was too noisy to read (stop 9 -3.4 ms).
  - Differing pixels against off (1920 x 1200, quality `flat`, noon, clear; any / over 8 of 255), stops 6 / 7 / 8 / 9: floor D 40 17.0 / 28.9 / 39.1 / 12.0 and 3.4 / 5.6 / 10.8 / 3.8 %; D 80 11.8 / 28.9 / 22.2 / 8.2 and 1.8 / 5.6 / 3.8 / 2.4 %; D 160 8.3 / 24.2 / 16.9 / 5.9 and 1.1 / 4.7 / 2.9 / 1.4 %; dither D 80 10.0 / 24.5 / 18.8 / 7.1 and 1.0 / 3.2 / 2.5 / 1.4 %; D 160 6.9 / 20.8 / 14.6 / 5.2 and 0.6 / 2.5 / 1.8 / 0.8 %.
  - Walk at stop 9 (5 pictures 2 m apart, D 80): the differing share stays 6.7 to 8.2 % (dither) and 7.7 to 9.5 % (floor) and the changed area moves with the eye; no line at the band in any picture. Stills cannot show shimmer: the dither's speckle is fixed to the ground but finer than a pixel at a few hundred metres, so it may sparkle in motion; to be judged in the headset.
  - `--tour-run` (part 0) as found on the desktop run of 2026-12-20: Godot draws nothing while its window cannot draw (minimised or hidden by the window manager) and then runs its loop every 6.9 ms (its low-processor sleep); the tour went on unseen, so stop 9 kept 76 frames and stop 10's jump window held the gap (37.9 s). The tour now steps only after a drawn frame, prints `tour run: place <n>: no frame drawn ...; the tour waits` and, when drawing resumes, `drawing again after <s> s ...; the place starts again`; the stops summary adds `stop <i>: short: <n> still frames (under 300); its figures are no measure`.
- r8 (2026-12-21): part 2b, four equal control cells shaded once (viewer engineer; an option, **off by default**: pixel-identical, but no gain). `--ground-equal-cells on|off|show`: where the four control words a ground pixel blends are equal and every drawn texture has the same detiling centre in the four cells, the texture set is read once and the four bilinear weights are applied to it in Terrain3D's order with the same height-blend line, so the result is the four-cell result. Why "equal words" alone is not enough: Terrain3D detiles per control cell (`uv_center` from the cell's index, on side projections also its height), so four equal words draw four differently rotated and shifted copies of a texture; one read in their place would change the look wherever detiling is on (all ids but 0 and 13), and the height-blend sharpness (an exponent of 4 to 64 on weight plus texture weight plus height) makes the per-weight sum differ from one cell at weight 1 wherever two textures share the cell. The shortcut therefore also requires equal centres and keeps the per-weight sum. Reads keep `textureGrad` with gradients taken before any branch (as Terrain3D does), so no mip seam can follow the branch. `--attribute-ground-equal` measures it as the class `ground:equal-cells`. Tests U494, U495. README, "part 2b".
  - Pictures (1920 x 1200, `flat`, noon, clear; `--wind-time 0 --water-time 0 --precip off --fairy-motes off`), on against off at stops 1, 2, 3, 5, 6, 7, 8, 9 and 3, 4 at dusk: 0 differing pixels at every view; two off runs also 0 apart.
  - Share of ground pixels taking it (`show`, pixel count): 0.00 % at stops 1, 2, 3, 5, 6, 8; 1.06 % at 7; 0.16 % at 9. Equal words with different centres: 48 % at 1, 19 % at 5, 17 % at 7, 5 % at 9, 0 % at 2, 3, 6, 8. Most neighbouring words differ in the blend byte, which the ground, alpine, detail and water passes write per cell from continuous fractions.
  - Saves (stereo proxy 2368 x 2536, vsync off, virtual display, 4 rounds of 300 frames, p10 medians; **direction only**), stops 2 / 6 / 7 / 8 / 9: -0.10 / -0.09 / -0.03 / +0.01 / -0.00 ms. Kept as an option for a later control map with fewer distinct words (for example a blend byte quantised to a few steps, which would change the look and is not proposed here).
  - Section 4: J1's jump-window targets are reported only, by Paul's decision of 2026-12-21 (players will rarely if ever jump); hitches while walking or flying still count.
- r9 (2026-12-22): part 3, the sky haze drawn by the sky shader (viewer engineer; an option, **off by default**: `--sky-haze pass|sky`, default `pass`, which is the look as before to the pixel: 0 differing pixels against d7997ccf at all 14 views below).
  - Where the low fog's 0.4 to 0.9 ms went (stop 2, noon, stereo proxy, virtual display): with the pass drawn, `Render 3D Transparent Pass` 1.21 to 1.25 ms and `Copy Depth Texture` 0.20; hidden, 0.10 and 0.00 (no other material reads the depth texture, so Godot drops the copy). Built with `--mist off` (the same pass without the mist's march in its text) the transparent pass is 0.35 ms: about 0.85 ms of the 1.1 comes from the march being compiled into the shader although `mist_on` is false and none of it runs (the large shader's register footprint over a full-view draw), 0.25 from the plain full-view blend and 0.20 from the depth copy. The sky-only variant of r5 kept the large shader, which is consistent with its lack of saving; why fewer shaded pixels did not save is not settled.
  - `sky`: the sky shader draws the haze as the last step of `sky()`, outside the radiance pass (`!AT_CUBEMAP_PASS`), from the global `unmapped_sky_haze` (rgb the fog colour in linear, a the haze), with the pass's profile and cap (`h = a mix(SKY_HAZE_TOP, 1, exp(-max(EYEDIR.y, 0) / 0.25))`, at most `LOW_FOG_MAX_ALPHA`; the sky gets no depth fog, `fog_sky_affect` 0, so the order does not matter). A global and not a material parameter, so the sky material does not change as the haze follows the moods (a material change redraws the radiance; not measured). The low-fog pass is then drawn only while the layer has density (`MoodLook::low_fog` > 0) or the mist is near, with its sky haze 0 and its alpha times `pass_fade`, which rises from 0 over `SKY_HAZE_FADE_S` (1.5 s) whenever the pass comes back (at once after a jump). `--attribute-sky-haze` (with `--attribute`) measures the mode flipped against the run's own as the class `lowfog:sky-haze-sky` (or `-pass`). With `--look-v3d13 sky` the pass keeps the haze.
  - Saves, sky against pass (stereo proxy 2368 x 2536, vsync off, virtual display, 4 rounds of 300 frames, p10 medians; **direction only**), noon, clear, stops 2 / 3 / 5 / 6 / 7 / 8: 0.93 / 0.19 / 0.00 / 0.59 / 0.97 / 0.01 ms; dusk, stops 3 / 4: 0.14 / -0.13 (noise: the pass is drawn in both modes). At stops 3 and 5 (the mist mood) and 8 (the corrupt mood at 0.10) the layer has density, so the pass stays and nothing is saved; the full-view pass is then still paid for the march it does not run.
  - Pictures (1920 x 1200, `flat`; `--wind-time 0 --water-time 0 --precip off --fairy-motes off`; any / over 8 of 255 / max): noon stops 1, 3, 5, 6, 7, 8, 9 at most 4.6 % / 0 % / 1; stop 2 9.8 % / 0.12 % / 16; stop 2 looking up 35 deg (canopy, sky) 22.7 % / 0 % / 1; dusk stops 3, 4 at most 6.3 % / 0 % / 2; stop 1 at dawn, overcast, storm at most 1.3 % / 0 % / 1. The one visible change: at stop 2 a band of far sea just under the horizon (rows 647 to 678 of 1200) is no longer hazed and reads slightly bluer (up to 16 of 255). That sea is a transparent surface drawn over sky pixels (depth at the far plane); the pass, drawn after it, hazed it, the sky shader draws under it. Likewise anything transparent seen against the sky (rain streaks, motes, whitewater) is no longer hazed. The haze on the ground (Godot's depth fog), the sky's far-sea blend and the low fog layer are unchanged.
  - Mist rising at the fen (stop 3, 12:00 to 18:00 in six pictures): sky against pass at most 2 of 255 in every picture; there the mist mood keeps the pass drawn all day, so it never comes and goes. The fade covers places where it does (no picture can show a fade; unit test U496 holds its steps).
  - Candidate (not built): draw the pass without the march while no mist is near (the `--mist off` text; about 0.6 to 0.85 ms at stops 3, 5 and 8 at noon), as a second material warmed at open.
  - Tests U496 (values, fade), U497 (shader text). README, "part 3".
- r10 (2026-12-22): part 4, the low-fog pass without the mist's march while no mist is near (viewer engineer; **on by default**, the same pixels: `--low-fog-lite on|off`, default `on`).
  - A second material holds the pass's text without the march (`low_fog_shader_code()`). It is drawn instead of the full one while the march's `mist_on` is false or `terrain::mist_clear` holds: every cell of the 11 x 11 round the head's cell (`MIST_CLEAR_CELLS` 5) has max(bog f_bog, evil f_evil, water f_water) (1000 - fairy) M_w at most `MIST_CLEAR_LIMIT` (m <= 1 per mille; the march's `mist_seg` returns 0 for m <= 2 per mille). It is decided per frame from the window, factors and weather the march reads in that frame. The march samples within `MIST_RANGE_M` plus half a coarse interval (|dir.x| or |dir.z| >= 0.6 where those planes weigh) of the eye. With the texture's linear filter (one 16 m cell) and the head's offset in its cell (half a cell), that is under 4 cells, so the full material is drawn before any mist can reach a pixel. Both materials are made together. The lite one warms with the full one at world open (r22 (C)), drawn with `max_alpha` 0, so a switch compiles nothing. The mist's uniforms (and its summed drift) are updated every frame whichever is drawn. `--sky-haze sky` patches both. `--attribute-low-fog-lite` measures the option flipped (class `lowfog:lite-on` or `-off`).
  - Pixels, on against off: 0 differing pixels at 1920 x 1200 `flat` at noon stops 2, 3, 5, 6 and 8, dusk stops 3 and 4, and with `--sky-haze sky` noon stops 2 and 8 and dusk stop 4 (lite drawn at noon stops 2, 6 and 8). A sequence of 12 pictures 24 m apart toward stop 5 (from cell 262 870, heading 54, noon) switched from lite to full between pictures 2 and 3, with 0 differing pixels in all 12.
  - Saves (lite on against off, stereo proxy, virtual display, 4 rounds of 300 frames, p10 medians; **direction only**), noon, stops 2 / 3 / 5 / 6 / 7 / 8: frame 1.07 / -0.15 / 0.03 / 0.56 / -0.03 / 1.65 ms, transparent pass 0.99 / 0.00 / 0.00 / 0.84 / 0.25 / 0.56 ms. At stops 3 and 5 mist is within reach, so the full material is drawn. Unit tests U498 and U499.
- r11 (2026-12-22): part 5, two options made the default (viewer engineer). **Decision (Paul, 2026-12-22**, after a headset tour with `--ground-blend-far 80 --sky-haze sky`: "generally I'd say that the changes are fine, really not much if any significant loss in visual quality"): `--sky-haze` defaults to `sky` (`pass` switches back) and `--ground-blend-far` to 80 m with the `dither` pick (`0` switches it off), in every quality level and view, flat and VR. `--low-fog-lite` stays on; nothing else changes.
  - Savings measured on the real display (the laptop, stereo proxy, 2026-12-22): ground blend at 80 m 0.61 / 0.57 ms at stops 7 / 8, 0.20 ms at stop 6; sky haze 0.28 / 0.30 / 0.29 ms at stops 2 / 6 / 7 on top of `--low-fog-lite`; `--low-fog-lite` 0.57 / 0.52 / 0.17 / 0.33 ms at stops 2 / 6 / 7 / 8.
  - Pixels (1920 x 1200 `flat`, noon, stops 2, 6 and 8): `--sky-haze pass --ground-blend-far 0` against the build before r11 with no option, and the new default against the build before r11 with `--ground-blend-far 80 --sky-haze sky`: 0 differing pixels in all six pairs.
  - Measuring after the flip: `--attribute-sky-haze` measures the flip against the run's own (class `lowfog:sky-haze-pass` by default); `--attribute-ground-far` accepts `0`, the far blend off, as the class `ground:far-off`. Check T186 expects the pass's `sky_haze` at 0 while the sky shader draws the haze. Unit tests U492 and U496 hold the defaults. README, "part 5".
- r12 (2026-12-22): part 6, the tour jump's heading in VR and the fairy stream's cost (viewer engineer). **No new drawing option was built: no switchable candidate reached 0.3 ms at stop 5 on the virtual display.** Two candidates made of existing options are put to Paul with pictures; the largest item found needs a decision.
  - **Tour jump (VR).** In the headset of 2026-12-22 the head did not face a stop's heading after a jump (stop 5 wanted 54, the head faced 249; other stops off by 20 to 85 deg): the jump turned the origin to the heading whatever way the player stood in the room. Now `tour_start_state` (`vr_move.*`, no Godot types) turns the origin by `tour_origin_yaw` so that the head's own level facing (`walk_direction` of its axes) lands on the stop's heading; the pitch stays the player's, the head stays over the place. The start pose, "back to the start" and the flat tour are unchanged. Unit test U500 (wrap-around, the head turned any way, looking straight down); check T311 (the stereo proxy's test path with the head's pose turned 195 deg by the test hook `UNMAPPED_VR_TEST_HEAD_YAW`: the `vr: tour N/M` lines give the places' headings). **Not tested in a headset.**
  - **Measuring tool `--attribute-names`** (with `--attribute`): nodes by name as classes `name:<label>` (`<label>=<root>:<glob>[+...]`, roots near, boulders, cover, water; `*` any run, `#` digits), and a `kinds` census of the roots at the settle (nodes, instances, triangles, and those within their visibility range). Unit test U501.
  - **Stop 5, costly view** (`--at 278 859 --heading 50 --pitch -25 --above 4.0`, noon, clear, stereo proxy 2368 x 2536, quality `vr`, virtual display on the laptop's RTX 4090; 4 rounds of 300 frames, p10 medians; **times are direction only**, primitives and calls exact). Base 10.9 ms, 10.38 M primitives, 3,172 calls; passes opaque 5.9, transparent 1.65, shadow 0.97 ms.

    | class | saves ms | primitives M | calls |
    | --- | --- | --- | --- |
    | near (plant models) | 1.30 | 10.38 -> 1.81 | 3,172 -> 2,667 |
    | impostors | 1.10 (1.33 for Terrain3D's far cards alone, 0.0 for the near tier's cards) | -> 9.76 | -> 940 |
    | shadows | 0.65 (pass 0.97 -> 0) | -> 6.99 | -> 2,950 |
    | whitewater | 0.30 (transparent pass 1.67 -> 0.76) | -> 10.35 | -> 3,158 |
    | terrain | 0.29 | -> 9.86 | -> 3,110 |
    | water | 0.20 | -> 10.27 | -> 3,099 |
    | motes | 0.14 | same | -> 3,171 |
    | cover, markers, casters-near | 0.10, 0.09, 0.09 (casters-near: shadow pass 0.96 -> 0.43, 3.1 M) | | |
    | rocks, bog, lowfog, sky, precip, sway, casters-rocks, casters-terrain | within +-0.1 | | |

    Inside the classes. Near: LOD 0 alone -0.01 ms (4.6 M primitives, 258 calls), LOD 1 alone 0.03 ms (4.0 M, 246 calls), LOD 2 and up 0.12, shadow cards 0.12: the halves save nothing alone and 1.3 ms together, so the cost is the pixels the plants cover, not their triangles. The census: silver birch (slot 17) holds 5.7 M of the 8.2 M model triangles in range, its LOD 1 (about 6,000 triangles) 4.3 M. White water: the stream ribbons are all of it (transparent pass 1.66 -> 0.76); the white sheet 0 (not stacked here), stones 0. Shader substitutions: the ribbons' foam 0.30 ms of the transparent pass, the flow normals 0.11; the frame moved by under 0.1 ms in both. Water tiles 0, cover LOD 0 0.05, LOD 1 0, boulders 0.
  - **Candidates measured as whole runs** (base p10 of a run; stops 3 and 4 at the tour's poses and pitches):

    | candidate | stop 5 | stop 3 | stop 4 |
    | --- | --- | --- | --- |
    | default | 10.85, 10.91 ms; 10.38 M; 3,172 calls | 10.64; 3.79 M; 2,167 | 8.46; 2.73 M; 2,196 |
    | `--lod-scale 350 --impostor-scale 600` (plants by distance: models to 90 m, LOD 0 nearer) | -0.09 to -0.15 ms; 6.48 M; 2,969 | -0.24; 2.83 M; 2,039 | -0.29; 2.00 M; 2,108 |
    | `--far-end 2000` (far cards to 2 km, `vr` has 4 km) | -0.20 to -0.26; 10.00 M; 1,505 | -0.76; 3.41 M; 981 | -0.64; 2.27 M; 959 |
    | `--far-end 1000` | -0.13 to -0.19; 9.90 M; 1,145 | | |
    | `--hide whitewater` (reference) | -0.06 to -0.12 | -0.04 | 0.00 |

    Neither candidate reaches 0.3 ms at stop 5, so no flag was built for them; they are existing options and change no default.
  - **Ruled out.** A cap on near plants by distance or count (6.2): 3.9 M fewer primitives move the frame by 0.1 ms here. Cheaper or merged lower water layers (6.1): the sheet and tiles cost nothing at stop 5, the ribbons' foam and flow under 0.1 ms of the frame. Shadows of near plants: 0.09 ms. Motes: 0.14 ms.
  - **The largest item, and it needs a decision:** Terrain3D's instancer draws the far tree cards in 32 m cells (`CELL_SIZE`, a constant of the vendored source): 2,219 draw calls for 0.57 M primitives at stop 5, 1.1 to 1.3 ms when hidden, and the near tier already draws its own cards out to its radius. Reducing it needs either our own far-card tiles (larger MultiMeshes, outside Terrain3D) or a change to the vendored instancer; both are outside this part.
  - **The virtual display cannot rank small items at this stop.** Its frame time stays at 10.8 to 10.9 ms while 3.9 M primitives or the whole white water come and go, and the pass times move against each other (white water hidden: transparent -0.9, opaque +0.5 ms). The headset's 13 to 14.6 ms against 9.8 ms looking away is not reproduced. The candidates need a run on the real display (README, "part 6").
  - Pictures (1920 x 1200, quality `vr` since the candidates are set against its values; `--wind-time 0 --water-time 0 --precip off --fairy-motes off`; off left, on right; differing pixels any / over 8 of 255): `pair-plants-stop3.png` 2.78 % / 0.97 %, `-stop4` 2.65 % / 0.65 %, `-stop5` 21.75 % / 6.77 % (the birch crowns' LOD); `pair-farend-stop3.png` 0.00 % (max 2), `-stop4` 0.37 % / 0.01 %, `-stop5` 0 pixels, `-stop7` (the ridge from the air) 0 pixels. These views hold little land past 2 km; a far view from a height is not among them. The default: this build against part 5's pictures at stops 2, 6 and 8 (`flat`): 0 differing pixels.
- r13 (2026-12-22): part 7, a set of options for a headset trial and a toggle (viewer engineer). **Off by default; the default pictures at stops 2 and 8 (`flat`) and 5 (`vr`) equal part 6's to the pixel.** Asked by Paul after the real-display figures (shadows 1.5 ms at stop 5, 0.8 ms of it the near plants' casting; `--lod-scale 350 --impostor-scale 600` 0.8 ms): plants by distance, small plants casting only near, and shadows ending nearer, together, switchable in the headset.
  - **`--small-plant-shadows <m>`** (0 to 500, 0 as before). Small plants are the shrubs and stumps under 2 m (slots 6 juniper, 7 low shrub, 14 dwarf pine, 15 snowberry, 22 stump; `small_plant_slot`); the broadleaf bush and the lilac are large bushes. Ground cover never casts. The range is per LOD 0 tile of 32 m (the only casting node of a small plant): a tile casts while the viewer is within `<m>` in plan of its square, and stops beyond `<m>` + 2 m; so every small plant within `<m>` casts and none beyond `<m>` + 47 m. The switch is the node's cast setting (`small_shadows_frame`), no rebuild.
  - **`--shadow-distance`** existed (8.2). Alone it scales the first split with the distance. `--vr-lean` sets `QualityOverrides::keep_split1_m`: the first split keeps the level's metres (`shadow_split1_keep`: 50 per mille of 400 m becomes 80 of 250 m, 20 m both), so the near split's texel, and with it the crawl of V3D-14 6.13, is as now; the far split's texel is finer. The fade is Godot's last tenth of the range.
  - **`--vr-lean`**: `--lod-scale 350 --impostor-scale 600 --small-plant-shadows 20 --shadow-distance 250`, each overridden by an option after it. The values are the ones asked; 20 m does nothing at `vr` (below).
  - **The toggle** is the **right trigger** (the left X asked for is the time of day; the right trigger and grip were free): `VrEvents::lean_step`, `TerrainPreview::lean_set`. All four parts switch live with no rebuild and no restart: two light parameters; the shaders' two LOD globals with the live near and cover nodes' visibility ranges set again (`node_range`, `rerange_frame`: at most 256 changed nodes a frame, nodes before shaders when a scale grows); the tiles' cast setting. The light's roll (V3D-14 6.13) is kept. Pictures after a live switch equal a run started that way: 0 differing pixels (on; on then off; off from a `--vr-lean` start; stop 5). The switch: 1.4 ms and 0.5 ms of the main thread at 8,900 to 9,700 near nodes. A node's range is now made when the node is made (not when its cell is attached), from the same arithmetic. **Not tested in a headset.**
  - **Counts** (virtual display, stereo proxy 2368 x 2536, `vr`, noon, clear, the tour's poses; times are left to the real display; shadow pass = the frame less the frame with `--hide shadows`):

    | stop | frame calls, primitives | shadow pass calls, primitives |
    | --- | --- | --- |
    | 5 default | 3,283, 10.51 M | 222, 3.39 M |
    | 5 `--vr-lean` | 3,076, 6.58 M | 136, 1.53 M |
    | 5 plants by distance alone | 3,080, 6.60 M | 140, 1.55 M |
    | 5 `--small-plant-shadows 20` alone (and 1) | 3,283, 10.51 M (3,281, 10.50 M) | 222, 3.39 M (220, 3.38 M) |
    | 5 shadows to 250 m alone | 3,279, 10.48 M | 218, 3.36 M |
    | 3 default / lean | 2,167, 3.79 M / 2,030, 2.78 M | 156, 1.03 M / 99, 0.56 M |
    | 6 default / lean | 2,040, 3.26 M / 2,014, 2.70 M | 146, 0.93 M / 144, 0.80 M |
    | 8 default / lean | 3,170, 4.42 M / 3,103, 3.49 M | 102, 0.46 M / 93, 0.44 M |

  - **Finding.** The set's whole effect on the counts is the plants by distance, in the shadow pass too: at `vr` plants cast from LOD 0 only (`--veg-shadows cards`), so the LOD scale is what sets how far tree shadows are cast (20 m; 14 m at 350). Small plants hold about a thousand of the shadow pass's 3.39 M triangles at stop 5 and their LOD 0 ends at 15 m already; past 20 m only ground and rock cast, so 250 m against 400 m takes 4 calls. The near plants' 0.8 ms of shadow casting on the real display is the trees' LOD 0 meshes (the silver birch at stop 5), which 6.3 did not name. A cheaper tree caster (the LOD 1 mesh or the class card within 20 m) is the candidate that follows; it changes the look of the shadows next to the player and is Paul's to choose.
  - **Walking** (VR test path under Xvfb, 210 m at 6 m/s from stop 5): main thread median 0.1, p95 0.4 ms by default; 0.2 and 0.5 ms with `--small-plant-shadows 20` and the set switched on and off on the way (11 tiles switched in 10 frames).
  - Pictures (1920 x 1200 `vr`, default left, `--vr-lean` right; any / over 8): `pair-lean-stop3.png` 2.78 % / 0.97 %, `-stop5` 35.29 % / 7.19 %, `-stop6` 6.90 % / 0.58 %, `-stop8` 5.66 % / 2.13 %, `-stop7` 9.69 % / 5.59 % (shore trees 90 to 150 m away as cards; no shadow edge at 250 m is visible) in `~/.cache/the-unmapped/out/v3d16/part7/`. Unit tests U502 to U504, check T312.
- r14 (2026-12-22): part 8, LOD 1 of trees and derived dead trees keeps LOD 0's trunk and main limbs (viewer engineer; 6.8). Paul in the headset: the trunk "shifts 2 feet" at the switch. Cause in the prepared models (`prep_pack.py`: each LOD stood on its own lowest vertices, up to 1.69 m apart; derived dead trees pruned per LOD), none in the viewer. `prep_pack.py` `lod1_wood`, `align_lod1`, `reduce_keeping_wood` and `--glb-only`; `measure_lod_shift.py`, `lod_override.py`; LOD 1 budgets of slots 0, 24 and 26 raised to 7,200, 3,000 and 2,200. 36 glb files rebuilt, kept outside the repository until the lead publishes a new vegetation archive; no default picture changes until then.
- r15 (2026-12-23): part 9 as built (viewer engineer), 6.9: the LOD study (`UNMAPPED_LOD_STUDY`; unit tests U505 to U509); LOD 1's cards chosen from LOD 0's and enlarged to LOD 0's cover; the card's side picture from one side with the crown's shading; the manifest keys `lod1_shade` and `card_shade`; the bushes and lilacs aligned. Misses recorded in 6.9: the dead trees' LOD 1, card cover of 22 models, the card luminance of the pines and dead trees (a calibration step that was not repeated). No default changed.
- r16 (2026-12-23): part 9b as built (viewer engineer), 6.9: a tube of the leaf material (the birches' trunk foot) is no card; a derived dead tree's LOD 1 is all of LOD 0's wood (LOD 1 budget 5,400 for slots 24 to 28, 4,000 for slots 19 and 20; unit test U510); the card's opacity set to a measured cover (`impostor_cover`, `impostor_thin`) and its side chosen for it; the card shades of the pines and dead trees measured. LOD 1 triangles +15.1 % over the rebuilt models. Misses recorded in 6.9. No default changed.
- r17 (2026-12-23): part 10 (viewer engineer). Paul accepted `--vr-lean` in the headset on 2026-12-23, so **the set of r13 is the start of quality `vr` in a headset run and under the stereo proxy**: without `--vr-lean [on|off]` such a run starts as if `--vr-lean` stood before every other option (the options `--lod-scale`, `--impostor-scale`, `--shadow-distance` and `--small-plant-shadows` override its values; the first split keeps the level's metres). `--vr-lean off` starts with the level's own values; `--vr-lean` and `--vr-lean on` as before; the last one given holds. The right trigger switches between the two sets as in r13. Unchanged: quality `flat`, and quality `vr` on the flat screen without the stereo proxy. A change of quality to `flat` while running puts a default set aside and brings it back with `vr`. Check T312 (start state, off then on at the pulls, `--vr-lean off`). "Default" in the tables of r12 to r16 is now `--vr-lean off`. Also in part 10, no viewer code: the repository's vegetation manifest describes the models of 6.8 and 6.9 and the pin file names vegetation archive version 2.
