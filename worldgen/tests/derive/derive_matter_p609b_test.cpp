// P6-09b the great matter (docs/specs/p6-09b-great-matter.md r2), 23 `worldgen-tests-matter`: the data kind `matter` and
// its check `matter_catalogue` (13.1), the tuning `derive.matter` with absent and out-of-range values (13.2), schema 37
// refusing 36, the eight tables, the forty-six meta keys and the codes (14), the reader checks GM0 to GM8 on corrupt
// copies of a shipped world through MatterIndex::load with the exact first error (15; the SQL and the messages are the
// golden's `reader` lines, from the reference), MatterIndex's queries and the word functions (16), world report v22's
// header and [great_matter] block and the dossier (17), `--until hooks` leaving the tables empty (3), and `enabled` 0.
//
// Every case here but the fixture files' and the golden's own needs the stage (P609B_REQUIRE_INTEGRATED).
//
// P6-09e (docs/specs/p6-09e-matter-sides.md r2) moved the stage to 0.63.0, schema 38 and report v23, with fifteen kinds,
// forty-seven fields, seventy-two meta keys and twelve tables: the numbers below are those; the rules P6-09e adds are
// tested in derive_matter_p609e_*_test.cpp.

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

#include <doctest/doctest.h>

#include "../db_test_support.hpp"
#include "../p3_01_history_support.hpp"
#include "p6_09b_api.hpp"
#include "worldgen/db/testing.hpp"

namespace {

namespace fs = std::filesystem;
using namespace p609b_f;

std::string file_text(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}
void write_text(const fs::path& p, const std::string& text) { std::ofstream(p, std::ios::binary | std::ios::trunc) << text; }
fs::path data_root() { return history_test::source_root() / "game" / "data"; }
const fs::path& scratch_root() {   // a scratch copy of game/data (with derive/matter.toml and matters/ at integration)
    static dbtest::TempDir dir("p609b-data");
    static const fs::path root = [] {
        const fs::path r = dir.path() / "root";
        fs::copy(data_root(), r, fs::copy_options::recursive);
        return r;
    }();
    return root;
}
fs::path tuning_file() { return scratch_root() / "derive" / "matter.toml"; }
fs::path kind_file(const std::string& key) { return scratch_root() / "matters" / (key + ".toml"); }
std::string all(const std::vector<std::string>& ms) {
    std::string s;
    for (const auto& m : ms) s += "\n  " + m;
    return s;
}
bool any_has(const std::vector<std::string>& ms, const std::string& w) {
    return std::any_of(ms.begin(), ms.end(), [&](const std::string& m) { return m.find(w) != std::string::npos; });
}
// the data root's messages with derive/matter.toml replaced by `text` (restored after)
std::vector<std::string> messages_with_tuning(const std::string& text) {
    const std::string saved = file_text(tuning_file());
    write_text(tuning_file(), text);
    const auto ms = p609bapi::data_messages(scratch_root().string());
    write_text(tuning_file(), saved);
    return ms;
}
std::string tuning_text(const Tuning& t) {
    std::string s = "[derive.matter]\n";
    for (const Field& f : fields()) s += f.name + " = " + d(t.at(f.name)) + "\n";
    return s;
}
// 13.1: a kind's file as the reference writes it (the fixture copies and the golden's `data` lines)
std::string kind_text(const Kind& k) {
    std::string forms;
    for (const std::string& f : k.forms) forms += (forms.empty() ? "" : ", ") + ("\"" + f + "\"");
    return "[matter." + k.key + "]\nnumber = " + d(k.number) + "\nlabel = \"" + k.label + "\"\nbase = " + d(k.base) +
           "\nenabled = 1\nforms = [" + forms + "]\n";
}
std::string without_comments(const std::string& text) {
    std::string out;
    for (const std::string& l : split(text, '\n')) {
        if (!l.empty() && l[0] != '#') out += l + "\n";
    }
    return out;
}

// --- the base world (the golden's reader base, a shipped world) and its corrupt copies --------------------------------------
const std::string& base_path() {
    static const std::string p = p609bapi::shipped_world(0, 512);
    return p;
}
std::string copy_of(const std::string& name, const std::string& sql) {
    static dbtest::TempDir dir("p609b-corrupt");
    const std::string path = dir.file(name + ".db");
    dbtest::write_file(path, dbtest::read_file(base_path()));
    if (!sql.empty()) REQUIRE_MESSAGE(worldgen::db::testing::execute_on_file(path, sql).ok(), "SQL rejected: " << sql);
    return path;
}
// Index::lines of p6_09b_api.hpp, from the stored rows
std::vector<std::string> lines_from_rows(const World& w) {
    std::vector<std::string> out;
    out.push_back(std::string("ran ") + (w.ran ? "1" : "0"));
    out.push_back(std::string("great ") + (w.rows("matter").empty() ? "0" : "1"));
    for (const Row& m : w.rows("matter")) {
        out.push_back("matter " + m[0] + " " + m[1] + " " + m[2] + " " + m[3] + " " + m[4] + " " + m[5] + " " + m[6] + " " + m[8] + " " + m[9] +
                      " " + m[10] + " " + m[11] + " " + m[7]);
        const I64 mid = num(m, 0);
        for (const Row& r : w.of("matter_place", mid)) out.push_back("place " + join(r, " "));
        for (const Row& r : w.of("matter_actor", mid)) out.push_back("actor " + join(r, " "));
        for (const Row& r : w.of("matter_event", mid)) out.push_back("event " + join(r, " "));
        for (const Row& r : w.of("matter_key", mid)) out.push_back("key " + join(r, " "));
        for (const Row& r : w.of("matter_hook", mid)) out.push_back("hook " + join(r, " "));
    }
    for (const Row& r : w.rows("matter_dungeon")) {
        out.push_back("dungeon " + join(r, " "));
        out.push_back("dungeon_of " + join(r, " "));
    }
    return out;
}
std::set<std::pair<I64, I64>> pairs_of(const std::vector<std::string>& t, std::size_t from) {
    std::set<std::pair<I64, I64>> out;
    for (std::size_t k = from; k < t.size(); ++k) {
        const auto p = split(t[k], ':');
        REQUIRE(p.size() == 2U);
        out.insert({std::stoll(p[0]), std::stoll(p[1])});
    }
    return out;
}

}  // namespace

TEST_SUITE("derive") {

// --- 13, 23: data -------------------------------------------------------------------------------------------------------------

TEST_CASE("P6-09b 13, 23: the fixture overlay holds the fifteen kinds and the forty-seven fields with the spec's values") {
    REQUIRE(kinds().size() == 15U);   // P6-09e 4, 14.2
    REQUIRE(fields().size() == 47U);
    for (const Kind& k : kinds()) {
        CAPTURE(k.key);
        CHECK(without_comments(file_text(fixture_root() + "/matters/" + k.key + ".toml")) == kind_text(k));
        CHECK(k.forms.size() >= 1U);
        CHECK(k.forms.size() <= 8U);
        CHECK(k.label.size() <= 48U);
        CHECK((k.floor_only == 1) == (k.number == 12 || k.number == 13));
        // 13.1: the last form may use only {heart}
        const std::string& last = k.forms.back();
        std::string rest = last;
        for (std::size_t at = rest.find("{heart}"); at != std::string::npos; at = rest.find("{heart}")) rest.erase(at, 7U);
        CHECK(rest.find('{') == std::string::npos);
        for (const std::string& f : k.forms) {
            CHECK(f.find('|') == std::string::npos);
            CHECK(f.size() <= 96U);
        }
    }
    CHECK(without_comments(file_text(fixture_root() + "/derive/matter.toml")) == tuning_text(shipped_tuning()));
    for (const Field& f : fields()) {
        CAPTURE(f.name);
        CHECK(f.lo <= f.shipped);
        CHECK(f.shipped <= f.hi);
    }
    // 14.3, P6-09e 15.3: no field shares a name with a count; seventy-two keys
    for (const std::string& c : count_names()) CHECK(shipped_tuning().count(c) == 0U);
    CHECK(meta_keys().size() == 72U);
}

TEST_CASE("P6-09b 13.1, 13.2, 16: the compiled kinds, the fields, MatterTuning{} and the shipped data equal the spec") {
    P609B_REQUIRE_INTEGRATED();
    std::vector<std::string> want;
    for (const Kind& k : kinds()) want.push_back(d(k.number) + " " + k.key + " " + d(k.floor_only));
    CHECK(p609bapi::engine_kinds() == want);
    std::vector<std::string> names;
    for (const Field& f : fields()) names.push_back(f.name);
    CHECK(p609bapi::engine_fields() == names);
    CHECK(p609bapi::engine_default_tuning() == shipped_tuning());                 // MatterTuning{} equals the shipped file
    CHECK(p609bapi::matter_tuning(p609bapi::shipped()) == shipped_tuning());
    CHECK(p609bapi::engine_meta_keys() == meta_keys());
    CHECK(p609bapi::engine_kind_data(p609bapi::shipped()) == with_prefix(golden(), "kind "));
    std::map<std::string, I64> c;
    for (const auto& kv : p609bapi::engine_constants()) c[kv.first] = kv.second;
    CHECK(c["kind_count"] == 15);
    CHECK(c["type_structure"] == 24);
    CHECK(c["state_at_large"] == 1);
    CHECK(c["state_contained"] == 2);
    CHECK(c["state_unredressed"] == 3);
    CHECK(c["role_threat"] == 1);
    CHECK(c["role_party"] == 9);
    CHECK(c["place_heart"] == 1);
    CHECK(c["place_scar"] == 7);
    CHECK(c["tie_free"] == 0);
    CHECK(c["tie_kin"] == 5);
    const auto words = p609bapi::words();
    REQUIRE(words.size() == 5U);
    CHECK(words[0] == join(state_words(), "|"));
    CHECK(words[1] == join(actor_words(), "|"));
    CHECK(words[2] == join(place_words(), "|"));
    CHECK(words[3] == join(tie_words(), "|"));
    std::vector<std::string> keys;
    for (const Kind& k : kinds()) keys.push_back(k.key);
    CHECK(words[4] == join(keys, "|"));
}

TEST_CASE("P6-09b 13.1: the shipped data root loads, and matter_catalogue gives the golden's messages on edited kinds") {
    P609B_REQUIRE_INTEGRATED();
    const auto clean = p609bapi::data_messages(scratch_root().string());
    REQUIRE_MESSAGE(clean.empty(), all(clean));
    const auto cases = data_cases();
    REQUIRE(cases.size() >= 8U);
    for (const DataCase& c : cases) {
        CAPTURE(c.name);
        const fs::path f = kind_file(c.key);
        const bool had = fs::exists(f);
        const std::string saved = had ? file_text(f) : std::string();
        if (c.toml.empty()) {
            REQUIRE(had);
            fs::remove(f);   // `missing`: the kind has no data
        } else {
            write_text(f, c.toml);
        }
        const auto ms = p609bapi::data_messages(scratch_root().string());
        if (had) {
            write_text(f, saved);
        } else {
            fs::remove(f);
        }
        CHECK_MESSAGE(any_has(ms, c.message), "want: " << c.message << "; have:" << all(ms));
    }
    CHECK(p609bapi::data_messages(scratch_root().string()).empty());   // restored
}

TEST_CASE("P6-09b 13.2: an absent field gives the shipped value; a value outside its range is refused") {
    P609B_REQUIRE_INTEGRATED();
    {   // every field absent
        const std::string saved = file_text(tuning_file());
        write_text(tuning_file(), "[derive.matter]\n");
        const history_test::Load l = history_test::load_disk(scratch_root());
        write_text(tuning_file(), saved);
        REQUIRE_MESSAGE(l.ok(), history_test::dump(l));
        CHECK(p609bapi::matter_tuning(*l.content) == shipped_tuning());
    }
    {   // one field set, the rest absent
        const std::string saved = file_text(tuning_file());
        write_text(tuning_file(), "[derive.matter]\nworthy_score = 451\n");
        const history_test::Load l = history_test::load_disk(scratch_root());
        write_text(tuning_file(), saved);
        REQUIRE_MESSAGE(l.ok(), history_test::dump(l));
        Tuning want = shipped_tuning();
        want["worthy_score"] = 451;
        CHECK(p609bapi::matter_tuning(*l.content) == want);
    }
    for (const char* name : {"enabled", "worthy_score", "relic_min_corruptions", "blight_min_strength", "events_max", "great_reach_permille"}) {
        const auto f = std::find_if(fields().begin(), fields().end(), [&](const Field& x) { return x.name == name; });
        REQUIRE(f != fields().end());
        for (const I64 v : {f->lo - 1, f->hi + 1}) {
            CAPTURE(f->name);
            CAPTURE(v);
            Tuning t = shipped_tuning();
            t[f->name] = v;
            const auto ms = messages_with_tuning(tuning_text(t));
            CHECK_MESSAGE(any_has(ms, f->name), all(ms));
        }
        for (const I64 v : {f->lo, f->hi}) {   // both ends are inside
            Tuning t = shipped_tuning();
            t[f->name] = v;
            const auto ms = messages_with_tuning(tuning_text(t));
            CHECK_MESSAGE(ms.empty(), f->name << " = " << v << all(ms));
        }
    }
    CHECK(any_has(messages_with_tuning("[derive.matter]\nno_such_field = 1\n"), "no_such_field"));
}

// --- 14: schema, tables, meta ---------------------------------------------------------------------------------------------------

TEST_CASE("P6-09b 14.1, 14.3, 3: schema 38 refuses 37; a world that ran the stage holds the 72 meta keys, canonical") {
    P609B_REQUIRE_INTEGRATED();
    const std::string old = copy_of("schema37", "UPDATE meta SET value = '37' WHERE key = 'schema_version'; PRAGMA user_version = 37");
    auto r = worldgen::db::WorldReader::open(old);
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().message.find(SCHEMA_REFUSAL) != std::string::npos);
    const World w = read_world(base_path());
    REQUIRE(w.ran);
    CHECK(w.meta.at("schema_version") == d(SCHEMA));
    CHECK(w.meta.at("generator_version") == VERSION);
    for (const std::string& k : meta_keys()) {
        CAPTURE(k);
        REQUIRE(w.meta.count(k) == 1U);
        CHECK(d(std::stoll(w.meta.at(k))) == w.meta.at(k));   // canonical decimal
    }
    CHECK(w.tuning() == shipped_tuning());
    // 3: the twentieth and last stage, after hooks
    REQUIRE(w.stages.size() == static_cast<std::size_t>(STAGE_INDEX));
    CHECK(w.stages.back() == STAGE);
    CHECK(w.stages[w.stages.size() - 2U] == "hooks");
    // 14.1: the eight tables exist and are the last of the file's tables, in order
    auto opened = worldgen::db::WorldReader::open(base_path());
    REQUIRE(opened.ok());
    for (const std::string& t : tables()) {
        CAPTURE(t);
        CHECK(p603_f::detail::has_table(opened.value(), t));
    }
    const auto bad = stored_problems(w);
    CHECK_MESSAGE(bad.empty(), all(bad));
    // 14.2: matter_kind carries the data
    const auto& ks = w.rows("matter_kind");
    REQUIRE(ks.size() == 15U);
    for (const Kind& k : kinds()) {
        const Row& row = ks[static_cast<std::size_t>(k.number - 1)];
        CHECK(row == Row{d(k.number), k.key, k.label, d(k.base), "1", d(k.floor_only), join(k.forms, "|")});
    }
}

TEST_CASE("P6-09b 3, 15 GM0, 17: --until hooks leaves the eight tables empty, with no matter key, block or dossier") {
    P609B_REQUIRE_INTEGRATED();
    const std::string path = p609bapi::generated_until(0, 512, p609bapi::shipped(), "until-hooks", "hooks");
    const World w = read_world(path);
    CHECK_FALSE(w.ran);
    REQUIRE(w.has_tables);
    for (const std::string& t : tables()) {
        CAPTURE(t);
        CHECK(w.rows(t).empty());
    }
    for (const std::string& k : meta_keys()) CHECK(w.meta.count(k) == 0U);
    const p609bapi::Index x = p609bapi::index(path);
    CHECK(x.error.empty());
    REQUIRE(x.lines.size() == 2U);
    CHECK(x.lines[0] == "ran 0");
    CHECK(x.lines[1] == "great 0");
    const std::string rep = p609bapi::world_report(path);
    CHECK(rep.rfind(std::string(REPORT_HEADER) + "\n", 0) == 0);
    CHECK(report_block(rep, "great_matter").empty());
    const auto dos = p609bapi::dossier(path);
    CHECK(dos.second == NO_STAGE_MESSAGE);
    // every earlier table is the full world's (the stage changes no earlier byte, 20)
    const World full = read_world(base_path());
    CHECK(full.ids == w.ids);
    CHECK(full.great == w.great);
}

TEST_CASE("P6-09b 13.2: enabled 0 writes matter_kind only; the world still reads and reports") {
    P609B_REQUIRE_INTEGRATED();
    const std::string path = p609bapi::generated(0, 512, p609bapi::with_matter({{"enabled", 0}}), "disabled-0-512");
    const World w = read_world(path);
    REQUIRE(w.ran);
    CHECK(w.rows("matter_kind").size() == 15U);
    for (const std::string& t : tables()) {
        if (t != "matter_kind") CHECK_MESSAGE(w.rows(t).empty(), t);
    }
    CHECK(w.meta_int("matter.enabled") == 0);
    CHECK(w.meta_int("matter.kind") == 0);
    CHECK(w.meta_int("matter.floor") == 0);
    CHECK(p609bapi::index(path).error.empty());
    const auto blk = report_block(p609bapi::world_report(path), "great_matter");
    CHECK(blk == block_lines(w));
    REQUIRE(blk.size() == 45U);   // 27 lines of 09b and the 18 of P6-09e 18
    CHECK(blk[1] == "kind = none");
}

// --- 15: reader checks on corrupt copies ------------------------------------------------------------------------------------------

TEST_CASE("P6-09b 15, 23: MatterIndex::load gives each check's exact first error on the corrupt copies of the golden") {
    P609B_REQUIRE_INTEGRATED();
    REQUIRE(golden_value("reader_base ") == "shipped-0-512");
    const World w = read_world(base_path());
    for (const std::string& t : tables()) {   // the rows the golden's SQL and messages were made for
        const auto g = tokens(world_value("shipped-0-512", "table " + t));
        REQUIRE(g.size() == 2U);
        REQUIRE_MESSAGE(table_hash(w.rows(t)) == g[1], "table " << t << " differs from the golden: the reader cases do not apply");
    }
    CHECK(p609bapi::index(base_path()).error.empty());
    const auto cases = reader_cases();
    REQUIRE(cases.size() >= 30U);
    std::set<std::string> checks;
    for (const ReaderCase& c : cases) {
        CAPTURE(c.name);
        CAPTURE(c.sql);
        checks.insert(c.name.substr(0, 3));
        std::string path;
        if (c.name.rfind("GM0", 0) == 0) {   // GM0: rows in a world without the stage
            path = copy_of("gm0-src", "");
            dbtest::write_file(path, dbtest::read_file(p609bapi::generated_until(0, 512, p609bapi::shipped(), "until-hooks", "hooks")));
            REQUIRE(worldgen::db::testing::execute_on_file(path, c.sql).ok());
        } else {
            path = copy_of(c.name, c.sql);
        }
        const p609bapi::Index x = p609bapi::index(path);
        CHECK(x.error == c.message);
        CHECK(x.code == (c.meta_check() ? 1 : 2));   // meta_value_invalid for GM1, corrupt_layer for the rest
    }
    for (const char* g : {"GM0", "GM1", "GM2", "GM3", "GM4", "GM5", "GM6", "GM7", "GM8"}) CHECK_MESSAGE(checks.count(g) == 1U, g);
}

// --- 16: MatterIndex ----------------------------------------------------------------------------------------------------------------

TEST_CASE("P6-09b 16: MatterIndex reads the stored rows; of_entity, at_site, at_settlement and dungeon") {
    P609B_REQUIRE_INTEGRATED();
    for (const std::uint64_t seed : {std::uint64_t{0}, std::uint64_t{1}}) {
        CAPTURE(seed);
        const std::string path = p609bapi::shipped_world(seed, 512);
        const World w = read_world(path);
        const p609bapi::Index x = p609bapi::index(path);
        REQUIRE_MESSAGE(x.error.empty(), x.error);
        CHECK(x.lines == lines_from_rows(w));
        std::size_t n = 0;
        for (const std::string& l : p609bapi::index_queries(path)) {
            CAPTURE(l);
            const auto t = tokens(l);
            REQUIRE(t.size() >= 2U);
            std::set<std::pair<I64, I64>> want;
            if (t[0] == "of_entity") {   // (matter, actor role; 0 = subject)
                const auto e = split(t[1], ':');
                for (const Row& m : w.rows("matter")) {
                    if (m[5] == e[0] && m[6] == e[1]) want.insert({num(m, 0), 0});
                }
                for (const Row& a : w.rows("matter_actor")) {
                    if (a[3] == e[0] && a[4] == e[1]) want.insert({num(a, 0), num(a, 2)});
                }
            } else if (t[0] == "at_site") {   // (matter, place role)
                for (const Row& p : w.rows("matter_place")) {
                    if (p[4] == t[1]) want.insert({num(p, 0), num(p, 2)});
                }
            } else if (t[0] == "at_settlement") {   // the places with site 0
                for (const Row& p : w.rows("matter_place")) {
                    if (p[4] == "0" && p[5] == t[1]) want.insert({num(p, 0), num(p, 2)});
                }
            } else {
                CHECK(l == "dungeon_of 999999999 null");
                continue;
            }
            CHECK(pairs_of(t, 2) == want);
            CHECK(t.size() - 2U == want.size());   // no pair twice
            ++n;
        }
        CHECK(n >= 4U);
    }
}

TEST_CASE("P6-09b 16: MatterIndex::from_rows answers the queries on two hand entries") {
    P609B_REQUIRE_INTEGRATED();
    const auto got = p609bapi::from_rows_lines();
    const std::vector<std::string> want = {"ran 1",
                                           "great 1",
                                           "matter 1 5 1 0 700 8 4 950 30 12 0 The Terror of Alda",
                                           "place 1 1 1 1 60 0 2 510 500 7 8 4",
                                           "place 1 2 2 2 0 10 1 100 100 0 0 0",
                                           "actor 1 1 1 8 4 12 0 0 0 0 0 0 0 0",
                                           "event 1 30 1",
                                           "key 1 1 21 2 3 2 0 0 0 0",
                                           "hook 1 9 2",
                                           "matter 2 10 2 0 560 7 1 600 32 30 0 The Hidden Fire of Zul",
                                           "place 2 1 1 2 0 30 3 900 900 0 0 0",
                                           "actor 2 1 1 7 1 32 0 0 0 0 0 0 0 0",
                                           "event 2 32 1",
                                           "dungeon 7 1 1",
                                           "dungeon_of 7 1 1",
                                           "dungeon 9 0 0",
                                           "dungeon_of 9 0 0"};
    REQUIRE(got.size() == want.size() + 5U);
    CHECK(std::vector<std::string>(got.begin(), got.begin() + static_cast<std::ptrdiff_t>(want.size())) == want);
    const auto q = [&](std::size_t k) { return pairs_of(tokens(got[want.size() + k]), 2); };
    using P = std::set<std::pair<I64, I64>>;
    CHECK(q(0) == P{{1, 0}, {1, 1}});   // monster 4: the subject (0) and the threat (1) of matter 1 (reading T-22)
    CHECK(q(1) == P{{2, 0}, {2, 1}});
    CHECK(q(2) == P{{1, 1}});           // site 60: the heart of matter 1
    CHECK(q(3) == P{{1, 2}});           // settlement 10: its approach
    CHECK(q(4) == P{{2, 1}});
}

// --- 17: the report block and the dossier --------------------------------------------------------------------------------------------

TEST_CASE("P6-09b 17: report v22 heads the report and holds [great_matter] after [quest_hooks], from the stored rows") {
    P609B_REQUIRE_INTEGRATED();
    for (const std::uint64_t seed : {std::uint64_t{0}, std::uint64_t{1}}) {
        CAPTURE(seed);
        const std::string path = p609bapi::shipped_world(seed, 512);
        const World w = read_world(path);
        const std::string rep = p609bapi::world_report(path);
        CHECK(rep.rfind(std::string(REPORT_HEADER) + "\n", 0) == 0);
        const auto names = p607_f::block_names(rep);
        const auto at = std::find(names.begin(), names.end(), std::string("great_matter"));
        REQUIRE(at != names.end());
        REQUIRE(at != names.begin());
        CHECK(*(at - 1) == "quest_hooks");
        CHECK(std::count(names.begin(), names.end(), std::string("great_matter")) == 1);
        const auto blk = report_block(rep, "great_matter");
        const auto want = block_lines(w);
        CHECK(blk == want);
        REQUIRE(want.size() == 45U);
        const auto sec = p609bapi::section_text(path);
        REQUIRE(sec.has_value());
        std::string text;
        for (const std::string& l : want) text += l + "\n";   // each line ends with LF
        CHECK(*sec == text);
        CHECK(rep.find(text) != std::string::npos);
    }
}

TEST_CASE("P6-09b 17: the dossier names every matter in rank order with its label line and its blocks' rows") {
    P609B_REQUIRE_INTEGRATED();
    for (const std::uint64_t seed : {std::uint64_t{0}, std::uint64_t{1}}) {
        CAPTURE(seed);
        const std::string path = p609bapi::shipped_world(seed, 512);
        const World w = read_world(path);
        const auto dos = p609bapi::dossier(path);
        REQUIRE_MESSAGE(dos.second.empty(), dos.second);
        CHECK(dos.first.find('\r') == std::string::npos);
        CHECK_FALSE(dos.first.empty());
        CHECK(dos.first.back() == '\n');
        CHECK(skeleton_of_text(dos.first) == dossier_skeleton(w));
        CHECK(dos.first.rfind("great matter: " + w.rows("matter").at(0)[7] + "\n", 0) == 0);
        CHECK(p609bapi::dossier(path).first == dos.first);
    }
}

}  // TEST_SUITE
