#pragma once

// The one place of the P6-04 tests' names and values (docs/specs/p6-04-sites-dungeon-records.md r2) and the switch that
// turns the cases needing the 0.46.0 stage on.
//
// The P6-04 tests are written from the spec before the implementation (on 0.45.0). Every name the spec adds goes
// through this header or through p6_04_api_impl.hpp, which is the only file that calls new library API:
//   - here: the spec's constants (generator 0.46.0, schema 23, world report v5, streams 163 and 164, LEVELS_MAX), the
//     generated worlds (tags `p604-*`, through P6-03's helpers) and the integration seams below;
//   - p6_04_checks.hpp: the port of the reference (p604_f), which needs no new API and runs now.
//
// INTEGRATION: what the implementation must provide (also in docs/reviews/p6-04-tests-notes.md):
//   1. game/data/derive/sites.toml (10), its copies in the fixture roots geo, geo-small and worldgen/tests/data/routes
//      (10); worldgen/tests/data/sites/derive/sites.toml already holds 23.4's values (the reference wrote it);
//   2. the functions of p6_04_api_impl.hpp compile against the real API (each library name there is a guess, marked
//      GUESS); adapt that file only;
//   3. the older adapters and literals at 0.46.0 (the notes' "Older goldens and tests").
// Then define UNMAPPED_P604_API (the commented line below, and the same switch in cli_sites_test.cpp). Until then
// INTEGRATED is false and every case that needs 0.46.0 starts with P604_REQUIRE_INTEGRATED(), which returns with a
// MESSAGE; the cases that check the port against the golden file run either way (on 0.45.0 worlds, whose history is
// the stage's exact input).

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <doctest/doctest.h>

#include "p6_03_api.hpp"
#include "p6_04_checks.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P604_API 1
// r3 (spec section 31): SiteIndex::tombs_at and burial_settlement (13), which the r2 library lacks. Define this switch
// (the commented line below) once the r3 implementation is merged; until then every case that needs them starts with P604_REQUIRE_R3(), and every case that compares the library's rows with
// r3's (the golden, the grids, the reader) fails for that reason only (docs/reviews/p6-04-tests-notes.md, "r3").
#define UNMAPPED_P604_R3 1

namespace p604api {

namespace wd = worldgen::data;
using p604_f::I64;

inline constexpr const char* GENERATOR_SPEC = "0.46.0";
inline constexpr I64 SCHEMA_SPEC = 23;                                    // 12.1
inline constexpr I64 STREAMS_SPEC = 164;                                  // 11
inline constexpr const char* STREAM_PLACE = "derive.sites.place";         // 11, stream 163
inline constexpr const char* STREAM_LAYOUT = "derive.sites.layout";       // 11, stream 164
inline constexpr const char* REPORT_HEADER_SPEC = "# worldgen report v5";  // 15
inline constexpr const char* REPORT_HEADER_NOW = "# worldgen report v23";   // P6-06a 2.8 (v8 at 0.49.0)   // P6-06 11 (v7 at 0.48.0)   // P6-04a 15 (v6 at 0.47.0)   // P6-05 13: the current header
inline constexpr I64 LEVELS_MAX = 4;                                      // 8.4

#if defined(UNMAPPED_P604_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
// P6-04a (0.48.0) adds dens (kind 16), link 4 and the prize goals: the dungeon rows and the den rows are no longer
// P6-04's; the rows of invariant 2 are (p604_rows in p6_04_checks.hpp).
inline bool engine_has_prizes() { return (worldgen::GENERATOR_VERSION == std::string_view("0.48.0") || worldgen::GENERATOR_VERSION == std::string_view("0.49.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.50.0") || worldgen::GENERATOR_VERSION == std::string_view("0.51.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.55.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.56.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.57.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.58.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.59.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.60.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.61.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.63.0") || worldgen::GENERATOR_VERSION == std::string_view("0.63.0"))))))))))); }
inline bool engine_is_046() {   // P6-05 (0.47.0) changes no derived site row
    return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC) || worldgen::GENERATOR_VERSION == std::string_view("0.47.0") ||
           (worldgen::GENERATOR_VERSION == std::string_view("0.48.0") || worldgen::GENERATOR_VERSION == std::string_view("0.49.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.50.0") || worldgen::GENERATOR_VERSION == std::string_view("0.51.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.55.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.56.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.57.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.58.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.59.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.60.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.61.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.63.0") || worldgen::GENERATOR_VERSION == std::string_view("0.63.0")))))))))));   // P6-04a: rows up to L unchanged (invariant 2)
}

// --- Worlds: the shipped data, P6-02's roads-small (the sites-small fixture's history, 23.4) and roads-sea ----------
inline const wd::ContentSet& shipped() { return p603api::shipped(); }
inline const wd::ContentSet& roads_small() { return p603api::small_content(); }
inline const wd::ContentSet& sea_content() { return p603api::sea_content(); }
// A content set with derive.sites fields replaced (every edited field must exist in the data: integration only).
inline wd::ContentSet with_sites(const wd::ContentSet& base, const std::map<std::string, std::int64_t>& edits) {
    wd::ContentSet c = base;
    std::size_t used = 0;
    for (wd::KindContent& k : c.kinds) {
        if (k.kind != "derive") continue;
        for (wd::Definition& def : k.definitions) {
            if (def.id != "sites") continue;
            wd::Record r;
            for (std::size_t i = 0; i < def.record.size(); ++i) {
                const auto it = edits.find(def.record.name_at(i));
                used += it != edits.end() ? 1U : 0U;
                r.add(def.record.name_at(i), it != edits.end() ? wd::Value::integer(it->second) : def.record.value_at(i));
            }
            def.record = std::move(r);
        }
    }
    REQUIRE_MESSAGE(used == edits.size(), "derive.sites: an edited field is not in the data");
    return c;
}
// sites-small (23.4): roads-small with barrow_min_dead 50, field_max_cells 8, fallback_factor 1. Before integration the
// data has no derive.sites, so it is roads-small itself (the same history; the port applies the fixture tuning).
inline const wd::ContentSet& sites_small() {
    static const wd::ContentSet c = INTEGRATED ? with_sites(roads_small(), {{"barrow_min_dead", 50}, {"field_max_cells", 8}, {"fallback_factor", 1}})
                                               : roads_small();
    return c;
}
inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                             std::uint32_t threads = 1) {
    return p602api::generated(seed, size, content, "p604-" + tag, threads);
}
// generate --until <until> (spec 3: `routes` skips the sites stage).
inline std::string generated_until(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                                   const std::string& until) {
    return p511api::generated(seed, size, content, "p604-" + tag, 1, until);
}

// --- Integration: the functions p6_04_api_impl.hpp defines --------------------------------------------------------
//
// sites_tuning: derive.sites of a content set (before integration: the spec's shipped values of 10).
// engine_default_tuning: SitesTuning{} as the port's tuning.
// data_messages: the loader's and the data check's messages for a data root (10, 23.2 item 1).
// engine_layout_seed: layout_seed(seed, id) of 12.5.
// engine_derive: the stage's computation (5 to 8) on the port's in-memory inputs (a hand-made grid): derived rows,
//   levels, fallbacks, site_layout, dungeons, links and every figure's resting place, or the fatal message (the
//   `fatal` field). Assembled at integration from the library's pure functions of 12.5 (place_site, battle_anchor,
//   resting_place, dungeon_of) or a whole-stage function on in-memory inputs, whichever the library has.
// engine_place: place_site (6.2) on the grid's initial masks; nullopt and `fatal` set when it is fatal.
// index_*: SiteIndex (13) on a world file; index_problem is load's first error ("" when it loads).
// engine_draw: draw_site_markers (16.2) through SiteIndex::load of a world file, onto a zero buffer at the map size;
//   false on FatalError. engine_draw_rows: the same on the port's canvas rows through SiteIndex::from_rows.
// word_*: site_kind_word, dungeon_origin_word, inhabitant_word, goal_word (13).
struct IndexRow {   // SiteRow (13)
    I64 id = 0;
    std::string name;
    int kind = 0;
    I64 region = 0, x = 0, y = 0, settlement = 0, founder_civ = 0, monster = 0, origin_year = 0, origin_event = 0;
    std::optional<I64> ended_year;
    I64 ending_event = 0;
    int ending = 0;
    I64 layout_seed = 0;
};
inline p604_f::Tuning sites_tuning(const wd::ContentSet& content);
inline p604_f::Tuning engine_default_tuning();
inline std::vector<std::string> data_messages(const std::string& root);
inline I64 engine_layout_seed(std::uint64_t seed, I64 id);
inline p604_f::Derived engine_derive(const p604_f::World& w, const p604_f::Tuning& t);
inline std::optional<p604_f::Placed> engine_place(const p604_f::World& w, const p604_f::Tuning& t, const p604_f::Search& s, std::string& fatal);
inline std::string index_problem(const std::string& path);
inline std::vector<IndexRow> index_rows(const std::string& path);
inline bool index_has_layouts(const std::string& path);
inline std::vector<I64> index_derived(const std::string& path, I64 year);
inline std::vector<I64> index_at_cell(const std::string& path, std::int32_t cell);
inline std::optional<p604_f::GRow> index_dungeon(const std::string& path, I64 site);
inline std::vector<p604_f::ERow> index_of_event(const std::string& path, I64 event);
inline std::vector<p604_f::ERow> index_of_site(const std::string& path, I64 site);
inline I64 index_battlefield_of(const std::string& path, I64 battle);
inline I64 index_resting_place(const std::string& path, I64 figure);
inline bool engine_draw(std::vector<std::uint8_t>& rgb, const std::string& path, std::uint32_t scale, I64 year, bool battlefields, bool tombs);
inline bool engine_draw_rows(std::vector<std::uint8_t>& rgb, std::uint32_t width, std::uint32_t height, std::uint32_t scale,
                             const std::vector<p604_f::CanvasRow>& rows, I64 year, bool battlefields, bool tombs);
inline std::string word_site_kind(int kind);
inline std::string word_origin(int origin);
inline std::string word_inhabitant(int type);
inline std::string word_goal(int type);
// r3, 13: SiteIndex::tombs_at(cell, year) (the kind-13 sites on the cell that exist at the year, ascending id) and
// burial_settlement(site) (a ruler's tomb's settlement, 0 for any other site).
#if defined(UNMAPPED_P604_R3)
inline constexpr bool R3 = true;
#else
inline constexpr bool R3 = false;
#endif
inline std::vector<I64> index_tombs_at(const std::string& path, std::int32_t cell, I64 year);
inline I64 index_burial_settlement(const std::string& path, I64 site);

}  // namespace p604api


#if defined(UNMAPPED_P604_API)
#include "p6_04_api_impl.hpp"
#else
namespace p604api {
// Stubs until integration (never called: every caller starts with P604_REQUIRE_INTEGRATED()).
inline p604_f::Tuning sites_tuning(const wd::ContentSet&) { return p604_f::shipped_tuning(); }
inline p604_f::Tuning engine_default_tuning() { return {}; }
inline std::vector<std::string> data_messages(const std::string&) { return {}; }
inline I64 engine_layout_seed(std::uint64_t, I64) { return 0; }
inline p604_f::Derived engine_derive(const p604_f::World&, const p604_f::Tuning&) { return {}; }
inline std::optional<p604_f::Placed> engine_place(const p604_f::World&, const p604_f::Tuning&, const p604_f::Search&, std::string&) { return std::nullopt; }
inline std::string index_problem(const std::string&) { return "not integrated"; }
inline std::vector<IndexRow> index_rows(const std::string&) { return {}; }
inline bool index_has_layouts(const std::string&) { return false; }
inline std::vector<I64> index_derived(const std::string&, I64) { return {}; }
inline std::vector<I64> index_at_cell(const std::string&, std::int32_t) { return {}; }
inline std::optional<p604_f::GRow> index_dungeon(const std::string&, I64) { return std::nullopt; }
inline std::vector<p604_f::ERow> index_of_event(const std::string&, I64) { return {}; }
inline std::vector<p604_f::ERow> index_of_site(const std::string&, I64) { return {}; }
inline I64 index_battlefield_of(const std::string&, I64) { return -1; }
inline I64 index_resting_place(const std::string&, I64) { return -1; }
inline bool engine_draw(std::vector<std::uint8_t>&, const std::string&, std::uint32_t, I64, bool, bool) { return false; }
inline bool engine_draw_rows(std::vector<std::uint8_t>&, std::uint32_t, std::uint32_t, std::uint32_t, const std::vector<p604_f::CanvasRow>&, I64,
                             bool, bool) {
    return false;
}
inline std::string word_site_kind(int) { return ""; }
inline std::string word_origin(int) { return ""; }
inline std::string word_inhabitant(int) { return ""; }
inline std::string word_goal(int) { return ""; }
}  // namespace p604api
#endif

#if defined(UNMAPPED_P604_R3)   // after p6_04_api_impl.hpp, whose idx() it uses
#include "p6_04_api_r3_impl.hpp"
#else
namespace p604api {
inline std::vector<I64> index_tombs_at(const std::string&, std::int32_t, I64) { return {}; }
inline I64 index_burial_settlement(const std::string&, I64) { return -1; }
}  // namespace p604api
#endif

// Every case that needs the r3 seams of SiteIndex starts with this (after P604_REQUIRE_INTEGRATED()).
#define P604_REQUIRE_R3()                                                                                 \
    do {                                                                                                  \
        if (!p604api::R3) {                                                                               \
            MESSAGE("P6-04 r3 seams not integrated (define UNMAPPED_P604_R3): case not run");             \
            return;                                                                                       \
        }                                                                                                 \
    } while (false)

// Every test case that needs the 0.46.0 stage starts with this: before integration it returns (a MESSAGE, no check).
#define P604_REQUIRE_INTEGRATED()                                                                         \
    do {                                                                                                  \
        if (!p604api::INTEGRATED || !p604api::engine_is_046()) {                                          \
            MESSAGE("P6-04 not integrated (define UNMAPPED_P604_API, generator 0.46.0): case not run");   \
            return;                                                                                       \
        }                                                                                                 \
    } while (false)
