# P6-08d round 2: richer figures, larger constellations, named charts

Lead rulings P-2 (constellations too small; the chart names them) and P-3 (more stars and lines per figure). Generator stays 0.58.0, schema 34, no DDL change, no new stream. Against the pre-change build (seed 0 at 1024, each build with its own data root) only `file`, `table meta`, `table sky_constellation`, `table sky_star` and `table sky_line` move; `sky_day` and `sky_tide` are unchanged. The tests, the reference and the goldens are not touched and now fail where they pin the old figures, tuning or chart (expected; the test writer's next job).

Files: `game/data/asterisms/*.toml` (all sixteen), `game/data/derive/sky.toml`, `worldgen/include/worldgen/derive/sky.hpp`, `worldgen/src/derive/sky.cpp`, `worldgen/src/derive/sky_stars.cpp`, `worldgen/src/derive/sky_checks.cpp`, `worldgen/src/data/kinds_sky.cpp`, `worldgen/src/inspect/sky_draw.cpp`. The test data roots (`worldgen/tests/data/geo`, `geo-small`, `ferry`) still hold the old asterisms and sky tuning; they still load (the old values are inside the new limits, and the two new fields are required, so those roots' `derive/sky.toml` need `bands` and `band_step_su` added by the test writer).

## 1. Declination bands (spec 6.2, changed)

Two new tuning fields, placed right after `dec_max_su` in field order:

| Field | Range | Shipped | Use |
| --- | --- | --- | --- |
| `bands` | 1 to 3 | 3 | 6.2 |
| `band_step_su` | 0 to 3000 | 1960 (28 degrees) | 6.2 |

Changed shipped values: `dec_min_su` 140 (2 degrees, was 1540), `dec_max_su` 420 (6 degrees, was 2800), `scale_min` 850 (was 750), `unit_su` 105 (was 60). Every other field keeps its value and range.

- Band of tide t: `b = t mod bands` (t 1 to 15; with 3 bands, tides 3, 6, 9, 12, 15 are band 0, tides 1, 4, 7, 10, 13 band 1, tides 2, 5, 8, 11, 14 band 2). Cyclic neighbours (also 15 and 1) are always in different bands; tides of one band are 72 degrees of right ascension apart.
- Centre declination: `dc = dec_min_su + b * band_step_su + pick(draw(K_S, 1, g, 0, 0), dec_max_su - dec_min_su + 1)`. Same draw as before; only the base moved. Shipped bands: 140 to 420, 2100 to 2380, 4060 to 4340 su (2 to 6, 30 to 34, 58 to 62 degrees).
- `bands` 1 gives the r1 rule exactly.
- Fields: 36 (`SKY_FIELD_COUNT`), meta keys 36 + 9 = 45 (the numbers the spec's prose already states).
- New data check in `sky_ranges` (after the moon check, before the spacing check): `sky: dec_max_su + (bands - 1) * band_step_su must be at most 4900` when `dec_max_su + (bands - 1) * band_step_su > 4900` (`sky_dec_top`, `SKY_DEC_TOP_MAX_SU`).
- SK6 (`sky_checks.cpp`): `dec` must lie in `[dec_min_su + b * band_step_su, dec_max_su + b * band_step_su]` with b the band of the row's tide (was `[dec_min_su, dec_max_su]`).
- New public functions in `sky.hpp`: `sky_band_of(t, tide)`, `sky_band_dec_min(t, tide)`, `sky_dec_top(t)`.

Scale, rotation, figure stars, loose stars (6.3, 6.4) and the sphere mapping (6.5) are unchanged in form; the loose radius scales with the figure through `unit_su` (8 * 105 * s / 1000, at most 840 su).

## 2. Separation argument (replaces the paragraph of spec 7)

A figure star lies at most `9 u s / 1000 + sqrt(2) J + 1` = 945 + 11.3 + 1 < 960 su (13.7 degrees) from its centre in local (e, n) coordinates (grid radius 9, rotation rounding, jitter); a loose star at most 840 su. 6.5 is a sinusoidal mapping, so the local disc of radius 960 is not a spherical cap; the bound was found numerically over the mapped images: for every pair of the fifteen tides, the image of the local disc of radius 960 about each centre, centre declinations sampled at nine points over each band's range, boundary at 720 points (the nearest points of two such regions lie on their boundaries). The smallest distance between two constellations is 122.5 su (1.75 degrees), for neighbouring tides of band 1 and band 2 (for example tides 1 and 2, 7 and 8) at 24 degrees of right ascension, against `gap_min_su` 105: margin 17.5 su. Same-band pairs (72 degrees of right ascension) and band 0 against band 2 are farther apart (next smallest pair 155 su, tides 2 and 5). The script is outside the repository (`~/.cache/the-unmapped/out/p6-08d/round2/sep.py`, `sep2.py`); the test writer may want to reproduce it in the reference.

Within a figure: every shipped figure keeps its grid points at least 2 units apart (2.0 grid units minimum, see 4), so at least 2 * 105 * 850 / 1000 = 178 su apart before mapping. The worst shrink of the sinusoidal mapping at the highest star (dec at most 4340 + 960 = 5300 su, 75.7 degrees, |e| at most 960 su) is a factor 0.635 (smallest singular value of [[1, k], [0, 1]] with k = (e in radians) tan(dec) = 0.94), so at least 113 su, less jitter and rounding (at most 2 sqrt(2) J / 0.635 + 3 = 39), at least 74 su against `star_gap_su` 14. Loose stars are accepted at 28 su local distance from every earlier star, at least 17.8 su after mapping. Note for the spec: the data check of 8 (`unit_su * scale_min div 1000 >= 3 J + star_gap_su + 3`) assumes grid spacing 1 and no shrink; with high bands it no longer guarantees the within-figure gap for hand-made asterisms with adjacent grid points. The stage stays fatal there (`sky: stars of god <g> are too close`), as for any hand-made tuning.

Culmination: the lowest centre (2 degrees) culminates at 90 - |52 - 2| = 40 degrees at latitude 52; band 1 at 72 to 76 degrees, band 2 at 80 to 84 (on the north side of the zenith).

## 3. Data kind `asterism` (spec 9, limits raised)

- `heart` int(1, 16) (was 12); `stars` array of 3 to 16 points (was 12); `lines` array of 2 to 24 (was 16); line fields `a`, `b` int(1, 16) (was 12). Grid points still int(-9, 9) with x^2 + y^2 <= 81.
- `asterism_shape` and `asterism_fit_unique` unchanged. No fixed-size arrays depend on these limits.

## 4. The sixteen figures (spec 9.1 table)

Grid points and lines are in the TOML files (the data is the source; each file's name, domain, camp and race are kept). Counts:

| id | name | stars | lines | heart (star index) |
| --- | --- | --- | --- | --- |
| `sheaf` | the Sheaf | 13 | 12 | 7 (top ear) |
| `ring` | the Ring | 10 | 11 | 10 (the gem) |
| `lamp` | the Lamp | 12 | 16 | 10 (flame tip) |
| `hammer` | the Hammer | 11 | 13 | 9 (striking face) |
| `stag` | the Stag | 15 | 15 | 7 (head) |
| `shield` | the Shield | 11 | 14 | 11 (boss) |
| `banner` | the Banner | 11 | 11 | 6 (top tail) |
| `hourglass` | the Hourglass | 13 | 16 | 9 (waist) |
| `broken_tower` | the Broken Tower | 14 | 14 | 8 (top of the standing wall) |
| `tree` | the Tree | 14 | 13 | 7 (crown) |
| `claw` | the Claw | 14 | 13 | 2 (palm) |
| `mountain` | the Mountain | 11 | 12 | 4 (peak) |
| `moth` | the Moth | 14 | 17 | 2 (thorax) |
| `crown` | the Crown | 11 | 12 | 6 (middle point) |
| `axe` | the Axe | 11 | 12 | 8 (blade edge) |
| `wanderer` | the Wanderer | 11 | 10 | 1 (head) |

Every figure is connected, has no repeated line, spans 15.8 to 17.5 grid units, and has its nearest two grid points 2.0 to 4.0 units apart. Contact sheet: `~/.cache/the-unmapped/out/p6-08d/round2/asterisms.png`.

## 5. The chart (spec 16, changed)

Order of drawing: background, ring and ticks as before; then lines; then labels; then stars.

- Other constellations' lines: 1 px Bresenham in (90, 105, 160) (was (60, 70, 110)).
- The tide's own lines (230, 190, 90), drawn as four Bresenham lines from (xa + dx, ya + dy) to (xb + dx, yb + dy) for (dx, dy) = (0, 0), (1, 0), (0, 1), (1, 1), in that order. Other lines first, then own, each in (a, b) order as before.
- Labels: one per constellation that has at least one visible figure or heart star (roles 1, 2), in `sky_constellation` order (god ascending), other constellations first, then the tide's own. Colours: own (255, 220, 140), others (150, 165, 215).
  - Box of the visible figure stars' pixels: x0, x1, y0, y1 (min and max). Text = the constellation's `name` exactly. f = 2 (`LABEL_SCALE`), n = number of characters, w = (6n - 1) f, h = 7f.
  - lx = (x0 + x1) div 2 - w div 2; ly = y1 + 8 (`LABEL_GAP`).
  - "inside(x, y)" means (x - 512)^2 + (y - 512)^2 <= 496^2 (`LABEL_RADIUS`). If inside(lx, ly + h) and inside(lx + w, ly + h) do not both hold, let a = y0 - 8 - h; if inside(lx, a) and inside(lx + w, a) both hold, ly = a (else ly stays below).
  - Then m = ly + h div 2 - 512; if m^2 < 496^2: half = isqrt(496^2 - m^2), lx = min(max(lx, 512 - half), 512 + half - w).
  - Font: 5 x 7 cells, row bytes with bit 4 the left column, character k at x = lx + 6k f. Capitals A to Z from the table in `sky_draw.cpp` (`sky_glyph`); every other character from `plan_font_5x7` (small letters, digits, apostrophe, hyphen; anything else, the space included, blank).
  - Two passes over the glyph's set cells: pass 0 writes the square [bx - 1, bx + f] x [by - 1, by + f] (f + 2 pixels a side) in the sky colour (8, 10, 24); pass 1 writes [bx, bx + f - 1] x [by, by + f - 1] in the label colour; bx = lx + (6k + gx) f, by = ly + gy f. Pass 0 runs over the whole label before pass 1. A pixel is written only when (x - 512)^2 + (y - 512)^2 <= 499^2 and it lies on the canvas.
- Stars as before (drawn last, so labels never hide a star).

## 6. Measurements (seeds 0 to 19 at 1024, `linux-gcc-release`)

- All twenty generate; `report --db` passes the reader checks for every one.
- `hash --detail` of seeds 0 to 4 identical between `linux-gcc-release` and `linux-clang-release`; the chart PNG of seed 3 tide 8 is byte-identical between the two.
- Determinism lint: 0 findings.
- Figure angular diameter (largest distance between two figure stars): min 20.4, median 23.2, max 26.6 degrees (r1: at most about 16).
- Smallest distance between stars of different constellations: 7.25 degrees (508 su) against the bound 1.5 (105); the guaranteed worst case of 2 is 1.75 degrees.
- Smallest distance between two stars of one constellation: 28.5 su against 14.
- Lowest centre culmination: 40.0 degrees.
- `sky.loose_dropped`: 0 in every world.
- Charts: `~/.cache/the-unmapped/out/p6-08d/round2/seed0-sky-8.png`, `seed0-sky-12.png`, `seed3-sky-8.png`.

## 7. Readings and things to look at

- The chart is stereographic about the zenith, so a constellation near the zenith (band 2 at latitude 52, which holds tide 8, the Sheaf) draws at about 4.4 px per degree and looks smaller than one near the horizon (up to about 9 px per degree). Not changed.
- The chart is held overhead (east left), so every figure appears mirrored left to right against its grid drawing; shapes still read.
- For the auditor: `sky_draw.cpp` uses `isqrt_u64` on a non-negative argument below 2^18; label positions are int64 throughout; no floating point.

## Round 3 (2026-12-22): three figures redrawn

Paul approved new sketches of the Sheaf, the Claw and the Broken Tower. Data only: `stars`, `lines` and `heart` of `game/data/asterisms/{sheaf,claw,broken_tower}.toml` (and the copies in the test data roots `ferry`, `geo` and `geo-small`); no engine change, generator still 0.58.0. These rows replace the three in the table of section 4:

| id | stars | lines | heart (star index) | nearest grid points | span |
| --- | --- | --- | --- | --- | --- |
| `sheaf` | 13 | 13 | 13 (the binding) | 3.16 | 17.5 |
| `claw` | 14 | 13 | 2 (palm) | 3.16 | 17.2 |
| `broken_tower` | 15 | 16 | 7 (the breach) | 2.0 | 16.2 |

- **Moved against the sketch.** Two rubble stars of the Broken Tower lay outside radius 9 (x^2 + y^2 = 100, refused by `asterism_shape`): star 13 (6,-8) is (5,-7) and star 15 (8,-6) is (7,-5), each one unit on both axes, the smallest move that lands inside the circle. The Sheaf and the Claw are as sketched.
- **Re-recorded.** `p6-08d-sky.txt` from the reference (`golden`, then `golden --check` matches, `selfcheck` ok; 61 lines: the two `asterism shape` lines and the tables, `[sky]` block and render hashes of the eight world cases), after `NOTES_ASTERISMS` took the three new counts and hearts; `p3-01-data.txt` from `p3_data_reference.py golden` (game/data `4003bb2c...`) and the listing pin of `history_alliances_data_test.cpp`; the 23 world-file hashes of `p0-worlds.txt`, `p1-worlds.txt` and `p3-worlds.txt`, after `world-hashes.sh local linux-gcc-release linux-clang-release` agreed on all 23 cases. The empty-world pins of `db_determinism_test.cpp` and `stages_pipeline_test.cpp` carry the content hash of no data and do not move. `derive_sky_p608d_unit_test.cpp` expects the Sheaf's heart 13. Spec 9.1's table rows for the Sheaf and the Broken Tower.
- **Checks.** Lint 0 findings; `check-world --cli` on seeds 0 to 9 at 1024: 0 differences; `linux-gcc-release` full default suite 215 of 215; `linux-clang-release` entries matching `sky|golden|partition` 29 of 29; `world-hashes.sh expect` ok on both. `p3_data_reference.py check` exits 1 on its old spec-listing comparisons (races, cultures, monsters against the P3 listings), which this round did not touch; its `golden` command is the one that records.
- **Measured** (seeds 0 to 19 at 1024, `linux-gcc-release`): figure diameter min 20.5, median 23.3, max 26.6 degrees; nearest stars of two constellations 6.73 degrees (471 su; bound 105); nearest two stars of one constellation 31.3 su (bound 14); lowest culmination 40.0 degrees; `sky.loose_dropped` 0 in every world.
- **Images** (`~/.cache/the-unmapped/out/p6-08d/round3/`): `asterisms.png` (the sixteen), `seed0-sky-8.png` (the Sheaf's tide), `seed0-sky-13.png` (the Broken Tower's), `seed0-sky-4.png` (the Claw's, the goblin creator's tide in seed 0).
