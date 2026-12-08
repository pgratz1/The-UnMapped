# P1-07 Mountain height: integration notes

Branch `p1/07-mountain-height`, implementation 395abbd1 and tests 4f0d5bee merged (4198e855). Generator 0.40.0,
schema 20, world report v3. Scripts and logs: `~/.cache/the-unmapped/out/p1-07-int/` (`gold.sh`, `logs/`).

## Lead ruling L-M1

Replaces the spec's "every per-stage golden unchanged" (10.1). The history report prints `generator_version` in
`[settings]`, and fixture worlds carry the generator and schema versions in `meta`, so a golden that holds a
`table meta` line or a whole-report or whole-world hash is re-recorded at 0.40.0, as at every version bump: from its
Python reference only, with only the version and schema constants changed. Gate: in `git diff` of
`worldgen/tests/golden/` every changed line is a `meta` line, a report hash line or a header comment naming the
version.

## References

- `p3_report_reference.py`: `STAMP_040`, `stamp_version()` and `stamp_schema()`. The 0.39.0 rules run unchanged
  (`use_version("0.39.0")` stays the default); only the version written into fixture meta, into the meta of the
  report inputs built by `build-inputs` (generator and schema), and into the golden header reads 0.40.0 and 20.
  `build-inputs` accepts a source stamped either version. With `STAMP_040 = False` the reference reproduces the
  0.39.0 hashes (checked on the h12-v3 claim-note world: `f484a672...`, `cb01ff86...`).
- `p4_timeline_reference.py`: fixture meta takes `prr.stamp_version()` and `prr.stamp_schema()`.
- `fa_04_orders_reference.py`: `SCHEMA = 20` (the constant is not read anywhere).

The report inputs were rebuilt by `p3_report_reference.py --version 0.39.0 build-inputs` from FA-04's C++ source
worlds (`fa-04-int2/report-src`, 0.39.0; geography and data are byte-identical at 0.40.0, T1), so every input world
holds meta 0.40.0 and 20.

## Re-recorded goldens (from the references, `gold.sh`)

| File | Lines changed |
| --- | --- |
| `p3-07-report.txt` | 119: 87 `<case> summary|full <sha256>` report hashes, 31 fixture `table meta` lines, the header (generator 0.40.0) |
| `p4-01-timeline.txt` | 32 `table meta` lines |
| `p4-04-markers.txt` | 1 `table meta` line (t2-markers) |
| `p4-05-browser.txt` | 1 `table meta` line (t3-browser) |

No layer, other table, event, stats or dump line changed. The headers of the markers and browser goldens still name
0.39.0 (their reference prints `--version`); left as they are.

C++ literal from the reference: `history_report_v3_test.cpp`, the h12-v3 claim-note hashes (reference `fixture
h12-v3`, the test's SQL, `report --level summary|full`): `d6459b5b...` and `0d4cb2a3...`.

## Test expectations corrected

- `inspect_geography_test.cpp`: two `land_above_m` lines still had the v2 labels; now `20:` to `800:` (spec 7).
- `db_writer_reader_test.cpp`: the "above this build" refusal cases used schema 20; now 21.

Nothing loosened. No implementation code changed; no API name needed adapting.

## As built

`height_text(0)` is `"0.0"` (spec 3.2: e <= 0 takes one decimal), so the hypsometric legend's 0 stop reads `0.0 m`,
not the `0.00 m` listed in 8.2. The spec's 8.2 list should be corrected in its as-built revision.

## Left for validation

`ctest --preset linux-gcc-release`: 115 of 117 pass. `worldgen-tests-other` (`db_determinism_test.cpp`,
`stages_pipeline_test.cpp`: the no-data world hashes) and `worldgen-cli-tests-other` (`cli_golden_test.cpp`,
`cli_p1_generate_test.cpp`: `p0-worlds.txt`) fail only on the world hashes validation records. Debug, clang and asan
presets and the slow suite not run.
