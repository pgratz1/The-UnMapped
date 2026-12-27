#pragma once

// The one place of the P6-08c tests' worlds and integration seams (docs/specs/p6-08b-richer-race-kits.md r4, part [C], L-C1 to L-C9)
// and the switch that turns the cases needing the 0.56.0 stage on.
//
// The P6-08c tests are written from the spec before the implementation (on 0.55.0). Every name the spec adds (16) goes
// through p6_08c_api_impl.hpp, the only file that names the engineer's new functions; p6_08c_checks.hpp (p608c_f), the
// port of the reference's [C] primitives, needs no new API and runs now. The seams of p6_08_api.hpp and p6_08b_api.hpp
// (tuning_of, kits_of, data_messages, meta_tuning, index_problem, idx, without_fields) are reused unchanged.
//
// INTEGRATION (also in docs/reviews/p6-08c-tests-notes.md):
//   1. the shipped data of 12 and 13 (the reference's values: `--056 golden` prints them as `kit` and `field` lines) and
//      the fixture roots worldgen/tests/data/plans/p608c-* (written by `p6_08_plans_reference.py --056 fixtures`; each
//      holds the whole derive.plans and plan_kit files, and p608c-055 omits every [C] field);
//   2. bind every function of p6_08c_api_impl.hpp to the real API (each name the spec does not spell exactly is marked
//      GUESS there), and bind engine_grid_facts to derive_plan_on_grid (16) with the grid parser below; adapt that file only;
//   3. define UNMAPPED_P608C_API (the commented line below, and the same switch in cli_plans_p608c_test.cpp);
//   4. the P6-08b tests' switch (p6_08b_api.hpp `live()`, cli_plans_p608b_test.cpp) asks for 0.55.0: move the cases this
//      stage supersedes (notes, "Superseded P6-08b cases") or retire them, and re-record the version lines of older goldens
//      by L-M1.
// Until then INTEGRATED is false and every case that needs 0.56.0 starts with P608C_REQUIRE_INTEGRATED(), which returns
// with a MESSAGE; the cases that check the port against the golden file and the fixture files run either way.

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "p6_08b_api.hpp"
#include "p6_08c_checks.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P608C_API 1

namespace p608capi {

namespace wd = worldgen::data;
using p608_f::I64;
using p608_f::Pt;
using p608_f::Tuning;

inline constexpr const char* GENERATOR_SPEC = "0.63.0";   // P6-09b (P6-09a: 0.61.0)   // P6-09a (P6-09d: 0.60.0)   // P6-09d (P6-09: 0.59.0)   // P6-09 (P6-08d: 0.58.0)   // P6-08d (P6-08a: 0.57.0)   // P6-08a (P6-08c: 0.56.0)

#if defined(UNMAPPED_P608C_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
inline bool engine_is_056() { return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC); }
inline bool live() { return INTEGRATED && engine_is_056(); }

// --- Fixtures (25.6) ---------------------------------------------------------------------------------------------------
inline const std::vector<std::string>& fixtures() {
    static const std::vector<std::string> f = {"small", "055", "gate-only", "veil", "great", "needle", "floor", "trade",
                                                     "sliver-off"};   // r4: trade; r5: sliver-off
    return f;
}
inline std::string fixture_root(const std::string& fx) { return p608_f::fixture_dir("p608c-" + fx); }
inline Tuning fixture_tuning(const std::string& fx) { return p608_f::read_ints(fixture_root(fx) + "/derive/plans.toml"); }
inline std::map<std::string, p608_f::Kit> fixture_kits(const std::string& fx) {
    std::map<std::string, p608_f::Kit> kits;
    for (const std::string& key : p608_f::race_keys()) kits[key] = p608_f::read_ints(fixture_root(fx) + "/plan_kits/" + key + ".toml");
    return kits;
}

// 25.6: the fixture applied to the shipped content. plans-small is the shipped content; plans-055 drops the [C] fields,
// restores the faerie civic list 18, 23, 17 (r4 changed it to 20, 17, 18, 23) and sets orc `grid` back to 24 (the 0.55.0 value; goblin `above` is 600 in both); the others replace fields by the fixture's
// values. "ferry": P6-08's ferry root. Before integration the data has no [C] field, so each is its base content.
inline const wd::ContentSet& plans_content(const std::string& fx) {
    static std::map<std::string, wd::ContentSet> cache;
    const auto it = cache.find(fx);
    if (it != cache.end()) return it->second;
    wd::ContentSet c = fx == "ferry" ? p608api::plans_content("ferry") : p608api::shipped();
    if (INTEGRATED && fx == "055") {
        c = p608bapi::without_fields(c, "derive", "plans", p608c_f::new_tuning_fields_c());
        for (const std::string& key : p608_f::race_keys()) c = p608bapi::without_fields(c, "plan_kit", key, p608c_f::new_kit_fields_c());
        c = p608api::with_fields(c, "plan_kit", "orc", p608_f::Kit{{"grid", 24}});
        c = p608api::with_fields(c, "plan_kit", "faerie", p608_f::Kit{{"civic_2", 18}, {"civic_3", 23}, {"civic_4", 17}});   // r4: the 0.55.0 list
    } else if (INTEGRATED && fx == "sliver-off") {   // r5 25.6b: the shipped data with the ten r5 fields absent
        c = p608bapi::without_fields(c, "derive", "plans", p608c_f::r5_tuning_fields_c());
    } else if (INTEGRATED && fx != "small" && fx != "ferry") {
        c = p608api::with_fields(c, "derive", "plans", fixture_tuning(fx));
        for (const auto& [key, k] : fixture_kits(fx)) c = p608api::with_fields(c, "plan_kit", key, k);
    }
    return cache.emplace(fx, std::move(c)).first->second;
}
inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag, std::uint32_t threads = 1) {
    return p602api::generated(seed, size, content, "p608c-" + tag, threads);
}
// The golden world cases (25.6): name, fixture, seed, size.
struct GoldenCase {
    std::string name, fixture;
    std::uint64_t seed;
    std::int64_t size;
};
inline const std::vector<GoldenCase>& golden_cases() {
    static const std::vector<GoldenCase> c = {
        {"plans-small-0-512", "small", 0, 512},       {"plans-small-1-512", "small", 1, 512},     {"plans-small-2-512", "small", 2, 512},
        {"plans-small-3-512", "small", 3, 512},       {"plans-small-4-512", "small", 4, 512},     {"shipped-0-1024", "small", 0, 1024},
        {"shipped-1-1024", "small", 1, 1024},         {"plans-055-0-512", "055", 0, 512},         {"plans-gate-only-0-512", "gate-only", 0, 512},
        {"plans-veil-0-512", "veil", 0, 512},         {"plans-great-0-512", "great", 0, 512},     {"plans-needle-4-512", "needle", 4, 512},
        {"plans-floor-0-512", "floor", 0, 512},       {"plans-trade-1-512", "trade", 1, 512},     {"plans-ferry-251-512", "ferry", 251, 512}};
    return c;
}
inline std::string golden_world(const GoldenCase& g) {
    return generated(g.seed, g.size, g.fixture == "small" && g.size == 1024 ? p608api::shipped() : plans_content(g.fixture), g.name, g.size >= 1024 ? 4U : 1U);
}

// --- Hand grids (25.6): the reference's grid format, parsed here so that integration only maps it to PlanGrid ---------------
struct GridSpec {
    std::string name;
    I64 n = 0, E = 6000;
    std::map<std::string, std::vector<std::vector<I64>>> rows;   // elevation, water, river, flow_dir
    std::map<std::string, I64> fill;
    std::vector<std::vector<std::string>> lines;                 // every other line, tokenised (settlement, civ, site, ...)
    std::map<std::string, std::map<std::string, I64>> kits;      // kit edits
    std::map<std::string, I64> tuning;                           // tuning edits
    std::vector<std::string> expect;
};
inline std::vector<GridSpec> parse_grids(const std::string& path) {
    std::vector<GridSpec> out;
    std::ifstream in(path);
    REQUIRE_MESSAGE(in.good(), "cannot read " << path);
    std::string raw;
    GridSpec* cur = nullptr;
    while (std::getline(in, raw)) {
        const std::string ln = raw.substr(0, raw.find('#'));
        std::istringstream ss(ln);
        std::vector<std::string> tok;
        for (std::string t; ss >> t;) tok.push_back(t);
        if (tok.empty()) continue;
        if (tok[0] == "grid") {
            out.push_back(GridSpec{});
            cur = &out.back();
            cur->name = tok[1];
        } else if (tok[0] == "end") {
            cur = nullptr;
        } else if (cur == nullptr) {
            FAIL("grids: a line outside a grid: " << ln);
        } else if (tok[0] == "elevation" || tok[0] == "water" || tok[0] == "river" || tok[0] == "flow_dir" || tok[0] == "region") {
            std::vector<I64> r;
            for (std::size_t i = 1; i < tok.size(); ++i) r.push_back(std::stoll(tok[i]));
            cur->rows[tok[0]].push_back(r);
        } else if (tok[0] == "fill") {
            cur->fill[tok[1]] = std::stoll(tok[2]);
        } else if (tok[0] == "n") {
            cur->n = std::stoll(tok[1]);
        } else if (tok[0] == "E") {
            cur->E = std::stoll(tok[1]);
        } else if (tok[0] == "kit") {
            for (std::size_t i = 2; i + 1 < tok.size(); i += 2) cur->kits[tok[1]][tok[i]] = std::stoll(tok[i + 1]);
        } else if (tok[0] == "tuning") {
            for (std::size_t i = 1; i + 1 < tok.size(); i += 2) cur->tuning[tok[i]] = std::stoll(tok[i + 1]);
        } else if (tok[0] == "expect") {
            std::string e;
            for (std::size_t i = 1; i < tok.size(); ++i) e += (i > 1 ? " " : "") + tok[i];
            cur->expect.push_back(e);
        } else {
            cur->lines.push_back(tok);
        }
    }
    return out;
}
inline const std::vector<GridSpec>& grids_c() {
    static const std::vector<GridSpec> g = parse_grids(p608_f::source_path("worldgen/tests/data/plans/grids-p608c.txt"));
    return g;
}

// --- Integration: the functions p6_08c_api_impl.hpp defines ----------------------------------------------------------------
//
// index_verify: PlanIndex::load then PlanIndex::verify(world, history) (17; L-C3: verify returns db::Status); "" when both
//   pass, else the first error.
// r4: index_form, index_guild_halls, index_shops (PlanIndex::form, guild_halls, shops); gov_word (plan_gov_word, 10.7.5);
//   form_word (plan_form_word, 10.2 (d)); use_words_c covers (7, 24..32).
// index_veil, index_veil_welcome, index_lots_below, index_dwellings, index_below_lot: the [C] PlanIndex additions (16).
// great_word: plan_great_word(code) (10.7.4). use_words_c: plan_use_word for (5, 7), (11, 1..3), (7, 24..30).
// part_words_c: plan_part_word(13..15). plan_text_of: plan_text(plan) of the index.
// field_names: the names of plans_fields() ("derive") or plan_kit_fields() ("plan_kit"), in order.
// engine_grid_facts: the fact lines of the reference's grid_facts for a grid of grids-p608c.txt, through
//   derive_plan_on_grid (nullopt while no seam is bound).
inline std::string index_verify(const std::string& path);
inline I64 index_veil(const std::string& path, I64 plan);
inline I64 index_veil_welcome(const std::string& path, I64 plan);
inline I64 index_lots_below(const std::string& path, I64 plan);
inline I64 index_dwellings(const std::string& path, I64 plan);
inline bool index_below_lot(const std::string& path, I64 plan, I64 seq);
inline std::string great_word(int code);
inline std::string gov_word(int code);
inline std::string form_word(int form);
inline I64 index_form(const std::string& path, I64 plan);
inline I64 index_guild_halls(const std::string& path, I64 plan);
inline I64 index_shops(const std::string& path, I64 plan);
inline std::vector<std::string> use_words_c();
inline std::vector<std::string> part_words_c();
inline std::string plan_text_of(const std::string& path, I64 plan);
inline std::vector<std::string> field_names(const std::string& kind);
inline std::optional<std::vector<std::string>> engine_grid_facts(const GridSpec& grid);
// r5 (10.16, 16): PlanIndex::sliver, link_of (present or not), moved_m; plan_sliver_word; plan_use_word(5 or 6, 8);
// plan_sliver_test on 16 points about c: {fill, across, need, passes}.
inline I64 index_sliver(const std::string& path, I64 plan);
inline bool index_has_link(const std::string& path, I64 plan);
inline I64 index_moved_m(const std::string& path, I64 plan);
inline std::string sliver_word(int v);
inline std::string link_word(int kind);
inline std::array<I64, 4> sliver_test(const std::vector<std::pair<I64, I64>>& v, std::pair<I64, I64> c, I64 r, I64 across_kind, I64 fill_min);

}  // namespace p608capi

#if defined(UNMAPPED_P608C_API)
#include "p6_08c_api_impl.hpp"
#else
namespace p608capi {
// Stubs until integration (never called by a check: every caller starts with P608C_REQUIRE_INTEGRATED()).
inline std::string index_verify(const std::string&) { return "not integrated"; }
inline I64 index_veil(const std::string&, I64) { return -1; }
inline I64 index_veil_welcome(const std::string&, I64) { return -1; }
inline I64 index_lots_below(const std::string&, I64) { return -1; }
inline I64 index_dwellings(const std::string&, I64) { return -1; }
inline bool index_below_lot(const std::string&, I64, I64) { return false; }
inline std::string great_word(int) { return {}; }
inline std::string gov_word(int) { return {}; }
inline std::string form_word(int) { return {}; }
inline I64 index_form(const std::string&, I64) { return -1; }
inline I64 index_guild_halls(const std::string&, I64) { return -1; }
inline I64 index_shops(const std::string&, I64) { return -1; }
inline std::vector<std::string> use_words_c() { return {}; }
inline std::vector<std::string> part_words_c() { return {}; }
inline std::string plan_text_of(const std::string&, I64) { return {}; }
inline std::vector<std::string> field_names(const std::string&) { return {}; }
inline std::optional<std::vector<std::string>> engine_grid_facts(const GridSpec&) { return std::nullopt; }
inline I64 index_sliver(const std::string&, I64) { return -1; }
inline bool index_has_link(const std::string&, I64) { return false; }
inline I64 index_moved_m(const std::string&, I64) { return -1; }
inline std::string sliver_word(int) { return {}; }
inline std::string link_word(int) { return {}; }
inline std::array<I64, 4> sliver_test(const std::vector<std::pair<I64, I64>>&, std::pair<I64, I64>, I64, I64, I64) { return {}; }
}  // namespace p608capi
#endif

namespace p608capi {
// 25.6 the grid seam: the named grid of grids-p608c.txt through derive_plan_on_grid, as the golden's `grid <name> ...` lines.
inline std::optional<std::vector<std::string>> engine_grid_lines(const std::string& name) {
    for (const GridSpec& g : grids_c()) {
        if (g.name != name) continue;
        auto facts = engine_grid_facts(g);
        if (!facts) return std::nullopt;
        for (std::string& l : *facts) l = "grid " + name + " " + l;
        return facts;
    }
    return std::nullopt;
}
}  // namespace p608capi

// Every test case that needs the 0.56.0 stage starts with this: before integration it returns (a MESSAGE, no check).
#define P608C_REQUIRE_INTEGRATED()                                                                          \
    do {                                                                                                    \
        if (!p608capi::live()) {                                                                            \
            MESSAGE("P6-08c not integrated (define UNMAPPED_P608C_API, generator 0.56.0): case not run");  \
            return;                                                                                         \
        }                                                                                                   \
    } while (false)
