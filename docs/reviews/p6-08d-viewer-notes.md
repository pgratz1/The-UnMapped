# P6-08d the sky table: viewer notes

Stage P6-08d (generator 0.58.0, schema 34, world report v17) adds the pipeline stage `sky` and five tables. No viewer feature is part of the stage; the 3D track will read the tables later through `worldgen/inspect/sky_index.hpp`.

## What ran

Branch `p6/08d-sky-table` at 2bbaaf2c, a separate build tree `linux-gcc-release` with `UNMAPPED_BUILD_GDEXT=ON` and `UNMAPPED_BUILD_TERRAIN3D=ON` (clean build 1,652 s on a shared machine), Godot 4.7.2-stable headless, `ctest -R gdext -j 2`:

| Entry | Result | Time |
| --- | --- | --- |
| `gdext-headless-check` | passed | 100 s |
| `gdext-terrain-tests` | passed | 98 s |
| `gdext-terrain-check` | passed | 876 s (limit 900 s) |
| `gdext-prop-room-check` | passed | 3 s |
| `gdext-vr-script-check` | passed | 0.2 s |

## Changes

None. No check in `gdext/` pins the generator version, schema, report format or the stage and table lists in a way the new stage breaks.

## Open

`gdext-terrain-check` again ran 876 s of its 900 s limit (877 s at P6-08a), with `-j 2` and another agent's builds on the machine; the margin is thin and the entry should be split or its limit raised before the next stage adds terrain checks.
