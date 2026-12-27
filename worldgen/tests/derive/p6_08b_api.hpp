#pragma once

// The one place of the P6-08b tests' worlds and integration seams (docs/specs/p6-08b-richer-race-kits.md r1, part [B])
// and the switch that turns the cases needing the 0.55.0 stage on.
//
// The P6-08b tests are written from the spec before the implementation (on 0.54.0). Every name the spec adds (16) goes
// through p6_08b_api_impl.hpp, the only file that names the engineer's new functions; p6_08b_checks.hpp (p608b_f), the
// port of the reference's new primitives, needs no new API and runs now. The P6-08 seams of p6_08_api.hpp (tuning_of,
// kits_of, data_messages, meta_tuning, index_problem) are reused unchanged.
//
// INTEGRATION (also in docs/reviews/p6-08b-tests-notes.md):
//   1. the shipped data of 12 and 13 (the reference's values: `--055 vectors` prints the kit civic blobs) and the fixture
//      roots worldgen/tests/data/plans/p608b-* (written by `p6_08_plans_reference.py --055 fixtures`; each holds the
//      whole derive.plans and plan_kit files, and p608b-054 omits every new field);
//   2. bind every function of p6_08b_api_impl.hpp to the real API (each name the spec does not spell exactly is marked
//      GUESS there); adapt that file only;
//   3. define UNMAPPED_P608B_API (the commented line below, and the same switch in cli_plans_p608b_test.cpp);
//   4. the P6-08 tests' switch (p6_08_api.hpp `live()`, cli_plans_test.cpp) asks for 0.54.0: move it to 0.55.0 and
//      re-record the shipped lines of p6-08-plans.txt by the reference (25.3), or retire the P6-08 cases this stage
//      supersedes (notes, "What integration must do").
// Until then INTEGRATED is false and every case that needs 0.55.0 starts with P608B_REQUIRE_INTEGRATED(), which returns
// with a MESSAGE; the cases that check the port against the golden file and the fixture files run either way.

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "p6_08_api.hpp"
#include "p6_08b_checks.hpp"
#include "worldgen/derive/plans.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P608B_API 1

namespace p608bapi {

namespace wd = worldgen::data;
using p608_f::I64;
using p608_f::Pt;
using p608_f::Tuning;

inline constexpr const char* GENERATOR_SPEC = "0.63.0";   // P6-09b (P6-09a: 0.61.0)   // P6-09a (P6-09d: 0.60.0)   // P6-09d (P6-09: 0.59.0)   // P6-09 (P6-08d: 0.58.0)   // P6-08d (P6-08a: 0.57.0)   // P6-08a (P6-08c: 0.56.0)   // P6-08c integration: the P6-08b cases run on the 0.56.0 stage

#if defined(UNMAPPED_P608B_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
inline bool engine_is_055() { return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC); }
inline bool live() { return INTEGRATED && engine_is_055(); }
inline bool retired_056() { return worldgen::GENERATOR_VERSION != std::string_view("0.55.0"); }   // P6-08c integration

// --- Fixtures (25.4) ---------------------------------------------------------------------------------------------------
inline const std::vector<std::string>& fixtures() {
    static const std::vector<std::string> f = {"small", "054", "frontage-off", "floor", "sliver"};
    return f;
}
inline std::string fixture_root(const std::string& fx) { return p608_f::fixture_dir("p608b-" + fx); }

// The new fields (12, 13): the names a 0.54.0 data root lacks.
inline const std::vector<std::string>& new_tuning_fields() {
    static const std::vector<std::string> n = {
        "frontage",       "front_m",        "front_step_m",        "access_max_m",     "square_floor_hamlet", "square_floor_village",
        "square_floor_town", "square_floor_city", "square_floor_fortress", "civic_hamlet", "civic_village",       "civic_town",
        "civic_city",     "civic_fortress", "market_m",            "hall_m",           "inn_m",               "well_m",
        "smithy_m",       "granary_m",      "wayshrine_m",         "sliver_permille",  "centre_step_m",       "centre_max_m",
        "gate_shore_m",   "lot_run_max"};
    return n;
}
inline const std::vector<std::string>& new_kit_fields() {
    static const std::vector<std::string> n = {"lot_w", "lot_d", "civic_1", "civic_2", "civic_3", "civic_4", "civic_5", "civic_6", "tunnel"};
    return n;
}

// A content set with the named fields of definition <id> of data kind <kind> removed (13: an absent optional field gives
// the earlier rule).
inline std::int64_t absent_value(const std::string& kind, const std::string& name) {
    const auto pick = [&name](const auto& fields) -> std::int64_t {
        for (const auto& f : fields) {
            if (f.name == name) return f.absent;
        }
        FAIL("no field " << name);
        return 0;
    };
    return kind == "derive" ? pick(worldgen::derive::plans_fields()) : pick(worldgen::derive::plan_kit_fields());
}

inline wd::ContentSet without_fields(const wd::ContentSet& base, const std::string& kind, const std::string& id, const std::vector<std::string>& names) {
    wd::ContentSet c = base;
    const std::set<std::string> drop(names.begin(), names.end());
    std::size_t found = 0;
    for (wd::KindContent& k : c.kinds) {
        if (k.kind != kind) continue;
        for (wd::Definition& def : k.definitions) {
            if (def.id != id) continue;
            ++found;
            wd::Record r;
            for (std::size_t i = 0; i < def.record.size(); ++i) {
                const std::string name(def.record.name_at(i));
                if (drop.count(name) == 0U) {
                    r.add(name, def.record.value_at(i));
                } else {
                    // integration: a parsed record holds an absent optional field at its absent value (P6-08b 12;
                    // data loader), so dropping the field means writing that value, not removing the name
                    r.add(name, wd::Value::integer(absent_value(kind, name)));
                }
            }
            def.record = std::move(r);
        }
    }
    REQUIRE_MESSAGE(found == 1U, kind << "." << id << " is not in the data");
    return c;
}

// The port's tuning and kits of a fixture, read from its files (the whole derive.plans and plan_kit records; 054 lacks the
// new fields, which take their absent values).
inline Tuning fixture_tuning(const std::string& fx) { return p608_f::read_ints(fixture_root(fx) + "/derive/plans.toml"); }
inline std::map<std::string, p608_f::Kit> fixture_kits(const std::string& fx) {
    std::map<std::string, p608_f::Kit> kits;
    for (const std::string& key : p608_f::race_keys()) kits[key] = p608_f::read_ints(fixture_root(fx) + "/plan_kits/" + key + ".toml");
    return kits;
}

// 25.4: the fixture applied to the shipped content (plans-small is the shipped content; plans-054 drops the new fields;
// the others replace fields by the fixture's values). "ferry": P6-08's ferry root. Before integration the data has no
// new fields, so each is its base content.
inline const wd::ContentSet& plans_content(const std::string& fx) {
    static std::map<std::string, wd::ContentSet> cache;
    const auto it = cache.find(fx);
    if (it != cache.end()) return it->second;
    wd::ContentSet c = fx == "ferry" ? p608api::plans_content("ferry") : p608api::shipped();
    if (INTEGRATED && fx == "054") {
        c = without_fields(c, "derive", "plans", new_tuning_fields());
        for (const std::string& key : p608_f::race_keys()) c = without_fields(c, "plan_kit", key, new_kit_fields());
    } else if (INTEGRATED && fx != "small" && fx != "ferry") {
        c = p608api::with_fields(c, "derive", "plans", fixture_tuning(fx));
        for (const auto& [key, k] : fixture_kits(fx)) c = p608api::with_fields(c, "plan_kit", key, k);
    }
    return cache.emplace(fx, std::move(c)).first->second;
}
inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag, std::uint32_t threads = 1) {
    return p602api::generated(seed, size, content, "p608b-" + tag, threads);
}

// --- Integration: the functions p6_08b_api_impl.hpp defines ----------------------------------------------------------------
//
// engine_fill, engine_within, engine_fronts_line, engine_fronts_square: plan_fill, plan_within, plan_fronts_line,
//   plan_fronts_square of worldgen/derive/plans.hpp (16).
// engine_end_year: plans_end_year on a world file's meta (9 A4).
// engine_split_closed_one_sample: split_runs on a closed line with one sample (9 A2): true when it comes back unchanged.
// engine_lot_quads: lot_quads of a lot row (16), each lot as four corners.
// index_lots, index_tunnel_of, index_fronts: PlanIndex::lots, tunnel_of (the seq of the tunnel, 0 for none), fronts.
// decay_style: plan_decay_style(decay) as {fill16, plot16, wall_mod, wall_keep_lt, street_dotted, streets, plots_filled}.
// part_words: plan_part_word(kind) for 1 to 12; use_words: plan_use_word(kind 5, use 6) and (7, 17 .. 23).
// legend_labels: the labels of plan_legend and plan_plot_legend, in order.
// engine_grid_lines: the engine's fact lines of a hand grid of data/plans/grids-p608b.txt (nullopt while no seam).
inline I64 engine_fill(Pt C, const std::vector<Pt>& V, I64 R);
inline bool engine_within(Pt P, Pt A, Pt B, I64 n);
inline bool engine_fronts_line(const std::vector<Pt>& quad, const std::vector<Pt>& samples, I64 width, I64 front_m);
inline bool engine_fronts_square(const std::vector<Pt>& quad, const std::vector<Pt>& square, I64 front_m);
inline std::optional<I64> engine_end_year(const std::string& path);
inline bool engine_split_closed_one_sample();
inline std::vector<std::vector<Pt>> engine_lot_quads(const std::vector<Pt>& row, I64 n);
inline I64 index_lots(const std::string& path, I64 plan);
inline I64 index_tunnel_of(const std::string& path, I64 plan, I64 seq);
inline bool index_fronts(const std::string& path, I64 plan, I64 seq);
inline std::vector<I64> decay_style(int decay);
inline std::vector<std::string> part_words();
inline std::vector<std::string> use_words();
inline std::vector<std::string> legend_labels();
inline std::optional<std::vector<std::string>> engine_grid_lines(const std::string& grid);

}  // namespace p608bapi

#if defined(UNMAPPED_P608B_API)
#include "p6_08b_api_impl.hpp"
#else
namespace p608bapi {
// Stubs until integration (never called by a check: every caller starts with P608B_REQUIRE_INTEGRATED()).
inline I64 engine_fill(Pt, const std::vector<Pt>&, I64) { return -1; }
inline bool engine_within(Pt, Pt, Pt, I64) { return false; }
inline bool engine_fronts_line(const std::vector<Pt>&, const std::vector<Pt>&, I64, I64) { return false; }
inline bool engine_fronts_square(const std::vector<Pt>&, const std::vector<Pt>&, I64) { return false; }
inline std::optional<I64> engine_end_year(const std::string&) { return std::nullopt; }
inline bool engine_split_closed_one_sample() { return false; }
inline std::vector<std::vector<Pt>> engine_lot_quads(const std::vector<Pt>&, I64) { return {}; }
inline I64 index_lots(const std::string&, I64) { return -1; }
inline I64 index_tunnel_of(const std::string&, I64, I64) { return -1; }
inline bool index_fronts(const std::string&, I64, I64) { return false; }
inline std::vector<I64> decay_style(int) { return {}; }
inline std::vector<std::string> part_words() { return {}; }
inline std::vector<std::string> use_words() { return {}; }
inline std::vector<std::string> legend_labels() { return {}; }
inline std::optional<std::vector<std::string>> engine_grid_lines(const std::string&) { return std::nullopt; }
}  // namespace p608bapi
#endif

// P6-08c integration: the cases that hold the 0.55.0 shipped data, schema 31, report v14, the P6-08b reader texts, the
// P6-08b golden worlds or the scans of invariants 1 to 15 under the 0.55.0 rules are superseded at 0.56.0 by the P6-08c
// tests (plans-055 holds the plans that do not move, L-C7; the P6-08c scans run invariants 1 to 26) and are retired.
#define P608B_RETIRED_AT_056()                                                       \
    do {                                                                             \
        if (p608bapi::retired_056()) {                                               \
            MESSAGE("P6-08b case superseded at 0.56.0 by the P6-08c tests: not run"); \
            return;                                                                  \
        }                                                                            \
    } while (false)

// Every test case that needs the 0.56.0 stage starts with this: before integration it returns (a MESSAGE, no check).
#define P608B_REQUIRE_INTEGRATED()                                                                          \
    do {                                                                                                    \
        if (!p608bapi::live()) {                                                                            \
            MESSAGE("P6-08b not integrated (define UNMAPPED_P608B_API, generator 0.55.0): case not run");  \
            return;                                                                                         \
        }                                                                                                   \
    } while (false)
