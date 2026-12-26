// P6-04 sites and dungeon records (docs/specs/p6-04-sites-dungeon-records.md r2), 23.1 `worldgen-tests-sites` and 23.2
// items 1, 2, 8, 9 and 10 on worlds: the tuning and `sites_rings` (10), the schema-22 refusal (12.1), layout seeds and
// ids (4, 5.2), the reader checks S1 to E1 on corrupt copies of a sites-small world through SiteIndex::load with the
// exact first error (14), the meta keys (12.4), SiteIndex's merged rows and queries (13), the world report v5's
// [derived_sites] block (15), and draw_site_markers on a world (16).
//
// Every case here needs the 0.46.0 stage; the expected values come from the port (p6_04_checks.hpp), which the golden
// test ties to the reference.

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

#include <doctest/doctest.h>

#include "../db_test_support.hpp"
#include "../p3_01_history_support.hpp"
#include "p6_04_api.hpp"
#include "worldgen/db/testing.hpp"
#include "worldgen/inspect/report.hpp"

namespace {

namespace fs = std::filesystem;
using namespace p604_f;

std::string file_text(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}
fs::path data_root() { return history_test::source_root() / "game" / "data"; }

// A scratch copy of game/data (with the shipped derive/sites.toml at integration).
const fs::path& scratch_root() {
    static dbtest::TempDir dir("p604-data");
    static const fs::path root = [] {
        const fs::path r = dir.path() / "root";
        fs::copy(data_root(), r, fs::copy_options::recursive);
        return r;
    }();
    return root;
}
fs::path sites_file() { return scratch_root() / "derive" / "sites.toml"; }
std::string replace_line(const std::string& text, const std::string& key, const std::string& line) {
    std::istringstream in(text);
    std::string o, l;
    for (; std::getline(in, l);) {
        if (l.rfind(key + " =", 0) == 0) {
            if (!line.empty()) o += line + "\n";
        } else {
            o += l + "\n";
        }
    }
    return o;
}
std::vector<std::string> messages_with(const std::string& text) {
    const std::string saved = file_text(sites_file());
    { std::ofstream(sites_file(), std::ios::binary | std::ios::trunc) << text; }
    const auto ms = p604api::data_messages(scratch_root().string());
    { std::ofstream(sites_file(), std::ios::binary | std::ios::trunc) << saved; }
    return ms;
}
bool any_has(const std::vector<std::string>& ms, const std::string& w) {
    return std::any_of(ms.begin(), ms.end(), [&](const std::string& m) { return m.find(w) != std::string::npos; });
}
std::string all(const std::vector<std::string>& ms) {
    std::string s;
    for (const auto& m : ms) s += "\n  " + m;
    return s;
}

// --- the base world and its corrupt copies -----------------------------------------------------------------------------
const std::string& base_path() {
    static const std::string p = p604api::generated(0, 512, p604api::sites_small(), "small-0");
    return p;
}
const World& base() {
    static const World w = load_world(base_path());
    return w;
}
const Tuning& base_tuning() {
    static const Tuning t = p604api::sites_tuning(p604api::sites_small());
    return t;
}
std::string corrupt_of(const std::string& name, const std::string& sql) {
    static dbtest::TempDir dir("p604-corrupt");
    const std::string path = dir.file(name + ".db");
    dbtest::write_file(path, dbtest::read_file(base_path()));
    REQUIRE_MESSAGE(worldgen::db::testing::execute_on_file(path, sql).ok(), "SQL rejected: " << sql);
    return path;
}
// SiteIndex::load refuses the copy with exactly `want`, and the port's first error on the copy is `want` too.
void refused(const std::string& name, const std::string& sql, const std::string& want) {
    CAPTURE(name);
    CAPTURE(sql);
    const std::string path = corrupt_of(name, sql);
    const World w = load_world(path);
    REQUIRE(w.stored.has_value());
    // At 0.48.0 the stored dungeon rows carry P6-04a's goals and levels and the derived rows may hold dens, which
    // P6-04's port does not know: only the engine's reader is held to `want` (P6-04a's tests check the amended rules).
    if (!p604api::engine_has_prizes()) CHECK(site_tables_problem(w, *w.stored, base_tuning()) == want);
    CHECK(p604api::index_problem(path) == want);
}
const DRow& first_of_kind(I64 kind) {
    for (const DRow& r : base().stored->derived) {
        if (r[1] == kind) return r;
    }
    FAIL("no derived site of kind " << kind << " in the base world");
    throw std::logic_error("unreachable");
}
I64 H() { return base().sites.empty() ? 0 : base().sites.rbegin()->first; }

}  // namespace

TEST_SUITE("derive") {

// --- 10: data ------------------------------------------------------------------------------------------------------------

TEST_CASE("P6-04 10, 23.2 item 1: derive.sites bounds, sites_rings, SitesTuning{} and the id required") {
    P604_REQUIRE_INTEGRATED();
    REQUIRE(fs::exists(sites_file()));
    const std::string base_text = file_text(sites_file());
    CHECK_MESSAGE(p604api::data_messages(scratch_root().string()).empty(), all(p604api::data_messages(scratch_root().string())));
    // the shipped file holds 10's values, and SitesTuning{} equals it
    CHECK(p604api::sites_tuning(p604api::shipped()) == shipped_tuning());
    CHECK(p604api::engine_default_tuning() == shipped_tuning());
    for (const Field& f : fields()) {
        CAPTURE(f.name);
        for (const I64 v : {f.lo - 1, f.hi + 1}) {
            const auto ms = messages_with(replace_line(base_text, f.name, f.name + " = " + d(v)));
            CHECK_MESSAGE(any_has(ms, "derive.sites." + f.name), all(ms));
        }
        for (const I64 v : {f.lo, f.hi}) {
            Tuning t = shipped_tuning();
            t[f.name] = v;
            if (!tuning_messages(t).empty()) continue;   // a bound that breaks sites_rings is the next case's
            const auto ms = messages_with(replace_line(base_text, f.name, f.name + " = " + d(v)));
            CHECK_MESSAGE(ms.empty(), all(ms));
        }
        const auto gone = messages_with(replace_line(base_text, f.name, ""));
        CHECK_MESSAGE(any_has(gone, f.name), all(gone));
    }
    // sites_rings: both messages, each alone and both together
    const std::string field_bad = "field_min_cells 25 is above field_max_cells 24";
    const std::string tomb_bad = "tomb_min_cells 17 is above tomb_max_cells 16";
    {
        const auto ms = messages_with(replace_line(base_text, "field_min_cells", "field_min_cells = 25"));
        CHECK_MESSAGE(any_has(ms, field_bad), all(ms));
        CHECK_FALSE(any_has(ms, tomb_bad));
    }
    {
        const auto ms = messages_with(replace_line(base_text, "tomb_min_cells", "tomb_min_cells = 17"));
        CHECK_MESSAGE(any_has(ms, tomb_bad), all(ms));
        CHECK_FALSE(any_has(ms, field_bad));
    }
    {
        const auto ms =
            messages_with(replace_line(replace_line(base_text, "tomb_min_cells", "tomb_min_cells = 17"), "field_min_cells", "field_min_cells = 25"));
        CHECK_MESSAGE((any_has(ms, field_bad) && any_has(ms, tomb_bad)), all(ms));
    }
    {   // equal ends are allowed
        const auto ms = messages_with(replace_line(base_text, "field_min_cells", "field_min_cells = 24"));
        CHECK_MESSAGE(ms.empty(), all(ms));
    }
    {   // the fixed id `sites` is required
        const std::string saved = file_text(sites_file());
        fs::remove(sites_file());
        const auto ms = p604api::data_messages(scratch_root().string());
        { std::ofstream(sites_file(), std::ios::binary | std::ios::trunc) << saved; }
        CHECK_MESSAGE(any_has(ms, "sites"), all(ms));
    }
    // the fixture's file is 23.4's
    CHECK(read_tuning_file(fixture_tuning_path()) == small_tuning());
}

// --- 12.1, 4, 5.2: schema, layout seeds and ids ---------------------------------------------------------------------------

TEST_CASE("P6-04 12.1: a schema-22 copy is refused") {
    P604_REQUIRE_INTEGRATED();
    const std::string path = corrupt_of("schema22", "UPDATE meta SET value = '22' WHERE key = 'schema_version'");
    auto r = worldgen::db::WorldReader::open(path);
    if (r.ok()) {
        CHECK_FALSE(p604api::index_problem(path).empty());
    } else {
        CHECK_FALSE(r.ok());
    }
}

TEST_CASE("P6-04 4, 5.2, 23.2 item 2: site_layout holds history's ids then the derived ones, with 4's seeds") {
    P604_REQUIRE_INTEGRATED();
    const World& w = base();
    REQUIRE(w.stored.has_value());
    const Stored& s = *w.stored;
    REQUIRE_FALSE(s.derived.empty());
    CHECK(s.derived.front()[0] == H() + 1);
    std::vector<I64> want;
    for (const auto& [id, x] : w.sites) want.push_back(id);
    for (const DRow& r : s.derived) want.push_back(r[0]);
    std::vector<I64> got;
    for (const LRow& r : s.layout) {
        got.push_back(r[0]);
        CHECK(r[1] == layout_seed(w.seed, r[0]));
        CHECK(p604api::engine_layout_seed(w.seed, r[0]) == r[1]);
    }
    CHECK(got == want);
    // the int64 conversion (12.1: two's complement of the u64 draw)
    CHECK(as_i64((std::uint64_t{1} << 63) - 1) == INT64_MAX);
    CHECK(as_i64(std::uint64_t{1} << 63) == INT64_MIN);
}

TEST_CASE("P6-04 5.2, 23.2 item 2: on a world with `site` empty the first derived id is 1") {
    P604_REQUIRE_INTEGRATED();
    // A hand-made world: the port's grid `levels` has no history site; the library's computation starts at 1.
    const auto grids = parse_grids();
    for (const Grid& g : grids) {
        if (!g.w.sites.empty()) continue;
        const Derived dd = p604api::engine_derive(g.w, g.t);
        if (!dd.fatal.empty() || dd.rows.empty()) continue;
        CAPTURE(g.name);
        CHECK(dd.rows.front()[0] == 1);
        return;
    }
    FAIL("no grid without history sites and with a derived row");
}

TEST_CASE("P6-04 3, 23.2 item 2: an --until routes world has the four tables empty and `site` as the full run's") {
    P604_REQUIRE_INTEGRATED();
    const std::string r = p604api::generated_until(0, 512, p604api::sites_small(), "small-0-routes", "routes");
    const World a = load_world(r);
    CHECK_FALSE(a.has_stage("sites"));
    REQUIRE(a.stored.has_value());
    CHECK(a.stored->derived.empty());
    CHECK(a.stored->layout.empty());
    CHECK(a.stored->dungeon.empty());
    CHECK(a.stored->links.empty());
    CHECK(a.meta.count(META_BARROW) == 0U);
    CHECK(a.meta.count(META_FALLBACKS) == 0U);
    const World& b = base();
    CHECK(b.has_stage("sites"));
    CHECK(b.stages.back() == "matter");   // P6-08a 3 [r2]: hooks runs last;   // P6-07: hooks last; P6-06: spellbooks last; P6-05: the stage marks follows sites
    REQUIRE(a.sites.size() == b.sites.size());
    for (const auto& [id, s] : a.sites) {
        const Site& t = b.sites.at(id);
        CHECK(std::tie(s.kind, s.region, s.x, s.y, s.settlement, s.civ, s.monster, s.origin_year, s.origin_event) ==
              std::tie(t.kind, t.region, t.x, t.y, t.settlement, t.civ, t.monster, t.origin_year, t.origin_event));
    }
    // a SiteIndex of the routes world: no layouts, every seed 0, only history's rows
    CHECK(p604api::index_problem(r).empty());
    CHECK_FALSE(p604api::index_has_layouts(r));
    const auto rows = p604api::index_rows(r);
    CHECK(rows.size() == a.sites.size());
    for (const auto& x : rows) CHECK(x.layout_seed == 0);
}

// --- 12.4: meta keys -------------------------------------------------------------------------------------------------------

TEST_CASE("P6-04 12.4: the meta keys hold the run's barrow_min_dead and the fallbacks; bad values are refused") {
    P604_REQUIRE_INTEGRATED();
    const World& w = base();
    const Derived dd = derive(w, base_tuning());
    REQUIRE(dd.fatal.empty());
    CHECK(w.meta.at(META_BARROW) == "50");
    CHECK(w.meta.at(META_FALLBACKS) == d(dd.fallbacks));
    for (const char* key : {META_BARROW, META_FALLBACKS}) {
        CAPTURE(key);
        const std::string gone = corrupt_of(std::string("meta-gone-") + key, std::string("DELETE FROM meta WHERE key = '") + key + "'");
        CHECK_FALSE(p604api::index_problem(gone).empty());
        const std::string bad = corrupt_of(std::string("meta-bad-") + key, std::string("UPDATE meta SET value = '050' WHERE key = '") + key + "'");
        CHECK_FALSE(p604api::index_problem(bad).empty());
    }
}

// --- 14: reader checks -----------------------------------------------------------------------------------------------------

TEST_CASE("P6-04 14, 23.2 item 8: the base world loads and its tables are the port's") {
    P604_REQUIRE_INTEGRATED();
    const World& w = base();
    REQUIRE(w.stored.has_value());
    CHECK(p604api::index_problem(base_path()).empty());
    const Derived dd = derive(w, base_tuning());
    REQUIRE(dd.fatal.empty());
    if (p604api::engine_has_prizes()) {   // P6-04a integration (L-P6): the rows of invariant 2
        Stored s = p604_rows(*w.stored);
        s.dungeon = dd.dungeons;
        CHECK(site_tables_problem(w, s, base_tuning()).empty());
        CHECK(s.derived == dd.rows);
        CHECK(s.layout == dd.layout);
        CHECK(s.links == dd.links);
        return;
    }
    CHECK(site_tables_problem(w, *w.stored, base_tuning()).empty());
    CHECK(w.stored->derived == dd.rows);
    CHECK(w.stored->layout == dd.layout);
    CHECK(w.stored->dungeon == dd.dungeons);
    CHECK(w.stored->links == dd.links);
}

TEST_CASE("P6-04 14, 23.2 item 8: S1 to S7 on corrupt copies, each with its exact first error") {
    P604_REQUIRE_INTEGRATED();
    const World& w = base();
    REQUIRE(w.stored->derived.size() >= 2U);
    const I64 first = w.stored->derived.front()[0];
    const I64 last = w.stored->derived.back()[0];
    // S1: a gap, a bad kind, an id equal to a history site's
    refused("S1-gap", "UPDATE derived_site SET id = id + 1 WHERE id = " + d(last), "derived_site: s" + d(last + 1) + " is out of place");
    // At 0.48.0 kind 16 is a den: the first row out of place is the kind 11 to 15 row after it (P6-04a 14, amended S1).
    refused("S1-kind", "UPDATE derived_site SET kind = 16 WHERE id = " + d(first),
            "derived_site: s" + d(p604api::engine_has_prizes() ? first + 1 : first) + " is out of place");
    if (H() > 0) {
        refused("S1-shared",
                "UPDATE derived_site SET id = " + d(H()) + " WHERE id = " + d(first),
                "derived_site: s" + d(H()) + " is out of place");
        // S2: a site_layout row missing for a history id
        const I64 hid = w.sites.begin()->first;
        refused("S2-history", "DELETE FROM site_layout WHERE site = " + d(hid), "site_layout: rows disagree at s" + d(hid));
    }
    refused("S2-extra", "INSERT INTO site_layout VALUES (1000000, 0)", "site_layout: rows disagree at s1000000");
    refused("S3", "UPDATE site_layout SET layout_seed = layout_seed + 1 WHERE site = " + d(first), "site_layout: s" + d(first) + " has a bad layout seed");
    {
        const DRow& r = first_of_kind(SITE_BATTLEFIELD);
        refused("S4-region", "UPDATE derived_site SET region = region + 1 WHERE id = " + d(r[0]), "derived_site: s" + d(r[0]) + " has a bad place");
        refused("S4-off-map", "UPDATE derived_site SET x = " + d(w.N) + " WHERE id = " + d(r[0]), "derived_site: s" + d(r[0]) + " has a bad place");
        // a water cell of the same region, if one exists
        for (I64 c = 0; c < w.N * w.N; ++c) {
            if (w.region[sz(c)] == r[2] && w.water[sz(c)] != 0) {
                refused("S4-water", "UPDATE derived_site SET x = " + d(c % w.N) + ", y = " + d(c / w.N) + " WHERE id = " + d(r[0]),
                        "derived_site: s" + d(r[0]) + " has a bad place");
                break;
            }
        }
        refused("S5-year", "UPDATE derived_site SET origin_year = origin_year + 1 WHERE id = " + d(r[0]),
                "derived_site: s" + d(r[0]) + " does not fit e" + d(r[8]));
        refused("S5-civ", "UPDATE derived_site SET founder_civ = founder_civ + 1 WHERE id = " + d(r[0]),
                "derived_site: s" + d(r[0]) + " does not fit e" + d(r[8]));
    }
    {
        const DRow& r = first_of_kind(SITE_RUIN);
        refused("S4-ruin", "UPDATE derived_site SET x = x + 1 WHERE id = " + d(r[0]), "derived_site: s" + d(r[0]) + " has a bad place");
    }
    {   // S6: the last row dropped with its layout row (R-10: the coverage loop's order names the first subject without its site)
        Stored s = *w.stored;
        s.derived.pop_back();
        std::erase_if(s.layout, [last](const LRow& x) { return x[0] == last; });
        const std::string want = site_tables_problem(w, s, base_tuning());
        CHECK(want.rfind("derived_site: ", 0) == 0);
        CHECK(want.find(" sites of kind ") != std::string::npos);
        refused("S6", "DELETE FROM derived_site WHERE id = " + d(last) + "; DELETE FROM site_layout WHERE site = " + d(last) + ";"
                      "DELETE FROM dungeon WHERE site = " + d(last) + "; DELETE FROM event_site WHERE site = " + d(last),
                want);
    }
    {   // S7: two rows' contents swapped, ids kept
        const DRow& a = w.stored->derived[0];
        const DRow& b = w.stored->derived[1];
        const auto set = [](const DRow& from, I64 id) {
            return "UPDATE derived_site SET kind = " + d(from[1]) + ", region = " + d(from[2]) + ", x = " + d(from[3]) + ", y = " + d(from[4]) +
                   ", settlement = " + d(from[5]) + ", founder_civ = " + d(from[6]) + ", origin_year = " + d(from[7]) +
                   ", origin_event = " + d(from[8]) + " WHERE id = " + d(id) + ";";
        };
        Stored s = *w.stored;
        std::swap(s.derived[0], s.derived[1]);
        std::swap(s.derived[0][0], s.derived[1][0]);
        const std::string want = site_tables_problem(w, s, base_tuning());
        CHECK_FALSE(want.empty());
        refused("S7", set(b, a[0]) + set(a, b[0]), want);
    }
}

TEST_CASE("P6-04 14, 23.2 item 8: D1 to D4 and E1 on corrupt copies; the four tables in a world without sites") {
    P604_REQUIRE_INTEGRATED();
    const World& w = base();
    REQUIRE_FALSE(w.stored->dungeon.empty());
    REQUIRE_FALSE(w.stored->links.empty());
    const GRow g = w.stored->dungeon.front();
    refused("D1-gone", "DELETE FROM dungeon WHERE site = " + d(g[0]), "dungeon: s" + d(g[0]) + " does not fit its site");
    refused("D1-neither", "INSERT INTO dungeon VALUES (1000000, 1, 0, 0, 0, 0, 1)", "dungeon: s1000000 does not fit its site");
    refused("D1-origin", "UPDATE dungeon SET origin = " + d(g[1] % 5 + 1) + " WHERE site = " + d(g[0]), "dungeon: s" + d(g[0]) + " does not fit its site");
    {   // D2 and D3 (r3): a row whose new type is not one D1a or D1b looks at (inhabitant 0 to 3 + 1; goal 0 to 1)
        const auto it = std::find_if(w.stored->dungeon.begin(), w.stored->dungeon.end(), [](const GRow& r) { return r[2] <= 3; });
        REQUIRE(it != w.stored->dungeon.end());
        refused("D2", "UPDATE dungeon SET inhabitant_type = inhabitant_type + 1 WHERE site = " + d((*it)[0]), "dungeon: s" + d((*it)[0]) + " has a bad inhabitant");
        const auto jt = std::find_if(w.stored->dungeon.begin(), w.stored->dungeon.end(), [](const GRow& r) { return r[4] == 0; });
        REQUIRE(jt != w.stored->dungeon.end());
        refused("D3", "UPDATE dungeon SET goal_type = 1 WHERE site = " + d((*jt)[0]), "dungeon: s" + d((*jt)[0]) + " has a bad goal");
    }
    refused("D4", "UPDATE dungeon SET levels = levels + 1 WHERE site = " + d(g[0]), "dungeon: s" + d(g[0]) + " has bad levels");
    const ERow e = w.stored->links.front();
    refused("E1-gone", "DELETE FROM event_site WHERE event = " + d(e[0]) + " AND site = " + d(e[1]),
            "event_site: rows disagree at e" + d(e[0]) + " s" + d(e[1]));
    refused("E1-link", "UPDATE event_site SET link = " + d(e[2] % 3 + 1) + " WHERE event = " + d(e[0]) + " AND site = " + d(e[1]),
            "event_site: rows disagree at e" + d(e[0]) + " s" + d(e[1]));
    const ERow l = w.stored->links.back();
    refused("E1-neither", "INSERT INTO event_site VALUES (" + d(l[0]) + ", 1000000, 1)", "event_site: rows disagree at e" + d(l[0]) + " s1000000");
    // `sites` missing from meta.stages, rows in each of the four tables (in that order of testing)
    const std::string stages = [&] {
        std::string s;
        for (const auto& x : w.stages) {
            if (x != "sites") s += (s.empty() ? "" : ",") + x;
        }
        return s;
    }();
    const std::string drop = "UPDATE meta SET value = '" + stages + "' WHERE key = 'stages';";
    CHECK(p604api::index_problem(corrupt_of("no-sites-all", drop)) == "derived_site: rows in a world without sites");
    CHECK(p604api::index_problem(corrupt_of("no-sites-layout", drop + "DELETE FROM derived_site;")) == "site_layout: rows in a world without sites");
    CHECK(p604api::index_problem(corrupt_of("no-sites-dungeon", drop + "DELETE FROM derived_site; DELETE FROM site_layout;")) ==
          "dungeon: rows in a world without sites");
    CHECK(p604api::index_problem(corrupt_of("no-sites-links", drop + "DELETE FROM derived_site; DELETE FROM site_layout; DELETE FROM dungeon;")) ==
          "event_site: rows in a world without sites");
}

TEST_CASE("P6-04 r3 14: S8, D1 (L-S7), D1a and D1b on corrupt copies, each with its exact first error") {
    P604_REQUIRE_INTEGRATED();
    const World& w = base();
    const Stored& st = *w.stored;
    std::map<I64, I64> kind_of;
    for (const auto& [id, x] : w.sites) kind_of[id] = x.kind;
    for (const DRow& r : st.derived) kind_of[r[0]] = r[1];
    std::set<I64> rows;
    for (const GRow& r : st.dungeon) rows.insert(r[0]);
    {   // S8: a later tomb of a burial ground moved to a free dry cell of its region
        std::set<I64> firsts;
        bool done = false;
        for (const DRow& r : st.derived) {
            if (done || r[1] != SITE_TOMB) continue;
            const Derived dd = derive(w, base_tuning());
            if (w.figures.at(dd.keys.at(r[0]).second).role != 1) continue;
            if (firsts.insert(r[5]).second) continue;
            std::set<std::pair<I64, I64>> busy;
            for (const DRow& x : st.derived) busy.insert({x[3], x[4]});
            for (const auto& [id, x] : w.sites) busy.insert({x.x, x.y});
            for (const auto& [id, x] : w.settlements) busy.insert({x.x, x.y});
            for (I64 c = 0; c < w.N * w.N && !done; ++c) {
                if (w.region[sz(c)] != r[2] || w.water[sz(c)] != 0 || busy.count({c % w.N, c / w.N}) != 0U) continue;
                refused("S8", "UPDATE derived_site SET x = " + d(c % w.N) + ", y = " + d(c / w.N) + " WHERE id = " + d(r[0]),
                        "derived_site: s" + d(r[0]) + " is off its burial ground");
                done = true;
            }
        }
        if (!done) MESSAGE("the base world has no burial ground of two tombs: S8 not run on a world file");
    }
    {   // D1 (L-S7): a row for a tomb or barrow with nothing inside
        const auto it = std::find_if(st.derived.begin(), st.derived.end(),
                                     [&](const DRow& r) { return (r[1] == SITE_TOMB || r[1] == SITE_BARROW) && rows.count(r[0]) == 0U; });
        CHECK_MESSAGE(it != st.derived.end(), "no tomb or barrow without a dungeon row (r2 rows?)");
        if (it != st.derived.end()) {
            refused("D1-empty", "INSERT INTO dungeon VALUES (" + d((*it)[0]) + ", 1, 0, 0, 0, 0, 1)", "dungeon: s" + d((*it)[0]) + " does not fit its site");
        }
    }
    {   // D1a: the restless dead on a lair; inhabitant 0 on a tomb; a figure that does not exist
        const auto lair = std::find_if(st.dungeon.begin(), st.dungeon.end(), [&](const GRow& r) { return kind_of.at(r[0]) == 1; });
        if (lair != st.dungeon.end()) {
            refused("D1a-lair", "UPDATE dungeon SET inhabitant_type = 5, inhabitant = 0 WHERE site = " + d((*lair)[0]),
                    "dungeon: s" + d((*lair)[0]) + " has a bad restless dead");
        }
        const auto tomb = std::find_if(st.dungeon.begin(), st.dungeon.end(), [&](const GRow& r) { return kind_of.at(r[0]) == SITE_TOMB; });
        if (tomb != st.dungeon.end()) {
            refused("D1a-tomb-zero", "UPDATE dungeon SET inhabitant_type = 5, inhabitant = 0 WHERE site = " + d((*tomb)[0]),
                    "dungeon: s" + d((*tomb)[0]) + " has a bad restless dead");
            refused("D1a-unknown", "UPDATE dungeon SET inhabitant_type = 5, inhabitant = 1000000 WHERE site = " + d((*tomb)[0]),
                    "dungeon: s" + d((*tomb)[0]) + " has a bad restless dead");
        }
        CHECK((lair != st.dungeon.end() || tomb != st.dungeon.end()));
    }
    {   // D1b: a hoard given to a row that is not its monster's lair_site
        const auto hoard = std::find_if(st.dungeon.begin(), st.dungeon.end(), [](const GRow& r) { return r[4] == 2; });
        const auto other = std::find_if(st.dungeon.begin(), st.dungeon.end(), [&](const GRow& r) { return hoard != st.dungeon.end() && r[0] != (*hoard)[0]; });
        if (hoard != st.dungeon.end() && other != st.dungeon.end()) {
            refused("D1b", "UPDATE dungeon SET goal_type = 2, goal = " + d((*hoard)[5]) + " WHERE site = " + d((*other)[0]),
                    "dungeon: s" + d((*other)[0]) + " holds the hoard of m" + d((*hoard)[5]) + " away from its lair");
        } else {
            MESSAGE("the base world holds no hoard: D1b not run on a world file (the grids cover it)");
        }
    }
}

TEST_CASE("P6-04 r3 13: SiteIndex::tombs_at and burial_settlement equal the port's") {
    P604_REQUIRE_INTEGRATED();
    P604_REQUIRE_R3();
    const World& w = base();
    const Derived dd = derive(w, base_tuning());
    std::map<I64, std::vector<const DRow*>> tombs;
    for (const DRow& r : dd.rows) {
        if (r[1] == SITE_TOMB) tombs[w.cell(r[3], r[4])].push_back(&r);
        const bool ruler = r[1] == SITE_TOMB && w.figures.at(dd.keys.at(r[0]).second).role == 1;
        CHECK(p604api::index_burial_settlement(base_path(), r[0]) == (ruler ? r[5] : 0));
    }
    for (const auto& [id, x] : w.sites) CHECK(p604api::index_burial_settlement(base_path(), id) == 0);
    for (const auto& [c, rs] : tombs) {
        for (const I64 year : {I64{0}, w.E / 2, w.E}) {
            std::vector<I64> want;
            for (const DRow* r : rs) {
                if ((*r)[7] <= year) want.push_back((*r)[0]);
            }
            CHECK(p604api::index_tombs_at(base_path(), static_cast<std::int32_t>(c), year) == want);
        }
    }
}

// --- 13: SiteIndex -----------------------------------------------------------------------------------------------------------

TEST_CASE("P6-04 13, 23.2 item 8: SiteIndex::rows() merges both tables in id order with 13's presented values") {
    P604_REQUIRE_INTEGRATED();
    const World& w = base();
    const auto rows = p604api::index_rows(base_path());
    REQUIRE(rows.size() == w.sites.size() + w.stored->derived.size());
    CHECK(p604api::index_has_layouts(base_path()));
    std::map<I64, I64> seeds;
    for (const LRow& r : w.stored->layout) seeds[r[0]] = r[1];
    std::map<I64, const DRow*> der;
    for (const DRow& r : w.stored->derived) der[r[0]] = &r;
    I64 prev = 0;
    for (const auto& r : rows) {
        CHECK(r.id > prev);
        prev = r.id;
        CHECK(r.layout_seed == seeds.at(r.id));
        if (const auto it = w.sites.find(r.id); it != w.sites.end()) {
            const Site& s = it->second;
            CHECK(std::tie(r.kind, r.region, r.x, r.y, r.settlement, r.founder_civ, r.monster, r.origin_year, r.origin_event) ==
                  std::tie(s.kind, s.region, s.x, s.y, s.settlement, s.civ, s.monster, s.origin_year, s.origin_event));
        } else {
            const DRow& x = *der.at(r.id);
            CHECK(r.name.empty());
            CHECK(r.monster == 0);
            CHECK_FALSE(r.ended_year.has_value());
            CHECK(r.ending_event == 0);
            CHECK(r.ending == 0);
            CHECK(std::array<I64, 9>{r.id, r.kind, r.region, r.x, r.y, r.settlement, r.founder_civ, r.origin_year, r.origin_event} == x);
        }
    }
}

TEST_CASE("P6-04 13: SiteIndex's queries equal the port's") {
    P604_REQUIRE_INTEGRATED();
    const World& w = base();
    const Derived dd = derive(w, base_tuning());
    for (const I64 year : {I64{0}, w.E / 2, w.E}) {
        std::vector<I64> want;
        for (const DRow& r : dd.rows) {
            if (r[1] >= 11 && r[1] <= 14 && r[7] <= year) want.push_back(r[0]);
        }
        CHECK(p604api::index_derived(base_path(), year) == want);
    }
    std::map<I64, std::vector<I64>> by_cell;
    for (const auto& [id, s] : w.sites) by_cell[w.cell(s.x, s.y)].push_back(id);
    for (const DRow& r : dd.rows) by_cell[w.cell(r[3], r[4])].push_back(r[0]);
    std::size_t n = 0;
    for (const auto& [c, ids] : by_cell) {
        if (n++ % 7 != 0) continue;
        std::vector<I64> v = ids;
        std::sort(v.begin(), v.end());
        CHECK(p604api::index_at_cell(base_path(), static_cast<std::int32_t>(c)) == v);
    }
    if (!p604api::engine_has_prizes()) {   // at 0.48.0 the dungeon rows are P6-04a's (its tests compare them)
        for (const GRow& g : dd.dungeons) CHECK(p604api::index_dungeon(base_path(), g[0]) == std::optional<GRow>(g));
    }
    CHECK_FALSE(p604api::index_dungeon(base_path(), 1000000).has_value());
    std::map<I64, std::vector<ERow>> by_e, by_s;
    for (const ERow& e : dd.links) {
        by_e[e[0]].push_back(e);
        by_s[e[1]].push_back(e);
    }
    // at 0.48.0 the index also holds the dens' rows and link 4 (P6-04a 4.3): the rows of invariant 2 are compared
    const auto own = [&](const std::vector<ERow>& v) { return p604api::engine_has_prizes() ? p604_links(v, *w.stored) : v; };
    for (const auto& [e, v] : by_e) CHECK(own(p604api::index_of_event(base_path(), e)) == v);
    for (auto& [s, v] : by_s) {
        std::sort(v.begin(), v.end());
        CHECK(own(p604api::index_of_site(base_path(), s)) == v);
    }
    for (const DRow& r : dd.rows) {
        if (r[1] == SITE_BATTLEFIELD) CHECK(p604api::index_battlefield_of(base_path(), r[8]) == r[0]);
    }
    CHECK(p604api::index_battlefield_of(base_path(), 0) == 0);
    for (const auto& [f, s] : dd.rest) CHECK(p604api::index_resting_place(base_path(), f) == s);
}

// --- 15: the world report v5 -------------------------------------------------------------------------------------------------

TEST_CASE("P6-04 15, 23.2 item 9: report v5's [derived_sites] block is the port's, after [routes]; absent under --until routes") {
    P604_REQUIRE_INTEGRATED();
    const auto report_of = [](const std::string& path) {
        auto r = worldgen::db::WorldReader::open(path);
        REQUIRE(r.ok());
        auto t = worldgen::inspect::build_report(r.value());
        REQUIRE(t.ok());
        return t.value();
    };
    const std::string full = report_of(base_path());
    CHECK(full.rfind(std::string(p604api::REPORT_HEADER_NOW) + "\n", 0) == 0);
    const std::size_t routes = full.find("\n[routes]\n");
    const std::size_t at = full.find("\n[derived_sites]\n");
    REQUIRE(routes != std::string::npos);
    REQUIRE(at != std::string::npos);
    CHECK(routes < at);
    const World& w = base();
    const Derived dd = derive(w, base_tuning());
    std::string want;
    for (const std::string& l : derived_lines(w, dd, std::stoll(w.meta.at(META_FALLBACKS)))) {
        // at 0.48.0 the dungeon lines carry P6-04a's rows and new lines follow them (P6-04a 15): P6-04's lines up to
        // `resting_artifacts` are compared
        if (p604api::engine_has_prizes() && l.rfind("dungeons = ", 0) == 0) break;
        want += l + "\n";
    }
    CHECK(full.substr(at + 1, want.size()) == want);
    const std::string r = report_of(p604api::generated_until(0, 512, p604api::sites_small(), "small-0-routes", "routes"));
    CHECK(r.rfind(std::string(p604api::REPORT_HEADER_NOW) + "\n", 0) == 0);
    CHECK(r.find("[derived_sites]") == std::string::npos);
    CHECK(r.find("\n[routes]\n") != std::string::npos);
}

// --- 16: drawing -------------------------------------------------------------------------------------------------------------

TEST_CASE("P6-04 16, 23.2 item 10: draw_site_markers on a world equals the port's drawing; boxes off; scale 3") {
    P604_REQUIRE_INTEGRATED();
    const World& w = base();
    const Derived dd = derive(w, base_tuning());
    std::vector<CanvasRow> rows;
    // P6-05 15.2 (integration): a burial ground's tomb (a ruler's tomb, burial_settlement = its settlement) is drawn at
    // the headstone offset, the same in both forms: C = BURIAL_CLEAR = 10 (P6-05 reading R-18), d = max(|dx|, |dy|);
    // d >= C: the tomb cell; 0 < d < C: settlement + (q(dx), q(dy)), q(v) = sign(v) ((|v| C + d div 2) div d);
    // d = 0: settlement + (-C, +C). The row's cell is unchanged.
    const auto headstone = [](I64 tx, I64 ty, I64 sx, I64 sy) {
        const I64 C = 10, dx = tx - sx, dy = ty - sy, dd_ = std::max(dx < 0 ? -dx : dx, dy < 0 ? -dy : dy);
        if (dd_ >= C) return std::pair<I64, I64>{tx, ty};
        if (dd_ == 0) return std::pair<I64, I64>{sx - C, sy + C};
        const auto q = [&](I64 v) { const I64 a = v < 0 ? -v : v; const I64 m = (a * C + dd_ / 2) / dd_; return v < 0 ? -m : v > 0 ? m : I64{0}; };
        return std::pair<I64, I64>{sx + q(dx), sy + q(dy)};
    };
    for (const DRow& r : dd.rows) {
        I64 x = r[3], y = r[4];
        if (r[1] == 13 && r[5] != 0 && w.figures.at(dd.keys.at(r[0]).second).role == 1) {
            const auto& s = w.settlements.at(r[5]);
            std::tie(x, y) = headstone(x, y, s.x, s.y);
        }
        rows.push_back({r[0], r[1], x, y, r[7]});
    }
    const auto N = static_cast<std::uint32_t>(w.N);
    for (const auto& [b, t] : std::vector<std::pair<bool, bool>>{{true, true}, {false, true}, {true, false}, {false, false}}) {
        CAPTURE(b);
        CAPTURE(t);
        std::vector<U8> mine(std::size_t{3} * N * N, 0), eng(mine.size(), 0);
        draw_site_markers(mine, N, N, 1, rows, w.E, b, t);
        REQUIRE(p604api::engine_draw(eng, base_path(), 1, w.E, b, t));
        CHECK(eng == mine);
    }
    {   // an earlier year draws fewer sites
        std::vector<U8> mine(std::size_t{3} * N * N, 0), eng(mine.size(), 0);
        draw_site_markers(mine, N, N, 1, rows, w.E / 2, true, true);
        REQUIRE(p604api::engine_draw(eng, base_path(), 1, w.E / 2, true, true));
        CHECK(eng == mine);
    }
    {   // scale 3 is scale 1 scaled (nearest)
        std::vector<U8> one(std::size_t{3} * CANVAS_W * CANVAS_H, 0), three(std::size_t{3} * 9 * CANVAS_W * CANVAS_H, 0);
        REQUIRE(p604api::engine_draw_rows(one, CANVAS_W, CANVAS_H, 1, canvas_rows(), 1000, true, true));
        REQUIRE(p604api::engine_draw_rows(three, CANVAS_W, CANVAS_H, 3, canvas_rows(), 1000, true, true));
        for (std::size_t y = 0; y < 3 * CANVAS_H; ++y) {
            for (std::size_t x = 0; x < 3 * CANVAS_W; ++x) {
                for (std::size_t q = 0; q < 3; ++q) CHECK(three[(y * 3 * CANVAS_W + x) * 3 + q] == one[((y / 3) * CANVAS_W + x / 3) * 3 + q]);
            }
        }
    }
    {   // a buffer of the wrong size is a FatalError (as draw_routes)
        std::vector<U8> bad(10, 0);
        CHECK_FALSE(p604api::engine_draw_rows(bad, CANVAS_W, CANVAS_H, 1, canvas_rows(), 1000, true, true));
    }
}

}  // TEST_SUITE
