# P6-07a rock character: test writer's notes

Spec: `docs/specs/p6-07a-rock-character.md` r1. Written from the spec alone on branch `p6/07a-tests` at generator 0.52.0;
the implementation branch `p6/07a-impl` and its output were not read.

## Files

- Reference `worldgen/tests/reference/p6_07a_rock_reference.py` (numpy, int64 only; floor division by numpy `//` and
  `%`, which floor for int64 as the spec's div and mod): `golden [--check]`, `identity [--check] [--inputs DIR] [--cli]`,
  `vectors`, `fixtures`, `check-world DB [--tuning shipped|plain|forced|DIR] [--cli]`, `dump`, `census DIR [--jobs N]`,
  `selfcheck` (0 failures). It recomputes the layer, every row, the 62 meta keys and the `[rock]` lines from a world's
  `elevation`, `water` and `ore` layers. A scalar field with injected node values and sites (the worked example of 5.4,
  the brute-force exactness check, the vectors) and a numpy field for whole maps, checked against each other on random
  points; a vectorised decoder of the layer codec, checked against `p0_world_check.decode_blob`.
- Fixtures (18.4): `worldgen/tests/data/rock/derive/rock.toml` (rock-small, the shipped values),
  `rock/plain/derive/rock.toml`, `rock/forced/derive/rock.toml`, all 59 fields in the order of 8 (written by
  `fixtures`). Hand grids `worldgen/tests/data/rock/grids.txt`: six speckle grids (a checkerboard shows the pass reads R
  only) and eight draw grids with hand-worked rows (reroll west and north with k 4 and 5, a reroll kept whatever it
  gives, the spec's pick example, a negative numerator in the type factor that truncation would get wrong, both clamps, a
  floor with a donor tie, no donor, a type with base 0).
- Goldens: `worldgen/tests/golden/p6-07a-rock.txt` (constants, streams, codes and colours, fields, fixtures, meta and
  report keys, `rock_shares` vectors, s(t) for t 0 to 399, keys, node values, sites and field points for seeds 0 and 42,
  lattice sizes, ranks, picks, densities, weights, the worked example, the grids, world cases rock-small 0 to 4 at 512
  and shipped 0 and 1 at 1024 with rows, table and layer hashes, three meta keys, the `[rock]` lines and four sample
  rows, and the reader lines of 19 corrupt models of rock-small 0); `p6-07a-identity.txt` from 0.52.0 (shipped 0 and 1
  at 1024, `hash --detail` without `file`, `schema`, `table meta`, `table layer`, and both history reports without
  `generator_version`). `golden --check` and `identity --check` reproduce both.
- C++: `worldgen/tests/derive/p6_07a_checks.hpp` (the port, no new API), `p6_07a_api.hpp` (switch `UNMAPPED_P607A_API`,
  commented out), `p6_07a_api_impl.hpp` (GUESS bindings; not compiled until the switch is on), tests
  `derive_rock_p607a_test.cpp`, `_unit_test.cpp`, `_golden_test.cpp`, `_property_test.cpp`,
  `tools/worldgen-cli/tests/cli_rock_test.cpp` (own switch). CTest entries `worldgen-tests-rock`, `-rock-unit`,
  `-rock-golden`, `-rock-property`, `worldgen-tests-slow-rock` (suite `rock-slow`), `worldgen-cli-tests-rock`.
  Before integration the port's cases run on 0.52.0 worlds (the golden's vectors, grids, world cases and reader lines;
  the invariants on seeds 0 to 9 at 512 and the forced world; the identity's detail lines in the slow suite); every case
  that needs the stage returns with a MESSAGE.

## What integration must switch on

1. `game/data/derive/rock.toml` and its copies in every test data root with the kind `derive`; `p3-01-data.txt` by L-M1.
2. Bind `p6_07a_api_impl.hpp` to the real API. Names marked GUESS: `RockTuning` members named as the fields,
   `rock_tuning_from(content)`, `rock_tuning_from_meta(getter)` returning `{tuning, bad_key}` as marks does, the int32
   size argument of `rock_lattice`, `rock_site` returning a pair, `rock_layer` returning the u16 cells, `rock_mid_rank`
   and `rock_pick` on spans, and `render_composite_rock(world, Composite, scale)` returning a `Result` of RGB bytes.
3. Define `UNMAPPED_P607A_API` in `p6_07a_api.hpp` and in `cli_rock_test.cpp`.
4. The identity of both history reports at 0.53.0 is not checked in C++ (only the detail lines): run
   `p6_07a_rock_reference.py identity --check --inputs DIR --cli <0.53.0 cli>` with the 0.53.0 worlds of shipped 0 and 1
   at 1024 in DIR as `shipped-S-1024.db`, or rely on `world-hashes.sh`.
5. `check-world DB --cli <cli>` on 0.53.0 worlds compares the stored layer, rows, meta keys and the report's `[rock]`.

## Readings (R-n in the code)

- R-1 The steering features of 6.2 are f_steep from S, f_height from H and f_ore from O (6.1 defines the three values,
  6.2 names the three features, the spec never pairs them in words).
- R-2 Floor, types (7.2): "likewise ... If there is none, stop" is read literally: the first missing type with no donor
  ends the type step, even if a later type would have one. For characters stop and skip are the same (donors do not
  depend on c); for types they differ because of the base > 0 condition. Grid `floor_types_stop` tells them apart. If
  the lead prefers "skip this type", the grid and `draws` in the reference and the port change in one line each.
- R-3 The speckle pass is the spec's (single cells whose four neighbours agree). See RC3 below.
- R-4 rock-small holds the shipped values, so its 512 worlds are the shipped worlds; the golden's world cases use
  `generate --data game/data` at 0.52.0.
- R-5 The library offers no seam for injected draws, a hand-made R or hand-made features (10), so the worked example,
  the speckle grids, the draw grids and the floor are checked on the port only; the engine meets them through RK5 and
  RK6 on generated worlds and through `rock_pick`, `rock_mid_rank`, `rock_warp`, `rock_site`, `rock_field_district` and
  `rock_layer`.
- R-6 Invariant 5 (second run, four threads) is checked on seeds 0 and 1 and the forced world, not on all ten seeds.
- R-7 RK1 with a missing last row names the first missing id (`r<L^2> is out of place`); a missing middle row names
  the row found in its place (`r6` when 5 is deleted).
- R-8 A missing or non-canonical `rock.*` key, or a `rock.lattice` other than L, is the reader's `meta_value_invalid`
  (9.3); the C++ test asks only for a non-empty error there.
- R-9 The loader's bound messages are P6-05 8's form, not spelled here: the test asks that a message names the field.
  `rock_shares` is one data-check error holding every failing message joined by `; ` (tested as a substring).
- R-10 A layer of the wrong size: the reference names (0, 0); not tested (the reader refuses the blob first).
- R-11 `rock.speckle_cells` or `rock.floor_applied` that disagree with the recomputation: the spec gives RK5 and RK6
  messages that name a cell or a row; the reference uses `(0, 0)` and `r1`. Not among the corrupt copies.
- R-12 The corrupt copies land on the first district with a rock cell, cell (3, 2), and the first cell in index order
  whose east neighbour is in another district (RK5: that cell takes the neighbour's id and both rows' counts follow, so
  RK4 passes and RK5 fires).
- R-13 The identity golden leaves out `table layer` as well: the `layer` table holds every layer's blob and gains the
  new layer's row (RC2 allows it).
- R-14 RC6: per world, the rock districts sorted by (H, id) (and by (O, id)); the lowest and highest n div 3; rock area
  pooled over the worlds.
- R-15 The composites start from `render_composite_map` with flow_dir (the five-layer form that `render --composite map`
  draws); water cells keep the map's colour; a district border darkens a land cell whose east or south neighbour is a land
  cell of another district.
- R-16 RC3's "median district size of land districts" is the median of `cells` over the districts with land, pooled
  (per-world medians reported too).
- R-17 5.3's pass reads R only, so a layer after it may still hold a cell whose four neighbours all hold another
  district (the checkerboard grid: every inner cell flips and stays isolated). The tests therefore assert "no isolated
  cell" only on the hand grids where it follows, never as a reader check; RK5 compares the layer with 5.3 itself.

## Census (section 17, from the spec on the 200 default 0.52.0 worlds at 1024, `census`)

| # | Bound | A (0-99) | B (100-199) | Pooled | Verdict |
| --- | --- | --- | --- | --- | --- |
| RC3 | `pieces_extra` median 0, max 5 | median 5, max 11; 49 worlds above 5 | median 7, max 12; 64 | median 6, max 12 | **missed** |
| RC3 | land district size median 1,200 to 2,000 | 1,593 (per world 1,559 to 1,632) | 1,593 | 1,593 | met |
| RC4 | each character and type 60 to 333 per mille of rock area (A) | characters 163/153/237/97/147/201, types 307/279/283/129 | 162/148/235/94/156/203; 300/282/281/135 | | met |
| RC4 | largest character and type at most 450 in 95% of worlds | 100%, 100% (max 377, 447) | 100%, 100% (329, 406) | | met |
| RC5 | same character at most 150, same type at most 200 | 56, 131 | 58, 135 | 57, 133 | met |
| RC6 | limestone low-H / high-H at least 1.3 (A) | 167.0 / 118.6 = 1.41 | 151.5 / 133.3 = 1.14 | 1.27 | met on A (B below) |
| RC6 | basalt high-O / low-O at least 1.2 (A) | 308.0 / 229.4 = 1.34 | 1.33 | 1.34 | met |
| RC7 | all 6 characters and 4 types among districts of 64+ rock cells | 100 of 100 | 100 of 100 | | met |
| RC7 | `floor_applied` > 0 in at most 10% | 0 | 0 | 0 | met (the floor never fires) |
| RC8 | `rock_cells_permille` median 30 to 200 | **205** (102 to 300) | 194 (97 to 302) | 197.5 | missed on A by 5 |
| RC9 | layer plus table at most 160 KB | layer blob 96.8 KB, table about 14 KB | 96.8 KB | | met |

RC3 finding: every extra piece in the three worlds examined (seeds 0, 1, 5) is a single cell beside a district of
about 1,100 to 1,900 cells. All are single cells that the speckle pass of 5.3 does not clean because their four
neighbours are not all in one district (a cell at a junction of three districts, or on the map's edge). The median of
`speckle_cells` over the 200 worlds is 0: the warp is smooth enough that a cell with four agreeing neighbours almost
never differs, so the speckle pass as written removes little, and the fragments it was meant to remove remain. A rule that gives a
single cell the district held by most of its 4-neighbours (ties to the smallest id), or the 8-neighbour form, would be a
spec change for the lead (open point 2 of 21 foresaw it); not tuned here.

RC8 misses by 5 per mille on A (205 against 200) and is inside the band on B and pooled; one calibration step on
`rock_rise_mm` would settle it. RC6's limestone ratio is met on A as the target reads, but is 1.14 on B.
RC1 (invariants on A, B and X), RC2, RC10 and the 2048 set need the 0.53.0 build.

## Not covered

- Composites and the viewer hover (14.3): composites in C++ and the CLI against the port's tint after integration;
  the viewer is not the test writer's.
- The RK3 wrong-size layer and the meta mismatches of R-10 and R-11.
- History-report identity in C++ (item 4 above).
- RC10 (time) and RC9's table bytes (the 0.53.0 file is needed).
