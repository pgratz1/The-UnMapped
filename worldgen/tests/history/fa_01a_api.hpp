#pragma once

// The one place of the FA-01a tests' names and values (docs/specs/fa-01a-vassalage-followups.md r1) that the 0.34.0
// library does not have yet, and the switch that turns the cases needing the 0.35.0 engine on.
//
// The FA-01a tests are written from the spec before the implementation (on 0.34.0). Every name the spec adds goes
// through this header: the constants (generator, report header, value ranges, the three fields of 3.1 with their
// bounds and shipped values, SUMMARY_VASSAL_PINNED), the fixture tunings with 3.1's values, the generated worlds, and
// the integration contract below.
//
// Integration: define UNMAPPED_FA01A_API (the commented line below) and define, in fa_01_api_impl.hpp or a new
// fa_01a_api_impl.hpp included at the end of this file, the function declared under "Integration". Until then, and
// while GENERATOR_VERSION is not 0.35.0, every case that needs 0.35.0 starts with FA01A_REQUIRE_INTEGRATED(), which
// returns with a MESSAGE; the cases that check the spec's arithmetic against the reference's vectors run either way.

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "fa_01_api.hpp"

#define UNMAPPED_FA01A_API 1

namespace fa01aapi {

namespace wd = worldgen::data;
using fa01api::Tuning;

inline constexpr const char* GENERATOR_SPEC = "0.62.0";   // P6-09b (P6-09a: 0.61.0)   // P6-09a (P6-09d: 0.60.0)   // P6-09d (P6-09: 0.59.0)   // P6-09 (P6-08d: 0.58.0)   // P6-08d (P6-08a: 0.57.0)   // P6-08a (P6-08c: 0.56.0)  // P6-08c (no history change; P6-08b: 0.55.0); P6-08 (no history change; P6-07a: 0.53.0); P6-07b (no history change; P6-07: 0.51.0); P6-06a (no history change; P6-06: 0.49.0; P6-04a: 0.48.0; P6-05: 0.47.0; P6-04: 0.46.0; P6-03: 0.45.0)
inline constexpr std::int64_t SCHEMA_SPEC = 17;                              // no schema change
inline constexpr std::int64_t STREAMS_SPEC = 142;                            // no new stream
inline constexpr std::int64_t KINDS_SPEC = 131;                              // no new kind
inline constexpr const char* REPORT_HEADER_SPEC = "# worldgen history v24";  // 4
inline constexpr std::int64_t SUMMARY_VASSAL_PINNED = 6;                     // 4.1 (digest.hpp)
inline constexpr std::int64_t REFUSAL_MOTIVE_MAX = 5, REBEL_MOTIVE_MAX = 7;  // 3.2
inline constexpr std::int64_t MOTIVE_BITTER = 5, MOTIVE_DEFIANT = 7, MOTIVE_ABANDONED = 6, MOTIVE_HATRED = 3;

#if defined(UNMAPPED_FA01A_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
inline bool engine_is_035() { return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC); }

// 3.1: the three fields appended to history.vassalage, in this order: name, lo, hi, shipped value, code default.
struct Field {
    const char* name;
    std::int64_t lo, hi, shipped, code_default;
};
inline const std::vector<Field>& new_fields() {
    static const std::vector<Field> v = {{"rebel_defiant_permille", 0, 1000, 300, 0},
                                         {"call_resent_years", 0, 1000, 100, 0},
                                         {"release_reason_years", 0, 1000, 100, 0}};
    return v;
}
// 3.1's changed shipped values; `calibrated` marks the ones the spec leaves to calibration (8.2), with their range.
struct Changed {
    const char* name;
    std::int64_t before, after;
    bool calibrated;
    std::int64_t lo, hi;
};
inline const std::vector<Changed>& changed_values() {
    static const std::vector<Changed> v = {{"abandoned_years", 150, 50, true, 30, 100},
                                           {"tribute_years", 50, 100, false, 100, 100},
                                           {"tribute_permille", 20, 40, false, 40, 40},
                                           {"release_permille", 2, 3, true, 0, 1000}};
    return v;
}
// 3.1: the fixture values of the three fields (vassalage-small 1000, 200, 300; zero 0; vassalage-forced is built from
// vassalage-small, reading T-10).
inline Tuning with_new_fields(Tuning t, std::int64_t a, std::int64_t b, std::int64_t c) {
    const std::int64_t v[3] = {a, b, c};
    for (std::size_t i = 0; i < 3U; ++i) {
        if (t.i.count(new_fields()[i].name) == 0U) t.i[new_fields()[i].name] = v[i];
    }
    return t;
}
inline Tuning small() { return with_new_fields(fa01api::small(), 1000, 200, 300); }
inline Tuning forced() { return with_new_fields(fa01api::forced(), 1000, 200, 300); }
inline Tuning zero() { return with_new_fields(fa01api::zero(), 0, 0, 0); }
inline Tuning starts() { return with_new_fields(fa01api::starts(), 300, 100, 100); }
inline std::vector<std::string> field_order() {
    std::vector<std::string> v = fa01api::field_order();
    for (const Field& f : new_fields()) v.emplace_back(f.name);
    return v;
}

inline const wd::ContentSet& shipped() { return fa01api::shipped(); }
inline const wd::ContentSet& small_content() {
    static const wd::ContentSet c = fa01api::with_vassalage(shipped(), small());
    return c;
}
inline const wd::ContentSet& zero_content() {
    static const wd::ContentSet c = fa01api::with_vassalage(shipped(), zero());
    return c;
}
// A generated world (cached per process; tags apart from FA-01's).
inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content,
                             const std::string& tag, std::uint32_t threads = 1, const std::string& intensity = "normal") {
    return fa01api::generated(seed, size, content, "fa01a-" + tag, threads, "", intensity);
}
inline std::int64_t tuning(const wd::ContentSet& c, const std::string& field, std::int64_t fallback) {
    return p511api::tuning_or(c, "vassalage", field, fallback);
}

// --- Integration ---------------------------------------------------------------------------------------------------
//
// render_bond: the chronicle text of one event of kind `key` appended by SQL to a copy of a generated 0.35.0 world (a
// vassalage-small world of seeds 0 to 9 at 512, the first that can hold it) that has a vassal row (V, O): the roles
// of the kind filled from the pair (vassal, payer, rebel and from = V; overlord, payee and to = O; enemy = a third
// realm; settlement = a standing settlement of V), the values as given in seq order, and as causes the pair's bond
// event (121) for kinds 122 and 126, and for each key of `cause_keys` the latest event of that kind of the pair (a
// war_declared: one with O as a principal) so that the 0.35.0 readers accept the event (V9, V14); a 125 also gets
// the claim citing it and the rebel's war_declared citing the claim, in its year (V8); "" when no world of the sample
// can hold it (the case reports and skips).
inline std::string render_bond(const std::string& key, const std::vector<std::int64_t>& values,
                               const std::vector<std::string>& cause_keys);

}  // namespace fa01aapi

#if defined(UNMAPPED_FA01A_API)
#include "fa_01a_api_impl.hpp"
#else
namespace fa01aapi {
// Stub until integration (never called: every caller starts with FA01A_REQUIRE_INTEGRATED()).
inline std::string render_bond(const std::string&, const std::vector<std::int64_t>&, const std::vector<std::string>&) {
    return {};
}
}  // namespace fa01aapi
#endif

// Every test case that needs the 0.35.0 engine starts with this: before integration it returns (a MESSAGE, no check).
#define FA01A_REQUIRE_INTEGRATED()                                                                         \
    do {                                                                                                   \
        if (!fa01aapi::INTEGRATED || !fa01aapi::engine_is_035()) {                                         \
            MESSAGE("FA-01a not integrated (define UNMAPPED_FA01A_API, generator 0.35.0): case not run");  \
            return;                                                                                        \
        }                                                                                                  \
    } while (false)
