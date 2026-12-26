// Spec P6-01 (docs/specs/p6-01-carried-followups.md r1, lead rulings L-1 to L-3) 12, entries
// `worldgen-tests-followups-p601-property` and (suite `followups-p601-slow`) `worldgen-tests-slow-followups-p601`:
// I1 against the identity golden p6-01-identity.txt (11.2) on geo-seed-42-512 and hist-span-2000-512; I3, I4 and
// 11.3's world case (table allied_order_sentences of p6-01-followups.txt) on geo-seed-42-512; 8.2's witnesses that a
// C++ test can build (alliances-small on the stress geographies); slow: I1 on geo-seed-1-1024, I3 and I4 on shipped
// seeds 0 to 9 at 1024.
//
// These cases need no new name: history rows are 0.42.0's (I1), and the templates come from the data root, so they
// run against 0.42.0 code with the edited game/data as well as against 0.43.0.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "../p3_01_history_support.hpp"
#include "p3_03_chronology_support.hpp"
#include "p5_03_relations_runs.hpp"
#include "p5_04_alliances_checks.hpp"
#include "p5_08_checks.hpp"
#include "p6_01_api.hpp"
#include "worldgen/core/sha256.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/inspect/hashes.hpp"

namespace {

namespace fs = std::filesystem;
namespace db = worldgen::db;
namespace wd = worldgen::data;
namespace wh = worldgen::history;
namespace wi = worldgen::inspect;
using p503api::V;
using p508_check::I;
using p508_check::null_at;
using p508_check::Row;
using p508_check::S;

fs::path golden_dir() { return history_test::source_root() / "worldgen" / "tests" / "golden"; }
std::vector<std::string> lines_of(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing " << p.string());
    std::vector<std::string> out;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line[0] != '#') out.push_back(line);
    }
    return out;
}
std::string sha(const std::string& s) { return worldgen::sha256_hex(std::vector<std::uint8_t>(s.begin(), s.end())); }
std::string lines_hash(const std::vector<std::string>& xs) {
    std::string s;
    for (const std::string& x : xs) s += x + "\n";
    return sha(s);
}
std::string d(std::int64_t v) { return std::to_string(v); }

// --- I1 ----------------------------------------------------------------------------------------------------------------

// The identity golden's lines of `name` (without the case word).
std::vector<std::string> identity_lines(const std::string& name) {
    std::vector<std::string> out;
    for (const std::string& l : lines_of(golden_dir() / "p6-01-identity.txt")) {
        if (l.rfind(name + " ", 0) == 0) out.push_back(l.substr(name.size() + 1));
    }
    return out;
}
std::map<std::int64_t, std::string> identity_templates() {
    std::map<std::int64_t, std::string> m;
    for (const std::string& l : lines_of(golden_dir() / "p6-01-identity.txt")) {
        if (l.rfind("template ", 0) != 0) continue;
        std::istringstream s(l.substr(9));
        std::int64_t id = 0;
        std::string h;
        s >> id >> h;
        m[id] = h;
    }
    return m;
}
std::string stage_golden(const std::string& tag) {
    for (const std::string& l : lines_of(golden_dir() / "p6-01-followups.txt")) {
        if (l.rfind(tag + " ", 0) == 0) return l.substr(tag.size() + 1);
    }
    return "<none>";
}

// I1 on one world: every `hash --detail` line but file, table meta and table event_kind equals 11.2's; event_kind
// holds the 141 kinds with 0.42.0's templates but for 71 and 85, which are 11.3's.
void check_i1(const std::string& path, const std::string& name) {
    CAPTURE(name);
    const db::WorldReader r = chrono_test::open_world(path);
    const auto det = wi::detail_hashes(r);
    REQUIRE(det.ok());
    std::istringstream text(wi::format_detail(worldgen::Sha256Digest{}, det.value()));
    std::vector<std::string> got;
    std::string l;
    while (std::getline(text, l)) {
        if (l.rfind("file ", 0) == 0 || l.rfind("table meta ", 0) == 0 || l.rfind("table event_kind ", 0) == 0) continue;
        got.push_back(l);
    }
    const std::vector<std::string> all = identity_lines(name);
    REQUIRE(all.size() == 59U);
    // P6-02 (0.44.0) changes the history of every world, so I1 is restated as P1-07's identity was at FA-04a: the
    // schema line, the layers and the geography, chronology and catalogue tables still equal 0.42.0's; the history
    // tables are P6-02's (its own goldens and replay)
    const auto kept = [](const std::string& x) {
        static const std::set<std::string> tables = {"age", "artifact_kind", "beast", "biome", "climate", "culture",
                                                     "god", "guild_kind", "layer", "monster_kind", "pass", "race",
                                                     "race_biome", "region", "region_biome", "region_border"};
        // P6-03 (0.45.0, schema 22): the schema line moves with table road, so only the layers and tables are kept.
        // P6-07a (0.53.0, schema 29): the layer rock_district is new and table layer holds it, so neither is compared.
        if (x.rfind("layer rock_district ", 0) == 0 || x.rfind("table layer ", 0) == 0) return false;
        if (x.rfind("layer ", 0) == 0) return true;
        if (x.rfind("table ", 0) != 0) return false;
        const std::size_t sp = x.find(' ', 6);
        return tables.count(x.substr(6, sp - 6)) == 1U;
    };
    std::vector<std::string> want;
    for (const std::string& x : all) {
        if (kept(x)) want.push_back(x);
    }
    std::vector<std::string> got_kept;
    for (const std::string& x : got) {
        if (kept(x)) got_kept.push_back(x);
    }
    CHECK(want.size() == 34U);   // 35 before P6-07a (table layer left out); 36 with the schema line before P6-03
    CHECK(got_kept == want);
    const std::map<std::int64_t, std::string> ident = identity_templates();
    auto rows = r.table_rows("event_kind");
    REQUIRE(rows.ok());
    REQUIRE(rows.value().size() == 149U)  /* P6-09a 8.1: kind 149 monster_moved */;
    std::int64_t expect_id = 1;
    for (const Row& k : rows.value()) {
        CHECK(I(k, 0) == expect_id++);
        const std::int64_t id = I(k, 0);
        const std::string templ = S(k, 6);   // event_kind (id, key, caused, region_use, settlement_use, salience, template)
        CAPTURE(id);
        if (id == 71 || id == 85) {
            CHECK(templ.find("{ordered?, and |}{order:all}{ordered? fought on the winning side|}") != std::string::npos);
        } else if (id != 7 && id != 8 && id != 9 && id != 22 && id <= 141) {   // P6-02 changes 7, 8, 9, 22, 71, 85
            CHECK(sha(p609a_identity::without_clauses(templ)) == ident.at(id));   // P6-09a 8.2, 20.2 step 9: 48 and 51 without their new clause
        }
    }
}

TEST_CASE("P6-01 I1, 11.2: geo-seed-42-512 and hist-span-2000-512 equal 0.42.0 but for meta and two templates") {
    check_i1(chrono_test::world({42, "", 512, 6000, "all", "", 1}), "geo-seed-42-512");
    check_i1(chrono_test::world({7, "", 512, 2000, "all", "", 1}), "hist-span-2000-512");
}

// --- I3, I4 -------------------------------------------------------------------------------------------------------------

struct I3Result {
    std::vector<std::string> problems;
    std::int64_t rebellion_wars = 0, truces = 0;
};
// I3: every truce ending a rebellion war (a war row whose since_event is a war_declared citing a claim (20 or 39)
// citing a 125 of (V, O)) is followed in its year by a 126 of (V, O) with `how` 1 citing it, and the vassal row (V, O)
// is not in force after the truce's year.
I3Result i3(const p508_check::World& w) {
    I3Result out;
    const auto kid = [&](const char* k) { return w.kid.count(k) ? w.kid.at(k) : -1; };
    const std::int64_t decl = kid("war_declared"), truce = kid("truce"), rebel = kid("vassal_rebelled"),
                       freed = kid("vassal_freed");
    const std::set<std::int64_t> claims = {kid("claim"), kid("claim_settlements")};
    for (const Row& rel : w.rows("relation")) {
        if (S(rel, 4) != "war") continue;
        const std::int64_t se = I(rel, 7), ue = I(rel, 8);
        const auto it = w.ev.find(se);
        if (it == w.ev.end() || it->second.kind != decl) continue;
        std::int64_t v = 0, o = 0;
        for (const std::int64_t c : it->second.causes) {
            if (!w.ev.count(c) || !claims.count(w.ev.at(c).kind)) continue;
            for (const std::int64_t r : w.ev.at(c).causes) {
                if (w.ev.count(r) && w.ev.at(r).kind == rebel) {
                    v = w.one(r, "rebel");
                    o = w.one(r, "overlord");
                }
            }
        }
        if (v == 0) continue;
        ++out.rebellion_wars;
        if (!w.ev.count(ue) || w.ev.at(ue).kind != truce) continue;
        ++out.truces;
        const std::int64_t y = w.ev.at(ue).year;
        bool ok = false;
        for (const auto& [e, ev] : w.ev) {
            if (ev.kind != freed || ev.year != y) continue;
            if (std::find(ev.causes.begin(), ev.causes.end(), ue) == ev.causes.end()) continue;
            if (w.one(e, "vassal") == v && w.one(e, "overlord") == o && w.v(e, "how") == 1) ok = true;
        }
        if (!ok) out.problems.push_back("truce e" + d(ue) + " (" + d(y) + ") of the rebellion of c" + d(v) + " against c" + d(o) +
                                        " has no 126 with how 1 citing it");
        for (const Row& b : w.rows("relation")) {
            if (S(b, 4) != "vassal" || I(b, 1) != v || I(b, 3) != o) continue;
            if (I(b, 5) <= y && (null_at(b, 6) || I(b, 6) > y)) {
                out.problems.push_back("vassal row (c" + d(v) + ", c" + d(o) + ") since " + d(I(b, 5)) + " in force after the truce e" +
                                       d(ue));
            }
        }
    }
    return out;
}

struct I4Result {
    std::vector<std::string> problems;
    std::vector<std::string> ordered_lines;   // `e<id> <sentence>` of every 71 and 85 with ordered 1, ascending id
    std::int64_t battles = 0;
};
I4Result i4(const p508_check::World& w, const db::WorldReader& r) {
    I4Result out;
    const auto view = wh::HistoryView::load(r);
    REQUIRE_MESSAGE(view.ok(), view.error().message);
    for (const auto& [e, ev] : w.ev) {   // ascending id
        const std::string k = w.kind_of(e);
        if (k != "allied_battle" && k != "battle_led") continue;
        ++out.battles;
        const std::string s = wh::render_event(view.value(), e);
        const std::int64_t ordered = w.val(e, "ordered").value_or(0);
        if (s.find(", with ") != std::string::npos && s.find(" at its side") != std::string::npos) {
            out.problems.push_back("e" + d(e) + " holds ', with ' and ' at its side': " + s);
        }
        if (ordered == 1) {
            if (s.find(" fought on the winning side; ") == std::string::npos) {
                out.problems.push_back("e" + d(e) + " (ordered 1) lacks ' fought on the winning side; ': " + s);
            }
            out.ordered_lines.push_back("e" + d(e) + " " + s);
        } else if (s.find(" fought on the winning side") != std::string::npos) {
            out.problems.push_back("e" + d(e) + " (ordered 0) names the winning side: " + s);
        }
    }
    return out;
}

void check_i3_i4(const std::string& path, const std::string& name, I4Result* keep = nullptr) {
    CAPTURE(name);
    const db::WorldReader r = chrono_test::open_world(path);
    const p508_check::World w = p508_check::world_of_file(r);
    const I3Result a = i3(w);
    CHECK(a.problems == std::vector<std::string>{});
    const I4Result b = i4(w, r);
    CHECK(b.problems == std::vector<std::string>{});
    MESSAGE(name << ": rebellion wars " << a.rebellion_wars << ", ended by a truce " << a.truces << "; 71 and 85 "
                 << b.battles << ", naming an order " << b.ordered_lines.size());
    if (keep != nullptr) *keep = b;
}

TEST_CASE("P6-01 I3, I4, 11.3: geo-seed-42-512's 71 and 85 naming an order equal the reference's sentences") {
    I4Result b;
    check_i3_i4(chrono_test::world({42, "", 512, 6000, "all", "", 1}), "geo-seed-42-512", &b);
    CHECK(b.ordered_lines.size() >= 3U);   // e295, e359 and e564 at 0.42.0 (spec 1)
    const std::string want = stage_golden("table allied_order_sentences");
    REQUIRE_MESSAGE(want != "<none>", "p6-01-followups.txt has no world case (recorded with --inputs)");
    CHECK(d(static_cast<std::int64_t>(b.ordered_lines.size())) + " " + lines_hash(b.ordered_lines) == want);
    // P6-02 (0.44.0) moves the event ids (e295, e359 and e564 at 0.42.0); the lines and their hash above are the
    // reference's, so only their form is checked here
    for (const std::string& l : b.ordered_lines) CHECK_MESSAGE(l.rfind("e", 0) == 0, l);
}

TEST_CASE("P6-01 I3, I4: hist-span-2000-512") {
    check_i3_i4(chrono_test::world({7, "", 512, 2000, "all", "", 1}), "hist-span-2000-512");
}

// --- 8.2: witnesses ---------------------------------------------------------------------------------------------------

// alliances-small (P5-04 18.3 with the shipped vassalage; history_alliances_property_test.cpp's content) on a stress
// geography with every race present.
const wd::ContentSet& alliances_small() {
    static const wd::ContentSet c = p503api::with_history(
        p503api::with_history(conflict_test::stress_content(), "alliances",
                              {{"form_foe_permille", V(1000)}, {"form_fear_permille", V(1000)},
                               {"form_trade_permille", V(1000)}, {"form_friend_permille", V(1000)},
                               {"form_max_permille", V(1000)}, {"defend_permille", V(1000)},
                               {"refusals_to_break", V(1)}, {"term_years", V(10)}, {"trade_permille", V(1000)},
                               {"spoils_grant_permille", V(500)}, {"spoils_grant_min", V(300)},
                               {"spoils_grant_max", V(700)}, {"withheld_to_break", V(1)}, {"mine_permille", V(1000)},
                               {"mine_settlement_min", V(0)}}),
        "conflict", {{"allied_strain_permille", V(1000)}});
    return c;
}
std::map<std::string, std::int64_t> alliances_small_counts(std::uint64_t seed) {
    const conflict_test::CCase& c = conflict_test::conflict_case(("stress-" + d(static_cast<std::int64_t>(seed))).c_str());
    auto st = conflict_test::settings_of(c);
    st.races = chrono_test::races_of_text("all");
    const eng::HistoryInputs in = conflict_test::inputs_of(conflict_test::make_synthetic(seed), seed, st, alliances_small());
    const p503check::World w = p503check::world_of_run(p503api::history_stage(alliances_small(), in), in, alliances_small());
    return p504check::kind_counts(w);
}

// Recorded on this test's first run against 0.42.0 histories (linux-gcc-release; tests notes T-6).
const std::vector<std::int64_t> WITNESS_WITHHELD = {3, 5, 6, 7};   // P6-02 (0.44.0): seed 6 too (0.43.0: 3, 5, 7)
const std::vector<std::int64_t> WITNESS_SPURNED = {3, 5, 6, 7};   // P6-02 (0.44.0): seed 6 too (0.43.0: 3, 5, 7)

// 8.2: the stress geographies with settings in p3-06-conflict.txt (0 to 7, 9, 12 to 14; reading T-6: the fixture's
// usual size, the only seeds of 0 to 49 a C++ test can build); witnesses re-picked at 0.42.0 histories (= 0.43.0's, I1).
TEST_CASE("P6-01 8.2: alliances-small witnesses of spoils_withheld and alliance_spurned") {
    std::map<std::string, std::vector<std::int64_t>> seen;
    for (const std::uint64_t seed : {0U, 1U, 2U, 3U, 4U, 5U, 6U, 7U, 9U, 12U, 13U, 14U}) {
        const auto counts = alliances_small_counts(seed);
        for (const char* k : {"spoils_withheld", "alliance_spurned"}) {
            const auto it = counts.find(k);
            if (it != counts.end() && it->second > 0) seen[k].push_back(static_cast<std::int64_t>(seed));
        }
    }
    std::string s;
    for (const auto& [k, v] : seen) {
        s += " " + k + ":";
        for (const std::int64_t x : v) s += " " + d(x);
    }
    MESSAGE("alliances-small witnesses:" << s);
    CHECK(seen["spoils_withheld"] == WITNESS_WITHHELD);
    CHECK(seen["alliance_spurned"] == WITNESS_SPURNED);
}

}  // namespace

// --- slow --------------------------------------------------------------------------------------------------------------

TEST_SUITE("followups-p601-slow" * doctest::skip()) {

TEST_CASE("P6-01 I1 (slow): geo-seed-1-1024") {
    check_i1(chrono_test::world({1, "", 1024, 6000, "all", "", 1}), "geo-seed-1-1024");
}

TEST_CASE("P6-01 I3, I4 (slow): shipped seeds 0 to 9 at 1024") {
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        check_i3_i4(chrono_test::world({seed, "", 1024, 6000, "all", "", 1}), "seed " + d(static_cast<std::int64_t>(seed)) + " at 1024");
    }
}

}
