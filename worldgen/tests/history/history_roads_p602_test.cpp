// Spec P6-02 (docs/specs/p6-02-roads-passes-sea.md r2) 19.1 `worldgen-tests-roads`: the golden file's constants,
// catalogue rows, templates, fields, race fields, stats keys and fixture hashes against the adapter (these run before
// integration: they test the test writer's own tables against the reference's golden), and, once integrated, the
// data checks of 10 (bounds and named messages, reading T-3), the shipped data, the catalogue rows a world writes
// (11.1), the reader checks of 13.2 on corrupt copies in both readers, and report v23's header (14.1).

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <optional>
#include <string>
#include <vector>

#include "../db_test_support.hpp"
#include "../history_report_checks.hpp"
#include "../p3_01_history_support.hpp"
#include "p3_04_engine_api.hpp"
#include "p6_02_checks.hpp"
#include "worldgen/core/sha256.hpp"
#include "worldgen/db/testing.hpp"
#include "worldgen/history/data_checks.hpp"
#include "worldgen/history/digest.hpp"

namespace {

namespace fs = std::filesystem;
namespace db = worldgen::db;
namespace wh = worldgen::history;
using p602_f::d;
using I64 = std::int64_t;

std::vector<std::string> golden_lines() {
    std::ifstream in(history_test::source_root() / "worldgen" / "tests" / "golden" / "p6-02-roads.txt", std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing golden/p6-02-roads.txt");
    std::vector<std::string> out;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line[0] != '#') out.push_back(line);
    }
    return out;
}
std::vector<std::string> with_tag(const std::string& tag) {
    std::vector<std::string> out;
    for (const std::string& l : golden_lines()) {
        if (l.rfind(tag + " ", 0) == 0) out.push_back(l);
    }
    return out;
}
std::string hash_of(const std::string& s) { return worldgen::sha256_hex(std::vector<std::uint8_t>(s.begin(), s.end())); }
std::string file_text(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}
fs::path data_root() { return history_test::source_root() / "game" / "data"; }

// The template of report row `key` in game/data/history/report.toml (unescaped for \" and \\ only).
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

// --- the golden lines the adapter's tables give (the reference's golden_text, part 1) ------------------------------
std::vector<std::string> adapter_kind_lines() {
    std::vector<std::string> out;
    for (const p602api::KindDef& k : p602api::kind_defs()) {
        std::vector<std::string> rs, vs;
        for (const auto& r : k.roles) rs.push_back(r.role + ":" + d(r.type) + ":" + d(r.lo) + "-" + d(r.hi));
        for (const auto& v : k.values) vs.push_back(v.key + ":" + d(v.lo) + "-" + d(v.hi));
        const auto jc = [](const std::vector<std::string>& xs) {
            std::string s;
            for (std::size_t i = 0; i < xs.size(); ++i) s += (i != 0U ? "," : "") + xs[i];
            return s;
        };
        out.push_back("kind " + d(k.id) + " " + k.key + " " + d(k.region_use) + " " + d(k.settlement_use) + " roles " + jc(rs) +
                      " values " + jc(vs));
    }
    return out;
}

// --- data checks (integrated): a scratch copy of game/data with one file edited ------------------------------------
const fs::path& scratch_root() {
    static dbtest::TempDir dir("p602-data");
    static const fs::path root = [] {
        const fs::path r = dir.path() / "root";
        fs::copy(data_root(), r, fs::copy_options::recursive);
        return r;
    }();
    return root;
}
void write(const fs::path& p, const std::string& text) {
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    out << text;
}
fs::path tuning_file() { return fs::path("history") / "roads.toml"; }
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
    const history_test::Load l = history_test::load_disk(root);
    std::vector<std::string> out;
    const std::vector<worldgen::data::LoadError> errs = l.ok() ? wh::check_history_data(*l.content) : l.errors;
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

// --- reader checks (integrated) ---------------------------------------------------------------------------------------
const std::string& base_path() {
    static const std::string p = p602api::generated(0, 512, p602api::small_content(), "small");
    return p;
}
const p602_check::World& base() {
    static const p602_check::World w = p602_check::rows_of(base_path());
    return w;
}
std::string corrupt_of(const std::string& name, const std::string& sql) {
    static dbtest::TempDir dir("p602-corrupt");
    const std::string path = dir.file(name + ".db");
    dbtest::write_file(path, dbtest::read_file(base_path()));
    REQUIRE_MESSAGE(db::testing::execute_on_file(path, sql).ok(), "SQL rejected: " << sql);
    return path;
}
// Both readers refuse with the same first error holding `form`, and the port finds `form` too (13.2).
void refused(const std::string& name, const std::string& sql, const std::string& form) {
    CAPTURE(name);
    CAPTURE(sql);
    const std::string path = corrupt_of(name, sql);
    const db::WorldReader r = chrono_test::open_world(path);
    const auto e = eng::view_error(r);
    REQUIRE_MESSAGE(e.has_value(), "HistoryView::load accepted " << name);
    CHECK(e->code == db::ErrorCode::corrupt_layer);
    const auto t = wh::read_history_tables(r);
    REQUIRE_FALSE(t.ok());
    CHECK(t.error().message == e->message);
    CHECK_MESSAGE(e->message.find(form) != std::string::npos, e->message);
    const auto port = p602_check::reader_problems(p602_check::rows_of(path));
    CHECK_MESSAGE(any_has(port, form), all_messages(port));
}
std::string set_value(I64 e, const std::string& key, I64 v) {
    const I64 kind = base().w().ev.at(e).kind;
    const I64 seq = base().w().value_seq.at(kind).at(key);
    // L-R8 (integration): `landing` and `gate` have no row when 0, so the corrupt copy inserts or replaces it.
    return "INSERT OR REPLACE INTO event_value VALUES (" + d(e) + ", " + d(seq) + ", " + d(v) + ");";
}

}  // namespace

TEST_SUITE("history") {

// --- the golden file against the adapter's tables (run before integration) ------------------------------------------

TEST_CASE("P6-02 20: the golden's constants, streams, kinds and appended values match the adapter") {
    std::map<std::string, std::string> c;
    for (const std::string& l : with_tag("constant")) {
        const std::string rest = l.substr(9);
        const std::size_t sp = rest.find(' ');
        c[rest.substr(0, sp)] = rest.substr(sp + 1);
    }
    CHECK(c.at("version") == p602api::GENERATOR_SPEC);
    CHECK(c.at("schema") == d(p602api::SCHEMA_SPEC));
    CHECK(c.at("header") == p602api::REPORT_HEADER_SPEC);
    CHECK(c.at("stream_count") == d(p602api::STREAMS_SPEC));
    CHECK(c.at("kind_count") == d(p602api::KINDS_SPEC));
    CHECK(c.at("site_harbour") == d(p602api::SITE_HARBOUR));
    CHECK(c.at("glyph_harbour") == d(p602api::GLYPH_HARBOUR));
    CHECK(c.at("group_roads") == d(p602api::GROUP_ROADS));
    CHECK(c.at("all_groups") == d(p602api::ALL_GROUPS));
    CHECK(c.at("SUMMARY_ROADS_PINNED") == d(p602api::SUMMARY_ROADS_PINNED));
    CHECK(c.at("SUMMARY_FIRST_ROADS_PINNED") == d(p602api::SUMMARY_FIRST_ROADS_PINNED));   // L-R13
    CHECK(c.at("SUMMARY_ROADS_MAX") == d(p602api::SUMMARY_ROADS_MAX));
    CHECK(c.at("SUMMARY_LINES_MAX") == d(p602api::SUMMARY_LINES_MAX));
    CHECK(c.at("ROAD_EVENTS_MAX") == d(p602api::ROAD_EVENTS_MAX));
    CHECK(c.at("EMPTY_WORLD_PAGES") == d(p602api::EMPTY_WORLD_PAGES));
    CHECK(c.at("gate_floor_permille") == d(p602api::GATE_FLOOR));
    std::string streams = "streams";
    for (const std::string& s : p602api::streams()) streams += " " + s;
    CHECK(with_tag("streams") == std::vector<std::string>{streams});
    CHECK(with_tag("kind") == adapter_kind_lines());
    std::vector<std::string> app;
    for (const p602api::Appended& a : p602api::appended()) {
        app.push_back("appended " + d(a.kind) + " " + d(a.seq) + " " + a.key + " " + d(a.lo) + "-" + d(a.hi));
    }
    CHECK(with_tag("appended") == app);
    std::vector<std::string> sal, sum;
    for (const auto& [k, s] : p602api::salience()) sal.push_back("salience " + d(k) + " " + d(s));
    for (const auto& [k, s] : p602api::summary_flag()) sum.push_back("summary " + d(k) + " " + (s ? "1" : "0"));
    CHECK(with_tag("salience") == sal);
    CHECK(with_tag("summary") == sum);
}

TEST_CASE("P6-02 10, 14.1: the golden's fields, race fields and stats keys match the adapter") {
    std::vector<std::string> f, rf;
    for (const p602api::Field& x : p602api::fields()) f.push_back("field " + x.name + " " + d(x.lo) + " " + d(x.hi) + " " + d(x.start));
    for (const p602api::RaceField& x : p602api::race_fields()) {
        std::string l = "race_field " + x.name + " " + d(x.lo) + " " + d(x.hi);
        for (const I64 v : x.start) l += " " + d(v);
        rf.push_back(l);
    }
    std::string forms = "field harbour_forms 1 4 ";
    for (std::size_t i = 0; i < p602api::harbour_forms().size(); ++i) forms += (i != 0U ? "|" : "") + p602api::harbour_forms()[i];
    f.push_back(forms);
    CHECK(with_tag("field") == f);
    CHECK(with_tag("race_field") == rf);
    std::string st = "stats";
    for (const std::string& k : p602api::stats_keys()) st += " " + k;
    CHECK(with_tag("stats") == std::vector<std::string>{st});
    CHECK(p602api::start_tuning().at("gate_floor_permille") == p602api::GATE_FLOOR);
}

TEST_CASE("P6-02 11.2: the golden's template hashes match the adapter's templates and 0.43.0 rows with the clauses") {
    std::map<I64, std::string> want;
    for (const std::string& l : with_tag("template")) {
        std::istringstream s(l);
        std::string tag, h;
        I64 k = 0;
        s >> tag >> k >> h;
        want[k] = h;
    }
    for (const auto& [k, t] : p602api::templates()) CHECK_MESSAGE(want.at(k) == hash_of(t), "template " << k);
    // 7, 8, 9: the opener before the 0.43.0 template; 22, 71, 85: the two clauses (idempotent, so this also holds on
    // the 0.44.0 data root once the engineer has edited report.toml).
    for (const auto& [k, key] : std::vector<std::pair<I64, std::string>>{
             {7, "became_village"}, {8, "became_town"}, {9, "became_city"}}) {
        CHECK_MESSAGE(want.at(k) == hash_of(p602api::promotion_template_044(report_template(key))), "template " << k);
    }
    for (const auto& [k, key] : std::vector<std::pair<I64, std::string>>{
             {22, "battle"}, {71, "allied_battle"}, {85, "battle_led"}}) {
        CHECK_MESSAGE(want.at(k) == hash_of(p602api::battle_template_044(report_template(key))), "template " << k);
    }
    for (const p602api::Choice& c : p602api::structure()) {
        CHECK_MESSAGE(p602_f::choice_words(p602api::templates().at(c.kind), c.key) == c.words, c.kind << " " << c.key);
    }
}

TEST_CASE("P6-02 19.4: the fixture files match the golden's hashes and parse") {
    for (const std::string& l : with_tag("fixture")) {
        std::istringstream s(l);
        std::string tag, name, h;
        s >> tag >> name >> h;
        CHECK_MESSAGE(hash_of(file_text(history_test::source_root() / "worldgen" / "tests" / "data" / "roads" / (name + ".toml"))) == h,
                      name);
        CHECK_FALSE(p602api::fixture(name).empty());
    }
    CHECK(p602api::tuning_named("zero").at("enabled") == 0);
    CHECK(p602api::tuning_named("roads-small").at("enabled") == 1);
}

TEST_CASE("P6-02 20 (reading T-1): the golden's world cases are PENDING until the whole-world replay exists") {
    const auto cases = with_tag("case");
    CHECK_FALSE(cases.empty());
    I64 pending = 0;
    for (const std::string& l : cases) pending += l.size() > 8 && l.substr(l.size() - 8) == " PENDING" ? 1 : 0;
    MESSAGE("golden world cases: " << cases.size() << ", PENDING " << pending);
}

// --- integrated -----------------------------------------------------------------------------------------------------

TEST_CASE("P6-02 10.3, 10.4: the shipped data passes the checks; enabled 1 and the gate floor 200 (reading T-7)") {
    P602_REQUIRE_INTEGRATED();
    const auto ok = load_messages({});
    CHECK_MESSAGE(ok.empty(), all_messages(ok));
    const auto t = p602api::tuning_of(p602api::shipped());
    CHECK(t.at("enabled") == 1);
    CHECK(t.at("gate_floor_permille") == p602api::GATE_FLOOR);
    for (const p602api::Field& f : p602api::fields()) {
        CHECK_MESSAGE(t.at(f.name) >= f.lo, f.name);
        CHECK_MESSAGE(t.at(f.name) <= f.hi, f.name);
    }
}

TEST_CASE("P6-02 10.3: every field refused just outside its bounds and when missing (reading T-3's message form)") {
    P602_REQUIRE_INTEGRATED();
    for (const p602api::Field& f : p602api::fields()) {
        CAPTURE(f.name);
        for (const I64 x : {f.lo - 1, f.hi + 1}) {
            const auto ms = load_messages({{tuning_file(), with_line(tuning_file(), f.name, f.name + " = " + d(x))}});
            // Integration (T-3): the loader's own bound form, as every other tuning field.
            CHECK_MESSAGE(any_has(ms, "'history.roads." + f.name + "' is " + d(x) + "; expected an integer from " + d(f.lo) +
                                          " to " + d(f.hi)),
                          all_messages(ms));
        }
        CHECK_FALSE(load_messages({{tuning_file(), with_line(tuning_file(), f.name, "")}}).empty());
    }
}

TEST_CASE("P6-02 10.3: the named checks (min below full disposition, pass build within the cost, rich within its cap, forms)") {
    P602_REQUIRE_INTEGRATED();
    const auto msg = [](const std::string& key, const std::string& line) {
        return load_messages({{tuning_file(), with_line(tuning_file(), key, line)}});
    };
    CHECK(any_has(msg("road_min_disposition", "road_min_disposition = 150"),
                  "road_min_disposition 150 is not below road_full_disposition"));
    CHECK(any_has(msg("pass_build", "pass_build = 100"), "pass_build 100 is above road_max_cost"));
    CHECK(any_has(msg("rich_permille", "rich_permille = 1000"), "rich_permille 1000 is above rich_max_permille"));
    CHECK(any_has(msg("harbour_forms", "harbour_forms = [\"Harbour\", \"{settlement} Haven\"]"),
                  "harbour_forms[0] 'Harbour' must contain {settlement} once"));
}

TEST_CASE("P6-02 10.2: the race fields of the shipped races (17.3: dwarves' gate within its band)") {
    P602_REQUIRE_INTEGRATED();
    const p602_check::World& W = base();
    (void)W;
    std::map<std::string, std::map<std::string, I64>> got;
    for (const worldgen::data::KindContent& k : p602api::shipped().kinds) {
        if (k.kind != "race") continue;
        for (const worldgen::data::Definition& def : k.definitions) {
            for (const p602api::RaceField& f : p602api::race_fields()) {
                const worldgen::data::Value* v = def.record.find(f.name);
                got[def.id][f.name] = v == nullptr ? -1 : v->as_int();
            }
        }
    }
    for (const p602api::RaceField& f : p602api::race_fields()) {
        for (const std::string& race : p602api::race_order()) {
            CAPTURE(race);
            CAPTURE(f.name);
            REQUIRE(got.count(race) == 1U);
            CHECK(got[race][f.name] >= f.lo);
            CHECK(got[race][f.name] <= f.hi);
        }
    }
    CHECK(got["dwarf"]["gate_defense_permille"] >= p602api::GATE_DWARF_LO);
    CHECK(got["dwarf"]["gate_defense_permille"] <= p602api::GATE_DWARF_HI);
    for (const char* race : {"human", "elf", "orc", "goblin", "faerie"}) CHECK(got[race]["gate_defense_permille"] == 0);
}

TEST_CASE("P6-02 11.1, 11.2: report.toml holds the templates; a world's catalogue rows are the spec's") {
    P602_REQUIRE_INTEGRATED();
    for (const p602api::KindDef& k : p602api::kind_defs()) {
        CHECK_MESSAGE(report_template(k.key) == p602api::templates().at(k.id), k.key);
    }
    const db::WorldReader r = chrono_test::open_world(base_path());
    auto kinds = r.table_rows("event_kind");
    REQUIRE(kinds.ok());
    CHECK(static_cast<I64>(kinds.value().size()) == p602api::KINDS_SPEC);
    std::map<I64, std::string> key_of;
    for (const auto& row : kinds.value()) key_of[p508_check::I(row, 0)] = p508_check::S(row, 1);
    for (const p602api::KindDef& k : p602api::kind_defs()) CHECK(key_of[k.id] == k.key);
    for (const p602api::Appended& a : p602api::appended()) {
        CAPTURE(a.key);
        CHECK(base().w().value_seq.at(a.kind).at(a.key) == a.seq);
    }
    for (const p602api::KindDef& k : p602api::kind_defs()) {
        for (std::size_t i = 0; i < k.values.size(); ++i) {
            CHECK(base().w().value_seq.at(k.id).at(k.values[i].key) == static_cast<I64>(i) + 1);   // seq is 1-based
        }
    }
}

TEST_CASE("P6-02 3.3, 10.1: the seams are present and the history uses 161 streams") {
    P602_REQUIRE_INTEGRATED();
    CHECK(p602api::seam_problems() == std::vector<std::string>{});
    CHECK(p602api::browser_group_of_kind(142) == p602api::GROUP_ROADS);
    CHECK(p602api::browser_group_of_kind(148) == p602api::GROUP_ROADS);
}

TEST_CASE("P6-02 13.2: corrupt copies of roads-small seed 0 are refused by both readers with the port's message") {
    P602_REQUIRE_INTEGRATED();
    const p602_check::World& W = base();
    REQUIRE(p602_check::reader_problems(W) == std::vector<std::string>{});
    const auto built = W.of("road_built");
    if (built.empty()) {
        MESSAGE("roads-small seed 0 holds no road: R2, R4 cases not run (reported)");
    } else {
        const I64 e = built.front();
        refused("r4-borders", set_value(e, "borders", W.val(e, "borders").value_or(1) + 1), "road_built e" + d(e) + " and its path disagree");
        refused("r4-works", set_value(e, "works", (W.val(e, "works").value_or(0) + 1) % 4), "road_built e" + d(e) + " and its path disagree");
        refused("r2-since", "UPDATE relation SET since = since + 1 WHERE kind = 'road' AND since_event = " + d(e) + ";", "road row s");
    }
    if (const auto ps = W.of("pass_improved"); !ps.empty()) {
        refused("r5-capped", set_value(ps.front(), "capped", 1 - W.val(ps.front(), "capped").value_or(0)),
                "pass_improved e" + d(ps.front()) + " and its pass disagree");
    }
    if (const auto hs = W.of("harbour_built"); !hs.empty()) {
        refused("r1-origin", "UPDATE site SET origin_year = origin_year + 1 WHERE kind = 10 AND origin_event = " + d(hs.front()) + ";",
                "does not fit its events");
    }
    std::vector<I64> battles;
    for (const char* k : {"battle", "allied_battle", "battle_led"}) {
        for (const I64 b : W.of(k)) battles.push_back(b);
    }
    std::sort(battles.begin(), battles.end());
    if (!battles.empty()) {
        const I64 b = battles.front();
        refused("r11-landing", set_value(b, "landing", 1 - W.val(b, "landing").value_or(0)), "battle e" + d(b));
    }
    // Integration (L-R8): a zero gate is an absent row, so R13 cannot see a gate taken away; corrupt by flipping the
    // parity of a gate of 1 to 4, else by giving gate 5 to a battle with no road_built among its causes (round two:
    // the battle is found by its kind and causes, not by its id, which moves with the history).
    std::optional<I64> gb, plain;
    for (const I64 b : battles) {
        const I64 g = W.val(b, "gate").value_or(0);
        if (!gb && g >= 1 && g <= 4) gb = b;
        const auto cs = W.causes(b);
        if (!plain && g == 0 && std::none_of(cs.begin(), cs.end(), [&](I64 c) { return W.key(c) == "road_built"; })) plain = b;
    }
    if (gb) {
        const I64 g = W.val(*gb, "gate").value_or(0);
        refused("r13-gate", set_value(*gb, "gate", g % 2 == 1 ? g + 1 : g - 1), "battle e" + d(*gb));
    } else if (plain) {
        refused("r13-gate", set_value(*plain, "gate", 5), "battle e" + d(*plain));
    }
}

TEST_CASE("P6-02 14.1: report v23 header and the new stats keys on roads-small seed 0") {
    P602_REQUIRE_INTEGRATED();
    const auto full = hrtest::lines_of(hrtest::report_of(base_path(), hrtest::HistoryLevel::full));
    const auto summary = hrtest::lines_of(hrtest::report_of(base_path(), hrtest::HistoryLevel::summary));
    REQUIRE_FALSE(full.empty());
    REQUIRE_FALSE(summary.empty());
    CHECK(full.at(0) == p602api::REPORT_HEADER_SPEC);
    CHECK(summary.at(0) == p602api::REPORT_HEADER_SPEC);
    CHECK(static_cast<I64>(summary.size()) <= p602api::SUMMARY_LINES_MAX);
    for (const std::string& k : p602api::stats_keys()) {
        CHECK_MESSAGE(std::any_of(full.begin(), full.end(), [&](const std::string& l) { return l.rfind(k + " =", 0) == 0; }), k);
    }
}

// --- 19.2 item 11: report v23 on H32 ---------------------------------------------------------------------------------

TEST_CASE("P6-02 14.1, 19.2 item 11: H32 passes both readers and the port's checks") {
    P602_REQUIRE_INTEGRATED();
    const std::string path = hrtest::fixture_world("h32-v23");
    const db::WorldReader r = chrono_test::open_world(path);
    CHECK_FALSE(eng::view_error(r).has_value());
    CHECK(wh::read_history_tables(r).ok());
    CHECK(p602_check::reader_problems(p602_check::rows_of(path)) == std::vector<std::string>{});
}

TEST_CASE("P6-02 14.1, 19.2 item 11: H32's v23 report holds the reference's lines at both levels") {
    P602_REQUIRE_INTEGRATED();
    const std::string path = hrtest::fixture_world("h32-v23");
    const auto full = hrtest::lines_of(hrtest::report_of(path, hrtest::HistoryLevel::full));
    const auto summary = hrtest::lines_of(hrtest::report_of(path, hrtest::HistoryLevel::summary));
    REQUIRE_FALSE(full.empty());
    const auto has_part = [](const std::vector<std::string>& ls, const std::string& p) {
        return std::any_of(ls.begin(), ls.end(), [&](const std::string& l) { return l.find(p) != std::string::npos; });
    };
    std::ifstream in(fs::path(UNMAPPED_P3_07_FIXTURE_DIR) / "h32-v23.expected.txt", std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing h32-v23.expected.txt");
    const auto shown = hrtest::shown_ids(hrtest::report_of(path, hrtest::HistoryLevel::summary));
    std::string line;
    I64 n = 0;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        const std::size_t sp = line.find(' ');
        const std::string head = line.substr(0, sp), rest = line.substr(sp + 1);
        CAPTURE(line);
        ++n;
        if (head == "full" || head == "summary") {
            const auto& ls = head == "full" ? full : summary;
            CHECK(std::find(ls.begin(), ls.end(), rest) != ls.end());
        } else if (head == "contains") {
            const std::size_t s2 = rest.find(' ');
            CHECK(has_part(rest.substr(0, s2) == "full" ? full : summary, rest.substr(s2 + 1)));
        } else if (head == "pinned") {
            CHECK(shown.count(std::stoll(rest)) == 1U);
        }
    }
    CHECK(n > 30);
}

}  // TEST_SUITE
