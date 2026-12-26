#pragma once

// The one place of the P5-11b tests' names and values that the spec (docs/specs/p5-11b-dark-deed.md r1) gives but
// that the 0.32.0 library does not have yet, and the switch that turns the cases that need the 0.33.0 engine on.
//
// The P5-11b tests are written from the spec before the implementation (on 0.32.0). They call no library name the spec
// adds (the seams of 4.4 are the engine's inside one step and are checked by the reference's replay,
// worldgen/tests/reference/p5_11b_dark_deed_reference.py); the checks read the world file's tables by name and the
// report's text, and the content edits name the spec's fields of history.artifacts (7), which fail at run time on a
// 0.32.0 content set.
//
// Integration: define UNMAPPED_P511B_API (the commented line below, or -DUNMAPPED_P511B_API in
// worldgen/tests/CMakeLists.txt) once the implementation is merged. Until then, and while the library's
// GENERATOR_VERSION is not 0.33.0, every case that needs 0.33.0 starts with P511B_REQUIRE_INTEGRATED(), which returns
// with a MESSAGE; the cases that check the spec's arithmetic by hand (history_artifacts_p511b_unit_test.cpp's formula
// cases) run either way.

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "p5_11a_api.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P511B_API 1

namespace p511bapi {

namespace wd = worldgen::data;
using p503api::V;

inline constexpr const char* GENERATOR_SPEC = "0.62.0";   // P6-09b (P6-09a: 0.61.0)   // P6-09a (P6-09d: 0.60.0)   // P6-09d (P6-09: 0.59.0)   // P6-09 (P6-08d: 0.58.0)   // P6-08d (P6-08a: 0.57.0)   // P6-08a (P6-08c: 0.56.0)  // P6-08c (no history change; P6-08b: 0.55.0); P6-08 (no history change; P6-07a: 0.53.0); P6-07b (no history change; P6-07: 0.51.0); P6-06a (no history change; P6-06: 0.49.0; P6-04a: 0.48.0; P6-05: 0.47.0; P6-04: 0.46.0; P6-03: 0.45.0)                     // header
inline constexpr std::int64_t SCHEMA_SPEC = 15;                             // header: no schema change
inline constexpr std::int64_t STREAMS_SPEC = 142;                           // 2: hist.artifacts.deed, .deed_act
inline constexpr std::int64_t KINDS_SPEC = 149; /* P6-09a 8.1: kind 149 monster_moved */   // 0.39.0 (FA-04 12.1); 135 at 0.37.0 (FA-03 11.1);                             // 6.1
inline constexpr const char* REPORT_HEADER_SPEC = "# worldgen history v24";  // 10.1
inline constexpr std::int64_t K_TYRANNY = 120, K_CORRUPTED = 117, K_BEARER = 118, K_CAST_OUT = 119;
inline constexpr std::int64_t WARLIKE = 1, GRASPING = 3;
inline constexpr std::int64_t D_WAR = 1, D_CLAIM = 2, D_BETRAY = 3, D_EXPEL = 4, D_SUPPRESS = 5, D_EXILE = 6,
                              D_TYRANNY = 7;                                // 3.3
inline constexpr std::int64_t MOTIVE_TURNED = 4;                            // 5.2
inline constexpr std::int64_t SUMMARY_ARTIFACTS_MAX = 8, SUMMARY_RESERVED = 2;   // 10.4

#if defined(UNMAPPED_P511B_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
inline bool engine_is_033() { return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC); }

// 3.3: the deed words in code order (the keys of the weight records, 7).
inline const std::vector<std::string>& deed_words() {
    static const std::vector<std::string> v = {"war", "claim", "betray", "expel", "suppress", "exile", "tyranny"};
    return v;
}
// 10.3: the [figures] word of each deed.
inline const std::vector<std::string>& deed_report_words() {
    static const std::vector<std::string> v = {"war", "claim", "betrayal", "expulsion", "suppression", "exile",
                                               "tyranny"};
    return v;
}
// 2: the two streams, appended after hist.artifacts.cast_out.
inline const std::vector<std::string>& streams() {
    static const std::vector<std::string> v = {"hist.artifacts.deed", "hist.artifacts.deed_act"};
    return v;
}
// 10.5, in this order (appended after P5-11a's).
inline const std::vector<std::string>& stats_keys() {
    static const std::vector<std::string> v = {
        "dark_deeds",     "deeds_war",          "deeds_claim",           "deeds_betray",     "deeds_expel",
        "deeds_suppress", "deeds_exile",        "deeds_tyranny",         "corruptions_aftermath",
        "corruptions_beyond_deed", "deed_wars_fought", "deed_claims_pursued"};
    return v;
}

// --- Content ---------------------------------------------------------------------------------------------------

// A weight record of 7 (the seven deeds in code order).
inline wd::Value weight_record(const std::vector<std::int64_t>& w) {
    std::vector<std::pair<std::string, std::int64_t>> xs;
    for (std::size_t i = 0; i < deed_words().size(); ++i) xs.emplace_back(deed_words()[i], w.at(i));
    return p511aapi::rec(xs);
}
inline std::map<std::string, wd::Value> all_weights(std::int64_t v) {
    const std::vector<std::int64_t> w(7, v);
    return {{"deed_weight_warlike", weight_record(w)}, {"deed_weight_grasping", weight_record(w)}};
}
// 7, 14 item 7: artifacts-small (P5-11 4.6) with every weight of both records 1000, so that each deed occurs.
inline const wd::ContentSet& artifacts_small() {
    static const wd::ContentSet c = p511api::artifacts_small_with(all_weights(1000));
    return c;
}
inline wd::ContentSet artifacts_small_with(const std::map<std::string, wd::Value>& edits) {
    return p503api::with_history(artifacts_small(), "artifacts", edits);
}
// H23's tuning (reference artifacts_small_b): H22's artifacts-small-a with every weight 1000.
inline const wd::ContentSet& artifacts_small_b() {
    static const wd::ContentSet c = p511aapi::artifacts_small_a_with(all_weights(1000));
    return c;
}
// I5: the shipped data with every deed weight 0 and cast_repeat_permille 0.
inline wd::ContentSet shipped_with(const std::map<std::string, wd::Value>& edits) {
    return p503api::with_history(conflict_test::shipped(), "artifacts", edits);
}
inline const wd::ContentSet& deeds_off() {
    static const wd::ContentSet c = [] {
        auto e = all_weights(0);
        e["cast_repeat_permille"] = V(0);
        return shipped_with(e);
    }();
    return c;
}

// A generated world of `content` (cached per process).
inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                             std::uint32_t threads = 1, const std::string& until = "") {
    return p511api::generated(seed, size, content, "p511b-" + tag, threads, until);
}

}  // namespace p511bapi

// Every test case that needs the 0.33.0 engine starts with this: before integration it returns (a MESSAGE, no check).
#define P511B_REQUIRE_INTEGRATED()                                                                          \
    do {                                                                                                    \
        if (!p511bapi::INTEGRATED || !p511bapi::engine_is_033()) {                                          \
            MESSAGE("P5-11b not integrated (define UNMAPPED_P511B_API, generator 0.33.0): case not run");   \
            return;                                                                                         \
        }                                                                                                   \
    } while (false)
