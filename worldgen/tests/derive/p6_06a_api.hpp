#pragma once

// The one place of the P6-06a tests' names, values and worlds (docs/specs/p6-06a-ferries-and-mark-sizes.md r1) and the
// switch that turns the cases needing the 0.50.0 stage on.
//
// The P6-06a tests are written from the spec before the implementation (on 0.49.0). Every name the spec adds goes
// through this header or through p6_06a_api_impl.hpp, the only file that calls new library API:
//   - here: the spec's constants (generator 0.50.0, schema 27, world report v9, trace 4, SHARED_FERRY 8,
//     Crossing::ferry 3, the r2 drawing constants of 15.1, ferry_permille's bounds and shipped value, the raid fields), the worlds (the
//     `ferry` root as the shipped data with bridge_cells 0), the golden files and the seams below;
//   - the ports p6_03_checks.hpp (p603_f: W1, W7, [routes] v9 and the ferry pass at 0.50.0) and p6_05_checks.hpp
//     (p605_f: M6, M9, the raid group and the youngest shown mark at 0.50.0) need no new API and run now.
//
// INTEGRATION: what the implementation must provide (also in docs/reviews/p6-06a-tests-notes.md):
//   1. game/data/derive/routes.toml with `ferry_permille = 4000` and game/data/derive/marks.toml with the raid fields
//      after raid_min_dead, and their copies (marks: geo, geo-small, routes, sites at 1, 4, 12; marks at 1, 4, 5) and
//      the new root worldgen/tests/data/ferry are written by the test writer (the engineer writes the same values:
//      make the comment text one at integration and re-record p3-01-data.txt from p3_data_reference.py if it moves);
//   2. the functions of p6_06a_api_impl.hpp compile against the real API (each library name the spec does not spell
//      is marked GUESS); adapt that file only;
//   3. define UNMAPPED_P606A_API (the commented line below, and the same switch in cli_ferries_test.cpp).
// Until then INTEGRATED is false and every case that needs 0.50.0 starts with P606A_REQUIRE_INTEGRATED(), which
// returns with a MESSAGE; the cases that check the golden files against the spec, the grids' hand-worked chains and
// the ports run either way.

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "../p6_06a_r2_switch.hpp"
#include "p6_03_api.hpp"
#include "p6_05_api.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P606A_API 1

namespace p606aapi {

namespace wd = worldgen::data;
namespace fs = std::filesystem;
using I64 = std::int64_t;
using I32 = std::int32_t;

inline constexpr const char* GENERATOR_SPEC = "0.62.0";   // P6-09b (P6-09a: 0.61.0)   // P6-09a (P6-09d: 0.60.0)   // P6-09d (P6-09: 0.59.0)   // P6-09 (P6-08d: 0.58.0)   // P6-08d (P6-08a: 0.57.0)   // P6-08a (P6-08c: 0.56.0)                                    // P6-08c (no history change; P6-08b: 0.55.0); 1
inline constexpr I64 SCHEMA_SPEC = 37; /* P6-09a (L-A2): schema 36 */   // P6-09 17 (P6-08d: 34)   // P6-08d 11 (P6-08a: 33)                                                     // 2.7
inline constexpr const char* SCHEMA_REFUSAL = "world schema version 26, this build reads 37";   // 2.7
inline constexpr const char* REPORT_HEADER_SPEC = "# worldgen report v22";                 // 2.8
inline constexpr I64 TRACE_FERRY = 4;                                                      // 2.5
inline constexpr I64 SHARED_FERRY = 8;                                                     // 2.4
inline constexpr int CROSSING_FERRY = 3;                                                   // 2.7
// r2 15.2: ROUTE_FERRY (r1 2.9) is removed. r2 15.1: the land mark weights, the ring, the corrupted wood
inline constexpr I64 MARK_TINT = 8, MARK_TINT_OLD = 4, MARK_RING = 12, MARK_RING_OLD = 6;                 // 15.1
inline constexpr I64 MARK_TINT_CORRUPTED = 9, MARK_TINT_CORRUPTED_OLD = 5, MARK_RING_CONTRAST = 32;      // 15.1
inline constexpr std::uint8_t MARK_CORRUPTED_R = 40, MARK_CORRUPTED_G = 10, MARK_CORRUPTED_B = 55;        // 15.1
inline constexpr I64 FERRY_LO = 1000, FERRY_HI = 100000, FERRY_SHIPPED = 4000;             // 2.6
inline constexpr const char* FERRY_META_KEY = "routes.ferry_permille";                     // 2.7
inline constexpr I64 MARKS_FIELDS = 35;                                                    // 3.2
inline const std::vector<std::string>& ferry_grid_names() {                                // 9
    static const std::vector<std::string> v = {"ferry-lake", "ferry-off",  "ferry-bridge", "ferry-shore-town", "ferry-twice",
                                               "ferry-sea",  "ferry-none", "ferry-ties",   "ferry-land"};
    return v;
}
inline const std::vector<int>& fe2_roads() {   // 7 FE2
    static const std::vector<int> v = {7, 12, 20, 23};
    return v;
}

#if defined(UNMAPPED_P606A_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
inline bool engine_is_050() { return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC); }
inline bool live() { return INTEGRATED && engine_is_050(); }

// --- Files ---------------------------------------------------------------------------------------------------------
inline fs::path repo() { return fs::path(UNMAPPED_TEST_SOURCE_ROOT); }
inline fs::path golden_path() { return repo() / "worldgen" / "tests" / "golden" / "p6-06a-ferries.txt"; }
inline fs::path identity_path() { return repo() / "worldgen" / "tests" / "golden" / "p6-06a-identity.txt"; }
inline fs::path ferry_root() { return repo() / "worldgen" / "tests" / "data" / "ferry"; }
inline std::vector<std::string> read_lines(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "cannot read " << p.string());
    std::vector<std::string> out;
    for (std::string l; std::getline(in, l);) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        out.push_back(l);
    }
    return out;
}
// The golden's lines without comments, and those that start with `prefix`.
inline const std::vector<std::string>& golden() {
    static const std::vector<std::string> g = [] {
        std::vector<std::string> out;
        for (const std::string& l : read_lines(golden_path())) {
            if (!l.empty() && l[0] != '#') out.push_back(l);
        }
        return out;
    }();
    return g;
}
inline std::vector<std::string> golden_of(const std::string& prefix) {
    std::vector<std::string> out;
    for (const std::string& l : golden()) {
        if (l.rfind(prefix, 0) == 0) out.push_back(l);
    }
    return out;
}
inline std::string golden_one(const std::string& prefix) {
    const auto v = golden_of(prefix);
    REQUIRE_MESSAGE(v.size() == 1U, "golden lines starting `" << prefix << "`: " << v.size());
    return v[0];
}

// --- Worlds ----------------------------------------------------------------------------------------------------------
inline const wd::ContentSet& shipped() { return p603api::shipped(); }
inline const wd::ContentSet& sea_content() { return p603api::sea_content(); }
// The `ferry` root (2.6): the shipped data with bridge_cells 0 (ferry_permille 4000 is shipped). Integration only: the
// 0.49.0 data has no ferry_permille, so before it this is the shipped data with bridge_cells 0.
inline const wd::ContentSet& ferry_content() {
    static const wd::ContentSet c = p603api::with_routes(shipped(), {{"bridge_cells", 0}});
    return c;
}
inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                             std::uint32_t threads = 1) {
    return p602api::generated(seed, size, content, "p606a-" + tag, threads);
}

// --- Integration: the functions p6_06a_api_impl.hpp defines ---------------------------------------------------------
//
// routes_ferry_permille: derive.routes.ferry_permille of a content set (0 when absent).
// engine_default_ferry: RoutesTuning{}.ferry_permille (2.6: equals the shipped file).
// data_messages: the loader's messages for a data root (p603api's).
// engine_grid_rows: the stage's road network (2.1 to 2.5 with P6-03 5 to 10) on the port's inputs of a hand grid, as
//   the port's rows (the reference's `row` lines).
// engine_ferry_search: the search of 2.2 alone on a grid from cell a to cell b of the road event `ev` (P = its regions,
//   the realm land of its builder in its year), with `ferry_shared` the cells carrying SHARED_FERRY; nullopt when it
//   fails, else (path, cost).
// rows_ferry / rows_crossing / rows_width_at: RoadIndex::from_rows(rows, n, water) (2.7: the test seam with the water
//   span) and its ferry(id) as (landing_a, first_water, last_water, landing_b), crossing(cell) (0 none, 1 ford,
//   2 bridge, 3 ferry) and width_at(cell).
// index_ferry: RoadIndex::load of a world file, then ferry(id).
// engine_schema_version: SCHEMA_VERSION of the library.
inline I64 routes_ferry_permille(const wd::ContentSet& content);
inline I64 engine_default_ferry();
inline std::vector<std::string> data_messages(const std::string& root) { return p603api::data_messages(root); }
inline std::vector<p603_f::Row> engine_grid_rows(const p603_f::Inputs& w);
inline std::optional<std::pair<std::vector<I32>, I64>> engine_ferry_search(const p603_f::Inputs& w, const p603_f::Event& ev,
                                                                            const std::vector<std::uint8_t>& ferry_shared);
inline std::optional<std::array<I32, 4>> rows_ferry(const std::vector<p603_f::Row>& rows, I32 n, const std::vector<I64>& water, I64 id);
inline int rows_crossing(const std::vector<p603_f::Row>& rows, I32 n, const std::vector<I64>& water, I32 cell);
inline int rows_width_at(const std::vector<p603_f::Row>& rows, I32 n, const std::vector<I64>& water, I32 cell);
inline std::optional<std::array<I32, 4>> index_ferry(const std::string& path, I64 id);
inline I64 engine_schema_version();

// r2 15.1 (behind UNMAPPED_P606A_R2_API, ../p6_06a_r2_switch.hpp): the library's shown_land_marks on hand rows over a
// region layer of width x height cells, as (id per cell, ring per cell), and land_mark_pixel.
struct EngineShown {
    std::vector<I64> id;
    std::vector<std::uint8_t> ring;
};
inline EngineShown engine_shown_land_marks(const std::vector<p605_f::Row>& rows, const std::vector<I64>& region, I64 width, I64 height, I64 year);
inline std::array<std::uint8_t, 3> engine_land_mark_pixel(const std::array<std::uint8_t, 3>& base, int kind, bool old, bool ring);

}  // namespace p606aapi

#if defined(UNMAPPED_P606A_R2_API)
#include <span>

#include "worldgen/inspect/land_mark_index.hpp"
#include "worldgen/inspect/markers.hpp"
namespace p606aapi {
inline EngineShown engine_shown_land_marks(const std::vector<p605_f::Row>& rows, const std::vector<I64>& region, I64 width, I64 height, I64 year) {
    const worldgen::inspect::LandMarkIndex index = p605api::from_rows(rows, region, width);
    const auto r = p605api::u16(region);
    const auto s = worldgen::inspect::shown_land_marks(index, std::span<const std::uint16_t>(r), static_cast<std::uint32_t>(width),
                                                       static_cast<std::uint32_t>(height), year);
    return EngineShown{std::vector<I64>(s.id.begin(), s.id.end()), std::vector<std::uint8_t>(s.ring.begin(), s.ring.end())};
}
inline std::array<std::uint8_t, 3> engine_land_mark_pixel(const std::array<std::uint8_t, 3>& base, int kind, bool old, bool ring) {
    const worldgen::inspect::Rgb p = worldgen::inspect::land_mark_pixel(worldgen::inspect::Rgb{base[0], base[1], base[2]}, kind, old, ring);
    return {p.r, p.g, p.b};
}
}  // namespace p606aapi
#else
namespace p606aapi {
inline EngineShown engine_shown_land_marks(const std::vector<p605_f::Row>&, const std::vector<I64>&, I64, I64, I64) { return {}; }
inline std::array<std::uint8_t, 3> engine_land_mark_pixel(const std::array<std::uint8_t, 3>&, int, bool, bool) { return {0, 0, 0}; }
}  // namespace p606aapi
#endif

#if defined(UNMAPPED_P606A_API)
#include "p6_06a_api_impl.hpp"
#else
namespace p606aapi {
// Stubs until integration (never called by a check: every caller starts with P606A_REQUIRE_INTEGRATED()).
inline I64 routes_ferry_permille(const wd::ContentSet&) { return -1; }
inline I64 engine_default_ferry() { return -1; }
inline std::vector<p603_f::Row> engine_grid_rows(const p603_f::Inputs&) { return {}; }
inline std::optional<std::pair<std::vector<I32>, I64>> engine_ferry_search(const p603_f::Inputs&, const p603_f::Event&,
                                                                            const std::vector<std::uint8_t>&) {
    return std::nullopt;
}
inline std::optional<std::array<I32, 4>> rows_ferry(const std::vector<p603_f::Row>&, I32, const std::vector<I64>&, I64) { return std::nullopt; }
inline int rows_crossing(const std::vector<p603_f::Row>&, I32, const std::vector<I64>&, I32) { return -1; }
inline int rows_width_at(const std::vector<p603_f::Row>&, I32, const std::vector<I64>&, I32) { return -1; }
inline std::optional<std::array<I32, 4>> index_ferry(const std::string&, I64) { return std::nullopt; }
inline I64 engine_schema_version() { return -1; }
}  // namespace p606aapi
#endif

// Every test case that needs the 0.50.0 stage starts with this: before integration it returns (a MESSAGE, no check).
#define P606A_REQUIRE_INTEGRATED()                                                                        \
    do {                                                                                                  \
        if (!p606aapi::live()) {                                                                          \
            MESSAGE("P6-06a not integrated (define UNMAPPED_P606A_API, generator 0.50.0): case not run"); \
            return;                                                                                       \
        }                                                                                                 \
    } while (false)
