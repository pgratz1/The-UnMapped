// Spec FA-05 (docs/specs/fa-05-stage-close.md r1) 16.1 `worldgen-tests-close` and 16.2 items 1 to 7: the golden file
// fa-05-close.txt (the formula vectors of 5.1, 5.3, 10, 11, 6 recomputed by fa_05_checks.hpp's port, and the fields,
// catalogue and template lines against the adapter: run now), the data of 10 and 11 and the templates of 2.2 and 5
// (items 1, 4), the catalogue rows of 12 in a generated world and a 0.41.0 catalogue read without the new checks (item
// 1), H1 and the battles' orders on the rows of generated worlds (items 2, 3), the rendered text at each value (item
// 4), the reader checks O8, O15, the opener (G13, reading T-1) and V14 on corrupt copies in both readers (item 6),
// report v22 on fixture H31 (item 5) and the code-only fixes of 7 that have a seam (item 7). Every case that needs
// 0.42.0 starts with FA05_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "../db_test_support.hpp"
#include "../history_report_checks.hpp"
#include "../history_report_fixture.hpp"
#include "../p3_01_history_support.hpp"
#include "fa_03a_api.hpp"
#include "fa_05_checks.hpp"
#include "p3_04_engine_api.hpp"
#include "worldgen/core/sha256.hpp"
#include "worldgen/db/testing.hpp"
#include "worldgen/history/data_checks.hpp"
#include "worldgen/history/digest.hpp"
#include "worldgen/history/event_catalogue.hpp"

namespace {

namespace fs = std::filesystem;
namespace db = worldgen::db;
namespace wd = worldgen::data;
namespace wh = worldgen::history;
using fa03_f::d;
using history_test::Load;
using hrtest::HistoryLevel;
using p508_check::I;
using p508_check::Row;
using p508_check::S;

// --- the golden file -----------------------------------------------------------------------------------------------
std::vector<std::string> golden_lines() {
    std::ifstream in(history_test::source_root() / "worldgen" / "tests" / "golden" / "fa-05-close.txt", std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing golden/fa-05-close.txt");
    std::vector<std::string> out;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line[0] != '#') out.push_back(line);
    }
    return out;
}
std::map<std::string, std::string> tagged(const std::string& tag) {   // `<tag> <name> <rest>` -> name: rest
    std::map<std::string, std::string> m;
    for (const std::string& l : golden_lines()) {
        if (l.rfind(tag + " ", 0) != 0) continue;
        const std::string rest = l.substr(tag.size() + 1);
        const std::size_t sp = rest.find(' ');
        m[rest.substr(0, sp)] = rest.substr(sp + 1);
    }
    return m;
}
std::string one_line(const std::string& tag) {
    for (const std::string& l : golden_lines()) {
        if (l.rfind(tag + " ", 0) == 0) return l.substr(tag.size() + 1);
    }
    return "<none>";
}
std::string lines_hash(const std::vector<std::string>& xs) {
    std::string s;
    for (const std::string& x : xs) s += x + "\n";
    return worldgen::sha256_hex(std::vector<std::uint8_t>(s.begin(), s.end()));
}
std::string hash_of(const std::string& s) { return worldgen::sha256_hex(std::vector<std::uint8_t>(s.begin(), s.end())); }

// --- the data root (a scratch copy of game/data; each case edits one file) ----------------------------------------
fs::path data_root() { return history_test::source_root() / "game" / "data"; }
const fs::path& scratch_root() {
    static dbtest::TempDir dir("fa05-data");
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
void write(const fs::path& p, const std::string& text) {
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    out << text;
}
fs::path tuning_file() { return fs::path("history") / "orders.toml"; }
std::string with_line(const fs::path& rel, const std::string& key, const std::string& line) {
    std::istringstream in(file_text(data_root() / rel));
    std::string out, l;
    bool done = false;
    while (std::getline(in, l)) {
        if (l.rfind(key + " =", 0) == 0) {
            if (!line.empty()) out += line + "\n";
            done = true;
            continue;
        }
        out += l + "\n";
    }
    if (!done && !line.empty()) out += line + "\n";
    return out;
}
std::vector<std::string> load_messages(const std::map<fs::path, std::string>& files) {
    const fs::path root = scratch_root();
    for (const auto& [rel, text] : files) write(root / rel, text);
    const Load l = history_test::load_disk(root);
    std::vector<std::string> out;
    const std::vector<wd::LoadError> errs = l.ok() ? wh::check_history_data(*l.content) : l.errors;
    for (const auto& e : errs) out.push_back(e.message);
    for (const auto& [rel, text] : files) write(root / rel, file_text(data_root() / rel));
    return out;
}
bool any_has(const std::vector<std::string>& ms, const std::string& word) {
    return std::any_of(ms.begin(), ms.end(), [&](const std::string& m) { return m.find(word) != std::string::npos; });
}
std::string all_messages(const std::vector<std::string>& ms) {
    std::string s;
    for (const std::string& m : ms) s += "\n  " + m;
    return s;
}
// The template of report row `key` in game/data/history/report.toml (the TOML basic string, unescaped for \" only).
std::string report_template(const std::string& key) {
    const std::string report = file_text(data_root() / "history" / "report.toml");
    const std::size_t a = report.find("kind = \"" + key + "\"");
    if (a == std::string::npos) return "<no row>";
    const std::size_t t = report.find("template = \"", a);
    std::string out;
    for (std::size_t i = t + 12; i < report.size() && report[i] != '"'; ++i) {
        if (report[i] == '\\' && i + 1 < report.size()) ++i;
        out += report[i];
    }
    return out;
}
std::int64_t choice_words(const std::string& t, const std::string& key) {
    const std::size_t a = t.find("{" + key + "?");
    if (a == std::string::npos) return 0;
    std::int64_t depth = 0, n = 1;
    for (std::size_t i = a; i < t.size(); ++i) {
        if (t[i] == '{') ++depth;
        if (t[i] == '}' && --depth == 0) return n;
        if (t[i] == '|' && depth == 1) ++n;
    }
    return -1;
}

// --- the reader base: an orders-forced world at 512 (the seed of 0 to 2 with the most paths) ----------------------
struct Base {
    std::string path;
    fa04_check::World w;
    std::int64_t f137 = 0, named = 0, unnamed = 0, f132_occ = 0;
};
const Base& base() {
    static const Base b = [] {
        Base best;
        int best_n = -1;
        for (std::uint64_t seed = 0; seed < 3; ++seed) {
            Base x;
            x.path = fa05api::generated(seed, 512, fa05api::forced_content(), "forced");
            x.w = fa04_check::rows_of(x.path);
            const auto f137 = x.w.of("order_fought");
            x.f137 = f137.empty() ? 0 : f137.front();
            for (const std::int64_t bt : fa05_check::battles(x.w)) {
                if (x.named == 0 && x.w.v(bt, "ordered") == 1) x.named = bt;
                if (x.unnamed == 0 && x.w.v(bt, "ordered") == 0) x.unnamed = bt;
            }
            for (const std::int64_t e : x.w.of("guild_founded")) {
                if (x.f132_occ == 0 && x.w.v(e, "occasion") != 0) x.f132_occ = e;
            }
            const int k = (x.f137 != 0) + (x.named != 0) + (x.unnamed != 0) + (x.f132_occ != 0);
            if (k > best_n) {
                best_n = k;
                best = std::move(x);
            }
        }
        return best;
    }();
    return b;
}
bool lacking(std::int64_t id, const char* what) {
    if (id != 0) return false;
    MESSAGE("orders-forced seeds 0 to 2 at 512 hold no " << std::string(what) << ": case not run (reported)");
    return true;
}
std::string corrupt_of(const std::string& from, const std::string& name, const std::string& sql) {
    static dbtest::TempDir dir("fa05-corrupt");
    const std::string path = dir.file(name + ".db");
    dbtest::write_file(path, dbtest::read_file(from));
    REQUIRE_MESSAGE(db::testing::execute_on_file(path, sql).ok(), "SQL rejected: " << sql);
    return path;
}
// Both readers refuse with the same first error, which holds `form`; the port names the same row (13: the same first
// error in both readers; the port's merged order is FA-04a's, so only the presence of the message is required of it).
void refused_on(const std::string& from, const std::string& name, const std::string& sql, const std::string& form) {
    CAPTURE(name);
    CAPTURE(sql);
    const std::string path = corrupt_of(from, name, sql);
    const db::WorldReader r = chrono_test::open_world(path);
    const auto e = eng::view_error(r);
    REQUIRE_MESSAGE(e.has_value(), "HistoryView::load accepted " << name);
    CHECK(e->code == db::ErrorCode::corrupt_layer);
    const auto t = wh::read_history_tables(r);
    REQUIRE_FALSE(t.ok());
    CHECK(t.error().message == e->message);
    CHECK_MESSAGE(e->message.find(form) != std::string::npos, e->message);
    const auto port = fa05_check::reader_problems(fa04_check::rows_of(path));
    CHECK_MESSAGE(std::any_of(port.begin(), port.end(), [&](const std::string& m) { return m.find(form) != std::string::npos; }),
                  all_messages(port));
}
void refused(const std::string& name, const std::string& sql, const std::string& form) {
    refused_on(base().path, name, sql, form);
}
std::string set_value_in(const fa04_check::World& w, std::int64_t e, const std::string& key, std::int64_t v) {
    const std::int64_t kind = w.x.w.ev.at(e).kind;
    const std::int64_t seq = w.x.w.value_seq.at(kind).at(key);
    return "UPDATE event_value SET value = " + d(v) + " WHERE event = " + d(e) + " AND seq = " + d(seq) + ";";
}
std::string set_value(std::int64_t e, const std::string& key, std::int64_t v) { return set_value_in(base().w, e, key, v); }

// --- H31 ---------------------------------------------------------------------------------------------------------
const std::string& h31() {
    static const std::string path = hrtest::fixture_world("h31-v22");
    return path;
}
std::vector<std::string> report_lines(HistoryLevel level) {
    static std::map<int, std::vector<std::string>> cache;
    const int k = static_cast<int>(level);
    if (const auto it = cache.find(k); it != cache.end()) return it->second;
    return cache[k] = hrtest::lines_of(hrtest::report_of(h31(), level));
}
bool has_line(const std::vector<std::string>& ls, const std::string& l) { return std::find(ls.begin(), ls.end(), l) != ls.end(); }
bool has_part(const std::vector<std::string>& ls, const std::string& p) {
    return std::any_of(ls.begin(), ls.end(), [&](const std::string& l) { return l.find(p) != std::string::npos; });
}
bool has_start(const std::vector<std::string>& ls, const std::string& p) {
    return std::any_of(ls.begin(), ls.end(), [&](const std::string& l) { return l.rfind(p, 0) == 0; });
}

// The faction's name, the names of a battle's orders joined as {order:all} renders them (", " and " and ").
std::string faction_name(const fa04_check::World& w, std::int64_t o) {
    const auto it = w.x.w.faction.find(o);
    return it == w.x.w.faction.end() ? std::string() : S(*it->second, 1);
}
std::string names_all(const fa04_check::World& w, const std::vector<std::int64_t>& os) {
    std::string s;
    for (std::size_t i = 0; i < os.size(); ++i) {
        // integration: a name's leading "The" is lower case mid-sentence (P3-08), as the renderer writes it
        std::string n = faction_name(w, os[i]);
        if (n.rfind("The ", 0) == 0) n[0] = 't';
        s += (i == 0 ? "" : (i + 1 == os.size() ? " and " : ", ")) + n;
    }
    return s;
}

}  // namespace

TEST_SUITE("history") {

// --- 16.3: the golden file (run now) -------------------------------------------------------------------------------

TEST_CASE("FA-05 16.3: the formula vectors of the port equal the reference's (run now)") {
    const auto want = tagged("vector");
    const auto got = fa05_f::vectors();
    CHECK(want.size() == got.size());
    for (const auto& [name, lines] : got) {
        CAPTURE(name);
        REQUIRE_MESSAGE(want.count(name) == 1U, "golden/fa-05-close.txt has no vector " << name);
        CHECK(want.at(name) == std::to_string(lines.size()) + " " + lines_hash(lines));
    }
}

TEST_CASE("FA-05 10, 11, 12, 2.2, 5: the golden file's fields, kinds, templates and constants equal the adapter's (run now)") {
    std::string fields;
    for (const fa05api::Field& f : fa05api::close_fields()) fields += (fields.empty() ? "" : " ") + f.name + "=" + d(f.shipped);
    CHECK(one_line("fields") == fields);
    const auto kinds = tagged("kind");
    const fa05api::RoleAdd& r = fa05api::order_role();
    const fa05api::ValueAdd& v = fa05api::ordered_value();
    for (const fa05api::BattleKind& k : fa05api::battle_kinds()) {
        CAPTURE(k.key);
        REQUIRE(kinds.count(d(k.id)) == 1U);
        CHECK(kinds.at(d(k.id)) == k.key + " values +" + v.key + ":" + d(v.lo) + "-" + d(v.hi) + " roles +" + r.role + ":" +
                                         d(r.lo) + "-" + d(r.hi));
    }
    const fa05api::ValueAdd& o = fa05api::opener_value();
    CHECK(kinds.at("132") == "guild_founded values +" + o.key + ":" + d(o.lo) + "-" + d(o.hi) + " roles +");
    CHECK(kinds.at("137").find(",clause:0-3 roles ") != std::string::npos);
    const auto tpl = tagged("template");
    for (const auto& [k, t] : fa05api::battle_templates_043()) {   // P6-01 1
        CAPTURE(k);
        REQUIRE(tpl.count(d(k)) == 1U);
        CHECK(tpl.at(d(k)) == hash_of(t));
    }
    CHECK(tpl.at("137") == hash_of(fa05api::template_137()));
    for (const std::string k : {"132", "133", "135", "138", "139"}) CHECK(tpl.count(k) == 1U);
    const auto c = tagged("constant");
    CHECK(c.at("OCCASION_LATE_YEARS") == d(fa05api::OCCASION_LATE_YEARS));
    CHECK(c.at("SUMMARY_FAITH_PINNED") == d(fa05api::SUMMARY_FAITH_PINNED));
    CHECK(c.at("SUMMARY_ORDER_PINNED") == d(fa05api::SUMMARY_ORDER_PINNED));
    CHECK(c.at("header") == fa05api::REPORT_HEADER_SPEC);
}

TEST_CASE("FA-05 2.2, 5: the spec's worked figures (run now)") {
    CHECK(fa05_f::clause_of(0, 2) == 0);
    CHECK(fa05_f::clause_of(1, 2) == 3);
    CHECK(fa05_f::opener_of(3, 3900, 4000) == 3);    // exactly 100 years: fresh
    CHECK(fa05_f::opener_of(3, 3899, 4000) == 11);   // 101 years: stale
    CHECK(fa05_f::opener_of(0, 0, 4000) == 0);
    // 10: humans (A 4,932 to 5,006) at 1024 with E = 6000 get about 5,145 to 5,786
    CHECK(fa05_f::window_of(6000, 4932, 200, 800, true) == std::pair<std::int64_t, std::int64_t>{5145, 5786});
    CHECK(fa05_f::window_of(6000, 1100, 200, 800, true) == std::pair<std::int64_t, std::int64_t>{1200, 4800});
    CHECK(fa05_f::term_near(6, true, 2, 1, {{1, 2}}) == false);
    CHECK(fa05_f::term_near(6, true, 1, 1, {{1, 2}}) == true);
    CHECK(fa05_f::term_near(1, true, 2, 1, {{1, 2}}) == true);
    const std::string t22 = fa05api::battle_templates_042().at(22);
    CHECK(t22.find(std::string(fa05api::ORDER_CLAUSE) + "; {loser_dead?") != std::string::npos);
    const std::string t85 = fa05api::battle_templates_043().at(85);   // P6-01 1
    CHECK(t85.find("gave no quarter| and |}" + std::string(fa05api::ORDER_CLAUSE_ALLIED) + ";") != std::string::npos);
    CHECK(fa05_f::tribute_part(1, 1) == "; tribute 1 time, 1 person");
    CHECK(fa05_f::tribute_part(3, 40) == "; tribute 3 times, 40 people");
}

// --- 16.2 item 1: data and catalogue ------------------------------------------------------------------------------

TEST_CASE("FA-05 10, 11: the two fields in the shipped root after side_battle_max, shipped 1, bounds; each is required") {
    FA05_REQUIRE_INTEGRATED();
    const auto ok = load_messages({});
    REQUIRE_MESSAGE(ok.empty(), all_messages(ok));
    const std::string text = file_text(data_root() / tuning_file());
    std::size_t after = text.find("side_battle_max =");
    REQUIRE(after != std::string::npos);
    for (const fa05api::Field& f : fa05api::close_fields()) {
        CAPTURE(f.name);
        const std::size_t at = text.find(f.name + " =");
        REQUIRE(at != std::string::npos);
        CHECK(at > after);   // appended after side_battle_max, C1 first
        after = at;
        const auto edit = [&](std::int64_t x) {
            return load_messages({{tuning_file(), with_line(tuning_file(), f.name, f.name + " = " + std::to_string(x))}});
        };
        CHECK_MESSAGE(edit(f.lo).empty(), all_messages(edit(f.lo)));
        CHECK_MESSAGE(edit(f.hi).empty(), all_messages(edit(f.hi)));
        CHECK(any_has(edit(f.lo - 1), f.name));
        CHECK(any_has(edit(f.hi + 1), f.name));
        CHECK_FALSE(load_messages({{tuning_file(), with_line(tuning_file(), f.name, "")}}).empty());
    }
    const fa05api::CloseTuning t = fa05api::close_of(fa05api::shipped());
    CHECK(t.late_window == 1);      // lead ruling L-C1 (a no from Paul sets it to 0 before calibration: report)
    CHECK(t.hunt_seat_only == 1);
    // 3.2: allied_strain_permille moved down only, never below 100 (shipped 160 at 0.41.0)
    const std::string conflict = file_text(data_root() / "history" / "conflict.toml");
    const std::size_t a = conflict.find("allied_strain_permille = ");
    REQUIRE(a != std::string::npos);
    const std::int64_t asp = std::stoll(conflict.substr(a + 25));
    MESSAGE("allied_strain_permille (calibrated by 17.2): " << asp);
    CHECK(asp >= 100);
    CHECK(asp <= 160);
}

TEST_CASE("FA-05 2.2, 5: the report rows of the battle kinds, 132, 133, 135 and 137 to 139 hold the spec's text") {
    FA05_REQUIRE_INTEGRATED();
    for (const fa05api::BattleKind& k : fa05api::battle_kinds()) {
        CAPTURE(k.key);
        const std::string t = report_template(k.key);
        CHECK(t.find(std::string(fa05api::order_clause_of(k.id)) + std::string(fa05api::CASUALTY_OPEN)) != std::string::npos);
        CHECK(choice_words(t, "ordered") == 2);
        if (t != fa05api::battle_templates_043().at(k.id)) {
            MESSAGE("template differs from 0.41.0's with 2.2's clause (the clause itself is checked): " << t);
        }
    }
    CHECK(report_template("order_fought") == fa05api::template_137());
    CHECK(choice_words(report_template("order_fought"), "clause") == 4);
    for (const fa05api::Reword& r : fa05api::rewords()) {
        CAPTURE(r.kind);
        const std::string key = r.kind == 138   ? "order_seat_lost"
                                : r.kind == 139 ? "order_bereft"
                                : r.kind == 135 ? "guild_house_moved"
                                                : "chapter_opened";
        const std::string t = report_template(key);
        CHECK(t.find(r.becomes) != std::string::npos);
        CHECK(t.find(r.was) == std::string::npos);
    }
    const std::string t132 = report_template("guild_founded");
    CHECK(t132.find(fa05api::opener_choice()) != std::string::npos);
    CHECK(t132.find("{occasion?") == std::string::npos);
    CHECK(choice_words(t132, "opener") == 17);
    CHECK(t132.find(fa05api::opener_choice() + "{telling?in|at|within}") != std::string::npos);
    // 5.2: no role inside a choice word, no verb agreeing with a plural name
    for (const char* k : {"order_seat_lost", "order_bereft", "guild_house_moved", "chapter_opened"}) {
        CHECK(report_template(k).find("was disbanded") == std::string::npos);
        // integration: chapter_opened's how 5 keeps FA-03a's "long after it was driven out" (5.2 changes how 2 only)
        if (std::string_view(k) != "chapter_opened") CHECK(report_template(k).find("was driven") == std::string::npos);
        CHECK(report_template(k).find("was heard") == std::string::npos);
    }
}

TEST_CASE("FA-05 12: a generated world's catalogue rows hold the appended role and values at the next seq") {
    FA05_REQUIRE_INTEGRATED();
    const fa04_check::World w = fa04_check::rows_of(fa05api::generated(0, 512, fa05api::shipped(), "shipped"));
    const auto last_role = [&](std::int64_t kind) {
        std::int64_t best = 0;
        std::string name;
        for (const auto& [rname, seq] : w.x.w.role_seq.at(kind)) {
            if (seq > best) {
                best = seq;
                name = rname;
            }
        }
        return std::make_pair(name, best);
    };
    const auto last_value = [&](std::int64_t kind) {
        std::int64_t best = 0;
        std::string name;
        for (const auto& [vname, seq] : w.x.w.value_seq.at(kind)) {
            if (seq > best) {
                best = seq;
                name = vname;
            }
        }
        return std::make_pair(name, best);
    };
    for (const fa05api::BattleKind& k : fa05api::battle_kinds()) {
        CAPTURE(k.key);
        CHECK(last_role(k.id).first == "order");
        // P6-02 11.1 (0.44.0): `landing` and `gate` follow `ordered` on 22, 71 and 85.
        if (k.id == 23) {
            CHECK(last_value(k.id).first == "ordered");
        } else {
            CHECK(last_value(k.id).first == "gate");
            CHECK(w.x.w.value_seq.at(k.id).at("ordered") == last_value(k.id).second - 2);
        }
        for (const Row& r : w.x.w.rows("event_kind_role")) {
            if (I(r, 0) == k.id && S(r, 2) == "order") {
                CHECK(I(r, 3) == fa05api::order_role().type);
                CHECK(I(r, 4) == fa05api::order_role().lo);
                CHECK(I(r, 5) == fa05api::order_role().hi);
            }
        }
    }
    CHECK(last_value(132).first == "opener");
    CHECK(last_value(137).first == "clause");
    CHECK(last_value(137).second == 6);
    CHECK(static_cast<std::int64_t>(w.x.w.kid.size()) == fa05api::KINDS_SPEC);
    const auto meta = chrono_test::open_world(fa05api::generated(0, 512, fa05api::shipped(), "shipped"));
    CHECK_FALSE(eng::view_error(meta).has_value());
}

TEST_CASE("FA-05 13, 16.2 item 1: a world of 0.41.0's catalogue (H30) is read by both readers without the new checks") {
    FA05_REQUIRE_INTEGRATED();
    const std::string path = hrtest::fixture_world("h30-v21");
    const db::WorldReader r = chrono_test::open_world(path);
    CHECK_FALSE(eng::view_error(r).has_value());
    CHECK(wh::read_history_tables(r).ok());
    const fa04_check::World w = fa04_check::rows_of(path);
    for (const std::int64_t b : fa05_check::battles(w)) CHECK_FALSE(w.val(b, "ordered").has_value());
    CHECK(fa05_check::o15_problems(w) == std::vector<std::string>{});
    CHECK(fa05_check::o8_problems_042(w) == std::vector<std::string>{});
}

// --- 16.2 items 2, 3 on the rows of generated worlds ---------------------------------------------------------------

TEST_CASE("FA-05 1, 2.1 (items 2, 3): 137s in their battle's year; battles name the winner's orders (orders-forced 0 to 2)") {
    FA05_REQUIRE_INTEGRATED();
    std::map<std::string, std::int64_t> named_by_kind, n137_by_clause;
    std::int64_t in_last_year = 0, fallen_same_year = 0, unnamed = 0;
    for (std::uint64_t seed = 0; seed < 3; ++seed) {
        const fa04_check::World w = fa04_check::rows_of(fa05api::generated(seed, 512, fa05api::forced_content(), "forced"));
        CAPTURE(seed);
        CHECK(fa05_check::o15_problems(w) == std::vector<std::string>{});
        CHECK(fa04a_check::o14_problems(w) == std::vector<std::string>{});
        for (const std::int64_t b : fa05_check::battles(w)) {
            const std::vector<std::int64_t> os = fa05_check::battle_orders(w, b);
            if (os.empty()) {
                ++unnamed;
                CHECK(w.v(b, "ordered") == 0);
                continue;
            }
            ++named_by_kind[w.key(b)];
            CHECK(w.v(b, "ordered") == 1);
            CHECK(std::is_sorted(os.begin(), os.end()));
            const std::int64_t win = w.one(b, "winner"), lose = w.one(b, "loser");
            for (const std::int64_t o : os) {   // none on the loser's side: each serves the winner at the battle
                bool serves_winner = false, serves_loser = false;
                for (const Row* q : w.order_rows("serves", o)) {
                    if (!fa04_check::in_force_event(*q, b)) continue;
                    serves_winner = serves_winner || I(*q, 3) == win;
                    serves_loser = serves_loser || I(*q, 3) == lose;
                }
                CHECK(serves_winner);
                CHECK_FALSE(serves_loser);
            }
        }
        for (const std::int64_t e : w.of("order_fought")) {
            const std::int64_t b = fa05_check::battle_of(w, e);
            CHECK(w.year(e) == w.year(b));   // 1: H1
            CHECK(e > b);
            CHECK_FALSE(w.x.w.quiet(e));     // never in a quiet step
            ++n137_by_clause["clause " + d(w.v(e, "clause"))];
            in_last_year += w.year(e) == std::optional<std::int64_t>(w.x.E() - 1) ? 1 : 0;
            const auto cv = w.x.w.civ.find(w.one(e, "civilization"));
            if (cv != w.x.w.civ.end() && !p508_check::null_at(*cv->second, 8) && I(*cv->second, 8) == w.year(e)) {
                ++fallen_same_year;   // 16.2 item 2: the realm fell in conflict's T6 of the battle's step
            }
        }
    }
    std::string s;
    for (const auto& [k, n] : named_by_kind) s += " " + k + "=" + d(n);
    for (const auto& [k, n] : n137_by_clause) s += " " + k + "=" + d(n);
    MESSAGE("orders-forced 0 to 2: battles naming orders" << s << "; unnamed " << unnamed << "; 137 in E - 1 "
                                                           << in_last_year << ", realm fallen that year " << fallen_same_year
                                                           << " (the replay checks every record: check-world --replay)");
    CHECK_FALSE(named_by_kind.empty());
}

// --- 16.2 item 4: the rendered text at each value -----------------------------------------------------------------

TEST_CASE("FA-05 2.2, 5 (item 4): rendered battles, 137s, 132s, 133s and 135s on generated worlds follow their values") {
    FA05_REQUIRE_INTEGRATED();
    std::set<std::string> seen;
    for (std::uint64_t seed = 0; seed < 3; ++seed) {
        const std::string path = fa05api::generated(seed, 512, fa05api::forced_content(), "forced");
        const fa04_check::World w = fa04_check::rows_of(path);
        const db::WorldReader r = chrono_test::open_world(path);
        const auto view = wh::HistoryView::load(r);
        REQUIRE(view.ok());
        for (const std::int64_t b : fa05_check::battles(w)) {
            const std::string text = wh::render_event(view.value(), b);
            const std::vector<std::int64_t> os = fa05_check::battle_orders(w, b);
            CAPTURE(text);
            const bool allied = w.key(b) == "allied_battle" || w.key(b) == "battle_led";   // P6-01 1
            if (os.empty()) {
                CHECK(text.find(" at its side") == std::string::npos);
                CHECK(text.find(" fought on the winning side") == std::string::npos);
                continue;
            }
            CHECK(text.find(allied ? ", and " + names_all(w, os) + " fought on the winning side; "
                                   : ", with " + names_all(w, os) + " at its side; ") != std::string::npos);
            seen.insert(w.key(b) + " with " + (os.size() == 1U ? std::string("1") : std::string("2+")));
        }
        const std::vector<std::string> clause = {"", ", beneath the walls of its seat", ", in defence of its own hall",
                                                 ", before the gates it was sworn to keep"};
        for (const std::int64_t e : w.of("order_fought")) {
            const std::string text = wh::render_event(view.value(), e);
            CAPTURE(text);
            const std::int64_t c = w.v(e, "clause");
            REQUIRE(c >= 0);
            REQUIRE(c <= 3);
            if (c != 0) CHECK(text.find(clause[static_cast<std::size_t>(c)]) != std::string::npos);
            for (std::size_t i = 1; i < clause.size(); ++i) {
                if (static_cast<std::int64_t>(i) != c) CHECK(text.find(clause[i]) == std::string::npos);
            }
            CHECK((text.find(", and its charge turned the day") != std::string::npos) == (w.v(e, "decisive") == 1));
            seen.insert("137 clause " + d(c) + " decisive " + d(w.v(e, "decisive")));
        }
        for (const std::int64_t e : w.of("guild_founded")) {
            const std::string text = wh::render_event(view.value(), e);
            const std::int64_t op = w.v(e, "opener");
            CAPTURE(text);
            REQUIRE(op >= 0);
            REQUIRE(op <= 16);
            const std::string& word = fa05api::opener_words()[static_cast<std::size_t>(op)];
            if (!word.empty()) CHECK(text.rfind(word, 0) == 0);
            seen.insert(op > 8 ? "132 stale" : (op > 0 ? "132 fresh" : "132 none"));
        }
        for (const std::int64_t e : w.of("chapter_opened")) {
            if (w.v(e, "how") != 2) continue;
            CHECK(wh::render_event(view.value(), e).find(" came by word to ") != std::string::npos);
            seen.insert("133 how 2");
        }
        for (const std::int64_t e : w.of("guild_house_moved")) {
            const std::string text = wh::render_event(view.value(), e);
            if (w.v(e, "how") == 2) CHECK(text.find(" fled ") != std::string::npos);
            CHECK(text.find(" was driven from ") == std::string::npos);
            seen.insert("135 how " + d(w.v(e, "how")));
        }
        for (const std::int64_t e : w.of("order_seat_lost")) {
            CHECK(wh::render_event(view.value(), e).find("was disbanded") == std::string::npos);
        }
        for (const std::int64_t e : w.of("order_bereft")) {
            CHECK(wh::render_event(view.value(), e).find("was disbanded") == std::string::npos);
        }
    }
    std::string s;
    for (const std::string& p : seen) s += " [" + p + "]";
    MESSAGE("values rendered on orders-forced 0 to 2 (the rest by H31's sentences):" << s);
}

// --- 16.2 item 6: the reader checks --------------------------------------------------------------------------------

TEST_CASE("FA-05 13: the base world passes the readers and the port's checks") {
    FA05_REQUIRE_INTEGRATED();
    const db::WorldReader r = chrono_test::open_world(base().path);
    CHECK_FALSE(eng::view_error(r).has_value());
    CHECK(wh::read_history_tables(r).ok());
    CHECK(fa05_check::reader_problems(base().w) == std::vector<std::string>{});
}

TEST_CASE("FA-05 13 O8 (amended): a 137 a year after its battle; a clause that is not 1 + telling") {
    FA05_REQUIRE_INTEGRATED();
    const Base& b = base();
    if (lacking(b.f137, "137")) return;
    const std::int64_t y = b.w.year(b.f137).value_or(0);
    refused("o8-year", "UPDATE event SET year = " + d(y + 1) + ", end_year = " + d(y + 1) + " WHERE id = " + d(b.f137) + ";",
            "order_fought e" + d(b.f137) + " and its battle disagree");
    const std::int64_t c = b.w.v(b.f137, "clause");
    refused("o8-clause", set_value(b.f137, "clause", c == 3 ? 1 : c + 1),
            "order_fought e" + d(b.f137) + " and its battle disagree");
}

TEST_CASE("FA-05 13 O15: a battle's orders that differ from its causes; `ordered` without an order") {
    FA05_REQUIRE_INTEGRATED();
    const Base& b = base();
    const std::string form = " names orders that do not match its causes";
    if (!lacking(b.unnamed, "battle naming no order")) {
        refused("o15-ordered", set_value(b.unnamed, "ordered", 1), "battle e" + d(b.unnamed) + form);
    }
    if (!lacking(b.named, "battle naming an order")) {
        refused("o15-unordered", set_value(b.named, "ordered", 0), "battle e" + d(b.named) + form);
        const std::int64_t kind = b.w.x.w.ev.at(b.named).kind;
        const std::int64_t seq = b.w.x.w.role_seq.at(kind).at("order");
        refused("o15-dropped", "DELETE FROM event_participant WHERE event = " + d(b.named) + " AND role = " + d(seq) + ";",
                "battle e" + d(b.named) + form);
    }
}

TEST_CASE("FA-05 13 (reading T-1): a 132's opener that disagrees with its occasion's year") {
    FA05_REQUIRE_INTEGRATED();
    const Base& b = base();
    if (lacking(b.f132_occ, "132 citing an occasion")) return;
    const std::int64_t op = b.w.v(b.f132_occ, "opener");
    refused("g13-opener", set_value(b.f132_occ, "opener", op > 8 ? op - 8 : op + 8), "guild_founded e" + d(b.f132_occ));
}

TEST_CASE("FA-05 13 V14 (tightened): a rebellion of motive 3 citing a turn of other races or of change 1") {
    FA05_REQUIRE_INTEGRATED();
    // A vassalage world with a rebellion of motive 3 (shipped seeds 0 to 9 at 512); the cited 58's change set to 1.
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const std::string path = fa05api::generated(seed, 512, fa05api::shipped(), "shipped");
        const fa04_check::World w = fa04_check::rows_of(path);
        for (const std::int64_t e : w.of("vassal_rebelled")) {
            if (w.v(e, "motive") != 3) continue;
            std::int64_t turn = 0;
            for (const std::int64_t x : w.causes(e)) {
                if (w.key(x) == "disposition_turned") turn = x;
            }
            REQUIRE(turn != 0);
            CHECK(fa05_check::v14_motive3_ok(w, e));
            refused_on(path, "v14-change-" + std::to_string(seed), set_value_in(w, turn, "change", 1),
                       "vassal_rebelled motive 3 and its cause disagree");
            return;
        }
    }
    MESSAGE("no rebellion of motive 3 in shipped seeds 0 to 9 at 512: V14 covered by H31 and the reference's units");
}

// --- 16.2 item 5: report v22 on H31 ---------------------------------------------------------------------------------

TEST_CASE("FA-05 6, 16.2 item 5: H31's v22 report holds the reference's lines at both levels") {
    FA05_REQUIRE_INTEGRATED();
    CHECK(report_lines(HistoryLevel::full).at(0) == fa05api::REPORT_HEADER_SPEC);
    CHECK(report_lines(HistoryLevel::summary).at(0) == fa05api::REPORT_HEADER_SPEC);
    std::ifstream in(fs::path(UNMAPPED_P3_07_FIXTURE_DIR) / "h31-v22.expected.txt", std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing h31-v22.expected.txt");
    std::string line;
    std::int64_t n = 0;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        const std::size_t sp = line.find(' ');
        const std::string head = line.substr(0, sp), rest = line.substr(sp + 1);
        CAPTURE(line);
        ++n;
        if (head == "full" || head == "summary") {
            CHECK(has_line(report_lines(head == "full" ? HistoryLevel::full : HistoryLevel::summary), rest));
        } else if (head == "contains") {   // `contains <level> <text>`: a line of that level contains the text
            const std::size_t s2 = rest.find(' ');
            CHECK(has_part(report_lines(rest.substr(0, s2) == "full" ? HistoryLevel::full : HistoryLevel::summary),
                           rest.substr(s2 + 1)));
        } else if (head == "absent") {
            const std::size_t s2 = rest.find(' ');
            CHECK_FALSE(has_part(report_lines(rest.substr(0, s2) == "full" ? HistoryLevel::full : HistoryLevel::summary),
                                 rest.substr(s2 + 1)));
        } else if (head == "pinned") {
            const auto ids = hrtest::shown_ids(hrtest::report_of(h31(), HistoryLevel::summary));
            CHECK(ids.count(std::stoll(rest)) == 1U);
        } else if (head == "start") {
            const std::size_t s2 = rest.find(' ');
            CHECK(has_start(report_lines(rest.substr(0, s2) == "full" ? HistoryLevel::full : HistoryLevel::summary),
                            rest.substr(s2 + 1)));
        }
    }
    CHECK(n > 20);
}

TEST_CASE("FA-05 13, 16.2 item 5: H31 passes both readers and the port's checks; its paths") {
    FA05_REQUIRE_INTEGRATED();
    const db::WorldReader r = chrono_test::open_world(h31());
    CHECK_FALSE(eng::view_error(r).has_value());
    CHECK(wh::read_history_tables(r).ok());
    const fa04_check::World w = fa04_check::rows_of(h31());
    CHECK(fa05_check::reader_problems(w) == std::vector<std::string>{});
    std::set<std::int64_t> clauses;
    for (const std::int64_t e : w.of("order_fought")) clauses.insert(w.v(e, "clause"));
    CHECK(clauses == std::set<std::int64_t>{1, 2, 3});   // the H29/H30 137s were at their seats: clause 0 has no row
    std::size_t most = 0;
    for (const std::int64_t b : fa05_check::battles(w)) most = std::max(most, fa05_check::battle_orders(w, b).size());
    CHECK(most >= 2U);
    std::set<std::int64_t> openers;
    for (const std::int64_t e : w.of("guild_founded")) openers.insert(w.v(e, "opener"));
    CHECK(std::any_of(openers.begin(), openers.end(), [](std::int64_t x) { return x > 8; }));
    CHECK(std::any_of(openers.begin(), openers.end(), [](std::int64_t x) { return x >= 1 && x <= 8; }));
    CHECK(fa05_check::faith_pins(w).size() >= 2U);
}

// --- 16.2 item 7: the code-only fixes of 7 that have a seam ---------------------------------------------------------

TEST_CASE("FA-05 7 items 2, 4, 5, 8: hidden_in by value, figure_name, the guild seam, vacancy_of against O11's port") {
    FA05_REQUIRE_INTEGRATED();
    for (const auto& [item, problem] : fa05api::seam_checks()) {
        CAPTURE(item);
        if (problem.rfind("not testable", 0) == 0) {
            MESSAGE(problem);
            continue;
        }
        CHECK(problem.empty());
    }
    const std::string six = fa03aapi::six_definitions_problem();   // 7 item 5 (FA-03a's seam)
    if (six.rfind("not testable", 0) == 0) {
        MESSAGE(six);
    } else {
        CHECK(six.find("history: guilds: more than six guild definitions") != std::string::npos);
    }
    for (const char* k : {"figure_died", "fell_in_battle", "hero_slain", "exiled", "order_founded", "bearer_corrupted",
                          "civ_conquered"}) {
        CAPTURE(k);
        CHECK(fa05api::vacancy_of(k) == fa04a_f::vacancy_of(k));   // 7 item 8: one function, O11's mapping
    }
    MESSAGE("7 items 3 (a hidden row in a fallen town with ruin_event 0) and 7 (event ids not dense) have no seam: the "
            "readers keep them unreachable (reading T-6)");
}

}  // TEST_SUITE
