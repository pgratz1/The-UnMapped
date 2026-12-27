#pragma once

// The one place of the P6-05 tests' names and values (docs/specs/p6-05-land-marks.md r1) and the switch that turns the
// cases needing the 0.47.0 stage on.
//
// The P6-05 tests are written from the spec before the implementation (on 0.46.0). Every name the spec adds goes through
// this header or through p6_05_api_impl.hpp, which is the only file that names the engineer's headers and functions:
//   - here: the spec's constants (generator 0.47.0, schema 24, world report v6), the generated worlds (tags `p605-*`,
//     through P6-04's helpers) and the integration seams below;
//   - p6_05_checks.hpp: the port of the reference (p605_f), which needs no new API and runs now.
//
// INTEGRATION (also in docs/reviews/p6-05-tests-notes.md):
//   1. game/data/derive/marks.toml (8) and its copies in the fixture roots; worldgen/tests/data/marks/derive/marks.toml
//      already holds the marks-small values (the reference wrote it);
//   2. bind every function of p6_05_api_impl.hpp to the real API (each library name there is a guess from the spec,
//      marked GUESS); adapt that file only;
//   3. define UNMAPPED_P605_API (the commented line below, and the same switch in cli_marks_test.cpp).
// Until then INTEGRATED is false and every case that needs 0.47.0 starts with P605_REQUIRE_INTEGRATED(), which returns
// with a MESSAGE; the cases that check the port against the golden file and the hand values run either way (on 0.46.0
// worlds, whose rows are the stage's exact input).

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "p6_04_api.hpp"
#include "p6_05_checks.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P605_API 1

namespace p605api {

namespace wd = worldgen::data;
using p605_f::I64;

inline constexpr const char* GENERATOR_SPEC = "0.47.0";
inline constexpr I64 SCHEMA_SPEC = 24;                                    // 9.1
inline constexpr I64 STREAMS_SPEC = 164;                                  // 3: no stream
inline constexpr const char* REPORT_HEADER_SPEC = "# worldgen report v6";  // 13

#if defined(UNMAPPED_P605_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
inline constexpr const char* REPORT_HEADER_NOW = "# worldgen report v23";   // P6-06a 2.8 (v8 at 0.49.0)   // P6-06 11 (v7 at 0.48.0)   // P6-04a 15: the current header
inline bool engine_is_047() {   // P6-04a (0.48.0) moves no land mark (L-P4)
    return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC) || (worldgen::GENERATOR_VERSION == std::string_view("0.48.0") || worldgen::GENERATOR_VERSION == std::string_view("0.49.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.50.0") || worldgen::GENERATOR_VERSION == std::string_view("0.51.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.55.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.56.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.57.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.58.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.59.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.60.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.61.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.63.0") || worldgen::GENERATOR_VERSION == std::string_view("0.63.0")))))))))));
}
inline bool live() { return INTEGRATED && engine_is_047(); }

// --- Worlds: the shipped data, the sites-small world (P6-04 23.4) and marks-small (20.4) --------------------------------
inline const wd::ContentSet& shipped() { return p604api::shipped(); }
// A content set with derive.marks fields replaced (every edited field must exist in the data: integration only).
inline wd::ContentSet with_marks(const wd::ContentSet& base, const std::map<std::string, std::int64_t>& edits) {
    wd::ContentSet c = base;
    std::size_t used = 0;
    for (wd::KindContent& k : c.kinds) {
        if (k.kind != "derive") continue;
        for (wd::Definition& def : k.definitions) {
            if (def.id != "marks") continue;
            wd::Record r;
            for (std::size_t i = 0; i < def.record.size(); ++i) {
                const auto it = edits.find(def.record.name_at(i));
                used += it != edits.end() ? 1U : 0U;
                r.add(def.record.name_at(i), it != edits.end() ? wd::Value::integer(it->second) : def.record.value_at(i));
            }
            def.record = std::move(r);
        }
    }
    REQUIRE_MESSAGE(used == edits.size(), "derive.marks: an edited field is not in the data");
    return c;
}
// marks-small (20.4): the sites-small world with the fixture values of derive.marks. Before integration the data has
// no derive.marks, so it is sites-small itself (the same rows; the port applies the fixture tuning).
inline const wd::ContentSet& marks_small() {
    static const wd::ContentSet c = []() -> wd::ContentSet {
        if (!INTEGRATED) return p604api::sites_small();
        const p605_f::Tuning small = p605_f::small_tuning(), ship = p605_f::shipped_tuning();
        std::map<std::string, std::int64_t> edits;
        for (const auto& [k, v] : small) {
            if (ship.at(k) != v) edits[k] = v;
        }
        return with_marks(p604api::sites_small(), edits);
    }();
    return c;
}
inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                             std::uint32_t threads = 1) {
    return p604api::generated(seed, size, content, "p605-" + tag, threads);
}
// generate --until <until> (spec 3: `sites` skips the marks stage).
inline std::string generated_until(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                                   const std::string& until) {
    return p511api::generated(seed, size, content, "p605-" + tag, 1, until);
}

// --- Integration: the functions p6_05_api_impl.hpp defines ---------------------------------------------------------------
//
// marks_tuning: derive.marks of a content set (before integration: the spec's shipped values of 8).
// engine_default_tuning: MarksTuning{} as the port's tuning.
// data_messages: the loader's and the data check's messages for a data root (8, 20.2 item 1).
// engine_isqrt, engine_mark_radius: isqrt_u64 and mark_radius of 9.4.
// engine_meta_tuning: marks_tuning_from_meta on a world file (nullopt when it refuses).
// engine_constant: the library's constants by name (MARK_RADIUS_MAX, SITE_GROUP_RADIUS, SITE_GROUP_MIN, BURIAL_CLEAR,
//   OLD_RUIN_YEARS), -1 for an unknown name.
// index_*: LandMarkIndex (10) on a world file, loaded once per file state; index_problem is load's first error.
// rows_*: LandMarkIndex::from_rows on hand-made rows (the test seam of 10).
// engine_covers: mark_covers (10).
// engine_draw_rows: draw_land_marks (14.1) on hand-made rows over a buffer filled with `base`; false on FatalError.
// engine_draw_world: draw_land_marks through LandMarkIndex::load of a world file onto a buffer filled with `base`.
// engine_site_groups, engine_draw_sites: site_groups and draw_site_markers (15.1) through SiteIndex::from_rows of the
//   port's rows (rows without a burial settlement: SiteIndex holds no settlement cells, R-16).
// engine_burial_offset: burial_glyph_offset (15.2).
// word_kind, word_source: land_mark_word and land_mark_source_word (10).
struct IndexRow {   // LandMarkRow (10)
    I64 id = 0;
    int kind = 0;
    I64 region = 0, x = 0, y = 0, radius = 0, year = 0, event = 0, strength = 0;
    int source = 0;
};
inline p605_f::Tuning marks_tuning(const wd::ContentSet& content);
inline p605_f::Tuning engine_default_tuning();
inline std::vector<std::string> data_messages(const std::string& root);
inline I64 engine_isqrt(I64 n);
inline I64 engine_mark_radius(I64 base, I64 unit, I64 mx, I64 s);
inline std::optional<p605_f::Tuning> engine_meta_tuning(const std::string& path);
inline I64 engine_constant(const std::string& name);
inline std::string index_problem(const std::string& path);
inline bool index_has_marks(const std::string& path);
inline std::vector<IndexRow> index_rows(const std::string& path);
inline std::vector<I64> index_in_year(const std::string& path, I64 year);
inline std::vector<I64> index_at_cell(const std::string& path, std::int32_t cell, I64 year);
inline std::vector<I64> index_of_event(const std::string& path, I64 event);
inline std::vector<I64> index_of_region(const std::string& path, I64 region);
inline std::vector<I64> rows_at_cell(const std::vector<p605_f::Row>& rows, const std::vector<I64>& region, I64 n, std::int32_t cell, I64 year);
inline std::vector<I64> rows_in_year(const std::vector<p605_f::Row>& rows, const std::vector<I64>& region, I64 n, I64 year);
inline bool engine_covers(const p605_f::Row& m, I64 x, I64 y, const std::vector<I64>& region, I64 n);
inline bool engine_draw_rows(std::vector<std::uint8_t>& rgb, I64 width, I64 height, I64 scale, const std::vector<p605_f::Row>& rows,
                             const std::vector<I64>& region, I64 year, bool on);
inline bool engine_draw_world(std::vector<std::uint8_t>& rgb, const std::string& path, I64 scale, I64 year, bool on);
inline std::vector<p605_f::Group> engine_site_groups(const std::vector<p605_f::GRow>& rows, I64 n, I64 year, bool battlefields, bool tombs);
inline bool engine_draw_sites(std::vector<std::uint8_t>& rgb, I64 width, I64 height, I64 scale, const std::vector<p605_f::GRow>& rows, I64 year,
                              bool battlefields, bool tombs, bool grouped);
inline std::pair<I64, I64> engine_burial_offset(std::pair<I64, I64> tomb, std::pair<I64, I64> settlement);
inline std::string word_kind(int kind);
inline std::string word_source(int source);

}  // namespace p605api

#if defined(UNMAPPED_P605_API)
#include "p6_05_api_impl.hpp"
#else
namespace p605api {
// Stubs until integration (never called: every caller starts with P605_REQUIRE_INTEGRATED()).
inline p605_f::Tuning marks_tuning(const wd::ContentSet&) { return p605_f::shipped_tuning(); }
inline p605_f::Tuning engine_default_tuning() { return {}; }
inline std::vector<std::string> data_messages(const std::string&) { return {}; }
inline I64 engine_isqrt(I64) { return -1; }
inline I64 engine_mark_radius(I64, I64, I64, I64) { return -1; }
inline std::optional<p605_f::Tuning> engine_meta_tuning(const std::string&) { return std::nullopt; }
inline I64 engine_constant(const std::string&) { return -1; }
inline std::string index_problem(const std::string&) { return "not integrated"; }
inline bool index_has_marks(const std::string&) { return false; }
inline std::vector<IndexRow> index_rows(const std::string&) { return {}; }
inline std::vector<I64> index_in_year(const std::string&, I64) { return {}; }
inline std::vector<I64> index_at_cell(const std::string&, std::int32_t, I64) { return {}; }
inline std::vector<I64> index_of_event(const std::string&, I64) { return {}; }
inline std::vector<I64> index_of_region(const std::string&, I64) { return {}; }
inline std::vector<I64> rows_at_cell(const std::vector<p605_f::Row>&, const std::vector<I64>&, I64, std::int32_t, I64) { return {}; }
inline std::vector<I64> rows_in_year(const std::vector<p605_f::Row>&, const std::vector<I64>&, I64, I64) { return {}; }
inline bool engine_covers(const p605_f::Row&, I64, I64, const std::vector<I64>&, I64) { return false; }
inline bool engine_draw_rows(std::vector<std::uint8_t>&, I64, I64, I64, const std::vector<p605_f::Row>&, const std::vector<I64>&, I64, bool) { return false; }
inline bool engine_draw_world(std::vector<std::uint8_t>&, const std::string&, I64, I64, bool) { return false; }
inline std::vector<p605_f::Group> engine_site_groups(const std::vector<p605_f::GRow>&, I64, I64, bool, bool) { return {}; }
inline bool engine_draw_sites(std::vector<std::uint8_t>&, I64, I64, I64, const std::vector<p605_f::GRow>&, I64, bool, bool, bool) { return false; }
inline std::pair<I64, I64> engine_burial_offset(std::pair<I64, I64>, std::pair<I64, I64>) { return {-1, -1}; }
inline std::string word_kind(int) { return ""; }
inline std::string word_source(int) { return ""; }
}  // namespace p605api
#endif

// Every test case that needs the 0.47.0 stage starts with this: before integration it returns (a MESSAGE, no check).
#define P605_REQUIRE_INTEGRATED()                                                                         \
    do {                                                                                                  \
        if (!p605api::live()) {                                                                           \
            MESSAGE("P6-05 not integrated (define UNMAPPED_P605_API, generator 0.47.0): case not run");   \
            return;                                                                                       \
        }                                                                                                 \
    } while (false)
