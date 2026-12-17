// P6-03 road network (docs/specs/p6-03-road-network.md r1), 24.2 items 1, 9, 10 and 11 on worlds: the tuning and its
// data check (11), the points codec's refusals (13.2), the reader checks W1 to W8 on corrupt copies of a roads-small
// world through RoadIndex::load with the exact first error (15), RoadIndex's queries at the rows' edges (14), the world
// report v4's [routes] block and its absence under --until history (16), and draw_routes on a world (17).
//
// Every case here needs the 0.45.0 stage but the codec's; the expected values come from the port (p6_03_checks.hpp),
// which the golden test ties to the reference.

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "../db_test_support.hpp"
#include "../p3_01_history_support.hpp"
#include "p6_03_api.hpp"
#include "worldgen/db/testing.hpp"
#include "worldgen/inspect/report.hpp"

namespace {

namespace fs = std::filesystem;
using namespace p603_f;

std::string file_text(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}
fs::path data_root() { return history_test::source_root() / "game" / "data"; }
fs::path fixture_tuning() { return history_test::source_root() / "worldgen" / "tests" / "data" / "routes" / "derive" / "routes.toml"; }

// A scratch copy of game/data with derive/routes.toml (the shipped one when it exists, else the spec's interim file).
const fs::path& scratch_root() {
    static dbtest::TempDir dir("p603-data");
    static const fs::path root = [] {
        const fs::path r = dir.path() / "root";
        fs::copy(data_root(), r, fs::copy_options::recursive);
        fs::create_directories(r / "derive");
        if (!fs::exists(r / "derive" / "routes.toml")) fs::copy_file(fixture_tuning(), r / "derive" / "routes.toml");
        return r;
    }();
    return root;
}
std::string base_tuning() { return file_text(scratch_root() / "derive" / "routes.toml"); }
std::string with_line(const std::string& key, const std::string& line) {
    std::istringstream in(base_tuning());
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
std::string replace_line(const std::string& text, const std::string& key, const std::string& line) {
    std::istringstream in(text);
    std::string o, l;
    while (std::getline(in, l)) o += (l.rfind(key + " =", 0) == 0 ? line : l) + "\n";
    return o;
}
std::vector<std::string> messages_with(const std::string& text) {
    const fs::path f = scratch_root() / "derive" / "routes.toml";
    const std::string saved = file_text(f);
    { std::ofstream(f, std::ios::binary | std::ios::trunc) << text; }
    const auto ms = p603api::data_messages(scratch_root().string());
    { std::ofstream(f, std::ios::binary | std::ios::trunc) << saved; }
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
    static const std::string p = p603api::generated(0, 512, p603api::small_content(), "small-0");
    return p;
}
const Inputs& base() {
    static const Inputs w = load_world(base_path(), p603api::routes_tuning(p603api::small_content()));
    return w;
}
std::string corrupt_of(const std::string& name, const std::string& sql) {
    static dbtest::TempDir dir("p603-corrupt");
    const std::string path = dir.file(name + ".db");
    dbtest::write_file(path, dbtest::read_file(base_path()));
    REQUIRE_MESSAGE(worldgen::db::testing::execute_on_file(path, sql).ok(), "SQL rejected: " << sql);
    return path;
}
// RoadIndex::load refuses the copy with exactly `want`, and the port's first error is `want` too.
void refused(const std::string& name, const std::string& sql, const std::string& want) {
    CAPTURE(name);
    CAPTURE(sql);
    const std::string path = corrupt_of(name, sql);
    const Inputs w = load_world(path, base().grid.t);
    REQUIRE(w.stored.has_value());
    CHECK(road_table_problem(w, *w.stored) == want);
    CHECK(p603api::index_problem(path) == want);
}
std::size_t first_road(const std::vector<Row>& rows) {
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if ((rows[i].kind == 1 || rows[i].kind == 2) && (rows[i].trace == 1 || rows[i].trace == 2) && rows[i].cells >= 3) return i;
    }
    FAIL("no traced road in the base world");
    return 0;
}

}  // namespace

TEST_SUITE("derive") {

// --- 11: data ------------------------------------------------------------------------------------------------------

TEST_CASE("P6-03 11: the fixture tuning file holds the spec's interim values in its order") {
    const std::string text = file_text(fixture_tuning());
    std::size_t at = 0;
    for (const Field& f : fields()) {
        const std::string line = f.name + " = " + std::to_string(f.value) + "\n";
        const std::size_t p = text.find(line, at);
        CHECK_MESSAGE(p != std::string::npos, f.name);
        if (p != std::string::npos) at = p;
    }
    // look rounds three and four: the optional switches are absent from the fixture roots (the earlier rule)
    for (const Field& f : optional_fields()) CHECK_MESSAGE(text.find(f.name + " =") == std::string::npos, f.name);
}

TEST_CASE("P6-03 11, 24.2 item 1: every field's bounds and absence, routes_costs, the kind `derive` required") {
    P603_REQUIRE_INTEGRATED();
    CHECK_MESSAGE(messages_with(base_tuning()).empty(), all(messages_with(base_tuning())));
    for (const Field& f : fields()) {
        CAPTURE(f.name);
        for (const I64 v : {f.lo - 1, f.hi + 1}) {
            const auto ms = messages_with(with_line(f.name, f.name + " = " + std::to_string(v)));
            const std::string want = "'derive.routes." + f.name + "' is " + std::to_string(v) + "; expected an integer from " +
                                     std::to_string(f.lo) + " to " + std::to_string(f.hi);
            CHECK_MESSAGE(any_has(ms, want), all(ms));
        }
        for (const I64 v : {f.lo, f.hi}) {
            // keep ford_cost <= bridge_cost (routes_costs) and smooth_pull_cells <= 16 smooth_cells (routes_smoothing)
            // while one of them is at a bound
            std::string text = with_line(f.name, f.name + " = " + std::to_string(v));
            if (f.name == "ford_cost") text = replace_line(text, "bridge_cost", "bridge_cost = 1000000");
            if (f.name == "bridge_cost") text = replace_line(text, "ford_cost", "ford_cost = 0");
            if (f.name == "smooth_pull_cells") text = replace_line(text, "smooth_cells", "smooth_cells = 64");
            if (f.name == "smooth_cells" && v > 0) text = replace_line(text, "smooth_pull_cells", "smooth_pull_cells = " + std::to_string(16 * v));
            const auto ms = messages_with(text);
            CHECK_MESSAGE(ms.empty(), v << ":" << all(ms));
        }
        const auto ms = messages_with(with_line(f.name, ""));
        CHECK_MESSAGE(any_has(ms, f.name), all(ms));
    }
    // look rounds three and four: the optional fields' ranges, and absence accepted
    for (const Field& f : optional_fields()) {
        CAPTURE(f.name);
        for (const I64 v : {f.lo - 1, f.hi + 1}) {
            const auto ms = messages_with(with_line(f.name, f.name + " = " + std::to_string(v)));
            const std::string want = "'derive.routes." + f.name + "' is " + std::to_string(v) + "; expected an integer from " +
                                     std::to_string(f.lo) + " to " + std::to_string(f.hi);
            CHECK_MESSAGE(any_has(ms, want), all(ms));
        }
        for (const I64 v : {f.lo, f.hi}) CHECK(messages_with(with_line(f.name, f.name + " = " + std::to_string(v))).empty());
        CHECK(messages_with(with_line(f.name, "")).empty());
    }
    // audit A3: routes_smoothing, smooth_pull_cells at most 16 times smooth_cells unless smoothing is off
    {
        const std::string t1 = replace_line(replace_line(base_tuning(), "smooth_cells", "smooth_cells = 10"), "smooth_pull_cells",
                                            "smooth_pull_cells = 161");
        const auto ms = messages_with(t1);
        CHECK_MESSAGE(any_has(ms, "smooth_pull_cells 161 is above 16 times smooth_cells 10"), all(ms));
        CHECK(messages_with(replace_line(t1, "smooth_pull_cells", "smooth_pull_cells = 160")).empty());
        CHECK(messages_with(replace_line(replace_line(base_tuning(), "smooth_cells", "smooth_cells = 0"), "smooth_pull_cells",
                                         "smooth_pull_cells = 1024"))
                  .empty());
    }
    // L-N8: the old name is gone
    CHECK_FALSE(messages_with(with_line("bridge_cells", "lake_bridge_cells = 8")).empty());
    const auto costs = messages_with(with_line("ford_cost", "ford_cost = 12001"));
    CHECK_MESSAGE(any_has(costs, "ford_cost 12001 is above bridge_cost 12000"), all(costs));
    // equal is allowed
    CHECK(messages_with(with_line("ford_cost", "ford_cost = 12000")).empty());
    // the kind is required: a root without derive/ is refused
    const fs::path f = scratch_root() / "derive" / "routes.toml";
    const std::string saved = file_text(f);
    fs::remove(f);
    const auto gone = p603api::data_messages(scratch_root().string());
    { std::ofstream(f, std::ios::binary | std::ios::trunc) << saved; }
    CHECK_MESSAGE(any_has(gone, "derive"), all(gone));
}

TEST_CASE("P6-03 11: the shipped and fixture roots carry derive/routes.toml (the engineer's files)") {
    P603_REQUIRE_INTEGRATED();
    for (const char* rel : {"game/data", "worldgen/tests/data/geo", "worldgen/tests/data/geo-small"}) {
        CAPTURE(rel);
        CHECK(fs::exists(history_test::source_root() / rel / "derive" / "routes.toml"));
    }
    const Tuning t = p603api::routes_tuning(p603api::shipped());
    for (const Field& f : fields()) {
        CHECK(t.at(f.name) >= f.lo);
        CHECK(t.at(f.name) <= f.hi);
    }
    // the shipped file switches the look-round rules on; L-N8's long bridges reach 2.5 km
    CHECK(t.at("shared_wander_permille") == 0);
    CHECK(t.at("shared_walk") == 1);
    CHECK(t.at("shared_ground") == 1);
    CHECK(t.at("bridge_cells") == 156);
    CHECK(t.at("near_cells") > 0);
}

TEST_CASE("P6-03 11 (impl notes L-N5, L-N6): RoutesTuning{} equals the shipped derive/routes.toml, field for field") {
    P603_REQUIRE_INTEGRATED();
    const Tuning shipped = p603api::routes_tuning(p603api::shipped());
    const Tuning defaults = p603api::engine_default_tuning();
    REQUIRE(defaults.size() == fields().size() + optional_fields().size());
    for (const auto& fs_ : {fields(), optional_fields()}) {
        for (const Field& f : fs_) {
            CAPTURE(f.name);
            CHECK(defaults.at(f.name) == shipped.at(f.name));
        }
    }
    // the fixture roots switch smoothing off (the hand grids and the fixture goldens are unsmoothed)
    CHECK(interim().at("smooth_cells") == 0);
    CHECK(shipped.at("smooth_cells") > 0);
}

TEST_CASE("P6-03 L-N2, L-N8, L-N9: the stage's meta keys, and the report reads trails_untraced from meta") {
    P603_REQUIRE_INTEGRATED();
    const Network net = network(base());
    REQUIRE(base().meta.count("routes.trails_untraced") == 1U);
    CHECK(base().meta.at("routes.trails_untraced") == d(net.untraced));
    CHECK(base().meta.at("routes.bridge_cells") == d(base().grid.t.at("bridge_cells")));
    CHECK(base().meta.at("routes.shared_ground") == d(base().grid.t.at("shared_ground")));
    CHECK(base().meta.count("routes.lake_bridge_cells") == 0U);
    // the reader's limits: an invalid text is refused; 161 is above the bridge limit's range
    CHECK_FALSE(p603api::index_problem(corrupt_of("meta-ground-bad", "UPDATE meta SET value = '2' WHERE key = 'routes.shared_ground'")).empty());
    CHECK_FALSE(p603api::index_problem(corrupt_of("meta-ground-text", "UPDATE meta SET value = 'x' WHERE key = 'routes.shared_ground'")).empty());
    CHECK_FALSE(p603api::index_problem(corrupt_of("meta-bridge-big", "UPDATE meta SET value = '161' WHERE key = 'routes.bridge_cells'")).empty());
    const auto report_of = [](const std::string& path) {
        const worldgen::db::WorldReader r = chrono_test::open_world(path);
        return worldgen::inspect::build_report(r);
    };
    {
        const auto rep = report_of(corrupt_of("meta-untraced", "UPDATE meta SET value = '987' WHERE key = 'routes.trails_untraced'"));
        REQUIRE(rep.ok());
        CHECK(rep.value().find("\ntrails_untraced = 987\n") != std::string::npos);
    }
    CHECK_FALSE(report_of(corrupt_of("meta-untraced-gone", "DELETE FROM meta WHERE key = 'routes.trails_untraced'")).ok());
    CHECK_FALSE(report_of(corrupt_of("meta-untraced-bad", "UPDATE meta SET value = '07' WHERE key = 'routes.trails_untraced'")).ok());
}

// --- 13.2: codec refusals in the library (the port's are in the golden and unit tests) ------------------------------------

TEST_CASE("P6-03 13.2: the library's codec round-trips every row of a world and refuses broken blobs") {
    P603_REQUIRE_INTEGRATED();
    REQUIRE(base().stored.has_value());
    const auto N = static_cast<std::int32_t>(base().N);
    for (const Row& r : *base().stored) {
        const auto cells = p603api::engine_decode_points(r.points, N);
        REQUIRE(cells.has_value());
        CHECK(static_cast<I64>(cells->size()) == r.cells);
        CHECK(p603api::engine_encode_points(*cells, N) == r.points);
        CHECK(*cells == decode_points(r.points, N).value());
    }
    for (const char* bad : {"", "8100", "040a0510", "040a05100200", "030a051002", "02100500", "020f0500", "020a0508"}) {
        CAPTURE(bad);
        CHECK_FALSE(p603api::engine_decode_points(unhex(bad), 16).has_value());
    }
}

// --- 15: the reader on corrupt copies -----------------------------------------------------------------------------------

TEST_CASE("P6-03 15: RoadIndex::load accepts the base world and the port agrees with its rows") {
    P603_REQUIRE_INTEGRATED();
    REQUIRE(base().stored.has_value());
    CHECK(road_table_problem(base(), *base().stored).empty());
    CHECK(p603api::index_problem(base_path()).empty());
    CHECK(p603api::index_rows(base_path()) == *base().stored);
}

TEST_CASE("P6-03 15: W1 to W8 each refused by a corrupt copy with its exact first error") {
    P603_REQUIRE_INTEGRATED();
    const std::vector<Row>& rows = *base().stored;
    const Row& r = rows[first_road(rows)];
    const std::string id = d(r.id), ev = d(r.built_event), where = " WHERE id = " + id;
    refused("W1-kind", "UPDATE road SET kind = 5" + where, "road: row r" + id + " has a bad code");
    refused("W1-width", "UPDATE road SET width = 1" + where, "road: row r" + id + " has a bad code");
    refused("W1-trace", "UPDATE road SET trace = 5" + where,   // P6-06a 2.7: 4 is a ferry since 0.50.0
            "road: row r" + id + " has a bad code");
    refused("W2-cells", "UPDATE road SET cells = cells + 1" + where, "road: row r" + id + " has bad points");
    refused("W2-blob", "UPDATE road SET points = unhex(hex(points) || '00')" + where, "road: row r" + id + " has bad points");
    refused("W2-trace0", "UPDATE road SET trace = 0" + where, "road: row r" + id + " has bad points");
    refused("W3-year", "UPDATE road SET built_year = built_year + 1" + where, "road: row r" + id + " does not fit e" + ev);
    refused("W3-builder", "UPDATE road SET builder = builder + 1" + where, "road: row r" + id + " does not fit e" + ev);
    refused("W3-kind", "UPDATE road SET kind = 3 - kind" + where, "road: row r" + id + " does not fit e" + ev);
    refused("W3-ended", "UPDATE road SET ended_year = 1, ending_event = 1" + where, "road: row r" + id + " does not fit e" + ev);
    // W2 on a twice-visited cell: the chain a -> b -> a
    {
        const auto cs = decode_points(r.points, base().N).value();
        const std::vector<I32> loop = {cs[0], cs[1], cs[0]};
        refused("W2-twice", "UPDATE road SET cells = 3, points = x'" + hex(encode_points(loop, base().N)) + "'" + where,
                "road: row r" + id + " has bad points");
        std::vector<I32> rv(cs.rbegin(), cs.rend());
        refused("W7-reversed", "UPDATE road SET points = x'" + hex(encode_points(rv, base().N)) + "'" + where,
                "road: row r" + id + " leaves its ground at cell " + d(rv[0] % base().N) + "," + d(rv[0] / base().N));
    }
    for (const Row& s : rows) {
        if (s.kind != 4) continue;
        refused("W4-site", "UPDATE road SET from_site = to_site WHERE id = " + d(s.id), "road: row r" + d(s.id) + " does not fit e" + d(s.built_event));
        break;
    }
    for (const Row& t : rows) {
        if (t.kind != 3) continue;
        refused("W5-built", "UPDATE road SET built_year = built_year + 1 WHERE id = " + d(t.id),
                "road: trail r" + d(t.id) + " does not fit its settlements");
        refused("W5-event", "UPDATE road SET built_event = 1 WHERE id = " + d(t.id), "road: trail r" + d(t.id) + " does not fit its settlements");
        break;
    }
    // W6: the last non-trail row deleted and every later id moved down; the first trail row is then out of coverage
    std::size_t last = rows.size();
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].kind != 3) last = i;
    }
    REQUIRE(last < rows.size());
    {
        const std::string lid = d(rows[last].id);
        std::vector<Row> rest;
        for (std::size_t i = 0; i < rows.size(); ++i) {
            if (i != last) rest.push_back(rows[i]);
        }
        for (std::size_t i = 0; i < rest.size(); ++i) rest[i].id = static_cast<I64>(i) + 1;
        const std::string want = road_table_problem(base(), rest);
        CHECK(want.rfind("road: rows out of order at r", 0) == 0);
        refused("W6-missing", "DELETE FROM road WHERE id = " + lid + "; UPDATE road SET id = id - 1 WHERE id > " + lid, want);
    }
    // W8: a traced road whose 142 names, in place of an interior path region, another region that borders both of its
    // neighbours on the path (so the history reader's path check of P6-02 still holds), while the cells still cross the
    // region taken out: the cells stray from the regions
    // (L-N7, L-N9: the region taken out must not be realm land, and one of the row's cells in it must lie on no earlier
    // road, or the amended W8 would still accept the cells)
    bool done = false;
    std::set<I64> earlier;
    for (const Row& x : rows) {
        if (done) break;
        const auto xcs = cells_of(x, base().N);
        const std::set<I64> before = earlier;
        if (x.kind == 1 || x.kind == 2) earlier.insert(xcs.begin(), xcs.end());
        if ((x.kind != 1 && x.kind != 2) || x.trace == 0 || x.trace == 3) continue;
        const Event* e = base().event(x.built_event);
        if (e == nullptr || e->regions.size() < 3U || !works_cells(base(), e->regions).empty()) continue;
        const std::set<I64> realm = base().realm(x.builder, x.built_year);
        for (std::size_t k = 1; k + 1 < e->regions.size() && !done; ++k) {
            const I64 a = e->regions[k - 1], b = e->regions[k + 1], was = e->regions[k];
            if (std::count(e->regions.begin(), e->regions.end(), was) != 1) continue;
            if (realm.count(was) != 0U) continue;
            const bool off_road = std::any_of(xcs.begin(), xcs.end(), [&](I32 c) {
                return base().grid.region[sz(c)] == was && base().grid.water[sz(c)] < LAKE && before.count(c) == 0U;
            });
            if (!off_road) continue;
            for (const auto& [reg, box] : base().bounds) {
                if (std::find(e->regions.begin(), e->regions.end(), reg) != e->regions.end()) continue;
                if (base().border(reg, a) == nullptr || base().border(reg, b) == nullptr) continue;
                refused("W8-path", "UPDATE event_participant SET entity_id = " + d(reg) + " WHERE event = " + d(e->id) +
                                       " AND role = 5 AND entity_id = " + d(was),
                        "road: row r" + d(x.id) + " strays from its regions");
                done = true;
                break;
            }
        }
    }
    // L-N7: in the base world every interior path region of a traced road is the builder's or an ally's, so a swapped
    // region is usually still realm land; when no row qualifies, W8 on this world is covered by the L-N9 case below
    // (routes.shared_ground off) and on the hand grids by the unit tests
    if (!done) MESSAGE("W8-path: no road with an interior path region outside its realm land that another region could replace");
}

// L-N9 7 (W8 as amended): the base world's first row (in id order) with a land cell outside its regions and realm land;
// that cell lies on an earlier road row. -1 when none.
namespace {
I64 first_foreign_row(const Inputs& w, const std::vector<Row>& rows, I64* foreign_cell = nullptr) {
    std::set<I64> earlier;
    for (const Row& r : rows) {
        const auto cs = cells_of(r, w.N);
        std::vector<I64> P;
        std::set<I64> realm;
        if ((r.kind == 1 || r.kind == 2) && (r.trace == 1 || r.trace == 2)) {
            P = w.event(r.built_event)->regions;
            realm = w.realm(r.builder, r.built_year);
        } else if (r.kind == 3 && !cs.empty()) {
            P = {w.settlements.at(r.from_settlement).region, w.settlements.at(r.to_settlement).region};
        }
        for (const I32 c : cs) {
            if (P.empty() || w.grid.water[sz(c)] >= LAKE) continue;
            const I64 reg = w.grid.region[sz(c)];
            if (std::find(P.begin(), P.end(), reg) != P.end() || realm.count(reg) != 0U) continue;
            CHECK_MESSAGE(earlier.count(c) != 0U, "r" << r.id << ": a foreign cell off every earlier road");
            if (foreign_cell != nullptr) *foreign_cell = c;
            return r.id;
        }
        if (r.kind == 1 || r.kind == 2) earlier.insert(cs.begin(), cs.end());
    }
    return -1;
}
}  // namespace

TEST_CASE("P6-03 L-N9 (W8 as amended): a foreign cell on an earlier road passes with routes.shared_ground 1, strays without") {
    P603_REQUIRE_INTEGRATED();
    const std::vector<Row>& rows = *base().stored;
    I64 cell = -1;
    const I64 id = first_foreign_row(base(), rows, &cell);
    REQUIRE_MESSAGE(id > 0, "the base world has no row on foreign ground (roads-small seed 0 at 512 had trails 13 and 23)");
    CAPTURE(id);
    CAPTURE(cell);
    // with the key 1 the world loads (it did above); with 0 or absent the same cell strays
    const std::string want = "road: row r" + d(id) + " strays from its regions";
    refused("W8-ground-off", "UPDATE meta SET value = '0' WHERE key = 'routes.shared_ground'", want);
    refused("W8-ground-absent", "DELETE FROM meta WHERE key = 'routes.shared_ground'", want);
    // the port's W8 alone: the foreign cell taken off the earlier rows' cells fails (the port's set is the reader's)
    Inputs w = base();
    w.shared_ground = 1;
    CHECK(road_table_problem(w, rows).empty());
    w.shared_ground = 0;
    CHECK(road_table_problem(w, rows) == want);
}

TEST_CASE("P6-03 L-N7 (W8): realm land; the builder's and its allies' regions in the built year, never a vassal's") {
    P603_REQUIRE_INTEGRATED();
    // the library's realm_regions against the port's on every road row of the base world
    for (const Row& r : *base().stored) {
        if (r.kind != 1 && r.kind != 2) continue;
        CAPTURE(r.id);
        const std::set<I64> want = base().realm(r.builder, r.built_year);
        CHECK(p603api::engine_realm(base_path(), r.builder, r.built_year) == std::vector<I64>(want.begin(), want.end()));
    }
    // hand rows: civ 1 holds region 3 (100 to 200) and 4 (from 150); civ 2, allied with 1 from 120 to 180, holds 5;
    // civ 3, a vassal of 1, holds 6; civ 4 allied with 1 only from 300 holds 7
    Inputs h;
    h.control = {{3, 100, I64{200}, 1}, {4, 150, std::nullopt, 1}, {5, 0, std::nullopt, 2}, {6, 0, std::nullopt, 3}, {7, 0, std::nullopt, 4}};
    h.rels = {{"alliance", 2, 1, 120, I64{180}}, {"vassal", 3, 1, 0, std::nullopt}, {"alliance", 1, 4, 300, std::nullopt}};
    CHECK(h.realm(1, 99) == std::set<I64>{});
    CHECK(h.realm(1, 100) == std::set<I64>{3});
    CHECK(h.realm(1, 120) == std::set<I64>{3, 5});
    CHECK(h.realm(1, 150) == std::set<I64>{3, 4, 5});
    CHECK(h.realm(1, 180) == std::set<I64>{3, 4});
    CHECK(h.realm(1, 200) == std::set<I64>{4});
    CHECK(h.realm(1, 300) == std::set<I64>{4, 7});
    CHECK(h.realm(2, 150) == std::set<I64>{3, 4, 5});
    CHECK(h.realm(3, 150) == std::set<I64>{6});
    CHECK(h.realm(0, 150).empty());
    for (const auto& [b, y] : std::vector<std::pair<I64, I64>>{{1, 99}, {1, 100}, {1, 120}, {1, 150}, {1, 180}, {1, 200}, {1, 300}, {2, 150},
                                                                {3, 150}, {0, 150}, {-1, 150}}) {
        CAPTURE(b);
        CAPTURE(y);
        const std::set<I64> want = h.realm(b, y);
        CHECK(p603api::engine_realm_rows(h, b, y) == std::vector<I64>(want.begin(), want.end()));
    }
}

TEST_CASE("P6-03 15, 24.2 item 9: a schema-21 copy is refused") {
    P603_REQUIRE_INTEGRATED();
    const std::string path = corrupt_of("schema21", "UPDATE meta SET value = '21' WHERE key = 'schema_version'");
    auto r = worldgen::db::WorldReader::open(path);
    if (r.ok()) {
        CHECK_FALSE(p603api::index_problem(path).empty());
    } else {
        CHECK_FALSE(r.ok());
    }
}

// --- 14: queries ---------------------------------------------------------------------------------------------------------

TEST_CASE("P6-03 14: RoadIndex's queries at the rows' edges equal the port's") {
    P603_REQUIRE_INTEGRATED();
    const std::vector<Row>& rows = *base().stored;
    const I64 N = base().N;
    std::set<I64> years = {0, base().E};
    for (const Row& r : rows) {
        years.insert(r.built_year);
        years.insert(r.built_year - 1);
        if (r.ended_year) {
            years.insert(*r.ended_year);
            years.insert(*r.ended_year - 1);
        }
    }
    for (const I64 y : years) {
        CAPTURE(y);
        std::vector<I64> f, o;
        for (const Row& r : rows) {
            if (in_force(r, y)) f.push_back(r.id);
            if (old_road(r, y)) o.push_back(r.id);
        }
        CHECK(p603api::index_in_force(base_path(), y) == f);
        CHECK(p603api::index_old_roads(base_path(), y) == o);
    }
    std::map<I64, std::vector<I64>> through;
    std::map<I64, I64> width;
    for (const Row& r : rows) {
        for (const I32 c : cells_of(r, N)) {
            if (through[c].empty() || through[c].back() != r.id) through[c].push_back(r.id);
            width[c] = std::max(width[c], r.width);
        }
    }
    std::size_t checked = 0;
    for (const auto& [c, ids] : through) {
        if (++checked % 37U != 0U && ids.size() < 2U && base().grid.water[sz(c)] != 1) continue;   // a sample, all shared and river cells
        CAPTURE(c);
        CHECK(p603api::index_at_cell(base_path(), static_cast<std::int32_t>(c)) == ids);
        CHECK(p603api::index_width_at(base_path(), static_cast<std::int32_t>(c)) == width[c]);
        bool land_row = false;
        for (const I64 id : ids) land_row = land_row || rows[sz(id - 1)].kind != 4;
        int want = 0;
        if (land_row && base().grid.water[sz(c)] == 1) want = base().grid.river[sz(c)] >= BRIDGE_CLASS ? 2 : 1;
        CHECK(p603api::index_crossing(base_path(), static_cast<std::int32_t>(c)) == want);
    }
    CHECK(p603api::index_width_at(base_path(), 0) == (through.count(0) != 0U ? width[0] : 0));
    for (const auto& [s, S] : base().settlements) {
        std::vector<I64> ids;
        for (const Row& r : rows) {
            if (r.from_settlement == s || r.to_settlement == s) ids.push_back(r.id);
        }
        CHECK(p603api::index_of_settlement(base_path(), s) == ids);
    }
}

TEST_CASE("P6-03 14, 21 invariant 10: in_force of kinds 1, 2, 4 by built_event is Timeline::roads_at") {
    P603_REQUIRE_INTEGRATED();
    const std::vector<Row>& rows = *base().stored;
    for (const I64 y : draw_years(base().E)) {
        std::vector<I64> want;
        for (const Row& r : rows) {
            if (r.kind != 3 && in_force(r, y)) want.push_back(r.built_event);
        }
        std::sort(want.begin(), want.end());
        auto got = p603api::timeline_roads_at(base_path(), y);
        std::sort(got.begin(), got.end());
        CHECK(got == want);
    }
}

// --- 16: report v4 -------------------------------------------------------------------------------------------------------

TEST_CASE("P6-03 16: report v4 holds [routes] with every key as the port computes it, after the v3 sections") {
    P603_REQUIRE_INTEGRATED();
    const worldgen::db::WorldReader r = chrono_test::open_world(base_path());
    const auto rep = worldgen::inspect::build_report(r);
    REQUIRE(rep.ok());
    const std::string& text = rep.value();
    CHECK(text.rfind(std::string(p603api::REPORT_HEADER_NOW) + "\n", 0) == 0);
    const Network net = network(base());
    const auto want = routes_lines(base(), *base().stored, net.untraced);
    const std::size_t at = text.find("\n[routes]\n");
    REQUIRE(at != std::string::npos);
    std::istringstream in(text.substr(at + 1));
    std::vector<std::string> got;
    for (std::string l; std::getline(in, l) && got.size() < want.size();) got.push_back(l);
    CHECK(got == want);
    // appended after the last v3 section: nothing but the block follows
    std::string tail = text.substr(at + 1);
    // P6-04 15 (report v5): [derived_sites] follows [routes] when the world ran the stage sites
    if (const std::size_t next = tail.find("\n[derived_sites]\n"); next != std::string::npos) tail = tail.substr(0, next + 1);
    std::size_t lines = static_cast<std::size_t>(std::count(tail.begin(), tail.end(), '\n'));
    CHECK(lines == want.size());
}

TEST_CASE("P6-03 3, 16: --until history writes no road table and the report has no [routes]") {
    P603_REQUIRE_INTEGRATED();
    const std::string path = p603api::generated_until(0, 512, p603api::small_content(), "small-0-history", "history");
    const worldgen::db::WorldReader r = chrono_test::open_world(path);
    const auto st = r.stages();
    CHECK(std::find(st.begin(), st.end(), "routes") == st.end());
    // Spec 3: the schema-22 table exists in every world; a world stopped before routes leaves it empty.
    const auto table = read_road_table(r);
    CHECK((!table.has_value() || table->empty()));
    const auto rep = worldgen::inspect::build_report(r);
    REQUIRE(rep.ok());
    CHECK(rep.value().find("[routes]") == std::string::npos);
    CHECK(rep.value().rfind(std::string(p603api::REPORT_HEADER_NOW) + "\n", 0) == 0);
}

// --- 17: drawing on a world -------------------------------------------------------------------------------------------------

TEST_CASE("P6-03 17.4: draw_routes on the base world equals the port at three years and every box") {
    P603_REQUIRE_INTEGRATED();
    const std::vector<Row>& rows = *base().stored;
    const std::vector<std::pair<std::string, DrawOptions>> boxes = {{"all", {}},
                                                                    {"roads", {true, false, false, false}},
                                                                    {"trails", {false, true, false, false}},
                                                                    {"sea", {false, false, true, false}},
                                                                    {"old", {false, false, false, true}},
                                                                    {"none", {false, false, false, false}}};
    const std::size_t n = sz(3 * base().N * base().N);
    for (const I64 y : draw_years(base().E)) {
        for (const auto& [name, o] : boxes) {
            CAPTURE(y);
            CAPTURE(name);
            std::vector<U8> buf(n, 0);
            REQUIRE(p603api::engine_draw(buf, base_path(), 1, y, o));
            CHECK(worldgen::sha256_hex(std::span<const U8>(buf.data(), buf.size())) == draw_hash(base(), rows, y, o));
            if (name == "none") CHECK(std::all_of(buf.begin(), buf.end(), [](U8 b) { return b == 0; }));
        }
    }
    std::vector<U8> bad(n, 0);
    CHECK_FALSE(p603api::engine_draw(bad, base_path(), 0, base().E, {}));
    CHECK_FALSE(p603api::engine_draw(bad, base_path(), 17, base().E, {}));
    CHECK_FALSE(p603api::engine_draw(bad, base_path(), 2, base().E, {}));
}

}  // TEST_SUITE
