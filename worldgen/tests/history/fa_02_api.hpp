#pragma once

// The one place of the FA-02 tests' names and values (docs/specs/fa-02-faiths.md r2) that the 0.35.0 library does not
// have yet, and the switch that turns the cases needing the 0.36.0 engine on.
//
// The FA-02 tests are written from the spec before the implementation (on 0.35.0). Every name the spec adds goes
// through this header or through fa_02_api_impl.hpp, which is the only file that calls new library API:
//   - here: the spec's constants (generator, schema, streams, kinds 129 to 131, the report header, stats keys), the
//     tuning of 10.2 (bounds, shipped values, code defaults), the fixture tunings of worldgen/tests/data/faiths/
//     (written by worldgen/tests/reference/fa_02_faiths_reference.py) applied as edits of `history.pantheon`, and
//     generated worlds (existing test helpers; tags `fa02-*`);
//   - in fa_02_api_impl.hpp (compiled only with UNMAPPED_FA02_API): the integration contract below.
//
// INTEGRATION: what the implementation must provide (the calls in fa_02_api_impl.hpp, with the spec's names):
//   1. worldgen::history::Timeline::hidden_at(settlement, year), hidden_places_at(faction, year),
//      worship_at(faction, civ, year), following_word_at(faction, year)                      (13.2)
//   2. a library function following_word(code) -> std::string_view: "", religion, cult, hidden cult, ended (13.2;
//      the engineer chooses the header: layer_catalogue.hpp or timeline.hpp; fix the include in the impl file)
//   3. BrowserIndex's block of a faction returning its [faiths] line (13.3; at 0.35.0 `cult_block`)
//   4. HistoryView/DivineView::hidden_in(settlement) for FA-03 and FA-04 (2.2): not called by these tests
//   5. GodState::def (2.2, test 17.2 item 11): no public seam; godstate_problems() in the impl is the place for a
//      test-only check if the engineer adds one, else it reports "not testable" (see the notes)
//   6. the history stage of fa_01_api_impl.hpp's resume path must set pantheon.set_vassals(&vassalage) as
//      stages/history.cpp does at 0.36.0 (2.2), or the resume case of item 14 finds a difference
// Then define UNMAPPED_FA02_API (the commented line below) and fix the impl file where a signature differs from the
// spec (a difference is a finding to report, not a test to adjust silently). Until then INTEGRATED is false and every
// case that needs 0.36.0 starts with FA02_REQUIRE_INTEGRATED(), which returns with a MESSAGE; the cases that check
// the spec's arithmetic against the reference's vectors (fa_02_checks.hpp's fa02_f) run either way.

#include <cstdint>
#include <cstdlib>
#include <system_error>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "../p3_01_history_support.hpp"
#include "fa_01_api.hpp"
#include "p5_08_api.hpp"
#include "p5_11_api.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_FA02_API 1

namespace fa02api {

namespace wd = worldgen::data;
using p503api::V;

inline constexpr const char* GENERATOR_SPEC = "0.62.0";   // P6-09b (P6-09a: 0.61.0)   // P6-09a (P6-09d: 0.60.0)   // P6-09d (P6-09: 0.59.0)   // P6-09 (P6-08d: 0.58.0)   // P6-08d (P6-08a: 0.57.0)   // P6-08a (P6-08c: 0.56.0)  // P6-08c (no history change; P6-08b: 0.55.0); P6-08 (no history change; P6-07a: 0.53.0); P6-07b (no history change; P6-07: 0.51.0); P6-06a (no history change; P6-06: 0.49.0; P6-04a: 0.48.0; P6-05: 0.47.0; P6-04: 0.46.0; P6-03: 0.45.0)
inline constexpr std::int64_t SCHEMA_SPEC = 17;                              // 12.1
inline constexpr std::int64_t STREAMS_SPEC = 142;                            // 10.1
inline constexpr std::int64_t KINDS_SPEC = 131;                              // 11.1
inline constexpr const char* REPORT_HEADER_SPEC = "# worldgen history v24";  // 13.1 item 1
inline constexpr std::int64_t K_FOUNDED = 105, K_SPREAD = 106, K_ADOPTED = 107, K_SUPPRESSED = 108;
inline constexpr std::int64_t K_HIDDEN = 129, K_CHANGED = 130, K_UNCOVERED = 131;
inline constexpr std::int64_t REFUGE_SCATTERED = 0, REFUGE_NEW = 1, REFUGE_JOINED = 2;   // 11.1 (r2)
inline constexpr std::int64_t SITE_TEMPLE = 6, SITE_SANCTUM = 7, ENDING_ABANDONED = 7;
inline constexpr std::int64_t STATUS_PRESENT = 1, STATUS_HIDDEN = 2, STATUS_ENDED = 3;
inline constexpr std::int64_t SUMMARY_FAITHS_MAX = 6;                        // 3
inline constexpr std::int64_t GROUP_GODS = 9;                                // 11.1 (P4-05 4.4)
inline constexpr std::int64_t CULT_SPREAD_035 = 6, CULT_SPREAD_036 = 20;     // 4

#if defined(UNMAPPED_FA02_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
inline bool engine_is_036() { return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC); }

inline const std::vector<std::string>& streams() {   // 10.1: 140 to 142, in this order
    static const std::vector<std::string> v = {"hist.pantheon.go_under", "hist.pantheon.convert",
                                               "hist.pantheon.uncover"};
    return v;
}
inline const std::vector<std::pair<std::int64_t, std::string>>& new_kinds() {   // 11.1
    static const std::vector<std::pair<std::int64_t, std::string>> v = {
        {129, "cult_hidden"}, {130, "faith_changed"}, {131, "cult_uncovered"}};
    return v;
}
inline const std::vector<std::string>& stats_keys() {   // 13.1 item 8, in order (r2: the last four)
    static const std::vector<std::string> v = {
        "faiths_changed",          "faiths_changed_overlord", "faiths_adopted_overlord", "spreads_by_vassal_link",
        "spreads_max_per_faith",   "cults_gone_under",        "suppressions_gone_under", "cults_uncovered",
        "hidden_presences_at_end", "religions_at_end",        "realms_with_faith_at_end", "uncovered_refuges",
        "uncovered_joined",        "uncovered_scattered",     "refuges_at_end"};
    return v;
}
inline const std::vector<std::string>& tempers() {
    static const std::vector<std::string> v = {"steady", "warlike", "peaceable", "grasping", "just"};
    return v;
}

// 11.2: the templates (the structure is normative; the words are taste) and the salience.
inline const std::map<std::int64_t, std::string>& templates() {
    static const std::map<std::int64_t, std::string> v = {
        {106, "{faction} spread from {from} into {civilization}{@causes:trade_opened=the roads of trade,alliance_formed="
              "the bonds of alliance,vassal_submitted=the bonds of fealty| along |}."},
        {129, "{telling?Driven from the temples of|Put down by|Outlawed by} {civilization}, the faithful of {faction} "
              "{telling?went into hiding in|kept their rites in secret in|gathered in hidden rooms of} {settlement}."},
        {130, "{civilization}{civilization:under} {telling?turned from|forsook|put aside} {former} and took {faction} as "
              "the faith of the realm{overlord?, as its overlord had|}."},
        {131, "{civilization}{civilization:under} {telling?uncovered|rooted out|broke} the hidden faithful of {faction} "
              "in {settlement} and drove them out{refuge?; they scattered into the wild|; they fled into the wild and "
              "made a hidden camp there|; they fled to their brethren hidden in the wild}."}};
    return v;
}
inline const std::map<std::int64_t, std::int64_t>& salience() {
    static const std::map<std::int64_t, std::int64_t> v = {{106, 25}, {129, 20}, {130, 50}, {131, 40}};
    return v;
}

// --- The tuning of 10.2 -------------------------------------------------------------------------------------------

struct Field {
    std::string name;
    bool record = false;
    std::int64_t lo = 0, hi = 0;
    std::vector<std::int64_t> shipped, code_default;   // one value, or five for a temper record
};
inline const std::vector<Field>& fields() {   // appended after cult_return_years, in this order
    static const std::vector<Field> v = {
        {"spread_step_max", false, 1, 16, {2}, {1}},
        {"vassal_faith", false, 0, 1, {1}, {0}},
        {"overlord_faith_permille", false, 0, 4000, {2000}, {1000}},
        {"convert_permille", false, 0, 1000, {8}, {0}},
        {"convert_regard", false, 0, 100000, {100}, {0}},
        {"convert_margin", false, 0, 100000, {50}, {0}},
        {"convert_min_years", false, 0, 10000, {200}, {0}},
        {"temper_convert_permille", true, 0, 4000, {600, 1000, 1000, 1300, 800}, {1000, 1000, 1000, 1000, 1000}},
        {"forsake_points", false, 0, 100000, {80}, {0}},
        {"hidden_permille", false, 0, 1000, {500}, {0}},
        {"hidden_towns_max", false, 0, 8, {2}, {0}},
        {"uncover_permille", false, 0, 1000, {3}, {0}},
        {"uncover_min_years", false, 1, 10000, {50}, {50}}};
    return v;
}

// A fixture file (worldgen/tests/data/faiths/<name>.toml: lines `key = int` and `key = { steady = .., ... }`).
struct Tuning {
    std::map<std::string, std::int64_t> i;
    std::map<std::string, std::vector<std::int64_t>> r;   // temper records, five values in tempers() order
    [[nodiscard]] std::int64_t at(const std::string& k) const {
        const auto it = i.find(k);
        REQUIRE_MESSAGE(it != i.end(), "no field " << k);
        return it->second;
    }
};
inline std::filesystem::path faiths_dir() {
    return history_test::source_root() / "worldgen" / "tests" / "data" / "faiths";
}
inline Tuning fixture(const std::string& name) {
    std::ifstream in(faiths_dir() / (name + ".toml"), std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing fixture " << name);
    Tuning t;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        const std::size_t eq = line.find(" = ");
        REQUIRE(eq != std::string::npos);
        const std::string k = line.substr(0, eq);
        const std::string v = line.substr(eq + 3);
        if (!v.empty() && v[0] == '{') {
            std::vector<std::int64_t> xs;
            for (const std::string& tk : tempers()) {
                const std::string key = tk + " = ";
                const std::size_t at = v.find(key);
                REQUIRE_MESSAGE(at != std::string::npos, k << " lacks " << tk);
                xs.push_back(std::stoll(v.substr(at + key.size())));
            }
            t.r[k] = xs;
        } else {
            t.i[k] = std::stoll(v);
        }
    }
    return t;
}
inline std::map<std::string, wd::Value> edits_of(const Tuning& t) {
    std::map<std::string, wd::Value> e;
    for (const auto& [k, v] : t.i) e[k] = V(v);
    for (const auto& [k, xs] : t.r) {
        std::vector<std::pair<std::string, std::int64_t>> rs;
        for (std::size_t j = 0; j < 5U; ++j) rs.emplace_back(tempers()[j], xs[j]);
        e[k] = p511aapi::rec(rs);
    }
    return e;
}
// The 10.2 values of a content set's history.pantheon (absent: the code default; a 0.35.0 content set has none).
inline Tuning tuning_of(const wd::ContentSet& c) {
    Tuning t;
    for (const Field& f : fields()) {
        if (!f.record) t.i[f.name] = p508api::tuning_or(c, "pantheon", f.name, f.code_default[0]);
    }
    for (const char* k : {"cult_spread_permille", "cult_return_years", "suppress_points", "faith_points",
                          "rival_faith_points"}) {
        t.i[k] = p508api::tuning_or(c, "pantheon", k, 0);
    }
    return t;
}

// Contents: the fixtures over their bases (faiths-small and faiths-forced over P5-08's pantheon-small, zero over the
// shipped content), and the shipped content (the 0.36.0 game/data).
inline const wd::ContentSet& shipped() { return conflict_test::shipped(); }
inline const wd::ContentSet& small_content() {
    static const wd::ContentSet c = p508api::pantheon_small_with(edits_of(fixture("faiths-small")));
    return c;
}
inline const wd::ContentSet& forced_content() {
    static const wd::ContentSet c = p508api::pantheon_small_with(edits_of(fixture("faiths-forced")));
    return c;
}
inline const wd::ContentSet& zero_content() {
    static const wd::ContentSet c = p503api::with_history(shipped(), "pantheon", edits_of(fixture("zero")));
    return c;
}
// faiths-small with further pantheon edits (a scenario of 17.2 items 2 to 7), not cached.
inline wd::ContentSet small_with(const std::map<std::string, wd::Value>& more) {
    std::map<std::string, wd::Value> e = edits_of(fixture("faiths-small"));
    for (const auto& [k, v] : more) e[k] = v;
    return p508api::pantheon_small_with(e);
}

// A generated world (cached per process). `activity` is --divine-activity.
// Integration aid: with the environment variable UNMAPPED_FA02_KEEP_WORLDS set to a directory, each generated world is
// also copied there as <tag>-<seed>-<size>[-t<threads>][-<activity>].db, for the reference's check-world --replay.
// An environment variable, portably (MSVC deprecates std::getenv, C4996); empty when unset.
inline std::string keep_worlds_dir() {
#if defined(_MSC_VER)
    char* value = nullptr;
    std::size_t len = 0;
    if (_dupenv_s(&value, &len, "UNMAPPED_FA02_KEEP_WORLDS") != 0 || value == nullptr) {
        return {};
    }
    std::string out(value);
    std::free(value);
    return out;
#else
    const char* value = std::getenv("UNMAPPED_FA02_KEEP_WORLDS");
    return value == nullptr ? std::string() : std::string(value);
#endif
}
inline std::string kept(const std::string& path, const std::string& name) {
    const std::string dir = keep_worlds_dir();
    if (!dir.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        std::filesystem::copy_file(path, std::filesystem::path(dir) / (name + ".db"),
                                   std::filesystem::copy_options::overwrite_existing, ec);
    }
    return path;
}
inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                             std::uint32_t threads = 1, const std::string& activity = "normal") {
    return kept(p508api::generated(seed, size, content, "fa02-" + tag, threads, "", activity),
                tag + "-" + std::to_string(seed) + "-" + std::to_string(size) +
                    (threads == 1 ? std::string() : "-t" + std::to_string(threads)) +
                    (activity == "normal" ? std::string() : "-" + activity));
}
inline std::string generated_civs4(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content,
                                   const std::string& tag) {
    return kept(fa01api::generated_civs4(seed, size, content, "fa02-" + tag),
                tag + "-" + std::to_string(seed) + "-" + std::to_string(size));
}
// A world resumed from chronology (P3-04 16.3; FA-01's integration helper, see INTEGRATION item 6).
inline std::string resumed(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                           std::int64_t at) {
    return fa01api::resumed(seed, size, content, "fa02-" + tag, at);
}

// --- Integration: the functions fa_02_api_impl.hpp defines --------------------------------------------------------
//
// timeline_*: Timeline's reads of 13.2 on a world file (load_history, then the read).
// following_word: the library's word of a following_word_at code.
// faith_block: the browser's block of faction k (its [faiths] line, display text joined).
// godstate_problems: 17.2 item 11 (empty: no problem; "not testable: ..." when no seam exists).
inline std::vector<std::int64_t> timeline_hidden_at(const std::string& path, std::int64_t settlement, std::int64_t year);
inline std::vector<std::int64_t> timeline_hidden_places_at(const std::string& path, std::int64_t faction,
                                                           std::int64_t year);
inline std::int64_t timeline_worship_at(const std::string& path, std::int64_t faction, std::int64_t civ,
                                        std::int64_t year);
inline std::int64_t timeline_following_word_at(const std::string& path, std::int64_t faction, std::int64_t year);
inline std::string following_word(std::int64_t code);
inline std::string faith_block(const std::string& path, std::int64_t faction);
inline std::vector<std::string> godstate_problems(const wd::ContentSet& content);

}  // namespace fa02api

#if defined(UNMAPPED_FA02_API)
#include "fa_02_api_impl.hpp"
#else
namespace fa02api {
// Stubs until integration (never called: every caller starts with FA02_REQUIRE_INTEGRATED()).
inline std::vector<std::int64_t> timeline_hidden_at(const std::string&, std::int64_t, std::int64_t) { return {}; }
inline std::vector<std::int64_t> timeline_hidden_places_at(const std::string&, std::int64_t, std::int64_t) { return {}; }
inline std::int64_t timeline_worship_at(const std::string&, std::int64_t, std::int64_t, std::int64_t) { return 0; }
inline std::int64_t timeline_following_word_at(const std::string&, std::int64_t, std::int64_t) { return 0; }
inline std::string following_word(std::int64_t) { return {}; }
inline std::string faith_block(const std::string&, std::int64_t) { return {}; }
inline std::vector<std::string> godstate_problems(const wd::ContentSet&) { return {}; }
}  // namespace fa02api
#endif

// Every test case that needs the 0.36.0 engine starts with this: before integration it returns (a MESSAGE, no check).
#define FA02_REQUIRE_INTEGRATED()                                                                            \
    do {                                                                                                     \
        if (!fa02api::INTEGRATED || !fa02api::engine_is_036()) {                                             \
            MESSAGE("FA-02 not integrated (define UNMAPPED_FA02_API, generator 0.36.0): case not run");     \
            return;                                                                                          \
        }                                                                                                    \
    } while (false)
