#pragma once

// The one place of the P6-08a tests' names and values (docs/specs/p6-08a-creatures-of-place.md r2) and the switch that
// turns the cases needing the 0.57.0 stages on.
//
// The P6-08a tests are written from the spec before the implementation (on 0.56.0). Every name the spec adds goes
// through this header or through p6_08a_api_impl.hpp, which is the only file that names the engineer's headers and
// functions:
//   - here: the spec's constants (generator 0.57.0, schema 33, world report v16, 176 streams), the generated worlds
//     (tags `p608a-*`, through P6-04a's helpers), creatures-small (23.4) and the integration seams below;
//   - p6_08a_checks.hpp (p608a_f): the golden file, the table hash, cover, the stored-row checks; no new API.
//
// INTEGRATION (also in docs/reviews/p6-08a-tests-notes.md):
//   1. game/data/derive/moods.toml, creatures.toml and game/data/creatures/ (27 files, 11.1);
//   2. bind every function of p6_08a_api_impl.hpp to the real API (each library name there is a guess from the spec,
//      marked GUESS); adapt that file only;
//   3. define UNMAPPED_P608A_API (the commented line below, and the same switch in cli_creatures_p608a_test.cpp).
// Until then INTEGRATED is false and every case that needs 0.57.0 starts with P608A_REQUIRE_INTEGRATED(), which
// returns with a MESSAGE; the cases that check the golden file against the hand values and the fixture data run now.

// [r4] (lead ruling L-18 on Paul's P-4, 2026-12-21): the two friendly places of a world lie in different regions, the
// second T26 hook takes the nearest standing town other than the first's giver, and reader check CP10. Defined before
// the includes so that p6_08a_checks.hpp (t26_rows) sees it. The cases under this switch wait for the r4 engine; an r3
// engine fails them (docs/reviews/p6-08a-tests-notes.md, r4).
#define UNMAPPED_P608A_R4 1

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "../db_test_support.hpp"
#include "../p3_01_history_support.hpp"
#include "p6_04a_api.hpp"
#include "p6_08a_checks.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P608A_API 1
// [r2] INTEGRATION: define this once the r2 API is in (spec r2 sections 11, 14.3, 17.1); it binds the r2 seams of
// p6_08a_api_impl.hpp. Undefined, the r2 seams return nothing and the [r2] cases fail (docs/reviews/p6-08a-tests-notes.md, r2).
#define UNMAPPED_P608A_R2 1

namespace p608aapi {

namespace wd = worldgen::data;
using p608a_f::I64;

inline constexpr const char* GENERATOR_SPEC = "0.62.0";   // P6-09b (P6-09a: 0.61.0)   // P6-09a (P6-09d: 0.60.0)   // P6-09d (P6-09: 0.59.0)   // P6-09 (P6-08d: 0.58.0)   // P6-08d (P6-08a: 0.57.0)
inline constexpr I64 SCHEMA_SPEC = 37; /* P6-09a (L-A2): schema 36 */   // P6-09 17 (P6-08d: 34)   // P6-08d 11 (P6-08a: 33)                                     // 13.1
inline constexpr I64 STREAMS_SPEC = 176;                                   // 12
inline constexpr const char* REPORT_HEADER_SPEC = "# worldgen report v22";  // 17
inline constexpr I64 GLYPH_CREATURE = 34, GLYPH_FOCUS = 35;                // 18
inline constexpr I64 GLYPH_WARY = 36, GLYPH_FRIENDLY = 37;                 // 18 [r2]
inline constexpr I64 TEMPLATE_T26 = 26, TARGET_CREATURE_PLACE = 13;        // 12a [r2]

#if defined(UNMAPPED_P608A_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif

inline bool live() { return INTEGRATED && worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC); }

// --- Worlds -------------------------------------------------------------------------------------------------------------
inline const wd::ContentSet& shipped() { return p604aapi::shipped(); }
// roads-sea (P6-02 19.4): the shipped data with history.roads of worldgen/tests/data/roads/roads-sea.toml.
inline const wd::ContentSet& shipped_sea() { return p604aapi::sea_content(); }

// A content set with derive.<id> fields replaced (every edited field must exist in the data: integration only).
inline wd::ContentSet with_derive(const wd::ContentSet& base, const std::string& id, const std::map<std::string, I64>& edits) {
    wd::ContentSet c = base;
    std::size_t used = 0;
    for (wd::KindContent& k : c.kinds) {
        if (k.kind != "derive") continue;
        for (wd::Definition& def : k.definitions) {
            if (def.id != id) continue;
            wd::Record r;
            for (std::size_t i = 0; i < def.record.size(); ++i) {
                const auto it = edits.find(def.record.name_at(i));
                used += it != edits.end() ? 1U : 0U;
                r.add(def.record.name_at(i), it != edits.end() ? wd::Value::integer(it->second) : def.record.value_at(i));
            }
            def.record = std::move(r);
        }
    }
    REQUIRE_MESSAGE(used == edits.size(), "derive." << id << ": an edited field is not in the data");
    return c;
}

// The fixture's creature definitions (worldgen/tests/data/creatures/creatures/): the shipped data root copied to a
// per-process scratch root with its creatures/ replaced by the fixture's, loaded, and its creature kind taken.
inline wd::KindContent fixture_creatures() {
    namespace fs = std::filesystem;
    const fs::path root = fs::temp_directory_path() / ("unmapped-p608a-creatures-" + std::to_string(dbtest::process_id()));
    fs::remove_all(root);
    fs::copy(fs::path(p608a_f::source_path("game/data")), root, fs::copy_options::recursive);
    fs::remove_all(root / "creatures");   // GUESS: the data directory of the kind `creature` (spec 10)
    fs::copy(fs::path(p608a_f::source_path("worldgen/tests/data/creatures/creatures")), root / "creatures", fs::copy_options::recursive);
    const history_test::Load l = history_test::load_disk(root);
    REQUIRE_MESSAGE(l.ok(), history_test::dump(l));
    fs::remove_all(root);
    const wd::KindContent* k = l.content->find_kind("creature");
    REQUIRE(k != nullptr);
    return *k;
}

// creatures-small (23.4): prizes-small with the fixture's derive.moods, derive.creatures and six creature kinds (r2: three
// of them friendly, five with a heart rule) and the quest_hook file of T26. Before
// integration the data has none of them, so it is prizes-small itself (the stages' exact input).
inline const wd::ContentSet& creatures_small() {
    static const wd::ContentSet c = []() -> wd::ContentSet {
        if (!INTEGRATED) return p604aapi::prizes_small();
        wd::ContentSet s = with_derive(p604aapi::prizes_small(), "moods", p608a_f::read_ints(p608a_f::source_path("worldgen/tests/data/creatures/derive/moods.toml")));
        s = with_derive(s, "creatures", p608a_f::read_ints(p608a_f::source_path("worldgen/tests/data/creatures/derive/creatures.toml")));
        const wd::KindContent fixture = fixture_creatures();
        for (wd::KindContent& k : s.kinds) {
            if (k.kind == "creature") k = fixture;
        }
        return s;
    }();
    return c;
}

inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                             std::uint32_t threads = 1) {
    return p604aapi::generated(seed, size, content, "p608a-" + tag, threads);
}
// generate --until <until> (spec 3 [r2]: the order is ..., plans, moods, creatures, hooks; `plans` skips the three,
// `moods` skips creatures and hooks, `creatures` skips hooks).
inline std::string generated_until(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                                   const std::string& until) {
    return p511api::generated(seed, size, content, "p608a-" + tag, 1, until);
}

// --- Integration: the functions p6_08a_api_impl.hpp defines ---------------------------------------------------------------
//
// moods_tuning, creatures_tuning: derive.moods / derive.creatures of a content set, as maps of 11.2 and 11.3.
// default_moods, default_creatures: MoodsTuning{} and CreaturesTuning{} as maps (11.2: "MoodsTuning{} equals the file").
// meta_moods, meta_creatures: the tunings from a world file's meta (nullopt when the reader refuses).
// data_messages: the loader's and the data checks' messages for a data root (10.4).
// index_problem: the first error of LandMoodIndex::load then CreatureIndex::load ("" when both load).
// index_moods, index_mood_at, index_foci, index_of_cause: LandMoodIndex on a world file.
// index_places, index_of_site, index_occupant, index_why, index_kind_keys: CreatureIndex on a world file.
// engine_covers, engine_core_covers: mood_covers and mood_core_covers (14.1) over hand rows.
// word_*: the word functions of 14.1 and 14.2.
// report_block: the world report's [moods] and [creatures] lines of a world file (17).
// [r2] creatures_lines: the text of `report --creatures` (17.1) as lines; index_kind_quest: the stored quest code by
// kind key; index_why takes the r2 why text (14.3, with names).
using Place = std::array<I64, 14>;   // creature_place in DDL order
inline std::map<std::string, I64> moods_tuning(const wd::ContentSet& content);
inline std::map<std::string, I64> creatures_tuning(const wd::ContentSet& content);
inline std::map<std::string, I64> default_moods();
inline std::map<std::string, I64> default_creatures();
inline std::optional<std::map<std::string, I64>> meta_moods(const std::string& path);
inline std::optional<std::map<std::string, I64>> meta_creatures(const std::string& path);
inline std::vector<std::string> data_messages(const std::string& root);
inline std::string index_problem(const std::string& path);
inline std::vector<p608a_f::MoodRow> index_moods(const std::string& path);
inline std::vector<I64> index_mood_at(const std::string& path, std::int32_t x, std::int32_t y, I64 year);
inline std::vector<I64> index_foci(const std::string& path);
inline std::vector<I64> index_of_cause(const std::string& path, int source, I64 cause);
inline std::vector<Place> index_places(const std::string& path);
inline I64 index_of_site(const std::string& path, I64 site);
inline std::pair<int, I64> index_occupant(const std::string& path, I64 site);
inline std::string index_why(const std::string& path, I64 place);
inline std::vector<std::string> index_kind_keys(const std::string& path);
inline bool engine_covers(const p608a_f::MoodRow& m, std::int32_t x, std::int32_t y, const std::vector<I64>& region,
                          const std::vector<I64>& biome, const std::vector<I64>& woodland, std::int32_t n);
inline bool engine_core_covers(const p608a_f::MoodRow& m, std::int32_t x, std::int32_t y);
inline std::string word_mood(int v);
inline std::string word_source(int v);
inline std::string word_nature(int v);
inline std::string word_temper(int v);
inline std::string word_anchor(int v);
inline std::string word_role(int v);
inline std::vector<std::string> report_block(const std::string& path);
inline std::vector<std::string> creatures_lines(const std::string& path);
inline std::map<std::string, I64> index_kind_quest(const std::string& path);

}  // namespace p608aapi

#if defined(UNMAPPED_P608A_API)
#include "p6_08a_api_impl.hpp"
#else
namespace p608aapi {
// Stubs until integration (never called: every caller starts with P608A_REQUIRE_INTEGRATED()).
inline std::map<std::string, I64> moods_tuning(const wd::ContentSet&) { return {}; }
inline std::map<std::string, I64> creatures_tuning(const wd::ContentSet&) { return {}; }
inline std::map<std::string, I64> default_moods() { return {}; }
inline std::map<std::string, I64> default_creatures() { return {}; }
inline std::optional<std::map<std::string, I64>> meta_moods(const std::string&) { return std::nullopt; }
inline std::optional<std::map<std::string, I64>> meta_creatures(const std::string&) { return std::nullopt; }
inline std::vector<std::string> data_messages(const std::string&) { return {}; }
inline std::string index_problem(const std::string&) { return ""; }
inline std::vector<p608a_f::MoodRow> index_moods(const std::string&) { return {}; }
inline std::vector<I64> index_mood_at(const std::string&, std::int32_t, std::int32_t, I64) { return {}; }
inline std::vector<I64> index_foci(const std::string&) { return {}; }
inline std::vector<I64> index_of_cause(const std::string&, int, I64) { return {}; }
inline std::vector<Place> index_places(const std::string&) { return {}; }
inline I64 index_of_site(const std::string&, I64) { return 0; }
inline std::pair<int, I64> index_occupant(const std::string&, I64) { return {0, 0}; }
inline std::string index_why(const std::string&, I64) { return ""; }
inline std::vector<std::string> index_kind_keys(const std::string&) { return {}; }
inline bool engine_covers(const p608a_f::MoodRow&, std::int32_t, std::int32_t, const std::vector<I64>&, const std::vector<I64>&,
                          const std::vector<I64>&, std::int32_t) { return false; }
inline bool engine_core_covers(const p608a_f::MoodRow&, std::int32_t, std::int32_t) { return false; }
inline std::string word_mood(int) { return ""; }
inline std::string word_source(int) { return ""; }
inline std::string word_nature(int) { return ""; }
inline std::string word_temper(int) { return ""; }
inline std::string word_anchor(int) { return ""; }
inline std::string word_role(int) { return ""; }
inline std::vector<std::string> report_block(const std::string&) { return {}; }
inline std::vector<std::string> creatures_lines(const std::string&) { return {}; }
inline std::map<std::string, I64> index_kind_quest(const std::string&) { return {}; }
}  // namespace p608aapi
#endif

// Every test case that needs the 0.57.0 stages starts with this: before integration it returns (a MESSAGE, no check).
#define P608A_REQUIRE_INTEGRATED()                                                                        \
    do {                                                                                                  \
        if (!p608aapi::live()) {                                                                          \
            MESSAGE("P6-08a not integrated (define UNMAPPED_P608A_API, generator 0.57.0): case not run");  \
            return;                                                                                       \
        }                                                                                                 \
    } while (false)
