// Spec P5-11b (docs/specs/p5-11b-dark-deed.md r1) tests 14 items 1, 2 and 4 by hand and on the shipped data root:
//   - by hand (p5_11b_checks.hpp's p511b_f; these run before integration): 3.3's weighted pick at u = cumulative - 1
//     and u = cumulative for every deed of both tempers' starting weights, a zero weight never a candidate, tyranny
//     alone when nothing else is possible, the act by temper, deeds on and off; 5.3's q at n = 0, 1 and at the cap and
//     the term before the clamp; 7's artifacts_deed_fallback (each failure and its message); 10.4's summary order
//     (the reservation replacing two kept lines, one, none);
//   - on game/data (copied to a scratch directory, one file edited per case; P511B_REQUIRE_INTEGRATED()): the five
//     fields of 7 in order with their bounds and absence, artifacts_deed_fallback on the loader, the templates of 5.1,
//     5.2 and 6.2 (structure: tokens, values and cause maps, not the words) and the form `bare` refused on a
//     non-figure role.
//
// The rest of 14 items 2 to 4 (each deed's possibility edges in the engine's state, the commits, the war's answer, the
// Q4 wait, one deed per 117) is the engine's inside one step: the reference's replay checks it
// (worldgen/tests/reference/p5_11b_dark_deed_reference.py fixtures: invariant 2 replays every choice from the
// possible set, the weights and streams 131 and 132), and the property and reader tests check its consequences on rows
// (11 items 1, 3 to 5, 8).

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "../db_test_support.hpp"
#include "../p3_01_history_support.hpp"
#include "p5_11b_checks.hpp"
#include "worldgen/history/data_checks.hpp"

namespace {

namespace fs = std::filesystem;
namespace wd = worldgen::data;
using history_test::Load;
using p511b_f::cand_weight;
using p511b_f::pick_deed;

const std::vector<std::int64_t> WARLIKE = {500, 250, 100, 100, 0, 100, 50};    // 3.3 starts
const std::vector<std::int64_t> GRASPING = {0, 100, 300, 200, 200, 150, 50};
const std::set<std::int64_t> ALL = {1, 2, 3, 4, 5, 6, 7};

p511a_f::Cast cast_starts() {
    p511a_f::Cast t;
    t.ruler = 200;
    t.general = 200;
    t.hero = 200;
    const std::int64_t tem[5] = {50, -150, 100, -150, 250};
    for (std::size_t i = 0; i < 5U; ++i) t.temper[i] = tem[i];
    t.reign = 150;
    t.reign_long = 500;
    t.skill = 200;
    t.skill_min = 800;
    t.slayer = 200;
    t.max = 600;
    return t;
}

fs::path data_root() { return history_test::source_root() / "game" / "data"; }

std::string read_text(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}
// The file with the line that starts with `key = ` (or, for report.toml, the line holding `kind = "<key>"`) replaced
// by `line` (removed when `line` is empty).
std::string with_line(const std::string& file, const std::string& key, const std::string& line, bool report = false) {
    std::istringstream in(read_text(data_root() / file));
    std::string out, l;
    bool found = false;
    while (std::getline(in, l)) {
        const bool hit = report ? l.find("kind = \"" + key + "\"") != std::string::npos : l.rfind(key + " = ", 0) == 0;
        if (hit && !found) {
            found = true;
            if (!line.empty()) out += line + "\n";
            continue;
        }
        out += l + "\n";
    }
    REQUIRE_MESSAGE(found, file << " has no line " << key);
    return out;
}
std::string record_line(const std::string& field, const std::vector<std::int64_t>& w) {
    std::string s = field + " = { ";
    for (std::size_t i = 0; i < 7U; ++i) {
        s += (i ? ", " : "") + p511bapi::deed_words()[i] + " = " + std::to_string(w[i]);
    }
    return s + " }";
}

Load load_edited(const std::string& file, const std::string& text) {
    static int k = 0;
    static dbtest::TempDir dir("p511b-data");
    const fs::path root = dir.path() / ("root-" + std::to_string(++k));
    fs::copy(data_root(), root, fs::copy_options::recursive);
    {
        std::ofstream out(root / file, std::ios::binary | std::ios::trunc);
        out << text;
    }
    Load l = history_test::load_disk(root);
    fs::remove_all(root);
    return l;
}
std::vector<std::string> errors_of(const std::string& file, const std::string& text) {
    const Load l = load_edited(file, text);
    std::vector<std::string> out;
    const std::vector<wd::LoadError> errs = l.ok() ? worldgen::history::check_history_data(*l.content) : l.errors;
    for (const auto& e : errs) out.push_back(e.message);
    return out;
}
bool any_has(const std::vector<std::string>& ms, const std::string& word) {
    for (const std::string& m : ms) {
        if (history_test::contains(m, word)) return true;
    }
    return false;
}

const wd::ContentSet& shipped() {
    static const wd::ContentSet c = [] {
        Load l = history_test::load_disk(data_root());
        REQUIRE_MESSAGE(l.ok(), history_test::dump(l));
        return std::move(*l.content);
    }();
    return c;
}

p511b_f::Item item(std::int64_t id, bool evil, std::int64_t s, std::int64_t events = 0, std::int64_t holdings = 1) {
    p511b_f::Item x;
    x.id = id;
    x.evil = evil;
    x.s = s;
    x.events = events;
    x.holdings = holdings;
    return x;
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("P5-11b 3.3: the weighted pick at u = cumulative - 1 and u = cumulative (warlike starts, all possible)") {
    CHECK(cand_weight(WARLIKE, ALL) == 1100);
    // cumulative weights over the candidates 1, 2, 3, 4, 6, 7 (5 has weight 0): 500, 750, 850, 950, 1050, 1100
    const std::pair<std::int64_t, std::int64_t> edges[] = {{0, 1},   {499, 1}, {500, 2}, {749, 2},  {750, 3},  {849, 3},
                                                           {850, 4}, {949, 4}, {950, 6}, {1049, 6}, {1050, 7}, {1099, 7}};
    for (const auto& [u, want] : edges) {
        CAPTURE(u);
        CHECK(pick_deed(WARLIKE, ALL, u) == want);
    }
}

TEST_CASE("P5-11b 3.3: the grasping starts; a zero weight is never a candidate") {
    CHECK(cand_weight(GRASPING, ALL) == 1000);
    const std::pair<std::int64_t, std::int64_t> edges[] = {{0, 2},   {99, 2},  {100, 3}, {399, 3}, {400, 4}, {599, 4},
                                                           {600, 5}, {799, 5}, {800, 6}, {949, 6}, {950, 7}, {999, 7}};
    for (const auto& [u, want] : edges) {
        CAPTURE(u);
        CHECK(pick_deed(GRASPING, ALL, u) == want);
    }
    CHECK(pick_deed(GRASPING, {1, 7}, 0) == 7);   // war possible, weight 0: not a candidate
    CHECK(cand_weight(GRASPING, {1, 7}) == 50);
    CHECK(pick_deed(WARLIKE, {5, 7}, 0) == 7);    // suppress possible, warlike weight 0
}

TEST_CASE("P5-11b 3.3: a possibility removed shifts the cumulative weights; tyranny alone; the act by temper") {
    const std::set<std::int64_t> no_war = {2, 3, 4, 5, 6, 7};
    CHECK(cand_weight(WARLIKE, no_war) == 600);
    CHECK(pick_deed(WARLIKE, no_war, 249) == 2);
    CHECK(pick_deed(WARLIKE, no_war, 250) == 3);
    CHECK(pick_deed(WARLIKE, no_war, 549) == 6);
    CHECK(pick_deed(WARLIKE, no_war, 550) == 7);
    for (const auto* w : {&WARLIKE, &GRASPING}) {   // 7 is always in cand: nothing else possible gives tyranny
        CHECK(cand_weight(*w, {7}) == 50);
        CHECK(pick_deed(*w, {7}, 0) == 7);
        CHECK(pick_deed(*w, {7}, 49) == 7);
    }
    CHECK(pick_deed(WARLIKE, {}, 0) == 0);
    CHECK(p511b_f::act_of(1, 0) == 1);
    CHECK(p511b_f::act_of(1, 1) == 2);
    CHECK(p511b_f::act_of(3, 0) == 3);
    CHECK(p511b_f::act_of(3, 1) == 4);
    CHECK(p511b_f::deeds_on(WARLIKE));
    CHECK_FALSE(p511b_f::deeds_on(std::vector<std::int64_t>(7, 0)));
}

TEST_CASE("P5-11b 5.3: the rising sight at n = 0, 1, 2 and at the cap; the term before the clamp") {
    const p511a_f::Cast t = cast_starts();
    CHECK(p511b_f::repeat_term(0, 100, 300) == 0);
    CHECK(p511b_f::repeat_term(1, 100, 300) == 100);
    CHECK(p511b_f::repeat_term(3, 100, 300) == 300);
    CHECK(p511b_f::repeat_term(9, 100, 300) == 300);
    CHECK(p511b_f::q_ruler(t, 0, 0, 0, 100, 300) == 250);   // steady, short reign: P5-11a's q
    CHECK(p511b_f::q_ruler(t, 0, 0, 1, 100, 300) == 350);
    CHECK(p511b_f::q_ruler(t, 0, 0, 2, 100, 300) == 450);
    CHECK(p511b_f::q_ruler(t, 4, 500, 3, 100, 300) == 600);   // 450 + 150 + 300 clamped at cast_max 600
    CHECK(p511b_f::q_ruler(t, 1, 0, 0, 100, 300) == 50);      // warlike -150
    p511a_f::Cast low = t;
    low.ruler = 0;
    low.temper[1] = -400;
    CHECK(p511b_f::q_ruler(low, 1, 0, 2, 100, 300) == 0);     // -400 + 200 clamped at 0: the term is inside the clamp
    CHECK(p511b_f::q_ruler(low, 1, 0, 5, 100, 300) == 0);     // -400 + 300
    CHECK(p511b_f::q_bearer(t, 3, 800, 0, 2, 100, 300) == 600);   // 200 + 200 + 200
    CHECK(p511b_f::q_bearer(t, 4, 0, 0, 1, 100, 300) == 300);
    CHECK(p511b_f::q_bearer(t, 4, 0, 1, 0, 100, 300) == 400);     // the slayer bonus, n = 0
    CHECK(p511b_f::q_ruler(t, 0, 0, 5, 0, 300) == 250);           // cast_repeat_permille 0: off (I5)
}

TEST_CASE("P5-11b 7: artifacts_deed_fallback on hand records") {
    const std::string m = ": tyranny must be at least 1 when any deed weight is set";
    CHECK(p511b_f::fallback_messages(WARLIKE, GRASPING).empty());
    CHECK(p511b_f::fallback_messages(std::vector<std::int64_t>(7, 0), std::vector<std::int64_t>(7, 0)).empty());
    std::vector<std::int64_t> w = WARLIKE;
    w[6] = 0;
    CHECK(p511b_f::fallback_messages(w, GRASPING) == std::vector<std::string>{"deed_weight_warlike" + m});
    CHECK(p511b_f::fallback_messages(WARLIKE, {0, 0, 0, 0, 1, 0, 0}) == std::vector<std::string>{"deed_weight_grasping" + m});
    CHECK(p511b_f::fallback_messages({1, 0, 0, 0, 0, 0, 0}, {0, 1, 0, 0, 0, 0, 0}) ==
          std::vector<std::string>{"deed_weight_warlike" + m, "deed_weight_grasping" + m});
    CHECK(p511b_f::fallback_messages({0, 0, 0, 0, 0, 0, 1}, std::vector<std::int64_t>(7, 0)).empty());
}

TEST_CASE("P5-11b 10.4: the summary order and its two reserved lines") {
    using p511b_f::summary_order;
    std::vector<p511b_f::Item> ten_kept;
    for (std::int64_t i = 1; i <= 10; ++i) ten_kept.push_back(item(i, false, 6));
    auto a = ten_kept;
    a.push_back(item(11, false, 0, 0, 2));   // hoarded
    a.push_back(item(12, false, 2));         // buried
    CHECK(summary_order(a) == std::vector<std::int64_t>{11, 12, 1, 2, 3, 4, 5, 6});   // ranked first anyway
    std::vector<p511b_f::Item> b;
    for (std::int64_t i = 1; i <= 9; ++i) b.push_back(item(i, true, 6, 1));   // nine evil kept relics lead L
    b.push_back(item(10, false, 0));
    b.push_back(item(11, false, 1));
    CHECK(summary_order(b) == std::vector<std::int64_t>{1, 2, 3, 4, 5, 6, 10, 11});   // two kept lines replaced
    auto c = b;
    c.pop_back();
    CHECK(summary_order(c) == std::vector<std::int64_t>{1, 2, 3, 4, 5, 6, 7, 10});    // one replaced
    std::vector<p511b_f::Item> d;
    for (std::int64_t i = 1; i <= 8; ++i) d.push_back(item(i, true, 0, 1));
    for (std::int64_t i = 9; i <= 10; ++i) d.push_back(item(i, false, 2));
    CHECK(summary_order(d) == std::vector<std::int64_t>{1, 2, 3, 4, 5, 6, 7, 8});     // enough reserved already
    std::vector<p511b_f::Item> e;
    for (std::int64_t i = 1; i <= 8; ++i) e.push_back(item(i, false, 3));   // cast out (3) yields to a buried one
    e.push_back(item(9, false, 4));
    e.push_back(item(10, false, 2));
    CHECK(summary_order(e) == std::vector<std::int64_t>{10, 1, 2, 3, 4, 5, 6, 7});
    std::vector<p511b_f::Item> f = {item(1, false, 6, 0, 5), item(2, false, 6, 0, 2), item(3, true, 6, 2),
                                    item(4, true, 6, 5)};
    CHECK(summary_order(f) == std::vector<std::int64_t>{4, 3, 1, 2});   // evil by events, then holdings
}

TEST_CASE("P5-11b 7: history.artifacts' five fields in order, their records and bounds") {
    P511B_REQUIRE_INTEGRATED();
    const wd::Definition* d = shipped().find("history", "artifacts");
    REQUIRE(d != nullptr);
    const wd::Record& r = d->record;
    REQUIRE(r.size() == 37U);   // P5-11's 22, P5-11a's ten, then the five of 7 in this order
    CHECK(r.name_at(31U) == "corrupt_battle_permille");
    static const char* const names[5] = {"deed_weight_warlike", "deed_weight_grasping", "deed_betray_grudge",
                                         "cast_repeat_permille", "cast_repeat_max_permille"};
    for (std::size_t i = 0; i < 5U; ++i) CHECK(r.name_at(32U + i) == names[i]);
    std::vector<std::int64_t> ws[2];
    for (std::size_t k = 0; k < 2U; ++k) {
        const wd::Record& w = r.get_record(names[k]);
        REQUIRE(w.size() == 7U);
        for (std::size_t i = 0; i < 7U; ++i) {
            CHECK(w.name_at(i) == p511bapi::deed_words()[i]);
            const std::int64_t v = w.value_at(i).as_int();
            CHECK((v >= 0 && v <= 1000));
            ws[k].push_back(v);
        }
    }
    CHECK(p511b_f::fallback_messages(ws[0], ws[1]).empty());
    CHECK((r.get_int("deed_betray_grudge") >= 0 && r.get_int("deed_betray_grudge") <= 10000));
    CHECK((r.get_int("cast_repeat_permille") >= 0 && r.get_int("cast_repeat_permille") <= 1000));
    CHECK((r.get_int("cast_repeat_max_permille") >= 0 && r.get_int("cast_repeat_max_permille") <= 1000));
    // the starts of 7 (calibration may move the values; a change here is calibration's, not a defect)
    MESSAGE("deed_betray_grudge " << r.get_int("deed_betray_grudge") << ", cast_repeat_permille "
                                  << r.get_int("cast_repeat_permille") << ", cast_repeat_max_permille "
                                  << r.get_int("cast_repeat_max_permille"));
}

TEST_CASE("P5-11b 7: the bounds and absence of the five fields; all weights 0 accepted") {
    P511B_REQUIRE_INTEGRATED();
    const std::string f = "history/artifacts.toml";
    for (const auto& [key, bad] : std::vector<std::pair<std::string, std::string>>{
             {"deed_betray_grudge", "10001"}, {"cast_repeat_permille", "1001"}, {"cast_repeat_max_permille", "-1"}}) {
        CAPTURE(key);
        CHECK(any_has(errors_of(f, with_line(f, key, key + " = " + bad)), key));
        CHECK(any_has(errors_of(f, with_line(f, key, "")), key));   // required: absence refused
    }
    for (const char* key : {"deed_weight_warlike", "deed_weight_grasping"}) {
        CAPTURE(key);
        CHECK(any_has(errors_of(f, with_line(f, key, record_line(key, {1001, 0, 0, 0, 0, 0, 50}))), key));
        CHECK(any_has(errors_of(f, with_line(f, key, record_line(key, {-1, 0, 0, 0, 0, 0, 50}))), key));
        CHECK(any_has(errors_of(f, with_line(f, key, "")), key));
        CHECK(any_has(errors_of(f, with_line(f, key, std::string(key) + " = { war = 1, claim = 1, tyranny = 1 }")), key));
        CHECK(errors_of(f, with_line(f, key, record_line(key, std::vector<std::int64_t>(7, 0)))).empty());   // off (I5)
    }
}

TEST_CASE("P5-11b 7: artifacts_deed_fallback on the loader (each failure and its message)") {
    P511B_REQUIRE_INTEGRATED();
    const std::string f = "history/artifacts.toml";
    const std::string m = ": tyranny must be at least 1 when any deed weight is set";
    CHECK(any_has(errors_of(f, with_line(f, "deed_weight_warlike",
                                         record_line("deed_weight_warlike", {500, 250, 100, 100, 0, 100, 0}))),
                  "deed_weight_warlike" + m));
    CHECK(any_has(errors_of(f, with_line(f, "deed_weight_grasping",
                                         record_line("deed_weight_grasping", {0, 0, 0, 0, 1, 0, 0}))),
                  "deed_weight_grasping" + m));
    CHECK(errors_of(f, with_line(f, "deed_weight_grasping", record_line("deed_weight_grasping", {0, 0, 0, 0, 0, 0, 1})))
              .empty());   // tyranny alone is a valid record
}

TEST_CASE("P5-11b 5.1, 5.2, 6.2: the report entries (structure, not words)") {
    P511B_REQUIRE_INTEGRATED();
    const wd::Definition* d = shipped().find("history", "report");
    REQUIRE(d != nullptr);
    std::map<std::string, std::pair<std::int64_t, std::string>> ent;
    std::string last;
    for (const wd::Value& v : d->record.get_array("events")) {
        const wd::Record& r = v.as_record();
        ent[r.get_string("kind")] = {r.get_int("salience"), r.get_string("template")};
        last = r.get_string("kind");
    }
    REQUIRE(ent.count("tyranny") == 1U);
    CHECK(last == "monster_moved") /* P6-09a 8.1: kind 149 is the last */;   // P6-02 11.1: then 142 to 148; FA-04 12.1: then 136 to 141; FA-03 11.1: then 132 to 135;   // FA-01 14.1: kinds 121 to 128 follow 120; FA-02 11.1: then 129 to 131
    const std::pair<const char*, std::int64_t> sal[] = {{"tyranny", 45},         {"war_declared", 70}, {"claim", 35},
                                                        {"people_expelled", 40}, {"cult_suppressed", 50},
                                                        {"exiled", 25},          {"artifact_cast_out", 50}};
    for (const auto& [k, s] : sal) {
        CAPTURE(k);
        CHECK(ent[k].first == s);
    }
    const auto holds = [&](const char* kind, const std::vector<std::string>& parts) {
        CAPTURE(kind);
        for (const std::string& p : parts) {
            CAPTURE(p);
            CHECK(ent[kind].second.find(p) != std::string::npos);
        }
    };
    holds("tyranny", {"{@causes:artifact_corrupted=", "{civilization}{civilization:under} {act?"});
    holds("war_declared", {"over {@region}{@causes:artifact_corrupted="});
    holds("claim", {"{@causes:artifact_corrupted=", "}{claimant} laid claim to {@region}"});
    holds("people_expelled", {"{turned?", "{civilization}{civilization:under} drove them out of {settlement}"});
    holds("cult_suppressed", {"{@causes:artifact_corrupted=", "}{civilization}{civilization:under} put down {faction}"});
    holds("exiled", {"{driven?", "{hosted?"});
    holds("battle_led", {"{@region}{@causes:bearer_corrupted="});
    holds("sacked", {"{defender}{@causes:bearer_corrupted="});
    holds("artifact_cast_out", {"{figure:bare}{role?", "saw the evil in {artifact}"});
    // 5.2: the motive choice has five words (code 4 added)
    const std::string& ab = ent["alliance_betrayed"].second;
    const std::size_t a = ab.find("{motive?");
    REQUIRE(a != std::string::npos);
    const std::string choice = ab.substr(a, ab.find('}', a) - a);
    CHECK(std::count(choice.begin(), choice.end(), '|') == 4);
}

TEST_CASE("P5-11b 14 item 1: the form bare is refused on a non-figure role") {
    P511B_REQUIRE_INTEGRATED();
    const std::string f = "history/report.toml";
    const std::string line = "  { kind = \"tyranny\", salience = 45, template = \"{civilization:bare} did a dark deed.\" },";
    CHECK(any_has(errors_of(f, with_line(f, "tyranny", line, true)), "bare"));
    const std::string ok = "  { kind = \"tyranny\", salience = 45, template = \"{ruler:bare} did a dark deed.\" },";
    // a figure role: the form is known; the role may have no participant, which 8.2 may refuse for a plain form
    const auto errs = errors_of(f, with_line(f, "tyranny", ok, true));
    CHECK_FALSE(any_has(errs, "form 'bare' needs"));
}

}  // TEST_SUITE
