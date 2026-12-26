#pragma once

// The one place of the P6-07b tests' worlds and integration seams (docs/specs/p6-07b-findable-floor.md r3) and the switch
// that turns the cases needing the 0.53.0 stage on.
//
// The P6-07b tests are written from the spec before the implementation (on 0.51.0). Every name the spec adds goes through
// p6_07b_api_impl.hpp, the only file that calls new library API; p6_07b_checks.hpp (p607b_f) needs none.
//
// INTEGRATION: what the implementation must provide (also in docs/reviews/p6-07b-tests-notes.md):
//   1. the ten fields of 7.1 in game/data/derive/prizes.toml and the five of 7.2 in game/data/derive/hooks.toml (the
//      test roots' copies carry none: 7.1, 7.2); the fixture files under worldgen/tests/data/floor/ are the test writer's;
//   2. the functions of p6_07b_api_impl.hpp compile against the real API (each library name there that the spec does not
//      spell is marked GUESS); adapt that file only;
//   3. define UNMAPPED_P607B_API (the commented line below, and the same switch in cli_floor_test.cpp).
// Until then INTEGRATED is false and every case that needs 0.53.0 starts with P607B_REQUIRE_INTEGRATED(), which returns
// with a MESSAGE; the cases that check the golden file against the spec, the grids' hand-worked lines and the fixture files
// run either way.

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "p6_07_api.hpp"
#include "p6_07b_checks.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P607B_API 1

namespace p607bapi {

namespace wd = worldgen::data;
using p607b_f::I64;

inline constexpr const char* GENERATOR_SPEC = "0.62.0";   // P6-09b (P6-09a: 0.61.0)   // P6-09a (P6-09d: 0.60.0)   // P6-09d (P6-09: 0.59.0)   // P6-09 (P6-08d: 0.58.0)   // P6-08d (P6-08a: 0.57.0)   // P6-08a (P6-08c: 0.56.0)   // P6-08c (P6-08b: 0.55.0)

#if defined(UNMAPPED_P607B_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
inline bool engine_is_052() { return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC); }
inline bool live() { return INTEGRATED && engine_is_052(); }

// --- Worlds -------------------------------------------------------------------------------------------------------------
inline const wd::ContentSet& shipped() { return p607api::shipped(); }
// A content set with fields of derive.<id> set: a field the record holds is replaced in place, the others are appended in
// the order given (the test roots carry none of the new fields: 7.1, 7.2).
using Fields = std::vector<std::pair<std::string, std::int64_t>>;
inline wd::ContentSet set_fields(const wd::ContentSet& base, const std::string& id, const Fields& edits) {
    wd::ContentSet c = base;
    std::size_t found = 0;
    for (wd::KindContent& k : c.kinds) {
        if (k.kind != "derive") continue;
        for (wd::Definition& def : k.definitions) {
            if (def.id != id) continue;
            ++found;
            wd::Record r;
            std::vector<bool> used(edits.size(), false);
            for (std::size_t i = 0; i < def.record.size(); ++i) {
                const std::string name(def.record.name_at(i));
                std::size_t e = 0;
                while (e < edits.size() && edits[e].first != name) ++e;
                if (e < edits.size()) used[e] = true;
                r.add(name, e < edits.size() ? wd::Value::integer(edits[e].second) : def.record.value_at(i));
            }
            for (std::size_t e = 0; e < edits.size(); ++e) {
                if (!used[e]) r.add(edits[e].first, wd::Value::integer(edits[e].second));
            }
            def.record = std::move(r);
        }
    }
    REQUIRE_MESSAGE(found == 1U, "derive." << id << " is not in the data");
    return c;
}
inline Fields file_edits(const std::string& path) { return p607b_f::read_fields(path); }
inline Fields zero_fields(const std::vector<p607b_f::Field>& fs) {
    Fields out;
    for (const auto& f : fs) out.emplace_back(f.name, 0);
    return out;
}
inline Fields shipped_fields(const std::vector<p607b_f::Field>& fs) {
    Fields out;
    for (const auto& f : fs) out.emplace_back(f.name, f.shipped);
    return out;
}
// 14.3 floor-small: prizes-small (P6-04a 20.4) with worldgen/tests/data/floor/derive/prizes.toml (every field written).
inline const wd::ContentSet& floor_small() {
    static const wd::ContentSet c = INTEGRATED ? set_fields(p604aapi::prizes_small(), "prizes", file_edits(p607b_f::small_tuning_path()))
                                               : p604aapi::prizes_small();
    return c;
}
// 14.3 floor-miss: the same with worldgen/tests/data/floor/miss/derive/prizes.toml.
inline const wd::ContentSet& floor_miss() {
    static const wd::ContentSet c = INTEGRATED ? set_fields(p604aapi::prizes_small(), "prizes", file_edits(p607b_f::miss_tuning_path()))
                                               : p604aapi::prizes_small();
    return c;
}
// 14.3 hooks-polish: hooks-small (P6-07 18.3) with worldgen/tests/data/floor/hooks-polish/derive/hooks.toml.
inline const wd::ContentSet& hooks_polish() {
    static const wd::ContentSet c = INTEGRATED ? set_fields(p607api::hooks_small(), "hooks", file_edits(p607b_f::polish_tuning_path()))
                                               : p607api::hooks_small();
    return c;
}
// The same content with the ten and five new fields at 0: the 0.51.0 rules (7.1, 7.2).
inline wd::ContentSet old_rules(const wd::ContentSet& c) {
    return set_fields(set_fields(c, "prizes", zero_fields(p607b_f::prizes_new_fields())), "hooks", zero_fields(p607b_f::hooks_new_fields()));
}
inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                             std::uint32_t threads = 1) {
    return p602api::generated(seed, size, content, "p607b-" + tag, threads);
}

// --- Integration: the functions p6_07b_api_impl.hpp defines -------------------------------------------------------------
//
// prizes_default / hooks_default: PrizesTuning{} and HooksTuning{} as maps over prizes_fields() and hooks_fields().
// prizes_field_names / hooks_field_names: those fields' names in order.
// prizes_of_content / hooks_of_content: the tunings a content set gives (absent new fields 0).
// engine_floor_grid_lines: derive_sites on a grid of floor/grids.txt, as `dungeon`, `prize` and `counts` lines in the
//   reference's format (the counts from SitesResult, GUESS names).
// engine_hook_grid_lines: derive_chronicles and derive_hooks on a grid of floor/hooks-grids.txt, as P6-07's `hook` and
//   `counts` lines.
// hooks_input_message: the FatalError of check_hooks_input (A3) when the named input span is out of key order.
// hooks_key_message: the FatalError when a hooks meta key lacks the `hooks.` prefix (A7).
inline std::map<std::string, I64> prizes_default();
inline std::map<std::string, I64> hooks_default();
inline std::vector<std::string> prizes_field_names();
inline std::vector<std::string> hooks_field_names();
inline std::map<std::string, I64> prizes_of_content(const wd::ContentSet& c);
inline std::map<std::string, I64> hooks_of_content(const wd::ContentSet& c);
inline std::optional<std::vector<std::string>> engine_floor_grid_lines(const std::string& grid);
inline std::optional<std::vector<std::string>> engine_hook_grid_lines(const std::string& grid, const std::map<std::string, I64>& tuning_edits = {});
inline std::string hooks_input_message(const std::string& table);
inline std::string hooks_key_message();

}  // namespace p607bapi

#if defined(UNMAPPED_P607B_API)
#include "p6_07b_api_impl.hpp"
#else
namespace p607bapi {
// Stubs until integration (never called by a check: every caller starts with P607B_REQUIRE_INTEGRATED()).
inline std::map<std::string, I64> prizes_default() { return {}; }
inline std::map<std::string, I64> hooks_default() { return {}; }
inline std::vector<std::string> prizes_field_names() { return {}; }
inline std::vector<std::string> hooks_field_names() { return {}; }
inline std::map<std::string, I64> prizes_of_content(const wd::ContentSet&) { return {}; }
inline std::map<std::string, I64> hooks_of_content(const wd::ContentSet&) { return {}; }
inline std::optional<std::vector<std::string>> engine_floor_grid_lines(const std::string&) { return std::nullopt; }
inline std::optional<std::vector<std::string>> engine_hook_grid_lines(const std::string&, const std::map<std::string, I64>& = {}) { return std::nullopt; }
inline std::string hooks_input_message(const std::string&) { return ""; }
inline std::string hooks_key_message() { return ""; }
}  // namespace p607bapi
#endif

// Every test case that needs the 0.53.0 stage starts with this: before integration it returns (a MESSAGE, no check).
#define P607B_REQUIRE_INTEGRATED()                                                                         \
    do {                                                                                                   \
        if (!p607bapi::live()) {                                                                           \
            MESSAGE("P6-07b not integrated (define UNMAPPED_P607B_API, generator 0.53.0): case not run"); \
            return;                                                                                        \
        }                                                                                                  \
    } while (false)
