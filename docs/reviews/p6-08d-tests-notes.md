# P6-08d the sky table: test writer's notes

Spec: `docs/specs/p6-08d-sky-table.md` r1 (Paul's Q-P6-08d-1 to 6 as recommended). Written from the spec alone, before and
apart from the implementation (branch `p6/08d-tests`).

## Files

| File | What |
| --- | --- |
| `worldgen/tests/reference/p6_08d_sky_reference.py` | The independent reference: sine, day table, moon, tide order (enumeration, spread, sort, pick, fill, ladder), asterisms and their checks, `sky_ranges`, constellations, separation, meta keys, `[sky]` block, `render --sky` pixels, reader checks SK0 to SK10, corrupt copies. Commands `golden [--check]`, `vectors`, `identity [--check]`, `check-world DB [--tuning shipped|NAME|DIR] [--data DIR] [--cli PATH]`, `dump`, `census DIR`, `selfcheck` |
| `worldgen/tests/golden/p6-08d-sky.txt` | Constants, fields, meta keys, sine and rdiv vectors, `lst`, draws, the shipped day table (seed 7), the 63 presence sets, nine hand pantheons, asterism choice, the data-check messages, eight world cases (five tables, nine meta keys, `[sky]`, `render --sky` 1 and 8 hashes), the reader corruptions (`reader_sql`/`reader`) and the tight fixtures |
| `worldgen/tests/golden/p6-08d-identity.txt` | `hash --detail` (without `file`, `schema`, `table meta`, the five sky tables) and both history report hashes of shipped seeds 0 and 1 at 1024, from worldgen-cli 0.57.0 |
| `worldgen/tests/data/sky/{sky-small,sky-field,sky-tight,sky-overlap}/derive/sky.toml` | Fixtures of 22.4 (every field, in the order of 8) |
| `worldgen/tests/derive/p6_08d_checks.hpp` | Port (namespace `p608d_f`): sine, day row, fields, meta keys, golden readers, table lines, invariants of 19, floor SY5 and SY6; no new API |
| `worldgen/tests/derive/p6_08d_api.hpp`, `p6_08d_api_impl.hpp` | The adapter (namespace `p608dapi`) and its binding to the engine |
| `worldgen/tests/derive/derive_sky_p608d_test.cpp` | `worldgen-tests-sky`: fixtures, `sky_ranges` and `asterism_shape` messages, schema 33 refused, 43 meta keys, `--until`, SK0 to SK10 on 21 corrupt copies, SkyIndex queries, `sky_tide_text`, report v17, `render_sky` buffer |
| `worldgen/tests/derive/derive_sky_p608d_unit_test.cpp` | `worldgen-tests-sky-unit`: sine, rdiv, lst, day table (port now, engine at integration), 63 presence sets, hand pantheons, SKY_* constants |
| `worldgen/tests/derive/derive_sky_p608d_golden_test.cpp` | `worldgen-tests-sky-golden`: golden constants; the shipped god rows; world cases sky-small 0 to 4, sky-field 0; slow: shipped 0, 1 at 1024 |
| `worldgen/tests/derive/derive_sky_p608d_property_test.cpp` | `worldgen-tests-sky-property`: shipped seeds 0 to 9 and elf,orc 0 to 4 at 512, threads 1 and 4; slow (`worldgen-tests-slow-sky`): identity at 1024, seed 3 at 2048 |
| `tools/worldgen-cli/tests/cli_sky_p608d_test.cpp` | `worldgen-cli-tests-sky`: `--until creatures`/`sky`/full, report v17, `render --sky` 1 and 8, the refusals, sky-tight and sky-overlap |

CMake: the four files and their `SHARD` lines (`sky`, `sky-unit`, `sky-golden`, `sky-property`) and `SLOW slow-sky` in
`worldgen/tests/CMakeLists.txt`; `cli_sky_p608d_test.cpp` and `SHARD sky` in `tools/worldgen-cli/tests/CMakeLists.txt`.

## Integration

1. The engineer's `game/data/derive/sky.toml` and `game/data/asterisms/`.
2. Bind `p6_08d_api_impl.hpp` to the real API (adapt that file only). Names assumed from spec 12 and 16, GUESS where the
   spec gives no signature:
   - `worldgen/derive/sky.hpp`, namespace `worldgen::derive` (GUESS, as `rock.hpp`): `SkyTuning` with one integer member per
     field of 8 named as the field (GUESS); `sky_sin_q30`, `sky_cos_q30`, `sky_sin_q14`, `sky_cos_q14`, `sky_rdiv`,
     `sky_lst(day, minute)`, `sky_day_rows(tuning, seed)` returning rows with the members of `SkyDay`,
     `sky_tide_order(span<const db::GodRow>, span<const db::RaceRow>, seed, tuning)` returning `level` (0 when not full),
     `skeletons`, `pick`, `gap_min`, `gap_max`, `god_of_tide[15]`, `kind[15]` (GUESS: spans, index 0 = tide 1),
     `sky_tuning_from(ContentSet)`, constants `SKY_DAYS`, `SKY_TIDES`, `SKY_TIDE_DAYS`, `SKY_RUN_LIMIT` (GUESS names).
   - `worldgen/inspect/sky_index.hpp`: `SkyIndex` and the structs exactly as spec 12; `sky_season_word`, `sky_tide_text`.
   - `worldgen/inspect/sky_draw.hpp` (GUESS header): `render_sky(const SkyIndex&, int tide)` returning RGBA bytes,
     1024 x 1024 x 4, rows from the top (GUESS).
   - `sky_tables_problem` is reached only through `SkyIndex::load`'s first error.
   - The data kind's directory `asterisms/`, one `[asterism.<id>]` table per definition (GUESS, as other kinds).
3. Uncomment `#define UNMAPPED_P608D_API 1` in `p6_08d_api.hpp` and in `cli_sky_p608d_test.cpp`.

Before that every case needing 0.58.0 returns with a MESSAGE; the port-against-golden cases, the fixture cases, the
shipped god rows and the identity (on 0.57.0 itself) run now.

What could not be compiled or run: `p6_08d_api_impl.hpp` (needs the engine headers). The five test files compile
(`-fsyntax-only` with the flags of a 0.57.0 `linux-gcc-release` tree, switch off); nothing was linked or run in C++. The
older references (`p3_data_reference.py` and the kind `asterism`, the id `sky`, 22.2) and the re-recording of older
goldens by L-M1 are left to integration and validation.

## Readings (S-n in the reference)

- **S-1** Spec 8 says 36 fields, but its table lists 34; 11.3's "45 keys" is then 43. The tests use the table: 34 fields,
  43 meta keys.
- **S-2** `sky_ranges` messages in the order: the min/max pairs in field order, heart, moon, spacing.
- **S-3** "Canonical id order" for asterism ties: ids ascending bytewise.
- **S-4** `sky.creator_gap_min/max` are 0 at levels 2 and 3 (no ordered creators); at level 1 with p >= 2 they are the
  chosen order's gaps also when `spread` is 0.
- **S-5** The stage's separation fatal: within-god pairs first (gods ascending, pairs by star id), then pairs of different
  gods by id; the message names the smaller god first.
- **S-6** Field star declination: `sky_sin_q30(6300, 25200)` is exactly 2^30, so the binary search always finds a d.
- **S-7** `[sky]` without a full pantheon prints `-` for `order_level`, `order_skeletons`, `tides`, `tide_camps` and
  `creator_gaps`; `tides` are god ids, `tide_camps` the codes 0 to 2.
- **S-8** `render --sky`: inside the horizon d^2 <= 499^2, the ring 499^2 < d^2 <= 500^2 (d from (512, 512)), outside
  black; ticks in the ring colour at N (x 512, y 12 to 23), S (y 1001 to 1012), E left (x 12 to 23, y 512), W (x 1001 to
  1012); lines by the all-octant Bresenham with `err = dx + dy`; a disc is every pixel with dx^2 + dy^2 <= r^2; everything
  clipped to the image; alpha 255; the hash is SHA-256 of the RGBA rows from the top.
- **S-9** Asterism files: `asterisms/*.toml`, tables `[asterism.<id>]`.
- **S-10** Reader checks run SK0 to SK10 in order; within SK2 the row checks, then "every god once"; SK7's heart is
  strictly brighter than every figure star.
- **S-11** SK10 recomputes stars from `gx`, `gy` and the heart's role, not from the asterism.
- **S-12** The shipped pantheon (ids, camps, domains, races) is read from a 0.57.0 world; a golden-test case checks it.
- **S-13** Hand pantheons: `level2` (present creators awaken G, E, G, E, G; ten evil gods), `level3` (one more evil god).
- **S-14** `sky-tight` as 22.4 writes it (jitter 20) fails `sky_ranges` (60 < 3 x 20 + 14 + 3), so it never reaches the
  stage's fatal; the C++ test expects the data check. The added fixture `sky-overlap` (dec 4200 to 4200, scale_min 1000,
  unit_su 120) passes the check and reaches the fatal on seeds 0 to 4.
- **S-15** Corruptions are made for one check each; SK3 names the first tide of the run, SK4 the tide of the first creator
  (in awakening order) whose tide is below its predecessor's.
- **S-16** SY8 says longest day 52 and shortest 157, but 15 defines them as the first day with the extreme `day_minutes`,
  and days 51 to 54 all have 960 (156 to 159 all 480). The golden records 51 and 156; the property test checks that day 52
  holds 960 and 157 holds 480.
- **S-17** `render --sky` with `--out PATH` writes one file whose name holds `.sky-<t>.png`.
- **S-18** SK1 recomputes `moon_age` from the tuning and the seed; the stored `sky.moon_new_day` is SK10's.
- **S-19** The ladder is cumulative: level 3 drops H4 and H5.
- **S-20** `sky_constellation.stars` counts the god's figure and loose stars; `lines` its lines.
- **S-21** A field star is tested against constellation stars only, not other field stars; a dropped loose star keeps its
  index j for later `seq` values.

## Findings for the lead

1. **SY4 cannot hold for default worlds.** With all six peoples present the spread filter leaves C = 16 skeletons (the spec
   expects "well above 24"); the free good gods (oaths, lore) can only stand at tides 1, 2, 3, 14 and the free neutral gods
   (craft, wild) at 1, 2, 3, 10, so "each in at least 5 distinct tides" fails, and there are at most 16 x 2 x 2 = 64 orders,
   so "at least 50 distinct tides lines" is at the edge. The reference's enumeration matches 5.4's example and its gaps
   2 and 4.
2. **SY8's 52 and 157** (S-16).
3. **36 fields** (S-1) and **sky-tight** (S-14).

## Measured with the reference (0.57.0 worlds)

`selfcheck` passes: level 1 for all 63 presence sets, gaps 2 and 4 with all six, the sine within 1e-8, the named days,
the witness and example of 5.4 satisfy H5, the shipped asterisms clean and one per god, the golden reproducible.
`check-world` on elf,orc seeds 0 to 4 at 512, seed 3 at 2048 and seed 0 at 1024: no invariant broken, no loose star
dropped; smallest gap between constellations 631 su (9.0 degrees) over those 13 worlds.

## Re-recording

- `python3 -B worldgen/tests/reference/p6_08d_sky_reference.py golden` (then `golden --check`): needs the 0.57.0 input
  worlds under `~/.cache/the-unmapped/out/p6-08d-tests/in/` (`chron-S-512.db`, S = 0 to 4: `generate --seed S --map-size
  512 --data game/data --until chronology`; `shipped-S-1024.db`, S = 0, 1: full worlds), or `--inputs DIR`. Any later world
  with the same god and race rows and seed serves, since the stage reads nothing else.
- `identity`: only from a 0.57.0 CLI (`--cli PATH`) on the two 1024 worlds; never from a later generator.
- Never regenerate either to make a C++ test pass.
