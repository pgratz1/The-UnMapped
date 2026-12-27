#pragma once

// The one place of the P6-09 tests' worlds and integration seams (docs/specs/p6-09-site-plans.md r2) and the switch that
// turns the cases needing the 0.59.0 stage on.
//
// The P6-09 tests are written from the spec before the implementation (on 0.58.0). Every name the spec adds goes through
// p6_09_api_impl.hpp, the only file that names the engineer's headers and functions; p6_09_checks.hpp (p609_f), the port
// of the reference's formulas and its scan of the rows, needs no new API and runs now.
//
// INTEGRATION (also in docs/reviews/p6-09-tests-notes.md):
//   1. game/data/derive/structures.toml (15), game/data/structure_kits/ and game/data/structure_styles/ (13, 14) and the
//      field `digs` on the seven shipped kinds of 13.1; the fixtures under worldgen/tests/data/structures/ are the test
//      writer's (plain `field = value` files for the tuning and each kit, and digs.txt: shipped, all or none);
//   2. bind every function of p6_09_api_impl.hpp to the real API (each library name there that the spec does not spell
//      is marked GUESS); adapt that file only;
//   3. define UNMAPPED_P609_API (the commented line below, and the same switch in cli_structures_p609_test.cpp).
// Until then INTEGRATED is false and every case that needs 0.59.0 starts with P609_REQUIRE_INTEGRATED(), which returns
// with a MESSAGE; the cases that check the port against the golden file, the fixture files and the hand grids' file run
// now.

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "p6_07b_api.hpp"
#include "p6_09_checks.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P609_API 1

namespace p609api {

namespace wd = worldgen::data;
using p609_f::Grid;
using p609_f::I64;
using p609_f::Map;
using p609_f::Pt;
using p609_f::Rect;

// P6-09d: the stage at 0.60.0 (the P6-09 golden is re-recorded there; see p6_09_checks.hpp).
inline constexpr const char* GENERATOR_SPEC = "0.63.0";   // P6-09b (P6-09a: 0.61.0)   // P6-09a (P6-09d: 0.60.0)

#if defined(UNMAPPED_P609_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
inline bool engine_is_spec() { return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC); }
inline bool live() { return INTEGRATED && engine_is_spec(); }

// --- Integration: the functions p6_09_api_impl.hpp defines ------------------------------------------------------------------
//
// Data (13 to 15):
//   with_fixture: the shipped content with derive.structures, the thirteen kits and the `digs` fields of a fixture
//     directory (worldgen/tests/data/structures/<name>).
//   structures_tuning, kit_of, style_of: derive.structures, a kit (by type word) and a style (by race key; "" = race 0,
//     the constants of 14) of a content set, as field name -> value (StructuresTuning, StructureKit, StructureStyle and
//     their `*_from`).
//   engine_default_tuning: StructuresTuning{}.
//   engine_kit_problem: structure_kit_values on a kit ("" = passes). engine_order: structures_order's messages.
//   data_messages: the loader's and the data checks' messages for a data root on disk.
// Pure rules (worldgen/derive/structures.hpp):
//   engine_card: structure_card. engine_local_to_plan: structure_local_to_plan(En, facing, a, b).
//   engine_room_rect: structure_room_rect(En, facing, rectangle in steps (f0, r0, f1, r1)).
//   engine_stream_name: the name of stream 181..184 in worldgen/core/streams.hpp (16).
//   engine_outline, engine_winding: structure_outline and structure_winding with injected picks (7.8).
//   engine_catacomb: structure_catacomb (9.3) as (flag, T_c).
//   engine_grid: derive_structure_on_grid on a hand grid of grids.txt, as the golden's lines without `grid <name> `:
//     `table <t> <rows> <hash>` and `row <t> <cells joined by |>` for structure, structure_site, structure_level,
//     structure_room, structure_link and structure_item, then `meta structures.<counter> <value>` for the fifteen counters.
// Reader (18, 19), each on a world file, the index loaded once per file state:
//   index_problem: StructureIndex::load's first error message ("" = loads); index_code: its error code's name.
//   report_problem: the first error of the world report on the file (the second reader: structure_tables_problem).
//   verify_problem: load, then verify (ST14).
//   the idx_* functions: the queries of StructureIndex named after them; a row pointer as its id or seq, 0 = nullptr.
//   structure_text_of: structure_text(row, index). word: structure_<table>_word(code), table one of type, family, state,
//     shape, entry, level, room, room_state, link, link_state, item.
//   engine_render: render_structure(index, id, level_or_all, scale) (22); nullopt when unavailable. ALL_LEVELS is the
//     value that means every level.
//   world_report: the world report text of a world file (21).
inline constexpr int ALL_LEVELS = -1000;
struct Picture {
    int width = 0, height = 0;
    std::vector<std::uint8_t> rgba;
};
inline wd::ContentSet with_fixture(const wd::ContentSet& base, const std::string& name);
inline Map structures_tuning(const wd::ContentSet& content);
inline Map kit_of(const wd::ContentSet& content, const std::string& word);
inline Map style_of(const wd::ContentSet& content, const std::string& race_key);
inline Map engine_default_tuning();
inline std::string engine_kit_problem(const std::string& word, const Map& kit);
inline std::vector<std::string> engine_order(const Map& tuning);
inline std::vector<std::string> data_messages(const std::string& root);
inline int engine_card(Pt v);
inline Pt engine_local_to_plan(Pt en, int facing, I64 a, I64 b);
inline Rect engine_room_rect(Pt en, int facing, const Rect& steps);
inline std::string engine_stream_name(int stream);
inline std::vector<Pt> engine_outline(const Rect& steps, const std::array<I64, 4>& cuts);     // pick(c, axis, n) = (cuts[c] + axis) mod n
inline std::vector<Pt> engine_winding(const Rect& parent, int sigma, I64 m, I64 gamma);      // lateral(j) = (j mod 3) - 1
inline std::pair<I64, I64> engine_catacomb(const Map& tuning, I64 tombs, I64 pop, I64 age, I64 levels);
inline std::vector<std::string> engine_grid(const Grid& grid);
inline std::string index_problem(const std::string& path);
inline std::string index_code(const std::string& path);
inline std::string report_problem(const std::string& path);
inline std::string verify_problem(const std::string& path);
inline bool idx_has_structures(const std::string& path);
inline I64 idx_site_role(const std::string& path, I64 site);           // of_site(site)->role; 0 = nullptr
inline I64 idx_structure_of_site(const std::string& path, I64 site);   // structure_of_site(site)->id; 0 = nullptr
inline I64 idx_hold_of(const std::string& path, I64 settlement);
inline std::vector<I64> idx_children(const std::string& path, I64 id);
inline std::vector<I64> idx_at_cell(const std::string& path, I64 x, I64 y);
inline I64 idx_room_count(const std::string& path, I64 id);
inline I64 idx_main_levels(const std::string& path, I64 id);
inline I64 idx_tree_link(const std::string& path, I64 id, I64 room);
inline bool idx_level_rough(const std::string& path, I64 id, I64 level);
inline std::vector<I64> idx_burrows(const std::string& path, I64 id);
inline Pt idx_entrance_metres(const std::string& path, I64 id);
inline I64 idx_occupant_room(const std::string& path, I64 site);       // occupant_room(site)->seq; 0 = nullptr
inline I64 idx_goal_room(const std::string& path, I64 site);
inline bool idx_digs(const std::string& path, I64 occupant_type, I64 occupant_id);
inline std::string structure_text_of(const std::string& path, I64 id);
inline std::string word(const std::string& table, int code);
inline std::optional<Picture> engine_render(const std::string& path, I64 id, int level_or_all, int scale);
inline std::string world_report(const std::string& path);

// --- Worlds ---------------------------------------------------------------------------------------------------------------------
inline const wd::ContentSet& shipped() { return p607bapi::shipped(); }
// 27.4 structures-small (shipped), -deep, -dug, -flat. Before integration the data has no structures kinds, so each is
// the shipped content itself.
inline const wd::ContentSet& structures_content(const std::string& name) {
    static std::map<std::string, wd::ContentSet> cache;
    const auto it = cache.find(name);
    if (it != cache.end()) return it->second;
    wd::ContentSet c = INTEGRATED ? with_fixture(shipped(), name) : shipped();
    return cache.emplace(name, std::move(c)).first->second;
}
inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                             std::uint32_t threads = 1) {
    return p602api::generated(seed, size, content, "p609-" + tag, threads);
}
// generate --until <until> (3: `--until creatures` writes no structures; `--until structures` all but sky and hooks).
inline std::string generated_until(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                                   const std::string& until) {
    return p511api::generated(seed, size, content, "p609-" + tag, 1, until);
}

}  // namespace p609api

#if defined(UNMAPPED_P609_API)
#include "p6_09_api_impl.hpp"
#else
namespace p609api {
// Stubs until integration (never called by a check: every caller starts with P609_REQUIRE_INTEGRATED()).
inline wd::ContentSet with_fixture(const wd::ContentSet& base, const std::string&) { return base; }
inline Map structures_tuning(const wd::ContentSet&) { return p609_f::shipped_tuning(); }
inline Map kit_of(const wd::ContentSet&, const std::string&) { return {}; }
inline Map style_of(const wd::ContentSet&, const std::string&) { return {}; }
inline Map engine_default_tuning() { return {}; }
inline std::string engine_kit_problem(const std::string&, const Map&) { return "not integrated"; }
inline std::vector<std::string> engine_order(const Map&) { return {}; }
inline std::vector<std::string> data_messages(const std::string&) { return {}; }
inline int engine_card(Pt) { return 0; }
inline Pt engine_local_to_plan(Pt, int, I64, I64) { return {}; }
inline Rect engine_room_rect(Pt, int, const Rect&) { return {}; }
inline std::string engine_stream_name(int) { return ""; }
inline std::vector<Pt> engine_outline(const Rect&, const std::array<I64, 4>&) { return {}; }
inline std::vector<Pt> engine_winding(const Rect&, int, I64, I64) { return {}; }
inline std::pair<I64, I64> engine_catacomb(const Map&, I64, I64, I64, I64) { return {}; }
inline std::vector<std::string> engine_grid(const Grid&) { return {}; }
inline std::string index_problem(const std::string&) { return "not integrated"; }
inline std::string index_code(const std::string&) { return "not integrated"; }
inline std::string report_problem(const std::string&) { return "not integrated"; }
inline std::string verify_problem(const std::string&) { return "not integrated"; }
inline bool idx_has_structures(const std::string&) { return false; }
inline I64 idx_site_role(const std::string&, I64) { return 0; }
inline I64 idx_structure_of_site(const std::string&, I64) { return 0; }
inline I64 idx_hold_of(const std::string&, I64) { return 0; }
inline std::vector<I64> idx_children(const std::string&, I64) { return {}; }
inline std::vector<I64> idx_at_cell(const std::string&, I64, I64) { return {}; }
inline I64 idx_room_count(const std::string&, I64) { return 0; }
inline I64 idx_main_levels(const std::string&, I64) { return 0; }
inline I64 idx_tree_link(const std::string&, I64, I64) { return 0; }
inline bool idx_level_rough(const std::string&, I64, I64) { return false; }
inline std::vector<I64> idx_burrows(const std::string&, I64) { return {}; }
inline Pt idx_entrance_metres(const std::string&, I64) { return {}; }
inline I64 idx_occupant_room(const std::string&, I64) { return 0; }
inline I64 idx_goal_room(const std::string&, I64) { return 0; }
inline bool idx_digs(const std::string&, I64, I64) { return false; }
inline std::string structure_text_of(const std::string&, I64) { return ""; }
inline std::string word(const std::string&, int) { return ""; }
inline std::optional<Picture> engine_render(const std::string&, I64, int, int) { return std::nullopt; }
inline std::string world_report(const std::string&) { return ""; }
}  // namespace p609api
#endif

// Every test case that needs the 0.59.0 stage starts with this: before integration it returns (a MESSAGE, no check).
#define P609_REQUIRE_INTEGRATED()                                                                       \
    do {                                                                                                \
        if (!p609api::live()) {                                                                         \
            MESSAGE("P6-09 not integrated (define UNMAPPED_P609_API, generator 0.60.0): case not run"); \
            return;                                                                                     \
        }                                                                                               \
    } while (false)
