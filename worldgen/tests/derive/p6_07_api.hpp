#pragma once

// The one place of the P6-07 tests' worlds and integration seams (docs/specs/p6-07-quest-hooks.md r2) and the switch
// that turns the cases needing the 0.51.0 stage on.
//
// The P6-07 tests are written from the spec before the implementation (on 0.50.0). Every name the spec adds goes
// through p6_07_api_impl.hpp, the only file that calls new library API; p6_07_checks.hpp (p607_f) needs none.
//
// INTEGRATION: what the implementation must provide (also in docs/reviews/p6-07-tests-notes.md):
//   1. game/data/quest_hooks/*.toml (25 files) and game/data/derive/hooks.toml, and their copies in the test roots geo,
//      geo-small, routes, sites, marks, prizes and spellbooks (8.1), are the engineer's; the fixture overlay
//      worldgen/tests/data/hooks/ (derive/hooks.toml and quest_hooks/) is the test writer's;
//   2. the functions of p6_07_api_impl.hpp compile against the real API (each library name there that the spec does
//      not spell is marked GUESS); adapt that file only;
//   3. define UNMAPPED_P607_API (the commented line below, and the same switch in cli_hooks_test.cpp).
// Until then INTEGRATED is false and every case that needs 0.51.0 starts with P607_REQUIRE_INTEGRATED(), which returns
// with a MESSAGE; the cases that check the golden file against the spec, the grids' hand-worked lines and the identity
// golden (on 0.50.0 worlds, which the stage leaves unchanged but for meta and its five tables) run either way.

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <doctest/doctest.h>

#include "p6_06_api.hpp"
#include "p6_07_checks.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P607_API 1

namespace p607api {

namespace wd = worldgen::data;
using p607_f::I64;

inline constexpr const char* GENERATOR_SPEC = "0.51.0";

#if defined(UNMAPPED_P607_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
inline bool engine_is_051() { return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC) || worldgen::GENERATOR_VERSION == std::string_view("0.52.0"); }   // P6-07b: no change of the P6-07 rules for the shipped tuning but the floor
inline bool live() { return INTEGRATED && engine_is_051(); }

// --- Worlds -----------------------------------------------------------------------------------------------------------
inline const wd::ContentSet& shipped() { return p604aapi::shipped(); }
inline const wd::ContentSet& sea_content() { return p604aapi::sea_content(); }
// A content set with derive.hooks fields and quest_hook caps replaced (every edited field and template must exist in
// the data: integration only).
inline wd::ContentSet with_hooks(const wd::ContentSet& base, const std::map<std::string, std::int64_t>& edits,
                                 const std::map<std::string, std::int64_t>& caps = {}) {
    wd::ContentSet c = base;
    std::size_t used = 0, used_caps = 0;
    for (wd::KindContent& k : c.kinds) {
        if (k.kind == "derive") {
            for (wd::Definition& def : k.definitions) {
                if (def.id != "hooks") continue;
                wd::Record r;
                for (std::size_t i = 0; i < def.record.size(); ++i) {
                    const auto it = edits.find(def.record.name_at(i));
                    used += it != edits.end() ? 1U : 0U;
                    r.add(def.record.name_at(i), it != edits.end() ? wd::Value::integer(it->second) : def.record.value_at(i));
                }
                def.record = std::move(r);
            }
        } else if (k.kind == "quest_hook") {
            for (wd::Definition& def : k.definitions) {
                const auto cap = caps.find(def.id);
                if (cap == caps.end()) continue;
                ++used_caps;
                wd::Record r;
                for (std::size_t i = 0; i < def.record.size(); ++i) {
                    r.add(def.record.name_at(i), def.record.name_at(i) == "cap" ? wd::Value::integer(cap->second) : def.record.value_at(i));
                }
                def.record = std::move(r);
            }
        }
    }
    REQUIRE_MESSAGE(used == edits.size(), "derive.hooks: an edited field is not in the data");
    REQUIRE_MESSAGE(used_caps == caps.size(), "quest_hook: an edited template is not in the data");
    return c;
}
// hooks-small (18.3): spellbooks-small with the fixture's derive.hooks and the fixture's caps (2 on T16, T18 and T25).
// Titles stay the shipped ones (the golden prints the fixture titles; the world cases compare the integer columns and the
// blocks). Before integration the data has no derive.hooks, so it is spellbooks-small itself (the same history).
inline const wd::ContentSet& hooks_small() {
    static const wd::ContentSet c = [] {
        if (!INTEGRATED) return p606api::spellbooks_small();
        std::map<std::string, std::int64_t> edits;
        for (const auto& [k, v] : p607_f::read_tuning_file(p607_f::fixture_tuning_path())) edits[k] = v;
        std::map<std::string, std::int64_t> caps;
        for (const p607_f::Template& t : p607_f::catalogue()) {
            const auto f = p607_f::read_template_file(p607_f::fixture_root() + "/quest_hooks/" + t.key + ".toml");
            caps[t.key] = f.cap;
        }
        // P6-07b 7.2, 14.4: hooks-small keeps the 0.51.0 rules, the five polish fields absent = 0
        for (const char* n : {"relic_cast_out_cult", "lair_raid_first", "road_one_per_ruin", "faction_cap", "books_oldest_first"})
            edits.emplace(n, 0);
        return with_hooks(p606api::spellbooks_small(), edits, caps);
    }();
    return c;
}
inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                             std::uint32_t threads = 1) {
    return p602api::generated(seed, size, content, "p607-" + tag, threads);
}
inline std::string generated_until(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                                   const std::string& until) {
    return p511api::generated(seed, size, content, "p607-" + tag, 1, until);
}

// --- Integration: the functions p6_07_api_impl.hpp defines ------------------------------------------------------------
//
// hooks_tuning: derive.hooks of a content set as a map of 8.2's fields (before integration: the shipped table).
// engine_default_tuning: HooksTuning{} as a map; engine_fields: hooks_fields() names in order.
// engine_catalogue: hook_templates() as the golden's `template` lines without ` cap <n>`.
// engine_meta_keys: hooks_meta_keys().
// data_messages: the loader's messages for a data root.
// index_problem: the first error of HookIndex::load (with the earlier indexes it needs), "" when it loads.
// index_summary: HookIndex and ChronicleIndex accessors on a world, as lines checked against the stored rows.
// words: chronicle_kind_word(0..2), chronicle_state_word(0..4), hook_class_word(0..3), joined by '|'.
// section_text: quest_hooks_section(world) (13).
// engine_grid_lines: derive_chronicles and derive_hooks on a grid of grids.txt, in the reference's line format
//   (`chronicle ...` without its rule word, `hook ...`, `counts ...`).
// engine_fate_lines: settlement_fate and ruin_site_of on the grid `fate`, in the golden's format.
// engine_place_message: the FatalError of check_place_world when the named table's rows are out of key order.
inline p607_f::Tuning hooks_tuning(const wd::ContentSet& content);
inline p607_f::Tuning engine_default_tuning();
inline std::vector<std::string> engine_fields();
inline std::vector<std::string> engine_catalogue();
inline std::vector<std::string> engine_meta_keys();
inline std::vector<std::string> data_messages(const std::string& root);
inline std::string index_problem(const std::string& path);
inline std::vector<std::string> index_summary(const std::string& path);
inline std::string words();
inline std::optional<std::string> section_text(const std::string& path);
inline std::optional<std::vector<std::string>> engine_grid_lines(const std::string& grid);
inline std::optional<std::vector<std::string>> engine_fate_lines();
inline std::string engine_place_message(const std::string& table);

}  // namespace p607api

#if defined(UNMAPPED_P607_API)
#include "p6_07_api_impl.hpp"
#else
namespace p607api {
// Stubs until integration (never called by a check: every caller starts with P607_REQUIRE_INTEGRATED()).
inline p607_f::Tuning hooks_tuning(const wd::ContentSet&) { return p607_f::shipped_tuning(); }
inline p607_f::Tuning engine_default_tuning() { return {}; }
inline std::vector<std::string> engine_fields() { return {}; }
inline std::vector<std::string> engine_catalogue() { return {}; }
inline std::vector<std::string> engine_meta_keys() { return {}; }
inline std::vector<std::string> data_messages(const std::string&) { return {}; }
inline std::string index_problem(const std::string&) { return "not integrated"; }
inline std::vector<std::string> index_summary(const std::string&) { return {}; }
inline std::string words() { return ""; }
inline std::optional<std::string> section_text(const std::string&) { return std::nullopt; }
inline std::optional<std::vector<std::string>> engine_grid_lines(const std::string&) { return std::nullopt; }
inline std::optional<std::vector<std::string>> engine_fate_lines() { return std::nullopt; }
inline std::string engine_place_message(const std::string&) { return ""; }
}  // namespace p607api
#endif

// Every test case that needs the 0.51.0 stage starts with this: before integration it returns (a MESSAGE, no check).
#define P607_REQUIRE_INTEGRATED()                                                                       \
    do {                                                                                                \
        if (!p607api::live()) {                                                                         \
            MESSAGE("P6-07 not integrated (define UNMAPPED_P607_API, generator 0.51.0): case not run"); \
            return;                                                                                     \
        }                                                                                               \
    } while (false)
