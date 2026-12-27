#pragma once

// The one place of the FA-01 tests' names and values that the spec (docs/specs/fa-01-vassalage.md r2) gives but that
// the 0.33.0 library does not have yet, and the switch that turns the cases that need the 0.34.0 engine on.
//
// The FA-01 tests are written from the spec before the implementation (on 0.33.0). Every call into a name the spec
// adds goes through this header:
//   - constants of the spec (kinds, codes, streams, report header, stats keys) and the tuning of 13.2 as a struct;
//   - content: the fixture tunings of 20.3 (worldgen/tests/data/vassalage/*.toml, written by the reference) applied to
//     a content set as the edits of `history.vassalage`; generated worlds (cached per process);
//
// Integration: define UNMAPPED_FA01_API (the commented line below, or -DUNMAPPED_FA01_API in
// worldgen/tests/CMakeLists.txt) and write worldgen/tests/history/fa_01_api_impl.hpp, which defines every function
// declared under "Integration" below (the declarations are the contract; the stubs at the end of this file show the
// signatures). Until then, and while GENERATOR_VERSION is not 0.34.0, every case that needs 0.34.0 starts with
// FA01_REQUIRE_INTEGRATED(), which returns with a MESSAGE; the cases that check the spec's arithmetic by hand
// (fa_01_checks.hpp's fa01_f, the golden vectors) run either way.

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "../p3_01_history_support.hpp"
#include "p5_11b_api.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/history/draw.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_FA01_API 1

namespace fa01api {

namespace wd = worldgen::data;
using p503api::V;

inline constexpr const char* GENERATOR_SPEC = "0.34.0";
inline constexpr std::int64_t SCHEMA_SPEC = 17;
inline constexpr std::int64_t STREAMS_SPEC = 142;
inline constexpr std::int64_t KINDS_SPEC = 131;
inline constexpr const char* REPORT_HEADER_SPEC = "# worldgen history v24";   // v15 at 0.34.0; v16 at 0.35.0 (FA-01a 4); v17 from 0.36.0 (FA-02 13.1)
inline constexpr std::int64_t K_SUBMITTED = 121, K_TRIBUTE = 122, K_JOINED = 123, K_REFUSED = 124, K_REBELLED = 125,
                              K_FREED = 126, K_ABSORBED = 127, K_DEFENDED = 128;
inline constexpr std::int64_t HOW_WON = 0, HOW_TRUCE = 1, HOW_FELL = 2, HOW_BOWED = 3, HOW_WEAK = 4, HOW_RELEASED = 5,
                              HOW_LET_GO = 6;   // 126 how
inline constexpr std::int64_t SUMMARY_VASSALS_MAX = 8, SUMMARY_BUTCHER_SALIENCE = 55;
inline constexpr std::int64_t BLOC_SHARE_MAX = 500, BLOC_LAPSE_SHARE = 700;

#if defined(UNMAPPED_FA01_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
// FA-01's cases run on 0.34.0 and on FA-01a's 0.35.0 (FA-01a integration: the rules of FA-01 stand as amended).
inline bool engine_is_034() {
    return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC) ||
           worldgen::GENERATOR_VERSION == std::string_view("0.35.0") ||
           worldgen::GENERATOR_VERSION == std::string_view("0.37.0") ||   // FA-02 integration: FA-01's rules stand
           worldgen::GENERATOR_VERSION == std::string_view("0.38.0") ||   // FA-03a integration part 2
           worldgen::GENERATOR_VERSION == std::string_view("0.39.0") ||   // FA-04 integration part 2
           worldgen::GENERATOR_VERSION == std::string_view("0.40.0") ||     // P1-07: no history change
           worldgen::GENERATOR_VERSION == std::string_view("0.41.0") ||   // FA-04a
           worldgen::GENERATOR_VERSION == std::string_view("0.44.0") ||   // FA-05 (0.42.0) and P6-01 (0.43.0, no history change)
           worldgen::GENERATOR_VERSION == std::string_view("0.46.0") ||
           worldgen::GENERATOR_VERSION == std::string_view("0.47.0") ||
           (worldgen::GENERATOR_VERSION == std::string_view("0.48.0") || worldgen::GENERATOR_VERSION == std::string_view("0.49.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.50.0") || worldgen::GENERATOR_VERSION == std::string_view("0.51.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.55.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.56.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.57.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.58.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.59.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.60.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.61.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.63.0") || worldgen::GENERATOR_VERSION == std::string_view("0.63.0")))))))))));   // P6-04, P6-05, P6-04a: no history change (P6-03: 0.45.0)
}

inline const std::vector<std::string>& streams() {   // 13.1, 133 to 139
    static const std::vector<std::string> v = {"hist.vassalage.submit", "hist.vassalage.threat", "hist.vassalage.call",
                                               "hist.vassalage.protect", "hist.vassalage.rebel",
                                               "hist.vassalage.release", "hist.vassalage.absorb"};
    return v;
}
inline const std::vector<std::string>& kind_keys() {   // 14.1, 121 to 128
    static const std::vector<std::string> v = {"vassal_submitted", "vassal_tribute", "vassal_joined_war",
                                               "vassal_refused",   "vassal_rebelled", "vassal_freed",
                                               "vassal_absorbed",  "overlord_defended"};
    return v;
}
inline const std::vector<std::string>& stats_keys() {   // 16.1, in this order
    static const std::vector<std::string> v = {
        "vassal_submissions", "vassal_submissions_war", "vassal_submissions_threat", "vassal_bonds_at_end",
        "vassal_tribute_events", "vassal_tribute_people", "vassal_forfeits", "vassal_calls_joined",
        "vassal_calls_refused", "vassal_calls_excused", "overlords_defended", "rebellions", "rebellions_won",
        "rebellions_truce", "rebellions_lost", "vassals_freed_fall", "vassals_freed_submission", "vassals_freed_weak",
        "vassals_released", "vassals_let_go", "vassals_absorbed", "settlements_ceded_submission",
        "settlements_ceded_defiance", "wars_ended_in_submission_permille", "blights_by_strength"};
    return v;
}
inline const std::vector<std::string>& tempers() {
    static const std::vector<std::string> v = {"steady", "warlike", "peaceable", "grasping", "just"};
    return v;
}
// 9.1: kind 43's rule codes 1 to 8 by data key.
inline const std::vector<std::string>& rule_keys() {
    static const std::vector<std::string> v = {"conquest", "capital_sack", "great_sack", "slaughter",
                                               "plague",   "heartland",    "ravage",     "deep"};
    return v;
}

// --- The tuning of 13.2 -----------------------------------------------------------------------------------------

struct Temper {
    std::int64_t v[5] = {1000, 1000, 1000, 1000, 1000};
    [[nodiscard]] std::int64_t at(std::int64_t tau) const {   // -1: steady (1)
        return v[tau >= 0 && tau <= 4 ? static_cast<std::size_t>(tau) : 0U];
    }
};
// Field names in the spec's order; ints and records in one table (a record's name is in `records`).
inline const std::vector<std::string>& int_fields() {
    static const std::vector<std::string> v = {
        "vassals_max", "submit_permille", "submit_force_permille", "submit_min_disposition", "submit_full_disposition",
        "submit_disposition_floor", "submit_max_permille", "threat_permille", "threat_force_permille", "tribute_years",
        "tribute_permille", "call_defend_permille", "call_attack_permille", "call_weary_years", "call_weary_permille",
        "call_busy_permille", "call_cold_floor", "forfeit_permille", "refuse_grudge", "defiance_max", "protect_permille",
        "vassal_wars_max", "abandoned_years", "rebel_permille", "rebel_max_permille", "rebel_min_years",
        "rebel_bar_years", "rebel_force_permille", "rebel_strength_cap", "rebel_busy_permille", "rebel_hate_permille",
        "rebel_abandoned_permille", "weak_force_permille", "weak_years", "release_permille", "release_min_years",
        "release_min_disposition", "absorb_permille", "absorb_min_years", "absorb_force_permille",
        "absorb_min_disposition", "submit_memory", "join_memory", "refuse_memory", "rebel_memory", "release_memory"};
    return v;
}
inline const std::vector<std::string>& record_fields() {
    static const std::vector<std::string> v = {"submit_temper_overlord", "submit_temper_vassal", "tribute_temper",
                                               "call_temper",           "protect_temper",       "rebel_temper",
                                               "rebel_overlord_temper", "release_temper",       "absorb_temper"};
    return v;
}
// Every field in the spec's order (13.2's table).
inline const std::vector<std::string>& field_order() {
    static const std::vector<std::string> v = {
        "vassals_max", "submit_permille", "submit_force_permille", "submit_min_disposition", "submit_full_disposition",
        "submit_disposition_floor", "submit_temper_overlord", "submit_temper_vassal", "submit_max_permille",
        "threat_permille", "threat_force_permille", "tribute_years", "tribute_permille", "tribute_temper",
        "call_defend_permille", "call_attack_permille", "call_weary_years", "call_weary_permille", "call_busy_permille",
        "call_temper", "call_cold_floor", "forfeit_permille", "refuse_grudge", "defiance_max", "protect_permille",
        "protect_temper", "vassal_wars_max", "abandoned_years", "rebel_permille", "rebel_max_permille",
        "rebel_min_years", "rebel_bar_years", "rebel_force_permille", "rebel_strength_cap", "rebel_busy_permille",
        "rebel_hate_permille", "rebel_abandoned_permille", "rebel_temper", "rebel_overlord_temper",
        "weak_force_permille", "weak_years", "release_permille", "release_min_years", "release_min_disposition",
        "release_temper", "absorb_permille", "absorb_min_years", "absorb_force_permille", "absorb_min_disposition",
        "absorb_temper", "submit_memory", "join_memory", "refuse_memory", "rebel_memory", "release_memory"};
    return v;
}
struct Tuning {
    std::map<std::string, std::int64_t> i;
    std::map<std::string, Temper> r;
    [[nodiscard]] std::int64_t operator[](const std::string& k) const {
        const auto it = i.find(k);
        REQUIRE_MESSAGE(it != i.end(), "no tuning field " << k);
        return it->second;
    }
    [[nodiscard]] const Temper& rec(const std::string& k) const {
        const auto it = r.find(k);
        REQUIRE_MESSAGE(it != r.end(), "no tuning record " << k);
        return it->second;
    }
    Tuning& set(const std::string& k, std::int64_t v) {
        i[k] = v;
        return *this;
    }
    Tuning& set_rec(const std::string& k, std::int64_t steady, std::int64_t warlike, std::int64_t peaceable,
                    std::int64_t grasping, std::int64_t just) {
        Temper t;
        t.v[0] = steady;
        t.v[1] = warlike;
        t.v[2] = peaceable;
        t.v[3] = grasping;
        t.v[4] = just;
        r[k] = t;
        return *this;
    }
};

inline std::filesystem::path vassalage_dir() {
    return history_test::source_root() / "worldgen" / "tests" / "data" / "vassalage";
}
// A fixture of 20.3 (worldgen/tests/data/vassalage/<name>.toml: lines `key = int` and `key = { steady = .. }`).
inline Tuning fixture(const std::string& name) {
    std::ifstream in(vassalage_dir() / (name + ".toml"), std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing fixture " << name);
    Tuning t;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        const std::size_t eq = line.find(" = ");
        REQUIRE(eq != std::string::npos);
        const std::string k = line.substr(0, eq);
        std::string v = line.substr(eq + 3);
        if (!v.empty() && v[0] == '{') {
            Temper tp;
            for (std::size_t j = 0; j < 5U; ++j) {
                const std::string key = tempers()[j] + " = ";
                const std::size_t at = v.find(key);
                REQUIRE_MESSAGE(at != std::string::npos, k << " lacks " << tempers()[j]);
                tp.v[j] = std::stoll(v.substr(at + key.size()));
            }
            t.r[k] = tp;
        } else {
            t.i[k] = std::stoll(v);
        }
    }
    return t;
}
inline Tuning zero() { return fixture("zero"); }
inline Tuning small() { return fixture("vassalage-small"); }
inline Tuning forced() { return fixture("vassalage-forced"); }
// 13.2's starting values.
inline Tuning starts() {
    Tuning t = small();
    const std::pair<const char*, std::int64_t> s[] = {
        {"vassals_max", 3}, {"submit_permille", 450}, {"submit_force_permille", 700}, {"submit_min_disposition", -700},
        {"submit_full_disposition", 400}, {"submit_disposition_floor", 150}, {"submit_max_permille", 900},
        {"threat_permille", 15}, {"threat_force_permille", 350}, {"tribute_years", 50}, {"tribute_permille", 20},
        {"call_defend_permille", 850}, {"call_attack_permille", 650}, {"call_weary_years", 50},
        {"call_weary_permille", 600}, {"call_busy_permille", 300}, {"call_cold_floor", 300}, {"forfeit_permille", 30},
        {"refuse_grudge", 100}, {"defiance_max", 2}, {"protect_permille", 600}, {"vassal_wars_max", 2},
        {"abandoned_years", 100}, {"rebel_permille", 4}, {"rebel_max_permille", 300}, {"rebel_min_years", 50},
        {"rebel_bar_years", 150}, {"rebel_force_permille", 700}, {"rebel_strength_cap", 2000},
        {"rebel_busy_permille", 1500}, {"rebel_hate_permille", 1000}, {"rebel_abandoned_permille", 2000},
        {"weak_force_permille", 600}, {"weak_years", 100}, {"release_permille", 2}, {"release_min_years", 200},
        {"release_min_disposition", 0}, {"absorb_permille", 1}, {"absorb_min_years", 300},
        {"absorb_force_permille", 300}, {"absorb_min_disposition", 150}, {"submit_memory", 30}, {"join_memory", 15},
        {"refuse_memory", 30}, {"rebel_memory", 60}, {"release_memory", 40}};
    for (const auto& [k, v] : s) t.i[k] = v;
    t.set_rec("submit_temper_overlord", 1000, 800, 1200, 1400, 1100)
        .set_rec("submit_temper_vassal", 1000, 500, 1400, 900, 1000)
        .set_rec("tribute_temper", 1000, 1000, 700, 1500, 1000)
        .set_rec("call_temper", 1000, 1200, 700, 700, 1100)
        .set_rec("protect_temper", 1000, 1200, 900, 600, 1300)
        .set_rec("rebel_temper", 1000, 1600, 500, 1200, 800)
        .set_rec("rebel_overlord_temper", 1000, 1100, 700, 1400, 600)
        .set_rec("release_temper", 300, 0, 1000, 0, 1000)
        .set_rec("absorb_temper", 1000, 1200, 600, 1500, 800);
    return t;
}
// The edits of `history.vassalage` that give tuning t (every field).
inline std::map<std::string, wd::Value> edits_of(const Tuning& t) {
    std::map<std::string, wd::Value> e;
    for (const auto& [k, v] : t.i) e[k] = V(v);
    for (const auto& [k, tp] : t.r) {
        std::vector<std::pair<std::string, std::int64_t>> xs;
        for (std::size_t j = 0; j < 5U; ++j) xs.emplace_back(tempers()[j], tp.v[j]);
        e[k] = p511aapi::rec(xs);
    }
    return e;
}
inline wd::ContentSet with_vassalage(const wd::ContentSet& base, const Tuning& t) {
    return p503api::with_history(base, "vassalage", edits_of(t));
}
// The shipped content with the fixture tunings (20.3, 20.2 item 14).
inline const wd::ContentSet& shipped() { return conflict_test::shipped(); }
inline const wd::ContentSet& small_content() {
    static const wd::ContentSet c = with_vassalage(shipped(), small());
    return c;
}
inline const wd::ContentSet& forced_content() {
    static const wd::ContentSet c = with_vassalage(shipped(), forced());
    return c;
}
inline const wd::ContentSet& zero_content() {
    static const wd::ContentSet c = with_vassalage(shipped(), zero());
    return c;
}
// A generated world (cached per process).
inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                             std::uint32_t threads = 1, const std::string& until = "",
                             const std::string& intensity = "normal") {
    return p511api::generated(seed, size, content, "fa01-" + tag, threads, until, intensity);
}

// The keyed draw of 13.1 (P3-02 4.1): draw(stream_key(seed, name), w0, a, b, k).
inline std::uint64_t draw(std::uint64_t seed, const std::string& stream, std::int64_t w0, std::int64_t a,
                          std::int64_t b, std::int64_t k) {
    return worldgen::history::draw(worldgen::stream_key(seed, stream), static_cast<std::uint64_t>(w0),
                                   static_cast<std::uint64_t>(a), static_cast<std::uint64_t>(b),
                                   static_cast<std::uint64_t>(k));
}

// --- Integration: the functions fa_01_api_impl.hpp defines -------------------------------------------------------
//
// artifacts_fatal: the message of ArtifactsSubsystem's first step (12) with the setters called as given.
// render:      the chronicle text of one event of the 0.34.0 catalogue (event_catalogue.hpp's render_event). It
//              searches up to twenty generated worlds (try n: shipped seed n for n < 10, P5-11b's artifacts-small seed
//              n - 10 after); first_try says where the search starts (it wraps around), so a hint never weakens the
//              search, it only spares the worlds before the hint; tries (at most 20) bounds the worlds searched.
// world_without_vassalage: a generated world whose history ran with VassalageSubsystem not installed (I0, invariant 14).
// resumed:     a generated world resumed from chronology (P3-04 16.3).

inline std::string artifacts_fatal(bool alliance_view, bool alliance_seams, bool vassal_view, bool vassalage_set,
                            std::int64_t war_weight, std::int64_t betray_weight);
inline std::string render(const std::string& key, const std::vector<std::pair<std::string, std::int64_t>>& parts,
                   const std::vector<std::int64_t>& values, const std::vector<std::string>& cause_keys,
                   std::uint64_t first_try = 0, std::uint64_t tries = 20);
inline std::string world_without_vassalage(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content,
                                    const std::string& tag);
inline std::string resumed(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                    std::int64_t at);
// generated_civs4: a generated world with --civs-per-race 4 (the slow suite's civs4 sample; cached per process).
inline std::string generated_civs4(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content,
                                   const std::string& tag);

}  // namespace fa01api

#if defined(UNMAPPED_FA01_API)
#include "fa_01_api_impl.hpp"
#else
namespace fa01api {
// Stubs until integration (never called: every caller starts with FA01_REQUIRE_INTEGRATED()).
inline std::string artifacts_fatal(bool, bool, bool, bool, std::int64_t, std::int64_t) { return {}; }
inline std::string render(const std::string&, const std::vector<std::pair<std::string, std::int64_t>>&,
                          const std::vector<std::int64_t>&, const std::vector<std::string>&, std::uint64_t,
                          std::uint64_t) {
    return {};
}
inline std::string world_without_vassalage(std::uint64_t, std::int64_t, const wd::ContentSet&, const std::string&) {
    return {};
}
inline std::string resumed(std::uint64_t, std::int64_t, const wd::ContentSet&, const std::string&, std::int64_t) {
    return {};
}
inline std::string generated_civs4(std::uint64_t, std::int64_t, const wd::ContentSet&, const std::string&) { return {}; }
}  // namespace fa01api
#endif

// Every test case that needs the 0.34.0 engine starts with this: before integration it returns (a MESSAGE, no check).
#define FA01_REQUIRE_INTEGRATED()                                                                         \
    do {                                                                                                  \
        if (!fa01api::INTEGRATED || !fa01api::engine_is_034()) {                                          \
            MESSAGE("FA-01 not integrated (define UNMAPPED_FA01_API, generator 0.34.0 or 0.35.0): case not run");   \
            return;                                                                                       \
        }                                                                                                 \
    } while (false)

