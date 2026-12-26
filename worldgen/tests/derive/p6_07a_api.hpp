#pragma once

// The one place of the P6-07a tests' worlds and integration seams (docs/specs/p6-07a-rock-character.md r1) and the switch
// that turns the cases needing the 0.53.0 stage on.
//
// The P6-07a tests are written from the spec before the implementation (on 0.52.0). Every name the spec adds goes through
// p6_07a_api_impl.hpp, the only file that names the engineer's headers and functions; p6_07a_checks.hpp (p607a_f), the
// port of the reference, needs no new API and runs now.
//
// INTEGRATION (also in docs/reviews/p6-07a-tests-notes.md):
//   1. game/data/derive/rock.toml (8) and its copies in the test data roots that carry the kind `derive`; the fixture
//      files under worldgen/tests/data/rock/ are the test writer's (written by `p6_07a_rock_reference.py fixtures`);
//   2. bind every function of p6_07a_api_impl.hpp to the real API (each library name there that the spec does not spell
//      is marked GUESS); adapt that file only;
//   3. define UNMAPPED_P607A_API (the commented line below, and the same switch in cli_rock_test.cpp).
// Until then INTEGRATED is false and every case that needs 0.53.0 starts with P607A_REQUIRE_INTEGRATED(), which returns
// with a MESSAGE; the cases that check the port against the golden file, the hand grids and the fixture files run either
// way (on 0.52.0 worlds, whose layers elevation, water and ore are the stage's exact input).

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "p6_07a_checks.hpp"
#include "p6_07b_api.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P607A_API 1

namespace p607aapi {

namespace wd = worldgen::data;
using p607a_f::I64;
using p607a_f::Tuning;

inline constexpr const char* GENERATOR_SPEC = "0.62.0";   // P6-09b (P6-09a: 0.61.0)   // P6-09a (P6-09d: 0.60.0)   // P6-09d (P6-09: 0.59.0)   // P6-09 (P6-08d: 0.58.0)   // P6-08d (P6-08a: 0.57.0)   // P6-08a (P6-08c: 0.56.0)   // P6-08c (P6-08b: 0.55.0)

#if defined(UNMAPPED_P607A_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
inline bool engine_is_053() { return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC); }
inline bool live() { return INTEGRATED && engine_is_053(); }

// --- Worlds -------------------------------------------------------------------------------------------------------------
inline const wd::ContentSet& shipped() { return p607bapi::shipped(); }
inline p607bapi::Fields fixture_fields(const std::string& name) { return p607a_f::read_fields(p607a_f::fixture_path(name)); }
// 18.4 rock-small, rock-plain, rock-forced: the shipped content with derive.rock from the fixture file. Before integration
// the data has no derive.rock, so each is the shipped content itself (the port applies the fixture tuning).
inline const wd::ContentSet& rock_content(const std::string& name) {
    static std::map<std::string, wd::ContentSet> cache;
    const auto it = cache.find(name);
    if (it != cache.end()) return it->second;
    wd::ContentSet c = INTEGRATED ? p607bapi::set_fields(shipped(), "rock", fixture_fields(name)) : shipped();
    return cache.emplace(name, std::move(c)).first->second;
}
inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                             std::uint32_t threads = 1) {
    return p602api::generated(seed, size, content, "p607a-" + tag, threads);
}
// generate --until <until> (3: `--until hooks` skips the stage rock).
inline std::string generated_until(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                                   const std::string& until) {
    return p511api::generated(seed, size, content, "p607a-" + tag, 1, until);
}

// --- Integration: the functions p6_07a_api_impl.hpp defines ---------------------------------------------------------------
//
// rock_tuning: derive.rock of a content set as the port's tuning; engine_default_tuning: RockTuning{} (8).
// data_messages: the loader's and the data check's messages for a data root (8).
// engine_lattice, engine_warp, engine_site, engine_field_district, engine_layer, engine_mid_rank, engine_pick: the pure
//   functions of worldgen/derive/rock.hpp (10) on the port's inputs.
// engine_meta_tuning: rock_tuning_from_meta on a world file (nullopt when it refuses).
// index_*: RockIndex (10) on a world file, loaded once per file state; index_problem is load's first error.
// rows_at_cell: RockIndex::from_rows (the test seam) then at_cell; -1 for nullptr.
// word_character, word_type, district_text: rock_character_word, rock_type_word, rock_district_text.
// engine_composite: render of Composite::rock (by_type false) or Composite::rock_type through the library on a world file;
//   nullopt when unavailable. composite_names: the composite_name of every member of ALL_COMPOSITES.
inline Tuning rock_tuning(const wd::ContentSet& content);
inline Tuning engine_default_tuning();
inline std::vector<std::string> data_messages(const std::string& root);
inline I64 engine_lattice(I64 n);
inline I64 engine_warp(std::uint64_t seed, int f, I64 X, I64 Y);
inline std::pair<I64, I64> engine_site(std::uint64_t seed, I64 i, I64 j);
inline I64 engine_field_district(std::uint64_t seed, I64 n, I64 X, I64 Y);
inline std::vector<I64> engine_layer(std::uint64_t seed, I64 n);
inline I64 engine_mid_rank(const std::vector<I64>& values, I64 v);
inline I64 engine_pick(const std::vector<I64>& w, std::uint64_t h);
inline std::optional<Tuning> engine_meta_tuning(const std::string& path);
inline std::string index_problem(const std::string& path);
inline bool index_has_rock(const std::string& path);
inline I64 index_lattice(const std::string& path);
inline std::vector<p607a_f::Row> index_rows(const std::string& path);
inline std::vector<I64> index_layer(const std::string& path);
inline I64 index_at_cell(const std::string& path, I64 x, I64 y);
inline I64 index_row_id(const std::string& path, I64 id);   // row(id)->id, -1 for nullptr
inline I64 rows_at_cell(const std::vector<p607a_f::Row>& rows, const std::vector<I64>& layer, I64 n, I64 x, I64 y);
inline std::string word_character(int c);
inline std::string word_type(int t);
inline std::string district_text(const p607a_f::Row& r);
inline std::optional<std::vector<std::uint8_t>> engine_composite(const std::string& path, bool by_type, std::uint32_t scale);
inline std::vector<std::string> composite_names();

}  // namespace p607aapi

#if defined(UNMAPPED_P607A_API)
#include "p6_07a_api_impl.hpp"
#else
namespace p607aapi {
// Stubs until integration (never called by a check: every caller starts with P607A_REQUIRE_INTEGRATED()).
inline Tuning rock_tuning(const wd::ContentSet&) { return p607a_f::shipped_tuning(); }
inline Tuning engine_default_tuning() { return {}; }
inline std::vector<std::string> data_messages(const std::string&) { return {}; }
inline I64 engine_lattice(I64) { return -1; }
inline I64 engine_warp(std::uint64_t, int, I64, I64) { return -1; }
inline std::pair<I64, I64> engine_site(std::uint64_t, I64, I64) { return {-1, -1}; }
inline I64 engine_field_district(std::uint64_t, I64, I64, I64) { return -1; }
inline std::vector<I64> engine_layer(std::uint64_t, I64) { return {}; }
inline I64 engine_mid_rank(const std::vector<I64>&, I64) { return -1; }
inline I64 engine_pick(const std::vector<I64>&, std::uint64_t) { return -1; }
inline std::optional<Tuning> engine_meta_tuning(const std::string&) { return std::nullopt; }
inline std::string index_problem(const std::string&) { return "not integrated"; }
inline bool index_has_rock(const std::string&) { return false; }
inline I64 index_lattice(const std::string&) { return -1; }
inline std::vector<p607a_f::Row> index_rows(const std::string&) { return {}; }
inline std::vector<I64> index_layer(const std::string&) { return {}; }
inline I64 index_at_cell(const std::string&, I64, I64) { return -1; }
inline I64 index_row_id(const std::string&, I64) { return -1; }
inline I64 rows_at_cell(const std::vector<p607a_f::Row>&, const std::vector<I64>&, I64, I64, I64) { return -1; }
inline std::string word_character(int) { return ""; }
inline std::string word_type(int) { return ""; }
inline std::string district_text(const p607a_f::Row&) { return ""; }
inline std::optional<std::vector<std::uint8_t>> engine_composite(const std::string&, bool, std::uint32_t) { return std::nullopt; }
inline std::vector<std::string> composite_names() { return {}; }
}  // namespace p607aapi
#endif

// Every test case that needs the 0.53.0 stage starts with this: before integration it returns (a MESSAGE, no check).
#define P607A_REQUIRE_INTEGRATED()                                                                         \
    do {                                                                                                   \
        if (!p607aapi::live()) {                                                                           \
            MESSAGE("P6-07a not integrated (define UNMAPPED_P607A_API, generator 0.53.0): case not run"); \
            return;                                                                                        \
        }                                                                                                  \
    } while (false)
