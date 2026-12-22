# P6-08d the sky table: implementation notes

Spec `docs/specs/p6-08d-sky-table.md` r1 (Paul's answers Q-P6-08d-1 to 6, all as
recommended). Generator 0.58.0, schema 34, world report format v17, 180 streams,
18 pipeline stages (`sky` after `creatures`, before `hooks`).

## What is built

- Stage `sky` (`worldgen/src/derive/sky.cpp`, `sky_stars.cpp`; reader checks
  SK0 to SK10 in `sky_checks.cpp`; data kinds in `src/data/kinds_sky.cpp`).
- Tables `sky_day`, `sky_tide`, `sky_constellation`, `sky_star`, `sky_line`
  (DDL count 67).
- Tuning `derive.sky` (`game/data/derive/sky.toml`), required data kind
  `asterism` with the sixteen asterisms of 9.1 in `game/data/asterisms/`.
- Streams 177 `derive.sky.tides`, 178 `derive.sky.stars`, 179
  `derive.sky.moon`, 180 `derive.sky.field`.
- `SkyIndex` (`worldgen/inspect/sky_index.hpp`, `src/inspect/sky_index.cpp`),
  the `[sky]` report block (`src/inspect/sky_report.cpp`), the chart
  `render_sky` (`src/inspect/sky_draw.cpp`) and `worldgen-cli render --sky <tide>`
  (default file `<stem>.sky-<t>.png`; a world without tides exits 3 with
  `sky: the world has no tides`; a tide outside 1 to 15 exits 2).
- `derive/sky.toml` copied into every test data root that has
  `derive/creatures.toml`; the asterisms into the full roots `geo`,
  `geo-small` and `ferry`. The `plans/*` overlay roots are untouched.
- Lint: `worldgen/include/worldgen/stages/sky` added to `DERIVE_DIRS` in
  `tools/lint/determinism_lint.py` (the auditor's file; please confirm).

## Checks run

- `linux-gcc-release` and `linux-clang-release` build clean with warnings as
  errors; determinism lint 0 findings.
- Seeds 0 to 9 at 1024: generate and `report` pass on both presets, every
  `hash --detail` identical between them.
- Seed 42 at 1024 against 0.57.0: only `file`, `schema`, `table meta` and the
  five new `table sky_*` lines differ (11 diff lines).
- `--races elf,orc` seed 0 at 512 (not a full pantheon: days only, `-` lines),
  `--until creatures`, `render --sky 8`. An empty world is 86 pages.

## Readings and deviations

1. The spec's prose says 36 tuning fields and 45 meta keys; its field table
   lists 34. Built: 34 fields (`SKY_FIELD_COUNT`), 34 + 9 = 43 meta keys. The
   spec should say 34 and 43.
2. "If chronology did not run the tables stay empty" cannot happen in the
   pipeline; built as a fatal precondition, like `creatures`.
3. SK2 also checks the H1/H2 domain placement (fixed tides), since SK3 has no
   message for it. SK5 checks the tides, then the meta keys in the order
   `pantheon_full`, `order_level`, `order_skeletons`, `order_pick`,
   `creator_gap_min`, `creator_gap_max`.
4. Creator gaps at ladder levels 2 and 3: the cyclic gaps between the present
   creators' tides, sorted.
5. `sky_constellation.stars` counts the figure and the loose stars of the god.
6. `report` loads `SkyIndex` for every world (so SK0 runs there too) and prints
   `[sky]` only when the stage ran; `tides` lists god ids, `tide_camps` camp
   codes; without a full pantheon `tides`, `tide_camps` and `creator_gaps` print
   `-`.
7. `asterism_shape` joins one asterism's problems with "; " after
   `asterism <id>: `; the fit uniqueness is a separate kind check
   `asterism_fit_unique` ("asterisms <a> and <b> fit the same gods").
8. A present race with no awakening year sorts as year 0 among the ordered
   creators.
9. Chart: the horizon ring is the pixels with 499^2 < d^2 <= 500^2; ticks
   12 px inward.
10. Lines are written sorted by (a, b); gods are ordered by an index vector,
    never by pointer.

## Pins left failing (for the test writer and integration)

Updated here only where forced: stage count 17 to 18
(`stages_pipeline_test.cpp` twice, `stages_regions_golden_test.cpp`), stream
count 176 to 180 (`stages_regions_names_test.cpp`,
`stages_climate_offset_test.cpp`), DDL count 62 to 67
(`stages_resources_golden_test.cpp`, `stages_biomes_golden_test.cpp`).

Left failing, not mine by the brief:
- World hash pins: `p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt`, the
  constants in `db_determinism_test.cpp` and `stages_pipeline_test.cpp`.
- `# worldgen report v16` pins: `p1_07_mountain_height_test.cpp` (300, 381),
  `p6_06_engineer_test.cpp` (116), `inspect_report_test.cpp`,
  `inspect_geography_test.cpp` (1041, 1059, 1076),
  `inspect_geography_slope_test.cpp` (1219), `reference/p0_04_reference.hpp`
  (745), `derive_prizes_p604a_test.cpp` (231), `derive_spellbooks_p606_test.cpp`
  (184), and the `REPORT_HEADER` constants of the p6_03, p6_04, p6_04a, p6_05,
  p6_06a, p6_07a, p6_07b, p6_08a and p6_08c adapters and checks.
- The `0.57.0` version pins in about 30 test files (adapters, the golden
  constants of `derive_plans_p608c_test.cpp`), the empty-world page count (now
  86), whole-report table lists, and the `p3-01-data.txt` content hash (new
  kind and tuning file).

## Public API

`worldgen/derive/sky.hpp` (namespace `worldgen::derive`):

```
std::int64_t sky_sin_q30(std::int64_t n, std::int64_t m);   // sin(2 pi n/m), Q30; m < 1 fatal
std::int64_t sky_cos_q30(std::int64_t n, std::int64_t m);
std::int64_t sky_sin_q14(std::int64_t n, std::int64_t m);
std::int64_t sky_cos_q14(std::int64_t n, std::int64_t m);
constexpr std::int64_t sky_div(a, b), sky_mod(a, b), sky_rdiv(a, b);   // floor; round half up
std::string_view sky_camp_word(std::int64_t camp) noexcept;
struct SkyTuning;  SKY_FIELD_COUNT = 34;  sky_fields(), sky_field, set_sky_field
std::string sky_meta_key(std::size_t k);
std::optional<std::string> sky_ranges_problem(const SkyTuning& t);
SkyTuning sky_tuning_from(const data::ContentSet& content);
template <class MetaFn> SkyMeta sky_tuning_from_meta(const MetaFn& meta);
std::int64_t sky_moon_new_day(const SkyTuning& t, std::uint64_t seed);
std::vector<db::SkyDayRow> sky_day_rows(const SkyTuning& t, std::uint64_t seed);
std::int64_t sky_lst(std::int64_t day, std::int64_t minute) noexcept;
struct SkyTideOrder { int level; skeletons, pick, gap_min, gap_max; god_of_tide[15]; kind[15]; bool full() const; };
bool sky_pantheon_full(std::span<const db::GodRow> gods) noexcept;
std::vector<std::int64_t> sky_ordered_creators(std::span<const db::GodRow>, std::span<const db::RaceRow>);
SkyTideOrder sky_tide_order(std::span<const db::GodRow>, std::span<const db::RaceRow>, std::uint64_t seed, const SkyTuning&);
std::vector<SkyAsterism> sky_asterisms_from(const data::ContentSet& content);
std::optional<std::string> sky_asterism_shape_problem(const SkyAsterism& a);
std::optional<std::size_t> sky_asterism_for(std::span<const SkyAsterism>, const db::GodRow& god, std::span<const db::RaceRow>);
SkyFigure sky_figure(std::uint64_t seed, const SkyTuning&, std::int64_t god, std::int64_t camp,
                     std::int64_t tide, std::span<const SkyGridPoint> points, std::int64_t heart_seq);
std::int64_t sky_centre_ra(std::int64_t tide) noexcept;
std::vector<db::SkyStarRow> sky_field_stars(std::uint64_t seed, const SkyTuning&,
                                            std::span<const db::SkyStarRow> constellation_stars, std::int64_t& dropped);
bool sky_closer_than(std::int64_t ra1, std::int64_t dec1, std::int64_t ra2, std::int64_t dec2, std::int64_t theta);
SkyStars sky_constellations(std::uint64_t seed, const SkyTuning&, std::span<const db::GodRow>,
                            std::span<const db::RaceRow>, const SkyTideOrder&, std::span<const SkyAsterism>);
std::optional<std::string> sky_tables_problem(const SkyTables& tables, const SkyCheckWorld& world);   // SK0 to SK10
```

`worldgen/stages/sky.hpp`: `SKY_STAGE = "sky"`, `void run_sky(StageContext&)`.

`worldgen/inspect/sky_index.hpp` (namespace `worldgen::inspect`): `SkyDay`,
`SkyTide`, `SkyConstellation`, `SkyStar`, `SkyLine`;
`static db::Result<SkyIndex> SkyIndex::load(const db::WorldReader&)`,
`has_sky`, `has_tides`, `static int day_of_year(std::int64_t)`,
`const SkyDay& day(int)`, `int tide_of_day(int)`, `std::int64_t god_of_tide(int)`,
`int tide_of_god(std::int64_t)`, `const SkyConstellation* constellation(std::int64_t)`,
`constellations()`, `stars()`, `stars_of(god)` (god 0: field stars),
`lines_of(god)`, `latitude_su`, `tilt_su`, `moon_period`, `moon_new_day`,
`order_level`, and beyond spec 12 `days()`, `tides()`, `lines()`, `meta()`;
`std::string_view sky_season_word(int)`,
`std::string sky_tide_text(const SkyIndex&, int tide, std::string_view god_name)`,
`db::Result<std::string> sky_section(const db::WorldReader&)`,
`std::string sky_section_text(const SkyIndex&)`, `SKY_CHART_SIZE` 1024,
`SkyPicture{width, height, rgba}`, `SkyPicture render_sky(const SkyIndex&, int tide)`.

## For the determinism auditor

- `sky_sin_q30` (Taylor series in Q30, six terms) and the Q30 dot product of
  `sky_closer_than`: check the intermediate widths.
- The tide-order enumerator (`sky.cpp`, `Enumerator`): survivors are sorted
  with `std::stable_sort` before the keyed pick; the fill is a keyed
  Fisher-Yates.
- `sky_field_stars` binary search on declination; star ids assigned after
  ordering.
