// P6-07 quest hooks and placed chronicles (docs/specs/p6-07-quest-hooks.md r2) 18.1 items 1, 3 and 4, CTest entry
// `worldgen-tests-hooks`: the data (the 25 template files and the compiled catalogue, 8.1's checks with their words, the
// ten tuning fields, bounds and defaults, HooksTuning{} equal to the shipped file), the reader (C0 to C6 and H0 to H9 on
// corrupt copies with the exact first errors of the golden's `reader` lines, C0 and H0 also on a `--until spellbooks`
// world; schema 28 and a schema-27 copy refused; the eighteen meta keys), world report v10's two blocks, HookIndex and
// ChronicleIndex accessors and the words.
//
// The first two cases run now (the fixture files against the spec). Every other case needs generator 0.51.0 and
// UNMAPPED_P607_API (p6_07_api.hpp); before integration each returns with a MESSAGE. The base world is hooks-small seed
// 1 at 512 (the golden's `reader_base`).

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "../db_test_support.hpp"
#include "../p3_01_history_support.hpp"
#include "p6_07_api.hpp"
#include "worldgen/db/testing.hpp"

namespace {

namespace fs = std::filesystem;
using p607_f::d;
using p607_f::I64;

// --- data ----------------------------------------------------------------------------------------------------------------
const fs::path& scratch_root() {
    static dbtest::TempDir dir("p607-data");
    static const fs::path root = [] {
        const fs::path r = dir.path() / "root";
        fs::copy(history_test::source_root() / "game" / "data", r, fs::copy_options::recursive);
        return r;
    }();
    return root;
}
fs::path tuning_file() { return scratch_root() / "derive" / "hooks.toml"; }
fs::path template_file(const std::string& key) { return scratch_root() / "quest_hooks" / (key + ".toml"); }
std::string file_text(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}
// The loader's messages with file `p` holding `text` (restored afterwards; an empty `text` removes the file).
std::vector<std::string> messages_with(const fs::path& p, const std::string& text) {
    const std::string saved = file_text(p);
    if (text.empty()) {
        fs::remove(p);
    } else {
        std::ofstream(p, std::ios::binary | std::ios::trunc) << text;
    }
    const auto ms = p607api::data_messages(scratch_root().string());
    { std::ofstream(p, std::ios::binary | std::ios::trunc) << saved; }
    return ms;
}
std::string with_line(const std::string& text, const std::string& key, const std::string& value) {
    std::istringstream in(text);
    std::string o;
    for (std::string l; std::getline(in, l);) o += (l.rfind(key + " =", 0) == 0 ? key + " = " + value : l) + "\n";
    return o;
}
bool any_has(const std::vector<std::string>& ms, const std::string& w) {
    return std::any_of(ms.begin(), ms.end(), [&](const std::string& m) { return m.find(w) != std::string::npos; });
}
std::string bound_message(const p607_f::Field& f, I64 v) {   // 8.2: loader messages as P6-04 10
    return "'derive.hooks." + std::string(f.name) + "' is " + d(v) + "; expected an integer from " + d(f.lo) + " to " + d(f.hi);
}

// --- the base world and its corrupt copies ---------------------------------------------------------------------------------
const std::string& base_path() {
    static const std::string p = p607api::generated(1, 512, p607api::hooks_small(), "small-1");
    return p;
}
std::string corrupt_of(const std::string& from, const std::string& name, const std::string& sql) {
    static dbtest::TempDir dir("p607-corrupt");
    const std::string path = dir.file(name + ".db");
    dbtest::write_file(path, dbtest::read_file(from));
    REQUIRE_MESSAGE(worldgen::db::testing::execute_on_file(path, sql).ok(), "SQL rejected: " << sql);
    return path;
}

}  // namespace

TEST_SUITE("hooks") {

TEST_CASE("P6-07 8.2, 18.3: the fixture tuning holds the ten fields in order, all switches 1, floor_hooks 200, floor_templates 25") {
    const auto fixture = p607_f::read_tuning_file(p607_f::fixture_tuning_path());
    REQUIRE(fixture.size() == p607_f::fields().size() - 5U);   // P6-07b: the fixture root keeps the ten fields; the five of 7.2 are absent = 0
    for (std::size_t k = 0; k < fixture.size(); ++k) {
        const p607_f::Field& f = p607_f::fields()[k];
        CAPTURE(f.name);
        CHECK(fixture[k].first == f.name);
        const std::string n = f.name;
        CHECK(fixture[k].second == (n == "floor_hooks" ? 200 : n == "floor_templates" ? 25 : f.shipped));
    }
}

TEST_CASE("P6-07 6.1, 8.1, 18.3: the fixture's 25 template files match the compiled catalogue; caps 2 on T16, T18 and T25") {
    std::set<std::string> files;
    for (const auto& e : fs::directory_iterator(p607_f::fixture_root() + "/quest_hooks")) files.insert(e.path().filename().string());
    CHECK(files.size() == 26U);   // P6-08a 12a.4 [r2]: creature_sought.toml
    for (const p607_f::Template& t : p607_f::catalogue()) {
        CAPTURE(t.key);
        REQUIRE(files.count(std::string(t.key) + ".toml") == 1U);
        const auto f = p607_f::read_template_file(p607_f::fixture_root() + "/quest_hooks/" + t.key + ".toml");
        CHECK(f.key == t.key);
        CHECK(f.number == t.number);
        CHECK(f.form == t.form);
        CHECK(f.cap == (t.number == 16 || t.number == 18 || t.number == 25 ? 2 : t.cap));
        CHECK_FALSE(f.title.empty());
        CHECK(f.title.size() <= 48U);
    }
}

TEST_CASE("P6-07 6.1, 8.1, 8.2, 18.1 item 1: the compiled catalogue, the fields, HooksTuning{} and the shipped data") {
    P607_REQUIRE_INTEGRATED();
    std::vector<std::string> want;
    for (const std::string& l : p607_f::with_prefix(p607_f::golden(), "template ")) {
        const auto at = l.find(" cap ");
        const auto end = l.find(" params ");
        want.push_back(l.substr(0, at) + l.substr(end));
    }
    CHECK(p607api::engine_catalogue() == want);
    std::vector<std::string> names;
    for (const auto& f : p607_f::fields()) names.emplace_back(f.name);
    CHECK(p607api::engine_fields() == names);
    CHECK(p607api::engine_default_tuning() == p607_f::shipped_tuning());
    CHECK(p607api::hooks_tuning(p607api::shipped()) == p607_f::shipped_tuning());
    CHECK(p607api::engine_meta_keys() == p607_f::meta_keys());
    // the shipped files: the shipped tuning in field order, a template file per key with 6.1's number, form and cap
    const auto shipped = p607_f::read_tuning_file(p607_f::shipped_root() + "/derive/hooks.toml");
    REQUIRE(shipped.size() == p607_f::fields().size());
    for (std::size_t k = 0; k < shipped.size(); ++k) {
        CHECK(shipped[k].first == p607_f::fields()[k].name);
        CHECK(shipped[k].second == p607_f::fields()[k].shipped);
    }
    for (const p607_f::Template& t : p607_f::catalogue()) {
        CAPTURE(t.key);
        const auto f = p607_f::read_template_file(p607_f::shipped_root() + "/quest_hooks/" + t.key + ".toml");
        CHECK(f.number == t.number);
        CHECK(f.form == t.form);
        CHECK(f.cap == t.cap);
    }
    // 8.1: every root with the kind `derive` carries the tuning; the full roots (not the derive overlays routes to
    // spellbooks, which hold only derive/) also carry the template data
    for (const char* root : {"worldgen/tests/data/geo", "worldgen/tests/data/geo-small", "worldgen/tests/data/ferry", "worldgen/tests/data/routes",
                             "worldgen/tests/data/sites", "worldgen/tests/data/marks", "worldgen/tests/data/prizes", "worldgen/tests/data/spellbooks"}) {
        CAPTURE(root);
        // P6-07b: only the ferry root is a copy of game/data; the older roots keep the ten fields of 0.51.0 (the five of 7.2 absent = 0)
        auto old_want = shipped;
        if (std::string(root) != "worldgen/tests/data/ferry") old_want.resize(old_want.size() - 5U);
        CHECK(p607_f::read_tuning_file(p607_f::source_path(std::string(root) + "/derive/hooks.toml")) == old_want);
    }
    for (const char* root : {"worldgen/tests/data/geo", "worldgen/tests/data/geo-small", "worldgen/tests/data/ferry"}) {
        CAPTURE(root);
        CHECK(fs::is_directory(p607_f::source_path(std::string(root) + "/quest_hooks")));
    }
}

TEST_CASE("P6-07 8.1, 8.2: loader messages: bounds of the ten fields, each check of a template file") {
    P607_REQUIRE_INTEGRATED();
    CHECK(p607api::data_messages(scratch_root().string()).empty());
    const std::string text = file_text(tuning_file());
    for (const p607_f::Field& f : p607_f::fields()) {
        CAPTURE(f.name);
        for (const I64 v : {f.lo - 1, f.hi + 1}) CHECK(any_has(messages_with(tuning_file(), with_line(text, f.name, d(v))), bound_message(f, v)));
        CHECK(messages_with(tuning_file(), with_line(text, f.name, d(f.lo))).empty());
        CHECK(messages_with(tuning_file(), with_line(text, f.name, d(f.hi))).empty());
    }
    // the id is required
    CHECK(any_has(messages_with(tuning_file(), ""), "hooks"));
    // 8.1's checks, each with its words (`quest_hook <id>: ...`)
    const fs::path relic = template_file("relic_lost");
    const std::string rt = file_text(relic);
    CHECK(any_has(messages_with(relic, ""), "template relic_lost has no data"));
    CHECK(any_has(messages_with(relic, rt + "\n[quest_hook.no_such_template]\nnumber = 26\ntitle = \"X\"\nform = \"find\"\ncap = 1\n"), "unknown template"));
    CHECK(any_has(messages_with(relic, with_line(rt, "number", "2")), "quest_hook relic_lost"));
    CHECK(any_has(messages_with(relic, with_line(rt, "form", "\"fetch\"")), "quest_hook relic_lost"));
    CHECK(any_has(messages_with(relic, with_line(rt, "title", "\"\"")), "quest_hook relic_lost"));
    CHECK(any_has(messages_with(relic, with_line(rt, "title", "\"" + std::string(49, 'x') + "\"")), "quest_hook relic_lost"));
    CHECK(messages_with(relic, with_line(rt, "title", "\"" + std::string(48, 'x') + "\"")).empty());
    CHECK(any_has(messages_with(relic, with_line(rt, "cap", "1001")), "relic_lost"));
    CHECK(messages_with(relic, with_line(rt, "cap", "0")).empty());
    // a duplicate number: relic_hoarded's file claiming 1
    const fs::path hoard = template_file("relic_hoarded");
    CHECK(any_has(messages_with(hoard, with_line(file_text(hoard), "number", "1")), "quest_hook relic_hoarded"));
}

TEST_CASE("P6-07 9.1, 9.3: schema 28, the stage last, the eighteen meta keys, a schema-27 copy refused") {
    P607_REQUIRE_INTEGRATED();
    const p607_f::WorldRows w = p607_f::read_world(base_path());
    CHECK(w.meta.at("schema_version") == d(p607_f::SCHEMA));
    REQUIRE_FALSE(w.stages.empty());
    CHECK(w.stages.back() == "matter");   // P6-08a 3 [r2]: hooks runs last;   // P6-07a: the stage rock follows hooks
    CHECK(w.stages.at(static_cast<std::size_t>(p607_f::STAGE_INDEX - 1)) == p607_f::STAGE);
    CHECK(static_cast<I64>(w.stages.size()) == p607_f::STAGE_INDEX);   // P6-08a 3 [r2]: hooks is the last of 17
    for (const std::string& k : p607_f::meta_keys()) CHECK_MESSAGE(w.meta.count(k) == 1U, k);
    I64 n = 0;
    for (const auto& [k, v] : w.meta) n += (k.rfind("hooks.", 0) == 0 || k.rfind("chronicles.", 0) == 0) ? 1 : 0;
    CHECK(n == static_cast<I64>(p607_f::meta_keys().size()));
    const p607_f::Tuning t = p607api::hooks_tuning(p607api::hooks_small());
    for (const p607_f::Field& f : p607_f::fields()) CHECK(w.meta.at("hooks." + std::string(f.name)) == d(t.at(f.name)));
    CHECK(p607api::index_problem(base_path()).empty());
    const std::string old = corrupt_of(base_path(), "schema27", "UPDATE meta SET value = '27' WHERE key = 'schema_version'; PRAGMA user_version = 27");
    auto r = worldgen::db::WorldReader::open(old);
    if (r.ok()) {
        CHECK_FALSE(p607api::index_problem(old).empty());
    } else {
        CHECK(r.error().message.find(p607_f::SCHEMA_REFUSAL) != std::string::npos);
    }
}

TEST_CASE("P6-07 12: C0 to C6 and H0 to H9 on corrupt copies of the base world, each with its exact first error") {
    P607_REQUIRE_INTEGRATED();
    REQUIRE(p607api::index_problem(base_path()).empty());
    // the golden's rows of the base world are the stored rows (otherwise the SQL below names other rows)
    const std::string base = p607_f::golden_value("reader_base ");
    REQUIRE(p607_f::detail_hash(base_path(), "quest_hook") == p607_f::golden_value("case " + base + " table quest_hook "));
    REQUIRE(p607_f::detail_hash(base_path(), "chronicle") == p607_f::golden_value("case " + base + " table chronicle "));
    for (const p607_f::Corruption& c : p607_f::corruptions()) {
        CAPTURE(c.name);
        CAPTURE(c.sql);
        CHECK(p607api::index_problem(corrupt_of(base_path(), c.name, c.sql)) == c.message);
    }
}

TEST_CASE("P6-07 3, 12 C0 and H0: --until spellbooks leaves the five tables empty; a row there is refused") {
    P607_REQUIRE_INTEGRATED();
    const std::string sb = p607api::generated_until(1, 512, p607api::hooks_small(), "small-1-spellbooks", "spellbooks");
    const p607_f::WorldRows w = p607_f::read_world(sb);
    CHECK_FALSE(w.has_stage(p607_f::STAGE));
    REQUIRE(w.chronicles.has_value());
    REQUIRE(w.hooks.has_value());
    CHECK(w.chronicles->empty());
    CHECK(w.hooks->empty());
    CHECK(w.params.empty());
    for (const std::string& k : p607_f::meta_keys()) CHECK(w.meta.count(k) == 0U);
    CHECK(p607api::index_problem(sb).empty());
    const std::vector<p607_f::Corruption> all = p607_f::corruptions();   // by value: keep one copy for the iterators
    const auto c0 = std::find_if(all.begin(), all.end(), [](const auto& c) { return c.name == "C0"; });
    const auto h0 = std::find_if(all.begin(), all.end(), [](const auto& c) { return c.name == "H0"; });
    REQUIRE(c0 != all.end());
    REQUIRE(h0 != all.end());
    CHECK(p607api::index_problem(corrupt_of(sb, "c0-until", "INSERT INTO chronicle VALUES (1, 1, 3, 1, 0, 100, 1, 1, 0, 1, 0, 1)")) == c0->message);
    CHECK(p607api::index_problem(corrupt_of(sb, "h0-until", "INSERT INTO quest_hook VALUES (1, 22, 4, 1, 12, 1, 0, 1, 1, 0, 0, 0, 1, 1, 1)")) ==
          h0->message);
    // the report has neither block without the stage
    const std::string rep = p607_f::report_of(sb);
    CHECK(p607_f::report_block(rep, "chronicles").empty());
    CHECK(p607_f::report_block(rep, "quest_hooks").empty());
}

TEST_CASE("P6-07 13: world report v10, [chronicles] then [quest_hooks] right after [spellbooks], both from the stored rows") {
    P607_REQUIRE_INTEGRATED();
    const std::string rep = p607_f::report_of(base_path());
    CHECK(rep.rfind(p607_f::REPORT_HEADER, 0) == 0);
    const auto names = p607_f::block_names(rep);
    const auto at = std::find(names.begin(), names.end(), "spellbooks");
    REQUIRE(at != names.end());
    REQUIRE(std::distance(at, names.end()) >= 3);
    CHECK(*(at + 1) == "chronicles");
    CHECK(*(at + 2) == "quest_hooks");
    const p607_f::WorldRows w = p607_f::read_world(base_path());
    CHECK(p607_f::report_block(rep, "chronicles") == p607_f::chronicle_block(w));
    CHECK(p607_f::report_block(rep, "quest_hooks") == p607_f::hooks_block(w));
    const auto sec = p607api::section_text(base_path());
    REQUIRE(sec.has_value());
    std::string want;
    for (const std::string& l : p607_f::chronicle_block(w)) want += l + "\n";
    for (const std::string& l : p607_f::hooks_block(w)) want += l + "\n";
    CHECK(*sec == want);   // reading H-T18: the section is both blocks' lines, each ended by LF
}

TEST_CASE("P6-07 11: HookIndex and ChronicleIndex accessors and the words") {
    P607_REQUIRE_INTEGRATED();
    std::string words;
    for (const auto& w : p607_f::kind_words()) words += w + "|";
    for (const auto& w : p607_f::state_words()) words += w + "|";
    for (const auto& w : p607_f::class_words()) words += w + "|";
    CHECK(p607api::words() == words);
    const p607_f::WorldRows w = p607_f::read_world(base_path());
    REQUIRE(w.hooks.has_value());
    REQUIRE(w.chronicles.has_value());
    const auto lines = p607api::index_summary(base_path());
    REQUIRE_FALSE(lines.empty());
    CHECK(lines.front() == "ran 1 1");
    // rows in id order, one line each; of_template lists the ids of a template in id order
    I64 nk = 0, nh = 0, nt = 0;
    std::map<I64, std::string> of_t;
    for (const p607_f::HRow& h : *w.hooks) of_t[h[1]] += " " + d(h[0]);
    for (const std::string& l : lines) {
        const auto t = p607_f::tokens(l);
        if (t[0] == "chronicle") {
            const p607_f::KRow& k = (*w.chronicles)[static_cast<std::size_t>(nk++)];
            CHECK(t[1] == d(k[0]));
            CHECK(t[2] == d(k[1]));
            CHECK(t[3] == d(k[3]));
            CHECK(t[4] == d(k[7]));
            CHECK(t[5] == d(k[8]));
            CHECK(t.back() == d(k[0]));   // of_subject finds the row
        } else if (t[0] == "hook") {
            const p607_f::HRow& h = (*w.hooks)[static_cast<std::size_t>(nh++)];
            CHECK(t[1] == d(h[0]));
            CHECK(t[2] == d(h[1]));
            CHECK(t[3] == d(h[2]) + ":" + d(h[3]));
            CHECK(t[4] == d(h[4]) + ":" + d(h[5]));
            CHECK(t[5] == d(h[6]));
            CHECK(t[6] == d(h[11]));
        } else if (t[0] == "template") {
            const p607_f::TRow& r = (*w.templates)[static_cast<std::size_t>(nt++)];
            CHECK(t[1] == d(r.id));
            CHECK(t[2] == r.key);
            CHECK(t[3] == r.form);
        } else if (t[0] == "of_template") {
            const I64 n = std::stoll(t[1]);
            CHECK(l == "of_template " + d(n) + of_t[n]);
        }
    }
    CHECK(nk == static_cast<I64>(w.chronicles->size()));
    CHECK(nh == static_cast<I64>(w.hooks->size()));
    CHECK(nt == p607_f::TEMPLATE_MAX);   // P6-08a [r2]
}

}  // TEST_SUITE
