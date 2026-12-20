# V3D-15 Walking on the flat screen

Status: **r10 (16.9: running off a rock into the next in VR, the view's lag held to a step, T293; 16.10: the position readout; placement builds only the nearest cells; Paul's second headset run of 2026-12-19); r9 (16.8: falling into rocks in VR, three causes found and fixed, T292; Paul's headset run of 2026-12-19); r8 (15.5a: the tour text's time by its length, both views; Paul's headset run of the weather build, 2026-12-18); r7 (16.5a: pulling back out of a solid never moves the rig, the VR jump's arc to the landing frame; Paul's second headset run of 2026-12-18); r6 (16.5 to 16.7: the head pushed back out of solids in VR, the jump in VR, the stems of every tree block, the mist's march; Paul's headset run of 2026-12-18); r5 (section 16: stumps and logs to stand on, thin wood passable, collision in VR; Paul's run of 2026-12-18, the track lead's design for VR); r4 as built (15.12); r3 as built (Paul's run of 2026-12-17, section 15); r2 as built (below); r1 approved by the track lead 2026-12-17; Paul agreed to all five recommendations of section 14 the same day.** Fifteenth stage of the 3D terrain viewer track, on top of V3D-14 parts 0 to 2 (branch `v3d/14-atmosphere`); built before V3D-14's wind part on Paul's word. "V3D-11 n" refers to `docs/specs/v3d-11-vr-viewer.md`.

**r2 (as built, viewer engineer, 2026-12-17).** Built as written, with these readings and departures:
- **Check runs.** A `--walk` run refuses `--check` (7), so T250 to T253 run in a `--check` run with the check-only option `--walk-check` (`terrain_check_walk.cpp`), from the start of the run (`--at-forest` on the check's 1024 world). T253's budget is enforced in release builds only; a debug build prints it. T251 compares instance origins (owner within 0.05 m) of the blocking trees drawn by the near tier (and placeholder picks) over the 5 x 5 cells round the start with the trees that have circles, since a multi-stem tree's circles are offset from its origin.
- **Which runs walk.** The walk is on in interactive flat runs only: not with `--vr` (also its fallback, so VR keeps the bare letter keys), scripted runs (`--screenshot`, `--shot-sequence`, `--check`, `--bench`), `--perf`, `--replay`, `--picture-diff` or the foot report. Scripted pictures keep V3D-14's key line (`HUD_KEYS_V3D14`; W1: a scripted `--screenshot` without `--hud off` shows it), so no existing picture changes.
- **Take-off.** In the air the view's offset from the feet decays with the view lag instead of being cut to the feet (5 step 6), so a jump or a step off a ledge starts without a jolt; the jump's apex is still 1.24 m (exact ballistic step at any dt).
- **Fly to walk.** The carried horizontal speed is clamped to the sprint speed, so leaving fast flight does not slide on at flying speed.
- **Crags.** Small crag pieces are not built at all (they never block), as 6.1.
- **Dense woods.** On the test world's dense wood (880 660) and the huge evil trees (551 678), W held alone on a fixed heading makes 24 % and 32 % of the straight distance on the worst of eight headings, against 85 % to 98 % elsewhere: walking head-on into a trunk stops, as in Minecraft, and a wedge between trunks holds. T250's 60 % is checked at the check world's forest start, where it passes.
- Measured (release, test world): the query costs 0.0003 ms mean and 0.002 ms at most a frame; the 3 x 3 build at a placement 1.3 ms; the largest per-frame vertical eye step on the same paths 0.025 m against the old floor's 1.46 m (dense wood), 0.020 m against 1.57 m (check world).

**r3 (as built, viewer engineer, 2026-12-17): Paul's first run.** Section 15 gives the eight points, what caused each and what was built; sections 4 to 11 still read as r2 where 15 does not change them.

**Why.** Paul now uses the 3D preview on the flat screen (2026-12-15: "too fast movement and I had some trouble with it"; 2026-12-17: "lets use minecraft style controls"; bumps "up or down" walking over uneven ground, not seen in VR; "I can still walk right through" trees and rocks; also full screen and a picture key).

**No world change.** Nothing under `worldgen/`, `tools/worldgen-cli/`, `game/data/` or the schema changes; no new art, no new dependency; C++ only. Owner: viewer engineer. **VR is unchanged** (section 9) until r5, which adds collision in VR (16.3).

## 1. Purpose

Give the flat viewer two modes, **walk** (gravity, jump, ground following that is smooth, collision with trunks and rocks) and **fly** (no collision, level flight as Minecraft's creative mode), on Minecraft's keys; put the keys that reload the world or change the look behind Alt; add full screen, a picture key and a short help line.

## 2. Parts

| Area | Files | Contents |
| --- | --- | --- |
| movement core (plain C++, `unmapped_terrain_core`) | `gdext/src/terrain/flat_walk.hpp`, `.cpp` (new) | keys to wish, walk and fly step, jump, gravity, ground following, view smoothing, double taps (4, 5) |
| collision core (plain C++) | `gdext/src/terrain/walk_collide.hpp`, `.cpp` (new) | obstacle shapes, cell lists, `resolve`, `nearest_free` (6) |
| scene | `gdext/src/terrain/terrain_preview_walk.cpp` (new); `terrain_preview.cpp` (`_process`'s interactive branch, `_unhandled_input`, options) | applying the step, the collision cell builder (6.4), F keys, Alt keys, picture, lines (3, 7, 8) |
| shared | `terrain_preview_near.cpp` (`compute_slot_v9`'s per-candidate choice factored into `near_pick`, 6.4); `vegetation.hpp`, `.cpp` (`stem_feet` gains an optional per-stem point count); `terrain_data.hpp` (`HUD_KEYS`, new `HUD_ALT_KEYS`); `terrain_preview_vr.cpp` (`tour_step_flat`, the shot line's prefix) | |
| tests | `gdext/tests/flat_walk_test.cpp`, `walk_collide_test.cpp` (U380 to U396); `gdext/src/terrain/terrain_check_walk.cpp` (T250 to T255) | 11 |

`fly_state.{hpp,cpp}` (`step`, `SPEEDS`, `GROUND_MARGIN`) and `TerrainPreview::floor_ground` stay as they are: the bench flight, `--perf`, the scripted phases and the check still use them.

## 3. The cause of the bumps (from the code)

The interactive flat camera is `FlyState` moved by `terrain::step` (`fly_state.cpp`): it moves along the **view direction** (`fy = sin(pitch)`), then clamps `y` up to `floor_ground(X, Z) + GROUND_MARGIN`, where `floor_ground` reads `ground_top` = `ground_clamp`, **the largest of the four field vertices around the point**. So:

1. The floor is **constant over each field square** (4 m at the default ground detail, 2 m with `--ground-detail 2`) and **jumps at every square edge** by about slope × spacing (on a 0.3 slope at 4 m: 1.2 m in one frame). These are the bumps.
2. It is **not the drawn ground**: it stands up to a square's corner spread above it (the defect V3D-11 headset feedback 1 removed from VR by moving the rig to `ground_drawn`).
3. The clamp pushes **up only**, with no gravity and no smoothing: going downhill the camera flies straight on (or along the view's pitch) until a lower step floor catches it; its height also depends on where one looks.

VR reads `ground_drawn` (continuous) with `VR_GROUND_TAU` smoothing (`vr_move.cpp follow_ground`), which is why Paul did not see it there.

## 4. Keys (flat, interactive runs only)

| Input | Walk | Fly |
| --- | --- | --- |
| W A S D | walk, level, by heading | fly **level** by heading whatever the pitch (Minecraft) |
| mouse; arrow keys | look (unchanged: 0.15°/px; arrows 90°/s yaw, 60°/s pitch) | same |
| Space | jump (on the ground) | up, held |
| Space twice within `TAP_S` | to fly (the first press jumped) | to walk (fall) |
| Shift held | sneak | down; reaching the ground with Shift held: to walk (Minecraft) |
| Ctrl held, or W twice within `TAP_S` | sprint (forward only; ends when W is released, on Shift, or when blocked) | fly speed × `FLY_SPRINT` |
| E, Q | nothing | up, down (kept aliases of Space and Shift) |
| wheel, `-`, `=` | fly speed step (applies when flying); status `fly speed <v> m/s` | same |
| B, Shift+B; N, Shift+N; Y, Shift+Y | tour (unchanged meaning); marker jump (switches to fly); time of day (unchanged: it reloads nothing and a tour needs it) | same |
| F1 or H | hide or show every text (HUD, status, help) | same |
| F2 | save a picture (8.3) | same |
| F3 | details HUD on or off (8.2) | same |
| F11 | full screen on or off (`DisplayServer::window_set_mode` FULLSCREEN / WINDOWED) | same |
| Esc | frees the mouse (click captures, unchanged) | same |
| right button held, left click | pick (unchanged) | same |
| **Alt + letter** | R start, T trees, G ground, J detail, K textures, L light, V models, C cover, F fog, X corruption, P quality, O water, I moods, M markers | same |

**Modifier choice: Alt.** Every key that reloads the world or changes the look (and R, which moves you to the start) needs Alt; bare letters are movement, travel and the time of day only. A bare press of one of those letters does nothing but show `view keys need Alt: Alt+<letter> <name>` for 3 s. Alt+F-keys are never used (the desktop owns them). The handler reads `InputEventKey::is_alt_pressed()`; Ctrl and Shift are ignored for this test, so Alt with Ctrl held while sprinting still works.

**Help line** (`HUD_KEYS`, replaced): `WASD move, mouse look, Space jump (twice: fly; flying: up), Shift sneak (flying: down), Ctrl or W twice sprint, wheel fly speed, B tour, N marker, Y time of day, F1 or H text, F2 picture, F3 details, F11 full screen, Esc frees the mouse`. `HUD_ALT_KEYS` (a second line under it, always shown with it: Paul, 2026-12-17, wants the text to name the Alt keys): `Alt+ R start, T trees, G ground, J detail, K textures, L light, V models, C cover, F fog, X corruption, P quality, O water, I moods, M markers`.

## 5. Movement core (`flat_walk`)

Viewer-side doubles; nothing reaches a world file. `support(x, z) = swim_support(ground_drawn(field, x, z), water_level_at(x, z), eye)` (`water.hpp`, as the VR rig): feet on the drawn ground, on the bed in shallow water, and in deep water the eye `SWIM_EYE_M` above the surface (deep water is waded at walking speed; no swimming).

| Name | Value | Name | Value |
| --- | --- | --- | --- |
| `WALK_MPS`, `SPRINT_MPS`, `SNEAK_MPS` | 4.3, 5.6, 1.3 | `EYE_M`, `SNEAK_EYE_M` | 1.7 (= `VR_FALLBACK_EYE`), 1.4 |
| `GRAVITY` | 32 m/s² | `JUMP_MPS` | 8.9 (apex 1.24 m) |
| `FALL_MAX_MPS` | 78 | `H_TAU_GROUND`, `H_TAU_AIR` | 0.05 s, 0.30 s |
| `STEP_UP_M` | 0.6 | `STICK_DROP_M`, `STICK_SLOPE` | 0.05, 1.5 (56°) |
| `VIEW_TAU` | 0.05 s | `VIEW_MAX_BELOW`, `VIEW_MAX_ABOVE` | 0.35 m, 1.0 m |
| `EYE_TAU` | 0.08 s | `DT_MAX` | 0.05 s |
| `SUBSTEP_M` | 0.25 | `TAP_S` | 0.30 s (press edge to press edge) |
| `FLY_SPEEDS` | 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000 m/s | `FLY_DEFAULT`, `FLY_SPRINT` | 10 m/s, × 2 |
| `PLAYER_R` | 0.3 m | `EYE_MIN_ABOVE` | 0.3 m |

State: feet `(x, f, z)`, horizontal velocity `(vx, vz)`, `vy`, `on_ground`, mode, heading, pitch, sprint latch, tap clocks, filter stages `s1`, `s2`, eye offset `e`. Let `k(τ) = 1 − exp(−dt/τ)`; `dt = min(frame delta, DT_MAX)`.

**Walk step, in this order:**

1. Look: heading += yaw (wrapped to [0, 360)), pitch = clamp(pitch + Δ, −89, 89). Pitch never tilts movement.
2. Edges: Space press: if the last Space press was within `TAP_S`, toggle mode (to fly: `vy = 0`) and stop; else if `on_ground`, `vy = JUMP_MPS`, `on_ground = false`. W press within `TAP_S` of the last W press sets the sprint latch.
3. Wish: `f = (sin h, −cos h)`, `r = (cos h, sin h)`; `w = forward·f + right·r`, normalised when not zero. Speed: sneak if Shift, else sprint if (Ctrl or latch) and forward > 0, else walk. Target `t = w × speed`; `(vx, vz) ← t + ((vx, vz) − t)·exp(−dt/τ)`, τ = `H_TAU_GROUND` on the ground else `H_TAU_AIR`.
4. Horizontal move `d = (vx, vz)·dt` in `n = ceil(|d| / SUBSTEP_M)` equal substeps; each substep `p → resolve(p, p + d/n, f)` (6.3). A substep that `resolve` shortens by more than half clears the sprint latch.
5. Vertical: `s = support(x, z)`. Airborne: `vy = max(vy − GRAVITY·dt, −FALL_MAX_MPS)`, `f += vy·dt`; if `f ≤ s`: `f = s`, `vy = 0`, `on_ground = true`. On the ground: if `s ≥ f`, `f = s` (step-up; `resolve` has kept the rise within `STEP_UP_M`); else if `f − s ≤ STICK_DROP_M + STICK_SLOPE·|d|`, `f = s` (ground sticking: slopes down to 56° are walked, not flown off); else `on_ground = false` (a fall).
6. View (the smoothing): on the ground, `s1 += (f − s1)·k(VIEW_TAU)`, `s2 += (s1 − s2)·k(VIEW_TAU)`, then `s2 = clamp(s2, f − VIEW_MAX_BELOW, f + VIEW_MAX_ABOVE)`; airborne, `s1 = s2 = f` (a jump and a fall are seen as they are; landing is continuous since the filter starts at the feet). `e += (target − e)·k(EYE_TAU)`, target `SNEAK_EYE_M` while sneaking else `EYE_M`. Camera `y = max(s2 + e, ground_drawn + EYE_MIN_ABOVE)`.
7. x and z are clamped to `16 n − 1` m in magnitude (the map, as `step`'s bound).

**Fly step.** Look as 1; Space edges as 2 (a double tap goes to walk, `on_ground = false`). Horizontal velocity = `w × v` at once (no inertia), `v` = the current `FLY_SPEEDS` entry × (`FLY_SPRINT` with Ctrl or latch); vertical `(Space or E − Shift or Q) × v`. Feet `f` clamped to [`support`, `MAX_ALTITUDE` − `EYE_M`]; when Shift (or Q) is held and `f` reaches `support`, mode becomes walk. Camera `y = f + EYE_M`; no smoothing, no collision.

**Why this is smooth.** The feet follow `ground_drawn`, which is continuous; on a triangulated surface its slope changes at triangle edges, so the feet's vertical speed steps by Δv = speed × Δslope. Two cascaded first-order lags of τ turn a speed step Δv into a peak vertical acceleration of **Δv / (e·τ)** (at t = τ), with no overshoot for a monotone input; the lag at a steady climb is 2τ × climb rate (0.2 m at 2 m/s, inside `VIEW_MAX_BELOW`). The filter uses `k(τ)` per stage, so it is frame-rate independent to first order (U394 bounds the rest).

**Mode changes and placements** (the start, Alt+R, B and N): a placement resets `s1 = s2 = f`, `e = EYE_M`, velocity 0, latch off. Walk placements put `f = support` and then apply `nearest_free` (6.3).

**Start mode.** The default start stays **fly** (V3D-01's start pose), at `FLY_DEFAULT`. Walk at the start with `--walk`, or with `--above a` where `a ≤ 2.2` m. A tour stop without `--above`, or with `above ≤ 2.2`, is a **walk** stop (feet on `support`, eye `EYE_M`, pitch 0); higher stops are fly stops as now (eye at `above`, pitch −20). Alt+R returns to the start's mode. N (marker jump) places as now and sets fly.

## 6. Collision (walk mode, flat screen only)

### 6.1 What blocks

| Thing | Blocks | Shape |
| --- | --- | --- |
| trees and snags (kinds 0, 1, 4) the scene draws | yes | one circle per stem (6.4) |
| shrubs (2), reeds (3), cover (grass, ferns, stones, branches), low branches | no | |
| settled boulders with `d ≥ 0.8` m | yes | `BoulderFootprint` (16 radii, `rock_footprint.hpp`) |
| crag pieces of class large or medium whose top (`origin.y + basis[4]`) stands `≥ STEP_UP_M` above `piece.ground` | yes | base rectangle (`fx, fz, ux, uz, hu, hv`) |
| small crag pieces, smaller boulders, low slabs | no | |
| steep ground | only where a substep rises more than `STEP_UP_M` above the feet (6.3): about 67° and steeper on foot; a jump climbs up to about 1.8 m | |
| deep water | no (waded on `swim_support`, 5) | |

Collision follows what is drawn: hidden trees (Alt+T), `--no-trees`, `--no-boulders`, `--no-crags` and the placeholder looks give no trunks, boulders or rock of that kind. Fly mode passes through everything. `--no-collide` turns collision off in walk mode (diagnosis).

### 6.2 Shapes and cells

A shape is a circle `(cx, cz, r)`, a footprint `(x, z, r[16])` (radius between direction centres linear, as `footprint_covers`) or a rectangle. `inside(S, q)`: q within S widened by `PLAYER_R`. `push_out(S, q)`: circle and footprint radially from the centre to the widened outline plus 1 mm (q at the centre: towards −Z); rectangle along the axis of least penetration. Obstacles are kept per **collision cell**, the 16 m terrain cell: a cell's list holds every blocking shape whose bounding circle, widened by `PLAYER_R + 0.5` m, meets the cell's square, in the builder's order (trees, then boulders, then crags, each in placement order). A query at any point reads only that point's cell (a substep moves at most 0.28 m, inside the 0.5 m margin).

### 6.3 `resolve` and `nearest_free`

```
resolve(p, q, f):                       // p: start of the substep, q: wanted end, f: feet height
  for c in [q, larger-axis-only move, other-axis-only move]:   // the axis tries give sliding along walls
    repeat 4: for S in cell(c).list in order: if inside(S, c): c = push_out(S, c)
    if no S inside(S, c) and support(c) − f ≤ STEP_UP_M: return c
  if p is free: return p                // stop rather than end inside
  return nearest_free(p)                // started inside (late cell, placement): get out
nearest_free(p): for k = 1..80 (0.25 m rings, to 20 m), for 16 directions from north clockwise:
  the first point free of every shape with support − support(p) ≤ STEP_UP_M; none: p and the line of 8.1
```

So a free start of a substep gives a free end (never inside, never stuck: moving away is always free), walking into a trunk slides round it, a wedge stops without jitter, and no horizontal correction changes `f` other than through 5 step 5 (never under the ground).

### 6.4 Where the shapes come from: a query over the placement data (chosen)

The builder recomputes, for one collision cell, the keyed placement the near tier draws, with the same functions: `place_candidates` over terrain cells x − 1 to x + 1, y − 1 to y + 1 (an instance lies within 8 m of its own cell); for each candidate the per-candidate choice of `compute_slot_v9`, factored into one function `near_pick` that both call so they cannot drift (`species_pick_capped`, the variant, `RealModelSet::clear_branches`; not drawn: no shape); the final variant's **stem circles** placed by `instance_floats`' transform (yaw, scale, origin; Y ignored). Stem circles are made once per variant at model load into a plain table `TrunkCircles` (model space, scale 1): per stem (`stem_feet`'s new per-stem counts) centre = mean of its foot points, radius = `trunk_r` when above 0, else 0.6 × the median distance of its foot points from that centre, clamped to [0.08, 0.6] m. Placeholder kinds and paths other than V3D-09's: one circle at the origin of radius `TREE_ROCK_MARGIN_M[kind]` × scale. Boulders: `place_boulders` over x − 1 to x + 1, settled and with `boulder_footprint` as `RockIndex` does. Crags: `CragIndex(set, small, x, y, x + 1, y + 1)`.

Cells are built by `WorkerThreadPool` tasks (inputs immutable, as near tasks; at most two at a time) for the 5 × 5 cells round the player, kept in a cache of 64 cells (least recently used dropped). At a placement or entering walk mode the 3 × 3 cells round the feet are built on the main thread before `nearest_free`; a substep that needs a cell not yet built builds it on the main thread and counts it `late`. The cache is emptied when the world, ground (Alt+G, Alt+J) or models (Alt+V) change.

**Why not Godot physics bodies.** (1) The near tier keeps only GPU buffers, not instance lists (`NearResult`), so bodies would need this same per-cell recomputation anyway, plus thousands of `StaticBody3D` nodes made on the main thread when 256 m near cells attach: the hitches the near tier was built to avoid. (2) A `CharacterBody3D` needs a terrain shape (Terrain3D's collision or a `HeightMapShape3D`) whose triangles must match `ground_drawn`, and runs on the physics tick, not the frame. (3) A plain query is unit-testable without Godot. (4) Design section 8 puts "character body, collision" in the shared core: the reusable part is the obstacle list per cell; the game's later character body can query it directly or make a few static shapes from it round the player.

## 7. Options and scripted runs

| Option | Meaning |
| --- | --- |
| `--walk` | start in walk mode |
| `--fullscreen` | start full screen |
| `--shot-dir <dir>` | F2's folder; default `<root>/out/vr/shots` with `<root>` = `$UNMAPPED_BUILD_ROOT`, else `~/.cache/the-unmapped` (the folder `vr_view.sh` passes to `--vr-shot-dir`) |
| `--no-collide` | walk without collision |
| `--speed <v>` | gains 2 and 5; sets the interactive fly speed; a value also in `SPEEDS` sets `start_.speed_index` as before |

`--walk`, `--fullscreen`, `--shot-dir` and `--no-collide` are refused (`TerrainPreview: <option> cannot be combined with <other>`, the run continues without it) with `--vr`, `--perf`, `--perf-frames`, `--bench`, `--screenshot`, `--shot-sequence`, `--check`, `--replay` and `--picture-diff`. Those runs take the branches of `_process` before the interactive one, which this stage does not touch: their lines, pictures and timings stay as before (T254). The engineer confirms whether any scripted picture shows the HUD's key line (W1); if one does, scripted runs keep the old text as `HUD_KEYS_V3D14`.

## 8. Lines, HUD and picture

### 8.1 Lines (printed after `TerrainPreview: `)

- `walk: walking` / `walk: flying` on each mode change (also 2 s on screen).
- `walk: moved <d> m out of a <tree|boulder|rock>` after `nearest_free`; `walk: no free place within 20 m` when none.
- On exit of an interactive run: `walk: <a> s walking, <b> s flying; cells <n> built (main thread <m>, late <l>), build median <c>, max <d> ms; query mean <e>, max <f> ms` (the budget measure, 10).

### 8.2 HUD

F3 off (the default in interactive runs): one line, `<walk|fly> <speed> m/s, cell <cx> <cy>, <time>`, then `HUD_KEYS` and `HUD_ALT_KEYS`. F3 on: the HUD of V3D-14 (`hud_line` and the rest), `HUD_KEYS` and `HUD_ALT_KEYS`. Non-interactive runs start with details on, so their HUD is as before. `--hud on|off` keeps its meaning; F1 or H hides everything until pressed again.

### 8.3 Picture (F2)

Same folder rule (7) and file names as the VR Y button (`vr_shot_file_name`, the run's count), the window's view as shown (text included unless F1 hid it), taken after `frame_post_draw` and written on a worker thread as `vr_shot_*` does; at most one a second. Line: `shot <file>: eye <x> <y> <z> m, cell <cx> <cy>, heading <h>, pitch <p>; return with --at <cx> <cy> --heading <h> --above <a> --pitch <p>` (`vr_shot_line` with a prefix argument; `vr: ` for VR as before). On screen 3 s: `picture saved: <file name>`.

## 9. VR

No change in behaviour: `vr_process`, `vr_step`, the VR options, refusals and the mirror window's key handling (bare letters as before) are untouched; the new keys act only when `vr_active_` is false. **Later, collision in VR** would call the same `resolve` on the head's horizontal position after `vr_step`'s stick move and move the origin by the correction; walking in the room cannot be pushed back, so the usual rule is to block only stick movement and fade the view while the head is inside an obstacle; it needs the builder running in `--vr` (where the `vr` quality draws the same candidates), a choice of what a head inside a trunk sees, and a headset session.

## 10. Budget

Main thread, per frame, movement and collision together: **at most 0.2 ms** (queries and step; mean ≤ 0.05 ms) measured over T250, cell builds on workers excluded; a main-thread build of 3 × 3 cells at a placement at most 15 ms (it coincides with the near tier's refill). No GPU cost: nothing is drawn.

## 11. Tests

### 11.1 Unit tests (`gdext-terrain-tests`, no Godot)

| Id | Test |
| --- | --- |
| U380 | keys to wish: WASD level at pitch ±80 in both modes; E, Q only in fly; arrows; diagonals not faster |
| U381 | speeds: 4.3, 5.6 (Ctrl, and W twice at 0.29 s but not 0.31 s; latch ends on W release, Shift, a blocked substep), 1.3; fly list, wheel saturating at 2 and 2000, default 10, × 2 |
| U382 | Space: one press jumps; two within 0.30 s toggle, at 0.31 s not; in fly, Shift down to the ground gives walk |
| U383 | jump apex 1.24 ± 0.02 m on a plane at dt 1/30, 1/60, 1/144; fall speed capped at 78; dt clamp |
| U384 | smoothing: at rest eye = support + 1.7 within 1 mm; crossing a slope kink 0 → 0.5 at 4.3 m/s, peak \|a_y\| ≤ 1.1 × Δv/(e·τ) and no overshoot; on a 4 m field of random corner heights (keyed test data) the camera's y has no frame-to-frame jump above speed × dt × max slope + 1 mm; the old `step` on the same path shows its steps (documented contrast) |
| U385 | descents: a 0.8 slope stays on the ground every frame; a 2.0 slope leaves and lands; a 3 m ledge falls under gravity |
| U386 | step-up and walls: a 0.5 m rise in a substep is walked, 0.7 m refused on foot and climbed from a jump; a diagonal into a wall keeps the along-wall component |
| U387 | water: shallow water on the bed; deep water eye `SWIM_EYE_M` above the surface |
| U388 | shapes: `inside` and `push_out` for circle, footprint and rectangle; after a push the distance is ≥ radius + 0.3 m |
| U389 | `resolve`: into a trunk at every 5° of incidence never ends inside; at 45° keeps ≥ 50 % of the speed round it; wedged between two trunks 0.5 m apart the position is constant for 60 frames and backing out works |
| U390 | never stuck: 10,000 keyed random frames in a random obstacle field: a free start gives a free end; a start inside is out within one frame |
| U391 | `nearest_free`: ring and direction order, 20 m limit, none → unchanged with the flag |
| U392 | cells: an obstacle at a cell corner is in each cell it reaches; a query anywhere in a cell sees every shape within 0.3 + 0.5 m |
| U393 | blocking rule of 6.1: kinds 0, 1, 4 yes, 2, 3 no; boulder 0.79 no, 0.80 yes; crag small never, medium at 0.59 m no, 0.60 m yes |
| U394 | frame-rate independence: the same path at dt 1/30 and 1/240 gives camera y within 2 cm throughout |
| U395 | `TrunkCircles`: a two-stem model gives two circles; `trunk_r` 0 uses the median rule; yaw and scale applied |
| U396 | options and placements: 7's options and refusals; `--above 2.2` walks, 2.3 flies; tour stop modes; the flat shot line text |

### 11.2 Terrain check (`gdext-terrain-check`, Xvfb, no picture judged)

| Id | Check |
| --- | --- |
| T250 | 1024 check world, `--walk --at-forest`: the scene's real walk (field, water, obstacles) driven by a check hook at dt 1/60 for 15 s along each of 8 headings, no jumps: vertical acceleration p99 ≤ 6 m/s², max ≤ 20 m/s²; eye ≥ drawn ground + 1.2 m; no frame inside a blocking shape; progress ≥ 60 % of the straight distance per heading. Prints the same figures for the old fly camera on the same path (information) |
| T251 | the shapes match what is drawn: for the near cells round the forest start, every blocking tree model in the near result has a stem circle within 0.05 m of its origin, and no circle lacks a drawn tree |
| T252 | placements: an `--at` cell whose centre is in a trunk or boulder starts outside it with the `moved` line; a tour file with walk and fly stops gives the right modes |
| T253 | budget of 10 over T250's run: query mean ≤ 0.05 ms, max ≤ 0.2 ms; main-thread 3 × 3 build ≤ 15 ms |
| T254 | scripted runs unchanged: the existing checks pass untouched; `--screenshot` pictures of the check worlds byte-identical to the base commit's (hashes taken before the change) |
| T255 | `--vr` with `--walk`, `--fullscreen`, `--shot-dir`, `--no-collide`: refused; T106 and T107 pass unchanged |

### 11.3 For Paul (one flat session; pass or a note per line)

P1 walking, sprint and sneak speeds and the jump feel right; P2 no bumps walking over uneven ground and down slopes; P3 trunks and boulders stop you and you slide round them, never stuck; P4 the fly default (10 m/s) and the wheel's steps; P5 Alt keys and F1, F2, F3, F11 work and are not hit by accident; P6 the help line is short and right.

No golden hash: nothing reaches a world file.

## 12. Determinism

Nothing reaches a world file. Obstacles come from the keyed placement, so they are the same in every run and on every machine; movement uses the frame's delta and is not repeatable, and need not be; the unit tests drive the cores with fixed inputs.

## 13. To verify (engineer)

W1 whether a scripted picture shows the key line (7). W2 Alt+letter, F1 to F3 and F11 reach Godot on KDE Wayland and X11 (a desktop shortcut on any of them is reported, not worked round). W3 `window_set_mode` FULLSCREEN on Wayland keeps the mouse capture. W4 `RealModelSet::clear_branches` is safe on a worker (near tasks already call it).

## 14. Questions to Paul (decided 2026-12-17: every recommendation accepted)

| Id | Question | Recommendation |
| --- | --- | --- |
| Q-V3D-15-1 | The look and reload keys: Alt + letter, or Minecraft's own F3 + letter (awkward where F-keys need Fn)? | Alt + letter |
| Q-V3D-15-2 | Steep ground: walkable up to about 67° (the step-up rule), or a wall from 45°? | 67° by the step-up rule; fly for cliffs |
| Q-V3D-15-3 | Eye height 1.7 m (as VR's fallback and the tour) or Minecraft's 1.62 m? | 1.7 m |
| Q-V3D-15-4 | Flying down to the ground with Shift turns into walking, as in Minecraft? | yes |
| Q-V3D-15-5 | Collision in VR (stick movement blocked, the view fades in a trunk) as a later stage, after this one is tried? | yes, later (9) |

For the lead: a `proposals.md` entry that the flat rig's movement and collision core of design section 8 starts here as viewer code (6.4's reasoning), and rows for 14 in `docs/questions-for-paul.md`.

## 15. r3: Paul's first run (2026-12-17)

Paul's points, the cause found and what was built. Pictures he took: `out/vr/shots/20261217-144*.png`.

**15.1 Into trunks and boulders (point 1).** Cause: the flat camera's near plane was 1 m (V3D-01's `camera_->set_near(1.0f)`), so anything nearer than 1 m was cut whatever the collision did; VR uses 0.05 m. Built: walk runs and `--walk-check` runs set the near plane to `WALK_NEAR_M` 0.05 m (scripted runs keep 1 m, so no scripted picture changes). The body is a vertical cylinder from the feet to the head (`Body`: feet `f`, `climb`, `head` = the higher of eye and camera plus `BODY_TOP_M` 0.3, radius `r`); its radius is `walk_clearance(near, vfov, aspect)`: the distance from the eye to a corner of the near plane plus `CLEAR_MARGIN_M` 0.2, at least `CLEAR_MIN_M` 0.30 and at most `BODY_R_MAX_M` 0.5 (0.300 m at 70 degrees, 16:9). Trees are the drawn bark, not circles: `tree_profile` cuts LOD 0's bark triangles into slabs of 0.25 m (model space), samples each slab's section every 0.03 m, groups the points into pieces (8-connected cells of 0.15 m) and keeps the convex hull of each piece, padded 0.02 m; `place_tree_body` carries each hull through the instance's full 3 x 4 transform (lean, mirror, per-axis scale) and pads it by the slab's lean across its height. A slab blocks where it overlaps the body above `f + KNEE_M` 0.5 (roots and flares below the knee are walked over; a flare that reaches higher blocks). Convex hulls, not the 16-direction star outlines first tried: a star over-covers an elongated section next to its corners by up to 1.2 m, which stopped the walker 1.38 m short of a rock.

**15.2 Rocks to stand on (point 2).** Every boulder of 0.35 m or more and every large and medium crag piece is a rock solid (`RockBody`): the model's points (decimated to about 0.16 m as placed: `ROCK_POINT_CELLS`, per size) above the ground, hulls of what stands above each 0.1 m level (each the hull of its own points and the level above it), and a height grid of the top (bins of a tenth of the rock's reach, 0.06 to 0.2 m; empty bins take their neighbours' mean). A rock blocks what stands above `f + climb` (`climb` 0.6 m on the ground, in the air the larger of 0.25 m and 0.6 m above the feet's last height on the ground), and its top is ground: `feet_support` is the higher of the ground support and every rock's top. On foot a rock higher than a step over the plain ground is walked up only where no steeper than `ROCK_SLOPE_MAX` 1 (45 degrees), so a walker does not creep up a steep side a substep at a time; a smooth low dome is walked over. Movement: a move cut short by a solid keeps only the speed it made (as Minecraft; pressed against a rock and jumping, the body rises and comes onto the top instead of flying past it), and in the air speed grows towards the wish with `H_TAU_AIR_GAIN` 0.1 s (momentum still fades with 0.3 s). A body that moves down into a branch or an overhang is moved out as from a placement (only when the place it moves to is free). Jump: `JUMP_MPS` 9.8, apex 1.50 m, gravity unchanged.

**15.3 Speeds (point 3).** Sprint 8.5 m/s, walk 4.3, sneak 1.3. Substeps stay `SUBSTEP_M`; U421 sprints into a trunk from 36 headings at 20 and 144 frames a second without entering it.

**15.4 The lake (point 4).** Cause of the straight cut 0.4 m ahead: the 1 m near plane (15.1) cut the water surface where it came nearer than the plane, and the bed showed below it; no other cause was found, and the same cut showed on any surface within 1 m (trunks, boulders). Built: the near plane of 15.1. The flat eye over deep water: `flat_wade_support(ground, level)`, a smooth (C1) maximum of the ground and `level + FLAT_EYE_ABOVE_WATER_M - EYE_M` (eye 1.0 m above the surface) with a blend of `FLAT_WADE_BLEND_M` 0.3 m, so wading turns into the deep-water height without a kink. VR keeps its own value.

**15.5 Tour text (point 5).** B's stop number and label (`n/N label`) are shown large (font 44, outline 14, VR's panel colours), centred, from a sixth of the view's height down, for `TOUR_TEXT_SECONDS` 8 s (r8: by length, below) and then faded over 1.5 s; shown whatever F1, H or `--hud off` say. Only walk runs and `--walk-check` make the label; scripted pictures never show it.

**15.5a r8 (Paul's headset run of 2026-12-18: the long tour titles went before he could read them).** The tour text's time in view, the flat view's text and VR's floating panel alike (VR's was 4 s): 8 s, plus 0.4 s for each word of the shown text (`n/N label`, the stop number counting as a word) beyond 12, at most 30 s (`tour_text_seconds`, `vr_move.hpp`); the flat text then fades over 1.5 s as before. It is shown again, for its full time, at every arrival at a stop, the same stop included (B forward or held back). T284 reads the time of its text (8 s for its short labels).

**15.6 Texts while walking (point 6).** With texts shown, an interactive walk or flight shows only the status line, the two key lines and timed messages; the load and status list comes with F3. The "Open world..." button is hidden while the mouse is captured.

**15.7 Timing (point 7).** Cause of a possible hitch: a walk frame that met a cell not yet built built it on the main thread (a 3 x 3 block at about 1 to 18 ms). Built: an interactive walk never builds on the main thread. Cells are built on workers ahead of the walker (and while flying within 64 m of the ground); a frame whose feet are within 1 m of an unbuilt cell holds (no horizontal move, `WalkWorld::hold`, the feet stay) until it is there. A placement builds its 3 x 3 cells in one pass (`walk_build_block`); only the bodies that can reach the block are built (neighbour cells are read for what reaches in). Checks build synchronously.

**15.8 The dark conifer (point 8).** At 574 245 the small conifer 2 to 4 m behind the birch stems is slot 14, dwarf pine (`wl_pine_shrub`, the WOODLAND "Pine shrubs" model `pineshrub01`, kind 2 shrub), variant 0, drawn as a model at LOD 0 (shrubs: LOD 0 to 30 m). It is dark because its foliage atlas is dark: the manifest's mean leaf colour (`crown_rgb`) is 0.057, 0.054, 0.028 (linear), browner and darker than any other conifer's (fir 0.048, 0.088, 0.024); its flat, cut-off look is the model's own crossed cards and bare tip. Not a one-line mistake: left for the art pass.

**15.9 Options.** `--walk-script <file>` (a `--walk` run only; ignored with a line otherwise): the run's keys come from a file of steps (`keys <frames> <keys>`, `wait <frames>`, `turn <deg>`, `pitch <deg>`, `aim tree|rock [n]` (turn to the n-th nearest tree, at its part at eye height, or rock), `press tree|rock [n]` (the same, then walk into it until stopped), `shot`, `tour`, `quit`), for pictures taken as a player would (`parse_walk_script`, U430). `--walk-check` also prints the vegetation within 9 m of the start and the nearest obstacles (T285, diagnosis only).

**15.10 Tests.** Unit (`gdext-terrain-tests`, `gdext/tests/walk_r3_test.cpp`): U420 `walk_clearance`; U421 the speeds and apex, sprint into a trunk; U422 convex outlines hold every point and push clear; U423 tree slabs against mesh triangles (a leaning, forked, flared trunk, mirrored too: the eye at least 0.30 m from every triangle, stopped at most 0.6 m short); U424 standing on a boulder (blocked, jumped onto, on its drawn top, across and off, a low rock walked over, a smooth dome walked up); U425 a jump onto a 1.6 m column, not onto a 2.0 m one; U426 the eye over deep water; U427 a held frame; U428 a branch stops a jump, roots do not block; U429 rock levels; U430 `--walk-script`. U381 and U383 take the new sprint and apex. Terrain check (`--walk-check`, after T250 to T253): T280 the near plane and radius, then 8 trees and up to 4 rocks within 32 m walked into from 16 directions (every other sprinting): the eye's least distance to the drawn triangles at least 0.30 m and at most a tenth of the stopped runs more than 0.6 m short; T281 jumps onto rocks 0.8 to 1.6 m above the take-off from 8 directions, the player turning to the rock until the jump: at least half land on top, feet within 0.15 m of the drawn surface; T282 never onto a rock 2.2 m above the ground all round; T283 the eye over 3 m of water at least 1.0 m above it; T284 the tour text with the texts hidden (font, 8 s, gone after the fade, the next stop's text). T253's budget holds as before.

**15.11 The grey plane in the evil wood (Paul's run of 2026-12-17).** At 551 678 (X 623.7, Z 2657.4) a flat untextured grey plane with a straight horizon lay just under the eye. Cause: not water (no inland level, pool or ribbon within 50 m; the ground there is a settlement pad, flat at 158.08 m) but the marker models: the ruins, towns and sites of V3D-05 were not solids, so the walker stood inside a ruin's stub (`RUIN_STONE`, 1 to 2.5 m high) with the eye 3 cm over its top; `--no-markers` removes the plane. Built: every box of a marker model that stands on the ground (houses, stubs, ruin rings, city walls, posts, a mine's platform), in tiles of at most `MARKER_SOLID_TILE_M` 4 m, and every mound (ellipsoid) is a rock solid as 15.2 (`marker_solids`, `ObstacleWhat::marker`, "moved out of a marker model"): a stub up to 0.6 m is stepped onto, a higher one blocks, any is stood on; roofs and raised boxes are left out (they stand on a box or above the head). Solid only while the models are shown (Alt+M rebuilds the cells). Water is unchanged: a walk run's summary now also prints the eye's least height over drawn water (inland, sea or a stream ribbon's surface; engineer's aid). Tests: U431 (five marker kinds on flat ground, placed at their parts and walked into from 16 directions: the eye never inside a part and at least 0.30 m from the model's triangles); T286 (the same on the nearest settlement or ruin of the check world, an info line when it has none).

**15.12 r4: the fall through a crag (Paul's run of 2026-12-17, pictures 02 to 04).** At 477 454 Paul stood on the ground (feet 217.75 m) at the edge of a medium crag piece (block form, 11.4 m, at X −564.3 Z −933.0) and walked 6.5 m on, into the drawn body of its neighbour (whaleback, 11.2 m, at −568.3 −932.6) whose drawn top there is 215.5 m over ground at 213.8 m. Cause: the crag shader displaces every vertex by a keyed noise in unit space (5.0b item 3, `var_amp` 0.07): about 0.13 of the piece's size, so up to 1.5 m on an 11 m piece, and the rock solids were built from the undisplaced prototype; there the undisplaced mesh does not reach the point at all, so the walker stood on the ground inside the drawn rock. Two further faults made it worse: a crag's vertices lie metres apart as placed, so the top's height grid (bins of 0.06 to 0.2 m filled from vertices, gaps from their neighbours twice) was mostly empty or interpolated through ridges, and the prototype's points decimated at a tenth of the unit box gave hulls that fell short of the drawn rim by up to a metre. Built: `crag_displace` and `crag_hash` (`crags.hpp`), the shader's displacement in float as the shader computes it (U433), applied to a crag's points and triangles before its transform; `rock_body(points, cx, cz, ground, tris)` keeps the drawn triangles (not vertical, not wholly buried; local floats in buckets of a twelfth of the reach, at least 0.25 m) and `rock_top` is then the highest triangle over the point (exact; no hull test, the shape's bounding circle reaches the farthest triangle vertex); crags keep every vertex for the hulls (`CRAG_POINT_CELL` 1e-4); boulders also get their triangles. Marker solids are unchanged (boxes, no triangles). An escape out of a rock after a step down (15.7's r3 rule) now also sets the feet on the place escaped to: onto a higher top, never under it, down onto a lower one within the ground sticking, else a fall (before, the feet could stay 0.85 m over a lower place for one frame, seen by T287 in the 1024 check world). Tests: U432 (a ridge of eight triangles: the vertices alone miss its top, the triangles give it exactly; stood on and walked off from 8 headings, never under the surface, at most 0.1 m over it, off on the ground); T287 (`--walk-check`, also alone with `--walk-check-rocks`, `--walk-probe X Z` puts the rock at that point first): 30 rocks within 48 m of the start, crag pieces and boulders alternately, each stood on at its highest point and walked off in 8 directions, the feet compared with the drawn triangles each frame. At Paul's place (`--at 477 454 --walk-probe -563.8 -933.2`; 27 crag pieces, 3 boulders): before, feet inside the drawn rock in 3,382 frames, at most 1.67 m; after, in 0 frames, and at most 0.09 m above the drawn surface standing on a rock; every rock walked off. Main-thread cells (Paul's log, 122 of 670): every placement (start, R, a tour stop, a view key) builds its 3 x 3 block on the main thread in one pass (15.7), 9 cells each; the 18.4 ms maximum is such a block, on the frame of a jump, which reloads the view anyway; an interactive walk still never builds on the main thread.

## 16. r5: stumps, thin wood and collision in VR (Paul's run of 2026-12-18)

Paul's points (pictures `out/vr/shots/20261218-082434-03.png`, `-082527-04.png`, evil wood at 551 678) and the track lead's design for VR. Sections 6 and 15 still hold where 16 does not change them.

### 16.1 Stumps and logs to stand on

Cause: a stump (slot 22) and the snags (slots 8 and 9: lying trunks) were built as trees (15.1): slabs of their bark that block only above the knee, with no top to stand on. A jump took the feet over the stump, the feet came down on the plain ground under it, the slabs then held the body and the escape of 15.2 (a body that moves down into a branch is moved out) put it beside the stump.

Rule: a tree, snag, dead tree or stump model whose bark (LOD 0) stands at most `LOW_WOOD_MAX_M` 2.5 m high as placed (the model's bark height times the instance's vertical column length) is **low wood**: a rock solid of 15.2 and 15.12 (`rock_body` of its bark's vertices, decimated to `WOOD_POINT_CELL_M` 0.04 m in model space, and its bark triangles, so the top is the drawn mesh exactly), `ObstacleWhat::wood` ("moved out of a stump or log"). It is stepped onto up to `STEP_UP_M`, jumped onto, stood on and walked across, and blocks above `f + climb` like a rock. Taller models keep the slabs of 15.1 with 16.2's rule. A low-wood model also keeps its bark triangles for the walk's checks (`VariantModel::wood_points`, `wood_tris`).

**Landing on a rim** (flat walk, as built): a fall whose new height puts the body inside a solid with a drawn top (a rock or low wood: never a tree's slabs) lands on it instead of taking the escape of 15.2: the feet go to the solid's highest drawn top under the body (its centre and 16 points at half and the whole radius) that is at most `AIR_CLIMB_M` above where the frame's fall began, when the body is free there; else to the lowest free height down to the fall (found to 1 cm). Event `rim_landed`. This was the remaining cause of "thrown off the side": falling beside a stump's higher cut rim, the air climb no longer covered the rim and the escape pushed the body out sideways.

### 16.2 Thin wood does not block

Rule (as built; a first rule of parts and hull widths failed U435, since a branch joined to the trunk inside a slab merged into the trunk's piece):
- **Thickness per triangle** (`bark_diameters`): for each LOD 0 bark triangle, rays from its centroid into the wood (against its winding normal, and four more tilted about 19 degrees round it) to the first other bark triangle, at most `BARK_RAY_MAX_M` 2.0 m (a grid of `BARK_RAY_CELL_M` 0.1 m cells, marched by half a cell; Moller-Trumbore, two-sided); the triangle's diameter is the median of the hits when at least 3 of 5 hit, else the same along the normal (a mesh wound the other way), else 0 (open or single-sided bark: never blocks). A tube of diameter d gives d within a few per cent, upright or slanted; the triangles of a branch joint give the branch's diameter, not the trunk's.
- **Levels.** The profile's sampled bark points (15.1) carry their triangle's diameter. For each of `THICK_LEVELS` 18 levels, `thick_level_m(k)` = 0.03 m times 2^(k/3) (0.03 to about 1.5 m), the slabs of 15.1 are built again from the points of diameter at least that level only (`TreeProfile::thick`; `slabs` keeps all wood).
- **A placed tree** uses the level nearest below `THICK_WOOD_M` 0.25 m divided by the instance's larger horizontal column length (`tree_slabs_for`): its blocking wood is bark at least about 0.25 m thick as placed (within one level step, about 26 %). A slab without such wood is left out. So trunks and limbs of 0.25 m or more stop the walker; twigs, thin branches and thin stems pass, seen passing through (accepted). The r3 clearance (the eye 0.30 m from drawn triangles) is checked against blocking wood only (`walk_mesh_triangles` gives a tree's triangles of at least the placed level; `--walk-check` keeps `walk_tri_diam` per model). This holds for every tree species, living or dead; `walk_check_rules(low_wood, min_thick)` switches 16.1 and 16.2 off for the checks' before and after.

### 16.3 Collision in VR

Design (the track lead, 2026-12-18):
- The same collision world as the flat walk (trees with 16.2, rocks, marker models, low wood), built by the same cell builder on worker threads round the head (5 x 5 cells, cache 64); a placement (the start, the first focus, B back to the start, a tour stop) builds its 3 x 3 block on the main thread as in 15.7; while moving nothing is built on the main thread: when a cell within 1 m of the head is not built yet, stick movement waits (`hold`).
- **Stick movement on foot** is resolved against it at the body's position (the head's ground point) with `resolve` of 6.3 in substeps of `SUBSTEP_M`: stop and slide. A penetration of at most `VR_TOUCH_M` 0.02 m is touching, not inside (resolve leaves a few mm, which its next call moves out of, as in the flat walk); without it a body touching a trunk stuck to it. Body radius `VR_BODY_R_M` 0.25 m (the VR near plane is 0.05 m, so the flat walk's 0.30 m clearance is not needed; a little smaller is more comfortable among trunks); its top is the head plus `BODY_TOP_M`.
- **Placement** (the start, the first focus, B back to the start, a tour stop) puts the head at the nearest free place (`nearest_free`, as the flat walk's placement; printed `vr: placed N m from the start, out of a solid`). After it:
- **Physical head movement** (room scale, leaning) *(r5; replaced by 16.5)* is never blocked or pushed back: the stick's displacement is measured from the head's place after the room movement (the head under last frame's origin), and only it is corrected. With the head physically inside a solid (deeper than `VR_TOUCH_M`), a stick substep is taken when it does not lead deeper (the push needed to leave every holding shape does not grow), so the way out is always open.
- **Height.** The logical feet are the highest of the ground support (`wade_ground`, unchanged: `SWIM_EYE_M` in deep water) and every solid's drawn top at most `STEP_UP_M` above the feet's last height (`feet_support_below`); higher tops block (no jump in VR). The view rises by the **lift** (feet minus ground), smoothed: a first-order lag of `VR_STEP_TAU` 0.10 s with its speed limited to `VR_STEP_UP_MPS` 2.0 m/s up and `VR_STEP_DOWN_MPS` 3.0 m/s down (a 0.6 m step takes about 0.35 s; a drop of 1.5 m off a log or rock is a smooth descent of about 0.6 s, not a fall). The plain ground keeps V3D-11's `follow_ground`.
- **Flying** passes through everything (as flat flying). Entering fly mode keeps the view's height; leaving it (right A) puts the feet on the highest drawn top at most `STEP_UP_M` above the feet's height in flight (so landing on a rock or stump leaves you standing on it), as a cut, as before.
- `--no-collide` turns VR collision off (it is no longer refused with `--vr`); the VR run's exit line `vr: collision: ...` gives frames, metres moved, the largest lift, frames blocked, frames with the head inside a solid, cells built (main thread, late), holds and the per-frame cost (mean and max; budget well under 0.1 ms).
- Core: `vr_walk.hpp` (`VrWalk`, `vr_walk_step`, `vr_walk_place`), plain C++, unit-tested without Godot; the scene (`terrain_preview_vr.cpp`) supplies the collision world and the test hook `UNMAPPED_VR_TEST_STICK=<from>,<to>,<x>,<y>[;...]` (the left stick held in those frames, stereo proxy only; with it the run also counts the frames whose head ends a step inside a solid, prints the first, and a trace line every 40 frames). A tour stop in VR now also updates the atmosphere at once (`atmosphere_after_jump`, as the flat tour): before, its status line came from the next frame's place update.

### 16.4 Tests

Unit (`gdext/tests/walk_r5_test.cpp`): U434 `bark_diameters` of tubes (upright and slanted) and of a trunk-branch joint, and the levels; U435 a tree with a trunk and thin and heavy branches: thin wood passed, trunk and heavy limb block, at scales 0.7 and 2; U436 low wood: a stump of triangles stood on, jumped onto and walked across, feet within 0.1 m of the drawn top; the 2.5 m rule; U437 `vr_walk_step`: blocked by a trunk, slides at 45 degrees, steps onto a 0.4 m rock with the smoothed lift (no frame step above the rate), not onto a 0.9 m one, a head physically inside a trunk is not moved and may leave, flying is free and landing on a rock stands on it, `--no-collide` (no world) leaves V3D-11's step unchanged. Terrain check (`--walk-check`; T288 also alone with `--walk-check-wood`): T288 at least 10 stumps and logs round the start: each jumped onto from 8 directions and walked across, feet within 0.1 m of the drawn top, never thrown off the side; T289 20 dead or evil and 20 living trees: the blocking pieces per tree before and after 16.2 (printed), each tree walked into at its trunk from 8 directions (stopped, the eye at least 0.30 m from blocking wood), and where a tree has thin wood only at body height, walked through it; T290 (cmake, stereo proxy, the 1024 check world with the walk check's looks): (a) the stick into a 0.73 m stump 3 m north (above the 0.6 m step), then north-east: blocked, then slid round it (a trunk on the walk check's looks was not found on a straight line from a fixed start; trunks are covered by U437 and T289), the head never inside a solid after a step, no cell built on the main thread while moving, the cost a frame under 0.1 ms; (b) onto a 0.37 m stump 3 m north: the lift reaches at least 0.2 m; (c) `--no-collide`: `vr: collision: off (--no-collide)`. The flat walk's U423 places its test tree with all wood (its stems are under 0.25 m).

## 16.5 r6: the head pushed back, and the jump in VR (Paul's headset run of 2026-12-18)

Paul: "Sometimes collision stopped me before I clipped into the tree, other times it did not ... if the player tries to lean into something that would cause clipping the player should be pushed back", and "I couldn't jump (lets implement push up on the right stick for jump, down will eventually be sneaking/crouching)". Log `out/vr/20261218-102625.log`: "the head inside a solid at a move's start 119 frames", "lift at most 0.94 m".

**Cause of the clipping.** The body is centred on the head's ground point, not on the rig origin (`vr_walk_step` resolved from the head after the room's movement), so it followed the head. But 16.3 left the room's movement (leaning, a step in the room) unresolved by design: the stick was stopped at a trunk, a lean then carried the head into it, and once inside the stick's rule (a substep that leads no deeper) let it move along inside. The 119 frames are stick moves that started with the head already in a solid, put there by the room.

**Rule (replaces 16.3's "physical head movement").** On foot the head's whole horizontal movement since last frame, the room's and the sticks', is resolved from where the head was after last frame (kept as its rig-local position, `VrWalk::prev_local`) with the same substeps and `resolve` as the stick; the rig origin moves back by what was cut, so a lean into a trunk, rock, stump, log or marker model stops at its surface (the body's radius `VR_BODY_R_M`) and slides along it. The push in a frame is never larger than the head's movement in that frame (no snap). The body is the same cylinder (feet to the head plus `BODY_TOP_M`), so thin wood (16.2) and leaves stay passable and a lean over a rock lower than a step stands on it. A head already inside (a late cell, a placement's edge) keeps 16.3's rule: not snapped out, moves that lead no deeper only. While cells are missing (`hold`) the room's movement is taken unresolved and the sticks wait. Flying is free. The exit line adds "the head pushed back N frames (at most P m a frame)".

**The lift of 0.94 m.** Not a fault of the step rule: the lift is the feet over the plain ground under the head, not one step. Each frame the feet take the highest top at most `STEP_UP_M` above their last height, so a rock or log top that rises gradually (or ground that falls away under a top) is followed over several frames; the log's run could also climb by leaning, which r6 now resolves (a climb by lean is the stick's: at most a step per substep and rock faces steeper than `ROCK_SLOPE_MAX` block). The exit line now also prints the feet's largest rise in one frame on foot, which must stay at most `STEP_UP_M`.

**The jump (VR).** The right stick pushed up beyond `VR_JUMP_ON` 0.7 with y > |x| (a snap turn never jumps) jumps once; it is armed again below `VR_JUMP_OFF` 0.3. On foot only: in fly mode the right stick's y keeps rising and sinking (its only use before; on foot it did nothing). Pulled down it does nothing (kept for sneaking). The flat walk's jump: `JUMP_MPS` 9.8, `GRAVITY` 32 (apex 1.5 m), exact for constant gravity; in the air the climb is `max(AIR_CLIMB_M, ground_f + STEP_UP_M − feet)` as the flat walk's, a rise into a branch or rock above stops there (`bumped`), it lands on the ground or a top at most `AIR_CLIMB_M` above the frame's start, and coming down into a solid lands on the lowest free height (16.1's rim, to 1 cm). The view follows the feet as they are in the air; after landing the lift's lag of 16.3 takes over. Also with `--no-collide` (ground only), after which the step is V3D-11's again. Lines `vr: jump` and `vr: landed`; the exit line adds "jumps J (landed L)".

## 16.5a r7: pulling back out of a solid, the jump's arc (Paul's headset run of 2026-12-18, second)

Paul: pushing into a tree works, "but when I pull back it seemed like I was getting stuck in the tree a bit and the world came with me a bit"; the log (`out/vr/20261218-141206.log`) still counts "the head inside a solid at a move's start 247 frames". And "the jump works but something about the arc doesn't quite seem right".

**Pulling back (replaces 16.5's "a head already inside keeps 16.3's rule").** When the head starts a frame touching or inside a solid (not free for the body: a lean's resolved place is PUSH_EPS outside the outline for that frame's body, but the next frame's body may differ: the head lower or higher takes other slabs of a tree, the feet another rock level), the move is split against the outward direction n there (`vr_outward`: the sum of the unit push-outs of the solids holding the head): a move with no part against n (away from the solid, or along it) is taken whole, so pulling back never moves the rig; a move with a part against n has that part cut and the rest taken if it leads no deeper. Before, a touching start went through `resolve`, which pushed the end point out of the solid (the rig moved), and a deeper start took a substep only when the penetration did not grow, which a convex outline's nearest edge or a second slab can make grow while the head moves away (the rig then moved with the head: "the world came with me"). A free start is resolved as before.

**The jump's arc.** The VR jump follows the flat walk's arc exactly: in the air the view follows the feet with no lag or rate limit (16.5), and r7 adds the landing frame (before, the last frame's fall, up to about 0.1 m at 10 m/s, was eased in by the lift's 3 m/s limit); the lift's smoothing (`VR_STEP_TAU`, 2 m/s up, 3 m/s down) applies only to steps on foot. The arc is the flat walk's Minecraft-like one: `JUMP_MPS` 9.8 m/s and `GRAVITY` 32 m/s² (3.3 g), apex 1.5 m reached in 0.31 s, 0.61 s in the air; a real jump of that height under 9.8 m/s² would take 1.1 s. That is the likely oddity in a headset; the values are Paul's to choose (question in `proposals.md`). The exit line's "feet's largest rise in one frame on foot" is a step onto a top (at most `STEP_UP_M`), which the view takes smoothed; a landing is not counted.

Test only: with `UNMAPPED_VR_TEST_*` the log prints the head's height each frame of a jump and 12 frames after its landing (`vr: test: frame N jump: ...`).

Tests: U442 (`walk_r6_test.cpp`): a lean 0.3 m past the touch (the head dipping 0.1 m) into a trunk, a trunk at an angle, a leaning tree with a flare and a thick low branch, and a 1.2 m rock, then the same back in steps: the rig origin does not move while the head retreats and the head is never inside. U444: heads placed inside leaning trees (three leans, two flares, a thick branch at head height; 16 bearings, three distances, two heights) move out radially over 20 frames, rising: no frame whose move has no part against the push-out direction moves the rig (r6's rule moved it in 54 of the 576 retreats, by up to 0.03 m a frame: the "stuck a bit"); U443: the view in a jump is the arc frame by frame, the landing frame on the ground. U438's case of a head starting inside is unchanged (a lean deeper held, a lean out free). Through the proxy (1024 check world, the 0.73 m stump of T290): stick to the stump, lean 0.8 m in (pushed back), lean 0.8 m out: the head moved back 0.80 m in the world, the rig not at all; a jump's head height matches the arc within the log's rounding (1.2 mm) and lands on the ground in the landing frame.

## 16.6 r6: the stems of every tree block

Paul (same run): "now smaller trees are also passable, they probably should not be. Trunks of trees, even medium/smaller ones, should still have collisions." Cause: 16.2 kept only bark at least `THICK_WOOD_M` thick as placed, which also dropped the trunks of saplings, young birches and small pines.

Rule: a tree's **stems** block whatever their thickness; 16.2's thickness rule applies to the rest of its bark (branches, dead branches). A stem starts as any bark within `STEM_SEED_M` 1.0 m (model space) of the bark's lowest point (a fir's branch tips reach lower than its trunk's foot; as first built, from the lowest slab only, the fir of slot 18 lost its trunk) and is followed up slab by slab: the next slab's stem is its bark within `STEM_FOLLOW_M` 0.12 m (model space) of the stem's outline below, which follows a lean of up to about 25 degrees; a branch leaving the stem is cut off there (its first 0.12 m stays with the stem, as a stub), and above `STEM_SEED_M` a stem that ends does not start again. Every thickness level of `TreeProfile::thick` holds the stem pieces of each slab plus the pieces of the other bark at least that thick. Shrubs and ferns stay passable (they are not trees for the walk, 6.1). Low wood (16.1) is unchanged.

## 16.7 r6: tests

Unit (`gdext/tests/walk_r6_test.cpp`): U438 a lean into a trunk stops at its surface (the push never more than the head's movement that frame), slides past one at an angle, steps onto a 0.4 m rock by a lean and is pushed back from a 0.9 m one, a head starting inside is not snapped and may lean out, a lean in flight is free; U439 the jump: one jump per push (apex 1.5 m, landed), again after a release, a snap turn does not jump, down does nothing, in flight up is not a jump, onto a 0.9 m rock with the stick forward, a bump under a branch, `--no-collide`; U440 a sapling's 0.08 m stem blocks at scales 0.5, 1 and 2 while its thin branches pass, a stem leaning 20 degrees is followed, both stems of a clump block; U441 the mist (V3D-14 7.11). U437's case of an unresolved room movement is replaced by U438; U435 no longer expects fewer pieces with the thickness rule (the stem's pieces stay and a limb is cut from them). Terrain check: T291 (with T289, `--walk-check-wood`): the nearest tree of every slot round the start with bark at body height (stumps and logs, low wood, are T288's) is walked into at its foot from 4 sides: the walker's axis never comes within 0.15 m of the foot (a slab's convex outline may also hold a whorl of branches, so the bark's outline is not the test), and every such tree has blocking wood at body height. Measured (1024 check world, release): 8 slots, kept off the stem in 31 of 31 walks, the axis at least 0.19 m from the foot. T290 adds (d) `lean`: the stick to the 0.73 m stump, then a lean of 0.8 m north in the room (`UNMAPPED_VR_TEST_LEAN=<from>,<to>,<dx>,<dz>`, rig space, ramped in): pushed back, the head never inside a solid; (e) `jump`: the right stick up (`UNMAPPED_VR_TEST_RIGHT=<from>,<to>,<x>,<y>`) next to the 0.37 m stump: one jump, landed.

## 16.8 r9: falling into rocks (Paul's headset run of 2026-12-19, as built)

Paul fell into a couple of rocks on foot in VR while jumping about at cells 519 and 520, 501 of seed 42 at 1024 (steep mountain ground with large crag pieces; the run's line: "lift at most 4.38 m, blocked 422 frames, the head inside a solid at a move's start 107 frames"; his shots there show the head 1.5 m lower than on the rock a moment before, below the crag's drawn top). The drawn rock and the collision's top agree (both are the crag prototype's triangles with the crag shader's displacement, 15.12); three faults let the VR walker's feet end inside the drawn rock. The flat walk was not affected at that place (it stands on any top under it).

- **Outlines from vertices only (the main cause).** A rock's blocking outlines (`RockBody::above`, one per `ROCK_LEVEL_M` level) were the convex hulls of its vertices at or above each level. A large crag's vertices lie metres apart (a 26 m piece has 1280 triangles), so where a face crosses a level between two vertices the hull missed the band, by up to metres: at 128.34 -183.01 the drawn top stands 2.19 m over the ground while no level's outline held the point. The VR walker (whose feet never rise more than a step, 16.3) walked or was placed into that band and stood on the ground under the face. **Rule:** with the drawn triangles, each triangle adds, per level its span crosses, the points where its edges cross that level, and an edge from a buried vertex to a kept one adds the point where it leaves the ground (bisection on `ground`, 12 steps); the hulls are built from these with the vertices. To keep the cost near r8's, an edge whose kept part runs less than 0.25 m across adds no crossings (`ROCK_CROSS_MIN_M`; the hull of its ends misses by less), and the rest add one every second level (`ROCK_CROSS_STRIDE`, 0.2 m); stumps and logs (r5) keep the vertex outlines (their vertices are dense; with crossings check T288 had a stump throw the body off). Check T253's 3 × 3 build at the first placement went from 4.9 ms to 9.8 ms (35 ms with a crossing at every level and every edge, over the 15 ms budget), the query mean stays 0.0006 ms. The hulls are still convex (they hold every point where the drawn surface stands above the level, and may hold more in a hollow, as before).
- **A placement onto a top.** `nearest_free` takes a candidate whose feet support (the ground or a rock top) is at most a step above the start's ground and where the body is free standing on it; `vr_walk_place` then stood the feet on the highest top at most a step over the candidate's own ground, which on a slope can be far lower than the start's, so the feet took the ground under that top. **Rule:** after a move out of a solid the feet stand on the candidate's feet support.
- **The feet while cells are missing.** With cells missing round the head (`hold`) the step read the support from the missing cells as plain ground, so feet standing on a rock dropped into it; and a world without markers dropped the placement's cells on the first VR frame (the frame's check of what blocks compared against defaults), so every such start held once. **Rules:** while holding, the feet keep their height (never below the ground); `walk_build_around` brings the record of what blocks up to date (clearing the cells if it changed) before it builds.

**Test T292** (terrain check, `--walk-check --walk-check-jump [--walk-probe X Z]`, `terrain_check_walk_rocks.cpp`; cmake on `--seed 42 --map-size 1024 --until regions`, whose rocks are those of Paul's world, at the default looks): every crag piece or boulder whose drawn vertices stand at least 0.6 m over the ground under them within 24 m of 116 -176 (six crag pieces, 0.6 to 4.2 m high) is approached from 8 sides from outside its reach, (a) by the flat walk (W held, sprint on odd sides, a jump every 40 frames, 300 frames) and (b) by `vr_walk_step` with the scene's collision world at the VR body's radius (the left stick forward, run on odd sides, the right stick up every 50 frames, the head bobbing 0.2 m and crouching 0.5 m in the room, 450 frames at 90 Hz); every frame the feet are compared with every drawn rock near them (inside when an odd number of its surfaces stand above them; the depth is the nearest one above). Fails on feet more than 0.10 m inside. (c) Through the stereo proxy: placed at 128.34 -183.01 heading 305, the stick forward with a jump every 50 frames, 440 frames: the run's new test measure, "the feet under a drawn rock N frames, at most D m", must keep D at most 0.10 m.

Numbers (release): before, (a) 0 frames, (b) 2195 of 21,600 frames inside, at most 2.19 m (with the outline rule alone: 1681 frames, 3.97 m, from the placement), (c) 439 of 439 frames, 2.18 m (placed inside the crag's rim and stuck); after, (a) 0, (b) 0 of 21,600 (2,582 frames standing on a rock), (c) 0 of 439. Unit tests (`gdext/tests/walk_r9_test.cpp`): U469 a pyramid of five vertices (3 m high, corners 4 m out): held 1.5 m and 2.5 m from the apex for a body on the ground, free beyond the contour of the level under 0.6 m and the radius (3.7 m), and on its face free where it stands and held where the face rises more than a step; U470 the VR feet on the pyramid's face keep their height through ten frames of `hold` with the cells missing, and the placement stands the feet on the top at the free place.

## 16.9 r10: running off a rock into the next (Paul's second headset run of 2026-12-19, as built)

At cell 520 500..501 of `seed42-1024-s27`, running in VR (left grip, 6 m/s) off one boulder toward the next ended with the view inside the lower rock, which then slowly pushed out. **Cause:** the VR lift (the eye's height over the feet's ground, 16.3) eases at most `VR_STEP_UP_MPS` 2 m/s up. Running across a rock top while the ground under it falls away, the lift's target grows at run speed times the slope (6 m/s over a 1:1 slope), so the eye fell up to 1.5 m below where it should be, inside the rock; "slowly pushed out" was the lift catching up. Walking (1.4 m/s) and the flat view (no lift) were not affected. **Rule (normative):** the view never lags more than `VR_LIFT_LAG_M` (= `STEP_UP_M`, 0.6 m) below the feet: after the easing, lift = max(lift, feet − (origin − eye offset) − VR_LIFT_LAG_M). So the eye can sink at most a step into what the feet stand on, and the run's eye stays out of the rock.

The run's counter "the head inside a solid at a move's start" counts frames where the collision body (from a step above the feet to 0.3 m over the eye) overlaps a collision outline by more than `VR_TOUCH_M` 0.02 m at the move's start: real penetration, not touching. In Paul's run it counted the sunk eye.

**Test T293** (in the T292 run, `terrain_check_walk_rocks.cpp`): from the probe point at 24 headings and from the top of every drawn rock (0.2 m bins, at least 0.3 m high) toward each neighbour within reach (headings ±15° and 0), four modes: flat walk and flat sprint (120 frames), VR walk and VR run (180 frames at 90 Hz, standing on the top). It measures the eye and the body (feet + a step + 0.1 m to feet + 1.2 m) inside a drawn rock as the sideways distance to leave it (16 directions); bound 0.10 m for each (the outlines hold the drawn rock to about this). T292's VR approaches now alternate walking and running. Numbers (release, `--walk-probe 123.2 -187.4`, Paul's world): before, VR run eye inside in 220 frames, at most 1.50 m (the search's cap); after, 0 frames over the bound, eye at most 0.06 m, body at most 0.08 m; flat walk and sprint and VR walk 0 before and after. Unit test U471 (`gdext/tests/walk_r10_test.cpp`): running east over a flat block flush with a slope falling 1 m a metre, the eye stays at least 1.7 − 0.6 − 0.25 m over the feet (1.1 m; −2.44 m without the rule).

**Placement cost.** At a tour jump or a placement, `walk_build_around` built every missing cell of the 3 × 3 block on the main thread (33 to 36 ms on the rocky slope). It now builds at once only the missing cells within `WALK_PLACE_NOW_M` 3 m of the place (one `walk_build_block` over their box) and leaves the rest to the workers (`walk_cells_frame`). Main-thread time of a VR tour step (headless proxy, release): before (r20) 33 ms in `walk_build_around`, after 4.8 to 18 ms for the whole step; in a drawn proxy run with the trace the worst frames at tour jumps are 30.1, 28.7 and 23.5 ms against 45.3, 36.3 and 26.0 ms before r20 (the rest is the jump's wind and low-mist updates, 8 and 16 ms, as before).

## 16.10 r10: the position readout

One line, `cell X Y, H m above the ground, heading D, <weather>` (`terrain::readout_text`: the eye over the drawn ground to 0.1 m, the heading 0 to 359 rounded, 0 north), made anew every `READOUT_PERIOD_S` 0.25 s. **VR:** a `Label3D` child of the head, 0.9 m ahead and 0.3 m down, tilted up 16°, letters about 2 cm high, drawn over everything (the tour panel's settings, layer `TOUR_PANEL_LAYER`). Off at the start; a press of the **left thumbstick** (`primary_click`, free until now) toggles it; option `--readout on|off` sets the start. **Flat view:** with the readout on, the same line is the HUD's last line (the cell is also in the F3 details). Test only: `UNMAPPED_VR_TEST_READOUT=<n>[,<m>...]` holds the click in those frames (the proxy run turns it on at frame 20 and off at 150, `readout on`/`off` lines). Unit test U473.

## 16.11 r11: the eye in a boulder while running (Paul's headset run of 2026-12-19, third; as built)

**What happened.** Paul's trace (`20261219-132535.trace`, records 1386 to 1545) shows one stretch with the eye deep in rock: he flew at 8 m/s at a fixed height through the crag at X 138.8 Z -184.0 (top 453.8 m) and pressed A over it; the landing cut him to the ground inside the crag (the eye 2.5 m under its top) and he walked out at 1.4 m/s, which read as sinking in and being pushed back. Walking and running on the rocks also let the eye sink into a step it climbed: the r10 smoothing of the view's lift lagged up to 0.62 m behind a rise, and Paul plays seated without `--vr-eye`, so his eye is only about 1.15 to 1.2 m over his feet.

**Rules.**
1. *Landing from flight is a placement.* Where the body at the landing feet is not free (its penetration over `VR_TOUCH_M`), the landing places the player as `vr_walk_place` does (the nearest free place), not on the ground under the rock.
2. *The view's ease.* The view follows the feet with a lag `ease` only for the part of a change in the feet that is steeper than `ROCK_SLOPE_MAX` times the distance moved (plain ground has none); it decays at the lift's rate and is at most `VR_LIFT_LAG_M`. The ease is also capped so the eye stays `VR_EYE_CLEAR_M` (0.15 m) over the highest drawn surface within `VR_EYE_CLEAR_R_M` (0.35 m) of the head (`vr_surface_near`: the point and 8 directions on rings of 0.175 and 0.35 m), counting the player's real eye height over the feet.
3. *The rim.* When a step down would put the body in a solid it was free of before (the edge of a rock over a narrow gap), the feet stop at the lowest free height (a search to 5 mm), not on the ground below.

**Tests.** Terrain check T294 (`run_walk_seated_runs`, inside `--walk-check-jump`): a seated head (-0.10, 1.19, 0.10) with bob and sway, uneven frame times, walk and run in 8 headings from a grid of starts 2.5 m apart within 10 m of the probe and from rock tops within 14 m, 150 frames each; the eye's depth inside drawn rock (`depth3`: the shortest way out up or across) at most 0.05 m, frames with the eye inside at most 1 in 500, no frame carried back more than 0.01 m; and landings from flight over rocks rising at least 1.5 m (T292's measure: the highest drawn vertex over the ground under it) within 24 m (9 points each), no eye inside drawn rock in the 30 frames after. Before r11: inside 3,779 (walk) and 4,715 (run) of 62,400 frames, landings inside 10 of 18, largest lag 0.37 and 0.62 m; after: 0, 0, 0 of 18, 0.17 and 0.31 m. Unit tests U474 (seated, a flush block on falling ground), U475 (stairs of 0.55 m: the eye over the clearance), U476 (landing in a box is a placement), U477 (a 0.1 m gap: the rim). The proxy run's "head inside a solid at a move's start" fell from 306 to 0 (start 128,-191 heading 90) and from 212 to 0 (start 135.8,-184.3 heading 257). Engineer's aid: `UNMAPPED_WALK_TRACE=<trace>[,from,to]` with `--walk-check` prints the runs of deep frames of a recorded trace and the drawn surfaces and shapes at the first frame of each.

**Test-only inputs (proxy).** `UNMAPPED_VR_TEST_GRIP` and `UNMAPPED_VR_TEST_A` (lists of `from,to,x,y` as `UNMAPPED_VR_TEST_STICK`) hold the grip and the A button; `UNMAPPED_VR_TEST_START=x,z,heading` replaces the start place.

**Tour placement (V3D-14 r22, C).** A tour jump no longer builds the new place's collision cells on the main thread (up to 15 ms): the placement waits until the 3 × 3 cells round the head are in from the workers (at most 45 frames, then places anyway) and the sticks wait meanwhile.

**Known limit.** A rock's outline is a set of convex hulls at 0.1 m levels, so a step of 0.55 to 0.6 m can read as a wall (the walker stops at the edge of a second 0.55 m stair in U475); not changed.
