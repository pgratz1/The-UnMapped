# P1-07 Mountain height: determinism audit

Branch `p1/07-mountain-height` at 4832da88, against `fa/04-knightly-orders`. Generator 0.40.0, schema 20, world
report v3. Read: the output-path diff (`worldgen/`, `tools/worldgen-cli/`, `tools/ci/` without tests), spec
sections 3, 7 and 12, `docs/reviews/p1-07-integration-notes.md`. Nothing built or run but the lint.

## Checked

- **Lint:** `determinism_lint.py`: 217 C++ files, 16 CMake files, 0 findings. No build flag, `game/data`, `extern/`
  or `tools/ci/` change.
- **No floating point.** New code: `height_mm`, `water_depth_mm` (one integer multiply each, `constexpr`),
  `land_metres2` (unsigned div and mod by 25), `height_text`, `heights_list`, `true_tan4` (`isqrt_u64`, integer
  division), the 2-argument `format_layer_value`. The labels `15.6` and `21.8` are string constants, not computed.
- **No stage or history reader of the conversion.** `height_mm`, `water_depth_mm`, `HEIGHT_LAND_MM` and
  `HEIGHT_SEA_MM` have no caller in `worldgen/src` or `tools/worldgen-cli` (only `static_assert`s, one in
  `geography.cpp` tying the `land_above_m` labels to the stored thresholds). The stage files changed are comments
  only (`hydrology.cpp` two comment lines; every `stages/*.hpp`, `geo/*.hpp` hunk is comment text). The callers of
  `height_text` and `true_tan4` are `inspect/geography.cpp` (`[geography]` of `report`) and the catalogue's legend
  and value texts (viewer); `render.cpp` takes only palettes from the catalogue, so no PNG byte moves.
- **Overflow.** `height_mm`: 100 e is exact for |e| < 9.2 x 10^16 (comment says 2^56; true); all inputs are i16.
  `land_metres2` never forms 4 e. `tenths` uses an unsigned magnitude, so `INT64_MIN` is safe. `true_tan4`:
  `require_s2` admits S2 < 2^34, so `10^8 x S2 < 1.72 x 10^18 < 2^63`; G8's S2 < 2^33 gives the spec's `< 2^60`.
- **Rounding and negatives.** `height_text`: e > 0 goes through unsigned arithmetic (two digits, `.0` padding for
  fractions 0 to 8); e <= 0 through `tenths` on the magnitude, so no signed division of a negative value. `true_tan4`
  rounds `floor(10^4 sqrt S2)` half up with unsigned division. All identical on GCC, Clang and MSVC.
- **Readers refuse schema 19.** `reader.cpp:316` refuses any `user_version` other than `SCHEMA_VERSION` (20);
  `writer.cpp` stamps both the pragma and `meta.schema_version` from the one constant.
- **Goldens.** Script over `git diff fa/04-knightly-orders..HEAD -U0 -- worldgen/tests/golden/`: outside the new
  `p1-07-identity.txt` every changed line is `<case> table meta <sha256>` (68), `<case> summary|full <sha256>`
  (history report hashes, 48 pairs across `h*`, `civs4-*`, `geo-*` cases) or the `p3-07-report.txt` header naming
  the version (2). No layer, other table, stats or dump line changed. Matches lead ruling L-M1.

## Findings

No defects.

- **A1 (advisory).** `true_tan4`'s guard (S2 < 2^34) is twice the bound the spec's `S2 x 10^8 < 2^60` assumes
  (S2 < 2^33). Safe (product < 2^61), but the comment in `geography.hpp` and spec 7 state different bounds; align
  the text in the as-built revision.
- **A2 (advisory).** `height_mm` and `water_depth_mm` are `noexcept` with no range check. Fine for i16 inputs; if
  gdext or P6 ever passes a derived int64 (sums, squared terms), add a guard or narrow the parameter to `int32_t`.
- **A3 (advisory).** The one-argument `format_layer_value("water_depth", v)` now prints `<v> units deep`. Viewer
  text only (not in `report`, `hash` or any golden), so outside the cross-platform contract; noted so that no
  future report line uses it.

No lint rule added: the only new hazard class (a stage reading the presentation conversion) is not a determinism
hazard, and the identity golden `p1-07-identity.txt` guards the bytes directly.

## Verdict

**PASS.**
