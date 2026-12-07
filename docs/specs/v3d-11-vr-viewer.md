# V3D-11 VR viewer

Status: **r1, approved by Paul 2026-11-30 with every recommendation of section 15 and one addition (walking mode, 15).** Eleventh stage of the 3D terrain viewer track (`docs/handoff-3d-terrain-viewer.md`), on top of V3D-10 r2 ("V3D-10 n" refers to its sections). Paul's aim: see the world at human scale in VR, on a Quest 3 streamed from his Linux laptop (RTX 4090 Laptop GPU, KDE Wayland) by Steam Link into SteamVR, at 90 Hz, started by one script and from a Steam entry.

**Size.** One evening of building and one headset session. Anything beyond the scope below is later work (16).

**No world change.** The stage reads `world.db` through the `worldgen` public API as before and writes nothing to it or to the source tree. Nothing under `worldgen/`, `tools/worldgen-cli/`, `game/data/` or the schema changes. Owner: viewer engineer.

**Track rules that bind the stage.** C++ only, no GDScript. Changes only under `gdext/` and `game/` (not `game/data/`). Godot 4.7.2, godot-cpp 10.0.0 and Terrain3D 1.1.0 as vendored, unpatched. **No new dependency:** OpenXR comes from Godot's built-in OpenXR module and the OpenXR loader the stock 4.7.2 editor already carries; godot-cpp already binds `XRServer`, `OpenXRInterface`, `XROrigin3D`, `XRCamera3D` and `XRController3D`. No OpenVR SDK. Nothing generated in the source tree. No network in the build. CI jobs `gdext-linux` and `gdext-windows` stay green without a headset or runtime. No agent changes Steam's or SteamVR's files, settings or library without Paul's explicit go-ahead.

## 1. Purpose

Add a `--vr` mode to the 3D preview (`res://viewer3d/terrain_preview.tscn`): the scene renders through OpenXR with SteamVR as the runtime, the player stands on the terrain at 1 m per unit, walks with comfort-first controls or flies to look at the land from above, and a small mirror window stays on the laptop screen. A launch script checks the setup and starts it; a Steam entry starts the script. The `vr` quality level of V3D-10 8.2 is used unchanged; this stage measures it in the real headset.

## 2. Parts

| Area | Files | Contents |
| --- | --- | --- |
| movement core (plain C++, `unmapped_terrain_core`) | `gdext/src/terrain/vr_move.hpp`, `.cpp` | stick shaping, walk and fly velocity, snap turn, ground following (5); option parsing and refusals of `--vr` (6); the summary line (10). No Godot types, so `gdext-terrain-tests` covers them |
| scene | `gdext/src/terrain/terrain_preview_vr.cpp` (new), `terrain_preview.cpp` (options) | OpenXR start (3), rig (4), applying movement each frame, mirror (7), summary on exit (10) |
| perf | `perf.hpp`, `.cpp` | reused: percentiles, frame and GPU measures of V3D-10 6.2; gains `vr_summary_line` |
| project | `game/project.godot` | the `xr/openxr/*` settings of 3.2; `xr/shaders/enabled=true` stays |
| action map | none, or `game/viewer3d/vr_action_map.tres` | 5.1 |
| script | `gdext/tools/vr_view.sh` (new) | 8 |
| tests | `gdext/tests/vr_move_test.cpp` (U134 to U140); `terrain_check_vr.cpp` (T106 to T108) | 11 |

## 3. OpenXR start-up

### 3.1 Option

`--vr` (no value). It implies `--quality vr` and `--hud off`. An explicit `--quality flat` still wins (V3D-10 8.2's rule) and prints `TerrainPreview: vr: quality flat by option`. Refusals are in 6.2.

### 3.2 Project settings

OpenXR must not start in every run of the project (the 2D viewer, the headless check and the terrain check share it). So:

| Setting | Value | Note |
| --- | --- | --- |
| `xr/openxr/enabled` | **false** (unchanged) | the script passes Godot's command-line option `--xr-mode on`, which turns OpenXR on for that run only (to verify, W66) |
| `xr/openxr/startup_alert` | false | no modal dialog when no runtime is found; a dialog would hang an unattended run (to verify, W67) |
| `xr/openxr/reference_space` | Local Floor | 4.2; Godot emulates it where the runtime lacks `XR_EXT_local_floor` (to verify, W68; fallback Stage) |
| `xr/openxr/default_action_map` | default, or `res://viewer3d/vr_action_map.tres` | 5.1 |
| `xr/openxr/form_factor`, `view_configuration` | Head Mounted, Stereo (defaults) | |
| `xr/shaders/enabled` | true (V3D-10) | |

Any further setting the engineer finds necessary in the Godot 4.7 documentation is added with a line in the README section and marked in 14.

### 3.3 Sequence (on open, before the world loads)

1. `xr = XRServer::find_interface("OpenXR")`. Missing → fallback (3.4), reason `no OpenXR interface (start Godot with --xr-mode on)`.
2. If `!xr->is_initialized()`, call `xr->initialize()`. False → fallback, reason `OpenXR did not initialise (no runtime or no headset; see vr_view.sh)`.
3. `XRServer::set_primary_interface(xr)`. The stereo proxy of V3D-10 7 is never created in a `--vr` run, and no `StereoProxyInterface` is added to `XRServer` (if the proxy class adds itself at registration, that changes: it is added only by `--stereo-proxy`).
4. Root viewport: `use_xr = true`. `DisplayServer::window_set_vsync_mode(VSYNC_DISABLED)` (the runtime paces frames; the laptop panel's 60 Hz must not). `Engine::set_max_fps(0)`.
5. Refresh rate: if `get_available_display_refresh_rates()` contains 90, call `set_display_refresh_rate(90)`; then `hz = get_display_refresh_rate()`, and if that is 0, `hz = 90`. `Engine::set_physics_ticks_per_second(round(hz))`. Print `TerrainPreview: vr: OpenXR runtime "<name> <version>", refresh <hz>, eye <w>x<h>` (`get_render_target_size()`; runtime name from `OpenXRInterface` if exposed, else `unknown`, W69).
6. Build the rig (4) and hide the preview's own `Camera3D` (`current = false`).
7. Connect the interface's signals: `session_stopping` and `instance_exiting` → quit as Escape does (7); `session_visible` / `session_focussed` → movement on; `session_visible` after focus lost → movement off (headset taken off). `pose_recentered` → nothing (the runtime recentres local-floor itself).

### 3.4 Fallback

Print one line, `TerrainPreview: vr: <reason>; falling back to the flat window`, then carry on exactly as a flat run with the same options (`--quality vr` and `--hud off` stay implied). Exit status is not changed. The fallback run's camera is the fly camera at the start pose of 6.1.

## 4. Rig and scale

- Nodes, made in C++ under the preview node: `XROrigin3D` "VrOrigin" (`world_scale` 1: **1 unit = 1 m**, as the preview already is), its children `XRCamera3D` "VrHead" and two `XRController3D` "VrLeft" (tracker `left_hand`) and "VrRight" (`right_hand`), pose `aim`. Controllers draw nothing in this stage (models are later work).
- Camera planes: far as the preview camera's; near = min(preview near, 0.05 m).
- **Head centre rule (V3D-10 7.2):** `unmapped_camera`, the near tier, the cover and every distance rule read `VrHead`'s global position each frame, in place of the fly camera's.
- **Standing on the ground.** With local-floor, the tracked head height above `VrOrigin` is the player's real eye height, seated or standing. Each frame, with `h` the head's global position:
  `g = ground_top(field, h.x, h.z) + lift`, where `lift` is `--vr-lift` (6.1, default 0). The origin's height `y` follows `g` by 5.3. Walking in the room moves the head, and the ground follows it.

## 5. Movement

### 5.1 Action map

Interim reading: Godot's default action map (action set `godot`, actions `primary` (stick, vector2), `grip`, `ax_button`, `by_button`), which binds the Quest Touch profile `/interaction_profiles/oculus/touch_controller` and the generic `/interaction_profiles/khr/simple_controller`. If Godot 4.7.2 at run time without `res://openxr_action_map.tres` does not create it in memory (W70), the engineer adds `game/viewer3d/vr_action_map.tres` holding exactly those actions and two profiles, and points `xr/openxr/default_action_map` at it. Under SteamVR with Steam Link the Quest controllers report the Touch profile (W71). The simple profile has no stick, so it gives a view without movement; that is accepted as the fallback.

### 5.2 Controls

| Input | On foot | Fly mode |
| --- | --- | --- |
| left stick | walk (5.3) | fly horizontally |
| left grip held (> 0.5) | run | fly fast |
| right stick x | snap turn 30° | snap turn 30° |
| right stick y | nothing | up and down |
| right A (`ax_button`, right) | enter fly mode | leave fly mode (cut down to the ground) |
| right B (`by_button`, right) | back to the start pose (6.1) | the same |
| laptop Escape | quit (7) | quit |

Buttons act on the press edge. Movement is ignored while the session is not focussed (3.3 step 7).

### 5.3 Formulas (normative; viewer-side floats, nothing reaches a world file)

Constants in `vr_move.hpp`:

| Name | Value |
| --- | --- |
| `DEADZONE` | 0.15 |
| `WALK_MPS`, `RUN_MPS` | 1.4, 6.0 |
| `FLY_MPS`, `FLY_FAST_MPS` | 8.0, 40.0 |
| `FLY_UP_MPS`, `FLY_UP_FAST_MPS` | 4.0, 20.0 |
| `FLY_MAX_ABOVE` | 2,000 m above ground |
| `SNAP_DEG`, `SNAP_ON`, `SNAP_OFF` | 30, 0.6, 0.3 |
| `GROUND_TAU` | 0.15 s |
| `GROUND_MAX_BELOW` | 0.25 m |

1. **Stick shaping.** For a stick s (x, y), m = |s|. If m ≤ `DEADZONE`, s' = 0. Else s' = s / m × min(1, (m − `DEADZONE`) / (1 − `DEADZONE`)). So |s'| ≤ 1.
2. **Direction.** Forward f = the head's −Z axis (interim reading, Q-V3D-11-1; `--vr-move hand` uses the left controller's −Z), with y set to 0. If its length < 0.2 (looking nearly straight down or up), use the head's +Y axis (down) or −Y axis (up) with y set to 0. Normalise. Right r = f × up. Pitch and roll never tilt walking.
3. **Walk velocity** v = (s'.y × f + s'.x × r) × speed, speed = `RUN_MPS` with grip held else `WALK_MPS`. No acceleration: the speed follows the stick at once (constant velocity is the comfort rule). The origin moves by v × dt; dt is the frame's delta, clamped to at most 0.05 s.
4. **Snap turn.** When right stick x rises above `SNAP_ON` (or below −`SNAP_ON`), turn once by −30° (or +30°) about the vertical axis through the head's position, not the origin's: origin = T(h) R(θ) T(−h) origin. Re-armed only after |x| < `SNAP_OFF`. Twelve turns return the origin to its pose (U134).
5. **Ground following (on foot).** y ← y + (g − y) × (1 − e^(−dt / `GROUND_TAU`)); then, if g − y > `GROUND_MAX_BELOW`, y ← g − `GROUND_MAX_BELOW` (rising ground never puts the eyes under it for long). Falling ground is followed by the smoothing alone. On open and after "back to start", y = g at once.
6. **Fly mode.** Horizontal as 3 with `FLY_MPS` / `FLY_FAST_MPS`; vertical y += s'.y(right) × (`FLY_UP_MPS` or fast) × dt; y is clamped to [g, g + `FLY_MAX_ABOVE`]. No ground following. Entering fly mode keeps the current height; leaving it sets y = g at once (a cut, as a teleport, not a fall).
7. **Start pose.** The origin's x, z put the head over the start cell's centre with the origin yawed to `--heading` (default as the flat viewer's start); y by 5.

Every speed is below P-fly's 200 m/s, so V3D-10's streaming results hold.

## 6. Options

### 6.1 Accepted with `--vr`

`--at x y`, `--at-forest`, `--at-peak`, `--at-marker`, `--at-wood`, `--at-corruption` (start cell, as in the flat viewer), `--heading`, `--above <m>` (start in fly mode at that height above ground), `--alt <m>` (start in fly mode at that altitude, at least ground), every option that changes what is drawn (`--quality`, `--lod-scale`, `--render-scale`, `--year`, `--no-markers`, ...), and the new:

| Option | Values | Default |
| --- | --- | --- |
| `--vr-move head\|hand` | walking direction (5.3 step 2) | `head` |
| `--vr-lift <m>` | 0 to 2, added to the origin height (seated play) | 0 |
| `--vr-eye <m>` | 1.0 to 2.2: on foot, the eyes are held at this fixed height above the ground under the head whatever the posture (the origin height is set so; `--vr-lift` is then ignored) | off (tracked height) |

### 6.2 Refusals (printed as `TerrainPreview: <option> cannot be combined with --vr`, the run continues without the refused option, as V3D-10's refusals do)

`--stereo-proxy`, `--perf`, `--perf-frames`, `--screenshot`, `--shot-sequence`, `--bench`, `--check`, `--gpu-view`, `--picture-diff`, `--pitch` (the head sets pitch), `--hud on`. Value errors: `--vr-move <v>: head or hand`, `--vr-lift <v>: 0 to 2`. `--vr-move` and `--vr-lift` without `--vr`: `--vr-move needs --vr`.

## 7. Mirror window and keyboard

The laptop window shows Godot's mirror of the XR viewport (W72); the script opens it at 960 × 540. Its HUD is off. Keyboard Escape in the window quits: print the summary line (10), call `xr->uninitialize()`, quit. The flat viewer's other keys keep their meaning in the window where they do not move a camera; movement keys do nothing in `--vr`.

## 8. Launch script `gdext/tools/vr_view.sh`

```
gdext/tools/vr_view.sh [--preset linux-gcc-release] [--build-dir DIR] [--dry-run] <world.db> [viewer options]
```

Linux only (POSIX shell, `set -eu`). Builds nothing. In order:

1. **Build tree:** as `perf_bench.sh` (editor at `GODOT` or the pinned path, the extension in `<build>/game/bin`, Terrain3D); on a miss, the same message.
2. **World:** `<world.db>` exists and is readable; a relative path is made absolute. Else `vr_view.sh: <path>: no such world file`.
3. **Runtime:** the active OpenXR runtime file is the first that exists of `$XR_RUNTIME_JSON`, `${XDG_CONFIG_HOME:-$HOME/.config}/openxr/1/active_runtime.json`, `/etc/xdg/openxr/1/active_runtime.json`. It is SteamVR when, after following symlinks, its path or its `"name"` field contains `SteamVR` (case-insensitive). If none or not SteamVR, print and exit 2:
   ```
   vr_view.sh: the active OpenXR runtime is <file or "not set">, not SteamVR.
   Fix: SteamVR > Settings > OpenXR (or Developer) > "Set SteamVR as OpenXR runtime",
   or: mkdir -p ~/.config/openxr/1 && ln -sf ~/.steam/steam/steamapps/common/SteamVR/steamxr_linux64.json ~/.config/openxr/1/active_runtime.json
   ```
   The script never runs the fix itself. If no `vrserver` process runs it prints a note (not an error): `SteamVR is not running; it will be started by the runtime. Connect Steam Link on the headset first.`
4. **GPU:** when `nvidia-smi` exists, `__NV_PRIME_RENDER_OFFLOAD=1 __GLX_VENDOR_LIBRARY_NAME=nvidia __VK_LAYER_NV_optimus=NVIDIA_only`, as `perf_bench.sh`.
5. **Run:** `"$godot" --xr-mode on --resolution 960x540 --path "$game" res://viewer3d/terrain_preview.tscn -- "$world" --vr [viewer options]`, its output both to the terminal and to `~/.cache/the-unmapped/out/vr/<date>-<time>.log` (under `UNMAPPED_BUILD_ROOT` when set; refused if inside the source tree). Exit with Godot's status.
6. `--dry-run` does 1 to 4 and prints the command of 5 instead of running it (for T108 and for Paul's first check).

Nothing is written outside `out/vr/`.

## 9. Steam entry

Paul chooses (Q-V3D-11-4). **Recommendation: A.**

**(A) Non-Steam game shortcut.** Added by Paul by hand; nothing edits Steam's files.
1. Steam client on the laptop: Games > Add a Non-Steam Game to My Library > Browse.
2. File type "All files"; choose `<repo>/gdext/tools/vr_view.sh`; Add Selected Programs.
3. Right-click the new entry > Properties: name `The Unmapped VR`; Target `"<repo>/gdext/tools/vr_view.sh"`; Start in `"<repo>"`; Launch options: the absolute world path and any viewer options, for example `/home/<you>/.cache/the-unmapped/out/perf/seed42-1024.db --at-forest`.
4. Start it from the Steam library on the laptop, or from the headset's SteamVR dashboard library if it lists it.

Risks: Steam starts a shortcut with its own environment (`LD_PRELOAD` of the overlay, Steam runtime libraries in `LD_LIBRARY_PATH`), which can upset Godot's Vulkan start (W73; if it does, the script unsets `LD_PRELOAD` and Steam's `LD_LIBRARY_PATH` entries, and prints that it did). The SteamVR dashboard may not list a non-Steam shortcut as a VR title; then Paul starts it from the laptop's client before putting the headset on. Changing the world means editing the launch options.

**(B) SteamVR application manifest.** A `.vrmanifest` (JSON: `app_key` `unmapped.vr_view`, `launch_type` `binary`, `binary_path_linux` the script, `arguments` the world and options, `strings.en_us.name`) written by a script option to `~/.cache/the-unmapped/vr/unmapped.vrmanifest`, and registered with SteamVR **only with Paul's go-ahead**. Registering needs either the OpenVR API's `AddApplicationManifest` (a new dependency, not vendored) or an edit of SteamVR's `appconfig.json` (`manifest_paths`), which SteamVR may rewrite. Gain: it shows in the in-headset library as a VR app. Risks: edits Steam's files; a SteamVR update can drop it; harder to undo.

## 10. Performance

Targets: V3D-10 10's V1 to V4 at `vr`, now judged in the headset (render target from the runtime, not 2064 × 2208). On exit a `--vr` run prints one line, built by `vr_summary_line` with V3D-10 6.3's percentile and truncation rules:

```
UNMAPPED-VR v1: map <N> quality <level> eye <w>x<h> refresh <hz> gpu "<adapter>" runtime "<name>": frames <n>, seconds <s>; interval median <a>, p95 <b>, p99 <c>, max <d> ms; own median <e>, p95 <f>, p99 <g> ms; gpu median <h>, p95 <i> ms; main median <j>, p95 <k> ms; render cpu median <l>, p95 <m> ms; own over 11.1 <o>; interval over 16.7 <p>, over 22.2 <q> (excused <x>)
```

- **interval**: µs between successive `frame_post_draw` signals (V3D-10 6.2). Under OpenXR the runtime paces it near 11.1 ms, so **"over 11.1" is counted on own time**, not interval (interim reading, 17): `own = max(main + render cpu, gpu)` of the frame (V3D-10 6.2's measures). `interval over 16.7` counts frames the runtime must have reprojected.
- **excused** (Q-V3D-10-8): an interval over 22.2 ms whose frame has main + render cpu < 11.1 and gpu < 11.1. `over 22.2` counts every such interval; `excused` is the part of it.
- Counted frames: from the first frame after the near tier and cover have settled after the open, while the session is focussed; frames during a "back to start" refill are counted.
- Pass in the headset: own p95 ≤ 9.0 ms, own p99 ≤ 11.1 ms, `over 22.2` minus `excused` = 0 while walking and flying.

**Headroom (open item).** If the headset session shows own p95 ≤ 7.0 ms at the forest walk, Paul tries `--lod-scale 700` (later tree cards, V3D-10 18 (c)) as a launch option; making it the `vr` default is a later change.

## 11. Tests

### 11.1 Unit tests (`gdext-terrain-tests`, no Godot)

| Id | Test |
| --- | --- |
| U134 | snap turn: 30° about the head, not the origin (head position unchanged, origin moved); hysteresis (x 0.65, 0.5, 0.65 gives one turn; 0.65, 0.2, 0.65 gives two); twelve turns give the start pose within 1e-4 m and 1e-4 rad |
| U135 | stick shaping: inside the deadzone 0; at m = 1 length 1; at m = 0.575 length 0.5; direction kept |
| U136 | walk: full stick gives 1.4 m/s, with grip 6.0; diagonal never above the limit; head pitched 60° down walks level at full speed; head looking straight down uses the up-axis rule; `hand` mode follows the controller; dt clamp at 0.05 |
| U137 | ground following: step response at τ (63 % ± 1 % after 0.15 s at dt 1/90); a 2 m rising step is never more than 0.25 m below; a falling step is smoothed; reset sets y = g; `lift` adds |
| U138 | fly: speeds, vertical clamp to [g, g + 2000], leaving fly sets y = g, entering keeps y |
| U139 | options of 6: `--vr` implies quality `vr` and HUD off, explicit `--quality flat` wins, every refusal and value error text of 6.2 |
| U140 | `vr_summary_line`: every field in order on a hand list, own time, interval over 16.7 and 22.2, excused rule (a 30 ms interval with own 5 ms excused; with gpu 12 ms not), frames before settle and unfocused frames left out |

### 11.2 Terrain check and script (no headset)

| Id | Run | Check |
| --- | --- | --- |
| T106 | own process, Xvfb, `--xr-mode on`, `XR_RUNTIME_JSON=<scratch>/none.json` | `--vr` with no runtime: the fallback line of 3.4, the flat window draws, quality `vr`, HUD off, no `StereoProxyInterface` in `XRServer`, no modal dialog (the run ends by `--check`-style quit in time); also without `--xr-mode on`: the reason `no OpenXR interface` |
| T107 | own process | the refusals of 6.2 |
| T108 | shell, by hand or CTest on Linux only | `vr_view.sh --dry-run`: missing world (exit 2 and message); runtime file absent, pointing elsewhere, and pointing at a fake `SteamVR/steamxr_linux64.json` (only the last passes); the printed command holds `--xr-mode on`, `--vr` and the NVIDIA variables when `nvidia-smi` exists; nothing written in the source tree (`git status` clean) |

Run time of `gdext-terrain-check` stays under V3D-10's 250 s (T106 and T107 are short own processes). Not on Windows: T108. T106 and T107 run on both.

### 11.3 Headset checklist (Paul, one session; record pass or a note per line)

| Id | Check |
| --- | --- |
| H1 | `vr_view.sh --dry-run` passes; then the Steam entry (A or B) starts the viewer in the headset |
| H2 | scale feels human: trees, slopes and a walk of 50 m look and take as long as they should |
| H3 | horizon level; standing and seated both put the eyes sensibly above ground (`--vr-lift` for seated) |
| H4 | no judder walking on flat and rough ground, and flying at full fast speed |
| H5 | controls of 5.2 all work; snap turn and fly toggle comfortable; no sickness after 10 minutes |
| H6 | the mirror window shows the view; Escape quits and prints the `UNMAPPED-VR` line, pasted back |
| H7 | the look of `vr` (tree cards from about 50 m, V3D-10 18 (c)) is acceptable |

**Round cap:** one headset session. Defects found go into V3D-11a, not further sessions of this stage.

No golden hash: nothing reaches a world file.

## 12. Determinism

Nothing reaches a world file. Movement uses the frame's delta and tracked poses, so it is not repeatable and need not be; the unit tests drive the core with fixed inputs. Placement, `vr` thinning and streaming rules are V3D-10's, read at the head centre. Frame figures are measurements, reported only.

## 13. Risks

| Risk | Answer |
| --- | --- |
| OpenXR cannot be started after the scene loads | it is started at engine start by `--xr-mode on`; 3.3 only finds and uses it |
| SteamVR on Linux renders slowly or stutters with Godot's Vulkan | measured by the summary line; levers: SteamVR resolution, `--render-scale` (Q-V3D-10-5) |
| Steam Link's encoder takes GPU time the proxy did not | V3D-10 left 2.1 ms at P-walk; the line shows it |
| Godot draws the mirror at cost | small window; if costly, a later option to turn it off |
| a CI run starts OpenXR or hangs on a dialog | project setting stays off; `startup_alert` false; T106 proves no hang |
| the laptop is needed for work tomorrow | one session; nothing changes system or Steam settings |

## 14. To verify (engineer, against Godot 4.7 docs and the running build)

| Id | Assumed |
| --- | --- |
| W66 | `--xr-mode on` turns OpenXR on for one run with `xr/openxr/enabled=false`, and without it `find_interface("OpenXR")` returns null or an uninitialised interface |
| W67 | `xr/openxr/startup_alert=false` suppresses the no-runtime dialog |
| W68 | the Local Floor reference space works under SteamVR (native or emulated); else use Stage and note it |
| W69 | `OpenXRInterface` exposes the runtime name and version, the available refresh rates and `set_display_refresh_rate` under SteamVR (may report none: then 90 is assumed) |
| W70 | without an action map file Godot builds its default action map in memory at run time |
| W71 | Steam Link's Quest 3 controllers appear as `/interaction_profiles/oculus/touch_controller` |
| W72 | the window shows a mirror of the XR view with `use_xr` on the root viewport, and Escape reaches it |
| W73 | a Steam non-Steam shortcut can start the script and Godot with Vulkan on the NVIDIA GPU |
| W74 | `--render-scale` and the multiview pipeline prewarm of V3D-10 11.3 work with the OpenXR swapchain |

## 15. Questions for Paul

| Id | Question | Recommendation |
| --- | --- | --- |
| Q-V3D-11-1 | Walk where your head looks, or where your left hand points? | Head (simpler, no arm strain); `--vr-move hand` exists to try |
| Q-V3D-11-2 | Snap turn (30°) or smooth turn? | Snap turn; smooth turn later if wanted |
| Q-V3D-11-3 | Seated or standing as the usual way to use it? | Standing; seated works with `--vr-lift 0.5` |
| Q-V3D-11-4 | Steam entry A (non-Steam shortcut you add by hand) or B (SteamVR manifest, which touches SteamVR's files)? | A |
| Q-V3D-11-5 | Eye height tracked (your real height) or fixed at 1.7 m whatever your posture? | Tracked, plus `--vr-lift` |
| Q-V3D-11-6 | Fly speeds: 8 m/s, 40 m/s held; up to 2 km above ground. Enough to look at the land from above? | Yes for this stage; tune after the session |

**Paul's answers, 2026-11-30:** the recommendation on all six. **Addition (walking mode):** Paul wants a mode that keeps him at a fixed height above the ground while exploring, at a reasonable walk and run speed, because ground level is the view the game will mostly be played from. That is the on-foot mode of 5.3 (ground following, 1.4 m/s walk, 6.0 m/s run), which is the default start and the mode the headset session judges first; the fly mode is secondary. Added for it: the option `--vr-eye <m>` (6.1) for an eye height that is fixed rather than tracked, and one unit test of it under U136's rules. Entering and leaving fly mode returns to the same walking mode.

## 16. Later work (not in this stage)

Teleport; a comfort vignette while moving; controller and hand models; smooth turn; a headset mode of `perf_bench.sh` (the V3D-10 paths driven through OpenXR); raising the `vr` LOD scale default; foveated rendering or variable rate shading; an in-headset menu (world, year, quality); the SteamVR manifest (B) if A is chosen; Windows launch script.

## 17. Open questions (interim readings taken)

- Counting "over 11.1" on own time rather than interval (10): the runtime paces intervals, so interval jitter around 11.1 ms would count almost every frame.
- `--above` and `--alt` start in fly mode (6.1); a start on foot is the default.
- Leaving fly mode is a cut to the ground, not a descent (5.3 step 6), for comfort.
- The run copy may receive files Godot writes at `res://` at run time; they land in `<build>/game/`, never in `game/` (V3D-10's run-copy rule), which T108's `git status` check also covers.

## Revision notes

- r1 (2026-11-30): first draft for Paul.
- As built (2026-12-07): `RealModelSet::variant_index` was zero-initialised and only the model loader set it to -1, so in a run without real models `variant()` (reached from `rock_shapes_open`) indexed the empty `variants`, an abort in the debug build and in release a pointer into the empty list (null there, so unnoticed); every entry now starts at -1 where it is declared (`RealModelSet::no_variants()`).
