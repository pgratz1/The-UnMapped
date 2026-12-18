# P6-07a rock character: validation

Generator 0.53.0, schema 29, branch p6/07a-rock-layer (validated on a8dc1b60 plus the audit commit 2b5ed1bc, which changes lint only). Logs and images: `~/.cache/the-unmapped/out/p6-07a/validation/`. No source or golden file was changed; no test fix was needed.

## Results

| Item | Result |
| --- | --- |
| `linux-clang-asan`, full default suite | 186 of 186 pass, 11,582 s (3 h 13 min, machine under load). Longest: `-floor-property` 877 s, `-routes-property-a` 722 s, `-close-property-a` 717 s, `-orders-fa04a-property-a` 684 s. `-rock-property` 343 s, `-rock-golden` 113 s, `-rock` 90 s |
| `linux-clang-release`, `linux-gcc-debug`, `linux-clang-debug`: entries matching `rock`, `golden`, `partition` (24 each) | 24 of 24 pass on each (726 s, 610 s, 801 s). Longest: `-faiths-golden` 276 s, `-rock-property` 205 to 295 s, `-vassalage-golden` 265 s |
| `world-hashes.sh local`, five Linux presets | all 23 cases identical across the five presets |
| `world-hashes.sh expect`, each of the five presets | 23 of 23 ok, 0 bad |
| Extension (`linux-gcc-release`, `UNMAPPED_BUILD_GDEXT=ON`, `UNMAPPED_BUILD_TERRAIN3D=ON`, own build dir) | `gdext-headless-check` 158 s, `gdext-terrain-check` 621 s (limit 900 s), `gdext-terrain-tests` 112 s: all pass |
| Rock census gap: `rock.speckle_cells`, seeds 0 to 199 at 1024 | min 0 (seed 72), median 6, max 12 (seed 160) |
| Reference `check-world` (with `--cli`), seeds 0 to 9 at 1024 and 0 to 4 at 512 | 15 of 15 pass (rc 0) |
| Images, seed 42 at 1024 | `seed42-1024.rock.png`, `seed42-1024.rock_type.png` in the validation folder; the rock composite shows districts with borders and the six characters, mountains varied, lowlands mostly one tone |

## Goldens re-run end to end (integration had only edited their constant lines)

Each reference was run with its own `golden --check` against input worlds generated here with the 0.53.0 `linux-gcc-release` CLI (or, where noted, the existing inputs).

- `p6-02-roads.txt`: `p6_02_roads_reference.py golden --check --inputs` on nine fresh worlds (roads-small 0 to 4, roads-sea 8, zero 0, shipped 0 and 1): "golden current". The replay of every world gave 0 differences (4 min 50 s).
- `p6-06a-ferries.txt`: fresh shipped 57 at 1024: "same".
- `p6-04a-prizes.txt`: with `use_052()` and the existing P6-04a inputs: "same".
- `p6-07-hooks.txt`: `golden --check --052` on 0.53.0 worlds generated with `--until spellbooks` and the five hook tables dropped (the reference stamps them itself): "same". Note: the reference needs worlds without hook tables, which a 0.53.0 world always has, so the inputs must be stripped as above.
- `p6-07b-floor.txt`: NOT reproduced, but the cause predates 0.53.0. Every difference (16 lines removed, 19 added) is an `hgrid` line (the hand grids of the hook polish: for example `t1-cast` gives `g3:1 ... fb0` where the golden has `g4:20 ... fb1`, the polish fields read as off). All world-case, constant, field and key lines are identical. A copy of the tree at 15ac8d5b (0.52.0, before integration) run the same way gives the same difference, so it is not caused by the 0.53.0 constant edits. The C++ `-floor-golden` entry reads the golden and passes on all presets. Cause not traced; I suspect the order in which `p6_07b_floor_reference.py` and `p6_07_hooks_reference.py` apply `use_052()` to the grid tuning defaults. For the test writer, not a generator defect.
- `p3-07-report.txt`: `p3_report_reference.py --version 0.53.0 golden -` reproduces the committed file byte for byte (8,833 lines). Its inputs are the 0.52.0 worlds stamped 0.53.0 (`stamp-inputs`, meta only), so the moved hashes are explained by the version stamp by construction; independently, the C++ history report golden entries pass on all presets against real 0.53.0 worlds.

## Defects

None in the generator. One reference inconsistency (floor hgrid lines, above), already present at 0.52.0.

## Not run

Slow suites other than `-slow-rock` (run by integration), debug and clang-release full suites (the gate asks only for the stage, golden and partition entries there), CI scope `stage`, Windows.
