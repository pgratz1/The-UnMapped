// P6-06a ferry crossings and mark sizes (docs/specs/p6-06a-ferries-and-mark-sizes.md r2) 9 and 15: the golden files.
// `worldgen-tests-ferries-golden`: the golden's constants against the spec, the ports (p6_03_checks.hpp,
// p6_05_checks.hpp, p6_06a_checks.hpp) against every grid, reader, radius and stack line of
// worldgen/tests/golden/p6-06a-ferries.txt (from p6_06a_ferries_reference.py), and the identity golden's form.
// `worldgen-tests-slow-ferries` (suite ferries-slow): FE2 on seed 57 at 1024 with the `ferry` root, and identity (5) on
// the shipped worlds of seeds 0 and 1 at 1024 against p6-06a-identity.txt (recorded from 0.49.0).

#include <doctest/doctest.h>

#include <map>
#include <sstream>
#include <set>
#include <string>
#include <vector>

#include "p6_06a_api.hpp"
#include "p6_06a_checks.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/inspect/hashes.hpp"

namespace {

using namespace p606a_f;
using p606aapi::golden;
using p606aapi::golden_of;

// `hash --detail` lines of a world without the lines that move at 0.50.0 (5): file, schema, table meta, table land_mark.
std::vector<std::string> identity_detail(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto det = worldgen::inspect::detail_hashes(opened.value());
    REQUIRE(det.ok());
    std::istringstream in(worldgen::inspect::format_detail(worldgen::Sha256Digest{}, det.value()));
    std::vector<std::string> out;
    for (std::string l; std::getline(in, l);) {
        // P6-09b (0.62.0): the stage matter runs last, so the eight matter tables are left out with the other later stages' tables
        if (l.rfind("file ", 0) == 0 || l.rfind("schema ", 0) == 0 || l.rfind("table meta ", 0) == 0 || l.rfind("table layer ", 0) == 0 || l.rfind("table rock_district ", 0) == 0 || l.rfind("table plan_kit ", 0) == 0 || l.rfind("table plan_part ", 0) == 0 || l.rfind("table land_mood ", 0) == 0 || l.rfind("table creature_kind ", 0) == 0 || l.rfind("table creature_rule ", 0) == 0 || (l.rfind("table creature_place ", 0) == 0 || (l.rfind("table sky_", 0) == 0 || l.rfind("table structure", 0) == 0)) || l.rfind("table site_plan ", 0) == 0 || (l.rfind("layer rock_district ", 0) == 0 || l.rfind("table matter", 0) == 0) || l.rfind("table land_mark ", 0) == 0 || l.rfind("table chronicle ", 0) == 0 || l.rfind("table quest_", 0) == 0 || l.rfind("table dungeon ", 0) == 0 || l.rfind("table dungeon_prize ", 0) == 0) continue;   // P6-07: five new tables; P6-07b 11.1: the floor of findables moves the two dungeon tables on the thin roads-sea world
        out.push_back(l);
    }
    return out;
}
// The identity golden's detail lines of one case.
std::vector<std::string> identity_of(const std::string& name) {
    std::vector<std::string> out;
    const std::string head = "detail " + name + " ";
    for (const std::string& l : p606aapi::read_lines(p606aapi::identity_path())) {
        if (l.rfind(head, 0) != 0) continue;
        const std::string rest = l.substr(head.size());
        if (rest.rfind("table layer ", 0) == 0 || rest.rfind("table dungeon ", 0) == 0 || rest.rfind("table dungeon_prize ", 0) == 0) continue;   // P6-07b 11.1: moved, the golden stays
        out.push_back(rest);
    }
    return out;
}

std::map<std::string, std::string> constants() {
    std::map<std::string, std::string> c;
    for (const std::string& l : golden_of("constant ")) {
        const auto sp = l.find(' ', 9);
        c[l.substr(9, sp - 9)] = sp == std::string::npos ? "" : l.substr(sp + 1);
    }
    return c;
}

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-06a 9: the golden's constants are the spec's") {
    auto c = constants();
    CHECK(c["version"] == p606aapi::GENERATOR_SPEC);
    CHECK(c["schema"] == std::to_string(p606aapi::SCHEMA_SPEC));
    CHECK(c["report_header"] == p606aapi::REPORT_HEADER_SPEC);
    CHECK(c["schema_refusal"] == p606aapi::SCHEMA_REFUSAL);
    CHECK(c["trace_ferry"] == std::to_string(p606aapi::TRACE_FERRY));
    CHECK(c["shared_ferry"] == std::to_string(p606aapi::SHARED_FERRY));
    CHECK(c.count("route_ferry") == 0U);   // r2 15.2: ROUTE_FERRY and its constant line are removed
    CHECK(c["crossing_ferry"] == "3");
    CHECK(c["ferry_field"] == "ferry_permille 1000 100000 absent 0");
    CHECK(c["ferry_shipped"] == std::to_string(p606aapi::FERRY_SHIPPED));
    CHECK(c["ferry_root"] == "bridge_cells 0 ferry_permille 4000");
    CHECK(c["meta_key"] == p606aapi::FERRY_META_KEY);
    CHECK(c["marks_fields"] == std::to_string(p606aapi::MARKS_FIELDS));
}

TEST_CASE("P6-06a r2 15.1: the golden's drawing constants are the spec's and the ports'") {
    auto c = constants();
    using p606aapi::I64;
    const auto two = [](I64 a, I64 b) { return std::to_string(a) + " old " + std::to_string(b); };
    CHECK(c["mark_tint"] == two(p606aapi::MARK_TINT, p606aapi::MARK_TINT_OLD));
    CHECK(c["mark_ring"] == two(p606aapi::MARK_RING, p606aapi::MARK_RING_OLD));
    CHECK(c["mark_tint_corrupted"] == two(p606aapi::MARK_TINT_CORRUPTED, p606aapi::MARK_TINT_CORRUPTED_OLD));
    CHECK(c["mark_colour_corrupted"] == "40 10 55");
    CHECK(c["mark_ring_contrast"] == "32");
    CHECK(p605_f::MARK_TINT == p606aapi::MARK_TINT);
    CHECK(p605_f::MARK_TINT_OLD == p606aapi::MARK_TINT_OLD);
    CHECK(p605_f::MARK_RING == p606aapi::MARK_RING);
    CHECK(p605_f::MARK_RING_OLD == p606aapi::MARK_RING_OLD);
    CHECK(p605_f::MARK_TINT_CORRUPTED == p606aapi::MARK_TINT_CORRUPTED);
    CHECK(p605_f::MARK_TINT_CORRUPTED_OLD == p606aapi::MARK_TINT_CORRUPTED_OLD);
    CHECK(p605_f::MARK_RING_CONTRAST == p606aapi::MARK_RING_CONTRAST);
    CHECK(p605_f::mark_colour(8) == std::array<p605_f::U8, 3>{p606aapi::MARK_CORRUPTED_R, p606aapi::MARK_CORRUPTED_G, p606aapi::MARK_CORRUPTED_B});
}

namespace {
std::array<std::uint8_t, 3> rgb3(const std::string& t) {
    std::array<std::uint8_t, 3> v{};
    std::size_t at = 0;
    for (std::size_t i = 0; i < 3; ++i) {
        const auto e = t.find(',', at);
        v[i] = static_cast<std::uint8_t>(std::stoi(t.substr(at, e - at)));
        at = e + 1;
    }
    return v;
}
}  // namespace

TEST_CASE("P6-06a r2 15.1, 15.2, 15.6: the ports give the golden's dash, pixel and canvas lines") {
    std::vector<std::string> dl;
    for (I64 m = 1; m <= 40; ++m) {
        std::string ps;
        for (const I64 i : p603_f::ferry_dash_positions(m)) ps += (ps.empty() ? "" : ",") + std::to_string(i);
        dl.push_back("dashes m " + std::to_string(m) + " " + ps);
    }
    CHECK(dl == golden_of("dashes m "));
    const auto px = golden_of("pixel ");
    REQUIRE(px.size() == 8U * 2U * 2U * 8U);
    for (const std::string& l : px) {
        const auto w = words(l);
        CAPTURE(l);
        CHECK(p605_f::land_mark_pixel(rgb3(w[4]), std::stoll(w[1]), w[2] == "1", w[3] == "1") == rgb3(w[5]));
    }
    std::vector<std::string> cl = p605_f::canvas_lines(p605_f::parse_canvases());
    for (const std::string& l : p603_f::canvas_lines(p603_f::parse_canvases())) cl.push_back(l);
    CHECK(cl == golden_of("canvas "));
}

TEST_CASE("P6-06a r2 15.1, 15.2, 15.6: the library gives the golden's pixel and canvas lines") {
    P606A_REQUIRE_R2();
    for (const std::string& l : golden_of("pixel ")) {
        const auto w = words(l);
        CAPTURE(l);
        CHECK(p606aapi::engine_land_mark_pixel(rgb3(w[4]), std::stoi(w[1]), w[2] == "1", w[3] == "1") == rgb3(w[5]));
    }
    for (const p605_f::MarkCanvas& c : p605_f::parse_canvases()) {
        CAPTURE(c.name);
        const auto s = p606aapi::engine_shown_land_marks(c.rows, c.region, c.W, c.H, c.year);
        const p605_f::Shown want = p605_f::shown_land_marks(c.rows, c.region, c.W, c.H, c.year);
        CHECK(s.id == want.id);
        CHECK(s.ring == want.ring);
        for (const I64 k : {I64{1}, I64{2}}) {
            std::vector<std::uint8_t> eng = p605_f::canvas_base(c, k);
            REQUIRE(p605api::engine_draw_rows(eng, c.W, c.H, k, c.rows, c.region, c.year, true));
            CHECK(eng == p605_f::canvas_buffer(c, k));
        }
    }
    for (const p603_f::FerryCanvas& c : p603_f::parse_canvases()) {
        CAPTURE(c.name);
        const std::vector<std::uint8_t> water = p603_f::water_bytes(c);
        for (const I64 k : {I64{1}, I64{2}}) {
            std::vector<std::uint8_t> eng(p603_f::sz(3 * c.W * k * c.H * k), 0);
            REQUIRE(p603api::engine_draw_rows(eng, static_cast<std::uint32_t>(c.W), static_cast<std::uint32_t>(c.H), static_cast<std::uint32_t>(k), c.rows,
                                              water, c.year, c.o));
            CHECK(eng == p603_f::canvas_buffer(c, k));
        }
    }
}

TEST_CASE("P6-06a 2.8, 3.2: the golden's routes keys, raid fields and small values are the ports'") {
    std::vector<std::string> keys;
    for (const std::string& l : golden_of("routes_key ")) keys.push_back(l.substr(11));
    CHECK(keys == p603_f::routes_keys());
    REQUIRE(keys.size() == 20U);
    CHECK(keys[12] == "bridges");
    CHECK(keys[13] == "ferries");
    CHECK(keys[14] == "ferry_cells");
    std::vector<std::string> fl;
    for (const p605_f::Field& f : p605_f::fields()) {
        if (f.name.rfind("raid_", 0) == 0) {
            fl.push_back("field " + f.name + " " + std::to_string(f.lo) + " " + std::to_string(f.hi) + " " + std::to_string(f.value));
        }
    }
    CHECK(fl == golden_of("field "));
    const p605_f::Tuning s = p605_f::small_tuning();
    CHECK(golden_of("small ") == std::vector<std::string>{"small raid_base " + std::to_string(s.at("raid_base")),
                                                          "small raid_unit " + std::to_string(s.at("raid_unit")),
                                                          "small raid_max " + std::to_string(s.at("raid_max"))});
    CHECK(static_cast<p606aapi::I64>(p605_f::fields().size()) == p606aapi::MARKS_FIELDS);
}

TEST_CASE("P6-06a 2.7, 2.8, 2.9: the port gives the golden's [routes], reader and drawing lines on the golden's ferry rows") {
    for (const std::string& name : p606aapi::ferry_grid_names()) {
        CAPTURE(name);
        const p603_f::Inputs w = grid(name);
        const std::vector<Row> rows = rows_from_lines(golden(), name);
        REQUIRE_FALSE(rows.empty());
        CHECK(golden_of("problem " + name + " ") == std::vector<std::string>{"problem " + name + " none"});
        CHECK(p603_f::road_table_problem(w, rows).empty());
        // [routes]: untraced is 0 on every ferry grid (no trail is untraced there)
        const auto rl = p603_f::routes_lines(w, rows, 0);
        const auto want = golden_of("routes " + name + " ");
        REQUIRE(want.size() + 1 == rl.size());
        for (std::size_t k = 1; k < rl.size(); ++k) CHECK("routes " + name + " " + rl[k] == want[k - 1]);
        for (const std::string& l : golden_of("draw " + name + " ")) {
            const auto ws = words(l);
            CHECK(p603_f::draw_hash(w, rows, std::stoll(ws[2])) == ws[3]);
        }
    }
}

TEST_CASE("P6-06a 2.7: the port's first error on each ferry corruption is the golden's") {
    std::size_t seen = 0;
    for (const std::string& name : p606aapi::ferry_grid_names()) {
        p603_f::Inputs w = grid(name);
        const std::vector<Row> rows = rows_from_lines(golden(), name);
        for (const Corruption& c : ferry_corruptions(name, w, rows)) {
            CAPTURE(c.label);
            const std::string line = p606aapi::golden_one("reader " + name + " " + c.label + " ");
            const I64 keep = w.ferry_limit;
            w.ferry_limit = c.ferry_limit;
            CHECK("reader " + name + " " + c.label + " " + p603_f::road_table_problem(w, c.rows) == line);
            w.ferry_limit = keep;
            ++seen;
        }
    }
    std::size_t want = 0;
    for (const std::string& l : golden_of("reader ferry-")) want += l.empty() ? 0U : 1U;
    CHECK(seen == want);
    CHECK(seen == 6U);
}

TEST_CASE("P6-06a 2.7: the port's ferry, crossing and width_at are the golden's `ferry` and `cell` lines") {
    for (const std::string& name : p606aapi::ferry_grid_names()) {
        CAPTURE(name);
        const p603_f::Inputs w = grid(name);
        const std::vector<Row> rows = rows_from_lines(golden(), name);
        const Index ix(w.grid, rows, w.N);
        for (const Row& r : rows) {
            const auto f = ix.ferry(r.id);
            std::string s = "ferry " + name + " r" + std::to_string(r.id) + " ";
            if (!f) {
                s += "-";
            } else {
                for (std::size_t k = 0; k < 4; ++k) s += (k ? " " : "") + xy((*f)[k], w.N);
            }
            CHECK(p606aapi::golden_one("ferry " + name + " r" + std::to_string(r.id) + " ") == s);
        }
        for (const std::string& l : golden_of("cell " + name + " ")) {
            const auto ws = words(l);
            const auto comma = ws[2].find(',');
            const I32 c = static_cast<I32>(std::stoll(ws[2].substr(comma + 1)) * w.N + std::stoll(ws[2].substr(0, comma)));
            CHECK(std::string(crossing_word(ix.crossing(c))) == ws[4]);
            CHECK(std::to_string(ix.width_at(c)) == ws[6]);
        }
    }
}

TEST_CASE("P6-06a 3.1, 3.3, 9: the marks port gives the golden's grid, reader and radius lines") {
    const auto grids = p605_f::parse_grids();
    std::vector<std::string> got = p605_f::grid_lines(grids, true);
    const auto rd = p605_f::reader_lines(grids, true);
    got.insert(got.end(), rd.begin(), rd.end());
    std::vector<std::string> want;
    for (const std::string& l : golden()) {
        const auto w = words(l);
        if (w.size() >= 2 && (w[0] == "grid" || (w[0] == "reader" && p605_f::is_p606a_grid(w[1])))) want.push_back(l);
    }
    REQUIRE(got.size() == want.size());
    for (std::size_t k = 0; k < got.size(); ++k) CHECK(got[k] == want[k]);
    const p605_f::Tuning t = p605_f::shipped_tuning(), s = p605_f::small_tuning();
    for (const std::string& l : golden_of("radius ")) {
        const auto w = words(l);
        const I64 v = std::stoll(w[2]);
        CHECK(std::stoll(w[4]) == p605_f::rad(t, w[1], v));
        if (w.size() > 6) CHECK(std::stoll(w[6]) == p605_f::rad(s, w[1], v));
    }
    p605_f::Tuning bad = t;
    bad["raid_base"] = 13;
    CHECK("marks_radii raid " + p605_f::marks_radii(bad) == p606aapi::golden_one("marks_radii raid "));
    bad["raid_base"] = 12;
    CHECK(p605_f::marks_radii(bad).empty());
}

TEST_CASE("P6-06a 4: the marks port gives the golden's stack lines (the youngest of a stack shown)") {
    const auto grids = p605_f::parse_grids();
    const p605_f::Grid* st = nullptr;
    for (const auto& g : grids) {
        if (g.name == "stack") st = &g;
    }
    REQUIRE(st != nullptr);
    const auto dd = p605_f::derive(st->w, st->t);
    REQUIRE(dd.fatal.empty());
    for (const std::string& l : golden_of("stack shown ")) {
        const auto w = words(l);
        const auto comma = w[2].find(',');
        const I64 x = std::stoll(w[2].substr(0, comma)), y = std::stoll(w[2].substr(comma + 1)), year = std::stoll(w[3]);
        const p605_f::Row* m = p605_f::shown_mark(dd.rows, x, y, st->w.region, st->w.N, year);
        CAPTURE(l);
        CHECK((m == nullptr ? std::string("-") : "m" + std::to_string((*m)[0])) == w[4]);
        if (m != nullptr) CHECK((year - (*m)[6] >= p605_f::OLD_RUIN_YEARS ? "half" : "full") == w[5]);
    }
    for (const std::string& l : golden_of("stack canvas ")) {
        const auto w = words(l);
        std::vector<p605_f::U8> rgb(p605_f::sz(3 * st->w.N * st->w.N), static_cast<p605_f::U8>(p605_f::LM_BASE));
        p605_f::draw_land_marks(rgb, st->w.N, st->w.N, 1, dd.rows, st->w.region, std::stoll(w[2]));
        CHECK(p605_f::sha(rgb) == w[3]);
    }
}

TEST_CASE("P6-06a 5: the identity golden holds detail and history lines for its three cases, none of the moving lines") {
    const auto lines = p606aapi::read_lines(p606aapi::identity_path());
    std::map<std::string, int> detail, history;
    for (const std::string& l : lines) {
        if (l.empty() || l[0] == '#') continue;
        const auto w = words(l);
        REQUIRE(w.size() >= 3);
        if (w[0] == "detail") {
            ++detail[w[1]];
            CHECK(w[2] != "file");
            CHECK(w[2] != "schema");
            CHECK_FALSE((w[2] == "table" && (w[3] == "meta" || w[3] == "land_mark")));
        } else {
            REQUIRE(w[0] == "history");
            ++history[w[1]];
        }
    }
    for (const std::string c : {"shipped-0-1024", "shipped-1-1024", "roads-sea-8-512"}) {
        CAPTURE(c);
        CHECK(detail[c] > 20);
        CHECK(history[c] == 2);
    }
}

TEST_CASE("P6-06a 5, invariant 4: the roads-sea world at 512 is the identity golden's but for the moving lines") {
    P606A_REQUIRE_INTEGRATED();
    const std::string path = p606aapi::generated(8, 512, p606aapi::sea_content(), "roads-sea-8-512");
    CHECK(p609a_identity::narrowed(identity_detail(path)) == p609a_identity::narrowed(identity_of("roads-sea-8-512")));   // P6-09a 20.2 step 9
    CHECK(p603api::index_problem(path).empty());
}

}  // TEST_SUITE

TEST_SUITE("ferries-slow" * doctest::skip()) {

TEST_CASE("P6-06a 7 FE2 (slow): seed 57 at 1024 with the ferry root stores the golden's road table, roads 7, 12, 20, 23 of trace 4") {
    P606A_REQUIRE_INTEGRATED();
    const std::string path = p606aapi::generated(57, 1024, p606aapi::ferry_content(), "ferry-57-1024");
    REQUIRE(p603api::index_problem(path).empty());
    const std::vector<Row> rows = p603api::index_rows(path);
    const auto want = p606aapi::golden_one("case ferry-57-1024 rows ");
    CHECK("case ferry-57-1024 rows " + std::to_string(rows.size()) + " " + p603_f::rows_hash(rows) == want);
    std::vector<int> fe;
    for (const Row& r : rows) {
        if (r.trace == p603_f::TRACE_FERRY) fe.push_back(static_cast<int>(r.id));
        if (r.kind == 1 || r.kind == 2) CHECK(r.trace != 0);
    }
    CHECK(fe == p606aapi::fe2_roads());
    for (const std::string& l : golden_of("case ferry-57-1024 ferry ")) {
        const auto w = words(l);
        const I64 id = std::stoll(w[3].substr(1));
        const auto f = p606aapi::index_ferry(path, id);
        REQUIRE(f.has_value());
        const I64 N = 1024;
        std::string s;
        for (std::size_t k = 0; k < 4; ++k) s += (k ? " " : "") + xy((*f)[k], N);
        CHECK(l.substr(l.size() - s.size()) == s);
    }
}

TEST_CASE("P6-06a 5 (slow): the shipped worlds of seeds 0 and 1 at 1024 hold no ferry and the golden's road table") {
    P606A_REQUIRE_INTEGRATED();
    for (const std::uint64_t seed : {0U, 1U}) {
        const std::string name = "shipped-" + std::to_string(seed) + "-1024";
        CAPTURE(name);
        const std::string path = p606aapi::generated(seed, 1024, p606aapi::shipped(), name);
        REQUIRE(p603api::index_problem(path).empty());
        CHECK(p609a_identity::narrowed(identity_detail(path)) == p609a_identity::narrowed(identity_of(name)));   // 5, invariant 4
        for (const Row& r : p603api::index_rows(path)) {
            CHECK(r.trace != p603_f::TRACE_FERRY);
            if (r.kind == 1 || r.kind == 2) CHECK(r.trace != 0);   // FE1
        }
    }
}

}  // TEST_SUITE
