#pragma once

// The one place of the P6-08 tests' worlds and integration seams (docs/specs/p6-08-settlement-plans.md r2) and the switch
// that turns the cases needing the 0.54.0 stage on.
//
// The P6-08 tests are written from the spec before the implementation (on 0.53.0). Every name the spec adds goes through
// p6_08_api_impl.hpp, the only file that names the engineer's headers and functions; p6_08_checks.hpp (p608_f), the port
// of the reference's primitives, needs no new API and runs now.
//
// INTEGRATION (also in docs/reviews/p6-08-tests-notes.md):
//   1. game/data/derive/plans.toml and game/data/plan_kits/<race>.toml (14, 15), and kits in every test data root that
//      carries races (the ferry root among them); the fixture files under worldgen/tests/data/plans/ are the test
//      writer's (written by `p6_08_plans_reference.py fixtures`): `<fx>/derive/plans.toml` holds only the edited fields,
//      `<fx>/plan_kits/<race>.toml` only the edited kit fields;
//   2. bind every function of p6_08_api_impl.hpp to the real API (each library name there that the spec does not spell
//      is marked GUESS); adapt that file only;
//   3. define UNMAPPED_P608A_API (the commented line below, and the same switch in cli_plans_test.cpp);
//   4. re-record the golden lines that read the rock type (`table site_plan`, `row`, the `reader` lines of PL7) if the
//      rock stage's speckle rule changed after 0.53.0: `python3 -B p6_08_plans_reference.py golden` on worlds of the
//      merged rock stage (notes, "Golden lines that read the rock").
// Until then INTEGRATED is false and every case that needs 0.54.0 starts with P608A_REQUIRE_INTEGRATED(), which returns
// with a MESSAGE; the cases that check the port against the golden file and the fixture files run either way.

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "p6_06a_api.hpp"
#include "p6_07b_api.hpp"
#include "p6_08_checks.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P608A_API 1

namespace p608api {

namespace wd = worldgen::data;
using p608_f::I64;
using p608_f::Tuning;

inline constexpr const char* GENERATOR_SPEC = "0.62.0";   // P6-09b (P6-09a: 0.61.0)   // P6-09a (P6-09d: 0.60.0)   // P6-09d (P6-09: 0.59.0)   // P6-09 (P6-08d: 0.58.0)   // P6-08d (P6-08a: 0.57.0)   // P6-08a (P6-08c: 0.56.0)   // P6-08c integration: the P6-08 cases run on the 0.56.0 stage (P6-08b: 0.55.0)

#if defined(UNMAPPED_P608A_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
inline bool engine_is_054() { return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC); }
inline bool live() { return INTEGRATED && engine_is_054(); }
inline bool retired_055() { return worldgen::GENERATOR_VERSION != std::string_view("0.54.0"); }   // P6-08b integration
// P6-08c integration: P6-08 invariants 4 and 5 do not know the [C] parts (elf terraces, hill courts, arcs, use 7);
// the P6-08c tests check every plan against invariants 1 to 27 of P6-08b r4 instead.
inline bool retired_056() { return worldgen::GENERATOR_VERSION != std::string_view("0.54.0") && worldgen::GENERATOR_VERSION != std::string_view("0.55.0"); }

// --- Worlds -------------------------------------------------------------------------------------------------------------
inline const wd::ContentSet& shipped() { return p607bapi::shipped(); }

// A content set with the integer fields of definition <id> of data kind <kind> replaced (each must exist: 14 and 15 make
// every field required).
inline wd::ContentSet with_fields(const wd::ContentSet& base, const std::string& kind, const std::string& id,
                                  const std::map<std::string, I64>& edits) {
    wd::ContentSet c = base;
    std::size_t found = 0, used = 0;
    for (wd::KindContent& k : c.kinds) {
        if (k.kind != kind) continue;
        for (wd::Definition& def : k.definitions) {
            if (def.id != id) continue;
            ++found;
            wd::Record r;
            for (std::size_t i = 0; i < def.record.size(); ++i) {
                const std::string name(def.record.name_at(i));
                const auto e = edits.find(name);
                if (e != edits.end()) ++used;
                r.add(name, e != edits.end() ? wd::Value::integer(e->second) : def.record.value_at(i));
            }
            def.record = std::move(r);
        }
    }
    REQUIRE_MESSAGE(found == 1U, kind << "." << id << " is not in the data");
    REQUIRE_MESSAGE(used == edits.size(), kind << "." << id << ": a fixture field is not in the data");
    return c;
}
// 27.4 plans-small (the shipped content), plans-crowd, plans-nowall, plans-r2: the edits of worldgen/tests/data/plans/<name>/
// applied to the shipped content; plans-ferry: the ferry data root of P6-06a. Before integration the data has no plan
// fields, so each is its base content.
inline const wd::ContentSet& plans_content(const std::string& name) {
    static std::map<std::string, wd::ContentSet> cache;
    const auto it = cache.find(name);
    if (it != cache.end()) return it->second;
    wd::ContentSet c = name == "ferry" ? p606aapi::ferry_content() : shipped();
    if (INTEGRATED && (name == "crowd" || name == "nowall" || name == "r2")) {
        const std::string dir = p608_f::fixture_dir(name);
        const auto t = p608_f::read_ints(dir + "/derive/plans.toml");
        if (!t.empty()) c = with_fields(c, "derive", "plans", t);
        for (const std::string& key : p608_f::race_keys()) {
            const std::string f = dir + "/plan_kits/" + key + ".toml";
            if (std::filesystem::exists(f)) c = with_fields(c, "plan_kit", key, p608_f::read_ints(f));
        }
    }
    return cache.emplace(name, std::move(c)).first->second;
}
// The port's tuning and kits of a fixture (the shipped values with the fixture's edits).
inline Tuning fixture_tuning(const std::string& name) {
    Tuning t = p608_f::shipped_tuning();
    if (name == "crowd" || name == "nowall" || name == "r2") {
        for (const auto& [k, v] : p608_f::read_ints(p608_f::fixture_dir(name) + "/derive/plans.toml")) t[k] = v;
    }
    return t;
}
inline std::map<std::string, p608_f::Kit> fixture_kits(const std::string& name) {
    auto kits = p608_f::shipped_kits();
    if (name == "crowd" || name == "nowall" || name == "r2") {
        for (const std::string& key : p608_f::race_keys()) {
            const std::string f = p608_f::fixture_dir(name) + "/plan_kits/" + key + ".toml";
            if (!std::filesystem::exists(f)) continue;
            for (const auto& [k, v] : p608_f::read_ints(f)) kits[key][k] = v;
        }
    }
    return kits;
}
inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                             std::uint32_t threads = 1) {
    return p602api::generated(seed, size, content, "p608-" + tag, threads);
}
// generate --until <until> (3: `--until rock` skips the stage plans).
inline std::string generated_until(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                                   const std::string& until) {
    return p511api::generated(seed, size, content, "p608-" + tag, 1, until);
}

// --- Integration: the functions p6_08_api_impl.hpp defines ---------------------------------------------------------------
//
// tuning_of / kits_of: plans_tuning_from and the kit records of a content set, as the port's maps (17).
// data_messages: the loader's and the data checks' messages for a data root (plan_kits_races, plans_order; 14, 15).
// meta_tuning: plans_tuning_from_meta on a world file (nullopt when it refuses).
// index_problem: PlanIndex::load's first error on a world file ("" when it loads).
// engine_off, engine_bearing, engine_encode, engine_decode: plan_off, plan_bearing, encode_plan_points,
//   decode_plan_points (17).
// engine_wet: plan_wet on a world file's ground at map metres (X, Y) (6).
// engine_grid_lines: the engine's `grid` fact lines of a hand grid of data/plans/grids.txt, built through plan_for on
//   PlanInputs made from the grid (nullopt while no binding is written: the engineer's choice of seam).
// index_inside, index_at_cell: PlanIndex::inside and at_cell on a world file.
// words: plan_part_word(kind) for 1 to 10, decay_word(0 to 4), wall_kind_word(0 to 4).
inline Tuning tuning_of(const wd::ContentSet& content);
inline std::map<std::string, p608_f::Kit> kits_of(const wd::ContentSet& content);
inline std::vector<std::string> data_messages(const std::string& root);
inline std::optional<Tuning> meta_tuning(const std::string& path);
inline std::string index_problem(const std::string& path);
inline std::pair<I64, I64> engine_off(I64 r, I64 k);
inline int engine_bearing(I64 u, I64 v);
inline std::vector<std::uint8_t> engine_encode(const std::vector<p608_f::Pt>& pts);
inline std::optional<std::vector<p608_f::Pt>> engine_decode(const std::vector<std::uint8_t>& b);
inline bool engine_wet(const std::string& path, I64 X, I64 Y);
inline std::optional<std::vector<std::string>> engine_grid_lines(const std::string& grid);
inline bool index_inside(const std::string& path, I64 plan, I64 X, I64 Y);
inline std::vector<I64> index_at_cell(const std::string& path, I64 x, I64 y);
inline std::vector<std::string> words();

}  // namespace p608api

#if defined(UNMAPPED_P608A_API)
#include "p6_08_api_impl.hpp"
#else
namespace p608api {
// Stubs until integration (never called by a check: every caller starts with P608A_REQUIRE_INTEGRATED()).
inline Tuning tuning_of(const wd::ContentSet&) { return {}; }
inline std::map<std::string, p608_f::Kit> kits_of(const wd::ContentSet&) { return {}; }
inline std::vector<std::string> data_messages(const std::string&) { return {}; }
inline std::optional<Tuning> meta_tuning(const std::string&) { return std::nullopt; }
inline std::string index_problem(const std::string&) { return "not integrated"; }
inline std::pair<I64, I64> engine_off(I64, I64) { return {0, 0}; }
inline int engine_bearing(I64, I64) { return -1; }
inline std::vector<std::uint8_t> engine_encode(const std::vector<p608_f::Pt>&) { return {}; }
inline std::optional<std::vector<p608_f::Pt>> engine_decode(const std::vector<std::uint8_t>&) { return std::nullopt; }
inline bool engine_wet(const std::string&, I64, I64) { return false; }
inline std::optional<std::vector<std::string>> engine_grid_lines(const std::string&) { return std::nullopt; }
inline bool index_inside(const std::string&, I64, I64, I64) { return false; }
inline std::vector<I64> index_at_cell(const std::string&, I64, I64) { return {}; }
inline std::vector<std::string> words() { return {}; }
}  // namespace p608api
#endif

// Every test case that needs the 0.54.0 stage starts with this: before integration it returns (a MESSAGE, no check).
// P6-08b integration: the cases that hold the 0.54.0 shipped data, schema 30, report v13, the P6-08 reader texts or
// worlds of 0.54.0 rules are superseded at 0.55.0 by the P6-08b tests (plans-054 holds 0.54.0's plans byte for byte)
// and are retired; P6-08's unit and property cases still run on the 0.55.0 stage.
#define P608_RETIRED_AT_055()                                                                                \
    do {                                                                          \
        if (p608api::retired_055()) {                                                  \
            MESSAGE("P6-08 case superseded at 0.55.0 by the P6-08b tests: not run");  \
            return;                                                                \
        }                                                                          \
    } while (false)

#define P608A_REQUIRE_INTEGRATED()                                                                         \
    do {                                                                                                   \
        if (!p608api::live()) {                                                                            \
            MESSAGE("P6-08 not integrated (define UNMAPPED_P608A_API, generator 0.54.0): case not run");  \
            return;                                                                                        \
        }                                                                                                  \
    } while (false)
