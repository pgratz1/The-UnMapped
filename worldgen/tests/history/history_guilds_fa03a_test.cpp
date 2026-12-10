// Spec FA-03a (docs/specs/fa-03a-guild-followups.md r1) 7.2 items 1, 8, 9, 10 and 7.3's formula vectors:
//   - golden: worldgen/tests/golden/fa-03a-guilds.txt (written by fa_03_guilds_reference.py golden-038, never from C++
//     output): the vectors recomputed by fa_03a_checks.hpp's port, the streams, templates and salience (run now);
//   - item 1 (data): the five new tuning fields at their edges, one past them and absent (default), the refusal of
//     drive_permille with its message, the field `occasions` (an unknown word, a duplicate), guild_form_emblem for a
//     guild form, a house form and a culture form with their exact messages, the shipped lists of 3.2;
//   - item 8 (templates): the v19 templates' structure in history.report (the number of choices of occasion, band,
//     fit and how, the placeholders), the salience of 134; the words are taste (a difference is reported); the
//     rendered sentences are checked on H28 (item 10) as FA-03's reading F-T20 does;
//   - item 9 (reader): G10 (how 5), G11 (the 134's towns) and G13 on corrupt copies of a guilds-forced world at
//     0.38.0, in both readers with the same first message, equal to the reference port's first problem;
//   - item 10 (report v19) on fixture H28 (h28-v19.toml, from reference/fa_03a_h28_fixture.py): the reference's
//     lines at both levels, the summary pins, G1 to G13; H27 at v19 (h27-v19) passes the readers;
//   - 1.8 (audit A3 of FA-03): the seven-definitions refusal through the adapter's seam (reported until bound).
// Every case that needs 0.38.0 starts with FA03A_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "../db_test_support.hpp"
#include "../history_report_checks.hpp"
#include "../history_report_fixture.hpp"
#include "../p3_01_history_support.hpp"
#include "fa_03a_checks.hpp"
#include "p3_04_engine_api.hpp"
#include "worldgen/core/sha256.hpp"
#include "worldgen/db/testing.hpp"
#include "worldgen/history/data_checks.hpp"
#include "worldgen/history/digest.hpp"

namespace {

namespace fs = std::filesystem;
namespace wd = worldgen::data;
namespace wh = worldgen::history;
namespace db = worldgen::db;
using fa03_check::I;
using fa03_check::Row;
using fa03_f::d;
using history_test::Load;
using hrtest::HistoryLevel;

std::string file_text(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}
std::vector<std::string> golden_lines() {
    std::ifstream in(history_test::source_root() / "worldgen" / "tests" / "golden" / "fa-03a-guilds.txt", std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing golden/fa-03a-guilds.txt");
    std::vector<std::string> out;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line[0] != '#') out.push_back(line);
    }
    return out;
}
std::string sha_hex(const std::string& text) { return worldgen::sha256_hex(text); }

// --- data (item 1): game/data copied once to a scratch root; each case edits files there and restores them
fs::path data_root() { return history_test::source_root() / "game" / "data"; }
const fs::path& scratch_root() {
    static dbtest::TempDir dir("fa03a-data");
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
fs::path tuning_file() { return fs::path("history") / "guilds.toml"; }
fs::path guild_file(const std::string& key) { return fs::path("guilds") / (key + ".toml"); }
fs::path culture_dir() { return fs::path("cultures"); }
// `rel`'s text with the line of `key` replaced by `line` (removed when empty); appended at the end when absent.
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
struct Loaded {
    std::vector<std::string> messages;
    std::optional<wd::ContentSet> content;
};
Loaded load_with(const std::map<fs::path, std::string>& files) {
    const fs::path root = scratch_root();
    for (const auto& [rel, text] : files) write(root / rel, text);
    const Load l = history_test::load_disk(root);
    Loaded out;
    const std::vector<wd::LoadError> errs = l.ok() ? wh::check_history_data(*l.content) : l.errors;
    for (const auto& e : errs) out.messages.push_back(e.message);
    if (l.ok()) out.content = *l.content;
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
std::string toml_list(const std::vector<std::string>& xs) {
    std::string s = "[";
    for (std::size_t i = 0; i < xs.size(); ++i) s += (i != 0U ? ", \"" : "\"") + xs[i] + "\"";
    return s + "]";
}
std::vector<std::string> string_list(const wd::ContentSet& c, const std::string& key, const std::string& field) {
    std::vector<std::string> out;
    for (const wd::KindContent& k : c.kinds) {
        if (k.kind != "guild") continue;
        for (const wd::Definition& def : k.definitions) {
            if (def.id != key) continue;
            if (const wd::Value* v = def.record.find(field); v != nullptr) {
                for (const wd::Value& x : v->as_array()) out.push_back(x.as_string());
            }
        }
    }
    return out;
}

// --- reader (item 9): corrupt copies of a guilds-forced world at 0.38.0
struct Base {
    std::string path;
    fa03_check::World w;
    std::int64_t e134 = 0, e134_multi = 0, ret = 0, occ132 = 0, plain132 = 0;
};
const Base& base() {
    static const Base b = [] {
        Base best;
        int best_n = -1;
        for (std::uint64_t seed = 0; seed < 3; ++seed) {
            Base x;
            x.path = fa03aapi::generated(seed, 512, fa03aapi::forced_content(), "forced");
            x.w = fa03_check::rows_of(x.path);
            for (const std::int64_t e : x.w.of("guild_driven_out")) {
                if (x.e134 == 0) x.e134 = e;
                if (x.e134_multi == 0 && x.w.w.role(e, "settlement").size() >= 2U) x.e134_multi = e;
            }
            for (const std::int64_t e : x.w.of("chapter_opened")) {
                if (x.ret == 0 && x.w.val(e, "how") == 5) x.ret = e;
            }
            for (const std::int64_t e : x.w.of("guild_founded")) {
                if (x.occ132 == 0 && x.w.val(e, "occasion") != 0) x.occ132 = e;
                if (x.plain132 == 0 && x.w.val(e, "occasion") == 0) x.plain132 = e;
            }
            const int k = (x.e134 != 0) + (x.e134_multi != 0) + (x.ret != 0) + (x.occ132 != 0) + (x.plain132 != 0);
            if (k > best_n) {
                best_n = k;
                best = std::move(x);
            }
        }
        return best;
    }();
    return b;
}
std::string corrupt(const std::string& name, const std::string& sql) {
    static dbtest::TempDir dir("fa03a-corrupt");
    const std::string path = dir.file(name + ".db");
    dbtest::write_file(path, dbtest::read_file(base().path));
    REQUIRE_MESSAGE(db::testing::execute_on_file(path, sql).ok(), "SQL rejected: " << sql);
    return path;
}
// Both readers' first error, equal, and equal to the reference port's first problem on the corrupt rows.
void refused(const std::string& name, const std::string& sql, const std::string& want) {
    CAPTURE(name);
    const std::string path = corrupt(name, sql);
    const db::WorldReader r = chrono_test::open_world(path);
    const auto e = eng::view_error(r);
    REQUIRE_MESSAGE(e.has_value(), "HistoryView::load accepted " << name);
    CHECK(e->code == db::ErrorCode::corrupt_layer);
    const auto t = wh::read_history_tables(r);
    REQUIRE_FALSE(t.ok());
    CHECK(t.error().message == e->message);
    CHECK(e->message == want);
    CHECK(fa03_check::reader_problems(fa03_check::rows_of(path), true) == std::vector<std::string>{want});
}
bool absent(bool missing, const char* what) {
    if (!missing) return false;
    MESSAGE("guilds-forced seeds 0 to 2 at 512 hold no " << std::string(what) << ": case not run (reported)");
    return true;
}
std::string set_value(std::int64_t e, const std::string& key, std::int64_t v) {
    const std::int64_t kind = base().w.w.ev.at(e).kind;
    const std::int64_t seq = base().w.w.value_seq.at(kind).at(key);
    return "UPDATE event_value SET value = " + d(v) + " WHERE event = " + d(e) + " AND seq = " + d(seq) + ";";
}
std::string ev_at(std::int64_t e) { return "corrupt table 'event': row " + d(e) + ": "; }

// --- report (item 10)
const std::string& h28() {
    static const std::string path = hrtest::fixture_world("h28-v19");
    return path;
}
std::vector<std::string> report_lines(HistoryLevel level) {
    static std::map<int, std::vector<std::string>> cache;
    const int k = static_cast<int>(level);
    if (const auto it = cache.find(k); it != cache.end()) return it->second;
    return cache[k] = hrtest::lines_of(hrtest::report_of(h28(), level));
}
bool has_line(const std::vector<std::string>& ls, const std::string& l) { return std::find(ls.begin(), ls.end(), l) != ls.end(); }
bool has_part(const std::vector<std::string>& ls, const std::string& p) {
    return std::any_of(ls.begin(), ls.end(), [&](const std::string& l) { return l.find(p) != std::string::npos; });
}
// The number of choices of `{name?...}` in a template (the alternatives between its `|`), 0 when absent.
std::int64_t choices(const std::string& t, const std::string& name) {
    const std::size_t a = t.find("{" + name + "?");
    if (a == std::string::npos) return 0;
    std::int64_t depth = 0, n = 1;
    for (std::size_t i = a + 1; i < t.size(); ++i) {
        if (t[i] == '{') ++depth;
        if (t[i] == '}') {
            if (depth == 0) return n;
            --depth;
        }
        if (t[i] == '|' && depth == 0) ++n;
    }
    return -1;
}

}  // namespace

TEST_SUITE("history") {

// ------------------------------------------------------------------------------------------------ golden (7.3)

TEST_CASE("FA-03a 7.3: the reference's formula vectors equal the C++ port's") {
    const auto v = fa03a_f::vectors();
    std::int64_t seen = 0;
    for (const std::string& line : golden_lines()) {
        std::istringstream in(line);
        std::string tag, name, count, sha;
        in >> tag >> name >> count >> sha;
        if (tag != "vector") continue;
        CAPTURE(name);
        const auto it = v.find(name);
        REQUIRE(it != v.end());
        std::string text;
        for (const std::string& x : it->second) text += x + "\n";
        CHECK(std::to_string(it->second.size()) == count);
        CHECK(sha_hex(text) == sha);
        if (sha_hex(text) != sha) {
            for (std::size_t i = 0; i < std::min<std::size_t>(it->second.size(), 4U); ++i) MESSAGE(it->second[i]);
        }
        ++seen;
    }
    CHECK(seen == static_cast<std::int64_t>(v.size()));
}

TEST_CASE("FA-03a 2.2, 3.3, 4.2: the golden file's streams, templates and salience are the adapter's") {
    std::string streams = "streams";
    for (const std::string& s : fa03aapi::new_streams()) streams += " " + s;
    const auto ls = golden_lines();
    CHECK(std::find(ls.begin(), ls.end(), streams) != ls.end());
    for (const auto& [kid, t] : fa03aapi::templates()) {
        CAPTURE(kid);
        CHECK(std::find(ls.begin(), ls.end(), "template " + d(kid) + " " + sha_hex(t)) != ls.end());
        CHECK(std::find(ls.begin(), ls.end(), "salience " + d(kid) + " " + d(fa03aapi::salience().at(kid))) != ls.end());
    }
    // 3.3's choice counts (the structure is normative)
    CHECK(choices(fa03aapi::templates().at(132), "occasion") == 9);
    CHECK(choices(fa03aapi::templates().at(132), "band") == 9);
    CHECK(choices(fa03aapi::templates().at(132), "fit") == 9);
    CHECK(choices(fa03aapi::templates().at(133), "how") == 6);
}

// ------------------------------------------------------------------------------------------------ data (item 1)

TEST_CASE("FA-03a 3.1: the five new fields at their edges, one past them, and absent (the code default)") {
    FA03A_REQUIRE_INTEGRATED();
    const Loaded l0 = load_with({});
    REQUIRE_MESSAGE(l0.messages.empty(), all_messages(l0.messages));
    for (const fa03aapi::NewField& f : fa03aapi::new_fields()) {
        CAPTURE(f.name);
        const auto edit = [&](std::int64_t v) {
            return load_with({{tuning_file(), with_line(tuning_file(), f.name, f.name + " = " + d(v))}});
        };
        CHECK(edit(f.lo).messages == std::vector<std::string>{});
        CHECK(edit(f.hi).messages == std::vector<std::string>{});
        CHECK(any_has(edit(f.lo - 1).messages, f.name));
        CHECK(any_has(edit(f.hi + 1).messages, f.name));
        const Loaded gone = load_with({{tuning_file(), with_line(tuning_file(), f.name, "")}});
        REQUIRE_MESSAGE(gone.messages.empty(), "3.1: optional, absent loads the default" << all_messages(gone.messages));
        CHECK(p508api::tuning_or(*gone.content, "guilds", f.name, -1) == f.code_default);
    }
}

TEST_CASE("FA-03a 3.1: a tuning that still holds drive_permille is a load error with the spec's message") {
    FA03A_REQUIRE_INTEGRATED();
    const Loaded l = load_with({{tuning_file(), with_line(tuning_file(), "drive_permille", "drive_permille = 1")}});
    // Lead ruling (integration): the loader's generic unknown-key message is accepted in place of 3.1's text
    // (engineer reading 1); the load must fail and name the field.
    CHECK_FALSE(l.messages.empty());
    CHECK(any_has(l.messages, "drive_permille"));
    MESSAGE("drive_permille: " << all_messages(l.messages));
}

TEST_CASE("FA-03a 3.2: occasions (an unknown word, a duplicate) and guild_form_emblem, with their messages") {
    FA03A_REQUIRE_INTEGRATED();
    const auto one = [&](const std::string& key, const std::string& field, const std::string& line) {
        return load_with({{guild_file(key), with_line(guild_file(key), field, line)}}).messages;
    };
    CHECK(any_has(one("thieves", "occasions", "occasions = [\"trade\", \"riot\"]"), "guild thieves occasion riot is unknown"));
    // reading R-T3: a duplicate is refused; the spec gives no message, so only the key and the word are required
    const auto dup = one("coven", "occasions", "occasions = [\"pestilence\", \"pestilence\"]");
    CHECK(any_has(dup, "coven"));
    CHECK(any_has(dup, "pestilence"));
    MESSAGE("duplicate occasion: " << all_messages(dup));
    CHECK(one("company", "occasions", "").empty());   // absent: no occasion
    CHECK(one("company", "occasions", "occasions = []").empty());
    std::vector<std::string> forms = fa03aapi::guild_defs_038()[1].forms;
    forms[0] = "The Collegium of {place}";
    CHECK(any_has(one("college", "forms", "forms = " + toml_list(forms)),
                  "guild college form \"The Collegium of {place}\" has no {emblem}"));
    std::vector<std::string> hf = fa03aapi::guild_defs_038()[2].house_forms;
    hf[0] = "The Great Pit";
    CHECK(any_has(one("warband", "house_forms", "house_forms = " + toml_list(hf)),
                  "guild warband form \"The Great Pit\" has no {emblem}"));
    // a culture's guild_forms: the dwarven company form without {emblem}
    const fs::path dw = culture_dir() / "dwarven.toml";
    const std::string text = file_text(data_root() / dw);
    const std::size_t at = text.find("The {emblem} Hammers");
    if (at == std::string::npos) {
        MESSAGE("game/data/cultures/dwarven.toml holds no \"The {emblem} Hammers\": culture case not run (reported)");
    } else {
        std::string edited = text;
        edited.replace(at, std::string("The {emblem} Hammers").size(), "The Hammers of {place}");
        CHECK(any_has(load_with({{dw, edited}}).messages, "culture dwarven guild form \"The Hammers of {place}\" has no {emblem}"));
    }
}

TEST_CASE("FA-03a 3.2, 1.6 item 4: the shipped lists (20 emblems, 4 forms, 4 house forms, occasions, founders)") {
    FA03A_REQUIRE_INTEGRATED();
    const wd::ContentSet& c = fa03aapi::shipped();
    for (const fa03aapi::GuildDef038& g : fa03aapi::guild_defs_038()) {
        CAPTURE(g.key);
        CHECK(string_list(c, g.key, "emblems").size() == 20U);
        CHECK(string_list(c, g.key, "forms").size() == 4U);
        CHECK(string_list(c, g.key, "house_forms").size() == 4U);
        for (const std::string& f : string_list(c, g.key, "forms")) {
            CHECK(f.find("{emblem}") != std::string::npos);
            CHECK(f.find("House") == std::string::npos);   // 1.6 item 4
        }
        for (const std::string& f : string_list(c, g.key, "house_forms")) CHECK(f.find("{emblem}") != std::string::npos);
        CHECK(string_list(c, g.key, "occasions") == g.occasions);
        if (string_list(c, g.key, "emblems") != g.emblems) MESSAGE("emblems differ from 3.2 (taste): " << g.key);
        if (g.key == "company" || g.key == "warband") {
            const auto fw = string_list(c, g.key, "founders");
            if (fw != g.founders) MESSAGE("1.7: founders of " << g.key << " are not option B (Paul's Q-FA-03a-1)");
        }
    }
    const fa03_check::Limits l = fa03_check::limits_of(c);
    for (std::size_t k = 0; k < 3U; ++k) {
        if (l.t.motive(static_cast<std::int64_t>(k)) != fa03aapi::shipped_motives()[k]) {
            MESSAGE("drive_motive_permille." << fa03api::motive_keys()[k] << " is calibrated: " << l.t.motive(static_cast<std::int64_t>(k)));
        }
    }
    CHECK(wh::check_history_data(c).empty());
}

TEST_CASE("FA-03a 3.1: the fixtures load over the shipped root (guilds-small, guilds-forced, zero)") {
    FA03A_REQUIRE_INTEGRATED();
    for (const auto* c : {&fa03aapi::small_content(), &fa03aapi::forced_content(), &fa03aapi::zero_content()}) {
        CHECK(wh::check_history_data(*c).empty());
    }
    const auto at = [](const wd::ContentSet& c, const char* k) { return p508api::tuning_or(c, "guilds", k, -1); };
    CHECK(at(fa03aapi::small_content(), "drive_ppm") == 300000);
    CHECK(at(fa03aapi::small_content(), "return_permille") == 500);
    CHECK(at(fa03aapi::small_content(), "occasion_years") == 200);
    CHECK(at(fa03aapi::small_content(), "record_span_permille") == 500);
    CHECK(at(fa03aapi::small_content(), "record_margin_years") == 10);
    CHECK(at(fa03aapi::forced_content(), "drive_ppm") == 1000000);
    CHECK(at(fa03aapi::forced_content(), "return_permille") == 1000);
    for (const fa03aapi::NewField& f : fa03aapi::new_fields()) CHECK(at(fa03aapi::zero_content(), f.name.c_str()) == 0);
}

// -------------------------------------------------------------------------------------------- templates (item 8)

TEST_CASE("FA-03a 3.3: the v19 rows of kinds 132 to 134 in history.report (structure, salience)") {
    FA03A_REQUIRE_INTEGRATED();
    const std::string report = file_text(data_root() / "history" / "report.toml");
    for (const auto& [kid, key] : fa03api::new_kinds()) {
        CAPTURE(key);
        const std::size_t a = report.find("kind = \"" + key + "\"");
        REQUIRE(a != std::string::npos);
        const std::string line = report.substr(a, report.find('\n', a) - a);
        CHECK(line.find("salience = " + d(fa03aapi::salience().at(kid))) != std::string::npos);
        if (kid == 132) {
            // FA-05 5.3 (generator 0.42.0): the opener reads `opener` with seventeen words in place of `occasion`
            CHECK((choices(line, "occasion") == 9 || choices(line, "opener") == 17));
            CHECK(choices(line, "band") == 9);
            CHECK(choices(line, "fit") == 9);
            CHECK(choices(line, "renegade") == 2);
        }
        if (kid == 133) CHECK(choices(line, "how") == 6);   // both how choices (verb and the tail)
        if (kid == 134) CHECK(line.find("{settlement:all}") != std::string::npos);
        if (line.find(fa03aapi::templates().at(kid)) == std::string::npos) MESSAGE("template words differ from 3.3: " << line);
    }
}

// ------------------------------------------------------------------------------------------------ reader (item 9)

TEST_CASE("FA-03a 5: the base world reads in both readers and passes G1 to G13") {
    FA03A_REQUIRE_INTEGRATED();
    const db::WorldReader r = chrono_test::open_world(base().path);
    CHECK_FALSE(eng::view_error(r).has_value());
    CHECK(wh::read_history_tables(r).ok());
    CHECK(fa03_check::reader_problems(base().w) == std::vector<std::string>{});
    MESSAGE("base: e134 " << base().e134 << " multi " << base().e134_multi << " return " << base().ret << " occasion 132 "
                          << base().occ132 << " plain 132 " << base().plain132);
}

TEST_CASE("FA-03a 5 G11: the 134's settlement participants are exactly the rows it closes, ascending") {
    FA03A_REQUIRE_INTEGRATED();
    const Base& b = base();
    if (absent(b.e134 == 0, "guild_driven_out")) return;
    const std::string want = ev_at(b.e134) + "guild_driven_out e" + d(b.e134) + " and its rows disagree";
    // Integration reading 2: deleting the only town of a 134 leaves 0 participants of role `settlement`, which the
    // generic role-count check (catalogue 1 to unbounded) reports first (spec 5: generic checks first); G11's own
    // message is tested by dropping one of two towns.
    if (!absent(b.e134_multi == 0, "guild_driven_out of two towns")) {
        refused("G11 town dropped",
                "DELETE FROM event_participant WHERE event = " + d(b.e134_multi) +
                    " AND role = 3 AND seq = (SELECT MAX(seq) FROM event_participant WHERE event = " + d(b.e134_multi) +
                    " AND role = 3);",
                ev_at(b.e134_multi) + "guild_driven_out e" + d(b.e134_multi) + " and its rows disagree");
    }
    refused("G11 another town",
            "UPDATE event_participant SET entity_id = (SELECT MIN(id) FROM settlement WHERE id NOT IN (SELECT entity_id FROM "
            "event_participant WHERE event = " + d(b.e134) + " AND role = 3)) WHERE event = " + d(b.e134) +
                " AND role = 3 AND seq = (SELECT MAX(seq) FROM event_participant WHERE event = " + d(b.e134) + ");",
            want);
    if (!absent(b.e134_multi == 0, "guild_driven_out of two towns")) {
        const auto us = b.w.w.role(b.e134_multi, "settlement");
        refused("G11 order", "UPDATE event_participant SET entity_id = CASE entity_id WHEN " + d(us[0]) + " THEN " + d(us[1]) +
                                 " WHEN " + d(us[1]) + " THEN " + d(us[0]) + " END WHERE event = " + d(b.e134_multi) +
                                 " AND role = 3 AND entity_id IN (" + d(us[0]) + ", " + d(us[1]) + ");",
                ev_at(b.e134_multi) + "guild_driven_out e" + d(b.e134_multi) + " and its rows disagree");
    }
}

TEST_CASE("FA-03a 5 G10: a 133 how 5 cites one earlier 134 of its guild and realm, and no other return cites it") {
    FA03A_REQUIRE_INTEGRATED();
    const Base& b = base();
    if (absent(b.ret == 0, "chapter_opened how 5")) return;
    const std::string want = ev_at(b.ret) + "chapter_opened e" + d(b.ret) + " and its row disagree";
    const std::int64_t x = b.w.causes(b.ret).at(0);
    refused("G10 two causes", "INSERT INTO event_cause VALUES (" + d(b.ret) + ", 1);", want);
    refused("G10 not a 134", "UPDATE event_cause SET cause = 1 WHERE event = " + d(b.ret) + ";", want);
    refused("G10 link", set_value(b.ret, "link", 1), want);
    // another guild's 134 (the first 134 of a different guild, when one exists)
    for (const std::int64_t y : b.w.of("guild_driven_out")) {
        if (y < b.ret && b.w.one(y, "guild") != b.w.one(b.ret, "guild")) {
            refused("G10 other guild", "UPDATE event_cause SET cause = " + d(y) + " WHERE event = " + d(b.ret) + ";", want);
            break;
        }
    }
    // a second return citing the same 134: a later 133 how != 5 made into a return of x
    for (const std::int64_t e : b.w.of("chapter_opened")) {
        if (e > b.ret && b.w.val(e, "how") != 1 && b.w.one(e, "guild") == b.w.one(b.ret, "guild") &&
            b.w.one(e, "civilization") == b.w.one(b.ret, "civilization")) {
            refused("G10 twice", set_value(e, "how", 5) + "DELETE FROM event_cause WHERE event = " + d(e) +
                                     ";INSERT INTO event_cause VALUES (" + d(e) + ", " + d(x) + ");",
                    ev_at(e) + "chapter_opened e" + d(e) + " and its row disagree");
            break;
        }
    }
}

TEST_CASE("FA-03a 5 G13: occasion, band and the causes of a 132 agree") {
    FA03A_REQUIRE_INTEGRATED();
    const Base& b = base();
    const auto msg = [&](std::int64_t e, std::int64_t o, std::int64_t bd) {
        return ev_at(e) + "guild_founded e" + d(e) + " occasion " + d(o) + " band " + d(bd) + " and its causes disagree";
    };
    if (!absent(b.occ132 == 0, "guild_founded with an occasion")) {
        const std::int64_t e = b.occ132, o = b.w.val(e, "occasion"), bd = b.w.val(e, "band");
        refused("G13 occasion changed", set_value(e, "occasion", o % 8 + 1), msg(e, o % 8 + 1, bd));
        refused("G13 occasion dropped", set_value(e, "occasion", 0), msg(e, 0, bd));
        refused("G13 band", set_value(e, "band", (bd + 1) % 9), msg(e, o, (bd + 1) % 9));
    }
    if (!absent(b.plain132 == 0, "guild_founded without an occasion")) {
        const std::int64_t e = b.plain132, bd = b.w.val(e, "band");
        refused("G13 occasion without a cause", set_value(e, "occasion", 3), msg(e, 3, bd));
        // a class cause naming the realm while the occasion is 0: the realm's first class event before it
        const std::int64_t c = b.w.one(e, "civilization");
        std::int64_t x = 0;
        for (const fa03_f::OccKind& k : fa03_f::occ_kinds()) {
            for (const std::int64_t y : b.w.of(k.key)) {
                if (y >= e || (x != 0 && y > x)) continue;
                for (const std::string& r : k.roles) {
                    const auto ids = b.w.w.role(y, r);
                    if (std::find(ids.begin(), ids.end(), c) != ids.end()) x = y;
                }
            }
        }
        const std::vector<std::int64_t> cs = b.w.causes(e);
        if (x != 0 && std::find(cs.begin(), cs.end(), x) == cs.end()) {
            refused("G13 class cause with occasion 0", "INSERT INTO event_cause VALUES (" + d(e) + ", " + d(x) + ");", msg(e, 0, bd));
        }
    }
}

TEST_CASE("FA-03a 1.8: the test-seam constructor refuses more than six definitions") {
    FA03A_REQUIRE_INTEGRATED();
    const std::string p = fa03aapi::six_definitions_problem();
    if (p.rfind("not testable", 0) == 0) {
        MESSAGE(p);
        return;
    }
    CHECK(p == "history: guilds: more than six guild definitions");
}

// ------------------------------------------------------------------------------------------------ report (item 10)

TEST_CASE("FA-03a 4, 7.2 item 10: H28's v19 report holds the reference's lines at both levels") {
    FA03A_REQUIRE_INTEGRATED();
    CHECK(report_lines(HistoryLevel::full).at(0) == fa03aapi::REPORT_HEADER_SPEC);
    CHECK(report_lines(HistoryLevel::summary).at(0) == fa03aapi::REPORT_HEADER_SPEC);
    std::ifstream in(fs::path(UNMAPPED_P3_07_FIXTURE_DIR) / "h28-v19.expected.txt", std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing h28-v19.expected.txt");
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
        } else if (head == "sentence") {
            const std::size_t s2 = rest.find(' ');
            const std::string level = rest.substr(0, s2), text = rest.substr(s2 + 1);
            CHECK(has_part(report_lines(level == "full" ? HistoryLevel::full : HistoryLevel::summary), text));
        } else if (head == "absent") {   // a line the report must not hold (`absent <level> <text>`)
            const std::size_t s2 = rest.find(' ');
            const std::string level = rest.substr(0, s2), text = rest.substr(s2 + 1);
            CHECK_FALSE(has_part(report_lines(level == "full" ? HistoryLevel::full : HistoryLevel::summary), text));
        } else if (head == "pinned") {   // 4.2: an event of P_G is shown in the summary
            const auto ids = hrtest::shown_ids(hrtest::report_of(h28(), HistoryLevel::summary));
            CHECK(ids.count(std::stoll(rest)) == 1U);
        }
    }
    CHECK(n > 40);
}

TEST_CASE("FA-03a 5: H28 and H27 at v19 pass G1 to G13 in both readers and the reference port's checks") {
    FA03A_REQUIRE_INTEGRATED();
    for (const char* name : {"h28-v19", "h27-v19"}) {
        CAPTURE(name);
        const std::string path = hrtest::fixture_world(name);
        const db::WorldReader r = chrono_test::open_world(path);
        CHECK_FALSE(eng::view_error(r).has_value());
        CHECK(wh::read_history_tables(r).ok());
        CHECK(fa03_check::reader_problems(fa03_check::rows_of(path)) == std::vector<std::string>{});
    }
    const fa03_check::World w = fa03_check::rows_of(h28());
    CHECK(fa03_check::summary_pins(w).size() == static_cast<std::size_t>(fa03aapi::SUMMARY_GUILD_PINNED));
}

}  // TEST_SUITE
