#pragma once

// The one place of the P6-09b tests' worlds and integration seams (docs/specs/p6-09b-great-matter.md r2) and the switch
// that turns the cases needing the 0.62.0 stage on.
//
// The P6-09b tests are written from the spec before the implementation (on 0.61.0, with no build: the engineer held the
// machine's build slot, so nothing in these files has been compiled). Every name the spec adds goes through
// p6_09b_api_impl.hpp, the only file that calls new library API; p6_09b_checks.hpp (p609b_f) needs none.
//
// INTEGRATION: what the implementation must provide (also in docs/reviews/p6-09b-tests-notes.md):
//   1. game/data/matters/*.toml (13 files) and game/data/derive/matter.toml, and their copies in the test roots, are the
//      engineer's; the fixture overlay worldgen/tests/data/matter/ (derive/matter.toml, matters/ and grids.txt) is the test
//      writer's and holds the spec's shipped values;
//   2. the functions of p6_09b_api_impl.hpp compile against the real API (each library name there that the spec does not
//      spell is marked GUESS); adapt that file only;
//   3. define UNMAPPED_P609B_API (the commented line below, and the same switch in cli_matter_p609b_test.cpp).
// Until then INTEGRATED is false and every case that needs 0.62.0 starts with P609B_REQUIRE_INTEGRATED(), which returns
// with a MESSAGE; the cases that check the golden file against the spec's constants and the grids' hand-worked lines
// against the golden run either way.

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "p6_08d_api.hpp"
#include "p6_09b_checks.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P609B_API 1

namespace p609bapi {

namespace wd = worldgen::data;
using p609b_f::I64;
using p609b_f::Tuning;

inline constexpr const char* GENERATOR_SPEC = p609b_f::VERSION;   // 0.63.0 since P6-09e

#if defined(UNMAPPED_P609B_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
inline bool engine_is_062() { return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC); }
inline bool live() { return INTEGRATED && engine_is_062(); }

// --- Worlds -------------------------------------------------------------------------------------------------------------
// The real game/data (with matters/ and derive/matter.toml at 0.62.0).
// [integration] Since P6-09a the older suites' shipped() is the control root (game/data without the four new monster
// kinds); game/data as it is, which the golden's `shipped-*` worlds are generated from, is chrono_test::shipped_061().
inline const wd::ContentSet& shipped() { return chrono_test::shipped_061(); }
// The shipped content with fields of derive.matter replaced (every edited field must be in the data: integration only).
inline wd::ContentSet with_matter(const std::map<std::string, std::int64_t>& edits) {
    p607bapi::Fields f;   // GUESS: p607bapi::Fields is a list of (name, value) pairs, as file_edits() returns
    for (const auto& [k, v] : edits) f.emplace_back(k, v);
    return p607bapi::set_fields(shipped(), "matter", f);
}
inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                             std::uint32_t threads = 1) {
    return p602api::generated(seed, size, content, "p609b-" + tag, threads);
}
// generate --until <until> (3: `--until hooks` or earlier leaves the eight tables empty).
inline std::string generated_until(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                                   const std::string& until) {
    return p511api::generated(seed, size, content, "p609b-" + tag, 1, until);
}
inline std::string shipped_world(std::uint64_t seed, std::int64_t size, std::uint32_t threads = 1) {
    return generated(seed, size, shipped(),
                     "shipped-" + std::to_string(seed) + "-" + std::to_string(size) + (threads == 1U ? "" : "-t" + std::to_string(threads)),
                     threads);
}

// What the tests read through MatterIndex (16), copied out as lines:
//   `ran <0|1>`, `great <id of great(), 0 when null>`,
//   `matter <id> <kind> <state> <floor> <score> <subject_type> <subject> <year> <event> <origin_event> <chronicle> <title>`,
//   `place <matter> <seq> <role> <form> <site> <settlement> <region> <x> <y> <structure> <ref_type> <ref_id>`,
//   `actor <matter> <seq> <role> <type> <ref> <event>`, `event <matter> <event> <role>`,
//   `key <matter> <seq> <type> <ref> <cls> <place> <holder_civ>`, `hook <matter> <hook> <tie>` (the entry's vector),
//   `dungeon <structure> <matter> <tie>`, and for every dungeon row `dungeon_of <structure> <matter> <tie>` from
//   dungeon(structure).
struct Index {
    std::string error;   // load's first error ("" when it loads)
    int code = 0;        // 0 none, 1 meta_value_invalid, 2 corrupt_layer, 3 any other
    std::vector<std::string> lines;
};

// --- Integration: the functions p6_09b_api_impl.hpp defines ---------------------------------------------------------------
//
// engine_kinds: matter_kinds() as `<number> <key> <floor_only>`; engine_fields: matter_fields() names in order.
// engine_default_tuning: MatterTuning{} as a map; matter_tuning: derive.matter of a content set (matter_tuning_from).
// engine_kind_data: the kind data of a content set as the golden's `kind` lines.
// engine_meta_keys: matter_meta_keys(). engine_constants: MATTER_KIND_COUNT, TYPE_STRUCTURE and the role constants.
// words: matter_state_word(0..3), matter_actor_word(0..9), matter_place_word(0..7), matter_tie_word(0..5), each list
//   joined by '|', and matter_kind_word(1..13).
// data_messages: the loader's and the data checks' messages for a data root (13.1, 13.2).
// engine_grid_lines: matter_candidates and derive_matters on a grid of grids.txt through MatterInput, in the golden's
//   line format (`cand ...` cut after its score, `relaxed cand ...` likewise when `relaxed` is asked, the row lines and
//   `counts ...`).
// index: MatterIndex::load on a world file (with the indexes it needs), loaded once per file state.
// index_queries: of_entity, at_site and at_settlement for every actor and place of every matter, as lines the test
//   recomputes from the stored rows.
// from_rows_lines: MatterIndex::from_rows on two hand entries, the same lines as Index::lines.
// section_text: great_matter_section(world); dossier: matter_dossier(world) as (text, error message).
// world_report: the world report text.
inline std::vector<std::string> engine_kinds();
inline std::vector<std::string> engine_fields();
inline Tuning engine_default_tuning();
inline Tuning matter_tuning(const wd::ContentSet& content);
inline std::vector<std::string> engine_kind_data(const wd::ContentSet& content);
inline std::vector<std::string> engine_meta_keys();
inline std::vector<std::pair<std::string, I64>> engine_constants();
inline std::vector<std::string> words();
inline std::vector<std::string> data_messages(const std::string& root);
inline std::optional<std::vector<std::string>> engine_grid_lines(const std::string& grid, bool relaxed);
inline Index index(const std::string& path);
inline std::vector<std::string> index_queries(const std::string& path);
inline std::vector<std::string> from_rows_lines();
inline std::optional<std::string> section_text(const std::string& path);
inline std::pair<std::string, std::string> dossier(const std::string& path);
inline std::string world_report(const std::string& path);

}  // namespace p609bapi

#if defined(UNMAPPED_P609B_API)
#include "p6_09b_api_impl.hpp"
#else
namespace p609bapi {
// Stubs until integration (never called by a check: every caller starts with P609B_REQUIRE_INTEGRATED()).
inline std::vector<std::string> engine_kinds() { return {}; }
inline std::vector<std::string> engine_fields() { return {}; }
inline Tuning engine_default_tuning() { return {}; }
inline Tuning matter_tuning(const wd::ContentSet&) { return p609b_f::shipped_tuning(); }
inline std::vector<std::string> engine_kind_data(const wd::ContentSet&) { return {}; }
inline std::vector<std::string> engine_meta_keys() { return {}; }
inline std::vector<std::pair<std::string, I64>> engine_constants() { return {}; }
inline std::vector<std::string> words() { return {}; }
inline std::vector<std::string> data_messages(const std::string&) { return {}; }
inline std::optional<std::vector<std::string>> engine_grid_lines(const std::string&, bool) { return std::nullopt; }
inline Index index(const std::string&) { return {"not integrated", 3, {}}; }
inline std::vector<std::string> index_queries(const std::string&) { return {}; }
inline std::vector<std::string> from_rows_lines() { return {}; }
inline std::optional<std::string> section_text(const std::string&) { return std::nullopt; }
inline std::pair<std::string, std::string> dossier(const std::string&) { return {"", "not integrated"}; }
inline std::string world_report(const std::string&) { return ""; }
}  // namespace p609bapi
#endif

// Every test case that needs the stage (0.63.0 since P6-09e) starts with this: before integration it returns (a MESSAGE, no check).
#define P609B_REQUIRE_INTEGRATED()                                                                         \
    do {                                                                                                   \
        if (!p609bapi::live()) {                                                                           \
            MESSAGE("P6-09b not integrated (define UNMAPPED_P609B_API, generator 0.63.0): case not run"); \
            return;                                                                                        \
        }                                                                                                  \
    } while (false)
