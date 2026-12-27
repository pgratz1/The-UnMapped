#pragma once

// The one place of the P6-04a tests' names and values (docs/specs/p6-04a-dungeon-prizes.md r1, lead rulings L-P1 to
// L-P5) and the switch that turns the cases needing the 0.48.0 stage on.
//
// The P6-04a tests are written from the spec before the implementation (on 0.47.0). Every name the spec adds goes
// through this header or through p6_04a_api_impl.hpp, which is the only file that calls new library API:
//   - here: the generated worlds (tags `p604a-*`), the content sets (prizes-small, 20.4) and the integration seams;
//   - p6_04a_checks.hpp: the stored-table checks and the golden readers (p604a_f), which need no new API and run now.
//
// INTEGRATION: what the implementation must provide (also in docs/reviews/p6-04a-tests-notes.md):
//   1. game/data/derive/prizes.toml (10) and its copies in the fixture roots that carry derive/sites.toml;
//      worldgen/tests/data/prizes/derive/prizes.toml already holds 20.4's values (the reference wrote it);
//   2. the functions of p6_04a_api_impl.hpp compile against the real API (each library name there is a guess, marked
//      GUESS); adapt that file only;
//   3. engine_grid_lines (below): the stage's results on a hand-made grid of worldgen/tests/data/prizes/grids.txt in
//      the reference's line format (`p6_04a_prizes_reference.py` grid_result_lines), assembled from the library's pure
//      functions (tenant_of, lesser_prizes_of, ...) or a whole-stage function on in-memory inputs. Until it exists it
//      returns nullopt and the unit test checks the golden's grid lines against the hand-worked expects only.
// Then define UNMAPPED_P604A_API (the commented line below, and the same switch in cli_prizes_test.cpp). Until then
// INTEGRATED is false and every case that needs 0.48.0 starts with P604A_REQUIRE_INTEGRATED(), which returns with a
// MESSAGE; the cases that check the golden files, the grids and the identity golden run either way.

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <doctest/doctest.h>

#include "p6_04_api.hpp"
#include "p6_04a_checks.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P604A_API 1
// ROUND 2 (lead rulings of 2026-12-15: L-P10 floor item, L-P11 neighbouring lairs, the fields lure_neighbours and
// floor_item, the meta keys prizes.lure_neighbours, prizes.floor_item and prizes.floor_applied, the report line
// floor_item). The cases that need the round-2 engine start with P604A_REQUIRE_R2(); p6_04a_api_impl.hpp reads the two
// PrizesTuning members and fills SitesInput's region_border rows only with this switch. INTEGRATION: define it when
// the round-2 engine is merged (adapt the names marked GUESS-R2 in p6_04a_api_impl.hpp).
#define UNMAPPED_P604A_R2 1

namespace p604aapi {

namespace wd = worldgen::data;
using p604a_f::I64;

inline constexpr const char* GENERATOR_SPEC = "0.48.0";   // L-P1

#if defined(UNMAPPED_P604A_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
inline bool engine_is_048() {   // P6-06 (0.49.0) changes no table of P6-04a
    return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC) || worldgen::GENERATOR_VERSION == std::string_view("0.49.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.50.0") || worldgen::GENERATOR_VERSION == std::string_view("0.51.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.55.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.56.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.57.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.58.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.59.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.60.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.61.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.63.0") || worldgen::GENERATOR_VERSION == std::string_view("0.63.0"))))))))));
}
inline bool live() { return INTEGRATED && engine_is_048(); }
#if defined(UNMAPPED_P604A_R2)
inline constexpr bool ROUND2 = true;
#else
inline constexpr bool ROUND2 = false;
#endif
inline bool r2_live() { return live() && ROUND2; }
// The grids of grids.txt that need the round-2 rules (their engine lines differ from the round-1 engine's).
inline bool round2_grid(const std::string& name) { return name.rfind("neighbours", 0) == 0 || name.rfind("floor", 0) == 0; }

// --- Worlds -----------------------------------------------------------------------------------------------------------
inline const wd::ContentSet& shipped() { return p604api::shipped(); }
inline const wd::ContentSet& sea_content() { return p604api::sea_content(); }
// A content set with derive.prizes fields replaced (every edited field must exist in the data: integration only).
inline wd::ContentSet with_prizes(const wd::ContentSet& base, const std::map<std::string, std::int64_t>& edits) {
    wd::ContentSet c = base;
    std::size_t used = 0;
    for (wd::KindContent& k : c.kinds) {
        if (k.kind != "derive") continue;
        for (wd::Definition& def : k.definitions) {
            if (def.id != "prizes") continue;
            wd::Record r;
            for (std::size_t i = 0; i < def.record.size(); ++i) {
                const auto it = edits.find(def.record.name_at(i));
                used += it != edits.end() ? 1U : 0U;
                r.add(def.record.name_at(i), it != edits.end() ? wd::Value::integer(it->second) : def.record.value_at(i));
            }
            def.record = std::move(r);
        }
    }
    REQUIRE_MESSAGE(used == edits.size(), "derive.prizes: an edited field is not in the data");
    return c;
}
// prizes-small (20.4): sites-small with the fixture's derive.prizes. Before integration the data has no
// derive.prizes, so it is sites-small itself (the same history, L-P4).
inline const wd::ContentSet& prizes_small() {
    static const wd::ContentSet c = [] {
        if (!INTEGRATED) return p604api::sites_small();
        std::map<std::string, std::int64_t> edits;
        for (const auto& [k, v] : p604a_f::read_tuning_file(p604a_f::fixture_tuning_path())) edits[k] = v;
        // Round 2: the fixture gains no field, so its round-2 fields are absent = 0 (the earlier rule), not the
        // shipped values of the base content (edited only once the data holds them)
        if (ROUND2) {
            for (const auto& [k, v] : p604a_f::absent_fields()) edits.emplace(k, v);
        }
        // P6-07b 7.1, 14.4: prizes-small keeps the 0.51.0 rules, the ten floor fields absent = 0
        for (const char* n : {"floor_findables", "floor_guard", "floor_realm_of_record", "floor_relic_weight", "floor_staff_weight",
                              "floor_regalia_weight", "floor_quality", "floor_raid_dead", "floor_raid_count", "floor_last_resort"})
            edits.emplace(n, 0);
        return with_prizes(p604api::sites_small(), edits);
    }();
    return c;
}
inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                             std::uint32_t threads = 1) {
    return p602api::generated(seed, size, content, "p604a-" + tag, threads);
}
inline std::string generated_until(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                                   const std::string& until) {
    return p511api::generated(seed, size, content, "p604a-" + tag, 1, until);
}

// --- Integration: the functions p6_04a_api_impl.hpp defines ------------------------------------------------------------
//
// prizes_tuning: derive.prizes of a content set (before integration: the spec's shipped values of 10).
// engine_default_tuning: PrizesTuning{} as a map of 10's fields.
// index_prizes: SiteIndex::prizes() of a world file (13), as rows of 12.1's column order.
// index_prizes_of: SiteIndex::prizes_of(site) as ids; index_prize: prize(id) (nullopt for null);
// index_dungeon_of_artifact: dungeon_of_artifact(a).
// index_from_rows_prizes: SiteIndex::from_rows with prizes (the new overload) on the given rows; prizes_of(site) ids.
// index_from_rows_old_prizes: the old overload; prizes().size() (0).
// word_*: prize_kind_word, item_class_word, quality_word, cache_word (13).
// engine_glyph_den: marker_glyph({33}) as rows of `.`, `F` (fill) and `K` (ink); empty on FatalError.
// engine_grid_lines: see INTEGRATION item 3.
inline p604a_f::Tuning prizes_tuning(const wd::ContentSet& content);
inline p604a_f::Tuning engine_default_tuning();
inline std::vector<p604a_f::PRow> index_prizes(const std::string& path);
inline std::vector<I64> index_prizes_of(const std::string& path, I64 site);
inline std::optional<p604a_f::PRow> index_prize(const std::string& path, I64 id);
inline I64 index_dungeon_of_artifact(const std::string& path, I64 artifact);
inline std::vector<I64> index_from_rows_prizes(const std::vector<p604a_f::PRow>& prizes, I64 site);
inline std::size_t index_from_rows_old_prizes();
inline std::string word_prize_kind(int kind);
inline std::string word_item_class(int c);
inline std::string word_quality(int q);
inline std::string word_cache(int k);
inline std::vector<std::string> engine_glyph_den();
inline std::optional<std::vector<std::string>> engine_grid_lines(const std::string& grid);
inline const std::vector<std::string>& grid_engine_heads();

}  // namespace p604aapi

#if defined(UNMAPPED_P604A_API)
#include "p6_04a_api_impl.hpp"
#else
namespace p604aapi {
// Stubs until integration (never called by a check: every caller starts with P604A_REQUIRE_INTEGRATED()).
inline p604a_f::Tuning prizes_tuning(const wd::ContentSet&) { return p604a_f::shipped_tuning(); }
inline p604a_f::Tuning engine_default_tuning() { return {}; }
inline std::vector<p604a_f::PRow> index_prizes(const std::string&) { return {}; }
inline std::vector<I64> index_prizes_of(const std::string&, I64) { return {}; }
inline std::optional<p604a_f::PRow> index_prize(const std::string&, I64) { return std::nullopt; }
inline I64 index_dungeon_of_artifact(const std::string&, I64) { return -1; }
inline std::vector<I64> index_from_rows_prizes(const std::vector<p604a_f::PRow>&, I64) { return {}; }
inline std::size_t index_from_rows_old_prizes() { return 99; }
inline std::string word_prize_kind(int) { return ""; }
inline std::string word_item_class(int) { return ""; }
inline std::string word_quality(int) { return ""; }
inline std::string word_cache(int) { return ""; }
inline std::vector<std::string> engine_glyph_den() { return {}; }
inline std::optional<std::vector<std::string>> engine_grid_lines(const std::string&) { return std::nullopt; }
inline const std::vector<std::string>& grid_engine_heads() { static const std::vector<std::string> h; return h; }
}  // namespace p604aapi
#endif

// Every test case that needs the 0.48.0 stage starts with this: before integration it returns (a MESSAGE, no check).
#define P604A_REQUIRE_INTEGRATED()                                                                       \
    do {                                                                                                 \
        if (!p604aapi::live()) {                                                                         \
            MESSAGE("P6-04a not integrated (define UNMAPPED_P604A_API, generator 0.48.0): case not run"); \
            return;                                                                                      \
        }                                                                                                \
    } while (false)
// Every test case that needs the round-2 engine (L-P10, L-P11) starts with this.
#define P604A_REQUIRE_R2()                                                                             \
    do {                                                                                               \
        if (!p604aapi::r2_live()) {                                                                    \
            MESSAGE("P6-04a round 2 not integrated (define UNMAPPED_P604A_R2): case not run");         \
            return;                                                                                    \
        }                                                                                              \
    } while (false)
