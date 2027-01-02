# P6-09f audit fixes: viewer notes

Viewer engineer, 2027-01-01, from the engineer's report to the lead. Spec sections 7 (viewer line) and 8. Build `linux-gcc-release-gdext`, arm64, GCC.

## What was built

- **`gdext/src/terrain/texture_set.hpp`, `.cpp`**: `RockMap`, `RockCombined`, `combine_rock_maps` as spec 8: `std::nullopt` for `side` < 1, any map not `side` by `side`, or byte counts other than 4·side² (diffuse), side² (rough), 4·side² (normal), computed in 64 bits; else the albedo with the roughness in the alpha byte and the linear mean of the diffuse RGB as before.
- **`gdext/src/terrain/terrain_preview_crags.cpp`**: `load_rock_arrays` converts the three images first, then passes the post-conversion sizes with side 1024; a null image or `std::nullopt` takes the existing warning and flat-colour path. The roughness height is now checked.
- **`gdext/src/viewer/history_state_matter.cpp`**: `matter_hovers_shown()` uses `worldgen::inspect::matter_visible(year_, end_year())`; `matter_visible` was added to `inspect/matter_index.hpp` with the spec's comment.

## Results

| Check | Result |
| --- | --- |
| Extension, `gdext-terrain-tests`, `gdext-trace`, `worldgen-cli` build | pass, warnings as errors |
| `gdext-terrain-tests` | 440 passed, 0 failed, 4 skipped, including the 4 cases of `rock_maps_test.cpp` (T19) |
| `gdext-headless-check` | fails at W2 in this tree: Paul's local `override.cfg` (viewport stretch) is in the run copy; the same script passes twice on a copy without it (L-F11) |
| `gdext-terrain-check` | fails at T264 in 4 unmodified runs, the failing step and the reported jump varying between runs: a race in the check itself (L-F11); no baseline build without this change was run |
| T143 field hashes | held: `2e5f49469241b5d0 0dec45899d6fae57 8adc8ca5fadcb727`, reached with a scratch copy of the check that continues past a step whose only failure is T264; every other step through T301 passed and the rock materials report "loaded" |

"No drawn byte changes" rests on the unchanged arithmetic, T19 and that "loaded" line; no pictures or texture bytes were compared before and after. MSVC, Clang and the sanitizer were not run; CI run 53226963867 covers them.

## For the 3D track

`load_rock_arrays` changed and `combine_rock_maps` is in `texture_set.*`; `inspect::matter_visible` is the rule for showing a great matter in any view; T264's likely fix is `wait = true` in the check's wind loop (`terrain_check_wind.cpp` about line 277, `terrain_preview_wind.cpp` 135 to 190).
