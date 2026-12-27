#pragma once

// The one place of the P6-08d tests' worlds and integration seams (docs/specs/p6-08d-sky-table.md r1) and the switch that
// turns the cases needing the 0.58.0 stage on.
//
// The P6-08d tests are written from the spec before the implementation (on 0.57.0). Every name the spec adds goes through
// p6_08d_api_impl.hpp, the only file that names the engineer's headers and functions; p6_08d_checks.hpp (p608d_f), the port
// of the reference, needs no new API and runs now.
//
// INTEGRATION (also in docs/reviews/p6-08d-tests-notes.md):
//   1. game/data/derive/sky.toml (8) and game/data/asterisms/ (9.1); the fixtures under worldgen/tests/data/sky/ are the
//      test writer's (sky-small, sky-field, sky-tight as the spec writes it, sky-overlap: tests notes S-14);
//   2. bind every function of p6_08d_api_impl.hpp to the real API (each library name there that the spec does not spell
//      is marked GUESS); adapt that file only;
//   3. define UNMAPPED_P608D_API (the commented line below, and the same switch in cli_sky_p608d_test.cpp).
// Until then INTEGRATED is false and every case that needs 0.58.0 starts with P608D_REQUIRE_INTEGRATED(), which returns
// with a MESSAGE; the cases that check the port against the golden file and the fixture files run now.

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "p6_07b_api.hpp"
#include "p6_08d_checks.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P608D_API 1

namespace p608dapi {

namespace wd = worldgen::data;
using p608d_f::I64;
using p608d_f::Tuning;

inline constexpr const char* GENERATOR_SPEC = "0.63.0";   // P6-09b (P6-09a: 0.61.0)   // P6-09a (P6-09d: 0.60.0)   // P6-09d (P6-09: 0.59.0)   // P6-09 (P6-08d: 0.58.0)

#if defined(UNMAPPED_P608D_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
inline bool engine_is_058() { return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC); }
inline bool live() { return INTEGRATED && engine_is_058(); }

// --- Worlds -------------------------------------------------------------------------------------------------------------
inline const wd::ContentSet& shipped() { return p607bapi::shipped(); }
// 22.4 sky-small, sky-field, sky-overlap: the shipped content with derive.sky from the fixture file. Before integration the
// data has no derive.sky, so each is the shipped content itself.
inline const wd::ContentSet& sky_content(const std::string& name) {
    static std::map<std::string, wd::ContentSet> cache;
    const auto it = cache.find(name);
    if (it != cache.end()) return it->second;
    wd::ContentSet c = INTEGRATED ? p607bapi::set_fields(shipped(), "sky", p608d_f::read_fields(p608d_f::fixture_path(name))) : shipped();
    return cache.emplace(name, std::move(c)).first->second;
}
inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                             std::uint32_t threads = 1) {
    return p602api::generated(seed, size, content, "p608d-" + tag, threads);
}
inline std::string generated_races(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                                   const std::string& races) {
    return p602api::generated_races(seed, size, content, "p608d-" + tag, races);
}
// generate --until <until> (3: `--until creatures` writes neither sky nor hooks, `--until sky` all but hooks).
inline std::string generated_until(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                                   const std::string& until) {
    return p511api::generated(seed, size, content, "p608d-" + tag, 1, until);
}

// --- Hand pantheons (unit tests of sky_tide_order) ------------------------------------------------------------------------
struct HGod {
    I64 id = 0;
    int camp = 0, domain = 0;
    I64 race = 0;
};
struct HRace {
    I64 id = 0;
    std::string key;
    int present = 0;
    std::optional<I64> awakening;
};
struct Order {
    bool full = false;   // false: not a full pantheon (the engine's empty result)
    int level = 0;
    I64 skeletons = 0, pick = 0;
    int gap_min = 0, gap_max = 0;
    std::array<I64, 16> god{};   // index 1..15
    std::array<int, 16> kind{};  // index 1..15
};
struct Index {   // what the tests read through SkyIndex (12), copied out
    std::string error;           // load's first error ("" when it loads)
    bool has_sky = false, has_tides = false;
    int latitude = 0, tilt = 0, moon_period = 0, moon_new_day = 0, order_level = 0;
    std::vector<std::array<I64, 12>> days;                // day(1..210)
    std::array<I64, 16> god_of_tide{};                    // god_of_tide(1..15)
    std::vector<std::pair<I64, int>> tide_of_god;         // (god, tide_of_god(god)) for every constellation god
    std::vector<std::pair<I64, std::string>> names;       // constellations(): (god, name)
    I64 stars = 0, field_stars = 0;                       // stars().size(), stars_of(0).size()
    std::vector<std::pair<I64, I64>> per_god;             // (stars_of(g).size(), lines_of(g).size()) by constellation
};

// --- Integration: the functions p6_08d_api_impl.hpp defines ---------------------------------------------------------------
//
// engine_sin_q30 .. engine_cos_q14, engine_rdiv, engine_lst: sky_sin_q30, sky_cos_q30, sky_sin_q14, sky_cos_q14, sky_rdiv,
//   sky_lst of worldgen/derive/sky.hpp (12).
// engine_default_tuning: SkyTuning{} (8); sky_tuning: derive.sky of a content set (sky_tuning_from).
// engine_day_rows: sky_day_rows(tuning, seed) (12), as 12 integers per day.
// engine_tide_order: sky_tide_order(gods, races, seed, tuning) (12) on a hand pantheon.
// engine_constants: the SKY_* constants as name -> value (8 "Not tuning").
// data_messages: the loader's and the data checks' messages for a data root (8, 9).
// index: SkyIndex (12) on a world file, loaded once per file state; index_problem is load's first error.
// day_of_year: SkyIndex::day_of_year. season_word: sky_season_word. tide_text: sky_tide_text(index, tide, god_name).
// engine_render_sky: render_sky(index, tide) (16) as RGBA bytes, 1024 x 1024 x 4; nullopt when unavailable.
// world_report: the world report text of a world file (the library's report; 15).
inline I64 engine_sin_q30(I64 n, I64 m);
inline I64 engine_cos_q30(I64 n, I64 m);
inline I64 engine_sin_q14(I64 n, I64 m);
inline I64 engine_cos_q14(I64 n, I64 m);
inline I64 engine_rdiv(I64 a, I64 b);
inline I64 engine_lst(I64 day, I64 minute);
// engine_band_of, engine_band_dec_min, engine_dec_top, engine_dec_top_max, engine_field_count: sky_band_of,
//   sky_band_dec_min, sky_dec_top, SKY_DEC_TOP_MAX_SU and SKY_FIELD_COUNT (round 2 notes 1).
inline I64 engine_band_of(const Tuning& t, I64 tide);
inline I64 engine_band_dec_min(const Tuning& t, I64 tide);
inline I64 engine_dec_top(const Tuning& t);
inline I64 engine_dec_top_max();
inline I64 engine_field_count();
inline Tuning engine_default_tuning();
inline Tuning sky_tuning(const wd::ContentSet& content);
inline std::vector<std::array<I64, 12>> engine_day_rows(const Tuning& t, std::uint64_t seed);
inline Order engine_tide_order(const std::vector<HGod>& gods, const std::vector<HRace>& races, std::uint64_t seed, const Tuning& t);
inline std::vector<std::pair<std::string, I64>> engine_constants();
inline std::vector<std::string> data_messages(const std::string& root);
inline Index index(const std::string& path);
inline std::string index_problem(const std::string& path);
inline int day_of_year(I64 day_count);
inline std::string season_word(int s);
inline std::string tide_text(const std::string& path, int tide, const std::string& god_name);
inline std::optional<std::vector<std::uint8_t>> engine_render_sky(const std::string& path, int tide);
inline std::string world_report(const std::string& path);

}  // namespace p608dapi

#if defined(UNMAPPED_P608D_API)
#include "p6_08d_api_impl.hpp"
#else
namespace p608dapi {
// Stubs until integration (never called by a check: every caller starts with P608D_REQUIRE_INTEGRATED()).
inline I64 engine_sin_q30(I64, I64) { return 0; }
inline I64 engine_cos_q30(I64, I64) { return 0; }
inline I64 engine_sin_q14(I64, I64) { return 0; }
inline I64 engine_cos_q14(I64, I64) { return 0; }
inline I64 engine_rdiv(I64, I64) { return 0; }
inline I64 engine_lst(I64, I64) { return 0; }
inline I64 engine_band_of(const Tuning&, I64) { return 0; }
inline I64 engine_band_dec_min(const Tuning&, I64) { return 0; }
inline I64 engine_dec_top(const Tuning&) { return 0; }
inline I64 engine_dec_top_max() { return 0; }
inline I64 engine_field_count() { return 0; }
inline Tuning engine_default_tuning() { return {}; }
inline Tuning sky_tuning(const wd::ContentSet&) { return p608d_f::shipped_tuning(); }
inline std::vector<std::array<I64, 12>> engine_day_rows(const Tuning&, std::uint64_t) { return {}; }
inline Order engine_tide_order(const std::vector<HGod>&, const std::vector<HRace>&, std::uint64_t, const Tuning&) { return {}; }
inline std::vector<std::pair<std::string, I64>> engine_constants() { return {}; }
inline std::vector<std::string> data_messages(const std::string&) { return {}; }
inline Index index(const std::string&) { return {}; }
inline std::string index_problem(const std::string&) { return "not integrated"; }
inline int day_of_year(I64) { return 0; }
inline std::string season_word(int) { return ""; }
inline std::string tide_text(const std::string&, int, const std::string&) { return ""; }
inline std::optional<std::vector<std::uint8_t>> engine_render_sky(const std::string&, int) { return std::nullopt; }
inline std::string world_report(const std::string&) { return ""; }
}  // namespace p608dapi
#endif

// Every test case that needs the 0.58.0 stage starts with this: before integration it returns (a MESSAGE, no check).
#define P608D_REQUIRE_INTEGRATED()                                                                         \
    do {                                                                                                   \
        if (!p608dapi::live()) {                                                                           \
            MESSAGE("P6-08d not integrated (define UNMAPPED_P608D_API, generator 0.58.0): case not run"); \
            return;                                                                                        \
        }                                                                                                  \
    } while (false)
