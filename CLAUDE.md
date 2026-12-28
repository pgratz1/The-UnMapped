# The Unmapped

A single-player, first-person, open-world RPG whose world and history are generated from a seed. Dark high fantasy, exploration first, flat screen and PC VR. Built on Godot 4 with all code in C++20.

## Read this first

- **Design doc:** `docs/design/design.md`. It is the specification for the whole project. Read the sections relevant to your task before starting.
- **Current work:** the world generator prototype, section 13 of the design doc (phases P0 to P6). P0 to P5 and the factions stage are done and approved by Paul.
- **Current phase:** P6 Derivation and polish (overview spec `docs/specs/p6-00-derivation-polish-overview.md`). Merged so far: P6-01 to P6-09, P6-09d (richer holds, 2026-12-24), P6-09a (new named monsters, 2026-12-26), P6-09b (the great matter, 2026-12-27) and P6-09e (matter: sides and choice, 2026-12-27).
- **Versions on `main`:** generator 0.63.0, schema 38, world report format v23, history report format v24. The reference map size is 1024.
- **Next, in order:** P6-08e organic mood and mark edges (spec on its branch; generator 0.64.0), P6-09c outlaw camps (0.65.0), P6-10 the phase close, then Paul's review of P6.
- **3D terrain track:** a second Claude Code session on Paul's laptop, merged up to V3D-16. Rules in `docs/handoff-3d-terrain-viewer.md`: branches `v3d/*`, only `gdext/`, `game/`, `extern/` and its own specs; it never pushes to `main`; the lead merges a branch when Paul names the branch and head, and updates `README.md`, `CHANGELOG.md` and the questions file.
- **Where the record is:** `CHANGELOG.md` has one entry per merged stage, newest first. A stage's detail is in its as-built spec `docs/specs/<stage>-*.md` and its reviews `docs/reviews/<stage>-*` (`-audit`, `-validation`, `-world-critic`, `-calibration`, `-integration-notes`, `-impl-notes`, `-tests-notes`, `-viewer-notes`). `docs/stage-records.md` is the archive of the long per-stage record this file held until 2026-12-24. At a merge the stage's record goes to the changelog; this file changes only in its status lines, its rules and its open-items list.

## The design doc is read-only

`docs/design/design.md` is exported from a working document maintained outside this repository, and it is overwritten on every update. Do not edit it.

When the design is wrong, unclear or missing something, add an entry to `docs/design/proposals.md` and carry on with the most reasonable reading. Paul brings proposals back to the design conversation.

## Repository state

The repository follows the layout in section 10 of the design doc. `worldgen` holds the deterministic core, the database layer, the TOML loader, the geography stages (`elevation`, `hydrology`, `climate`, `biomes`, `resources`, `regions`), `chronology`, `history` (the engine and its subsystems under `src/history/`) and the derivation stages under `src/derive/`, which run after `history` in this order: `routes`, `sites`, `marks`, `spellbooks`, `rock`, `plans`, `moods`, `creatures`, `structures`, `sky`, `hooks`, `matter`. Readers for viewers and tools are the index classes under `worldgen/include/worldgen/inspect/`. `worldgen-cli` has `generate`, `render`, `report` and `hash`.

```
CMakeLists.txt        top-level build; refuses in-tree builds
CMakePresets.json     configure, build and test presets
cmake/                build modules; UnmappedCompilerFlags.cmake holds every compiler flag
worldgen/             C++ library, no engine dependencies
  include/worldgen/   public API
  src/                core/, db/, data/, stages/, inspect/; geo/, history/, derive/ come with their first file
  tests/              doctest tests
tools/worldgen-cli/   command-line front end: generate, render, report, hash
tools/lint/           banned-construct lint (owned by the determinism auditor)
tools/ci/             world-hashes.sh, the cross-compiler world hash check
gdext/                C++ GDExtension: world.db binding and viewer logic (phase P2, viewer engineer); src/terrain/ is the 3D terrain preview (V3D track)
game/                 Godot project, layout only; the viewer scene is game/viewer/viewer.tscn (phase P2); data/worldgen/ holds the shipped generator tuning
extern/               vendored third-party libraries at pinned versions, see extern/README.md
docs/                 design/, specs/, reviews/
.github/workflows/    continuous integration
```

## Hard rules

1. **Bit-identical worlds.** The same seed, parameters and generator version must give a byte-identical `world.db` on Linux and Windows with GCC, Clang and MSVC. In `worldgen/`:
   - Integer and fixed-point math only for anything that reaches the database.
   - No standard-library transcendental functions or random distributions in the output path. Use the project's own.
   - One project random generator; streams derived by hashing the seed with a stage name or coordinates.
   - No iteration over unordered containers, no dependence on pointer values, thread timing or wall-clock time.
   - No fast-math flags.
   - SQLite at the vendored version, fixed page size and settings, rows written in a defined order, no timestamps.
2. **`worldgen` never depends on Godot.** The library and `worldgen-cli` build and run without the engine.
3. **C++ only.** No GDScript. Godot scenes and resources hold layout, assets and tuning data.
4. **Data in TOML.** Races, beasts, monsters, cultures, biomes and event rules are hand-edited TOML. SQLite is for generated output.
5. **Dependencies are vendored** in `extern/` at pinned versions. Do not add network fetches to the build.
6. **Spec before code.** Each generator stage has an approved spec in `docs/specs/` before it is implemented.
7. **The database schema is a contract.** A schema change needs a schema version bump, a spec update and a proposals entry.

## How work is organized

**Models.** Run the main session on Fable. The subagents in `.claude/agents/` name their model in their frontmatter: Opus for `spec-writer`, `generator-engineer`, `test-writer`, `determinism-auditor` and `viewer-engineer`; Sonnet for `validation-specialist`, `build-engineer` and `world-critic` (Paul, 2026-11-22, to save usage). A validation failure that needs debugging to a root cause may be sent to an Opus agent. Start a fresh agent per task with a tight brief rather than resuming one whose context has grown large.

The main session acts as **lead**: it reads the design doc, breaks the current phase into stage tasks, delegates to the subagents in `.claude/agents/`, and merges finished work. The lead does not write stage code itself.

A stage moves through the roles in this order:

1. `spec-writer` writes the stage spec. Paul or the lead approves it.
2. `generator-engineer` implements the stage and `test-writer` writes its tests, each working from the spec separately.
3. `determinism-auditor` reviews the change.
4. `validation-specialist` builds the presets and runs the tests the merge gate below asks for, runs a seed sweep, and records golden hashes.
5. `world-critic` reviews the output when a stage changes how a world looks or how its history reads.
6. The lead merges when every check passes. A failed check goes back to the engineer with the defect report.

`viewer-engineer` owns the Godot side, and `build-engineer` owns CMake, `extern/` and continuous integration.

## Merge gate

Two gates (Paul, 2026-12-13, from P6-04 on; before that every stage passed the phase gate). The record behind it: across about 40 stages the debug presets found one generator defect, the sanitizer none, and Windows debug one compile failure and many timeouts.

**Every stage:**

- Locally, the full default suite on `linux-gcc-release` and on `linux-clang-asan`; on `linux-clang-release`, `linux-gcc-debug` and `linux-clang-debug` the stage's own CTest entries, the golden entries and the two partition checks.
- `world-hashes.sh local` over the five Linux presets, and `expect` against the golden files.
- CI scope `stage` green on the exact commit (lint, the two Linux release presets and `windows-msvc-release` with their hash comparison, `gdext-linux`).
- The determinism audit passes.
- Map images or a history report are attached for any stage that changes output.

**End of each phase** (before Paul's review), on the phase's last commit: the full default suite on all five Linux presets, the slow suites, the viewer checks, and CI scope `full` (every preset with Windows debug, the slow suites, `gdext-windows`). A fault found only here is traced through the phase's stages.

One stage per branch, merged when green. Each phase ends with a review by Paul before the next phase starts.

`docs/questions-for-paul.md` is the one tally of every question put to Paul (open, decided, settled by phase approval), wherever it was first asked. The lead adds a stage's new questions and moves answered rows to its decided section at each merge, and records each decision in `proposals.md`; a spec or review that puts a question to Paul must also get a row there.

`README.md` is for a newcomer: the idea, a short status, a one-line-per-phase timeline, a cut sample and how to build (Paul, 2026-11-29: keep it short). `CHANGELOG.md` holds the record of every merged stage, newest first, headed by the generator version (or by the date and stage name when no world byte changed); `docs/sample-world.md` holds the full sample world (report, hash, history excerpt). Whenever a stage merges to `main` the lead adds a changelog entry and, in the same push, updates the README's status lines and timeline cell only as far as they changed, and regenerates the sample in both files when world bytes changed. A phase starting or ending, or a change of the work in flight, updates the README's status.

## Build and test

The full notes (every command, the Godot extension, each CI job, compiler flags) are in `docs/build-and-test.md`. The short form:

Requirements: CMake 3.25 or newer, Ninja, and GCC, Clang or MSVC with C++20. Everything else is vendored; the build never uses the network.

Presets (each has a configure, build and test preset of the same name): `linux-gcc-debug`, `linux-gcc-release`, `linux-clang-debug`, `linux-clang-release`, `linux-clang-asan`, `windows-msvc-debug`, `windows-msvc-release`. The Linux debug and sanitizer presets build at `-O1 -g` with assertions and `_GLIBCXX_ASSERTIONS` on.

```
cmake --preset linux-gcc-release
cmake --build --preset linux-gcc-release
ctest --preset linux-gcc-release
```

- **Build output lives outside the source tree** (Paul's checkout is in a Dropbox folder). The build tree is `$HOME/.cache/the-unmapped/build/<source dir name>/<preset>/` (`%LOCALAPPDATA%\the-unmapped\` on Windows), so each git worktree has its own. Generated worlds, images, reports and logs go to `$HOME/.cache/the-unmapped/out/`. The top-level `CMakeLists.txt` refuses an in-tree build. Tests and scripts never write into the repository. `UNMAPPED_BUILD_ROOT` with `-B` chooses another root.
- **Tests.** Two doctest executables, `worldgen-tests` and `worldgen-cli-tests`, each registered as many CTest entries (shards) by `unmapped_add_doctest_shards()` at the end of the two tests `CMakeLists.txt`: `worldgen-tests-<stage>`, usually with `-unit`, `-golden` and `-property-a`, `-b` beside it, `worldgen-cli-tests-<stage>`, and `-other` for every file no shard names. `ctest -N` lists them. Slow suites (`*-slow`, label `slow`, entries `*-slow-<stage>`) run only with `ctest --preset linux-gcc-release-slow` or `ctest --test-dir <build tree> -L slow`. The two `-partition` entries check that every case is in exactly one shard. Each entry has a 3600 s timeout. A new test file gets its own `SHARD` line; add new entries instead of adding tests to the longest ones (on `windows-msvc-debug` the long entries are near their limit).
- **Time.** The full default suite takes about 74 minutes on `linux-gcc-release` (with the Godot extension entries) and 138 minutes on `linux-clang-asan` (248 entries, 253 with the extension, generator 0.63.0, 6 cores, three jobs; times measured at 0.61.0). For quick checks run one executable with `-tc=`, `-ts=` or `-sf=`.
- **Lint.** `python3 -B tools/lint/determinism_lint.py --self-test` and the same without the option; exit status 1 means findings (`tools/lint/README.md`).
- **Cross-compiler hashes.** `tools/ci/world-hashes.sh local <presets>` generates the case list for each built preset and compares every text byte for byte; `expect <preset>` checks the world-file pins; `cases` lists the cases. It is not part of `ctest`.
- **Golden values.** Golden files under `worldgen/tests/golden/` come from the independent Python references in `worldgen/tests/reference/` and are never regenerated from the C++ engine to make a test pass. The world-file pins (`p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt`) are recorded by validation after the comparison across presets passes. A change that alters the bytes of any world file bumps `GENERATOR_VERSION` and re-records in the same change. Golden files are LF on every platform.
- **Compiler flags** are set only in `cmake/UnmappedCompilerFlags.cmake`: no fast-math, contraction off, warnings as errors on project targets (`unmapped_project_target()`), vendored targets with warnings off. SQLite options only in the `SQLITE CONFIGURATION` block of `extern/CMakeLists.txt`.
- **MSVC** (`/W4` as errors) has stopped CI several times: an implicit narrowing from a 64-bit integer is an error, `std::getenv` is an error, and `std::clamp` with `hi < lo` behaves differently. Write explicit casts and avoid both functions, in tests too.
- **Godot extension.** CMake option `UNMAPPED_BUILD_GDEXT` (OFF by default; `UNMAPPED_BUILD_TERRAIN3D` adds the 3D preview). Pinned: Godot 4.7.2-stable, godot-cpp 10.0.0, Terrain3D v1.1.0, which change together. Install the editor once with `tools/ci/fetch-godot.sh` and the art archives with `tools/ci/fetch-art.sh` (the art is not in the repository; `docs/handoff-art-archives.md`). Godot always runs on the run copy `<build>/game/`, never on `game/` itself. Entries `gdext-headless-check`, `gdext-terrain-check`, `gdext-terrain-tests`, `gdext-prop-room-check`, `gdext-vr-script-check`. Run Godot headless or under xvfb unless Paul asks for a window. Details in `gdext/README.md`.
- **CI** has two scopes. `stage` (the default; pushes to `main`): lint, `linux-gcc-release`, `linux-clang-release`, `windows-msvc-release` with their hash comparison, and `gdext-linux`. `full`: all seven presets, the slow suites and `gdext-windows`, for the end of a phase.

```
gh workflow run ci.yml --ref <branch> -f scope=stage     # or scope=full
gh run watch <run id> --exit-status
```

## Rules a later stage must obey

These came out of merged stages and bind every later one. The stage named holds the detail.

History and its readers:

- History subsystems follow spec P3-04 section 6.9 (no founding inside a loop over the live lists, no reference held across a founding) and use keyed draws only, never the sequential generator; derivation code likewise. The lint enforces both.
- A battle's causes may hold other events with smaller ids than its `war_declared` (an arms sale, a blessing, an order's founding): a reader looks for the `war_declared` cause, not the first cause (P5-04a, FA-04a).
- A value row that a rule writes only where it applies (`landing`, `gate`, `ordered` and the like) is read as 0 when missing; a missing `meta` key reads as 0 (P6-02 L-R8, P6-03).
- A role or value added to an existing event kind is a catalogue change with no schema bump; a new code in a stored column bumps the schema even with no DDL (FA-03a R-g7; schemas 13, 19, 21).
- `HistoryView::load` runs the digest reader first. A hand-made test world must pass the digest reader: stub worlds write table `biome`, and rows are in year order (P6-01).
- History's `site` table (kinds 1 to 10) is never written by derivation; derived sites are in `derived_site` (kinds 11 to 16) and `SiteIndex` joins the two (P6-04 L-S1). `settlement.owner_civ` is 0 for every ruin: a ruin's realm is its realm of record from `settlement_census` (P6-07b).
- `DivineView::hidden_in` returns a span that goes stale; do not hold it (FA-02 audit A2).
- `gdext-terrain-check` reads history through `MarkerIndex`, `Timeline` and the colour API, so a stage that changes those, or moves settlement pads (its check T143 pins field hashes), keeps it green and tells the 3D track.

Heights and geography:

- Stored elevation units are 4 cm above sea level and 1 dm below. Every reader converts through `height_mm`, `water_depth_mm`, `HEIGHT_LAND_MM`, `HEIGHT_SEA_MM` (`worldgen/stages/elevation.hpp`) and prints through `height_text` or `format_layer_value`; height columns keep their `_dm` names (P1-07).
- The stored `walk_area` keeps its cells; the runtime decides what can be walked from the true slope.

Data, goldens and pins:

- An absent optional data field gives the earlier rule, and a stage that adds fields says whether the content hash includes their defaults.
- A change to any shipped file under `game/data` moves the content hash, and with it `p3-01-data.txt`, the pin in `history_alliances_data_test.cpp`, the three `*-worlds.txt` files and the copies in the test data roots under `worldgen/tests/data/`, which carry the shipped derive tuning (P6-08d).
- Lead ruling L-M1: a golden that carries the generator or schema version is re-recorded from its Python reference with only the version constants changed; the gate is that no other line differs. P6-09a extends this to catalogue rows and counts (`docs/reviews/p6-09a-lead-rulings.md`).
- Every derive tuning field is written as a `meta` key, and the reader recomputes what it checks from those keys.
- Identity goldens (`p1-07-identity.txt`, `p6-NN-identity.txt`) record a past version and are not re-recorded.

Paul's standing decisions:

- No boring worlds: besides shares of worlds, every stage states and measures a floor for its poorest world, and reports that world by seed.
- Jogs and switchbacks of roads in rough ground are wanted character. Roads never cross water without a bridge or ferry, and never run through buildings.
- The 2D viewer shows everything (hidden cults, lost artifacts); hiding is the game's job.
- Art licences: CC0, CC BY or CC BY-SA only; AI-generated assets are allowed. The art folder outside the repository is Paul's; never modify it.
- Interiors of dungeons, holds and other sites are stored in the world file as room graphs (a recorded deviation from design section 7).
- Paul's commits and the design agent's land on `main` at any time: fetch before every merge or push, never overwrite uncommitted files in the main checkout, never `git add -A`.

## Open items the next stages must act on

- **Questions for Paul:** `docs/questions-for-paul.md` (none open on 2026-12-27).
- **After P6-09a:** history is closed again at 0.61.0; older suites run their shipped-world cases on the control data root without the four new kinds (`chrono_test::shipped()`; `shipped_061()` is the real `game/data`; lead ruling L-A42 in `docs/reviews/p6-09a-lead-rulings.md`), and a new test of 0.61.0 history uses `shipped_061()`. Tell the 3D track when it resumes: its check T172 was loosened (L-A51) and T143 re-recorded.
- **After P6-09b and P6-09e:** stage `matter` runs last and must stay after `hooks`; a stage that adds hooks moves its `matter_hook` rows, and a stage that adds a party (an outlaw camp) may add an actor or a side. Older suites exclude the `matter*` tables from their identity comparisons. `MatterSide::co_leads` is recomputed at load and is not stored. Paul's direction on quests and his decisions Q-P6-09e-1 to 9 are in proposals. Tell the 3D track: `MatterIndex` exists, nothing to draw yet.
- **P6-10, the phase close,** collects what each stage left. The lists are the closing sections of the specs: P6-02 section 27, P6-03 32, P6-04 32, P6-04a 29, P6-05 31, P6-06a and P6-07 and P6-07b (closing sections), P6-07a (audit advisories), P6-08 31, P6-08b 30, P6-08c 31, P6-08a 32, P6-08d 26, P6-09 29, P6-09d (closing section), P6-09a 26, P6-09b 29 (items 11 to 22, with lead rulings L-B22 and L-B25), P6-09e 29 (with lead rulings L-E45 and L-E47), and FA-05's closing section. Decided for it by Paul: an empty fallen hold gets a mid-tier tenant and a modest prize, capped per world (Q-P6-09d-6); site plans in the 2D viewer, with a built-in legend and scale bar for `render --site-plan` and `--hold-plan`; the generator chooses and stores Ollie's town (Paul, 2026-12-27); a matter kind "a realm divided", which may be a world's great matter (Q-P6-09e-9; a new kind code, so a schema bump).
- **Not yet run since P6-04, by the gate:** the full debug suites, most slow suites and CI scope `full`. They run at the phase close, and a fault found there is traced through the phase's stages.
- **Unproven outside fixtures:** ferry roads, the remnant rule of spellbooks and forced joins in holds occur in no default world of 200.
- **2048 worlds:** artifacts and orders sit at their caps and a world costs about 114 s of processor time (P6-05 validation); whether 2048 becomes the default is Paul's open question (Q-V3D-13-7).
- **3D track, when it resumes:** reading `RoadIndex`, `PlanIndex` (a levelled pad follows the plan centre, up to 240 m from the settlement's cell), `RockIndex`, `SkyIndex`, `LandMarkIndex` and the structure tables; old roads shown broken down; trees thinned around towns.
