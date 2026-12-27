// Spec P6-01 (docs/specs/p6-01-carried-followups.md r1, lead rulings L-1 to L-3): the test writer's adapter. Every
// guess about a name the engineer adds is here, one comment per guess, so that integration edits this file only.
//
// Written against 0.42.0 code (the test writer works from the spec, not the engineer's branch). At integration:
//   1. check each guess below against the engineer's headers and correct it here;
//   2. define UNMAPPED_P601_API (the commented line below).
// Until then INTEGRATED is false and every case that needs a new name or 0.43.0's behaviour starts with
// P601_REQUIRE_INTEGRATED(), which returns with a MESSAGE. The cases that need neither (I1, I3, I4, the templates of
// the data roots, 11.3's world case, the witnesses, the true_tan4 bounds) run now.

#pragma once

#define UNMAPPED_P601_API   // integration: every guess below checked against 0.43.0's headers

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <string_view>

#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/stages/elevation.hpp"
#include "worldgen/version.hpp"

namespace p601api {

inline constexpr const char* GENERATOR_SPEC = "0.63.0";   // P6-09b (P6-09a: 0.61.0)   // P6-09a (P6-09d: 0.60.0)   // P6-09d (P6-09: 0.59.0)   // P6-09 (P6-08d: 0.58.0)   // P6-08d (P6-08a: 0.57.0)   // P6-08a (P6-08c: 0.56.0)  // P6-08c (no history change; P6-08b: 0.55.0); P6-08 (no history change; P6-07a: 0.53.0); P6-07b (no history change; P6-07: 0.51.0); P6-06a (no history change; P6-06: 0.49.0; P6-04a: 0.48.0; P6-05: 0.47.0; P6-04: 0.46.0; P6-03: 0.45.0)

#if defined(UNMAPPED_P601_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif

inline bool engine_is_043() { return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC); }

// 6: the three functions of the gate, in namespace worldgen::history beside EventCatalogue (spec 6 gives the
// declarations; the namespace is the guess: event_catalogue.hpp's own).
inline bool holds_value([[maybe_unused]] const worldgen::history::EventCatalogue& c, [[maybe_unused]] std::string_view kind,
                        [[maybe_unused]] std::string_view value) {
#if defined(UNMAPPED_P601_API)
    return worldgen::history::catalogue_holds_value(c, kind, value);
#else
    return false;
#endif
}
inline bool holds_role([[maybe_unused]] const worldgen::history::EventCatalogue& c, [[maybe_unused]] std::string_view kind,
                       [[maybe_unused]] std::string_view role) {
#if defined(UNMAPPED_P601_API)
    return worldgen::history::catalogue_holds_role(c, kind, role);
#else
    return false;
#endif
}
inline bool from_042([[maybe_unused]] const worldgen::history::EventCatalogue& c) {
#if defined(UNMAPPED_P601_API)
    return worldgen::history::catalogue_from_042(c);
#else
    return false;
#endif
}

// 9.2: height_mm(std::int32_t) and water_depth_mm(std::int32_t, std::uint8_t) in namespace worldgen (where the
// 0.42.0 int64 forms are, elevation.hpp line 629), with the int64 forms deleted. The test's requires-expression is
// written here so that it compiles against 0.42.0 too (where the int64 forms exist and the check would be false).
#if defined(UNMAPPED_P601_API)
template <typename T>
concept height_takes = requires(T v) { worldgen::height_mm(v); };
template <typename T>
concept depth_takes = requires(T v) { worldgen::water_depth_mm(v, std::uint8_t{2}); };
#endif

}  // namespace p601api

#define P601_REQUIRE_INTEGRATED()                                                                          \
    do {                                                                                                   \
        if (!p601api::INTEGRATED || !p601api::engine_is_043()) {                                           \
            MESSAGE("P6-01: waits for the engineer's 0.43.0 (UNMAPPED_P601_API in p6_01_api.hpp): not run"); \
            return;                                                                                        \
        }                                                                                                  \
    } while (false)
