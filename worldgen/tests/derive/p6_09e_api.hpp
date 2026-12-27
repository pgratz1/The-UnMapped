#pragma once

// The one place of the P6-09e tests' worlds and integration seams (docs/specs/p6-09e-matter-sides.md r2) and the switch
// that turns the cases needing the 0.63.0 stage on.
//
// The P6-09e tests were written from the spec in part 1, with no build; part 2 compiled them against the engine of
// 0.63.0 (docs/reviews/p6-09e-tests-notes.md). Every name the stage adds to the library goes through
// p6_09e_api_impl.hpp; p6_09e_checks.hpp (p609e_f) needs none.
//
// INTEGRATION (part 2; also in docs/reviews/p6-09e-tests-notes.md):
//   1. write p6_09e_api_impl.hpp with the functions declared below (the grid world of a grid of grids-sides.txt is built
//      as p6_09b_api_impl.hpp builds one of grids.txt, with the added record fields listed at the head of
//      grids-sides.txt);
//   2. define UNMAPPED_P609E_API (the commented line below, and the same switch in cli_matter_p609e_test.cpp);
//   3. give p6_09b_checks.hpp and the 09b tests their pass for 0.63.0 (the re-recorded p6-09b-matter.txt).
// Until then INTEGRATED is false and every case that needs 0.63.0 starts with P609E_REQUIRE_INTEGRATED(), which returns
// with a MESSAGE; the cases that hold the golden file against the spec's constants and the grids' hand-worked lines
// against the golden run either way.

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "p6_09b_api.hpp"
#include "p6_09e_checks.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P609E_API 1

namespace p609eapi {

namespace wd = worldgen::data;
using p609e_f::I64;

#if defined(UNMAPPED_P609E_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
inline bool live() { return INTEGRATED && worldgen::GENERATOR_VERSION == std::string_view(p609e_f::VERSION); }

// --- Worlds -------------------------------------------------------------------------------------------------------------
// The real game/data (spec 24: new tests read chrono_test::shipped_061()).
inline const wd::ContentSet& shipped() { return chrono_test::shipped_061(); }
inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                             std::uint32_t threads = 1) {
    return p602api::generated(seed, size, content, "p609e-" + tag, threads);
}
inline std::string shipped_world(std::uint64_t seed, std::int64_t size, std::uint32_t threads = 1) {
    return generated(seed, size, shipped(),
                     "shipped-" + std::to_string(seed) + "-" + std::to_string(size) + (threads == 1U ? "" : "-t" + std::to_string(threads)),
                     threads);
}
// The shipped content with fields of derive.matter replaced (as p609bapi::with_matter).
inline wd::ContentSet with_matter(const std::map<std::string, std::int64_t>& edits) { return p609bapi::with_matter(edits); }

struct Index {
    std::string error;   // load's first error ("" when it loads)
    int code = 0;        // 0 none, 1 meta_value_invalid, 2 corrupt_layer, 3 any other
};

// --- Integration: the functions p6_09e_api_impl.hpp defines ---------------------------------------------------------------
//
// engine_counts: MATTER_KIND_COUNT, the number of matter_fields(), of matter_meta_keys() and of the stage's tables, as
//   (name, value) with the names `kinds`, `fields`, `meta_keys`, `tables`.
// engine_fields: matter_fields() as the golden's `field <name> <min> <max> <shipped>` lines (without the head word).
// engine_kind_data: the kind data of a content set as the golden's `kind` lines (without the head word).
// engine_opposed: every pair a <= b of wants 1 to 12 for which matter_opposed(a, b) holds, as `<a> <b>` (9.4, 17).
// words: the word lists of 17, each joined by '|', as (`actor`, list 0..14), (`place`, 0..8), (`stance`, 0..10),
//   (`want`, 0..12), (`reason`, 0..8), (`service`, 0..7), (`rumour`, 0..3).
// tuning_message: the first message of the data loader for a derive/matter.toml with the given text (14.2).
// engine_grid_lines: matter_candidates and derive_matters on a grid of grids-sides.txt, in the golden's line format
//   (the head of grids-sides.txt; `cand` lines cut after their score as in the 09b unit test; `candx`, `stance`,
//   `reason`, `side`, `ending`, `link`, `rumour`, `counts`, `counts2` whole). The `dark` lines carry the DARK step,
//   which the stage does not store: the engine gives them only when it exposes the step, else the test leaves them
//   out of the comparison (std::nullopt in `dark`).
// index: MatterIndex::load on a world file. index_lines: what the index gives for the new tables through its public
//   API (17), one line per row in the golden's `side`, `ending`, `link`, `rumour`, `stance`, `reason` forms, plus
//   `dark_side m<id> <side seq or 0>` from dark_side() and `heard_in m<id> <settlement> <rows>` for every settlement
//   with a rumour row from heard_in().
// world_report: the world report text; dossier: `report --matter` as (text, error message).
// co_leads (round 2, spec r3 17): MatterSide::co_leads of every side MatterIndex::load gives, as
//   (matter id, side seq) -> the actor seq of each co-lead in the order merged; a side without co-leads has no entry.
inline std::vector<std::pair<std::string, I64>> engine_counts();
inline std::vector<std::string> engine_fields();
inline std::vector<std::string> engine_kind_data(const wd::ContentSet& content);
inline std::vector<std::string> engine_opposed();
inline std::vector<std::pair<std::string, std::string>> words();
inline std::string tuning_message(const std::string& toml_text);
struct GridLines {
    std::vector<std::string> lines;
    bool dark = false;   // the `dark` lines are among them
};
inline std::optional<GridLines> engine_grid_lines(const std::string& grid);
inline Index index(const std::string& path);
inline std::vector<std::string> index_lines(const std::string& path);
inline std::string world_report(const std::string& path);
inline std::pair<std::string, std::string> dossier(const std::string& path);
inline std::map<std::pair<I64, I64>, std::vector<I64>> co_leads(const std::string& path);

}  // namespace p609eapi

#if defined(UNMAPPED_P609E_API)
#include "p6_09e_api_impl.hpp"
#else
namespace p609eapi {
// Stubs until integration (never called by a check: every caller starts with P609E_REQUIRE_INTEGRATED()).
inline std::vector<std::pair<std::string, I64>> engine_counts() { return {}; }
inline std::vector<std::string> engine_fields() { return {}; }
inline std::vector<std::string> engine_kind_data(const wd::ContentSet&) { return {}; }
inline std::vector<std::string> engine_opposed() { return {}; }
inline std::vector<std::pair<std::string, std::string>> words() { return {}; }
inline std::string tuning_message(const std::string&) { return "not integrated"; }
inline std::optional<GridLines> engine_grid_lines(const std::string&) { return std::nullopt; }
inline Index index(const std::string&) { return {"not integrated", 3}; }
inline std::vector<std::string> index_lines(const std::string&) { return {}; }
inline std::string world_report(const std::string&) { return ""; }
inline std::pair<std::string, std::string> dossier(const std::string&) { return {"", "not integrated"}; }
inline std::map<std::pair<I64, I64>, std::vector<I64>> co_leads(const std::string&) { return {}; }
}  // namespace p609eapi
#endif

// Every test case that needs the 0.63.0 stage starts with this: before integration it returns (a MESSAGE, no check).
#define P609E_REQUIRE_INTEGRATED()                                                                         \
    do {                                                                                                   \
        if (!p609eapi::live()) {                                                                           \
            MESSAGE("P6-09e not integrated (define UNMAPPED_P609E_API, generator 0.63.0): case not run"); \
            return;                                                                                        \
        }                                                                                                  \
    } while (false)
