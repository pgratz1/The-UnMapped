// P6-08d the sky table (docs/specs/p6-08d-sky-table.md r1), 22.1 `worldgen-tests-sky`: the data kind `asterism` and its
// check `asterism_shape` (9), the tuning check `sky_ranges` (8) with round 2's band check, the schema-34 refusal of 33
// (11.1), the 45 meta keys (11.3; round 2 adds `bands` and `band_step_su`), the reader checks SK0 to SK10 on corrupt copies of a sky-small world through SkyIndex::load with
// the exact first error (13; the SQL and the messages are the golden's `reader` lines, from the reference), SkyIndex's
// queries and sky_tide_text (12), world report v17's header and [sky] block (15), and render_sky's buffer (16; its hashes
// are the golden test's).
//
// Every case here but the fixture files' needs the 0.58.0 stage.

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "../db_test_support.hpp"
#include "../p3_01_history_support.hpp"
#include "p6_08d_api.hpp"
#include "worldgen/db/testing.hpp"

namespace {

namespace fs = std::filesystem;
using namespace p608d_f;

std::string file_text(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}
fs::path data_root() { return history_test::source_root() / "game" / "data"; }
const fs::path& scratch_root() {   // a scratch copy of game/data (with derive/sky.toml and asterisms/ at integration)
    static dbtest::TempDir dir("p608d-data");
    static const fs::path root = [] {
        const fs::path r = dir.path() / "root";
        fs::copy(data_root(), r, fs::copy_options::recursive);
        return r;
    }();
    return root;
}
fs::path sky_file() { return scratch_root() / "derive" / "sky.toml"; }
fs::path asterism_dir() { return scratch_root() / "asterisms"; }   // GUESS: the kind's directory (9)
std::string all(const std::vector<std::string>& ms) {
    std::string s;
    for (const auto& m : ms) s += "\n  " + m;
    return s;
}
bool any_has(const std::vector<std::string>& ms, const std::string& w) {
    return std::any_of(ms.begin(), ms.end(), [&](const std::string& m) { return m.find(w) != std::string::npos; });
}
// the data root's messages with derive/sky.toml replaced by `text` (restored after)
std::vector<std::string> messages_with_tuning(const std::string& text) {
    const std::string saved = file_text(sky_file());
    { std::ofstream(sky_file(), std::ios::binary | std::ios::trunc) << text; }
    const auto ms = p608dapi::data_messages(scratch_root().string());
    { std::ofstream(sky_file(), std::ios::binary | std::ios::trunc) << saved; }
    return ms;
}
// the data root's messages with one more asterism file (removed after)
std::vector<std::string> messages_with_asterism(const std::string& text) {
    const fs::path f = asterism_dir() / "zz_p608d_test.toml";
    { std::ofstream(f, std::ios::binary | std::ios::trunc) << text; }
    const auto ms = p608dapi::data_messages(scratch_root().string());
    fs::remove(f);
    return ms;
}
std::string tuning_text(const Tuning& t) {
    std::string s = "[derive.sky]\n";
    for (const Field& f : fields()) s += f.name + " = " + d(t.at(f.name)) + "\n";
    return s;
}
struct Ast {
    std::string id, domain = "ruin", camp = "good", race = "dwarf";
    int heart = 1;
    std::vector<std::pair<int, int>> stars = {{0, 0}, {3, 0}, {0, 3}};
    std::vector<std::pair<int, int>> lines = {{1, 2}, {1, 3}};
};
std::string ast_text(const Ast& a) {   // GUESS: one table `[asterism.<id>]` per definition, fields in the order of 9
    std::string s = "[asterism." + a.id + "]\nname = \"the Test\"\ndomain = \"" + a.domain + "\"\ncamp = \"" + a.camp + "\"\nrace = \"" +
                    a.race + "\"\nheart = " + std::to_string(a.heart) + "\nstars = [";
    for (std::size_t i = 0; i < a.stars.size(); ++i) {
        s += (i ? ", " : "") + std::string("{ x = ") + std::to_string(a.stars[i].first) + ", y = " + std::to_string(a.stars[i].second) + " }";
    }
    s += "]\nlines = [";
    for (std::size_t i = 0; i < a.lines.size(); ++i) {
        s += (i ? ", " : "") + std::string("{ a = ") + std::to_string(a.lines[i].first) + ", b = " + std::to_string(a.lines[i].second) + " }";
    }
    return s + "]\n";
}

// --- the base world (sky-small seed 0 at 512) and its corrupt copies -------------------------------------------------------
const std::string& base_path() {
    static const std::string p = p608dapi::generated(0, 512, p608dapi::sky_content("sky-small"), "sky-small-0-512");
    return p;
}
std::string copy_of(const std::string& name, const std::string& sql) {
    static dbtest::TempDir dir("p608d-corrupt");
    const std::string path = dir.file(name + ".db");
    dbtest::write_file(path, dbtest::read_file(base_path()));
    if (!sql.empty()) REQUIRE_MESSAGE(worldgen::db::testing::execute_on_file(path, sql).ok(), "SQL rejected: " << sql);
    return path;
}

}  // namespace

TEST_SUITE("derive") {

// --- 8, 9, 22.4: data ---------------------------------------------------------------------------------------------------------

TEST_CASE("P6-08d 8, 22.4: the fixture files hold every field of 8 in order, within range") {
    CHECK(fields().size() == 36U);      // round 2 notes 1: r1's 34 and bands, band_step_su
    CHECK(meta_keys().size() == 45U);   // 36 + 9 (the numbers of the spec's prose)
    CHECK(std::is_sorted(meta_keys().begin(), meta_keys().end()));
    for (const std::string name : {"sky-small", "sky-field", "sky-tight", "sky-overlap"}) {
        CAPTURE(name);
        std::vector<std::string> order, want;
        for (const auto& [k, v] : read_fields(fixture_path(name))) order.push_back(k);
        for (const Field& f : fields()) want.push_back(f.name);
        CHECK(order == want);
        const Tuning t = fixture_tuning(name);
        for (const Field& f : fields()) {
            CHECK(t.at(f.name) >= f.lo);
            CHECK(t.at(f.name) <= f.hi);
        }
    }
    const Tuning fld = fixture_tuning("sky-field");
    CHECK(fld.at("field_stars") == 300);
    CHECK(fld.at("moon_period") == 28);
    CHECK(fld.at("moon_new") == 1);
    CHECK(fld.at("spread") == 0);
    CHECK(fld.at("bands") == 2);
    // every fixture but sky-tight passes the band check of round 2 (sky-tight and sky-overlap have one band: the r1 rule)
    for (const std::string name : {"sky-small", "sky-field", "sky-tight", "sky-overlap"}) CHECK(dec_top(fixture_tuning(name)) <= DEC_TOP_MAX_SU);
    CHECK(fixture_tuning("sky-tight").at("bands") == 1);
    CHECK(fixture_tuning("sky-overlap").at("bands") == 1);
}

TEST_CASE("P6-08d 8: the shipped data root loads, and sky_ranges gives the golden's messages on edited tunings") {
    P608D_REQUIRE_INTEGRATED();
    const auto clean = p608dapi::data_messages(scratch_root().string());
    REQUIRE_MESSAGE(clean.empty(), all(clean));
    // the golden's `tuning_message <case> <message>` (the reference's bad_tunings)
    const std::map<std::string, Tuning> edits = {
        {"dec", {{"dec_min_su", 3000}, {"dec_max_su", 2000}}}, {"heart", {{"heart_mag_max", 16}}},
        {"moon", {{"moon_period", 28}, {"moon_new", 29}}}, {"spacing", {{"jitter_su", 30}}},
        {"dec_top", {{"band_step_su", 3000}}}, {"dec_top_moon", {{"band_step_su", 2241}, {"moon_new", 31}}},
        {"tight", {{"dec_max_su", 4200}, {"scale_min", 1000}, {"jitter_su", 20}}},
        {"several", {{"scale_min", 900}, {"scale_max", 800}, {"field_mag_min", 59}, {"field_mag_max", 40}}}};
    for (const auto& [name, e] : edits) {
        CAPTURE(name);
        Tuning t = shipped_tuning();
        for (const auto& [k, v] : e) t[k] = v;
        const auto ms = messages_with_tuning(tuning_text(t));
        const auto want = golden_with("tuning_message " + name + " ");
        REQUIRE_FALSE(want.empty());
        for (const std::string& l : want) {
            const std::string m = l.substr(("tuning_message " + name + " ").size());
            CHECK_MESSAGE(any_has(ms, m), m << all(ms));
        }
    }
    // a field out of its range is the loader's (P6-05 8)
    Tuning t = shipped_tuning();
    t["latitude_su"] = 5601;
    CHECK_FALSE(messages_with_tuning(tuning_text(t)).empty());
    // the fixture sky-tight as written is refused (S-14)
    CHECK(any_has(messages_with_tuning(file_text(fixture_path("sky-tight"))), "must be at least 3"));
}

TEST_CASE("P6-08d 8 (round 2 notes 1): the band check refuses a top above 4900, at its edge, in order after the moon check") {
    P608D_REQUIRE_INTEGRATED();
    const std::string msg = "sky: dec_max_su + (bands - 1) * band_step_su must be at most 4900";
    REQUIRE(golden_with("tuning_message dec_top ") == std::vector<std::string>{"tuning_message dec_top " + msg});
    // shipped 420 + 2 x 2240 = 4900 passes; 2241 gives 4902 and is refused
    Tuning t = shipped_tuning();
    t["band_step_su"] = 2240;
    CHECK(dec_top(t) == 4900);
    CHECK(messages_with_tuning(tuning_text(t)).empty());
    t["band_step_su"] = 2241;
    CHECK(any_has(messages_with_tuning(tuning_text(t)), msg));
    // one band: the top is dec_max_su whatever the step
    t["bands"] = 1;
    t["band_step_su"] = 3000;
    CHECK(messages_with_tuning(tuning_text(t)).empty());
    t["dec_max_su"] = 4200;
    t["dec_min_su"] = 4200;
    CHECK(messages_with_tuning(tuning_text(t)).empty());
    // two bands: 4200 + 1 x 700 = 4900 passes, 701 is refused
    t["bands"] = 2;
    t["band_step_su"] = 700;
    CHECK(messages_with_tuning(tuning_text(t)).empty());
    t["band_step_su"] = 701;
    CHECK(any_has(messages_with_tuning(tuning_text(t)), msg));
    // the moon check's message comes before the band check's (the golden's dec_top_moon, in order)
    const auto want = golden_with("tuning_message dec_top_moon ");
    REQUIRE(want.size() == 2U);
    Tuning u = shipped_tuning();
    u["band_step_su"] = 2241;
    u["moon_new"] = 31;
    // the loader may give both in one message: compare their places in the joined text
    const auto ms = messages_with_tuning(tuning_text(u));
    const std::string joined = all(ms);
    const std::size_t at_moon = joined.find("moon_new above moon_period"), at_top = joined.find(msg);
    REQUIRE_MESSAGE(at_moon != std::string::npos, joined);
    REQUIRE_MESSAGE(at_top != std::string::npos, joined);
    CHECK_MESSAGE(at_moon < at_top, joined);
    // a range outside the loader's: bands 0 and 4, band_step_su -1 and 3001
    for (const auto& [k, v] : std::vector<std::pair<std::string, I64>>{{"bands", 0}, {"bands", 4}, {"band_step_su", -1}, {"band_step_su", 3001}}) {
        CAPTURE(k);
        CAPTURE(v);
        Tuning x = shipped_tuning();
        x[k] = v;
        CHECK_FALSE(messages_with_tuning(tuning_text(x)).empty());
    }
    // a file without the two round 2 fields is refused (both are required)
    std::string without;
    for (const Field& f : fields()) {
        if (f.name != "bands" && f.name != "band_step_su") without += f.name + " = " + d(shipped_tuning().at(f.name)) + "\n";
    }
    CHECK_FALSE(messages_with_tuning("[derive.sky]\n" + without).empty());
}

TEST_CASE("P6-08d 9: asterism_shape gives the golden's messages on hand definitions") {
    P608D_REQUIRE_INTEGRATED();
    REQUIRE(fs::is_directory(asterism_dir()));
    std::map<std::string, std::vector<Ast>> cases;
    {
        Ast a{"a"};
        a.stars = {{0, 0}, {9, 1}, {0, 3}};
        cases["outside"] = {a};
    }
    {
        Ast a{"a"};
        a.stars = {{0, 0}, {3, 0}, {3, 0}};
        cases["coincide"] = {a};
    }
    {
        Ast a{"a"};
        a.heart = 4;
        cases["heart"] = {a};
    }
    {
        Ast a{"a"};
        a.lines = {{1, 1}, {1, 4}, {1, 2}, {1, 3}};
        cases["line_bad"] = {a};
    }
    {
        Ast a{"a"};
        a.lines = {{1, 2}, {2, 1}, {1, 3}};
        cases["line_repeats"] = {a};
    }
    {
        Ast a{"a"};
        a.stars.push_back({-3, -3});
        cases["not_connected"] = {a};
    }
    cases["same_fit"] = {Ast{"a"}, Ast{"b"}};
    for (const auto& [name, defs] : cases) {
        CAPTURE(name);
        std::string text;
        for (const Ast& a : defs) text += ast_text(a);
        const auto ms = messages_with_asterism(text);
        const auto want = golden_with("asterism_message " + name + " ");
        REQUIRE_FALSE(want.empty());
        for (const std::string& l : want) {
            const std::string m = l.substr(("asterism_message " + name + " ").size());
            CHECK_MESSAGE(any_has(ms, m), m << all(ms));
        }
    }
    // a definition with the same fit as a shipped one (lamp: lore, any, any)
    Ast dup{"a"};
    dup.domain = "lore";
    dup.camp = "any";
    dup.race = "any";
    CHECK(any_has(messages_with_asterism(ast_text(dup)), "fit the same gods"));
    CHECK(golden_with("asterism_messages shipped ") == std::vector<std::string>{"asterism_messages shipped 0"});
}

// --- 11: schema and meta --------------------------------------------------------------------------------------------------------

TEST_CASE("P6-08d 11.1, 11.3: schema 34 refuses 33, and a world that ran sky holds the 43 meta keys, canonical") {
    P608D_REQUIRE_INTEGRATED();
    const std::string old = copy_of("schema33", "UPDATE meta SET value = '33' WHERE key = 'schema_version'; PRAGMA user_version = 33");
    auto r = worldgen::db::WorldReader::open(old);
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().message.find("world schema version 33, this build reads 36") != std::string::npos);
    const World w = load_world(base_path());
    CHECK(w.ran_sky());
    CHECK(w.meta.at("schema_version") == "36"); /* P6-09a (L-A2): schema 36 */
    std::vector<std::string> keys;
    for (const auto& [k, v] : w.meta) {
        if (k.rfind("sky.", 0) == 0) {
            keys.push_back(k);
            CHECK_MESSAGE(d(std::stoll(v)) == v, k << " = " << v);   // canonical decimal
        }
    }
    CHECK(keys == meta_keys());
    const Tuning t = fixture_tuning("sky-small");
    for (const Field& f : fields()) CHECK(w.meta_int("sky." + f.name) == t.at(f.name));
    // 3: the stage runs between creatures and hooks
    const std::string stages = w.meta.at("stages");
    CHECK(stages.find(",creatures,structures,sky,hooks") != std::string::npos);
}

TEST_CASE("P6-08d 3: --until creatures writes no sky row and no sky meta key; --until sky writes everything but hooks") {
    P608D_REQUIRE_INTEGRATED();
    const World a = load_world(p608dapi::generated_until(0, 512, p608dapi::shipped(), "until-creatures", "creatures"));
    CHECK_FALSE(a.ran_sky());
    CHECK(a.days.empty());
    CHECK(a.stars.empty());
    for (const auto& [k, v] : a.meta) CHECK(k.rfind("sky.", 0) != 0);
    CHECK(p608dapi::index_problem(p608dapi::generated_until(0, 512, p608dapi::shipped(), "until-creatures", "creatures")).empty());
    const std::string bp = p608dapi::generated_until(0, 512, p608dapi::shipped(), "until-sky", "sky");
    const World b = load_world(bp);
    CHECK(b.ran_sky());
    CHECK(b.days.size() == 210U);
    CHECK(b.meta.at("stages").find("hooks") == std::string::npos);
    CHECK(table_lines(bp) == table_lines(base_path()));   // shipped and sky-small are the same tuning
}

// --- 13: reader checks on corrupt copies -----------------------------------------------------------------------------------------

TEST_CASE("P6-08d 13, 22.1: SkyIndex::load gives each check's exact first error on the corrupt copies of the golden") {
    P608D_REQUIRE_INTEGRATED();
    REQUIRE(table_lines(base_path()) == case_lines("sky-small-0-512", "table"));   // the rows the golden's SQL was made for
    CHECK(p608dapi::index_problem(base_path()).empty());
    const auto gold = golden_with("reader");
    REQUIRE(gold.size() > 30U);
    REQUIRE(gold[0] == "reader base : ok");
    std::size_t n = 0;
    for (std::size_t i = 1; i + 1 < gold.size(); i += 2) {
        REQUIRE(gold[i].rfind("reader_sql ", 0) == 0);
        const std::string rest = gold[i].substr(11);
        const std::string name = rest.substr(0, rest.find(' ')), sql = rest.substr(rest.find(' ') + 1);
        const std::string& g = gold[i + 1];
        REQUIRE(g.rfind("reader " + name + " : ", 0) == 0);
        const std::string want = g.substr(("reader " + name + " : ").size());
        CAPTURE(name);
        CAPTURE(sql);
        CHECK(p608dapi::index_problem(copy_of(name, sql)) == (want == "ok" ? "" : want));
        ++n;
    }
    CHECK(n >= 20U);   // SK0 to SK10, every check at least once
}

// --- 12: SkyIndex and sky_tide_text ---------------------------------------------------------------------------------------------

TEST_CASE("P6-08d 12: SkyIndex reads the stored rows; day_of_year, the season words and sky_tide_text") {
    P608D_REQUIRE_INTEGRATED();
    const World w = load_world(base_path());
    const p608dapi::Index x = p608dapi::index(base_path());
    REQUIRE(x.error.empty());
    CHECK(x.has_sky);
    CHECK(x.has_tides);
    CHECK(x.latitude == 3640);
    CHECK(x.tilt == 1494);
    CHECK(x.moon_period == 30);
    CHECK(x.moon_new_day == w.meta_int("sky.moon_new_day"));
    CHECK(x.order_level == 1);
    REQUIRE(x.days.size() == 210U);
    for (std::size_t i = 0; i < 210; ++i) CHECK(x.days[i] == w.days[i]);
    for (const auto& r : w.tides) CHECK(x.god_of_tide[static_cast<std::size_t>(r[0])] == r[1]);
    for (const auto& [g, t] : x.tide_of_god) CHECK(x.god_of_tide[static_cast<std::size_t>(t)] == g);
    CHECK(x.names.size() == 15U);
    CHECK(x.stars == static_cast<I64>(w.stars.size()));
    CHECK(x.field_stars == 0);
    for (std::size_t i = 0; i < x.per_god.size(); ++i) {
        const I64 g = x.names[i].first;
        I64 ns = 0, nl = 0;
        for (const Star& s : w.stars) ns += s.god == g ? 1 : 0;
        for (const auto& l : w.lines) nl += l[2] == g ? 1 : 0;
        CHECK(x.per_god[i] == std::make_pair(ns, nl));
    }
    // day_of_year: ((n - 1) mod 210) + 1 for any integer
    CHECK(p608dapi::day_of_year(1) == 1);
    CHECK(p608dapi::day_of_year(210) == 210);
    CHECK(p608dapi::day_of_year(211) == 1);
    CHECK(p608dapi::day_of_year(0) == 210);
    CHECK(p608dapi::day_of_year(-1) == 209);
    CHECK(p608dapi::day_of_year(-210) == 210);
    CHECK(p608dapi::day_of_year(420 * 1000 + 7) == 7);
    CHECK(p608dapi::season_word(1) == "spring");
    CHECK(p608dapi::season_word(2) == "summer");
    CHECK(p608dapi::season_word(3) == "autumn");
    CHECK(p608dapi::season_word(4) == "winter");
    // "tide 8, days 99 to 112: <god name>, under the Sheaf"
    auto opened = worldgen::db::WorldReader::open(base_path());
    REQUIRE(opened.ok());
    std::map<I64, std::string> god_name, con_name;
    for (const Cells& c : table(opened.value(), "god")) god_name[c[0].integer] = c[1].bytes;
    for (const Cells& c : w.constellations) con_name[c[0].integer] = c[3].bytes;
    for (const auto& r : w.tides) {
        const int t = static_cast<int>(r[0]);
        const std::string want = "tide " + d(t) + ", days " + d(14 * (t - 1) + 1) + " to " + d(14 * t) + ": " + god_name.at(r[1]) +
                                 ", under " + con_name.at(r[1]);
        CHECK(p608dapi::tide_text(base_path(), t, god_name.at(r[1])) == want);
    }
    CHECK(con_name.at(x.god_of_tide[8]) == "the Sheaf");   // the harvest god's tide (H1, 9.1)
}

// --- 15, 16: report and drawing ------------------------------------------------------------------------------------------------------

TEST_CASE("P6-08d 15: report v17 heads the report and appends [sky] last; a world without the stage has no [sky]") {
    P608D_REQUIRE_INTEGRATED();
    const std::string rep = p608dapi::world_report(base_path());
    CHECK(rep.rfind(std::string(REPORT_HEADER) + "\n", 0) == 0);
    const auto block = sky_block(rep);
    CHECK(block == case_lines("sky-small-0-512", "report"));
    // [sky] is the last block
    const auto at = rep.find("\n[sky]\n");
    REQUIRE(at != std::string::npos);
    CHECK(rep.find("\n[", at + 1) == std::string::npos);
    const std::string before = p608dapi::world_report(p608dapi::generated_until(0, 512, p608dapi::shipped(), "until-creatures", "creatures"));
    CHECK(before.rfind(std::string(REPORT_HEADER) + "\n", 0) == 0);
    CHECK(sky_block(before).empty());
}

TEST_CASE("P6-08d 16: render_sky gives a 1024 x 1024 RGBA buffer, opaque, black outside the horizon, for every tide") {
    P608D_REQUIRE_INTEGRATED();
    for (int t = 1; t <= 15; ++t) {
        CAPTURE(t);
        const auto px = p608dapi::engine_render_sky(base_path(), t);
        REQUIRE(px.has_value());
        REQUIRE(px->size() == 1024U * 1024U * 4U);
        const auto at = [&](std::size_t x, std::size_t y) { return std::array<std::uint8_t, 4>{(*px)[(y * 1024 + x) * 4], (*px)[(y * 1024 + x) * 4 + 1], (*px)[(y * 1024 + x) * 4 + 2], (*px)[(y * 1024 + x) * 4 + 3]}; };
        CHECK(at(0, 0) == std::array<std::uint8_t, 4>{0, 0, 0, 255});
        CHECK(at(1023, 1023) == std::array<std::uint8_t, 4>{0, 0, 0, 255});
        bool opaque = true;
        for (std::size_t i = 3; i < px->size(); i += 4) opaque = opaque && (*px)[i] == 255;
        CHECK(opaque);
    }
}

}  // TEST_SUITE
