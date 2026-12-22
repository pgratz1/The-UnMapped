# P6-08d The sky table

Status: **r2, 2026-12-22, as built.** Decisions of Paul, 2026-12-21: Q-P6-08d-1 to 6 all as recommended (a moon of 30 days with the first new moon drawn; tilt 21.34 degrees; no stored field stars; creators of absent peoples are free gods and the spread of present creators is most even; the sixteen figures; the year wraps), P-2 (constellations larger, their names on the chart) and P-3 (more stars per figure, so the shapes are obvious). Lead rulings L-1 to L-5 and integration readings I-1 to I-4 (24). Round 2 (P-2, P-3) is folded in from `docs/reviews/p6-08d-round2-notes.md`.

Baseline: generator 0.57.0 (P6-08a), schema 33, world report v16, history report v23, 176 streams, 17 stages ending `plans, moods, creatures, hooks`, 62 tables, 23 `world-hashes.sh` cases. This stage is generator **0.58.0**, schema **34** (five new tables, no change to any existing table), world report **v17**, history report v23 unchanged, streams **177 to 180** (180 streams), 18 stages, 67 tables, 17 data kinds (`asterism` the second), an empty world 86 pages. It changes no history byte and no row of any existing table except `meta`.

Read: design section 7, "The year and the sky", "A god's favour", "Clock and weather"; proposals "Gods as constellations, with a turning sky and seasonal favour", "The digest of 2026-12-20 applied …" (Q-D20-1, Q-D20-2), "The cheapest seasonal looks …", "The moon, seasonal looks and one great matter" (Q-D20-8), "Design doc at a37c63a1" (Q-D20-9a to 9c); P5-08 6.1 (the fifteen gods, `god` table); `worldgen/src/stages/chronology.cpp` (C5, C5a); P6-07a (form); P6-08a 13 to 15 (conventions). As built: `docs/reviews/p6-08d-impl-notes.md`, `-tests-notes.md`, `-round2-notes.md`, `-integration-notes.md`, `-sky-table-audit.md`, `-viewer-notes.md`.

# Part 1. Rules

## 1. Purpose

The world needs one calendar and one sky that the generator, the lore and the 3D world share. This stage, the pipeline stage **`sky`**, stores three things derived from the seed and the pantheon:

1. **The order of the fifteen tides**: which god holds each 14-day tide of the 210-day year, by the design's fixed tides, the war gods' window, the creators in the order their peoples awoke and the camp rule.
2. **One constellation per god**: stars on the sky sphere with magnitudes and a figure of lines, recognisable by what the god governs, placed so that it culminates at midnight in the middle of its own tide, in one of three declination bands. No two overlap.
3. **The season table**: 210 rows of integer values per day (tide, season, the sun's sine, declination and noon height, day length, lagged warmth, the midnight sky angle, the moon's age and light).

Not here: the favour of a tide (runtime), seasonal looks (3D track; land under a mood stands outside the seasons, design 7 "Clock and weather", which is the runtime's and the 3D track's to apply), weather, quest timing by tide (runtime; hooks may read the table later), any viewer feature (17).

## 2. Terms, units and integer functions

- `div` is floor division and `mod` its non-negative remainder (Python `//`, `%`), also for negative numerators. C++ `/`, `%` truncate: write them out (`sky_div`, `sky_mod`).
- `rdiv(a, b)` for b > 0: `(2a + b) div (2b)`, round half up (`sky_rdiv`).
- **Sky unit (su)**: 1/25200 of a turn = 1/70 degree. Right ascension (`ra`) 0 to 25199, increasing eastward; declination (`dec`) −6300 to 6300. One day of the year is 120 su of right ascension; one tide 1680 su (24 degrees).
- **Keyed draws** (P3-02 4.1): `draw(K, w0, a, b, k)` with `K = stream_key(seed, name)` and `pick(u, n)`, as P6-08a uses them. No `Rng`, no standard distribution.
- Camps (god and race `camp`): 0 good, 1 neutral, 2 evil. God `domain`: 1 creation, 2 war, 3 death, 4 harvest, 5 craft, 6 wild, 7 oaths, 8 lore, 9 ruin (P5-08 9).

### 2.1 Integer sine (new; the project had none)

`sky_sin_q30(n, m)`, m ≥ 1 (m < 1 fatal), is sin(2π n / m) in Q30. Constant `HALF_PI_Q30 = 1686629713` (0x6487ED51).

```
n' = n mod m;  q = (4 n') div m;  r = 4 n' − q m          // 0 ≤ r < m
S(r) = series(( r × HALF_PI_Q30 ) div m)                  // r × HALF_PI_Q30 < 2^63 while m ≤ 2^31
q = 0: +S(r);  q = 1: +S(m − r);  q = 2: −S(r);  q = 3: −S(m − r)

series(x):                       // 0 ≤ x ≤ HALF_PI_Q30
  s = x; t = x
  for k = 1 .. 6:
      t = (((t × x) div 2^30) × x) div 2^30
      t = t div ((2k) × (2k + 1))
      s = s + t if k even, s − t if k odd
  return s
```

All values are non-negative inside `series`, every product is below 2^62. `sky_cos_q30(n, m) = sky_sin_q30(4n + m, 4m)`. `sky_sin_q14(n, m) = (sky_sin_q30(n, m) + 2^15) div 2^16` (floor division, so negative values round half up); `sky_cos_q14` likewise. These are defined by the algorithm, not by the mathematical sine: C++ and Python run the same integer steps. Symmetry: `sky_sin_q30(52, 210) = sky_sin_q30(53, 210)` exactly (q = 0, r = 208 and q = 1, r = 2 give the same S(208)). Error against the true sine is below 10^-8.

### 2.2 Inputs

- seed (`meta.seed`); tuning `derive.sky` (8); data kind `asterism` (9).
- Rows committed in the same run: `god` (id, camp, domain, race), `race` (id, key, present, awakening_year). Nothing else: no layer, no event.

## 3. Place in the pipeline

- Stage **`sky`**, inserted **after `creatures` and before `hooks`**: `… plans, moods, creatures, sky, hooks`. It reads only chronology's rows, so any place after `chronology` would do; the derivation convention (P6-00 5.3) keeps derived records after history, and placing it before `hooks` lets a later hooks change time a hook by tide without moving a stage. `hooks` does not read it (no hooks byte moves). `--until creatures` writes neither sky nor hooks; `--until sky` writes everything but hooks.
- It needs `chronology` to have run in the same run. In the pipeline that always holds; as built a missing chronology is a fatal precondition, as for `creatures` (reading R-5).
- Code: `worldgen/src/derive/sky.cpp` (season table, tides, ranges), `sky_stars.cpp` (constellations), `sky_checks.cpp`, `src/inspect/sky_draw.cpp`; public `worldgen/derive/sky.hpp`, `worldgen/stages/sky.hpp` (`SKY_STAGE`, `run_sky`); reader `worldgen/inspect/sky_index.hpp` (`src/inspect/sky_index.cpp`), which also declares `render_sky` (there is no `sky_draw.hpp`); report `src/inspect/sky_report.cpp`; data `src/data/kinds_sky.cpp` (tuning id `derive.sky`, data kind `asterism`). The lint's `DERIVE_DIRS` gains `worldgen/include/worldgen/stages/sky`.
- One thread. It writes its five tables, its `meta.stages` entry and the meta keys of 11.3, nothing else.

## 4. The season table (`sky_day`, 210 rows, always written)

Decision: **stored**, not only recomputed. The 3D track, the lore and any reader in another language then read numbers, not an algorithm; the table is 210 small rows (about 5 KB). The library still exposes the functions, and the reader check recomputes every value.

For day d = 1 … 210 (tuning names in `code`):

| Column | Value | Range (shipped) |
| --- | --- | --- |
| `day` | d | 1 to 210 |
| `tide` | (d − 1) div 14 + 1 | 1 to 15 |
| `tide_day` | (d − 1) mod 14 + 1 | 1 to 14 |
| `season` | (2d − 1) div 105 + 1: 1 spring (days 1–52), 2 summer (53–105), 3 autumn (106–157), 4 winter (158–210) | 1 to 4 |
| `sun` | `sky_sin_q14(d, 210)`: the season phase sine, Q14 | −16384 to 16384 |
| `sun_dec` | rdiv(`tilt_su` × sun, 16384) | ±1494 |
| `noon_alt` | (6300 − `latitude_su`) + sun_dec | 1166 to 4154 (16.7° to 59.3°) |
| `day_minutes` | 720 + rdiv(`day_amp_min` × sun, 16384) | 480 to 960 |
| `warmth` | `sky_sin_q14(d − warm_lag_days, 210)` | −16384 to 16384 |
| `midnight_ra` | (120 d + 12660) mod 25200: the right ascension on the meridian at the midnight that ends day d | 0 to 25199 |
| `moon_age` | (d − M) mod P when P > 0, else 0 (4.1) | 0 to P − 1 |
| `moon_lit` | P > 0: (1000 × (16384 − `sky_cos_q14`(moon_age, P)) + 16384) div 32768; else 0 | 0 to 1000 |

The phase is d/210 as the design states (Q-D20-9a). So day 105 has `sun` 0 (autumn equinox), days 52 and 53 share the maximum `sun` and days 157 and 158 the minimum. **Midsummer is day 52 and midwinter day 157 by definition** (lead ruling L-2). After rounding, `day_minutes` is 960 on days 51 to 54 and 480 on days 156 to 159; the named days lie inside those runs. The spring equinox is the turn of the year, between day 210 (`sun` 0) and day 1 (reading R-2). With `warm_lag_days` 12 the warmest day is 64 and the coldest 169 (first of each tie).

Time model for every reader: day d's row holds the values at local noon of day d; the instant τ (in days) of local noon of day d is τ = d, and τ = 0 (noon of day 210 of the year before) is the spring equinox. The sun's right ascension is 120 τ su and its declination `tilt_su` × sin(2π τ / 210), so the model's ecliptic is dec = `tilt_su` × sin(ra) (a simplified sky, consistent by construction). The meridian's right ascension (local sidereal angle) at clock minute m (0 to 1439, 0 the midnight that starts day d) is `sky_lst(d, m) = (120 (d − 1) + 12660 + (m × 25320) div 1440) mod 25200`; at m = 720 it equals 120 d, the sun's.

Tilt (Q-P6-08d-2, decided): with latitude 52 and the shipped `tilt_su` 1494 (21.34°), tan(lat) × tan(tilt) = 0.500, so the geometric day is exactly 16 h at midsummer and 8 h at midwinter, matching the design's figures and `day_amp_min` 240. Between the solstices the table's sine and the geometric day differ by at most about 10 minutes.

### 4.1 The moon (Q-P6-08d-1, decided as recommended)

A synodic month of **P = 30 days** (`moon_period`), seven moons a year, so a given day of the year has the same phase every year and lore can name moons ("the harvest moon", the full moon of tide 8). Not tied to the tides (30 is not a multiple of 14), so phases drift through the tides within a year but repeat each year. The first new moon of the year M is drawn per world: `M = 1 + pick(draw(K_M, 1, 0, 0, 0), P)` (stream 179) when `moon_new` is 0, else `moon_new`. Phase: `moon_age` 0 new, P/2 full. The moon's place on the sky (for the 3D track, not stored): right ascension = the sun's + `moon_age` × 25200 / P (continuous in the runtime), declination `tilt_su` × sin of that right ascension (the same ecliptic). With `moon_period` 0 the world has no moon (both columns 0). Every alternative (28 days tied to two tides, a fixed new moon on day 1, no moon) is a tuning change only: `moon_period`, `moon_new`.

## 5. The order of the tides (`sky_tide`)

### 5.1 The full pantheon

The order is computed when the `god` rows form a **full pantheon**: exactly 15 rows; exactly one of domain 4 (harvest), one of 3 (death), one of 9 (ruin); exactly two of domain 2 (war). Every shipped data root gives one (chronology writes a creator for **every defined race**, present or not, P5-08 6.1 C5, and the nine domain gods; `--races` changes only `race.present`). Otherwise `sky.pantheon_full` is 0, `sky_tide`, `sky_constellation`, `sky_star` and `sky_line` stay empty and `sky_day` is still written (a hand-made data root; no shipped world).

### 5.2 Rules

Tides 1 … 15, cyclic: **the year wraps**, tide 15 is followed by tide 1 (Q-P6-08d-6, decided).

- **H1 fixed**: tide 8 the harvest god, tide 12 the death god, tide 13 the ruin god (design 7).
- **H2 war**: the two war gods hold two distinct tides of 4 to 7.
- **H3 one god per tide**, every god once.
- **H4 creators in awakening order**: the *ordered creators* are the gods of domain 1 whose `race` row has `present` 1, sorted by (`awakening_year`, race id, god id); a present race with no awakening year sorts as year 0. c_1 … c_p. Their tides ascend: t(c_1) < … < t(c_p). A creator whose race row is absent or has `present` 0 is a **free god**: its people never awoke, so it has no place in the order of awakening (reading R-1, Q-P6-08d-4 decided).
- **H5 camps**: for every t, the camps of tides t, t+1, t+2 (indices mod 15, 15 then 1) are not all equal. No camp holds more than two running (`SKY_CAMP_RUN` 2).
- **Spread** (a preference, applied at level 1 when p ≥ 2 and `spread` = 1): the cyclic gaps are g_i = t(c_{i+1}) − t(c_i) for i < p and g_p = t(c_1) + 15 − t(c_p). Among the candidates keep those with the **largest minimum gap**, then among those the **smallest maximum gap**.
- **Free gods**: every god not placed by H1, H2 or H4 (the four domain gods oaths, lore, craft, wild, and creators of absent peoples).

### 5.3 Algorithm (stream 177 `derive.sky.tides`, K_T)

A **skeleton** fixes, for each tide, either the god (H1, H2, H4) or, for a free tide, only its camp. Its key is the 15-tuple k_t = god id for a placed god, 1000 + camp for a free tide.

1. **Enumerate** every skeleton satisfying H1 to H4 whose free tides hold exactly as many tides of each camp as there are free gods of that camp, and keep those satisfying H5. (War: the two war gods, by id, into ordered pairs of distinct tides of 4..7, 12 ways; ordered creators: an ascending choice of p tides among the tides H1 and H2 left; free tides: every camp word with the right counts.)
2. **Spread**: filter as 5.2 (level 1 only).
3. **Sort** the survivors ascending by key, lexicographically (a total order; equal keys are identical tuples). C = their count.
4. **Pick**: index `pick(draw(K_T, 1, 0, 0, 0), C)`.
5. **Fill** each camp k = 0, 1, 2 in turn: F_k = the free gods of camp k ascending id (length m); for i = m − 1 down to 1: j = `pick(draw(K_T, 2, k, i, 0), i + 1)`, swap F_k[i] and F_k[j]; then the r-th free tide of camp k in ascending tide order takes F_k[r].

The enumeration is small: at most about 151,200 skeletons for p = 1 or 2 (12 war placements × 10 or 45 creator choices × 1,260 or 280 camp words), 15,120 for p = 6 before the spread filter.

**Ladder** (`sky.order_level`, cumulative): level 1 is 5.3 as written. If step 1 leaves no skeleton, level 2 drops H4 (every creator is free; no spread). If that is empty too, level 3 drops H4 and H5. Level 3 is never empty: H1 and H2 leave ten tides, and any camp word with the free gods' counts fills them.

**Creator gaps** (`sky.creator_gap_min`, `_max`): the cyclic gaps between the present creators' tides in the chosen order, at every level (reading I-1); 0 when p ≤ 1 or no full pantheon.

### 5.4 Satisfiability with the shipped data (argument; the unit test checks all 63 presence sets)

Shipped camps: creators elf (race 1) good, goblin (2) evil, dwarf (3) neutral, faerie (4) good, human (5) neutral, orc (6) evil; domain gods harvest, oaths, lore good; craft, wild, war neutral; conquest (evil war), death, ruin evil. Five of each camp. Awakening years ascend with race id (chronology C3), so the ordered creators are always a subsequence of (G elf, E goblin, N dwarf, G faerie, N human, E orc).

Witness skeleton for every presence set: war (N) at 4, conquest (E) at 6, and the camp word

```
tide  1 2 3 4 5 6 7 8 9 10 11 12 13 14 15
camp  G E N N G E N G N G  G  E  E  N  E
```

It satisfies H5 (checked over all fifteen cyclic triples). Its tides other than 4, 6, 8, 12, 13 read G1 E2 N3 G5 N7 N9 G10 G11 N14 E15 (four G, four N, two E), which hold G E N G N E as a subsequence at tides 1, 2, 3, 5, 7, 15. Put each present creator at its tide in that chain (elf 1, goblin 2, dwarf 3, faerie 5, human 7, orc 15): any present subset keeps ascending order (H4). The other tides of each camp are exactly as many as the remaining gods of that camp (four G, four N, two E in the ten tides, less the present creators), so the free gods fill them. Hence **level 1 is never empty for shipped data**, for every `--races` set.

With all six peoples present the spread filter gives minimum gap 2 and maximum gap 4: a maximum of 3 would need every gap in {2, 3}, which forces the fifth and sixth creators onto tides 11 and 14, and the orc (evil) at 14 makes 12, 13, 14 evil. Example of a full level-1 order (one of many): 1 craft, 2 elf creator, 3 oaths, 4 goblin creator, 5 conquest, 6 dwarf creator, 7 war, 8 harvest, 9 faerie creator, 10 wild, 11 human creator, 12 death, 13 ruin, 14 lore, 15 orc creator (camps N G G E E N N G G N N E E G E; creator gaps 2, 2, 3, 2, 4, 2).

**Variety, as measured** (L-1): with all six present the filter leaves **C = 16** skeletons; the free gods are two good (oaths, lore) and two neutral (craft, wild), so there are 16 × 2 × 2 = **64** possible orders. The free good gods can stand only at tides 1, 2, 3 and 14, the free neutral gods only at 1, 2, 3 and 10. Without the filter there are 5,838 skeletons and 23,352 orders. Default worlds share their god and race rows, so the order depends only on the seed; over default seeds 0 to 199 the engine and the reference find **62 distinct orders**. With `--races elf,orc` a world has thousands of skeletons (seed 3: 6,344).

## 6. Constellations (stream 178 `derive.sky.stars`, K_S)

Computed only for a full pantheon, for each god g in ascending id, with its tide t from 5. Tuning names in `code`; u = `unit_su`.

### 6.1 Asterism

The god's asterism is the definition of kind `asterism` (9) that fits it with the highest specificity: it fits when its `domain` is `any` or the god's domain, its `camp` is `any` or the god's camp, and its `race` is `any` or the key of the god's `race` row (`race` 0 never fits a named race). Specificity = the number of its three fields that are not `any`; ties go to the smaller definition id (ascending bytewise, the canonical order). None fits: fatal `sky: no asterism fits god <g>` (the shipped `wanderer` fits everything).

### 6.2 Band, centre, rotation, scale

- **Band** of tide t: `b = t mod bands` (`sky_band_of`). With the shipped 3 bands, tides 3, 6, 9, 12, 15 are band 0, tides 1, 4, 7, 10, 13 band 1, tides 2, 5, 8, 11, 14 band 2. Cyclic neighbours (also 15 and 1) are always in different bands; tides of one band are 72 degrees of right ascension apart. `bands` 1 gives the r1 rule exactly.
- Centre right ascension `rc = (1680 t + 11820) mod 25200` (`sky_centre_ra`): the meridian at the midnight after day 14t − 7, the middle of tide t (days 14t − 13 … 14t).
- Centre declination `dc = dec_min_su + b × band_step_su + pick(draw(K_S, 1, g, 0, 0), dec_max_su − dec_min_su + 1)` (`sky_band_dec_min` gives the band's base). Shipped bands: 140 to 420, 2100 to 2380 and 4060 to 4340 su (2° to 6°, 30° to 34°, 58° to 62°). At latitude 52 a centre culminates at 90° − |52° − dec|: band 0 at 40° to 44°, band 1 at 68° to 72°, band 2 at 80° to 84° (north of the zenith). Through the tide the constellation's hour angle at midnight stays within ±12°, so it stands high on every night of its tide.
- Rotation `rot = pick(draw(K_S, 1, g, 1, 0), 2 rot_max + 1) − rot_max` degrees; C = `sky_cos_q14(70 rot, 25200)`, S = `sky_sin_q14(70 rot, 25200)`.
- Scale `s = scale_min + pick(draw(K_S, 1, g, 2, 0), scale_max − scale_min + 1)` per mille.

### 6.3 Figure stars

For the asterism's star i = 1 … n with grid point (x, y) (x east, y north):

```
e0 = x × u × s;  n0 = y × u × s
e = rdiv(e0 × C − n0 × S, 1000 × 16384) + pick(draw(K_S, 2, g, i, 0), 2J + 1) − J
n = rdiv(e0 × S + n0 × C, 1000 × 16384) + pick(draw(K_S, 2, g, i, 1), 2J + 1) − J
```

J = `jitter_su`. Role 1 (heart) for i = the asterism's `heart`, else 2. Magnitude in tenths: heart `heart_mag_min + pick(draw(K_S, 3, g, i, 0), heart_mag_max − heart_mag_min + 1)`, other figure stars the same with `star_mag_*`. `heart_mag_max < star_mag_min` (data check), so the heart is strictly the brightest star of its figure. Colour: the heart 1 gold (good), 2 blue (neutral), 3 red (evil) by the god's camp; every other star 0 white.

With the shipped values a figure star lies at most `9 u s / 1000 + √2 J + 1` = 945 + 11.3 + 1 < 960 su (13.7°) from its centre in local (e, n) coordinates. Measured figure diameters (largest distance between two figure stars, seeds 0 to 19 at 1024): 20.4° to 26.6°, median 23.2°.

### 6.4 Loose stars

L = `loose_<camp>_min + pick(draw(K_S, 4, g, 0, 0), loose_<camp>_max − loose_<camp>_min + 1)` (camp word good, neutral, evil). R_l = `loose_r_units × u × s div 1000` (shipped at most 8 × 105 = 840 su). For j = 1 … L, attempts a = 0 … 7: e = `pick(draw(K_S, 4, g, j, 1 + 2a), 2 R_l + 1) − R_l`, n likewise with k = 2 + 2a; accept the first with e² + n² ≤ R_l² and (e − e')² + (n − n')² ≥ (2 × `star_gap_su`)² against every earlier star (e', n') of this constellation (local coordinates). No attempt accepted: the star is dropped, `sky.loose_dropped` += 1, and the later loose stars keep their index j for `seq`. Role 3, colour 0, magnitude from `loose_mag_*` with `draw(K_S, 5, g, j, 0)`.

### 6.5 To the sphere

For a star with local (e, n): `dec = dc + n`; `ra = (rc + rdiv(e × 16384, sky_cos_q14(dec, 25200))) mod 25200` (a sinusoidal mapping). Shipped star declinations stay within −820 to 5300 su (−11.7° to 75.7°), so the cosine is at least 0.24; under the range limits of 8 the highest star is below 4900 + 1110 su, short of the pole, and a cosine of 0 or less is fatal.

### 6.6 Lines

The asterism's lines, mapped to star ids, each written as (a, b) with a < b, sorted by (a, b).

### 6.7 Field stars (optional; shipped `field_stars` 0; Q-P6-08d-3 decided: none stored)

Stream 180 `derive.sky.field` (K_F). For j = 1 … `field_stars`, attempts a = 0 … 7: ra = `pick(draw(K_F, 1, j, 0, a), 25200)`; z = Z_min + `pick(draw(K_F, 1, j, 1, a), 2^30 − Z_min + 1)` with Z_min = `sky_sin_q30(field_dec_min_su, 25200)`; dec = the smallest d in [`field_dec_min_su`, 6300] with `sky_sin_q30(d, 25200)` ≥ z (binary search; `sky_sin_q30(6300, 25200)` is exactly 2^30, so a d always exists; uniform on the sphere above that declination). Accept when the star is at least `field_gap_su` (the test of 7) from every constellation star (not from other field stars); else the next attempt; none: dropped, `sky.field_dropped` += 1. Magnitude `field_mag_min + isqrt(pick(draw(K_F, 2, j, 0, 0), (field_mag_max − field_mag_min)² + 1))` (faint stars more common). Role 4, god 0, colour 0.

### 6.8 Ids and order

`sky_star` ids 1, 2, … gapless: gods ascending; within a god the figure stars in asterism order, then its loose stars in j order; then field stars in j order. `seq` is i or j. `sky_constellation.stars` counts the god's figure and loose stars; `lines` its lines.

## 7. Separation (the stage checks it; fatal for hand-made tuning)

Unit vector of a star in Q30: cd = `sky_cos_q30(dec, 25200)`, sd = `sky_sin_q30(dec, 25200)`; x = (cd × `sky_cos_q30(ra)`) div 2^30, y = (cd × `sky_sin_q30(ra)`) div 2^30, z = sd. Two stars are **closer than** θ su (`sky_closer_than`) when x1 x2 + y1 y2 + z1 z2 > `sky_cos_q30(θ, 25200)` × 2^30 (each sum is below 3 × 2^60).

- Within a constellation no two stars are closer than `star_gap_su`.
- Stars of different constellations are never closer than `gap_min_su`.

A violation is fatal: `sky: stars of god <g> are too close` or `sky: constellations of gods <a> and <b> overlap`. Order of the test: within-god pairs first (gods ascending, pairs by star id), then pairs of different gods by star id; the message names the smaller god first.

**Bound for the shipped values (numerical).** Because 6.5 is a sinusoidal mapping, the local disc of radius 960 su about a centre is not a spherical cap, so the bound was found numerically over the mapped images: for every pair of the fifteen tides, the image of the local disc of radius 960 about each centre, with centre declinations sampled at nine points over each band's range and the boundary at 720 points (the nearest points of two such regions lie on their boundaries). The smallest distance between two constellations is **122.5 su (1.75°)**, for neighbouring tides of band 1 and band 2 (for example tides 1 and 2, 7 and 8) 24° of right ascension apart, against `gap_min_su` 105: a margin of 17.5 su. Same-band pairs (72° apart) and band 0 against band 2 are farther apart (next smallest pair 155 su, tides 2 and 5). The script is outside the repository (round-2 notes 2); the tests measure the separation on generated worlds instead. Measured on seeds 0 to 19 at 1024: the smallest distance between stars of different constellations is 7.25° (508 su).

**Within a figure.** Every shipped figure keeps its grid points at least 2 units apart, so at least 2 × 105 × 850 / 1000 = 178 su apart before mapping. The worst shrink of the mapping at the highest star (dec at most 4340 + 960 = 5300 su, |e| at most 960 su) is a factor 0.635, so at least 113 su, less jitter and rounding (at most 2√2 J / 0.635 + 3 = 39): at least 74 su against `star_gap_su` 14. Loose stars are accepted at 28 su local distance from every earlier star, at least 17.8 su after mapping. Measured: 28.5 su at least.

The data check's spacing bound (8) assumes grid spacing 1 and no shrink; with the high bands it no longer guarantees the within-figure gap for hand-made asterisms with adjacent grid points. The stage still stops there with its fatal.

## 8. Tuning `derive.sky` (`game/data/derive/sky.toml`)

Flat integer fields in this order, all required; `SkyTuning{}` equals the shipped file. Every full data root with the kind `derive` gains the file; overlay roots are left alone.

| Field | Range | Shipped | Use |
| --- | --- | --- | --- |
| `latitude_su` | 0 to 5600 | 3640 (52°) | 4, 16 |
| `tilt_su` | 0 to 3500 | 1494 (21.34°) | 4 |
| `day_amp_min` | 0 to 360 | 240 | 4 |
| `warm_lag_days` | 0 to 52 | 12 | 4 |
| `moon_period` | 0 to 60 | 30 | 4.1 |
| `moon_new` | 0 to 60 (0: drawn) | 0 | 4.1 |
| `spread` | 0 to 1 | 1 | 5.2 |
| `dec_min_su`, `dec_max_su` | −2000 to 4200 each | 140, 420 | 6.2 |
| `bands` | 1 to 3 | 3 | 6.2 |
| `band_step_su` | 0 to 3000 | 1960 (28°) | 6.2 |
| `rot_max` | 0 to 180 | 25 | 6.2 |
| `scale_min`, `scale_max` | 500 to 1000 each | 850, 1000 | 6.2 |
| `unit_su` | 10 to 120 | 105 | 6.3 |
| `jitter_su` | 0 to 30 | 8 | 6.3 |
| `heart_mag_min`, `heart_mag_max` | 0 to 60 | 5, 15 | 6.3 |
| `star_mag_min`, `star_mag_max` | 0 to 60 | 16, 40 | 6.3 |
| `loose_mag_min`, `loose_mag_max` | 0 to 60 | 35, 55 | 6.4 |
| `loose_good_min`, `loose_good_max` | 0 to 8 | 1, 2 | 6.4 |
| `loose_neutral_min`, `loose_neutral_max` | 0 to 8 | 2, 3 | 6.4 |
| `loose_evil_min`, `loose_evil_max` | 0 to 8 | 3, 5 | 6.4 |
| `loose_r_units` | 1 to 9 | 8 | 6.4 |
| `star_gap_su` | 1 to 100 | 14 (0.2°) | 6.4, 7 |
| `gap_min_su` | 0 to 700 | 105 (1.5°) | 7 |
| `field_stars` | 0 to 2000 | 0 | 6.7 |
| `field_mag_min`, `field_mag_max` | 0 to 60 | 40, 60 | 6.7 |
| `field_gap_su` | 0 to 700 | 35 (0.5°) | 6.7 |
| `field_dec_min_su` | −6300 to 0 | −2660 (−38°, never rises at 52° N) | 6.7 |

**36 fields** (`SKY_FIELD_COUNT`; L-3: the count follows the table). Loader messages as P6-05 8. Data check `sky_ranges`, failing messages joined by `; ` in this order: `sky: <a> above <b>` for each min/max pair out of order, in field order (the dec, scale, three magnitude, three loose and the field magnitude pairs); `sky: heart_mag_max must be below star_mag_min`; `sky: moon_new above moon_period`; `sky: dec_max_su + (bands - 1) * band_step_su must be at most 4900` (`sky_dec_top`, `SKY_DEC_TOP_MAX_SU` 4900); `sky: unit_su × scale_min div 1000 must be at least 3 × jitter_su + star_gap_su + 3` (the spacing bound, see 7). With the shipped bands, `dec_max_su` 4200 gives the band message; with the shipped `unit_su` and `scale_min`, the spacing message needs `jitter_su` 30 (R2-3).

Not tuning (design constants, `SKY_*` in `sky.hpp`): 210 days, 15 tides of 14, fixed tides 8, 12, 13, the war window 4 to 7, the camp run limit 2 (`SKY_CAMP_RUN`), the declination top 4900.

## 9. Data kind `asterism` (`game/data/asterisms/`)

Required kind; every full data root gains the shipped directory. One table `[asterism.<id>]` per file. Fields, all required, in this order: `name` string(32) (the constellation's name, "the Sheaf"), `domain` enum(any, creation, war, death, harvest, craft, wild, oaths, lore, ruin), `camp` enum(any, good, neutral, evil), `race` string(32, id) (`any` or a race key; not a reference, so roots with fewer races load), `heart` int(1, 16), `stars` array(record {x int(−9, 9), y int(−9, 9)}, 3, 16), `lines` array(record {a int(1, 16), b int(1, 16)}, 2, 24). No fixed-size array depends on these limits.

Data check `asterism_shape` (one asterism's problems joined by `; ` after `asterism <id>: `): `star <i> lies outside radius 9` (x² + y² > 81); `stars <i> and <j> coincide`; `heart <h> is not a star`; `line <k> is bad` (a = b or an index past the stars); `line <k> repeats`; `the figure is not connected` (every star reachable through lines). Separate kind check `asterism_fit_unique`: no two definitions may have the same (domain, camp, race): `asterisms <a> and <b> fit the same gods`.

### 9.1 Shipped asterisms (16; Q-P6-08d-5, P-3)

The grid points and lines are in the TOML files, which are the source; a line may be written in either order and is stored as (a, b) with a < b. Counts and hearts:

| id | name | domain, camp, race | stars | lines | heart (star index) |
| --- | --- | --- | --- | --- | --- |
| `sheaf` | the Sheaf | harvest, any, any | 13 | 13 | 13 (the binding) |
| `ring` | the Ring | oaths, any, any | 10 | 11 | 10 (the gem) |
| `lamp` | the Lamp | lore, any, any | 12 | 16 | 10 (flame tip) |
| `hammer` | the Hammer | craft, any, any | 11 | 13 | 9 (striking face) |
| `stag` | the Stag | wild, any, any | 15 | 15 | 7 (head) |
| `shield` | the Shield | war, neutral, any | 11 | 14 | 11 (boss) |
| `banner` | the Banner | war, evil, any | 11 | 11 | 6 (top tail) |
| `hourglass` | the Hourglass | death, any, any | 13 | 16 | 9 (waist) |
| `broken_tower` | the Broken Tower | ruin, any, any | 15 | 16 | 7 (the breach) |
| `tree` | the Tree | creation, any, elf | 14 | 13 | 7 (crown) |
| `claw` | the Claw | creation, any, goblin | 14 | 13 | 2 (palm) |
| `mountain` | the Mountain | creation, any, dwarf | 11 | 12 | 4 (peak) |
| `moth` | the Moth | creation, any, faerie | 14 | 17 | 2 (thorax) |
| `crown` | the Crown | creation, any, human | 11 | 12 | 6 (middle point) |
| `axe` | the Axe | creation, any, orc | 11 | 12 | 8 (blade edge) |
| `wanderer` | the Wanderer | any, any, any | 11 | 10 | 1 (head) |

Every shipped god gets its own asterism (specificity 1 or 2), so the fifteen names of a shipped world are distinct; `wanderer` serves hand-made pantheons. Every figure is connected, has no repeated line, spans 15.8 to 17.5 grid units, and has its nearest two grid points 2.0 to 4.0 units apart. The fifteen figures of the shipped gods have 10 to 15 stars and 11 to 17 lines.

# Part 2. Schema, readers and checks

## 10. Streams

| # | Name | Keys (w0, a, b, k) | Section |
| --- | --- | --- | --- |
| 177 | `derive.sky.tides` (K_T) | (1, 0, 0, 0) pick; (2, camp, i, 0) fill | 5.3 |
| 178 | `derive.sky.stars` (K_S) | (1, god, 0..2, 0); (2, god, i, 0..1); (3, god, i, 0); (4, god, 0, 0) and (4, god, j, 1..16); (5, god, j, 0) | 6 |
| 179 | `derive.sky.moon` (K_M) | (1, 0, 0, 0) | 4.1 |
| 180 | `derive.sky.field` (K_F) | (1, j, 0..1, a); (2, j, 0, 0) | 6.7 |

Appended to the registry (180 streams). Keyed only; no earlier draw moves. Stream 180 draws nothing with the shipped tuning. Round 2 added no stream.

## 11. Schema 34

### 11.1 DDL (hard rule 7)

Every table of schema 33 unchanged. Five tables, created last, in this order:

```sql
CREATE TABLE sky_day (day INTEGER PRIMARY KEY, tide INTEGER NOT NULL, tide_day INTEGER NOT NULL, season INTEGER NOT NULL, sun INTEGER NOT NULL, sun_dec INTEGER NOT NULL, noon_alt INTEGER NOT NULL, day_minutes INTEGER NOT NULL, warmth INTEGER NOT NULL, midnight_ra INTEGER NOT NULL, moon_age INTEGER NOT NULL, moon_lit INTEGER NOT NULL) STRICT
CREATE TABLE sky_tide (tide INTEGER PRIMARY KEY, god INTEGER NOT NULL, first_day INTEGER NOT NULL, camp INTEGER NOT NULL, kind INTEGER NOT NULL) STRICT
CREATE TABLE sky_constellation (god INTEGER PRIMARY KEY, tide INTEGER NOT NULL, asterism TEXT NOT NULL, name TEXT NOT NULL, ra INTEGER NOT NULL, dec INTEGER NOT NULL, rotation INTEGER NOT NULL, scale INTEGER NOT NULL, stars INTEGER NOT NULL, lines INTEGER NOT NULL) STRICT
CREATE TABLE sky_star (id INTEGER PRIMARY KEY, god INTEGER NOT NULL, role INTEGER NOT NULL, seq INTEGER NOT NULL, gx INTEGER NOT NULL, gy INTEGER NOT NULL, ra INTEGER NOT NULL, dec INTEGER NOT NULL, mag INTEGER NOT NULL, colour INTEGER NOT NULL) STRICT
CREATE TABLE sky_line (a INTEGER NOT NULL, b INTEGER NOT NULL, god INTEGER NOT NULL, PRIMARY KEY (a, b)) STRICT, WITHOUT ROWID
```

Rows: `sky_day` days 1 to 210; `sky_tide` tides 1 to 15; `sky_constellation` ascending god (`ra`, `dec` the centre; `stars` and `lines` its counts, 6.8); `sky_star` ascending id (6.8; `gx`, `gy` the asterism grid point of a figure star, 0 for loose and field stars, so the reader recomputes positions without the data root); `sky_line` ascending (a, b). The writer enforces ascending keys for all five. Empty in a world without the stage. The empty world is **86 pages** (352,256 bytes), 67 tables and 79 schema objects. `SCHEMA_VERSION`, `PRAGMA user_version`, `meta.schema_version` 34; readers refuse 33 (and 35). `schema.md` gains the DDL, the codes and a changelog row. Round 2 changed no DDL.

### 11.2 Codes

`sky_day.season` 1 spring, 2 summer, 3 autumn, 4 winter. `sky_tide.camp` 0 to 2; `kind` 1 fixed (H1), 2 war (H2), 3 creator in awakening order (H4), 4 free. `sky_star.role` 1 heart, 2 figure, 3 loose, 4 field; `colour` 0 white, 1 gold, 2 blue, 3 red. Angles in su; `rotation` in degrees; `scale` per mille; `mag` tenths of a magnitude (lower is brighter).

### 11.3 Meta keys

`sky.<field>` for the 36 fields of 8, and `sky.pantheon_full`, `sky.order_level`, `sky.order_skeletons` (C of 5.3), `sky.order_pick` (the index), `sky.creator_gap_min`, `sky.creator_gap_max` (5.3), `sky.moon_new_day` (M, 0 without a moon), `sky.loose_dropped`, `sky.field_dropped`: **45 keys** (36 + 9; L-3), canonical decimal, in key order, in every world that ran `sky`. Missing or not canonical is `meta_value_invalid`.

### 11.4 `hash --detail` lines that move

Against 0.57.0 on the same seed: `file`, `schema`, `table meta` and the five new `table` lines. No other line moves; both history reports differ only in `generator_version`.

## 12. Library and reader

`worldgen/derive/sky.hpp` (namespace `worldgen::derive`, pure): `sky_sin_q30`, `sky_cos_q30`, `sky_sin_q14`, `sky_cos_q14`, `sky_div`, `sky_mod`, `sky_rdiv`, `sky_camp_word`; `SkyTuning`, `SKY_FIELD_COUNT` (36), `sky_fields`, `sky_field`, `set_sky_field`, `sky_meta_key`, `sky_ranges_problem`, `sky_tuning_from`, `sky_tuning_from_meta`; `sky_band_of(tuning, tide)`, `sky_band_dec_min(tuning, tide)`, `sky_dec_top(tuning)`, `SKY_DEC_TOP_MAX_SU`; `sky_moon_new_day`, `sky_day_rows(tuning, seed)`, `sky_lst(day, minute)`; `sky_pantheon_full`, `sky_ordered_creators`, `sky_tide_order(gods, races, seed, tuning)` returning `SkyTideOrder{level, skeletons, pick, gap_min, gap_max, god_of_tide[15], kind[15]}` (level 0 when not a full pantheon); `sky_asterisms_from`, `sky_asterism_shape_problem`, `sky_asterism_for`, `sky_figure`, `sky_centre_ra`, `sky_field_stars`, `sky_closer_than`, `sky_constellations(...)`; `sky_tables_problem`; the `SKY_*` constants. Signatures: `docs/reviews/p6-08d-impl-notes.md`, "Public API".

`worldgen/inspect/sky_index.hpp` (namespace `worldgen::inspect`):

```cpp
struct SkyDay { int day, tide, tide_day, season, sun, sun_dec, noon_alt, day_minutes, warmth, midnight_ra, moon_age, moon_lit; };
struct SkyTide { int tide; std::int64_t god; int first_day, camp, kind; };
struct SkyConstellation { std::int64_t god; int tide; std::string asterism, name; int ra, dec, rotation, scale, stars, lines; };
struct SkyStar { std::int64_t id, god; int role, seq, gx, gy, ra, dec, mag, colour; };
struct SkyLine { std::int64_t a, b, god; };
class SkyIndex {
public:
    static db::Result<SkyIndex> load(const db::WorldReader& world);   // runs sky_tables_problem, returns its first error
    bool has_sky() const;                                // sky ran: 210 day rows
    bool has_tides() const;                              // a full pantheon
    static int day_of_year(std::int64_t day_count);     // ((day_count − 1) mod 210) + 1, any integer
    const SkyDay& day(int d) const;                      // d 1..210, fatal otherwise
    int tide_of_day(int d) const;
    std::int64_t god_of_tide(int tide) const;            // 0 without tides
    int tide_of_god(std::int64_t god) const;             // 0 when none
    const SkyConstellation* constellation(std::int64_t god) const;
    const std::vector<SkyConstellation>& constellations() const;   // ascending god
    std::span<const SkyStar> stars() const;              // ascending id
    std::span<const SkyStar> stars_of(std::int64_t god) const;     // god 0: field stars
    std::span<const SkyLine> lines_of(std::int64_t god) const;
    int latitude_su() const; int tilt_su() const; int moon_period() const; int moon_new_day() const;
    int order_level() const;
    // as built, beyond r1: days(), tides(), lines(), meta()
};
std::string_view sky_season_word(int);   // "spring", "summer", "autumn", "winter"
std::string sky_tide_text(const SkyIndex&, int tide, std::string_view god_name);
    // "tide 8, days 99 to 112: <god name>, under the Sheaf"
db::Result<std::string> sky_section(const db::WorldReader&);
std::string sky_section_text(const SkyIndex&);
constexpr int SKY_CHART_SIZE = 1024;
struct SkyPicture { int width, height; std::vector<std::uint8_t> rgba; };
SkyPicture render_sky(const SkyIndex&, int tide);
```

Every consumer (report, `render`, the 3D track, later lore and hooks) reads through `SkyIndex`.

## 13. Reader checks (`sky_tables_problem`, prefix `sky: `; run in order SK0 to SK10, first failure returned; both readers give the same)

| # | Check | Message |
| --- | --- | --- |
| SK0 | rows only when `sky` in `meta.stages`; when it ran, 210 day rows, and tide, constellation and star rows exactly when `sky.pantheon_full` is 1 | `rows in a world without sky`; `the world ran sky but has <n> day rows`; `tide rows do not match pantheon_full` |
| SK1 | `sky_day`: days 1 to 210 ascending; every column equals 4 from the meta tuning and the seed (`moon_age` recomputed from the tuning and the seed) | `day <d> has bad values` |
| SK2 | `sky_tide`: tides 1 to 15 ascending; `first_day` = 14(t − 1) + 1; `camp` the god's; `kind` matches H1, H2, H4; the fixed gods (harvest, death, ruin) at tides 8, 12, 13 and the war gods in 4 to 7 (L-4); then each god of the `god` table once | `tide <t> has a bad value` |
| SK3 | at level ≤ 2, H5 holds | `tides <t>, <t+1>, <t+2> share camp <word>` (t the first tide of the run, indices wrapping) |
| SK4 | at level 1, H4 holds | `creators out of awakening order at tide <t>` (the tide of the first creator, in awakening order, whose tide is below its predecessor's) |
| SK5 | the order equals 5.3 recomputed from the `god` and `race` rows, the seed and the meta tuning; then the meta keys in the order `pantheon_full`, `order_level`, `order_skeletons`, `order_pick`, `creator_gap_min`, `creator_gap_max` | `tide order differs from the rule at tide <t>`; `meta: sky.<key> is <v> and does not fit the order` |
| SK6 | `sky_constellation`: one row per god ascending; `tide` = `tide_of_god`; `ra` = 6.2's centre for that tide; `dec` in [`dec_min_su` + b × `band_step_su`, `dec_max_su` + b × `band_step_su`] with b the band of the row's tide; `rotation`, `scale` in range; `stars`, `lines` equal the counts | `constellation of god <g> has a bad value` |
| SK7 | `sky_star`: ids 1 … ascending, gapless, in 6.8's order; ra 0 to 25199, dec −6300 to 6300; role, colour and mag in range; one heart per god, strictly brighter than every figure star of its god; no two stars of one god closer than `star_gap_su` | `star s<id> has a bad value`; `stars s<a> and s<b> are too close` |
| SK8 | `sky_line`: a < b, both figure or heart stars of the same god, column `god` theirs; each god's figure connected through its lines | `line s<a>-s<b> has a bad value`; `figure of god <g> is not connected` |
| SK9 | no stars of different gods closer than `gap_min_su` (field stars excepted) | `constellations of gods <g1> and <g2> overlap at s<a> and s<b>` |
| SK10 | every star row equals 6 recomputed from `gx`, `gy`, the role and seq, the seed and the meta tuning; `sky.loose_dropped`, `sky.field_dropped`, `sky.moon_new_day` match | `star s<id> differs from the rule`; `stars differ from the rule at the end`; `meta: sky.<key> is <v> and does not fit the stars` |

A value in range that is not the rule's (for example a figure star's colour set to 3) is SK10's `star s<id> differs from the rule`, not SK7's (reading I-2). SK10 cannot check the asterism choice or the grid points against the data root (the reader has none); it checks positions, magnitudes, loose and field stars. The reference's `check-world --data DIR` also checks the asterisms. `report` loads `SkyIndex` for every world, so SK0 runs there too.

## 14. Determinism notes (for the auditor)

- Integers only, drawing and the chart included. Largest products: `series` t × x < 2^62; r × `HALF_PI_Q30` < 2^52 (m ≤ 25200 × 4); the unit-vector dot sums < 3 × 2^60 + ε; rotation e0 × C at most 9 × 120 × 1000 × 16384 < 2^35; the chart's projection `sp × sd + cp × q` at most 2^61. All int64. The label slide uses `isqrt_u64` on a non-negative argument below 2^18; label positions are int64.
- `div`, `mod` and `rdiv` on negative numerators written out; `>>` only on `uint8_t` glyph rows.
- Draws: streams 177 to 180, keyed by fixed constants, god ids, star indices and attempt numbers; no `Rng`. The lint rule `history-sequential-rng` covers `worldgen/src/derive/`.
- The skeleton list is sorted by a total key (5.3) before the pick (`std::stable_sort`), so enumeration order does not matter. Free-god fill: ascending id, keyed Fisher–Yates. Gods, stars and attempts in ascending order; gods ordered by an index vector, never by pointer. No unordered container, pointer value, clock or thread count.
- Glyph tables compare `char` only against ASCII ranges, so a high byte draws blank whatever the signedness.

# Part 3. Report, drawing, viewer

## 15. World report v17

Header `# worldgen report v17`; every v16 line unchanged. Appended last when `meta.stages` holds `sky`:

```
[sky]
pantheon_full = <0|1>
order_level = <1..3>
order_skeletons = <C>
tides = <god id of tide 1>/<…>/<god id of tide 15>
tide_camps = <camp code 1>/<…>/<camp code 15>
creator_gaps = <min>/<max>
constellations = <n>
stars = <heart>/<figure>/<loose>/<field>
lines = <n>
loose_dropped = <n>
field_dropped = <n>
moon = <period>/<new day>
day_minutes = <min>/<max>
noon_alt_su = <min>/<max>
longest_day = <52 when day 52 holds the largest day_minutes, else the first such day>
shortest_day = <157 when day 157 holds the smallest, else the first such day>
warmest_day = <first day with the largest warmth>
coldest_day = <first day with the smallest>
```

With the shipped table `longest_day` is 52 and `shortest_day` 157 (L-2). Without a full pantheon the tide lines print `-`; `constellations = 0`, `stars = 0/0/0/0`. Which lines print `-` is read differently by the engine (`tides`, `tide_camps`, `creator_gaps`; impl notes 6) and the reference (also `order_level`, `order_skeletons`; tests notes S-7); no shipped world reaches the case (26).

## 16. Drawing: `render --sky <tide>`

`worldgen-cli render --db <world> --sky <t> [--out PATH]`, t 1 to 15. Without a full pantheon it exits 3 with `sky: the world has no tides`; a tide outside 1 to 15 exits 2. Default file `<stem>.sky-<t>.png` under the build root's `out/`; an explicit `--out` is used as given (I-3). 1024 × 1024 RGBA (`SKY_CHART_SIZE`), alpha 255, rows from the top; `render_sky(index, tide)` in `src/inspect/sky_draw.cpp`, the buffer also exposed for tests. The CLI test and the golden hash the RGBA buffer (SHA-256).

The sky at the midnight in the middle of tide t (meridian `lst` = 1680 t + 11820), seen from latitude `latitude_su`, zenith at the centre, north up, east left (a star chart held overhead, so every figure appears mirrored left to right against its grid drawing), stereographic. For a star with Q30 values cd, sd (its dec), ch, sh (hour angle H = lst − ra), cp, sp (latitude): q = (cd × ch) div 2^30; up = (sp × sd + cp × q) div 2^30; north = (cp × sd − sp × q) div 2^30; east = −((cd × sh) div 2^30). Visible when up > 0; pixel px = 512 − (500 × east) div (2^30 + up), py = 512 − (500 × north) div (2^30 + up).

Order of drawing (d the distance from (512, 512)):

1. **Background**: d² > 500² black; d² ≤ 499² (8, 10, 24) (the sky colour).
2. **Ring**: 499² < d² ≤ 500², colour (90, 90, 100).
3. **Ticks** in the ring colour, the twelve pixels inside the ring at each compass point (I-4): N at x 512, y 13 to 24; E (left) at y 512, x 13 to 24; S and W the mirror images (y and x 1000 to 1011).
4. **Lines**, between visible stars only, by the all-octant Bresenham with `err = dx + dy`, clipped to the image. First the other constellations' lines, 1 px in (90, 105, 160), in (a, b) order; then the tide's own lines in (230, 190, 90), each drawn as four Bresenham lines from (xa + dx, ya + dy) to (xb + dx, yb + dy) for (dx, dy) = (0, 0), (1, 0), (0, 1), (1, 1) in that order (2 px wide), in (a, b) order.
5. **Labels**: one per constellation that has at least one visible figure or heart star (roles 1, 2), in `sky_constellation` order (god ascending), other constellations first, then the tide's own. Colours: own (255, 220, 140), others (150, 165, 215).
   - Box of the visible figure stars' pixels: x0, x1, y0, y1 (min and max). Text = the constellation's `name` exactly. f = 2 (`LABEL_SCALE`), n = number of characters, w = (6n − 1) f, h = 7f.
   - lx = (x0 + x1) div 2 − w div 2; ly = y1 + 8 (`LABEL_GAP`).
   - inside(x, y) means (x − 512)² + (y − 512)² ≤ 496² (`LABEL_RADIUS`). If inside(lx, ly + h) and inside(lx + w, ly + h) do not both hold, let a = y0 − 8 − h; if inside(lx, a) and inside(lx + w, a) both hold, ly = a (else ly stays below).
   - Then m = ly + h div 2 − 512; if m² < 496²: half = isqrt(496² − m²), lx = min(max(lx, 512 − half), 512 + half − w).
   - Font: 5 × 7 cells, row bytes with bit 4 the left column, character k at x = lx + 6k f. Capitals A to Z from the table `sky_glyph` in `sky_draw.cpp`; every other character from `plan_font_5x7` (small letters, digits, apostrophe, hyphen; anything else, the space included, blank). The bitmaps are data and the reference copies them.
   - Two passes over the glyphs' set cells (gx, gy): pass 0 writes the square [bx − 1, bx + f] × [by − 1, by + f] (f + 2 pixels a side) in the sky colour (8, 10, 24); pass 1 writes [bx, bx + f − 1] × [by, by + f − 1] in the label colour; bx = lx + (6k + gx) f, by = ly + gy f. Pass 0 runs over the whole label before pass 1. A pixel is written only when (x − 512)² + (y − 512)² ≤ 499² and it lies on the canvas.
6. **Stars** in id order, last (so labels never hide a star): a filled disc of every pixel with dx² + dy² ≤ r², r = max(1, (60 − mag) div 12), clipped: colour 0 (235, 235, 235), 1 (255, 210, 120), 2 (170, 200, 255), 3 (255, 110, 90).

The projection is stereographic about the zenith, so a constellation near the zenith (band 2 at latitude 52, which holds tide 8, the Sheaf) draws at about 4.4 px per degree and one near the horizon at up to about 9 px per degree. This is the chart's projection only; the stored figures are of one size range (6.3).

## 17. The 2D viewer

Not built in this stage (viewer notes: no viewer change; every `gdext` check passes on 0.58.0 worlds). The r1 proposal stands for a later stage: no Sky tab; the Gods tab shows under each god one line, `sky_tide_text` (for example `tide 8, days 99 to 112: Ithmar, under the Sheaf`); headless check **Y0** (`--expect-sky`): each god's line equals `sky_tide_text` from `SkyIndex`, and the fifteen tides are distinct. The PNG of 16 serves for review.

## 18. For the 3D track (its own stage; nothing in `gdext/src/terrain/` changes here)

- Load `SkyIndex` with the world. When `has_sky()`: the clock gives a running day count; `day_of_year` maps it to 1 … 210, `day(d)` gives the sun's declination and noon height, the day length (lamps and schedules by `day_minutes`, sunrise at 720 − `day_minutes`/2 solar minutes), the warmth (the yearly temperature swing for the snow line, step 2 of the seasonal looks), the season and the moon's age and light.
- Sun and sky: the meridian angle at clock minute m is `sky_lst(d, m)` (4). A star's hour angle is lst − ra; altitude and azimuth follow from `latitude_su` by the usual formulas (floats are fine at runtime). The sun's right ascension is 120 τ su and its declination `tilt_su` × sin(2π τ/210), τ = d − 0.5 + m/1440; the moon's right ascension adds `moon_age` × 25200/P (4.1). The geometric day agrees with `day_minutes` within about 10 minutes.
- Constellations: draw `stars()` with magnitudes and colours, `lines_of(god)` as faint figure lines (or only for the current tide's god); the current tide's constellation is the one near the meridian at midnight. The figures are 20° to 27° across and stand in three declination bands (6.2): centres at 2° to 6°, 30° to 34° and 58° to 62°, culminating at 40° to 44°, 68° to 72° and 80° to 84° at latitude 52; neighbouring tides are always in different bands. On the sky they are all of one size range; the whole-sky chart of 16 draws figures near the zenith smaller, which is that chart's stereographic projection only. Keep the track's own background stars at least 0.5° from every stored star and fainter than magnitude 4 while `field_stars` is 0.
- Land under a mood stands outside the seasons (design 7): the track ignores `warmth` and `season` for looks on mood ground.
- A world from before 0.58.0 has no rows: keep V3D-14's fixed spring day as the fallback.

# Part 4. Invariants, targets, tests

## 19. Invariants (every seed)

1. 210 day rows equal to 4; with a full pantheon, 15 tides, each god once, H1 to H3 always, H5 at levels 1 and 2, H4 at level 1.
2. Shipped data: `sky.order_level` is 1 for every seed and every `--races` set.
3. Every god has a constellation of at least 3 figure stars, one heart (its brightest figure star) and a connected figure, its centre in its tide's band; cyclic neighbours lie in different bands; the separations of 7 hold.
4. Every table equals the recomputation (SK1, SK5, SK10).
5. Identity: every layer and table of 0.57.0 other than `meta` is byte-identical; both history reports differ only in `generator_version`.
6. Determinism: two runs and any thread count give the same bytes.

## 20. Targets (1024 defaults; A seeds 0 to 99, B 100 to 199)

| # | Target | Bound |
| --- | --- | --- |
| SY1 | invariants 1 to 6 | hard, every world of A and B, seed 3 at 2048 and `--races elf,orc` seeds 0 to 9 |
| SY2 | identity | hard; `hash --detail` against 0.57.0 differs only in the lines of 11.4 |
| SY3 | level 1 for all 63 presence sets of the six shipped races | hard (unit test of `sky_tide_order`, no world generated) |
| SY4 | variety of orders (restated by L-1) | at least 8 distinct orders over default seeds 0 to 199; measured 62 of 64 possible with the spread preference (5.4). The r1 bounds (each free god in at least 5 tides; C well above 24) cannot hold with the spread preference and are withdrawn |
| SY5 | floor (poorest world) | every world: 15 constellations, each with at least 5 figure stars, at least 5 lines and at least 1 loose star; at least 90 constellation stars in the world; 15 distinct constellation names |
| SY6 | height | every constellation centre in its tide's band (6.2) and culminating at 40° or higher at latitude 52 |
| SY7 | separation (reported) | smallest gap between constellations at or above `gap_min_su` (guaranteed 1.75°, 7; measured 7.25° on seeds 0 to 19); `loose_dropped` 0 in at least 95% of worlds (0 in every world measured) |
| SY8 | day table | `day_minutes` 480 and 960, longest day 52, shortest 157 (L-2: day 52 holds the year's largest and day 157 the smallest `day_minutes`), warmest 64, coldest 169, `noon_alt_su` 1166 to 4154, `moon_lit` 0 and 1000 present: every world |
| SY9 | size and time | the five tables at most 16 KB per world (to be measured at validation); `generate` at most +0.2 s processor time at 1024; `SkyIndex::load` at most 50 ms |

No calibration round is planned: the rules are exact and the targets are structural. A miss goes to the lead.

## 21. Hash cases

No case is added. Every one of the 23 cases that runs history gains the five tables and the `[sky]` block in its detail lines and reports, so the tide order, the constellations and the day table are compared across compilers; `hist-races-elf-orc-1024` covers absent peoples' creators as free gods. The ladder's levels 2 and 3, a missing pantheon, a fixed `moon_new` and field stars never occur with shipped data and stay in fixtures (22.4; audit A3). Validation reports `sky.order_level` and `sky.order_skeletons` across the cases.

## 22. Tests

### 22.1 CTest entries (new)

| Entry | Content |
| --- | --- |
| `worldgen-tests-sky` | `derive_sky_p608d_test.cpp`: fixtures, data kind `asterism` and its checks, `sky_ranges` (with the band check at its edge: 4900 passes, 4902 refused; one band; two bands 700 and 701; the order of the moon and band messages, R2-2), the loader's ranges of `bands` and `band_step_su` and a file without them, schema 34 refusal of 33, the 45 meta keys, `--until`, SK0 to SK10 on corrupt copies (exact messages, first error, both readers; `sk6-band`: a constellation outside its band but inside [`dec_min_su`, `dec_max_su`]), `SkyIndex` queries, `sky_tide_text`, report v17, `render_sky` buffer |
| `worldgen-tests-sky-unit` | `derive_sky_p608d_unit_test.cpp`: `sky_sin_q30` against the golden vectors; `rdiv` at ±0.5; `lst`; the day table's named days; `sky_tide_order` on hand pantheons (all 63 presence sets: level 1; a pantheon forcing level 2; one forcing level 3; 14 gods: not full; `spread` 0; p = 0, 1, 6); the spread filter; the fill shuffle; asterism choice by specificity and tie; loose-star attempts and drops; field stars; the separation fatal; the band functions against the port; the sixteen shapes within the limits; SY4 over default seeds 0 to 199 (L-1, asserts 62) |
| `worldgen-tests-sky-golden` | `derive_sky_p608d_golden_test.cpp`: golden constants, the shipped god rows, world cases `sky-small` 0 to 4 and `sky-field` 0; slow: shipped 0 and 1 at 1024 |
| `worldgen-tests-sky-property` | shipped seeds 0 to 9 at 512, `--races elf,orc` seeds 0 to 4 and `dwarf,human,goblin` seeds 0 to 4: invariants 1 to 6, threads 1 and 4, SY8 (L-2), the centre in its band, culmination at least 40°, cyclic neighbours in different bands, separations, figures of the asterisms' stars, heart and lines |
| `worldgen-tests-slow-sky` | suite `sky-slow`: identity against 0.57.0's golden at 1024; seed 3 at 2048 |
| `worldgen-cli-tests-sky` | `cli_sky_p608d_test.cpp`: `--until creatures`, `--until sky`, the full run; report v17 with and without `[sky]`; `render --sky 1` and `--sky 8` (default name and `--out`, I-3), the refusal without tides and of t outside 1 to 15; `sky-tight` and `sky-overlap` |

Adapter `worldgen/tests/derive/p6_08d_api.hpp` with `p6_08d_api_impl.hpp`; port and checks `p6_08d_checks.hpp`. The entries are small; none approaches the longest debug entries.

### 22.2 Reference

`worldgen/tests/reference/p6_08d_sky_reference.py` recomputes from this text and the shipped data, without the C++: the integer sine, the day table, the tide order (enumeration, spread, pick, fill, ladder), the bands, the constellations, the meta keys, the `[sky]` lines and the `render --sky` pixel hash (with the font bitmaps copied as data). It reads the sixteen figures from `game/data/asterisms/` and checks them against 9.1's names, counts and hearts, the limits of 16 stars and 24 lines and a nearest grid distance of at least 2. Commands `golden [--check]`, `vectors`, `identity [--check]`, `check-world <db> [--tuning shipped|NAME|DIR] [--data DIR] [--cli PATH]`, `dump`, `census <dir>`, `selfcheck`. It needs P3-02's `draw` and `pick` and P0-01's `stream_key`. `p3_data_reference.py` knows the kind `asterism` (`KINDS_058`) and the derive id `sky`. As built, `check-world --cli` gave 0 differences on 30 of 30 worlds (seeds 0 to 19 at 1024, seeds 0 to 4 at 512 with `--races elf,orc` and with `dwarf,human,goblin`). The separation script of 7 is not reproduced.

### 22.3 Golden files

- **New** `worldgen/tests/golden/p6-08d-sky.txt` from the reference: constants, fields, meta keys, sine and rdiv vectors, `lst`, draws, the 210 day rows of the shipped tuning, skeleton counts and level for all 63 presence sets, the hand pantheons' orders, asterism choice and the `asterism shape` lines, the `band` and `dec_top` lines, the data-check messages, world cases `sky-small` seeds 0 to 4 at 512, `sky-field` seed 0 at 512 and shipped 0 and 1 at 1024 (the five table hashes, the `[sky]` lines, the meta lines, `render --sky 1` and `--sky 8` pixel hashes), the reader corruptions and the tight fixtures.
- **New** identity golden `worldgen/tests/golden/p6-08d-identity.txt`, recorded from 0.57.0 (shipped 0 and 1 at 1024): every `hash --detail` line but `file`, `schema`, `table meta` and the five new tables, and both history reports without `generator_version`. It must not move.
- **Older goldens** by L-M1 only (version constants, header v17, world-file and whole-report hashes, table lists that print the empty new tables, `EMPTY_WORLD_PAGES` 86, `constant streams 180`, `p3-01-data.txt` for the new data files). No other line may move.

### 22.4 Fixtures

`worldgen/tests/data/sky/`: `sky-small` (the shipped tuning); `sky-field` (`field_stars` 300, `moon_period` 28, `moon_new` 1, `spread` 0, `bands` 2, `band_step_su` 1960 over dec 140 to 420 with r1's `unit_su` 60 and `scale_min` 750); `sky-tight` (`bands` 1, `band_step_su` 0; refused by the spacing data check, L-5); `sky-overlap` (`bands` 1, `band_step_su` 0, dec 4200 to 4200, `scale_min` 1000, `unit_su` 120: passes the data check and reaches the stage's separation fatal on seeds 0 to 4, L-5). Hand pantheons for the ladder are unit-test inputs, not data roots. The test data roots `creatures`, `ferry`, `geo`, `geo-small`, `marks`, `rock`, `routes` and `sites` carry the shipped `derive/sky.toml`, and `ferry`, `geo` and `geo-small` the shipped asterisms.

# Part 5. Readings, rulings, proposals, questions

## 23. Readings

- **R-1 Absent peoples.** A creator whose people is not present never awoke, so the design's "in the order their peoples awoke" does not place it; it is a free god, placed like oaths or lore under the camp rule. Its constellation and tide exist as for any god (chronology keeps every creator, P5-08).
- **R-2 The equinox.** The design's phase is day/210, which puts the equinox exactly between day 210 and day 1 and gives day 105 as the autumn equinox; midsummer 52 and midwinter 157 are fixed by L-2.
- **R-3 Spread.** "Spread through the year" is read as: maximise the smallest gap between successive creators, then minimise the largest. A strict rule (every gap 2 or 3) is impossible with all six peoples present (5.4), so a preference, not a hard rule.
- **R-4 The design's fixed numbers are constants**, not tuning (8); latitude and tilt are tuning, with latitude shipped at the design's 52.
- **R-5 Chronology missing** is a fatal precondition of the stage, not empty tables (impl notes 2).
- **R-6 As settled by the code and the tests** (impl notes, tests notes): `sky_ranges` message order (8; S-2 with the band message); asterism ties by id bytewise (S-3); separation test order (7; S-5); field-star search (6.7; S-6); check order and the strict heart (13; S-10); SK10 from `gx`, `gy` and the role (S-11); SK3 and SK4 tides (13; S-15); the ladder cumulative (5.3; S-19); constellation counts (6.8; S-20, impl 5); field stars tested against constellation stars only and dropped loose stars keeping j (6.4, 6.7; S-21); a present race without an awakening year as year 0 (5.2; impl 8); `asterism_shape` and `asterism_fit_unique` as two checks (9; impl 7).

## 24. Lead rulings and integration readings

- **L-1 (SY4).** Restated to at least 8 distinct tide orders over default seeds 0 to 199; 62 measured, 64 possible with the spread preference. The unit test asserts the measured count.
- **L-2 (midsummer and midwinter).** Days 52 and 157 by definition. The report prints 52 and 157 when those days hold the year's largest and smallest `day_minutes` (always so with the shipped table), else the first extreme day.
- **L-3 (counts).** Field and meta-key counts follow the table of 8: after round 2, 36 fields and 45 meta keys (r1's table had 34 and 43).
- **L-4.** SK2 also checks the fixed gods' tides (H1, H2 placement), since SK3 has no message for it.
- **L-5.** `sky-tight` tests the range refusal (the spacing message); `sky-overlap` tests the stage's separation fatal.
- **I-1.** The creator gaps are the cyclic gaps between the present creators' tides at every level, not only at level 1.
- **I-2.** A star value in range but not the rule's is SK10's, not SK7's.
- **I-3.** `render --sky --out PATH` writes to PATH as given; `<stem>.sky-<t>.png` is the default name.
- **I-4.** The tick marks are the twelve pixels inside the ring.

### 24.1 Proposals material (for the lead to file; the design doc is not edited)

Schema 34 adds `sky_day`, `sky_tide`, `sky_constellation`, `sky_star` and `sky_line`, written by the derivation stage `sky` after `creatures` and before `hooks`; data kind `asterism` (16 shipped figures) and tuning `derive.sky`; streams 177 to 180. For the design conversation:

1. Design 7 says the autumn equinox on day 105 "opens the eighth tide", but tide 8 runs from day 99 to 112, so the equinox falls in the middle of it (midsummer and midwinter likewise fall inside the fourth and twelfth tides, as the design says).
2. At latitude 52 a day of 8 to 16 hours needs an axial tilt of 21.34°, not Earth's 23.4° (which gives about 7.6 to 16.4 hours); Paul chose 21.34° (Q-P6-08d-2).
3. The even spread of creators through the year is a preference, since a strict rule is impossible with six peoples present (R-3, 5.4).

## 25. Questions for Paul (all decided 2026-12-21, as recommended)

1. **Q-P6-08d-1 The moon.** A month of 30 days, seven moons a year, the first new moon drawn per world.
2. **Q-P6-08d-2 Tilt.** 21.34°.
3. **Q-P6-08d-3 Background stars.** None stored; the 3D track keeps its own fainter field (6.7 stays specified, shipped at 0).
4. **Q-P6-08d-4 Creators and spread.** R-1 and R-3.
5. **Q-P6-08d-5 Figures and names.** The sixteen figures of 9.1, then made larger and richer by P-2 and P-3 (round 2).
6. **Q-P6-08d-6 The year wraps.** The camp rule counts across the turn of the year.

Further decisions of 2026-12-21: **P-2** constellations larger, names on the chart (6.2 bands, 16 labels); **P-3** more stars per figure so the shapes are obvious (9, 9.1).

## 26. Open after this stage

- Audit A1: SK7 does not bound `gx`, `gy` or `seq`, and SK10 feeds them into `sky_figure`, where a hand-made table with |gx| above about 7e12 overflows. SK7 should require `gx`, `gy` in −9..9 and `seq` in 1..16 for figure and heart stars (0 for loose and field stars) with `star s<id> has a bad value`.
- Audit A2: `SkyIndex::load` prefixes `sky: ` to a fatal error whose text already starts with it (for example a god camp outside 0..2); pass the text through unchanged.
- Audit A3: no cross-compiler case has `field_stars` above 0, order levels 2 or 3 or a fixed `moon_new`; a fixture world with field stars in `world-hashes.sh` would close it.
- Tides 9 to 15 are nearly constant across default worlds, because the spread preference leaves 16 skeletons (5.4).
- The whole-sky chart draws figures near the zenith smaller (about 4.4 against up to 9 px per degree; 16).
- The spacing data check (8) no longer guarantees the within-figure gap in the top band for hand-made asterisms with adjacent grid points; the stage still stops with its fatal (7).
- Which `[sky]` lines print `-` without a full pantheon: engine and reference read it differently (15); no shipped world reaches it.
- The 2D viewer's Gods tab line and check Y0 (17) are not built.
- MSVC is proven only by CI.
- `gdext-terrain-check` ran 876 s of its 900 s limit (viewer notes); split it or raise the limit before the next stage adds terrain checks.
- SY9 as measured at validation: row payload about 13 KB, world file 40 KB larger; the lead restated the bound to a file growth of at most 48 KB (five small tables cost a page each plus their indexes).
- Three older slow entries (`worldgen-tests-slow-floor`, `-slow-rock`, `worldgen-cli-tests-slow-other`) fail on identity goldens that do not exclude the tables added since 0.57.0 (validation F1); a test update for the phase close.
- Round 3 (Paul's P-4, 2026-12-22): the Sheaf, the Claw and the Broken Tower redrawn (9.1; `docs/reviews/p6-08d-round2-notes.md`, "Round 3").

## Revision notes

- r1 (2026-12-21): first text.
- r2 (2026-12-22): as built. Paul's decisions Q-P6-08d-1 to 6, P-2 and P-3; round 2 folded in (declination bands with `bands` and `band_step_su`, new shipped values of `dec_min_su`, `dec_max_su`, `scale_min`, `unit_su`, the band data check, SK6 by band, raised asterism limits, the sixteen richer figures, the labelled chart and its font, the numerical separation bound); lead rulings L-1 to L-5 and readings I-1 to I-4; readings of the implementation and tests notes (R-5, R-6); SY4, SY6, SY7, SY8 restated; open items of 26.
