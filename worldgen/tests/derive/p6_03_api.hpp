#pragma once

// The one place of the P6-03 tests' names and values (docs/specs/p6-03-road-network.md r1) and the switch that turns
// the cases needing the 0.45.0 stage on.
//
// The P6-03 tests are written from the spec before the implementation (on 0.44.0). Every name the spec adds goes
// through this header or through p6_03_api_impl.hpp, which is the only file that calls new library API:
//   - here: the spec's constants (generator 0.45.0, schema 22, world report v4, stream 162 `derive.routes.wander`,
//     BRIDGE_CLASS 3, the empty world's 56 pages), the generated worlds (tags `p603-*`, through P6-02's helpers), the
//     engine seams below;
//   - p6_03_checks.hpp: the port of the reference (p603_f), which needs no new API and runs now.
//
// INTEGRATION: what the implementation must provide (also in docs/reviews/p6-03-tests-notes.md):
//   1. game/data/derive/routes.toml (11; worldgen/tests/data/routes/derive/routes.toml holds the interim values the
//      reference reads), its copies in the fixture roots geo and geo-small (11), the kind `derive` required;
//   2. the functions of p6_03_api_impl.hpp compile against the real API (each library name there is a guess, marked
//      GUESS); adapt that file only;
//   3. the older adapters and literals at 0.45.0 (see the notes' "Older goldens and tests").
// Then define UNMAPPED_P603_API (the commented line below). Until then INTEGRATED is false and every case that needs
// 0.45.0 starts with P603_REQUIRE_INTEGRATED(), which returns with a MESSAGE; the cases that check the port against
// the golden file run either way.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <doctest/doctest.h>

#include "../history/p6_02_api.hpp"
#include "p6_03_checks.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P603_API 1

namespace p603api {

namespace wd = worldgen::data;
using p603_f::I64;

inline constexpr const char* GENERATOR_SPEC = "0.45.0";   // P6-03 (the spec's constant; the engine may be 0.46.0, P6-04)
inline constexpr I64 SCHEMA_SPEC = 22;                              // 13.1
inline constexpr I64 STREAMS_SPEC = 162;                            // 12
inline constexpr const char* STREAM_NAME = "derive.routes.wander";  // 12, stream 162
inline constexpr const char* REPORT_HEADER_SPEC = "# worldgen report v4";
inline constexpr const char* REPORT_HEADER_NOW = "# worldgen report v23";   // P6-06a 2.8 (v8 at 0.49.0)   // P6-06 11 (v7 at 0.48.0)   // P6-04a 15 (v6 at 0.47.0)   // P6-05 13: the current header (v5 at 0.46.0, v4 at 0.45.0)
inline constexpr I64 EMPTY_WORLD_PAGES = 56;                        // 13.1
inline constexpr I64 BRIDGE_CLASS = 3;                              // 2

#if defined(UNMAPPED_P603_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
inline bool engine_is_045() {   // P6-04 (0.46.0) and P6-05 (0.47.0) change no route
    return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC) || worldgen::GENERATOR_VERSION == std::string_view("0.46.0") ||
           worldgen::GENERATOR_VERSION == std::string_view("0.47.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.48.0") || worldgen::GENERATOR_VERSION == std::string_view("0.49.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.50.0") || worldgen::GENERATOR_VERSION == std::string_view("0.51.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.55.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.56.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.57.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.58.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.59.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.60.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.61.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.63.0") || worldgen::GENERATOR_VERSION == std::string_view("0.63.0")))))))))));
}

// --- Worlds (P6-02's content sets: the shipped data and the roads-small and roads-sea edits of history.roads) -----
// P6-09a (lead ruling L-A42): the derivation suites of the stages before P6-09a run on the control root, like the
// history suites (chrono_test::shipped()); by I-2 their shipped-world goldens hold on it. game/data as it is
// (thirteen monster kinds) is chrono_test::shipped_061(), read by the P6-09a suites.
inline const wd::ContentSet& shipped() { return chrono_test::shipped(); }
inline const wd::ContentSet& small_content() { return p602api::small_content(); }
inline const wd::ContentSet& sea_content() { return p602api::sea_content(); }
// A content set with derive.routes fields replaced (every edited field must exist in the data).
inline wd::ContentSet with_routes(const wd::ContentSet& base, const std::map<std::string, std::int64_t>& edits) {
    wd::ContentSet c = base;
    std::size_t used = 0;
    for (wd::KindContent& k : c.kinds) {
        if (k.kind != "derive") continue;
        for (wd::Definition& def : k.definitions) {
            if (def.id != "routes") continue;
            wd::Record r;
            for (std::size_t i = 0; i < def.record.size(); ++i) {
                const auto it = edits.find(def.record.name_at(i));
                used += it != edits.end() ? 1U : 0U;
                r.add(def.record.name_at(i), it != edits.end() ? wd::Value::integer(it->second) : def.record.value_at(i));
            }
            def.record = std::move(r);
        }
    }
    REQUIRE_MESSAGE(used == edits.size(), "derive.routes: an edited field is not in the data");
    return c;
}
inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                             std::uint32_t threads = 1) {
    return p602api::generated(seed, size, content, "p603-" + tag, threads);
}
// generate --until <until> (spec 3: `history` skips the routes stage).
inline std::string generated_until(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                                   const std::string& until) {
    return p511api::generated(seed, size, content, "p603-" + tag, 1, until);
}
inline std::string generated_span(std::uint64_t seed, std::int64_t size, std::int64_t span, const wd::ContentSet& content,
                                  const std::string& tag) {
    return p602api::generated_span(seed, size, span, content, "p603-" + tag);
}

// --- Integration: the functions p6_03_api_impl.hpp defines --------------------------------------------------------
//
// routes_tuning: derive.routes of a content set (before integration: the interim values of 11).
// data_messages: the loader's and the derive data check's messages for a data root (11, 24.2 item 1).
// engine_*: the library's pure functions of 13.3 on the port's inputs (p603_f::Grid, LandRule, Inputs), so that the
//   unit tests compare them with the port and the golden.
// index_*: RoadIndex (14) on a world file; index_problem is load's first error ("" when it loads).
// engine_draw: draw_routes (17) through RoadIndex::load of a world file, onto a zero buffer; false on FatalError.
// engine_draw_rows: draw_routes on a canvas of hand-made rows (24.2 item 11), through a RoadIndex built from rows.
// timeline_roads_at: Timeline::roads_at(Y) as opening event ids (invariant 10; P6-02's adapter).
inline p603_f::Tuning routes_tuning(const wd::ContentSet& content);
inline p603_f::Tuning engine_default_tuning();   // RoutesTuning{}
inline std::vector<std::string> data_messages(const std::string& root);
inline std::vector<std::uint8_t> engine_encode_points(const std::vector<std::int32_t>& cells, std::int32_t n);
inline std::optional<std::vector<std::int32_t>> engine_decode_points(const std::vector<std::uint8_t>& blob, std::int32_t n);
inline I64 engine_wander_at(std::uint64_t key, std::int32_t x, std::int32_t y, const p603_f::Tuning& t);
inline I64 engine_step_cost(const p603_f::Grid& g, std::int32_t u, std::int32_t v, bool shared, bool steep);
inline p603_f::Trace engine_trace_land(const p603_f::Grid& g, const p603_f::LandRule& rule, std::int32_t from, std::int32_t to,
                                       const std::vector<std::uint8_t>& shared);
inline p603_f::Trace engine_trace_sea(const p603_f::Grid& g, std::int32_t from, std::int32_t to, const std::vector<std::uint8_t>& shared);
// L-N6: the library's smooth_land on a chain found under the port's rule (key: the grid's wander key), with the near
// field of look round two (roads) and the trail flag.
inline std::vector<std::int32_t> engine_smooth(const p603_f::Grid& g, const p603_f::LandRule& rule, const std::vector<std::int32_t>& cells,
                                               const std::vector<std::uint8_t>& shared, const std::vector<std::uint8_t>* near,
                                               bool trail);
// L-N7: the library's realm_regions on a world's rows, and on the port's hand rows.
inline std::vector<I64> engine_realm(const std::string& path, I64 builder, I64 year);
inline std::vector<I64> engine_realm_rows(const p603_f::Inputs& w, I64 builder, I64 year);
inline std::vector<p603_f::Candidate> engine_trail_candidates(const p603_f::Inputs& w, const std::vector<p603_f::Row>& road_rows);
inline std::string index_problem(const std::string& path);
inline std::vector<p603_f::Row> index_rows(const std::string& path);
inline std::vector<I64> index_in_force(const std::string& path, I64 year);
inline std::vector<I64> index_old_roads(const std::string& path, I64 year);
inline std::vector<I64> index_at_cell(const std::string& path, std::int32_t cell);
inline std::vector<I64> index_of_settlement(const std::string& path, I64 s);
inline int index_width_at(const std::string& path, std::int32_t cell);
inline int index_crossing(const std::string& path, std::int32_t cell);   // 0 none, 1 ford, 2 bridge
inline bool engine_draw(std::vector<std::uint8_t>& rgb, const std::string& path, std::uint32_t scale, I64 year,
                        const p603_f::DrawOptions& o);
inline bool engine_draw_rows(std::vector<std::uint8_t>& rgb, std::uint32_t width, std::uint32_t height, std::uint32_t scale,
                             const std::vector<p603_f::Row>& rows, const std::vector<std::uint8_t>& water, I64 year,
                             const p603_f::DrawOptions& o);
inline std::vector<I64> timeline_roads_at(const std::string& path, I64 year) { return p602api::timeline_roads_at(path, year); }

}  // namespace p603api

#if defined(UNMAPPED_P603_API)
#include "p6_03_api_impl.hpp"
#else
namespace p603api {
// Stubs until integration (never called: every caller starts with P603_REQUIRE_INTEGRATED()).
inline p603_f::Tuning routes_tuning(const wd::ContentSet&) { return p603_f::interim(); }
inline p603_f::Tuning engine_default_tuning() { return {}; }
inline std::vector<std::string> data_messages(const std::string&) { return {}; }
inline std::vector<std::uint8_t> engine_encode_points(const std::vector<std::int32_t>&, std::int32_t) { return {}; }
inline std::optional<std::vector<std::int32_t>> engine_decode_points(const std::vector<std::uint8_t>&, std::int32_t) { return std::nullopt; }
inline I64 engine_wander_at(std::uint64_t, std::int32_t, std::int32_t, const p603_f::Tuning&) { return -1; }
inline I64 engine_step_cost(const p603_f::Grid&, std::int32_t, std::int32_t, bool, bool) { return -1; }
inline p603_f::Trace engine_trace_land(const p603_f::Grid&, const p603_f::LandRule&, std::int32_t, std::int32_t,
                                       const std::vector<std::uint8_t>&) {
    return {};
}
inline p603_f::Trace engine_trace_sea(const p603_f::Grid&, std::int32_t, std::int32_t, const std::vector<std::uint8_t>&) { return {}; }
inline std::vector<std::int32_t> engine_smooth(const p603_f::Grid&, const p603_f::LandRule&, const std::vector<std::int32_t>&,
                                               const std::vector<std::uint8_t>&, const std::vector<std::uint8_t>*, bool) {
    return {};
}
inline std::vector<I64> engine_realm(const std::string&, I64, I64) { return {}; }
inline std::vector<I64> engine_realm_rows(const p603_f::Inputs&, I64, I64) { return {}; }
inline std::vector<p603_f::Candidate> engine_trail_candidates(const p603_f::Inputs&, const std::vector<p603_f::Row>&) { return {}; }
inline std::string index_problem(const std::string&) { return "not integrated"; }
inline std::vector<p603_f::Row> index_rows(const std::string&) { return {}; }
inline std::vector<I64> index_in_force(const std::string&, I64) { return {}; }
inline std::vector<I64> index_old_roads(const std::string&, I64) { return {}; }
inline std::vector<I64> index_at_cell(const std::string&, std::int32_t) { return {}; }
inline std::vector<I64> index_of_settlement(const std::string&, I64) { return {}; }
inline int index_width_at(const std::string&, std::int32_t) { return -1; }
inline int index_crossing(const std::string&, std::int32_t) { return -1; }
inline bool engine_draw(std::vector<std::uint8_t>&, const std::string&, std::uint32_t, I64, const p603_f::DrawOptions&) { return false; }
inline bool engine_draw_rows(std::vector<std::uint8_t>&, std::uint32_t, std::uint32_t, std::uint32_t, const std::vector<p603_f::Row>&,
                             const std::vector<std::uint8_t>&, I64, const p603_f::DrawOptions&) {
    return false;
}
}  // namespace p603api
#endif

// Every test case that needs the 0.45.0 stage starts with this: before integration it returns (a MESSAGE, no check).
#define P603_REQUIRE_INTEGRATED()                                                                         \
    do {                                                                                                  \
        if (!p603api::INTEGRATED || !p603api::engine_is_045()) {                                          \
            MESSAGE("P6-03 not integrated (define UNMAPPED_P603_API, generator 0.46.0): case not run");   \
            return;                                                                                       \
        }                                                                                                 \
    } while (false)
