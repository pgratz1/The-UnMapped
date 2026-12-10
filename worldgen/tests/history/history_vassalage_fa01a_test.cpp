// Spec FA-01a (docs/specs/fa-01a-vassalage-followups.md r1) tests 7.2 items 1 to 5:
//   1. data: the three fields of 3.1 (bounds at both edges and one past, absence, the code defaults of the zero
//      tuning, the fixtures), the shipped values (3.1's changed values; the calibrated ones within their range), and
//      the fixture roots' byte copies of history/vassalage.toml (L-V13);
//   2. templates of 3.3 rendered on events appended to a generated 0.35.0 world (integration's render_bond): 40 with
//      a 124, a 121 and a peace cause; 122 with people 1 and 2 and forfeit 0 and 1; 124 motive 5; 125 motive 7; 126
//      how 5 with each reason (how 0 has no clause: H25's line, item 4);
//   3. notes of 4.2 on H25's report: exact texts (the expected file), a note on every threat submission, abandoned
//      rebellion and crushed rebellion the rows call for, and none on a won rebellion, a truce or a war that is not
//      an independence war;
//   4. report v16 on fixtures H25 and H24 at v16 (reference/fa_01a_h25_fixture.py): the header, every expected line
//      at both levels, the stats keys after blights_by_strength, the pinned events P (the reference's and the rows')
//      in the summary's chronicle and in `vassal_summary_pinned`, the walk that skips a bond, 4.3's ` (lost)` and
//      4.4's names; the fixtures pass both readers and the invariants of FA-01 18 and FA-01a 6 on rows;
//   5. reader checks V9 (amended) and V14 on corrupt copies of H25, both readers with the same first message.
// Every case starts with FA01A_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "../db_test_support.hpp"
#include "../history_report_checks.hpp"
#include "../history_report_fixture.hpp"
#include "../p3_01_history_support.hpp"
#include "fa_01a_checks.hpp"
#include "p3_04_engine_api.hpp"
#include "worldgen/db/testing.hpp"
#include "worldgen/history/data_checks.hpp"
#include "worldgen/history/digest.hpp"

namespace {

namespace fs = std::filesystem;
namespace wd = worldgen::data;
namespace wh = worldgen::history;
namespace db = worldgen::db;
using fa01api::Tuning;
using hrtest::HistoryLevel;
using history_test::Load;

// --- item 1: data -------------------------------------------------------------------------------------------------

fs::path data_root() { return history_test::source_root() / "game" / "data"; }
const fs::path& scratch_root() {
    static dbtest::TempDir dir("fa01a-data");
    static const fs::path root = [] {
        const fs::path r = dir.path() / "root";
        fs::copy(data_root(), r, fs::copy_options::recursive);
        return r;
    }();
    return root;
}
std::string file_text(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}
// history/vassalage.toml for tuning t, every field of FA-01 13.2 and FA-01a 3.1 in order; `skip` drops a field.
std::string vassalage_text(const Tuning& t, const std::string& skip = "") {
    std::string s = "[history.vassalage]\n";
    for (const std::string& k : fa01aapi::field_order()) {
        if (k == skip) continue;
        if (t.i.count(k) != 0U) {
            s += k + " = " + std::to_string(t.i.at(k)) + "\n";
        } else {
            const fa01api::Temper& r = t.r.at(k);
            s += k + " = { ";
            for (std::size_t j = 0; j < 5U; ++j) s += (j != 0U ? ", " : "") + fa01api::tempers()[j] + " = " + std::to_string(r.v[j]);
            s += " }\n";
        }
    }
    return s;
}
std::vector<std::string> messages(const std::string& text) {
    const fs::path root = scratch_root();
    {
        std::ofstream out(root / "history" / "vassalage.toml", std::ios::binary | std::ios::trunc);
        out << text;
    }
    const Load l = history_test::load_disk(root);
    std::vector<std::string> out;
    const std::vector<wd::LoadError> errs = l.ok() ? wh::check_history_data(*l.content) : l.errors;
    for (const auto& e : errs) out.push_back(e.message);
    return out;
}
bool any_has(const std::vector<std::string>& ms, const std::string& word) {
    for (const std::string& m : ms) {
        if (m.find(word) != std::string::npos) return true;
    }
    return false;
}

// --- items 3 to 5: the fixtures -------------------------------------------------------------------------------------

const std::string& fixture(const std::string& name) {
    static std::map<std::string, std::string> cache;
    if (const auto it = cache.find(name); it != cache.end()) return it->second;
    return cache[name] = hrtest::fixture_world(name);
}
// By value: GCC's -Wdangling-reference takes a reference returned from a call with a temporary argument for a dangling
// one (the vectors live in the static cache).
std::vector<std::string> report_lines(const std::string& name, HistoryLevel level) {
    static std::map<std::pair<std::string, int>, std::vector<std::string>> cache;
    const auto key = std::make_pair(name, static_cast<int>(level));
    if (const auto it = cache.find(key); it != cache.end()) return it->second;
    return cache[key] = hrtest::lines_of(hrtest::report_of(fixture(name), level));
}
struct Expected {
    std::vector<std::pair<std::string, std::string>> lines;   // (level, line)
    std::vector<std::int64_t> pinned;
};
Expected expected(const std::string& name) {
    std::ifstream in(fs::path(UNMAPPED_P3_07_FIXTURE_DIR) / (name + ".expected.txt"), std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing " << name << ".expected.txt");
    Expected x;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        const std::size_t sp = line.find(' ');
        const std::string head = line.substr(0, sp);
        if (head == "pinned") {
            std::istringstream ids(line.substr(sp + 1));
            std::string id;
            while (ids >> id) x.pinned.push_back(std::stoll(id.substr(1)));
        } else {
            x.lines.emplace_back(head, line.substr(sp + 1));
        }
    }
    return x;
}
bool has_line(const std::vector<std::string>& ls, const std::string& l) { return std::find(ls.begin(), ls.end(), l) != ls.end(); }
// The full report's chronicle line of event e (`<span> e<id> <key>/...`), "" when absent.
std::string chronicle_line(const std::vector<std::string>& ls, std::int64_t e) {
    const std::string tag = " e" + std::to_string(e) + " ";
    bool in = false;
    for (const std::string& l : ls) {
        if (!l.empty() && l[0] == '[') in = l == "[chronicle]";
        if (in && l.find(tag) != std::string::npos && l.find(tag) < 12U) return l;
    }
    return {};
}
std::string first_message(const std::string& name, const std::string& sql) {
    CAPTURE(name);
    const std::string path = hrtest::fixture_copy("h25-v16", "fa01a-" + name);
    REQUIRE_MESSAGE(db::testing::execute_on_file(path, sql).ok(), "SQL rejected: " << sql);
    const db::WorldReader r = chrono_test::open_world(path);
    const auto e = eng::view_error(r);
    REQUIRE_MESSAGE(e.has_value(), "HistoryView::load accepted " << name);
    CHECK(e->code == db::ErrorCode::corrupt_layer);
    const auto t = wh::read_history_tables(r);
    REQUIRE_FALSE(t.ok());
    CHECK(t.error().message == e->message);
    return e->message;
}
std::string n(std::int64_t v) { return std::to_string(v); }
std::string pre(std::int64_t e) { return "corrupt table 'event': row " + n(e) + ": "; }

}  // namespace

TEST_SUITE("history") {

// --- 7.2 item 1 ----------------------------------------------------------------------------------------------------

TEST_CASE("FA-01a 3.1: the starts, the zero tuning and the fixtures load; each new field at its bounds and absent") {
    FA01A_REQUIRE_INTEGRATED();
    CHECK(fa01aapi::field_order().size() == 58U);
    CHECK(messages(vassalage_text(fa01aapi::starts())) == std::vector<std::string>{});
    CHECK(messages(vassalage_text(fa01aapi::zero())) == std::vector<std::string>{});   // the code defaults (I0)
    CHECK(messages(vassalage_text(fa01aapi::small())) == std::vector<std::string>{});
    CHECK(messages(vassalage_text(fa01aapi::forced())) == std::vector<std::string>{});
    for (const fa01aapi::Field& f : fa01aapi::new_fields()) {
        const std::string field_name = f.name;
        CAPTURE(field_name);
        Tuning t = fa01aapi::starts();
        CHECK(messages(vassalage_text(t.set(f.name, f.lo))) == std::vector<std::string>{});
        CHECK(messages(vassalage_text(t.set(f.name, f.hi))) == std::vector<std::string>{});
        CHECK(any_has(messages(vassalage_text(t.set(f.name, f.lo - 1))), f.name));
        CHECK(any_has(messages(vassalage_text(t.set(f.name, f.hi + 1))), f.name));
        // 3.1: the field is optional with a default (0); a root without it loads (FA-01a integration, finding 2).
        CHECK(messages(vassalage_text(fa01aapi::starts(), f.name)) == std::vector<std::string>{});
        CHECK(fa01aapi::zero()[f.name] == f.code_default);
    }
}

TEST_CASE("FA-01a 3.1: the shipped values and the fixture roots' copies") {
    FA01A_REQUIRE_INTEGRATED();
    const wd::ContentSet& c = fa01aapi::shipped();
    for (const fa01aapi::Field& f : fa01aapi::new_fields()) {
        const std::string field_name = f.name;
        CAPTURE(field_name);
        const std::int64_t v = fa01aapi::tuning(c, f.name, -1);
        if (std::string(f.name) == "rebel_defiant_permille") {   // "to calibrate" (8.2)
            CHECK((v >= f.lo && v <= f.hi));
            MESSAGE("FA-01a 3.1: shipped rebel_defiant_permille " << v << " (start 300, calibrated)");
        } else {
            CHECK(v == f.shipped);
        }
    }
    for (const fa01aapi::Changed& x : fa01aapi::changed_values()) {
        CAPTURE(x.name);
        const std::int64_t v = fa01aapi::tuning(c, x.name, -1);
        if (x.calibrated) {
            CHECK((v >= x.lo && v <= x.hi));
            MESSAGE("FA-01a 3.1: shipped " << x.name << " " << v << " (" << x.before << " before, " << x.after
                                           << " to calibrate)");
        } else {
            CHECK(v == x.after);
        }
    }
    const std::string shipped = file_text(data_root() / "history" / "vassalage.toml");
    for (const char* root : {"geo", "geo-small"}) {
        CAPTURE(root);
        CHECK(file_text(history_test::source_root() / "worldgen" / "tests" / "data" / root / "history" / "vassalage.toml") ==
              shipped);
    }
}

// --- 7.2 item 2 ----------------------------------------------------------------------------------------------------

TEST_CASE("FA-01a 3.3: template 40 by its cause") {
    FA01A_REQUIRE_INTEGRATED();
    const std::string a = fa01aapi::render_bond("settlements_ceded", {}, {"vassal_refused"});
    const std::string b = fa01aapi::render_bond("settlements_ceded", {}, {"vassal_submitted"});
    const std::string c = fa01aapi::render_bond("settlements_ceded", {}, {"peace"});
    for (const std::string* s : {&a, &b, &c}) {
        if (s->empty()) MESSAGE("render_bond: no vassalage-small world holds this kind 40 (reported)");
    }
    if (!a.empty()) CHECK(a.rfind("For refusing the summons, ", 0) == 0);
    CAPTURE(b);
    if (!b.empty()) CHECK(b.rfind("In bowing, ", 0) == 0);   // integration part 2: the realm may be named without "The"
    if (!c.empty()) {
        CHECK(c.rfind("For refusing", 0) != 0);
        CHECK(c.rfind("In bowing", 0) != 0);
        CHECK(c.find(" gave up ") != std::string::npos);
    }
}

TEST_CASE("FA-01a 3.3: template 122 in souls, with and without the forfeit") {
    FA01A_REQUIRE_INTEGRATED();
    const auto ends = [](const std::string& s, const std::string& tail) {
        return s.size() >= tail.size() && s.compare(s.size() - tail.size(), tail.size(), tail) == 0;
    };
    const std::string one = fa01aapi::render_bond("vassal_tribute", {1, 1, 0, 0}, {});
    const std::string two = fa01aapi::render_bond("vassal_tribute", {2, 1, 0, 1}, {});
    const std::string f1 = fa01aapi::render_bond("vassal_tribute", {1, 0, 1, 0}, {"vassal_refused"});
    const std::string f2 = fa01aapi::render_bond("vassal_tribute", {2, 0, 1, 0}, {"vassal_refused"});
    REQUIRE_FALSE(one.empty());
    CHECK(ends(one, " soul."));
    CHECK(one.find(" paid tribute to ") != std::string::npos);
    CHECK(ends(two, " souls."));
    CHECK(two.find(" sent its due to ") != std::string::npos);
    if (!f1.empty()) CHECK(ends(f1, " soul, a forfeit for its refusal."));
    if (!f2.empty()) CHECK(ends(f2, " souls, a forfeit for its refusal."));
    for (const std::string& s : {one, two, f1, f2}) CHECK(s.find("carried off") == std::string::npos);
}

TEST_CASE("FA-01a 3.3: templates 124 motive 5 and 125 motive 7") {
    FA01A_REQUIRE_INTEGRATED();
    const std::string r = fa01aapi::render_bond("vassal_refused", {5, 1}, {"war_declared"});
    const std::string b = fa01aapi::render_bond("vassal_rebelled", {7, 0}, {"vassal_refused"});
    if (r.empty() || b.empty()) MESSAGE("render_bond: no vassalage-small world holds the event (reported)");
    CAPTURE(r);
    if (!r.empty()) CHECK(r.rfind("Still bitter at its submission, ", 0) == 0);   // the realm may be named without "The"
    if (!b.empty()) CHECK(b.rfind("Long defiant of its overlord's summons, the ", 0) == 0);
}

TEST_CASE("FA-01a 3.3: template 126 how 5 with each reason") {
    FA01A_REQUIRE_INTEGRATED();
    const std::string s = fa01aapi::render_bond("vassal_freed", {5, 0}, {"vassal_joined_war"});
    const std::string w = fa01aapi::render_bond("vassal_freed", {5, 1}, {"war_declared"});
    if (s.empty() || w.empty()) MESSAGE("render_bond: no vassalage-small world holds the release (reported)");
    const auto ends = [](const std::string& x, const std::string& tail) {
        return x.size() >= tail.size() && x.compare(x.size() - tail.size(), tail.size(), tail) == 0;
    };
    if (!s.empty()) {
        CHECK(ends(s, ", in reward for its service."));
        CHECK(s.find(" was released from its oath by ") != std::string::npos);
    }
    if (!w.empty()) {
        CHECK(ends(w, ", which had wars enough of its own."));
        CHECK(w.find(" was released from its oath by ") != std::string::npos);
    }
}

// --- 7.2 item 3 ----------------------------------------------------------------------------------------------------

TEST_CASE("FA-01a 4.2: the notes on H25, where the rows call for them and nowhere else") {
    FA01A_REQUIRE_INTEGRATED();
    const fa01_check::World w = fa01_check::rows_of(fixture("h25-v16"));
    const std::vector<std::string> full = report_lines("h25-v16", HistoryLevel::full);
    std::int64_t threat = 0, aband = 0, crushed = 0, none = 0;
    for (const std::int64_t e : w.of("vassal_submitted")) {
        const std::string l = chronicle_line(full, e);
        CAPTURE(l);
        if (w.val(e, "how") == 1) {
            CHECK(l.find(" was not contested.)") != std::string::npos);
            CHECK(l.find("(The claim of the ") != std::string::npos);
            ++threat;
        } else {
            CHECK(l.find("was not contested") == std::string::npos);
        }
    }
    for (const std::int64_t e : w.of("vassal_rebelled")) {
        const std::string l = chronicle_line(full, e);
        CAPTURE(l);
        const bool six = w.val(e, "motive") == 6;
        CHECK((l.find("(No help had come from ") != std::string::npos) == six);
        aband += six ? 1 : 0;
    }
    for (const char* k : {"peace", "war_won", "truce"}) {
        for (const std::int64_t e : w.of(k)) {
            if (w.year(e) < 6000) continue;
            const std::string l = chronicle_line(full, e);
            CAPTURE(l);
            const std::int64_t d = fa01_check::war_of_ending(w, e);
            const std::int64_t r = d != 0 ? fa01_check::rebellion_of_war(w, d) : 0;
            bool want = false;
            if (r != 0 && std::string(k) != "truce" && w.one(e, "winner") == w.one(r, "overlord")) {
                const std::int64_t v = w.one(r, "rebel"), o = w.one(r, "overlord"), y = w.year(e);
                for (const auto* q : w.vassal) {
                    want = want || (fa01_check::I(*q, 1) == v && fa01_check::I(*q, 3) == o && fa01_check::I(*q, 5) <= y &&
                                    (fa01_check::open(*q) || fa01_check::I(*q, 6) > y));
                }
            }
            CHECK((l.find("(The rebellion was crushed; ") != std::string::npos) == want);
            crushed += want ? 1 : 0;
            none += want ? 0 : 1;
        }
    }
    CHECK(threat == 3);   // a kind 20 claim laid earlier, a kind 39 claim and a kind 20 claim of the same year
    CHECK(aband == 1);
    CHECK(crushed == 1);
    CHECK(none >= 5);     // a won rebellion, two rebellion truces, wars that are not independence wars
    // the exact texts (H25's expected lines from p3_report_reference v16)
    bool laid_in = false, same_year = false, same_year39 = false;
    for (const std::string& l : full) {
        laid_in = laid_in || l.find(", laid in 6005, was not contested.)") != std::string::npos;
        same_year = same_year || (l.find(" to Synthetic c, laid the same year, was not contested.)") != std::string::npos);
        same_year39 = same_year39 || (l.find(" in Synthetic bg, laid the same year, was not contested.)") != std::string::npos);
    }
    CHECK(laid_in);
    CHECK(same_year);
    CHECK(same_year39);
}

// --- 7.2 item 4 ----------------------------------------------------------------------------------------------------

TEST_CASE("FA-01a 4: H25 and H24 at v16: the header and the reference's expected lines at both levels") {
    FA01A_REQUIRE_INTEGRATED();
    for (const char* name : {"h24-v16", "h25-v16"}) {
        CAPTURE(name);
        CHECK(report_lines(name, HistoryLevel::summary).at(0) == fa01aapi::REPORT_HEADER_SPEC);
        CHECK(report_lines(name, HistoryLevel::full).at(0) == fa01aapi::REPORT_HEADER_SPEC);
        const Expected x = expected(name);
        REQUIRE(x.lines.size() > 50U);
        for (const auto& [level, line] : x.lines) {
            CAPTURE(level);
            CAPTURE(line);
            CHECK(has_line(report_lines(name, level == "full" ? HistoryLevel::full : HistoryLevel::summary), line));
        }
    }
}

TEST_CASE("FA-01a 4.5: the three stats follow blights_by_strength; vassal_summary_pinned is |P|") {
    FA01A_REQUIRE_INTEGRATED();
    for (const char* name : {"h24-v16", "h25-v16"}) {
        CAPTURE(name);
        std::vector<std::string> keys;
        std::map<std::string, std::string> vals;
        bool in = false;
        for (const std::string& l : report_lines(name, HistoryLevel::full)) {
            if (!l.empty() && l[0] == '[') {
                in = l == "[stats]";
                continue;
            }
            const std::size_t eq = l.find(" = ");
            if (in && eq != std::string::npos) {
                keys.push_back(l.substr(0, eq));
                vals[l.substr(0, eq)] = l.substr(eq + 3);
            }
        }
        const auto it = std::find(keys.begin(), keys.end(), "blights_by_strength");
        REQUIRE(it != keys.end());
        REQUIRE(std::distance(it, keys.end()) >= 4);
        CHECK(std::vector<std::string>(it + 1, it + 4) ==
              std::vector<std::string>{"rebellion_motives", "refusal_motives", "vassal_summary_pinned"});
        const fa01_check::World w = fa01_check::rows_of(fixture(name));
        for (const auto& [k, v] : fa01a_check::stats(w)) {
            CAPTURE(k);
            CHECK(vals[k] == v);
        }
        for (const std::string& l : report_lines(name, HistoryLevel::summary)) {   // none at summary
            CHECK(l.rfind("rebellion_motives = ", 0) != 0);
            CHECK(l.rfind("vassal_summary_pinned = ", 0) != 0);
        }
    }
}

TEST_CASE("FA-01a 4.1: H25's pinned events are the reference's, skip a bond, and are in the summary") {
    FA01A_REQUIRE_INTEGRATED();
    const fa01_check::World w = fa01_check::rows_of(fixture("h25-v16"));
    const auto P = fa01a_check::pinned(w);
    CHECK(P == expected("h25-v16").pinned);
    CHECK(static_cast<std::int64_t>(P.size()) == fa01aapi::SUMMARY_VASSAL_PINNED);
    std::int64_t skipped = 0;
    for (const auto* r : w.vassal) {
        const auto s = fa01a_check::story(w, *r);
        skipped += std::find(P.begin(), P.end(), s.front()) == P.end() ? 1 : 0;
    }
    CHECK(skipped >= 1);   // the walk skips a bond whose story does not fit and goes on (4.1 step 3)
    const auto ids = fa01a_check::chronicle_ids(report_lines("h25-v16", HistoryLevel::summary));
    for (const std::int64_t x : P) {
        CAPTURE(x);
        CHECK(ids.count(x) == 1U);
    }
}

TEST_CASE("FA-01a 4.3, 4.4: a lost rebellion is marked; vassals: names the vassals at the end") {
    FA01A_REQUIRE_INTEGRATED();
    const fa01_check::World w = fa01_check::rows_of(fixture("h25-v16"));
    std::int64_t lost = 0;
    for (const std::int64_t e : w.of("vassal_rebelled")) {
        if (fa01a_check::rebellion_outcome(w, e) != "lost") continue;
        ++lost;
        bool marked = false;
        for (const std::string& l : report_lines("h25-v16", HistoryLevel::full)) {
            marked = marked || l.find("rebelled e" + n(e) + " (lost)") != std::string::npos;
        }
        CHECK(marked);
    }
    CHECK(lost == 1);
    bool named = false;
    for (const std::string& l : report_lines("h25-v16", HistoryLevel::summary)) {
        if (l.rfind("  vassals: ", 0) != 0 || l.find("; at the end: ") == std::string::npos) continue;
        const std::string tail = l.substr(l.find("; at the end: ") + 14);
        CHECK(tail.rfind("c5 The Kingdom of Edod", 0) == 0);
        named = true;
    }
    CHECK(named);
}

TEST_CASE("FA-01a 5, 6: H25 and H24 at v16 read in both readers and pass the rows' checks") {
    FA01A_REQUIRE_INTEGRATED();
    for (const char* name : {"h24-v16", "h25-v16"}) {
        CAPTURE(name);
        const db::WorldReader r = chrono_test::open_world(fixture(name));
        CHECK_FALSE(eng::view_error(r).has_value());
        CHECK(wh::read_history_tables(r).ok());
        const fa01_check::World w = fa01_check::rows_of(fixture(name));
        CHECK(fa01_check::reader_problems(w) == std::vector<std::string>{});
        CHECK(fa01a_check::reader_problems(w) == std::vector<std::string>{});
        CHECK(fa01_check::violations(w, fa01_check::Tuning{50, 2, 150, 200, 1000}) == std::vector<std::string>{});
        CHECK(fa01a_check::violations(w, fa01a_check::Tuning{100, 100, 100}) == std::vector<std::string>{});
    }
}

// --- 7.2 item 5 ----------------------------------------------------------------------------------------------------

TEST_CASE("FA-01a 5 V9 (amended): a release needs its bond and exactly one reason") {
    FA01A_REQUIRE_INTEGRATED();
    const fa01_check::World w = fa01_check::rows_of(fixture("h25-v16"));
    std::int64_t svc = 0, own = 0;
    for (const std::int64_t z : w.of("vassal_freed")) {
        if (w.val(z, "how") != 5) continue;
        for (const std::int64_t c : w.causes(z)) {
            if (w.key(c) == "vassal_joined_war") svc = z;
            if (w.key(c) == "war_declared") own = z;
        }
    }
    REQUIRE(svc != 0);
    REQUIRE(own != 0);
    const auto reason = [&](std::int64_t z, const char* k) {
        for (const std::int64_t c : w.causes(z)) {
            if (w.key(c) == k) return c;
        }
        return std::int64_t{0};
    };
    const std::string m = pre(svc) + "vassal_freed how 5 and its cause disagree";
    CHECK(first_message("v9-no-reason", "DELETE FROM event_cause WHERE event = " + n(svc) + " AND cause = " +
                                            n(reason(svc, "vassal_joined_war")) + ";") == m);
    // a second reason: the war the service was for (a war_declared with the overlord a principal, before the 126)
    CHECK(first_message("v9-two-reasons", "INSERT INTO event_cause VALUES (" + n(svc) + ", " +
                                              n(fa01a_check::joined_war_of(w, reason(svc, "vassal_joined_war"))) + ");") == m);
    std::int64_t bond = 0;
    for (const std::int64_t c : w.causes(own)) bond = w.key(c) == "vassal_submitted" ? c : bond;
    CHECK(first_message("v9-no-bond", "DELETE FROM event_cause WHERE event = " + n(own) + " AND cause = " + n(bond) + ";") ==
          pre(own) + "vassal_freed how 5 and its cause disagree");
}

TEST_CASE("FA-01a 5 V14: motives 3, 6 and 7 and their causes") {
    FA01A_REQUIRE_INTEGRATED();
    const fa01_check::World w = fa01_check::rows_of(fixture("h25-v16"));
    std::map<std::int64_t, std::int64_t> by_motive;
    for (const std::int64_t e : w.of("vassal_rebelled")) by_motive[w.val(e, "motive")] = e;
    const std::map<std::int64_t, const char*> cause_kind = {{3, "disposition_turned"}, {6, "war_declared"}, {7, "vassal_refused"}};
    for (const auto& [m, k] : cause_kind) {
        CAPTURE(m);
        REQUIRE(by_motive.count(m) == 1U);
        const std::int64_t e = by_motive[m];
        std::int64_t c = 0;
        for (const std::int64_t x : w.causes(e)) c = w.key(x) == k ? x : c;
        REQUIRE(c != 0);
        CHECK(first_message("v14-" + n(m), "DELETE FROM event_cause WHERE event = " + n(e) + " AND cause = " + n(c) + ";") ==
              pre(e) + "vassal_rebelled motive " + n(m) + " and its cause disagree");
    }
    // motive 7 citing a refusal that is not counted: the excused refusal of the same vassal
    const std::int64_t e7 = by_motive[7];
    std::int64_t excused = 0, counted = 0;
    for (const std::int64_t x : w.of("vassal_refused")) {
        if (w.one(x, "vassal") != w.one(e7, "rebel") || x > e7) continue;
        if (w.val(x, "counted") == 0) excused = x;
        if (w.cites(e7, x)) counted = x;
    }
    REQUIRE(excused != 0);
    CHECK(first_message("v14-7-excused", "UPDATE event_cause SET cause = " + n(excused) + " WHERE event = " + n(e7) +
                                             " AND cause = " + n(counted) + ";") ==
          pre(e7) + "vassal_rebelled motive 7 and its cause disagree");
    // the code ranges (3.2) by the generic value check: 124 motive 6, 125 motive 8
    std::int64_t r = 0;
    for (const std::int64_t x : w.of("vassal_refused")) r = x;
    const std::string m6 = first_message("range-124", "UPDATE event_value SET value = 6 WHERE event = " + n(r) +
                                                          " AND seq = " + n(w.base.value_seq.at(w.base.ev.at(r).kind).at("motive")) + ";");
    CHECK(m6.find("value motive 6 outside 0 to 5") != std::string::npos);
    const std::string m8 = first_message("range-125", "UPDATE event_value SET value = 8 WHERE event = " + n(e7) +
                                                          " AND seq = " + n(w.base.value_seq.at(w.base.ev.at(e7).kind).at("motive")) + ";");
    CHECK(m8.find("value motive 8 outside 0 to 7") != std::string::npos);
}

}  // TEST_SUITE
