#pragma once

// The one place of the P5-11a tests' names and values that the spec (docs/specs/p5-11a-artifact-followups.md r1) gives
// but that the 0.31.0 library does not have yet, and the switch that turns the cases that need the 0.32.0 engine on.
//
// The P5-11a tests are written from the spec before the implementation (on 0.31.0). The spec adds no library name that
// the tests call (12.1's FigureView reads, FiguresSubsystem::cast_out, ArtifactView::corrupt_ruler_sack_permille and
// HistoryView::epithet_event are seams checked by the reference's replay, worldgen/tests/reference/
// p5_11a_followups_reference.py, through the golden lines); the checks read the world file's tables by name and the
// report's text, and the content edits name the spec's fields of history.artifacts (9), which fail at run time on a
// 0.31.0 content set.
//
// Integration: define UNMAPPED_P511A_API (the commented line below, or -DUNMAPPED_P511A_API in
// worldgen/tests/CMakeLists.txt) once the implementation is merged. Until then, and while the library's
// GENERATOR_VERSION is not 0.32.0, every case that needs 0.32.0 starts with P511A_REQUIRE_INTEGRATED(), which returns
// with a MESSAGE; the cases that check the spec's arithmetic by hand (history_artifacts_p511a_unit_test.cpp's formula
// cases) run either way.

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include <doctest/doctest.h>

#include "p5_11_api.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P511A_API 1

namespace p511aapi {

namespace wd = worldgen::data;
using p503api::V;

inline constexpr const char* GENERATOR_SPEC = "0.63.0";   // P6-09b (P6-09a: 0.61.0)   // P6-09a (P6-09d: 0.60.0)   // P6-09d (P6-09: 0.59.0)   // P6-09 (P6-08d: 0.58.0)   // P6-08d (P6-08a: 0.57.0)   // P6-08a (P6-08c: 0.56.0)  // P6-08c (no history change; P6-08b: 0.55.0); P6-08 (no history change; P6-07a: 0.53.0); P6-07b (no history change; P6-07: 0.51.0); P6-06a (no history change; P6-06: 0.49.0; P6-04a: 0.48.0; P6-05: 0.47.0; P6-04: 0.46.0; P6-03: 0.45.0)                     // header
inline constexpr std::int64_t SCHEMA_SPEC = 15;                             // header: no schema change
inline constexpr std::int64_t STREAMS_SPEC = 142;                           // 2: hist.artifacts.cast_out
inline constexpr std::int64_t KINDS_SPEC = 131;                             // 10.1
inline constexpr const char* REPORT_HEADER_SPEC = "# worldgen history v24";  // 8.1
inline constexpr std::int64_t K_CAST_OUT = 119;
inline constexpr std::int64_t ROLE_RULER = 1, ROLE_GENERAL = 3, ROLE_HERO = 4;
inline constexpr std::int64_t REALM_PART_MAX = 4;                           // 8.5

#if defined(UNMAPPED_P511A_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
inline bool engine_is_032() { return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC); }

// 8.7, in this order (appended after P5-11 r4's three).
inline const std::vector<std::string>& stats_keys() {
    static const std::vector<std::string> v = {
        "artifacts_cast_out",       "cast_out_by_rulers",   "cast_out_by_generals",     "cast_out_by_heroes",
        "cast_out_after_corruption", "corruption_chain_max", "corruptions_cited",       "sacks_by_corrupted_rulers",
        "spoils_by_corrupted",      "betrayals_by_corrupted", "battles_by_butchers"};  // the last: L-11
    return v;
}

// --- Content ---------------------------------------------------------------------------------------------------

// A record value of int fields in the given order.
inline wd::Value rec(const std::vector<std::pair<std::string, std::int64_t>>& xs) {
    wd::Record r;
    for (const auto& [k, v] : xs) r.add(k, V(v));
    return wd::Value::record(std::move(r));
}
inline wd::Value cast_roles(std::int64_t ruler, std::int64_t general, std::int64_t hero) {
    return rec({{"ruler", ruler}, {"general", general}, {"hero", hero}});
}
// 9: artifacts-small (P5-11 4.6) with cast_out_permille 500 for every role, cast_max_permille 1000 and
// corrupt_ruler_sack_permille 1000, so that both outcomes of the test and C3 occur.
inline const wd::ContentSet& artifacts_small_a() {
    static const wd::ContentSet c = p511api::artifacts_small_with(
        {{"cast_out_permille", cast_roles(500, 500, 500)}, {"cast_max_permille", V(1000)},
         {"corrupt_ruler_sack_permille", V(1000)}});
    return c;
}
inline wd::ContentSet artifacts_small_a_with(const std::map<std::string, wd::Value>& edits) {
    return p503api::with_history(artifacts_small_a(), "artifacts", edits);
}
// The shipped data with edits of history.artifacts.
inline wd::ContentSet shipped_with(const std::map<std::string, wd::Value>& edits) {
    return p503api::with_history(conflict_test::shipped(), "artifacts", edits);
}

// A generated world of `content` (cached per process).
inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                             std::uint32_t threads = 1, const std::string& until = "") {
    return p511api::generated(seed, size, content, "p511a-" + tag, threads, until);
}

}  // namespace p511aapi

// Every test case that needs the 0.32.0 engine starts with this: before integration it returns (a MESSAGE, no check).
#define P511A_REQUIRE_INTEGRATED()                                                                          \
    do {                                                                                                    \
        if (!p511aapi::INTEGRATED || !p511aapi::engine_is_032()) {                                          \
            MESSAGE("P5-11a not integrated (define UNMAPPED_P511A_API, generator 0.32.0): case not run");   \
            return;                                                                                         \
        }                                                                                                   \
    } while (false)
