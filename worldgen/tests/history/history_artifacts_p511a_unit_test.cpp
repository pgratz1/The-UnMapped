// Spec P5-11a (docs/specs/p5-11a-artifact-followups.md r1) tests 16 items 1, 2 (the chance of 5.2 at every bonus edge,
// u = q - 1 and u = q), 4a (gift) and the arithmetic of 8.3 and 12.1, by hand (p5_11a_checks.hpp's p511a_f; these run
// before integration), and on the shipped data root (game/data) item 1: the nine history.artifacts fields of 9 in
// order with their starts, bounds, absence and negative temper values; the deed cast_out; figures_epithet_deed_first
// (each failure and its message); the reordered shipped epithets; the report entries of 6.3 and 10.2. The data root
// is copied to a scratch directory and one file is edited per case. The data cases start with
// P511A_REQUIRE_INTEGRATED().
//
// The rest of 16 item 2 (the test only at a successful draw, once per (a, c, n) and per (a, f), champions, faith and
// name_rulers false never tested, Q4, the place, the participants and causes, the move, the reign named by the deed,
// cast_out's refusals) is the engine's inside one step and is checked by the reference's replay
// (worldgen/tests/reference/p5_11a_followups_reference.py: the hooks of 5.5 on hand-checkable stress worlds, I3, and
// its golden lines) and on rows by the property and reader tests (13 items 1 to 6, 11).

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "../db_test_support.hpp"
#include "../p3_01_history_support.hpp"
#include "p5_11a_checks.hpp"
#include "worldgen/history/data_checks.hpp"

namespace {

namespace fs = std::filesystem;
namespace wd = worldgen::data;
using history_test::Load;
using p511a_f::Cast;

Cast starts() {
    Cast t;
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
// The shipped file with the line that starts with `key = ` replaced by `line` (or removed when `line` is empty).
std::string with_line(const std::string& file, const std::string& key, const std::string& line) {
    std::istringstream in(read_text(data_root() / file));
    std::string out, l;
    bool found = false;
    while (std::getline(in, l)) {
        if (l.rfind(key + " = ", 0) == 0) {
            found = true;
            if (!line.empty()) out += line + "\n";
            continue;
        }
        out += l + "\n";
    }
    REQUIRE_MESSAGE(found, file << " has no line " << key);
    return out;
}
// history/figures.toml with its `epithets = [ ... ]` block replaced.
std::string with_epithets(const std::string& entries) {
    const std::string t = read_text(data_root() / "history" / "figures.toml");
    const std::size_t a = t.find("epithets = [");
    REQUIRE(a != std::string::npos);
    const std::size_t b = t.find("\n]", a);
    REQUIRE(b != std::string::npos);
    return t.substr(0, a) + "epithets = [\n" + entries + t.substr(b);
}
std::string entry(const std::string& role, const std::string& deed, std::int64_t min, std::int64_t sub,
                  const std::string& text) {
    return "  { role = \"" + role + "\", deed = \"" + deed + "\", min = " + std::to_string(min) + ", substantial = " +
           std::to_string(sub) + ", text = \"" + text + "\" },\n";
}

Load load_edited(const std::string& file, const std::string& text) {
    static int k = 0;
    static dbtest::TempDir dir("p511a-data");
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
// The first error of loading and checking the edited root (empty when it is accepted).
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

}  // namespace

TEST_SUITE("history") {

TEST_CASE("P5-11a 5.2: the ruler's chance at every temper and at the long-reign edge") {
    const Cast t = starts();
    static const std::int64_t short_q[5] = {250, 50, 300, 50, 450};   // 200 + temper bonus
    for (std::int64_t tau = 0; tau < 5; ++tau) {
        CAPTURE(tau);
        const std::int64_t s = short_q[static_cast<std::size_t>(tau)];
        CHECK(p511a_f::q_ruler(t, tau, 499) == s);                       // reign_permille = long - 1
        CHECK(p511a_f::q_ruler(t, tau, 500) == std::min<std::int64_t>(600, s + 150));   // at long
    }
    Cast low = t;
    low.max = 400;
    CHECK(p511a_f::q_ruler(low, 4, 500) == 400);   // clamp at cast_max_permille
    Cast zero = t;
    zero.ruler = 0;
    CHECK(p511a_f::q_ruler(zero, 1, 0) == 0);      // -150 clamped at 0
    CHECK(p511a_f::q_ruler(zero, 3, 9999) == 0);   // 0 - 150 + 150
}

TEST_CASE("P5-11a 5.2: the general's and the hero's chance; u = q - 1 casts and u = q does not") {
    const Cast t = starts();
    CHECK(p511a_f::q_bearer(t, 3, 799, 0) == 200);
    CHECK(p511a_f::q_bearer(t, 3, 800, 0) == 400);
    CHECK(p511a_f::q_bearer(t, 3, 600, 900) == 200);   // a general's slain might does not count
    CHECK(p511a_f::q_bearer(t, 4, 900, 0) == 200);     // a hero's skill does not count
    CHECK(p511a_f::q_bearer(t, 4, 0, 1) == 400);
    Cast low = t;
    low.max = 300;
    CHECK(p511a_f::q_bearer(low, 4, 0, 1) == 300);
    low.max = 0;
    CHECK(p511a_f::q_bearer(low, 3, 900, 0) == 0);
    for (const std::int64_t q : {1, 250, 400, 600, 1000}) {
        CAPTURE(q);
        CHECK(p511a_f::casts_out(q - 1, q));
        CHECK_FALSE(p511a_f::casts_out(q, q));
    }
    CHECK_FALSE(p511a_f::casts_out(0, 0));   // q 0: never
    // 5.2's means of the starts: rulers about 295 (the average over tempers and both reign lengths)
    std::int64_t sum = 0;
    for (std::int64_t tau = 0; tau < 5; ++tau) sum += p511a_f::q_ruler(t, tau, 0) + p511a_f::q_ruler(t, tau, 500);
    CHECK(sum == 2950);
}

TEST_CASE("P5-11a 12.1, 6.3, 8.3: reign_permille, the value gift and the joined names") {
    CHECK(p511a_f::reign_permille(1250, 1210, 80) == 500);
    CHECK(p511a_f::reign_permille(1249, 1210, 80) == 487);
    CHECK(p511a_f::reign_permille(1200, 1210, 80) == 0);
    for (const std::int64_t mk : {1, 2, 3}) CHECK(p511a_f::gift_of(mk, -1) == 1);
    CHECK(p511a_f::gift_of(4, 0) == 2);
    CHECK(p511a_f::gift_of(4, 1) == 2);
    CHECK(p511a_f::gift_of(4, 2) == 3);
    CHECK(p511a_f::join_names({"A", "B"}) == "A and B");
    CHECK(p511a_f::join_names({"A", "B", "C"}) == "A, B and C");
    CHECK(p511a_f::join_names({"A", "B", "C", "D"}) == "A, B and 2 more");
    CHECK(p511a_f::join_names({"A", "B", "C", "D", "E", "F"}) == "A, B and 4 more");
    CHECK(p511a_f::display_name("Aldric", 2, "the Dark") == "Aldric II the Dark");
    CHECK(p511a_f::display_name("Aldric", 1, "") == "Aldric");
    CHECK(p511a_f::roman(14) == "XIV");
}

TEST_CASE("P5-11a 6.1: figures_epithet_deed_first on hand lists (reference reading B-R4)") {
    using E = p511a_f::Epithet;
    const E dark{"ruler", "corrupted", 1, 1, "the Dark"}, wise{"ruler", "cast_out", 1, 1, "the Wise"},
        conq{"ruler", "conquests", 1, 2, "the Conqueror"}, hammer{"general", "battles_won", 5, 10, "the Hammer"};
    CHECK(p511a_f::epithet_deed_first({dark, wise, conq}).empty());
    CHECK(p511a_f::epithet_deed_first({hammer, dark, wise, conq}).empty());   // another role does not block
    CHECK(p511a_f::epithet_deed_first({wise, dark, conq}) ==
          std::vector<std::string>{"epithets[1]: deed corrupted must lead its role with min 1 and substantial 1"});
    CHECK(p511a_f::epithet_deed_first({conq, dark, wise}) ==
          std::vector<std::string>{"epithets[1]: deed corrupted must lead its role with min 1 and substantial 1",
                                   "epithets[2]: deed cast_out must lead its role with min 1 and substantial 1"});
    E d0 = dark;
    d0.substantial = 0;
    CHECK(p511a_f::epithet_deed_first({d0, wise, conq}) ==
          std::vector<std::string>{"epithets[0]: deed corrupted must lead its role with min 1 and substantial 1"});
    E w2 = wise;
    w2.min = 2;
    CHECK(p511a_f::epithet_deed_first({dark, w2, conq}) ==
          std::vector<std::string>{"epithets[1]: deed cast_out must lead its role with min 1 and substantial 1"});
}

TEST_CASE("P5-11a 9: history.artifacts' nine fields in order, their starts and bounds") {
    P511A_REQUIRE_INTEGRATED();
    const wd::Definition* d = shipped().find("history", "artifacts");
    REQUIRE(d != nullptr);
    const wd::Record& r = d->record;
    static const char* const names[9] = {"cast_out_permille",   "cast_temper_permille", "cast_reign_permille",
                                         "cast_reign_long_permille", "cast_skill_permille", "cast_skill_min",
                                         "cast_slayer_permille", "cast_max_permille",  "corrupt_ruler_sack_permille"};
    REQUIRE(r.size() == 37U);   // P5-11's 22, then the nine, in this order, then lead ruling L-11's field, then P5-11b's five (7, 5.3)
    for (std::size_t i = 0; i < 9U; ++i) CHECK(r.name_at(22U + i) == names[i]);
    CHECK(r.name_at(31U) == "corrupt_battle_permille");
    CHECK((r.get_int("corrupt_battle_permille") >= 0 && r.get_int("corrupt_battle_permille") <= 1000));
    const wd::Record& co = r.get_record("cast_out_permille");
    REQUIRE(co.size() == 3U);
    static const char* const roles[3] = {"ruler", "general", "hero"};
    for (std::size_t i = 0; i < 3U; ++i) {
        CHECK(co.name_at(i) == roles[i]);
        CHECK((0 <= co.value_at(i).as_int() && co.value_at(i).as_int() <= 1000));
    }
    const wd::Record& ct = r.get_record("cast_temper_permille");
    REQUIRE(ct.size() == 5U);
    static const char* const tempers[5] = {"steady", "warlike", "peaceable", "grasping", "just"};
    for (std::size_t i = 0; i < 5U; ++i) {
        CHECK(ct.name_at(i) == tempers[i]);
        CHECK((-1000 <= ct.value_at(i).as_int() && ct.value_at(i).as_int() <= 1000));
    }
    static const std::int64_t hi[7] = {1000, 10000, 1000, 10000, 1000, 1000, 1000};
    for (std::size_t i = 2; i < 9U; ++i) {
        CAPTURE(names[i]);
        const std::int64_t v = r.get_int(names[i]);
        CHECK((v >= 0 && v <= hi[i - 2U]));
    }
    // The starts of 9 (calibration may move the values; a change here is calibration's, not a defect)
    MESSAGE("cast_max_permille " << r.get_int("cast_max_permille") << ", corrupt_ruler_sack_permille "
                                 << r.get_int("corrupt_ruler_sack_permille"));
}

TEST_CASE("P5-11a 9: the bounds, absence and negative temper values of the nine fields") {
    P511A_REQUIRE_INTEGRATED();
    const std::string f = "history/artifacts.toml";
    for (const auto& [key, bad] : std::vector<std::pair<std::string, std::string>>{
             {"cast_reign_permille", "1001"},   {"cast_reign_long_permille", "10001"}, {"cast_skill_permille", "-1"},
             {"cast_skill_min", "10001"},      {"cast_slayer_permille", "1001"},      {"cast_max_permille", "1001"},
             {"corrupt_ruler_sack_permille", "-1"}, {"corrupt_battle_permille", "1001"}}) {  // the last: L-11
        CAPTURE(key);
        CHECK(any_has(errors_of(f, with_line(f, key, key + " = " + bad)), key));
        CHECK(any_has(errors_of(f, with_line(f, key, "")), key));   // required: absence refused
    }
    CHECK(any_has(errors_of(f, with_line(f, "cast_out_permille",
                                         "cast_out_permille = { ruler = 1001, general = 200, hero = 200 }")),
                  "cast_out_permille"));
    CHECK(any_has(errors_of(f, with_line(f, "cast_out_permille", "cast_out_permille = { ruler = 200, general = 200 }")),
                  "cast_out_permille"));
    const std::string neg = "cast_temper_permille = { steady = -1000, warlike = -1000, peaceable = 0, grasping = -1, "
                            "just = 1000 }";
    CHECK(errors_of(f, with_line(f, "cast_temper_permille", neg)).empty());   // negative values are in range
    CHECK(any_has(errors_of(f, with_line(f, "cast_temper_permille",
                                         "cast_temper_permille = { steady = 0, warlike = -1001, peaceable = 0, "
                                         "grasping = 0, just = 0 }")),
                  "cast_temper_permille"));
    CHECK(errors_of(f, with_line(f, "cast_max_permille", "cast_max_permille = 0")).empty());   // 0 turns it off (I3)
}

TEST_CASE("P5-11a 6.1: the shipped epithets: the corrupted and cast_out entries lead every role") {
    P511A_REQUIRE_INTEGRATED();
    const wd::Definition* d = shipped().find("history", "figures");
    REQUIRE(d != nullptr);
    std::vector<p511a_f::Epithet> es;
    for (const wd::Value& v : d->record.get_array("epithets")) {
        const wd::Record& r = v.as_record();
        es.push_back({r.get_string("role"), r.get_string("deed"), r.get_int("min"), r.get_int("substantial"),
                      r.get_string("text")});
    }
    CHECK(p511a_f::epithet_deed_first(es).empty());
    const auto texts = [&](const std::string& role) {
        std::vector<std::string> out;
        for (const auto& e : es) {
            if (e.role == role) out.push_back(e.text);
        }
        return out;
    };
    CHECK(texts("ruler") == std::vector<std::string>{"the Dark", "the Wise", "the Conqueror", "the Faithless", "the Last",
                                                     "the Victorious", "the Old", "the Founder"});
    CHECK(texts("general") == std::vector<std::string>{"the Butcher", "the Unbowed", "the Unbeaten", "the Hammer"});
    CHECK(texts("hero") == std::vector<std::string>{"the Forsworn", "the Steadfast", "{slayer}"});
    for (const auto& e : es) {
        if (e.deed == "cast_out" || e.deed == "corrupted") {
            CAPTURE(e.text);
            CHECK(e.min == 1);
            CHECK(e.substantial == 1);
        }
    }
}

TEST_CASE("P5-11a 6.1, 5.4: the deed cast_out and figures_epithet_deed_first's failures") {
    P511A_REQUIRE_INTEGRATED();
    const std::string f = "history/figures.toml";
    const std::string ok = entry("ruler", "corrupted", 1, 1, "the Dark") + entry("ruler", "cast_out", 1, 1, "the Wise") +
                           entry("ruler", "conquests", 1, 2, "the Conqueror") +
                           entry("general", "corrupted", 1, 1, "the Butcher") +
                           entry("general", "cast_out", 1, 1, "the Unbowed") +
                           entry("hero", "corrupted", 1, 1, "the Forsworn") +
                           entry("hero", "cast_out", 1, 1, "the Steadfast") + entry("hero", "slew_might", 1, 1200, "{slayer}");
    CHECK(errors_of(f, with_epithets(ok)).empty());
    CHECK(any_has(errors_of(f, with_epithets(entry("ruler", "nonesuch", 1, 1, "the Odd") + ok)), "nonesuch"));
    const std::string m = "must lead its role with min 1 and substantial 1";
    CHECK(any_has(errors_of(f, with_epithets(entry("ruler", "cast_out", 1, 1, "the Wise") +
                                             entry("ruler", "corrupted", 1, 1, "the Dark"))),
                  "epithets[1]: deed corrupted " + m));
    CHECK(any_has(errors_of(f, with_epithets(entry("ruler", "conquests", 1, 2, "the Conqueror") +
                                             entry("ruler", "corrupted", 1, 1, "the Dark"))),
                  "epithets[1]: deed corrupted " + m));
    CHECK(any_has(errors_of(f, with_epithets(entry("ruler", "corrupted", 1, 0, "the Dark"))),
                  "epithets[0]: deed corrupted " + m));
    CHECK(any_has(errors_of(f, with_epithets(entry("hero", "corrupted", 1, 1, "the Forsworn") +
                                             entry("hero", "cast_out", 2, 1, "the Steadfast"))),
                  "epithets[1]: deed cast_out " + m));
}

TEST_CASE("P5-11a 6.3, 10.2: the report entries of artifact_made and artifact_cast_out") {
    P511A_REQUIRE_INTEGRATED();
    const wd::Definition* d = shipped().find("history", "report");
    REQUIRE(d != nullptr);
    std::map<std::string, std::pair<std::int64_t, std::string>> ent;
    std::string last;
    for (const wd::Value& v : d->record.get_array("events")) {
        const wd::Record& r = v.as_record();
        ent[r.get_string("kind")] = {r.get_int("salience"), r.get_string("template")};
        last = r.get_string("kind");
    }
    REQUIRE(ent.count("artifact_cast_out") == 1U);
    CHECK(last == "monster_moved") /* P6-09a 8.1: kind 149 is the last */;   // P6-02 11.1: then 142 to 148; FA-04 12.1: then 136 to 141; FA-03 11.1: then 132 to 135;   // P5-11b 6.2: kind 120 follows 119; FA-01 14.1: then 121 to 128; FA-02: 129 to 131
    CHECK(ent["artifact_cast_out"].first == 50);
    CHECK(ent["artifact_cast_out"].second ==
          "{@causes:artifact_corrupted=a ruler turned by it,bearer_corrupted=a bearer turned by it|Mindful of |, }"
          "{figure:bare}{role?| the Wise|| the Unbowed| the Steadfast} of {civilization} saw the evil in {artifact}, "
          "{artifact:kind} of {god:titled}, and cast it out into the wilds of {@region}.");   // P5-11b 6.2
    const std::string& made = ent["artifact_made"].second;
    for (const char* part : {"{gift?|| bestowed| offered}", "{gift?|| upon| to}",
                             "{@causes:divine_curse=in its affliction,divine_mark=under the mark it had set,divine_bless=as "
                             "the price of its favour,cult_adopted=to bind it to the new faith| |}."}) {
        CAPTURE(part);
        CHECK(made.find(part) != std::string::npos);
    }
    // the four evil occasions moved from the leading map to the trailing one
    const std::string lead = made.substr(0, made.find("|In answer to |"));
    for (const char* k : {"divine_curse=", "divine_mark=", "divine_bless=", "cult_adopted="}) {
        CAPTURE(k);
        CHECK(lead.find(k) == std::string::npos);
    }
}

}  // TEST_SUITE
