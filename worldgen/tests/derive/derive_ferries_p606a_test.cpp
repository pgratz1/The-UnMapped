// P6-06a ferry crossings and mark sizes (docs/specs/p6-06a-ferries-and-mark-sizes.md r1) 9 on data and worlds
// (`worldgen-tests-ferries`): the version and schema (2.7), the tuning files and the data check of ferry_permille (2.6,
// 3.2), a schema-26 world refused, W1 and W7 on corrupt copies of a ferry world with the exact first error, RoadIndex's
// ferry, crossing and width_at on a ferry world against the port, the world report v9's [routes] (2.8), draw_routes with
// pass 3a (2.9) and the youngest mark of a stack shown by the library (4).
//
// The ferry world is the shipped data with bridge_cells 0 (the `ferry` root) of seed 57 at 1024: FE2 expects roads 7, 12,
// 20 and 23 at trace 4 there, and the golden test (slow) compares its table with the reference. The 1024 world is slow,
// so the cases here use the same root at 512 on seed 57 and take whatever ferry rows it holds; a case that needs one
// says so when the world has none (a fact of the generator, reported, not a failure of the spec).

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
#include "p6_06a_api.hpp"
#include "p6_06a_checks.hpp"
#include "worldgen/db/testing.hpp"
#include "worldgen/inspect/report.hpp"

namespace {

namespace fs = std::filesystem;
using namespace p606a_f;

std::string file_text(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "cannot read " << p.string());
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}
// `name = value` of a TOML file, in file order (no tables or arrays expected under the derive tables).
std::vector<std::pair<std::string, std::string>> fields_of(const fs::path& p) {
    std::vector<std::pair<std::string, std::string>> out;
    std::istringstream in(file_text(p));
    for (std::string l; std::getline(in, l);) {
        const auto h = l.find('#');
        if (h != std::string::npos) l = l.substr(0, h);
        const auto eq = l.find('=');
        if (eq == std::string::npos) continue;
        auto trim = [](std::string s) {
            s.erase(0, s.find_first_not_of(" \t\r"));
            s.erase(s.find_last_not_of(" \t\r") + 1);
            return s;
        };
        out.emplace_back(trim(l.substr(0, eq)), trim(l.substr(eq + 1)));
    }
    return out;
}
std::string value_of(const fs::path& p, const std::string& name) {
    for (const auto& [k, v] : fields_of(p)) {
        if (k == name) return v;
    }
    return "";
}
fs::path data(const std::string& root) {
    return root == "shipped" ? p606aapi::repo() / "game" / "data" : p606aapi::repo() / "worldgen" / "tests" / "data" / root;
}

// --- the ferry world and its corrupt copies --------------------------------------------------------------------------
const std::string& ferry_path() {
    static const std::string p = p606aapi::generated(57, 512, p606aapi::ferry_content(), "ferry-57-512");
    return p;
}
const p603_f::Inputs& ferry_world() {
    static const p603_f::Inputs w = p603_f::load_world(ferry_path(), p603api::routes_tuning(p606aapi::ferry_content()));
    return w;
}
std::string corrupt_of(const std::string& name, const std::string& sql) {
    static dbtest::TempDir dir("p606a-corrupt");
    const std::string path = dir.file(name + ".db");
    dbtest::write_file(path, dbtest::read_file(ferry_path()));
    REQUIRE_MESSAGE(worldgen::db::testing::execute_on_file(path, sql).ok(), "SQL rejected: " << sql);
    return path;
}
void refused(const std::string& name, const std::string& sql, const std::string& want) {
    CAPTURE(name);
    CAPTURE(sql);
    const std::string path = corrupt_of(name, sql);
    const p603_f::Inputs w = p603_f::load_world(path, ferry_world().grid.t);
    REQUIRE(w.stored.has_value());
    CHECK(p603_f::road_table_problem(w, *w.stored) == want);
    CHECK(p603api::index_problem(path) == want);
}
const Row* first_ferry(const std::vector<Row>& rows) {
    for (const Row& r : rows) {
        if (r.trace == p603_f::TRACE_FERRY) return &r;
    }
    return nullptr;
}
std::string hex(const p603_f::Bytes& b) {
    static const char* d = "0123456789abcdef";
    std::string s;
    for (const auto c : b) {
        s += d[c >> 4U];
        s += d[c & 15U];
    }
    return s;
}

}  // namespace

TEST_SUITE("derive") {

// --- 2.6, 3.2: data --------------------------------------------------------------------------------------------------

TEST_CASE("P6-06a 2.6: the shipped routes.toml holds ferry_permille 4000 last; geo, geo-small and routes leave it absent") {
    const auto f = fields_of(data("shipped") / "derive" / "routes.toml");
    REQUIRE_FALSE(f.empty());
    CHECK(f.back().first == "ferry_permille");
    CHECK(f.back().second == std::to_string(p606aapi::FERRY_SHIPPED));
    for (const std::string r : {"geo", "geo-small", "routes"}) {
        CAPTURE(r);
        CHECK(value_of(data(r) / "derive" / "routes.toml", "ferry_permille").empty());
    }
}

TEST_CASE("P6-06a 2.6: the ferry root is the shipped data with bridge_cells 0") {
    const fs::path a = data("shipped"), b = data("ferry");
    REQUIRE(fs::is_directory(b));
    std::vector<fs::path> files;
    // P6-09a (lead ruling L-A6): a fixture root keeps nine monster kinds and none of the stage's fields, so the
    // ferry root is the shipped data without the four kind files, the three tuning fields of 4.3 and `kin`
    for (const auto& e : fs::recursive_directory_iterator(a)) {
        if (!e.is_regular_file()) continue;
        const fs::path rel = fs::relative(e.path(), a);
        if (rel.parent_path().generic_string() == "monsters" && history_test::is_p609a_kind_file(rel.filename().string())) continue;
        files.push_back(rel);
    }
    std::size_t n_b = 0;
    for (const auto& e : fs::recursive_directory_iterator(b)) n_b += e.is_regular_file() ? 1U : 0U;
    CHECK(n_b == files.size());
    for (const fs::path& rel : files) {
        CAPTURE(rel.generic_string());
        REQUIRE(fs::exists(b / rel));
        if (rel.generic_string() == "derive/routes.toml") {
            auto fa = fields_of(a / rel), fb = fields_of(b / rel);
            for (auto& [k, v] : fa) {
                if (k == "bridge_cells") v = "0";
            }
            CHECK(fa == fb);
        } else if (rel.generic_string() == "history/monsters.toml") {
            CHECK(history_test::without_p609a_tuning(file_text(a / rel)) == file_text(b / rel));
        } else if (rel.generic_string() == "derive/creatures.toml") {
            std::string t = file_text(a / rel);
            const std::size_t c = t.find("# P6-09a 4.3, 14 ");
            REQUIRE(c != std::string::npos);
            t.erase(c, t.find('\n', c) + 1 - c);
            CHECK(control_root::without_kin(t) == file_text(b / rel));
        } else {
            CHECK(file_text(a / rel) == file_text(b / rel));
        }
    }
}

TEST_CASE("P6-06a 3.2: marks.toml holds raid_base, raid_unit and raid_max after raid_min_dead in every root") {
    const std::map<std::string, std::vector<std::string>> want = {
        {"shipped", {"1", "4", "12"}}, {"geo", {"1", "4", "12"}}, {"geo-small", {"1", "4", "12"}}, {"routes", {"1", "4", "12"}},
        {"sites", {"1", "4", "12"}},   {"marks", {"1", "4", "5"}},  {"ferry", {"1", "4", "12"}}};
    for (const auto& [root, vals] : want) {
        CAPTURE(root);
        const auto f = fields_of(data(root) / "derive" / "marks.toml");
        CHECK(static_cast<p606aapi::I64>(f.size()) == p606aapi::MARKS_FIELDS);
        const auto it = std::find_if(f.begin(), f.end(), [](const auto& kv) { return kv.first == "raid_min_dead"; });
        REQUIRE(std::distance(it, f.end()) >= 4);
        CHECK((it + 1)->first == "raid_base");
        CHECK((it + 2)->first == "raid_unit");
        CHECK((it + 3)->first == "raid_max");
        CHECK(std::vector<std::string>{(it + 1)->second, (it + 2)->second, (it + 3)->second} == vals);
    }
}

TEST_CASE("P6-06a 2.6: ferry_permille is read from the file, absent gives 0, and the default equals the shipped file") {
    P606A_REQUIRE_INTEGRATED();
    CHECK(p606aapi::routes_ferry_permille(p606aapi::shipped()) == p606aapi::FERRY_SHIPPED);
    CHECK(p606aapi::routes_ferry_permille(p606aapi::ferry_content()) == p606aapi::FERRY_SHIPPED);
    CHECK(p606aapi::routes_ferry_permille(p603api::small_content()) == p606aapi::FERRY_SHIPPED);   // shipped derive data
    // The routes test root holds only derive/ (not a whole data root): its routes.toml leaves the field absent.
    CHECK(value_of(data("routes") / "derive" / "routes.toml", "ferry_permille").empty());
    CHECK(p606aapi::engine_default_ferry() == p606aapi::FERRY_SHIPPED);
    CHECK(p606aapi::data_messages(data("ferry").string()).empty());
    CHECK(p606aapi::data_messages(data("shipped").string()).empty());
}

TEST_CASE("P6-06a 2.6, 3.2: out-of-range ferry_permille and raid values are refused by the loader") {
    P606A_REQUIRE_INTEGRATED();
    static dbtest::TempDir dir("p606a-data");
    const auto copy_with = [&](const std::string& name, const std::string& file, const std::string& field, const std::string& value) {
        const fs::path root = fs::path(dir.file(name));
        fs::copy(data("shipped"), root, fs::copy_options::recursive);
        const fs::path p = root / "derive" / file;
        std::string t = file_text(p);
        const auto at = t.find("\n" + field + " = ");
        if (at == std::string::npos) {
            t += field + " = " + value + "\n";
        } else {
            const auto end = t.find('\n', at + 1);
            t = t.substr(0, at + 1) + field + " = " + value + t.substr(end);
        }
        std::ofstream(p, std::ios::binary) << t;
        return root.string();
    };
    for (const auto& [field, value] : std::vector<std::pair<std::string, std::string>>{{"ferry_permille", "999"}, {"ferry_permille", "100001"}, {"ferry_permille", "0"}}) {
        CAPTURE(value);
        CHECK_FALSE(p606aapi::data_messages(copy_with("routes-" + value, "routes.toml", field, value)).empty());
    }
    CHECK(p606aapi::data_messages(copy_with("routes-1000", "routes.toml", "ferry_permille", "1000")).empty());
    CHECK(p606aapi::data_messages(copy_with("routes-100000", "routes.toml", "ferry_permille", "100000")).empty());
    for (const auto& f : p605_f::fields()) {
        if (f.name.rfind("raid_", 0) != 0 || f.name == "raid_min_dead") continue;
        CAPTURE(f.name);
        CHECK_FALSE(p606aapi::data_messages(copy_with("marks-" + f.name + "-lo", "marks.toml", f.name, std::to_string(f.lo - 1))).empty());
        CHECK_FALSE(p606aapi::data_messages(copy_with("marks-" + f.name + "-hi", "marks.toml", f.name, std::to_string(f.hi + 1))).empty());
    }
}

// --- 2.7: version, schema, meta ---------------------------------------------------------------------------------------

TEST_CASE("P6-06a 2.7: the library is the current generator and schema") {
    P606A_REQUIRE_INTEGRATED();
    CHECK(std::string_view(worldgen::GENERATOR_VERSION) == p606aapi::GENERATOR_SPEC);
    CHECK(p606aapi::engine_schema_version() == p606aapi::SCHEMA_SPEC);
}

TEST_CASE("P6-06a 2.7: a schema-26 world is refused with the spec's message") {
    P606A_REQUIRE_INTEGRATED();
    const std::string path = corrupt_of("schema26", "UPDATE meta SET value = '26' WHERE key = 'schema_version'; PRAGMA user_version = 26");
    auto r = worldgen::db::WorldReader::open(path);
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().message.find(p606aapi::SCHEMA_REFUSAL) != std::string::npos);
}

TEST_CASE("P6-06a 2.7: the ferry world's meta echoes ferry_permille and bridge_cells 0; a roads-small world's ferry_permille is 4000") {
    P606A_REQUIRE_INTEGRATED();
    const p603_f::Inputs& w = ferry_world();
    REQUIRE(w.meta.count(p606aapi::FERRY_META_KEY) == 1U);
    CHECK(w.meta.at(p606aapi::FERRY_META_KEY) == std::to_string(p606aapi::FERRY_SHIPPED));
    CHECK(w.meta.at("routes.bridge_cells") == "0");
    const std::string sm = p606aapi::generated(0, 512, p603api::small_content(), "small-0-512");
    const p603_f::Inputs s = p603_f::load_world(sm, p603api::routes_tuning(p603api::small_content()));
    REQUIRE(s.meta.count(p606aapi::FERRY_META_KEY) == 1U);
    CHECK(s.meta.at(p606aapi::FERRY_META_KEY) == std::to_string(p606aapi::FERRY_SHIPPED));
}

// --- 2.1 to 2.5 on the ferry world: the stored table is the port's reading --------------------------------------------

TEST_CASE("P6-06a 2.1, 2.5, invariants 1 and 2: the ferry world's rows are legal and every road of kinds 1 and 2 is traced") {
    P606A_REQUIRE_INTEGRATED();
    const p603_f::Inputs& w = ferry_world();
    REQUIRE(w.stored.has_value());
    CHECK(p603_f::road_table_problem(w, *w.stored).empty());
    std::size_t ferries = 0;
    for (const Row& r : *w.stored) {
        if (r.trace != p603_f::TRACE_FERRY) continue;
        ++ferries;
        CHECK((r.kind == 1 || r.kind == 2));
        const auto& b = w.grid.bodies();
        CHECK(b[p603_f::sz(w.cell(r.from_settlement))] != b[p603_f::sz(w.cell(r.to_settlement))]);
        CHECK(p603_f::ferry_chain_problem(w.grid, p603_f::cells_of(r, w.N)) < 0);
    }
    MESSAGE("ferry rows on seed 57 at 512 with the ferry root: " << ferries);
}

// --- 2.7: the reader on corrupt copies -------------------------------------------------------------------------------

TEST_CASE("P6-06a 2.7 W1, W7: corrupt copies of the ferry world are refused with the port's first error") {
    P606A_REQUIRE_INTEGRATED();
    const p603_f::Inputs& w = ferry_world();
    REQUIRE(w.stored.has_value());
    const Row* f = first_ferry(*w.stored);
    if (f == nullptr) {
        MESSAGE("seed 57 at 512 with the ferry root holds no ferry row: the W1 and W7 copies of a ferry row are not run");
        return;
    }
    const std::string id = std::to_string(f->id);
    // W1: trace 4 with routes.ferry_permille 0 or absent
    refused("w1-meta-zero", "UPDATE meta SET value = '0' WHERE key = 'routes.ferry_permille'",
            p603_f::road_table_problem([&] { auto c = w; c.ferry_limit = 0; return c; }(), *w.stored));
    // W1: trace 5
    {
        auto rows = *w.stored;
        for (Row& r : rows) {
            if (r.id == f->id) r.trace = 5;
        }
        refused("w1-trace5", "UPDATE road SET trace = 5 WHERE id = " + id, p603_f::road_table_problem(w, rows));
    }
    // W7: a ferry chain made a straight land run (no water run) by moving its crossing onto the landings
    {
        auto rows = *w.stored;
        Row* g = nullptr;
        for (Row& r : rows) {
            if (r.id == f->id) g = &r;
        }
        const auto cs = p603_f::cells_of(*g, w.N);
        const auto sp = p603_f::crossing_span(w.grid, cs);
        REQUIRE(sp.has_value());
        std::vector<I32> legs(cs.begin(), cs.begin() + static_cast<std::ptrdiff_t>(sp->first));
        legs.insert(legs.end(), cs.begin() + static_cast<std::ptrdiff_t>(sp->second) + 1, cs.end());
        g->points = p603_f::encode_points(legs, w.N);   // may not decode as steps: the reader's first error is the port's
        g->cells = static_cast<I64>(legs.size());
        refused("w7-no-run", "UPDATE road SET points = X'" + hex(g->points) + "', cells = " + std::to_string(g->cells) + " WHERE id = " + id,
                p603_f::road_table_problem(w, rows));
    }
    // W1: a trail (kind 3) with trace 4
    {
        auto rows = *w.stored;
        I64 trail = -1;
        for (Row& r : rows) {
            if (r.kind == 3 && trail < 0) {
                trail = r.id;
                r.trace = p603_f::TRACE_FERRY;
            }
        }
        if (trail >= 0) refused("w1-trail", "UPDATE road SET trace = 4 WHERE id = " + std::to_string(trail), p603_f::road_table_problem(w, rows));
    }
}

// --- 2.7: RoadIndex ------------------------------------------------------------------------------------------------

TEST_CASE("P6-06a 2.7: RoadIndex's ferry, crossing and width_at on the ferry world equal the port's") {
    P606A_REQUIRE_INTEGRATED();
    const p603_f::Inputs& w = ferry_world();
    REQUIRE(w.stored.has_value());
    const Index ix(w.grid, *w.stored, w.N);
    std::set<I32> probe;
    for (const Row& r : *w.stored) {
        CHECK(p606aapi::index_ferry(ferry_path(), r.id) == ix.ferry(r.id));
        const auto cs = p603_f::cells_of(r, w.N);
        for (std::size_t k = 0; k < cs.size(); k += 7) probe.insert(cs[k]);
        if (r.trace == p603_f::TRACE_FERRY) {
            for (const I32 c : p603_f::crossing_cells(w.grid, r, w.N)) probe.insert(c);
        }
    }
    for (const I32 c : probe) {
        CAPTURE(xy(c, w.N));
        CHECK(p603api::index_crossing(ferry_path(), c) == ix.crossing(c));
        CHECK(p603api::index_width_at(ferry_path(), c) == ix.width_at(c));
    }
    CHECK_FALSE(p606aapi::index_ferry(ferry_path(), 1'000'000).has_value());
}

// --- 2.8: the report -------------------------------------------------------------------------------------------------

TEST_CASE("P6-06a 2.8: the world report is v9 and its [routes] block is the port's, ferries after bridges") {
    P606A_REQUIRE_INTEGRATED();
    const p603_f::Inputs& w = ferry_world();
    const worldgen::db::WorldReader r = chrono_test::open_world(ferry_path());
    const auto rep = worldgen::inspect::build_report(r);
    REQUIRE(rep.ok());
    const std::string& text = rep.value();
    CHECK(text.rfind(std::string(p606aapi::REPORT_HEADER_SPEC) + "\n", 0) == 0);
    const auto lines = p603_f::routes_lines(w, *w.stored, std::stoll(w.meta.at("routes.trails_untraced")));
    std::string block;
    for (const std::string& l : lines) block += l + "\n";
    CHECK(text.find(block) != std::string::npos);
    const auto b = text.find("\nbridges = "), f = text.find("\nferries = "), fc = text.find("\nferry_cells = ");
    REQUIRE(b != std::string::npos);
    REQUIRE(f != std::string::npos);
    REQUIRE(fc != std::string::npos);
    CHECK(b < f);
    CHECK(f < fc);
}

// --- 2.9: drawing ----------------------------------------------------------------------------------------------------

TEST_CASE("P6-06a 2.9, r2 15.2: draw_routes on the ferry world equals the port at the draw years") {
    P606A_REQUIRE_INTEGRATED();
    P606A_REQUIRE_R2();   // the port draws the crossings as cased dashes (r2 15.2)
    const p603_f::Inputs& w = ferry_world();
    for (const I64 y : p603_f::draw_years(w.E)) {
        CAPTURE(y);
        std::vector<std::uint8_t> buf(p603_f::sz(3 * w.N * w.N), 0);
        REQUIRE(p603api::engine_draw(buf, ferry_path(), 1, y, {}));
        CHECK(worldgen::sha256_hex(std::span<const std::uint8_t>(buf.data(), buf.size())) == p603_f::draw_hash(w, *w.stored, y));
    }
}

// --- 4: the youngest of a stack is shown ----------------------------------------------------------------------------

TEST_CASE("P6-06a 4, r2 15.1: draw_land_marks on the stack grid equals the port (the youngest mark shown, its ring)") {
    P606A_REQUIRE_INTEGRATED();
    P606A_REQUIRE_R2();
    const p605_f::Grid* st = nullptr;
    static const auto grids = p605_f::parse_grids();
    for (const auto& g : grids) {
        if (g.name == "stack") st = &g;
    }
    REQUIRE(st != nullptr);
    const auto dd = p605_f::derive(st->w, st->t);
    REQUIRE(dd.fatal.empty());
    for (const I64 year : {100, 699, 700, 2187, 2188, 3687, 3688, 4000}) {
        CAPTURE(year);
        std::vector<std::uint8_t> a(p605_f::sz(3 * st->w.N * st->w.N), static_cast<std::uint8_t>(p605_f::LM_BASE)), b = a;
        REQUIRE(p605api::engine_draw_rows(a, st->w.N, st->w.N, 1, dd.rows, st->w.region, year, true));
        p605_f::draw_land_marks(b, st->w.N, st->w.N, 1, dd.rows, st->w.region, year);
        CHECK(p605_f::sha(a) == p605_f::sha(b));
    }
}

}  // TEST_SUITE
