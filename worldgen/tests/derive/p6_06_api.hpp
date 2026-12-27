#pragma once

// The one place of the P6-06 tests' worlds and integration seams (docs/specs/p6-06-spellbooks.md r1) and the switch
// that turns the cases needing the 0.49.0 stage on.
//
// The P6-06 tests are written from the spec before the implementation (on 0.48.0). Every name the spec adds goes
// through p6_06_api_impl.hpp, the only file that calls new library API; p6_06_checks.hpp (p606_f) needs none.
//
// INTEGRATION: what the implementation must provide (also in docs/reviews/p6-06-tests-notes.md):
//   1. game/data/derive/spellbooks.toml and its copies in the test roots geo, geo-small, routes, sites, marks and
//      prizes are written by the test writer (the engineer writes the same file: make the comment text one at
//      integration and re-record p3-01-data.txt from p3_data_reference.py if it moves);
//   2. the functions of p6_06_api_impl.hpp compile against the real API (each library name there that the spec does
//      not spell is marked GUESS); adapt that file only;
//   3. define UNMAPPED_P606_API (the commented line below, and the same switch in cli_spellbooks_test.cpp).
// Until then INTEGRATED is false and every case that needs 0.49.0 starts with P606_REQUIRE_INTEGRATED(), which returns
// with a MESSAGE; the cases that check the golden files against the spec, the grids' hand-worked lines and the identity
// golden (on 0.48.0 worlds, which the stage leaves unchanged but for meta and its table) run either way.

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <doctest/doctest.h>

#include "p6_04a_api.hpp"
#include "p6_06_checks.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P606_API 1

namespace p606api {

namespace wd = worldgen::data;
using p606_f::I64;

inline constexpr const char* GENERATOR_SPEC = "0.49.0";

#if defined(UNMAPPED_P606_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
inline bool engine_is_049() {   // P6-06a (0.50.0): no spellbook change
    return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC) || (worldgen::GENERATOR_VERSION == std::string_view("0.50.0") || worldgen::GENERATOR_VERSION == std::string_view("0.51.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.55.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.56.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.57.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.58.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.59.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.60.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.61.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.63.0") || worldgen::GENERATOR_VERSION == std::string_view("0.63.0"))))))))));
}
inline bool live() { return INTEGRATED && engine_is_049(); }

// --- Worlds -----------------------------------------------------------------------------------------------------------
inline const wd::ContentSet& shipped() { return p604aapi::shipped(); }
inline const wd::ContentSet& sea_content() { return p604aapi::sea_content(); }
// A content set with derive.spellbooks fields replaced (every edited field must exist in the data: integration only).
inline wd::ContentSet with_spellbooks(const wd::ContentSet& base, const std::map<std::string, std::int64_t>& edits) {
    wd::ContentSet c = base;
    std::size_t used = 0;
    for (wd::KindContent& k : c.kinds) {
        if (k.kind != "derive") continue;
        for (wd::Definition& def : k.definitions) {
            if (def.id != "spellbooks") continue;
            wd::Record r;
            for (std::size_t i = 0; i < def.record.size(); ++i) {
                const auto it = edits.find(def.record.name_at(i));
                used += it != edits.end() ? 1U : 0U;
                r.add(def.record.name_at(i), it != edits.end() ? wd::Value::integer(it->second) : def.record.value_at(i));
            }
            def.record = std::move(r);
        }
    }
    REQUIRE_MESSAGE(used == edits.size(), "derive.spellbooks: an edited field is not in the data");
    return c;
}
// spellbooks-small (16.3): prizes-small with the fixture's derive.spellbooks (all switches 1). Before integration the
// data has no derive.spellbooks, so it is prizes-small itself (the same history: the stage changes no earlier byte).
inline const wd::ContentSet& spellbooks_small() {
    static const wd::ContentSet c = [] {
        if (!INTEGRATED) return p604aapi::prizes_small();
        std::map<std::string, std::int64_t> edits;
        for (const auto& [k, v] : p606_f::read_tuning_file(p606_f::fixture_tuning_path())) edits[k] = v;
        return with_spellbooks(p604aapi::prizes_small(), edits);
    }();
    return c;
}
inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                             std::uint32_t threads = 1) {
    return p602api::generated(seed, size, content, "p606-" + tag, threads);
}
inline std::string generated_until(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                                   const std::string& until) {
    return p511api::generated(seed, size, content, "p606-" + tag, 1, until);
}

// --- Integration: the functions p6_06_api_impl.hpp defines ------------------------------------------------------------
//
// spellbooks_tuning: derive.spellbooks of a content set as a map of 7's fields (before integration: the shipped table).
// engine_default_tuning: SpellbooksTuning{} as a map; engine_fields: spellbooks_fields() names in order.
// data_messages: the loader's messages for a data root.
// index_problem: the first error of SpellbookIndex::load (and of the history reader), "" when it loads.
// index_rows / index_of_book / index_at_site / index_at_settlement / index_ran: SpellbookIndex's accessors (9).
// index_from_rows_of_book: from_rows(rows).of_book(book) ids.
// word_place / word_state: copy_place_word, copy_state_word.
// section_text: spellbooks_section(world) (11).
// engine_grid_lines: derive_spellbooks on a grid of grids.txt, in the reference's line format (`row ...`, `lost N`,
//   `remnants N`).
// engine_pages_of_empty_world: the page count of a world written with --until none (8.1).
inline p606_f::Tuning spellbooks_tuning(const wd::ContentSet& content);
inline p606_f::Tuning engine_default_tuning();
inline std::vector<std::string> engine_fields();
inline std::vector<std::string> data_messages(const std::string& root);
inline std::string index_problem(const std::string& path);
inline std::vector<p606_f::CRow> index_rows(const std::string& path);
inline std::vector<I64> index_of_book(const std::string& path, I64 book);
inline std::vector<I64> index_at_site(const std::string& path, I64 site);
inline std::vector<I64> index_at_settlement(const std::string& path, I64 settlement);
inline bool index_ran(const std::string& path);
inline std::vector<I64> index_from_rows_of_book(const std::vector<p606_f::CRow>& rows, I64 book);
inline std::string word_place(int place);
inline std::string word_state(int state);
inline std::optional<std::string> section_text(const std::string& path);
inline std::optional<std::vector<std::string>> engine_grid_lines(const std::string& grid);

}  // namespace p606api

#if defined(UNMAPPED_P606_API)
#include "p6_06_api_impl.hpp"
#else
namespace p606api {
// Stubs until integration (never called by a check: every caller starts with P606_REQUIRE_INTEGRATED()).
inline p606_f::Tuning spellbooks_tuning(const wd::ContentSet&) { return p606_f::shipped_tuning(); }
inline p606_f::Tuning engine_default_tuning() { return {}; }
inline std::vector<std::string> engine_fields() { return {}; }
inline std::vector<std::string> data_messages(const std::string&) { return {}; }
inline std::string index_problem(const std::string&) { return "not integrated"; }
inline std::vector<p606_f::CRow> index_rows(const std::string&) { return {}; }
inline std::vector<I64> index_of_book(const std::string&, I64) { return {}; }
inline std::vector<I64> index_at_site(const std::string&, I64) { return {}; }
inline std::vector<I64> index_at_settlement(const std::string&, I64) { return {}; }
inline bool index_ran(const std::string&) { return false; }
inline std::vector<I64> index_from_rows_of_book(const std::vector<p606_f::CRow>&, I64) { return {}; }
inline std::string word_place(int) { return "?"; }
inline std::string word_state(int) { return "?"; }
inline std::optional<std::string> section_text(const std::string&) { return std::nullopt; }
inline std::optional<std::vector<std::string>> engine_grid_lines(const std::string&) { return std::nullopt; }
}  // namespace p606api
#endif

// Every test case that needs the 0.49.0 stage starts with this: before integration it returns (a MESSAGE, no check).
#define P606_REQUIRE_INTEGRATED()                                                                       \
    do {                                                                                                \
        if (!p606api::live()) {                                                                         \
            MESSAGE("P6-06 not integrated (define UNMAPPED_P606_API, generator 0.49.0): case not run"); \
            return;                                                                                     \
        }                                                                                               \
    } while (false)
