# P6-08d The sky table

Status: **r1, 2026-12-21, for approval.** Baseline: generator 0.57.0 (P6-08a), schema 33, world report v16, history report v23, 176 streams, 17 stages ending `plans, moods, creatures, hooks`, 62 tables, 23 `world-hashes.sh` cases. This stage is generator **0.58.0**, schema **34** (five new tables, no change to any existing table), world report **v17**, history report v23 unchanged, streams **177 to 180** (180 streams), 18 stages, 67 tables. It changes no history byte and no row of any existing table except `meta`.

Read: design section 7, "The year and the sky", "A god's favour", "Clock and weather"; proposals "Gods as constellations, with a turning sky and seasonal favour", "The digest of 2026-12-20 applied …" (Q-D20-1, Q-D20-2), "The cheapest seasonal looks …", "The moon, seasonal looks and one great matter" (Q-D20-8), "Design doc at a37c63a1" (Q-D20-9a to 9c); P5-08 6.1 (the fifteen gods, `god` table); `worldgen/src/stages/chronology.cpp` (C5, C5a); P6-07a (form); P6-08a 13 to 15 (conventions).

# Part 1. Rules

## 1. Purpose

The world needs one calendar and one sky that the generator, the lore and the 3D world share. This stage, the pipeline stage **`sky`**, stores three things derived from the seed and the pantheon:

1. **The order of the fifteen tides**: which god holds each 14-day tide of the 210-day year, by the design's fixed tides, the war gods' window, the creators in the order their peoples awoke and the camp rule.
2. **One constellation per god**: stars on the sky sphere with magnitudes and a figure of lines, recognisable by what the god governs, placed so that it culminates at midnight in the middle of its own tide at latitude 52 north. No two overlap.
3. **The season table**: 210 rows of integer values per day (tide, season, the sun's sine, declination and noon height, day length, lagged warmth, the midnight sky angle, the moon's age and light).

Not here: the favour of a tide (runtime), seasonal looks (3D track; land under a mood stands outside the seasons, design 7 "Clock and weather", which is the runtime's and the 3D track's to apply), weather, quest timing by tide (runtime; hooks may read the table later).

## 2. Terms, units and integer functions

- `div` is floor division and `mod` its non-negative remainder (Python `//`, `%`), also for negative numerators. C++ `/`, `%` truncate: write them out.
- `rdiv(a, b)` for b > 0: `(2a + b) div (2b)`, round half up.
- **Sky unit (su)**: 1/25200 of a turn = 1/70 degree. Right ascension (`ra`) 0 to 25199, increasing eastward; declination (`dec`) −6300 to 6300. One day of the year is 120 su of right ascension; one tide 1680 su (24 degrees).
- **Keyed draws** (P3-02 4.1): `draw(K, w0, a, b, k)` with `K = stream_key(seed, name)` and `pick(u, n)`, as P6-08a uses them. No `Rng`, no standard distribution.
- Camps (god and race `camp`): 0 good, 1 neutral, 2 evil. God `domain`: 1 creation, 2 war, 3 death, 4 harvest, 5 craft, 6 wild, 7 oaths, 8 lore, 9 ruin (P5-08 9).

### 2.1 Integer sine (new; the project has none)

`sky_sin_q30(n, m)`, m ≥ 1, is sin(2π n / m) in Q30. Constant `HALF_PI_Q30 = 1686629713` (0x6487ED51).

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
- It runs when `chronology` ran in the same run (check it); otherwise its tables stay empty and `meta.stages` does not name it.
- Code: `worldgen/src/derive/sky.cpp` (season table, tides), `sky_stars.cpp` (constellations), `sky_checks.cpp`, `sky_draw.cpp`; public `worldgen/derive/sky.hpp`, `worldgen/stages/sky.hpp`; reader `worldgen/inspect/sky_index.hpp` (`src/inspect/sky_index.cpp`); report `src/inspect/sky_report.cpp`; data `src/data/kinds_sky.cpp` (tuning id `derive.sky`, data kind `asterism`).
- One thread. It writes its five tables, its `meta.stages` entry and the meta keys of 13.3, nothing else.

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

The phase is d/210 as the design states (Q-D20-9a). So day 105 has `sun` 0 (autumn equinox), days 52 and 53 share the maximum and days 157 and 158 the minimum; the first of a tie is the named day (midsummer 52, midwinter 157), as the design names them. The spring equinox is the turn of the year, between day 210 (`sun` 0) and day 1 (reading R-2). With `warm_lag_days` 12 the warmest day is 64 and the coldest 169 (first of each tie).

Time model for every reader: day d's row holds the values at local noon of day d; the instant τ (in days) of local noon of day d is τ = d, and τ = 0 (noon of day 210 of the year before) is the spring equinox. The sun's right ascension is 120 τ su and its declination `tilt_su` × sin(2π τ / 210), so the model's ecliptic is dec = `tilt_su` × sin(ra) (a simplified sky, consistent by construction). The meridian's right ascension (local sidereal angle) at clock minute m (0 to 1439, 0 the midnight that starts day d) is `lst(d, m) = (120 (d − 1) + 12660 + (m × 25320) div 1440) mod 25200`; at m = 720 it equals 120 d, the sun's.

Tilt (Q-P6-08d-2): with latitude 52 and the shipped `tilt_su` 1494 (21.34°), tan(lat) × tan(tilt) = 0.500, so the geometric day is exactly 16 h at midsummer and 8 h at midwinter, matching the design's figures and `day_amp_min` 240. Between the solstices the table's sine and the geometric day differ by at most about 10 minutes.

### 4.1 The moon (recommended form; Q-P6-08d-1)

Proposal: a synodic month of **P = 30 days** (`moon_period`), seven moons a year, so a given day of the year has the same phase every year and lore can name moons ("the harvest moon", the full moon of tide 8). Not tied to the tides (30 is not a multiple of 14), so phases drift through the tides within a year but repeat each year. The first new moon of the year M is drawn per world: `M = 1 + pick(draw(K_M, 1, 0, 0, 0), P)` (stream 179) when `moon_new` is 0, else `moon_new`. Phase: `moon_age` 0 new, P/2 full. The moon's place on the sky (for the 3D track, not stored): right ascension = the sun's + `moon_age` × 25200 / P (continuous in the runtime), declination `tilt_su` × sin of that right ascension (the same ecliptic). With `moon_period` 0 the world has no moon (both columns 0). Every alternative Paul might choose (28 days tied to two tides, a fixed new moon on day 1, no moon) is a tuning change only: `moon_period`, `moon_new`.

## 5. The order of the tides (`sky_tide`)

### 5.1 The full pantheon

The order is computed when the `god` rows form a **full pantheon**: exactly 15 rows; exactly one of domain 4 (harvest), one of 3 (death), one of 9 (ruin); exactly two of domain 2 (war). Every shipped data root gives one (chronology writes a creator for **every defined race**, present or not, P5-08 6.1 C5, and the nine domain gods; `--races` changes only `race.present`). Otherwise `sky.pantheon_full` is 0, `sky_tide`, `sky_constellation`, `sky_star` and `sky_line` stay empty and `sky_day` is still written (a hand-made data root; no shipped world).

### 5.2 Rules

Tides 1 … 15, cyclic: **the year wraps**, tide 15 is followed by tide 1 (Q-P6-08d-6).

- **H1 fixed**: tide 8 the harvest god, tide 12 the death god, tide 13 the ruin god (design 7).
- **H2 war**: the two war gods hold two distinct tides of 4 to 7.
- **H3 one god per tide**, every god once.
- **H4 creators in awakening order**: the *ordered creators* are the gods of domain 1 whose `race` row has `present` 1, sorted by (`awakening_year`, race id): c_1 … c_p. Their tides ascend: t(c_1) < … < t(c_p). A creator whose race row is absent or has `present` 0 is a **free god**: its people never awoke, so it has no place in the order of awakening (reading R-1).
- **H5 camps**: for every t, the camps of tides t, t+1, t+2 (indices mod 15, 15 then 1) are not all equal. No camp holds more than two running.
- **Spread** (a preference, applied at level 1 when p ≥ 2 and `spread` = 1): the cyclic gaps are g_i = t(c_{i+1}) − t(c_i) for i < p and g_p = t(c_1) + 15 − t(c_p). Among the candidates keep those with the **largest minimum gap**, then among those the **smallest maximum gap**.
- **Free gods**: every god not placed by H1, H2 or H4 (the four domain gods oaths, lore, craft, wild, and creators of absent peoples).

### 5.3 Algorithm (stream 177 `derive.sky.tides`, K_T)

A **skeleton** fixes, for each tide, either the god (H1, H2, H4) or, for a free tide, only its camp. Its key is the 15-tuple k_t = god id for a placed god, 1000 + camp for a free tide.

1. **Enumerate** every skeleton satisfying H1 to H4 whose free tides hold exactly as many tides of each camp as there are free gods of that camp, and keep those satisfying H5. (War: the two war gods, by id, into ordered pairs of distinct tides of 4..7, 12 ways; ordered creators: an ascending choice of p tides among the tides H1 and H2 left; free tides: every camp word with the right counts.)
2. **Spread**: filter as 5.2 (level 1 only).
3. **Sort** the survivors ascending by key, lexicographically. C = their count.
4. **Pick**: index `pick(draw(K_T, 1, 0, 0, 0), C)`.
5. **Fill** each camp k = 0, 1, 2 in turn: F_k = the free gods of camp k ascending id (length m); for i = m − 1 down to 1: j = `pick(draw(K_T, 2, k, i, 0), i + 1)`, swap F_k[i] and F_k[j]; then the r-th free tide of camp k in ascending tide order takes F_k[r].

The enumeration is small: at most about 151,200 skeletons for p = 1 or 2 (12 war placements × 10 or 45 creator choices × 1,260 or 280 camp words), 15,120 for p = 6.

**Ladder** (`sky.order_level`): level 1 is 5.3 as written. If step 1 leaves no skeleton, level 2 drops H4 (every creator is free; no spread). If that is empty too, level 3 drops H5. Level 3 is never empty: H1 and H2 leave ten tides, and any camp word with the free gods' counts fills them.

### 5.4 Satisfiability with the shipped data (argument; the unit test checks all 63 presence sets)

Shipped camps: creators elf (race 1) good, goblin (2) evil, dwarf (3) neutral, faerie (4) good, human (5) neutral, orc (6) evil; domain gods harvest, oaths, lore good; craft, wild, war neutral; conquest (evil war), death, ruin evil. Five of each camp. Awakening years ascend with race id (chronology C3), so the ordered creators are always a subsequence of (G elf, E goblin, N dwarf, G faerie, N human, E orc).

Witness skeleton for every presence set: war (N) at 4, conquest (E) at 6, and the camp word

```
tide  1 2 3 4 5 6 7 8 9 10 11 12 13 14 15
camp  G E N N G E N G N G  G  E  E  N  E
```

It satisfies H5 (checked over all fifteen cyclic triples). Its tides other than 4, 6, 8, 12, 13 read G1 E2 N3 G5 N7 N9 G10 G11 N14 E15 (four G, four N, two E), which hold G E N G N E as a subsequence at tides 1, 2, 3, 5, 7, 15. Put each present creator at its tide in that chain (elf 1, goblin 2, dwarf 3, faerie 5, human 7, orc 15): any present subset keeps ascending order (H4). The other tides of each camp are exactly as many as the remaining gods of that camp (four G, four N, two E in the ten tides, less the present creators), so the free gods fill them. Hence **level 1 is never empty for shipped data**, for every `--races` set.

With all six peoples present the spread filter gives minimum gap 2 and maximum gap 4: a maximum of 3 would need every gap in {2, 3}, which forces the fifth and sixth creators onto tides 11 and 14, and the orc (evil) at 14 makes 12, 13, 14 evil. Example of a full level-1 order (one of many): 1 craft, 2 elf creator, 3 oaths, 4 goblin creator, 5 conquest, 6 dwarf creator, 7 war, 8 harvest, 9 faerie creator, 10 wild, 11 human creator, 12 death, 13 ruin, 14 lore, 15 orc creator (camps N G G E E N N G G N N E E G E; creator gaps 2, 2, 3, 2, 4, 2).

## 6. Constellations (stream 178 `derive.sky.stars`, K_S)

Computed only for a full pantheon, for each god g in ascending id, with its tide t from 5. Tuning names in `code`; u = `unit_su`.

### 6.1 Asterism

The god's asterism is the definition of kind `asterism` (9) that fits it with the highest specificity: it fits when its `domain` is `any` or the god's domain, its `camp` is `any` or the god's camp, and its `race` is `any` or the key of the god's `race` row (`race` 0 never fits a named race). Specificity = the number of its three fields that are not `any`; ties go to the smaller definition index (canonical id order). None fits: fatal `sky: no asterism fits god <g>` (the shipped `wanderer` fits everything).

### 6.2 Centre, rotation, scale

- Centre right ascension `rc = (1680 t + 11820) mod 25200`: the meridian at the midnight after day 14t − 7, the middle of tide t (days 14t − 13 … 14t).
- Centre declination `dc = dec_min_su + pick(draw(K_S, 1, g, 0, 0), dec_max_su − dec_min_su + 1)`. Shipped 1540 to 2800 (22° to 40°): at latitude 52 it culminates at 90° − |52° − dec| = 60° to 78°. Through the tide the constellation's hour angle at midnight stays within ±12°, so it stands high on every night of its tide.
- Rotation `rot = pick(draw(K_S, 1, g, 1, 0), 2 rot_max + 1) − rot_max` degrees; C = `sky_cos_q14(70 rot, 25200)`, S = `sky_sin_q14(70 rot, 25200)`.
- Scale `s = scale_min + pick(draw(K_S, 1, g, 2, 0), scale_max − scale_min + 1)` per mille.

### 6.3 Figure stars

For the asterism's star i = 1 … n with grid point (x, y) (x east, y north):

```
e0 = x × u × s;  n0 = y × u × s
e = rdiv(e0 × C − n0 × S, 1000 × 16384) + pick(draw(K_S, 2, g, i, 0), 2J + 1) − J
n = rdiv(e0 × S + n0 × C, 1000 × 16384) + pick(draw(K_S, 2, g, i, 1), 2J + 1) − J
```

J = `jitter_su`. Role 1 (heart) for i = the asterism's `heart`, else 2. Magnitude in tenths: heart `heart_mag_min + pick(draw(K_S, 3, g, i, 0), heart_mag_max − heart_mag_min + 1)`, other figure stars the same with `star_mag_*`. `heart_mag_max < star_mag_min` (data check), so the heart is the brightest star of its figure. Colour: the heart 1 gold (good), 2 blue (neutral), 3 red (evil) by the god's camp; every other star 0 white.

### 6.4 Loose stars

L = `loose_<camp>_min + pick(draw(K_S, 4, g, 0, 0), loose_<camp>_max − loose_<camp>_min + 1)` (camp word good, neutral, evil). R_l = `loose_r_units × u × s div 1000`. For j = 1 … L, attempts a = 0 … 7: e = `pick(draw(K_S, 4, g, j, 1 + 2a), 2 R_l + 1) − R_l`, n likewise with k = 2 + 2a; accept the first with e² + n² ≤ R_l² and (e − e')² + (n − n')² ≥ (2 × `star_gap_su`)² against every earlier star (e', n') of this constellation (local coordinates). No attempt accepted: the star is dropped and `sky.loose_dropped` += 1. Role 3, colour 0, magnitude from `loose_mag_*` with `draw(K_S, 5, g, j, 0)`.

### 6.5 To the sphere

For a star with local (e, n): `dec = dc + n`; `ra = (rc + rdiv(e × 16384, sky_cos_q14(dec, 25200))) mod 25200`. Shipped declinations stay within 14° to 48°, so the cosine is at least 0.66.

### 6.6 Lines

The asterism's lines, mapped to star ids, each written as (a, b) with a < b.

### 6.7 Field stars (optional; shipped `field_stars` 0; Q-P6-08d-3)

Stream 180 `derive.sky.field` (K_F). For j = 1 … `field_stars`, attempts a = 0 … 7: ra = `pick(draw(K_F, 1, j, 0, a), 25200)`; z = Z_min + `pick(draw(K_F, 1, j, 1, a), 2^30 − Z_min + 1)` with Z_min = `sky_sin_q30(field_dec_min_su, 25200)`; dec = the smallest d in [`field_dec_min_su`, 6300] with `sky_sin_q30(d, 25200)` ≥ z (binary search; uniform on the sphere above that declination). Accept when the star is at least `field_gap_su` (the dot test of 7) from every constellation star; else the next attempt; none: dropped, `sky.field_dropped` += 1. Magnitude `field_mag_min + isqrt(pick(draw(K_F, 2, j, 0, 0), (field_mag_max − field_mag_min)² + 1))` (faint stars more common). Role 4, god 0, colour 0.

### 6.8 Ids and order

`sky_star` ids 1, 2, … : gods ascending; within a god the figure stars in asterism order, then its loose stars in j order; then field stars in j order. `seq` is i or j.

## 7. Separation (the stage checks it; fatal for hand-made tuning)

Unit vector of a star in Q30: cd = `sky_cos_q30(dec, 25200)`, sd = `sky_sin_q30(dec, 25200)`; x = (cd × `sky_cos_q30(ra)`) div 2^30, y = (cd × `sky_sin_q30(ra)`) div 2^30, z = sd. Two stars are **closer than** θ su when x1 x2 + y1 y2 + z1 z2 > `sky_cos_q30(θ, 25200)` × 2^30 (each sum is below 3 × 2^60).

- Within a constellation no two stars are closer than `star_gap_su`.
- Stars of different constellations are never closer than `gap_min_su`.

A violation is fatal: `sky: constellations of gods <a> and <b> overlap` or `sky: stars of god <g> are too close`.

Argument for the shipped values: a figure star lies at most 9 u × s/1000 + √2 J ≤ 540 + 12 = 552 su (7.9°) from its centre, a loose star at most 480 su. Neighbouring centres are 24° of right ascension apart, which at the highest centre declination (40°) is a separation of 18.4° (1,288 su); centres at different declinations are farther apart. So the closest stars of neighbouring constellations are at least 1,288 − 2 × 552 = 184 su (2.6°) apart, above `gap_min_su` 105 (1.5°). Grid points of one figure are at least u × s_min/1000 = 45 su apart, so after jitter (at most 2√2 J ≈ 23) and rounding (3) at least 19 su, above `star_gap_su` 14.

## 8. Tuning `derive.sky` (`game/data/derive/sky.toml`)

Flat integer fields in this order, all required; `SkyTuning{}` equals the shipped file. Every full data root with the kind `derive` gains the file; overlay roots are left alone.

| Field | Range | Shipped | Use |
| --- | --- | --- | --- |
| `latitude_su` | 0 to 5600 | 3640 (52°) | 4, 10 |
| `tilt_su` | 0 to 3500 | 1494 (21.34°) | 4 |
| `day_amp_min` | 0 to 360 | 240 | 4 |
| `warm_lag_days` | 0 to 52 | 12 | 4 |
| `moon_period` | 0 to 60 | 30 | 4.1 |
| `moon_new` | 0 to 60 (0: drawn) | 0 | 4.1 |
| `spread` | 0 to 1 | 1 | 5.2 |
| `dec_min_su`, `dec_max_su` | −2000 to 4200 each | 1540, 2800 | 6.2 |
| `rot_max` | 0 to 180 | 25 | 6.2 |
| `scale_min`, `scale_max` | 500 to 1000 each | 750, 1000 | 6.2 |
| `unit_su` | 10 to 120 | 60 | 6.3 |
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

36 fields. Loader messages as P6-05 8. Data check `sky_ranges`, failing messages joined by `; `: `sky: <a> above <b>` for each pair min/max out of order (the dec, scale, three magnitude, three loose and the field magnitude pairs); `sky: heart_mag_max must be below star_mag_min`; `sky: moon_new above moon_period`; `sky: unit_su × scale_min div 1000 must be at least 3 × jitter_su + star_gap_su + 3` (7's spacing bound).

Not tuning (design constants, `SKY_*` in `sky.hpp`): 210 days, 15 tides of 14, fixed tides 8, 12, 13, the war window 4 to 7, the camp run limit 2.

## 9. Data kind `asterism` (`game/data/asterisms/`)

Required kind; every full data root gains the shipped directory. Fields, all required, in this order: `name` string(32) (the constellation's name, "the Sheaf"), `domain` enum(any, creation, war, death, harvest, craft, wild, oaths, lore, ruin), `camp` enum(any, good, neutral, evil), `race` string(32, id) (`any` or a race key; not a reference, so roots with fewer races load), `heart` int(1, 12), `stars` array(record {x int(−9, 9), y int(−9, 9)}, 3, 12), `lines` array(record {a int(1, 12), b int(1, 12)}, 2, 16).

Data check `asterism_shape` (messages prefixed `asterism <id>: `): `star <i> lies outside radius 9` (x² + y² > 81); `stars <i> and <j> coincide`; `heart <h> is not a star`; `line <k> is bad` (a = b or an index past the stars); `line <k> repeats`; `the figure is not connected` (every star reachable through lines). No two definitions may have the same (domain, camp, race): `asterisms <a> and <b> fit the same gods`.

### 9.1 Shipped asterisms (16; Q-P6-08d-5)

Grid points in order (star 1 first); lines as star-index pairs.

| id | name | domain, camp, race | stars | heart | lines |
| --- | --- | --- | --- | --- | --- |
| `sheaf` | the Sheaf | harvest, any, any | (0,−7) (0,−2) (−4,6) (0,7) (4,6) (−2,−2) (2,−2) | 4 | 1-2 2-3 2-4 2-5 2-6 2-7 |
| `ring` | the Ring | oaths, any, any | (0,6) (5,3) (5,−3) (0,−6) (−5,−3) (−5,3) | 1 | 1-2 2-3 3-4 4-5 5-6 1-6 |
| `lamp` | the Lamp | lore, any, any | (−5,−4) (5,−4) (3,0) (−3,0) (7,1) (0,3) (0,7) | 7 | 1-2 2-3 3-4 1-4 3-5 4-6 3-6 6-7 |
| `hammer` | the Hammer | craft, any, any | (0,−7) (0,−2) (0,3) (−5,3) (5,3) (5,7) (−5,7) | 6 | 1-2 2-3 3-4 3-5 5-6 6-7 4-7 |
| `stag` | the Stag | wild, any, any | (0,−6) (0,0) (−3,3) (−5,7) (−7,4) (3,3) (5,7) (7,4) | 2 | 1-2 2-3 3-4 3-5 2-6 6-7 6-8 |
| `shield` | the Shield | war, neutral, any | (−5,6) (0,6) (5,6) (5,0) (0,−7) (−5,0) (0,1) | 7 | 1-2 2-3 3-4 4-5 5-6 1-6 2-7 |
| `banner` | the Banner | war, evil, any | (−4,−7) (−4,2) (−4,7) (5,7) (2,4) (5,1) | 4 | 1-2 2-3 3-4 4-5 5-6 2-6 |
| `hourglass` | the Hourglass | death, any, any | (−5,7) (5,7) (0,0) (−5,−7) (5,−7) | 3 | 1-2 2-3 1-3 4-5 3-5 3-4 |
| `broken_tower` | the Broken Tower | ruin, any, any | (−4,−7) (4,−7) (4,4) (1,1) (−1,6) (−4,5) | 5 | 1-2 2-3 3-4 4-5 5-6 1-6 |
| `tree` | the Tree | creation, any, elf | (0,−7) (0,−1) (0,5) (−5,1) (5,1) (−3,7) (3,7) | 3 | 1-2 2-3 2-4 2-5 3-6 3-7 |
| `claw` | the Claw | creation, any, goblin | (0,−5) (0,0) (−6,4) (−2,7) (2,7) (6,4) | 1 | 1-2 2-3 2-4 2-5 2-6 |
| `mountain` | the Mountain | creation, any, dwarf | (−7,−5) (−3,4) (0,0) (3,6) (7,−5) (0,−5) | 4 | 1-2 2-3 3-4 4-5 5-6 1-6 |
| `moth` | the Moth | creation, any, faerie | (0,3) (0,−3) (−6,6) (−5,−4) (6,6) (5,−4) | 1 | 1-2 1-3 3-4 2-4 1-5 5-6 2-6 |
| `crown` | the Crown | creation, any, human | (−6,−3) (6,−3) (6,4) (3,0) (0,6) (−3,0) (−6,4) | 5 | 1-2 2-3 3-4 4-5 5-6 6-7 1-7 |
| `axe` | the Axe | creation, any, orc | (0,−7) (0,2) (0,6) (6,6) (6,1) | 4 | 1-2 2-3 3-4 4-5 2-5 |
| `wanderer` | the Wanderer | any, any, any | (−6,−2) (−2,1) (2,−1) (6,2) | 2 | 1-2 2-3 3-4 |

Every shipped god gets its own asterism (specificity 1 or 2), so the fifteen names of a shipped world are distinct; `wanderer` serves hand-made pantheons. Each shipped figure has 5 to 8 stars and 5 to 8 lines and is connected.

# Part 2. Schema, readers and checks

## 10. Streams

| # | Name | Keys (w0, a, b, k) | Section |
| --- | --- | --- | --- |
| 177 | `derive.sky.tides` (K_T) | (1, 0, 0, 0) pick; (2, camp, i, 0) fill | 5.3 |
| 178 | `derive.sky.stars` (K_S) | (1, god, 0..2, 0); (2, god, i, 0..1); (3, god, i, 0); (4, god, 0, 0) and (4, god, j, 1..16); (5, god, j, 0) | 6 |
| 179 | `derive.sky.moon` (K_M) | (1, 0, 0, 0) | 4.1 |
| 180 | `derive.sky.field` (K_F) | (1, j, 0..1, a); (2, j, 0, 0) | 6.7 |

Appended to the registry (180 streams). Keyed only; no earlier draw moves. Stream 180 draws nothing with the shipped tuning.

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

Rows: `sky_day` days 1 to 210; `sky_tide` tides 1 to 15; `sky_constellation` ascending god (`ra`, `dec` the centre; `stars` and `lines` its counts); `sky_star` ascending id (6.8; `gx`, `gy` the asterism grid point of a figure star, 0 for loose and field stars, so the reader recomputes positions without the data root); `sky_line` ascending (a, b). Empty in a world without the stage. The empty world grows by five pages (the engineer records the count; expected 86). `SCHEMA_VERSION`, `PRAGMA user_version`, `meta.schema_version` 34; readers refuse 33. `schema.md` gains the DDL, the codes and a changelog row.

### 11.2 Codes

`sky_day.season` 1 spring, 2 summer, 3 autumn, 4 winter. `sky_tide.camp` 0 to 2; `kind` 1 fixed (H1), 2 war (H2), 3 creator in awakening order (H4), 4 free. `sky_star.role` 1 heart, 2 figure, 3 loose, 4 field; `colour` 0 white, 1 gold, 2 blue, 3 red. Angles in su; `rotation` in degrees; `scale` per mille; `mag` tenths of a magnitude (lower is brighter).

### 11.3 Meta keys

`sky.<field>` for the 36 fields of 8, and `sky.pantheon_full`, `sky.order_level`, `sky.order_skeletons` (C of 5.3), `sky.order_pick` (the index), `sky.creator_gap_min`, `sky.creator_gap_max` (of the chosen order; 0 when p ≤ 1 or no full pantheon), `sky.moon_new_day` (M, 0 without a moon), `sky.loose_dropped`, `sky.field_dropped`: 45 keys, canonical decimal, in key order, in every world that ran `sky`. Missing or not canonical is `meta_value_invalid`.

### 11.4 `hash --detail` lines that move

Against 0.57.0 on the same seed: `file`, `schema`, `table meta` and the five new `table` lines. No other line moves; both history reports differ only in `generator_version`.

## 12. Library and reader

`worldgen/derive/sky.hpp` (pure): `sky_sin_q30`, `sky_cos_q30`, `sky_sin_q14`, `sky_cos_q14`, `sky_rdiv`, `sky_day_rows(tuning, seed)`, `sky_lst(day, minute)`, `sky_tide_order(gods, races, seed, tuning)` returning `{level, skeletons, pick, gap_min, gap_max, god_of_tide[15], kind[15]}` (empty when not a full pantheon), `sky_constellations(...)`, `sky_tuning_from`, `sky_tuning_from_meta`, `sky_tables_problem`, the `SKY_*` constants.

`worldgen/inspect/sky_index.hpp`:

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
};
std::string_view sky_season_word(int);   // "spring", "summer", "autumn", "winter"
std::string sky_tide_text(const SkyIndex&, int tide, std::string_view god_name);
    // "tide 8, days 99 to 112: <god name>, under the Sheaf"
```

Every consumer (report, `render`, the viewer, the 3D track, later lore and hooks) reads through `SkyIndex`.

## 13. Reader checks (`sky_tables_problem`, prefix `sky: `; first failure returned; both readers give the same)

| # | Check | Message |
| --- | --- | --- |
| SK0 | rows only when `sky` in `meta.stages`; when it ran, 210 day rows, and tide, constellation and star rows exactly when `sky.pantheon_full` is 1 | `rows in a world without sky`; `the world ran sky but has <n> day rows`; `tide rows do not match pantheon_full` |
| SK1 | `sky_day`: days 1 to 210 ascending; every column equals 4 from the meta tuning and the seed | `day <d> has bad values` |
| SK2 | `sky_tide`: tides 1 to 15 ascending; `first_day` = 14(t − 1) + 1; each god of the `god` table once; `camp` the god's; `kind` matches H1, H2, H4 | `tide <t> has a bad value` |
| SK3 | H1 and H2 hold; at level ≤ 2, H5 holds | `tides <t>, <t+1>, <t+2> share camp <word>` (t the first such tide, indices wrapping) |
| SK4 | at level 1, H4 holds | `creators out of awakening order at tide <t>` |
| SK5 | the order equals 5.3 recomputed from the `god` and `race` rows, the seed and the meta tuning; `sky.order_*` and `sky.creator_gap_*` match | `tide order differs from the rule at tide <t>`; `meta: sky.<key> is <v> and does not fit the order` |
| SK6 | `sky_constellation`: one row per god ascending; `tide` = `tide_of_god`; `ra` = 6.2's centre for that tide; `dec` in [dec_min, dec_max]; `rotation`, `scale` in range; `stars`, `lines` equal the counts | `constellation of god <g> has a bad value` |
| SK7 | `sky_star`: ids 1 … ascending, gapless, in 6.8's order; ra 0 to 25199, dec −6300 to 6300; role, colour and mag in range; one heart per god, brightest of its figure; no two stars of one god closer than `star_gap_su` | `star s<id> has a bad value`; `stars s<a> and s<b> are too close` |
| SK8 | `sky_line`: a < b, both figure or heart stars of the same god, column `god` theirs; each god's figure connected through its lines | `line s<a>-s<b> has a bad value`; `figure of god <g> is not connected` |
| SK9 | no stars of different gods closer than `gap_min_su` (field stars excepted) | `constellations of gods <g1> and <g2> overlap at s<a> and s<b>` |
| SK10 | every star row equals 6 recomputed from `gx`, `gy`, the role and seq, the seed and the meta tuning; `sky.loose_dropped`, `sky.field_dropped`, `sky.moon_new_day` match | `star s<id> differs from the rule`; `stars differ from the rule at the end`; `meta: sky.<key> is <v> and does not fit the stars` |

SK10 cannot check the asterism choice or the grid points against the data root (the reader has none); it checks positions, magnitudes, loose and field stars. The reference's `check-world --data DIR` also checks the asterisms.

## 14. Determinism notes (for the auditor)

- Integers only, drawing included. Largest products: `series` t × x < 2^62; r × `HALF_PI_Q30` < 2^52 (m ≤ 25200 × 4); the unit-vector dot sums < 3 × 2^60; rotation e0 × C < 2^35. All int64.
- `div`, `mod` and `rdiv` on negative numerators written out; `>>` on negative values is not used (write `div 2^k`).
- Draws: streams 177 to 180, keyed by fixed constants, god ids, star indices and attempt numbers; no `Rng`. The lint rule `history-sequential-rng` covers `worldgen/src/derive/`.
- The skeleton list is sorted by a total key (5.3) before the pick, so enumeration order does not matter. Free-god fill: ascending id, keyed Fisher–Yates. Gods, stars and attempts in ascending order. No unordered container, pointer value, clock or thread count.

# Part 3. Report, drawing, viewer

## 15. World report v17

Header `# worldgen report v17`; every v16 line unchanged. Appended last when `meta.stages` holds `sky`:

```
[sky]
pantheon_full = <0|1>
order_level = <1..3>
order_skeletons = <C>
tides = <god of tide 1>/<…>/<god of tide 15>
tide_camps = <camp 1>/<…>/<camp 15>
creator_gaps = <min>/<max>
constellations = <n>
stars = <heart>/<figure>/<loose>/<field>
lines = <n>
loose_dropped = <n>
field_dropped = <n>
moon = <period>/<new day>
day_minutes = <min>/<max>
noon_alt_su = <min>/<max>
longest_day = <first day with the largest day_minutes>
shortest_day = <first day with the smallest>
warmest_day = <first day with the largest warmth>
coldest_day = <first day with the smallest>
```

Without a full pantheon the tide lines print `-`; `constellations = 0`, `stars = 0/0/0/0`.

## 16. Drawing: `render --sky <tide>`

`worldgen-cli render --db <world> --sky <t> [--out PATH]`, t 1 to 15 (needs a full pantheon; else exit with `sky: the world has no tides`). File `<stem>.sky-<t>.png`, 1024 × 1024 RGBA, `src/inspect/sky_draw.cpp` (`render_sky(index, tide)`; pixels also exposed for tests).

The sky at the midnight in the middle of tide t (meridian `lst` = 1680 t + 11820), seen from latitude `latitude_su`, zenith at the centre, north up, east left (a star chart held overhead), stereographic. For a star with Q30 values cd, sd (its dec), ch, sh (hour angle H = lst − ra), cp, sp (latitude): q = (cd × ch) div 2^30; up = (sp × sd + cp × q) div 2^30; north = (cp × sd − sp × q) div 2^30; east = −((cd × sh) div 2^30). Visible when up > 0; pixel px = 512 − (500 × east) div (2^30 + up), py = 512 − (500 × north) div (2^30 + up).

- Outside the horizon circle (radius 500 about (512, 512)) black; inside (8, 10, 24); the horizon ring 1 px (90, 90, 100); tick marks of 12 px at N, E, S, W inward from the ring.
- Lines (Bresenham, 1 px) between visible stars only: the tide's own constellation (230, 190, 90), others (60, 70, 110). Lines in (a, b) order, others first.
- Stars in id order, a filled disc of radius max(1, (60 − mag) div 12): colour 0 (235, 235, 235), 1 (255, 210, 120), 2 (170, 200, 255), 3 (255, 110, 90).

No text. The CLI test and the golden hash the RGBA buffer.

## 17. The 2D viewer (minimal)

No Sky tab this stage (recommendation: the PNG of 16 is enough for review, and the turning sky belongs to the 3D track). The Gods tab shows under each god one line, `sky_tide_text` (for example `tide 8, days 99 to 112: Ithmar, under the Sheaf`). Headless check **Y0** (`--expect-sky`): on the main check world each god's line equals `sky_tide_text` from `SkyIndex`, and the fifteen tides are distinct. Check worlds unchanged.

## 18. For the 3D track (its own stage; nothing in `gdext/src/terrain/` changes here)

- Load `SkyIndex` with the world. When `has_sky()`: the clock gives a running day count; `day_of_year` maps it to 1 … 210, `day(d)` gives the sun's declination and noon height, the day length (lamps and schedules by `day_minutes`, sunrise at 720 − `day_minutes`/2 solar minutes), the warmth (the yearly temperature swing for the snow line, step 2 of the seasonal looks), the season and the moon's age and light.
- Sun and sky: the meridian angle at clock minute m is `sky_lst(d, m)` (4). A star's hour angle is lst − ra; altitude and azimuth follow from `latitude_su` by the usual formulas (floats are fine at runtime). The sun's right ascension is 120 τ su and its declination `tilt_su` × sin(2π τ/210), τ = d − 0.5 + m/1440; the moon's right ascension adds `moon_age` × 25200/P (4.1). The geometric day agrees with `day_minutes` within about 10 minutes.
- Constellations: draw `stars()` with magnitudes and colours, `lines_of(god)` as faint figure lines (or only for the current tide's god); the current tide's constellation is the one near the meridian at midnight. Keep the track's own background stars at least 0.5° from every stored star and fainter than magnitude 4 while `field_stars` is 0.
- Land under a mood stands outside the seasons (design 7): the track ignores `warmth` and `season` for looks on mood ground.
- A world from before 0.58.0 has no rows: keep V3D-14's fixed spring day as the fallback.

# Part 4. Invariants, targets, tests

## 19. Invariants (every seed)

1. 210 day rows equal to 4; with a full pantheon, 15 tides, each god once, H1 to H3 always, H5 at levels 1 and 2, H4 at level 1.
2. Shipped data: `sky.order_level` is 1 for every seed and every `--races` set.
3. Every god has a constellation of at least 3 figure stars, one heart (its brightest figure star) and a connected figure; separations of 7 hold.
4. Every table equals the recomputation (SK1, SK5, SK10).
5. Identity: every layer and table of 0.57.0 other than `meta` is byte-identical; both history reports differ only in `generator_version`.
6. Determinism: two runs and any thread count give the same bytes.

## 20. Targets (1024 defaults; A seeds 0 to 99, B 100 to 199)

| # | Target | Bound |
| --- | --- | --- |
| SY1 | invariants 1 to 6 | hard, every world of A and B, seed 3 at 2048 and `--races elf,orc` seeds 0 to 9 |
| SY2 | identity | hard; `hash --detail` against 0.57.0 differs only in the lines of 11.4 |
| SY3 | level 1 for all 63 presence sets of the six shipped races | hard (unit test of `sky_tide_order`, no world generated) |
| SY4 | variety of orders | at least 50 distinct `tides` lines in A ∪ B; each of oaths, lore, craft, wild in at least 5 distinct tides over A ∪ B; each war god in each of tides 4 to 7 in at least 10 worlds; the reference reports C for all six present (expected well above 24) |
| SY5 | floor (poorest world) | every world: 15 constellations, each with at least 5 figure stars, at least 5 lines and at least 1 loose star; at least 90 constellation stars in the world; 15 distinct constellation names |
| SY6 | height | every constellation centre culminates at 60° to 78° (dec 1540 to 2800) |
| SY7 | separation (reported) | smallest gap between constellations over A ∪ B, expected above 2.4°; `loose_dropped` 0 in at least 95% of worlds |
| SY8 | day table | `day_minutes` 480 and 960, longest day 52, shortest 157, warmest 64, coldest 169, `noon_alt_su` 1166 to 4154, `moon_lit` 0 and 1000 present: every world |
| SY9 | size and time | the five tables at most 16 KB per world; `generate` at most +0.2 s processor time at 1024; `SkyIndex::load` at most 50 ms |

No calibration round is planned: the rules are exact and the targets are structural. A miss goes to the lead.

## 21. Hash cases

No case is added. Every one of the 23 cases that runs history gains the five tables and the `[sky]` block in its detail lines and reports, so the tide order, the constellations and the day table are compared across compilers; `hist-races-elf-orc-1024` covers absent peoples' creators as free gods. The ladder's levels 2 and 3, a missing pantheon and field stars never occur with shipped data and stay in fixtures (23.4). Validation reports `sky.order_level` and `sky.order_skeletons` across the cases.

## 22. Tests

### 22.1 CTest entries (new)

| Entry | Content |
| --- | --- |
| `worldgen-tests-sky` | `derive_sky_p608d_test.cpp`: data kind `asterism` and its checks, `sky_ranges`, schema 34 refusal of 33, meta keys, SK0 to SK10 on corrupt copies (exact messages, first error, both readers), report v17, `render_sky` pixels |
| `worldgen-tests-sky-unit` | `derive_sky_p608d_unit_test.cpp`: `sky_sin_q30` against the golden vectors (every day of 210, m = 25200 at quadrant edges, negative n); `rdiv` at ±0.5; the day table's named days; `sky_tide_order` on hand pantheons (all 63 presence sets of the shipped six: level 1; a pantheon forcing level 2; one forcing level 3; 14 gods: not full; `spread` 0; p = 0, 1, 6); the spread filter; the fill shuffle; asterism choice by specificity and tie; loose-star attempts and drops; field stars; the separation fatal |
| `worldgen-tests-sky-golden` | `derive_sky_p608d_golden_test.cpp` |
| `worldgen-tests-sky-property` | shipped seeds 0 to 9 at 512 and `--races elf,orc` seeds 0 to 4: invariants 1 to 6, threads 1 and 4 |
| `worldgen-tests-slow-sky` | suite `sky-slow`: shipped 0 and 1 at 1024 with identity against 0.57.0's golden; seed 3 at 2048 |
| `worldgen-cli-tests-sky` | `cli_sky_p608d_test.cpp`: `--until creatures`, `--until sky`, the full run; report v17 with and without `[sky]`; `render --sky 1` and `--sky 8`, the refusal without tides and of t outside 1 to 15 |

Adapter `worldgen/tests/derive/p6_08d_api.hpp`. The entries are small; none should approach the longest debug entries.

### 22.2 Reference

`worldgen/tests/reference/p6_08d_sky_reference.py` recomputes from this text alone, without the C++: the integer sine, the day table, the tide order (enumeration, spread, pick, fill, ladder), the constellations, the meta keys, the `[sky]` lines and the `render --sky` pixel hash. Commands `golden [--check]`, `vectors` (sine table, day table, the skeleton counts for all 63 presence sets), `check-world <db> [--tuning shipped|DIR] [--data DIR]`, `identity`, `census <dir>` (20's measures over a set of worlds), `dump <db>`, `selfcheck`. It needs P3-02's `draw` and `pick` and P0-01's `stream_key`, which earlier references carry. `p3_data_reference.py` learns the kind `asterism` and the id `sky`.

### 22.3 Golden files

- **New** `worldgen/tests/golden/p6-08d-sky.txt` from the reference: constants, the sine vectors, the 210 day rows of the shipped tuning, skeleton counts and level for all 63 presence sets, the hand pantheons' orders, and world cases `sky-small` seeds 0 to 4 at 512, `sky-field` seed 0 at 512 and shipped 0 and 1 at 1024 (the five table hashes, the `[sky]` lines, the meta lines, `render --sky 1` and `--sky 8` pixel hashes).
- **New** identity golden `worldgen/tests/golden/p6-08d-identity.txt`, recorded from 0.57.0 (shipped 0 and 1 at 1024): every `hash --detail` line but `file`, `schema`, `table meta` and the five new tables, and both history reports without `generator_version`. It must not move.
- **Older goldens** by L-M1 only (version constants, header v17, world-file and whole-report hashes, table lists that print the empty new tables, `EMPTY_WORLD_PAGES`, `p3-01-data.txt` for the new data files). No other line may move.

### 22.4 Fixtures

`worldgen/tests/data/sky/`: `sky-small` (shipped values), `sky-field` (`field_stars` 300, `moon_period` 28, `moon_new` 1, `spread` 0), `sky-tight` (`dec_max_su` 4200, `scale_min` 1000, `jitter_su` 20, so the stage's separation fatal fires; a C++ case expects the message). Hand pantheons for the ladder are unit-test inputs, not data roots.

# Part 5. Readings, proposals, questions

## 23. Readings

- **R-1 Absent peoples.** A creator whose people is not present never awoke, so the design's "in the order their peoples awoke" does not place it; it is a free god, placed like oaths or lore under the camp rule. Its constellation and tide exist as for any god (chronology keeps every creator, P5-08).
- **R-2 The equinox.** The design's phase is day/210, which puts the equinox exactly between day 210 and day 1 and gives the named days 52, 105 and 157 (52 and 157 as the first of two equal days). The table follows that phase literally.
- **R-3 Spread.** "Spread through the year" is read as: maximise the smallest gap between successive creators, then minimise the largest. A strict rule (every gap 2 or 3) is impossible with all six peoples present (5.4), so a preference, not a hard rule.
- **R-4 The design's fixed numbers are constants**, not tuning (8); latitude and tilt are tuning, with latitude shipped at the design's 52.

## 24. Proposals entry (for the lead to file, "P6-08d The sky table")

Schema 34 adds `sky_day`, `sky_tide`, `sky_constellation`, `sky_star` and `sky_line`, written by the derivation stage `sky` after `creatures` and before `hooks`; data kind `asterism` (16 shipped figures) and tuning `derive.sky`; streams 177 to 180. The order of the tides is a keyed pick among every arrangement satisfying the design's fixed tides, the war window, creators of present peoples in awakening order and no camp three running (the year wraps), preferring the most even spread of creators; creators of absent peoples are free gods (R-1). The season table is stored, built on a new integer sine (`sky_sin_q30`). For the design conversation: (a) design 7 says the autumn equinox on day 105 "opens the eighth tide", but tide 8 runs from day 99 to 112, so the equinox falls in the middle of it (midsummer and midwinter likewise fall inside the fourth and twelfth tides, as the design says); (b) at latitude 52 a day of 8 to 16 hours needs an axial tilt of about 21.3°, not Earth's 23.4° (which gives about 7.6 to 16.4 hours); (c) the moon as proposed in 4.1, once Paul decides.

## 25. Questions for Paul (rows for `docs/questions-for-paul.md`)

1. **Q-P6-08d-1 The moon.** Recommend a month of 30 days, seven moons a year, so each day of the year has the same phase every year and lore can name moons; the first new moon drawn per world. Alternatives: 28 days (two tides per moon, phases drifting from year to year), a new moon fixed on day 1, or no moon. Any of them is a tuning change.
2. **Q-P6-08d-2 Tilt.** Recommend 21.34°, so the sun's path and the 8 to 16 hour day of the design agree exactly at the solstices (noon sun 59° at midsummer, 17° at midwinter). Alternative: Earth's 23.4° with days of 7.6 to 16.4 hours.
3. **Q-P6-08d-3 Background stars.** Recommend none stored: the 3D track keeps its own fainter field, at least 0.5° from the stored stars. Alternative: store about 400 faint field stars (6.7 is already specified, shipped at 0; about 6 KB a world), so every reader draws the same sky.
4. **Q-P6-08d-4 Creators and spread.** Recommend R-1 and R-3: creators of absent peoples placed freely, and the most even spread of the present creators (gaps of 2 to 4 tides with all six). Alternative: absent creators after the present ones in race order (this can make the rule unsatisfiable, for example with goblins absent and orcs last).
5. **Q-P6-08d-5 Figures and names.** Recommend the sixteen figures of 9.1 as a first set (Sheaf, Ring, Lamp, Hammer, Stag, Shield, Banner, Hourglass, Broken Tower; Tree, Claw, Mountain, Moth, Crown, Axe for the creators). They are data, so names and shapes can change without code.
6. **Q-P6-08d-6 The year wraps.** Recommend that the camp rule counts across the turn of the year (tide 15 then tide 1), since the calendar is a cycle. Alternative: check runs within one year only, which allows three tides of a camp across the new year.

## Revision notes

- r1 (2026-12-21): first text.
