# V3D-11a: the prop room (r1)

Status: r1, written by the 3D track lead on 2026-12-02 at Paul's request ("I'd like to see and interact with those assets generated in VR ... so I can get a better sense of how good/bad they might be"). Builds on V3D-11 (`docs/specs/v3d-11-vr-viewer.md`), branch `v3d/11-terrain`. No world change; nothing under `worldgen/`.

## 1. Purpose

A room in which Paul stands in the headset among the props of the asset generation test (`docs/reviews/asset-generation-test.md`), at their real size, and picks them up, turns them in the hand, drops and throws them. It judges props; it is a test tool, not a part of the game.

## 2. Input: a prop folder, read at run time

1. The room takes one directory, the *prop folder*. Each sub-directory `<name>/` holding `<name>.glb` is one prop. Sub-directories without that file are skipped without a message; other files in the folder are ignored.
2. A prop is loaded at run time with `GLTFDocument` and `GLTFState` (no editor import, no `.import` file, nothing written beside the source file or into the project). Props are never copied into the repository or the run copy of the project.
3. Inside the file (as written by `tools/asset-test/cleanup.py`, branch `assets/01-generation-test`): mesh nodes `<name>_LOD0`, `_LOD1`, `_LOD2` at the same place, and convex hull nodes whose names end in `-convcolonly` (an editor import hint, which a run-time load does not apply: the room does it itself, 4.2). A file without LOD names is shown whole as one level; a file without hull nodes gets one convex hull of its LOD 0 mesh.
4. `<name>/<name>.json`, when present and valid JSON, gives `class` (`small`, `held`, `furniture`, default by size: longest side under 0.6 m is small), `held` (bool) and `triangles.LOD0..2` for the label. A missing or broken file is not an error.
5. `--refs <dir>` (optional, repeatable): further directories of the same layout or holding `<name>/<name>.gltf`; their props carry the label line `reference`. Used for the Poly Haven models.
6. A prop that fails to load is listed on the console with Godot's error and left out; the room still opens. An empty or missing prop folder is refused with one line, exit status 2.

## 3. The room

1. A flat floor 16 m by 12 m with a 1 m grid drawn on it (every fifth line stronger), lit by the 3D preview's sun and environment at quality `vr` (the same light the props will be seen under in the game), no fog. A 1.8 m tall figure outline (a flat card or a box) and a 1 m rule on the floor stand at one end as scale references.
2. Tables: plain boxes 0.9 m high, 0.8 m deep, in a row along one long side. Props of class `small` and every prop with `held` stand on the tables, 0.5 m apart, in name order; reference props on a last table of their own. Props of class `furniture` stand on the floor along the other long side, 1.5 m apart (more when one is wider).
3. Each prop has a label (`Label3D`, billboard, readable from 2 m) at its place: its name, its triangle count at the level shown and that level (`LOD0`), and `reference` where it applies. The label stays at the place when the prop is carried away.
4. The player starts at the room's centre, facing the tables. Movement is V3D-11's: left stick walks (the floor is the ground, height 0), right stick snap-turns; flying is off in the room.

## 4. Interaction

1. **Hands.** Each controller shows a small marker (a sphere of radius 2 cm at the grip pose with a short line along the aim direction). Both hands work alike.
2. **Bodies.** Every prop is a `RigidBody3D` whose collision shapes are the file's hull nodes (`ConvexPolygonShape3D` from each hull mesh's vertices), with a mass from its bounding box volume at 400 kg/m3, clamped to 0.1 to 80 kg. Floor and tables are static bodies. So the hulls of the clean-up are tested too: a prop that rocks, floats or sinks shows a bad hull.
3. **Grab.** Pressing a hand's grip (value over `VR_GRIP_HELD`, edge-triggered) takes the nearest free prop whose hull or bounding box is within 0.12 m of the hand marker. If none is, and the hand's aim ray hits a prop within 6 m, that prop is taken at a distance: it keeps its distance along the ray and follows the hand (this is how furniture is moved and how a prop that rolled away is fetched). A highlight (a brighter outline or tint) marks the prop a grip would take, so Paul sees what he is about to grab.
4. **Holding.** A taken prop is frozen (kinematic) and keeps the transform it had relative to the hand at the moment of the grab, so it can be turned freely and looked at from every side. Exception: a prop with `held` true snaps so that its origin sits at the grip pose with its +Y along the hand's up axis, which is how the game would hold it; this tests the grip origins of the clean-up. Taking a prop the other hand holds passes it over.
5. **Release.** Letting go of the grip unfreezes the prop with the hand's linear and angular velocity (mean of the last 5 frames), so it drops or is thrown.
6. **Buttons** (right controller; the left hand's X and Y do the same): A or X cycles the LOD of the prop held by that hand, or of the highlighted prop when the hand is empty (LOD0, LOD1, LOD2, LOD0; the label follows). B or Y held for one second puts every prop back to its place and level.
7. The left grip no longer selects V3D-11's fast walk in the room.

## 5. Running it

1. A scene `game/terrain/prop_room.tscn` with one C++ node class `PropRoom`. Options after `--`: the prop folder (absolute path), `--refs <dir>`, `--vr`, `--screenshot <png>` with `--at x y z --look-at x y z` (flat only, one frame, then quit), `--check`.
2. `gdext/tools/vr_props.sh [--preset P] [--build-dir DIR] [--dry-run] [<prop folder>] [options]`: the checks, GPU selection, Steam environment clean-up, log file and mirror window of `vr_view.sh` (share the code, do not copy it: a common shell file sourced by both). Default prop folder `~/.cache/the-unmapped/out/asset-test/clean`; default `--refs ~/.cache/the-unmapped/tools/asset-test/polyhaven` when that exists.
3. Without `--vr` the room opens flat with the preview's fly camera (mouse look, WASD), and the left mouse button grabs along the view ray as in 4.3, so the room can be looked at without the headset and shot under Xvfb.
4. On exit in VR one line: `UNMAPPED-PROPS v1 props=<n> refs=<n> failed=<n> grabs=<n> frames=<n> fps_avg=<x> fps_p1=<x> runtime="<name>"`.
5. The VR start-up (interface, rig, refresh rate, watchdog, proxy for tests) is V3D-11's code, shared between `TerrainPreview` and `PropRoom` by moving it to a common unit; V3D-11's behaviour and its checks must not change.

## 6. Checks

1. Unit tests (plain C++, `gdext-terrain-tests`): the layout of 3.2 (places for a given list of props with sizes and classes, no overlap), the grab choice of 4.3 (nearest within reach, else ray), the LOD cycle, the mass rule, the release velocity mean.
2. `--check` (a CTest entry `gdext-prop-room-check`, headless, under 120 s): the check writes three small props into a scratch folder itself (boxes written with `GLTFDocument`: one with three LOD nodes and a hull node and a JSON with `held` true; one without LOD names or hull; one broken file), opens the room on it and verifies: two props and one failure; node and label counts; the hull shape from the hull node, the fallback hull; a scripted grab, hold, LOD cycle and release through the stereo proxy path (`UNMAPPED_VR_PROXY_TEST`), with the prop following the hand, the held prop snapped to the grip pose, and the released prop coming to rest on the floor or its table within 3 s of physics; the reset. No generated asset is committed for it.
3. By the engineer on the real folder, flat under Xvfb: every one of the 30 props and the 4 references loads; one screenshot of the tables and one of the furniture row, looked at for scale and for a prop lying on its side or sunk into its table.
4. By Paul in the headset: the judgement itself.

## 7. Not in this stage

Hand models, finger poses, two-handed holding, sound, haptics, cloth or breakable props, any change to the terrain viewer's behaviour, any use of the props in a world.

## 8. As built (2026-12-02)

Code in `gdext/src/props/` (`PropRoom`, the plain C++ model `prop_room_core`, unit tests U1 to U7); the shared VR start-up is `gdext/src/terrain/vr_session.*`; `gdext/tools/vr_common.sh` is sourced by `vr_view.sh` and `vr_props.sh`. Differences from the text above:

1. A body's centre of mass is the centre of its LOD 0 box, not the file's origin (a held prop's origin is its grip, which tipped the jugs over).
2. A reference prop of class furniture stands at the end of the furniture row, not on the reference table.
3. A row of tables or furniture longer than the room wraps to a second row.
4. The sun's shadow distance is 30 m; `--screenshot` lets physics run for 2 s before the shot; `--check` uses the given folder as its scratch folder.
5. Open: the mass rule of 4.2 is too heavy for thin props (a sword 15 kg, a broom 80 kg), since it uses the bounding box. It does not change how a prop is held; it matters only for how props knock each other about. Not corrected.

### 8.1 Merged with V3D-12 water (2026-12-07)

The water branch had added to the terrain viewer's own VR start-up after this stage moved it into `VrSession`. In the merge those additions went onto the shared class, not back into the viewer:

1. `VrSession::start_watchdog` takes a third argument, `VrWatchdogOptions`: `first_frame_allowance` (headset feedback 4, S: 60 s until the owner calls `mark_first_rendered()`, 10 s after, and the hang report says which allowance ran out) and `before_exit` (run on the watchdog's thread before the report is printed and the process ends; the terrain viewer flushes its frame trace there). Both are off by default, so `PropRoom` keeps the plain 10 s watchdog and the same report text. `watchdog_running()` and `first_rendered()` are new accessors.
2. The viewer's screenshot button, tour, frame trace and water code read the rig, the interface, the eye size and the refresh rate through the session.
3. `vr_common.sh`'s `vr_launch` names the log `<stem><vr_stamp>.log` when the caller sets `vr_stamp`, so `vr_view.sh`'s log and frame trace share a stem as on the water branch.
