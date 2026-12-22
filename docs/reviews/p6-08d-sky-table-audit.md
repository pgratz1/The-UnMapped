# P6-08d the sky table: determinism audit

Auditor: determinism-auditor. Change: `origin/main` (23302e00) `...2bbaaf2c` on `p6/08d-sky-table` (generator 0.58.0, schema 34, world report v17, streams 177 to 180). Scope: `worldgen/src`, `worldgen/include`, `tools/worldgen-cli/cli.cpp`, `game/data/derive/sky.toml`, `game/data/asterisms/`, `tools/lint`. Spec `docs/specs/p6-08d-sky-table.md` sections 2 and 4 to 16, with the round-2 rules of `docs/reviews/p6-08d-round2-notes.md`: bands, the sixteen figures, labels and the font.

## Verdict

**Pass with advisories.** There are no blocking findings. The three advisories below cannot change output from a world the generator wrote.

## What was checked

- **Floating point and platform maths.** None of the new files contain `float`, `double`, `<cmath>`, standard-library transcendental functions, distributions, `std::clamp`, `std::getenv`, clocks or unordered containers. The files are `sky.cpp`, `sky_stars.cpp`, `sky_checks.cpp`, `sky_index.cpp`, `sky_report.cpp`, `sky_draw.cpp`, `kinds_sky.cpp`, the two headers and the CLI's `run_render_sky`. The lint finds nothing.
- **Integer sine (`sky.cpp` 77 to 140).** The worst-case magnitudes are below the int64 limit (2^63, about 9.2e18):
  - In `series`, x is at most `HALF_PI_Q30` (about 1.69e9), so t × x is at most 2.85e18, and (t × x / 2^30) × x is at most 4.5e18. Both numerators are non-negative, so `/` is floor.
  - `rr × HALF_PI_Q30`: rr is at most m, and m is at most 2^31 by the guard, so the product is at most 3.6e18. All callers in the stage pass m of 25,200 (100,800 for cosine) or less.
  - Quadrant reduction uses `sky_mod` and `sky_div`, which write out floor division on negatives. `sky_rdiv` is `sky_div(2a + b, 2b)`.
  - `sky_cos_q30` calls with 4n + m and 4m. Every n in the stage is bounded by a turn, a declination or a day.
- **Other products.**
  - The unit-vector dot product is 3 × (2^30 + ε)^2, about 3.5e18.
  - The cosine threshold `cos × 2^30` is at most 2^60.
  - In the projection (`sky_draw.cpp` 202 to 214), `sp × sd + cp × q` is at most 2^61, and `RADIUS × east` is at most 5.4e11. The divisor Q + up is positive because `up > 0` is tested first.
  - Figure placement: e0 is at most 9 × 120 × 1000, and e0 × C is at most 1.8e10.
  - The field-star range `2^30 − zmin + 1` is at most 2^31 + 1.
  - The pole guard `cosd <= 0` is fatal, so `rdiv(e × 2^14, cosd)` never divides by zero. Under the range limits, the highest star declination is 4900 + 1110, below 6300.
- **Draws.** Only keyed `history::draw` calls are used, with no `Rng`. Each draw's arguments are unique within its stream:
  - Stream 177 (K_T): (1,0,0,0) for the pick; (2,k,i,0) for the Fisher–Yates shuffle of each camp.
  - Stream 178 (K_S):
    - (1,g,0..2,0) for declination, rotation and scale;
    - (2,g,seq,0/1) for the jitter;
    - (3,g,seq,0) for the magnitude;
    - (4,g,0,0) for the loose-star count;
    - (4,g,q≥1,1..16) for the loose-star attempts;
    - (5,g,q,0) for the loose-star magnitude.
  - Stream 179 (K_M): (1,0,0,0).
  - Stream 180 (K_F): (1,q,0,a), (1,q,1,a) and (2,q,0,0).
- **Tide order.**
  - The enumeration is a deterministic recursion. The survivors are `std::array<int64,15>` keys, sorted lexicographically by `stable_sort`, which is a total order. Equal keys can only be identical tuples, so the choice made by `pick` does not depend on how ties are ordered.
  - Free gods are taken in ascending id and shuffled with keyed draws.
  - The war gods and the creators are sorted by (year, race, god).
  - `run_sky` and the reader both sort the god rows by id before the order is computed.
- **Asterism choice.** Definitions are in ascending canonical id (`content.cpp` 111 `stable_sort`), and the first highest specificity wins (spec 6.1).
- **Row order and keys.**
  - The writer enforces ascending keys for all five tables (`require_next_id` and `require_next_pair`):
    - `sky_day` 1 to 210;
    - `sky_tide` 1 to 15;
    - constellations by ascending god;
    - star ids gapless, figure stars then loose stars for each god, then field stars;
    - lines sorted by (a, b), `WITHOUT ROWID`.
  - The meta keys come from fixed lists.
- **Reader.** There is one path, `SkyIndex::load`, which runs SK0 to SK10 and is used by both `report` and `render --sky`. It recomputes from meta, the god and race rows, and the seed only. `FatalError` and `bad_alloc` are mapped to errors.
- **MSVC hazards.**
  - Every int64-to-int or int64-to-size_t narrowing is an explicit cast (`i32`, `static_cast`).
  - Every vector built from an iterator pair has the same element type.
  - `char` in `sky_glyph` and `plan_font_5x7` is compared only against ASCII ranges, so a high byte draws blank whatever the signedness.
  - No shift of a negative value: `>>` applies only to `uint8_t` glyph rows.
- **Chart.**
  - Bresenham lines, labels and discs are integer-only.
  - The drawing order is fixed: other lines, own lines, other labels, own label, then stars in id order.
  - The label slide uses `isqrt_u64`.
- **Lint.**
  - The engineer's addition `worldgen/include/worldgen/stages/sky` to `DERIVE_DIRS` is correct. `worldgen/src/derive/` and `include/worldgen/derive/` were already covered.
  - `--self-test` passes (27 snippets), and the full lint reports 0 findings in 334 files.
  - I added no new rule. `std::clamp` (33 existing uses) stays a review item, not a lint rule.

## Evidence

The same-day `linux-gcc-release` and `linux-clang-release` builds were up to date (`ninja -n`: no work). Outputs are under `~/.cache/the-unmapped/out/p6-08d/audit/`.

I generated six worlds:

- seeds 0, 7, 42 and 105 at 1024;
- seed 3 at 1024 with `--races elf,orc`;
- seed 90 at 512.

The results:

- The `world.db` files are **byte-identical** between GCC and Clang.
- The `hash --detail` lines and the world reports, including `[sky]`, are identical.
- The `render --sky` PNGs for tides 1, 8 and 13 (18 per compiler) have identical SHA-256 hashes.
- Every world reached order level 1. The elf and orc world (seed 3) has 6,344 skeletons; seed 90 at 512 has 16.

## Advisories

- **A1. SK10 can overflow on a hand-made table (`sky_checks.cpp` 355; `sky_stars.cpp` 253 to 254).**
  - SK7 does not bound `gx`, `gy` or `seq`, and SK10 feeds them into `sky_figure`. There, `p.x × u × scale` is signed overflow (undefined behaviour) for |gx| above about 7e12.
  - Generator output is always within ±9.
  - Fix: in SK7, check that `gx` and `gy` are in −9..9 and `seq` is in 1..16 for figure and heart stars (with `gx = gy = 0` for loose and field stars), and return `star s<id> has a bad value`.
- **A2. Double prefix in errors.** `SkyIndex::load` (`sky_index.cpp` 103) prepends `sky: ` to a `FatalError` whose text already starts with `sky: `, for example a god camp outside 0..2 (`sky.cpp` 462). This is cosmetic. Fix: pass `e.what()` through unchanged.
- **A3. Coverage.**
  - No cross-compiler case uses `field_stars > 0`, order levels 2 or 3, or a moon with `moon_new` fixed.
  - MSVC is proven only by CI scope `stage`.
  - The code paths are integer-only and order-defined. A fixture world with `field_stars` above 0 in `world-hashes.sh` would close the gap.
