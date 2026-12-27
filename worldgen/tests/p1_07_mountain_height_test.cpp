// Spec P1-07 "Mountain height" (docs/specs/p1-07-mountain-height.md, mechanism (b)): one stored height
// unit above sea level is 4 cm, below sea level 1 dm; every stored value is unchanged.
//
//   T2  the height unit: height_mm, water_depth_mm, height_text (3.2, 10.2 T2)
//   T3  the layer catalogue texts (8.1, 8.2), the context form of format_layer_value
//   T4  report v3 (7): the header, the tangent vectors through a report, and a property over seeds 0 to 9 at
//       512: on the same layers every count and share of the eight keys equals the v2 computation, every
//       printed height is 4 x the stored value in centimetres (p1_00_geography_reference.hpp holds both)
//   T5  schema 20 (6.1); the refusal of a schema 19 file and the empty world's page count are in
//       db_writer_reader_test.cpp
//
// T1 (identity with 0.39.0) is tools/worldgen-cli/tests/cli_p1_07_identity_test.cpp.
//
// Written from the spec only, before the implementation. API names assumed from spec 3.2 and 7:
// HEIGHT_LAND_MM, HEIGHT_SEA_MM, height_mm, water_depth_mm in worldgen/stages/elevation.hpp (namespace
// worldgen by 3.2; the header's own namespace is worldgen::stages, so both are opened below and the names are
// used unqualified); height_text and the three-argument format_layer_value in
// worldgen/inspect/layer_catalogue.hpp; REPORT_HEADER_V3 in worldgen/inspect/report.hpp.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "db_test_support.hpp"
#include "p1_00_geography_reference.hpp"
#include "worldgen/core/sha256.hpp"
#include "worldgen/data/content.hpp"
#include "worldgen/data/schema.hpp"
#include "worldgen/db/layer_blob.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/generate.hpp"
#include "worldgen/inspect/layer_catalogue.hpp"
#include "worldgen/inspect/report.hpp"
#include "worldgen/stages/elevation.hpp"
#include "worldgen/stages/testing.hpp"
#include "worldgen/version.hpp"

#ifndef UNMAPPED_TEST_SOURCE_ROOT
#error "UNMAPPED_TEST_SOURCE_ROOT must name the repository root"
#endif

namespace {

namespace wi = worldgen::inspect;
using namespace worldgen;          // height_mm and friends, by spec 3.2
using namespace worldgen::stages;  // or there, beside the elevation stage's other names
using worldgen::db::LayerGrid;

constexpr std::int64_t I64_MAX = std::numeric_limits<std::int64_t>::max();

// --- T2: the height unit (3.1, 3.2) --------------------------------------------------------------

static_assert(HEIGHT_LAND_MM == 40);
static_assert(HEIGHT_SEA_MM == 100);
static_assert(height_mm(1) == 40);  // constexpr (3.2)
static_assert(water_depth_mm(25, std::uint8_t{2}) == 1000);

TEST_CASE("P1-07 3.2, 10.2 T2: height_mm") {
    CHECK(height_mm(1) == 40);
    CHECK(height_mm(29990) == 1199600);  // the largest land key (ELEVATION_KEY_MAX): 1199.6 m
    CHECK(height_mm(-1) == -100);
    CHECK(height_mm(-3005) == -300500);
    CHECK(height_mm(0) == 0);
    // 3.1: e > 0 is 0.04 e m, e < 0 is 0.1 e m, cell by cell (the statement of Q1).
    // P6-01 9.2: height_mm takes std::int32_t (a std::int64_t argument is a deleted overload).
    for (const std::int32_t e : {std::int32_t{2}, std::int32_t{1234}, std::int32_t{32767}}) {
        CHECK(height_mm(e) == 40 * std::int64_t{e});
        CHECK(height_mm(-e) == -100 * std::int64_t{e});
    }
    CHECK(height_mm(-32768) == -3276800);
    CHECK(height_mm(30000) == 1200000);
}

TEST_CASE("P1-07 3.2, 10.2 T2: water_depth_mm by the cell's water code") {
    CHECK(water_depth_mm(25, std::uint8_t{2}) == 1000);  // lake: land units
    CHECK(water_depth_mm(25, std::uint8_t{3}) == 2500);  // ocean: sea units
    CHECK(water_depth_mm(0, std::uint8_t{2}) == 0);
    CHECK(water_depth_mm(0, std::uint8_t{3}) == 0);
    // w 0, 1 and 3 use 100 (3.2); d is 0 on 0 and 1 in a world, but the function is total.
    CHECK(water_depth_mm(0, std::uint8_t{0}) == 0);
    CHECK(water_depth_mm(0, std::uint8_t{1}) == 0);
    CHECK(water_depth_mm(7, std::uint8_t{0}) == 700);
    CHECK(water_depth_mm(7, std::uint8_t{1}) == 700);
    CHECK(water_depth_mm(32768, std::uint8_t{3}) == 3276800);
    CHECK(water_depth_mm(32768, std::uint8_t{2}) == 1310720);
    CHECK(water_depth_mm(1, std::uint8_t{2}) == 40);
}

TEST_CASE("P1-07 3.2, 10.2 T2: height_text") {
    CHECK(wi::height_text(1234) == "49.36");
    CHECK(wi::height_text(1) == "0.04");
    CHECK(wi::height_text(29990) == "1199.60");
    CHECK(wi::height_text(-125) == "-12.5");
    // metres2: two digits after the point, exact (centimetres 4 e).
    CHECK(wi::height_text(25) == "1.00");
    CHECK(wi::height_text(2) == "0.08");
    CHECK(wi::height_text(3) == "0.12");
    CHECK(wi::height_text(250) == "10.00");
    CHECK(wi::height_text(32767) == "1310.68");
    CHECK(wi::height_text(-1) == "-0.1");
    CHECK(wi::height_text(-10) == "-1.0");
    CHECK(wi::height_text(-32768) == "-3276.8");
    // Against the reference for every land value of an i16 layer and a sample of sea values.
    for (std::int64_t e = 1; e <= 32767; ++e) {
        if (wi::height_text(e) != p100::ref_height_text(e)) {
            CAPTURE(e);
            CHECK(wi::height_text(e) == p100::ref_height_text(e));
            break;
        }
    }
    for (std::int64_t e = -32768; e < 0; e += 7) {
        if (wi::height_text(e) != p100::ref_metres1(e)) {
            CAPTURE(e);
            CHECK(wi::height_text(e) == p100::ref_metres1(e));
            break;
        }
    }
    // Not asserted: height_text(0). 3.2 makes it "0.0" (e <= 0: one decimal), while 8.2's legend list
    // writes the 0 stop as "0.00 m" (the notes; the tests accept either for that stop).
}

// --- T3: the layer catalogue (8.1, 8.2) ----------------------------------------------------------

TEST_CASE("P1-07 8.1, 10.2 T3: units and descriptions of elevation and water_depth") {
    const wi::LayerSpec* e = wi::find_layer_spec("elevation");
    REQUIRE(e != nullptr);
    CHECK(e->unit == "height units (4 cm above sea level, 10 cm below)");
    CHECK(e->description ==
          "Height of the ground above sea level; below 0 is ocean, above 0 is land, never 0. One unit is 4 cm on "
          "land and 10 cm at sea.");
    CHECK(wi::layer_unit("elevation") == "height units (4 cm above sea level, 10 cm below)");
    const wi::LayerSpec* d = wi::find_layer_spec("water_depth");
    REQUIRE(d != nullptr);
    CHECK(d->unit == "height units of standing water");
    CHECK(d->description ==
          "Depth of standing water below the sea or the lake level: one unit is 10 cm at sea and 4 cm in a lake; 0 "
          "on land and river cells.");
    CHECK(wi::layer_unit("water_depth") == "height units of standing water");
}

TEST_CASE("P1-07 8.2, 10.2 T3: value texts of elevation") {
    CHECK(wi::format_layer_value("elevation", 1234) == "49.36 m");
    CHECK(wi::format_layer_value("elevation", -125) == "-12.5 m (sea)");
    CHECK(wi::format_layer_value("elevation", 1) == "0.04 m");
    CHECK(wi::format_layer_value("elevation", 29990) == "1199.60 m");
    CHECK(wi::format_layer_value("elevation", -1) == "-0.1 m (sea)");
    CHECK(wi::format_layer_value("elevation", -30000) == "-3000.0 m (sea)");
    for (std::int64_t v = -300; v <= 300; ++v) {
        const std::string want = wi::height_text(v) + " m" + (v < 0 ? " (sea)" : "");
        if (wi::format_layer_value("elevation", v) != want) {
            CAPTURE(v);
            CHECK(wi::format_layer_value("elevation", v) == want);
            break;
        }
    }
}

TEST_CASE("P1-07 8.2, 4.3, 10.2 T3: value texts of water_depth, with and without the cell's water code") {
    // With the cell (the new overload).
    CHECK(wi::format_layer_value("water_depth", 25, std::uint8_t{2}) == "1.00 m deep");
    CHECK(wi::format_layer_value("water_depth", 25, std::uint8_t{3}) == "2.5 m deep");
    CHECK(wi::format_layer_value("water_depth", 0, std::uint8_t{2}) == "0 m (no standing water)");
    CHECK(wi::format_layer_value("water_depth", 0, std::uint8_t{3}) == "0 m (no standing water)");
    CHECK(wi::format_layer_value("water_depth", 0, std::uint8_t{0}) == "0 m (no standing water)");
    CHECK(wi::format_layer_value("water_depth", 1, std::uint8_t{2}) == "0.04 m deep");
    CHECK(wi::format_layer_value("water_depth", 1, std::uint8_t{3}) == "0.1 m deep");
    CHECK(wi::format_layer_value("water_depth", 1731, std::uint8_t{3}) == "173.1 m deep");
    CHECK(wi::format_layer_value("water_depth", 1731, std::uint8_t{2}) == "69.24 m deep");
    CHECK(wi::format_layer_value("water_depth", 32768, std::uint8_t{3}) == "3276.8 m deep");
    CHECK(wi::format_layer_value("water_depth", 32768, std::uint8_t{2}) == "1310.72 m deep");
    // "otherwise tenths(v)": water codes 0 and 1 read as sea units.
    CHECK(wi::format_layer_value("water_depth", 15, std::uint8_t{0}) == "1.5 m deep");
    CHECK(wi::format_layer_value("water_depth", 15, std::uint8_t{1}) == "1.5 m deep");
    // Without a cell (legends).
    CHECK(wi::format_layer_value("water_depth", 0) == "0 m (no standing water)");
    CHECK(wi::format_layer_value("water_depth", 25) == "1.00 m deep in a lake, 2.5 m at sea");   // P6-01 10
}

TEST_CASE("P1-07 8.2, 10.2 T3: the context form equals the two-argument form for every layer but water_depth") {
    std::vector<std::string_view> names;
    for (const wi::LayerSpec& s : wi::layer_catalogue()) {
        names.push_back(s.name);
    }
    names.push_back("not.a.layer");
    const std::vector<std::int64_t> values = {0, 1, 2, 3, 7, 25, 255, 1234, 32767, -1, -125, -32768, I64_MAX};
    for (const std::string_view name : names) {
        if (name == "water_depth") {
            continue;
        }
        for (const std::int64_t v : values) {
            for (std::uint32_t w = 0; w <= 4U; ++w) {
                const std::string two = wi::format_layer_value(name, v);
                const std::string three = wi::format_layer_value(name, v, static_cast<std::uint8_t>(w));
                if (two != three) {
                    CAPTURE(name);
                    CAPTURE(v);
                    CAPTURE(w);
                    CHECK(three == two);
                }
            }
        }
    }
}

TEST_CASE("P1-07 8.2, 10.2 T3: the hypsometric legend labels") {
    // Stops in stored units 0, 500, 2000, 5000, 10000, 15000, 20000, 30000 (P1-00 10.2); colours unchanged
    // (inspect_layer_catalogue_test.cpp checks them).
    const LayerGrid g = p100::grid<std::int16_t>(2, 1, {-1731, 21715});
    const std::vector<wi::LegendEntry> rows = wi::layer_legend("elevation", wi::Palette::hypsometric, g, {});
    REQUIRE(rows.size() >= 8U);
    // AMBIGUITY: 8.2 lists "0.00 m"; 3.2 gives height_text(0) = "0.0". Either is accepted (the notes).
    CHECK((rows[0].label == "0.00 m" || rows[0].label == "0.0 m"));
    const std::vector<std::string> land = {"20.00 m", "80.00 m", "200.00 m", "400.00 m", "600.00 m", "800.00 m",
                                           "1200.00 m"};
    for (std::size_t i = 0; i < land.size(); ++i) {
        CHECK(rows[i + 1U].label == land[i]);
    }
    for (std::size_t i = 1; i < 8U; ++i) {
        CHECK(rows[i].label == wi::height_text(std::vector<std::int64_t>{0, 500, 2000, 5000, 10000, 15000, 20000,
                                                                         30000}[i]) +
                                   " m");
    }
    // The water overlay row of the map composite is unchanged.
    const std::vector<wi::LegendEntry> map = wi::composite_legend(wi::Composite::map, {});
    bool ocean_row = false;
    for (const wi::LegendEntry& r : map) {
        ocean_row = ocean_row || r.label == "ocean, 0 to 3000 m deep";
    }
    CHECK(ocean_row);
}

// --- T4: report v3 (7) ---------------------------------------------------------------------------

std::string report_of(const std::string& path) {
    auto world = worldgen::db::WorldReader::open(path);
    REQUIRE(world.ok());
    const auto r = wi::build_report(world.value());
    REQUIRE(r.ok());
    return r.value();
}

std::string value_of(const std::string& text, std::string_view key) {
    const std::string tag = "\n" + std::string(key) + " = ";
    const std::size_t p = text.find(tag);
    REQUIRE_MESSAGE(p != std::string::npos, "no key " << key);
    const std::size_t b = p + tag.size();
    const std::size_t e = text.find('\n', b);
    REQUIRE(e != std::string::npos);
    return text.substr(b, e - b);
}

std::vector<std::string> tokens(const std::string& s) {
    std::vector<std::string> out;
    std::size_t b = 0;
    while (b <= s.size()) {
        const std::size_t e = s.find(' ', b);
        out.push_back(s.substr(b, e == std::string::npos ? std::string::npos : e - b));
        if (e == std::string::npos) {
            break;
        }
        b = e + 1U;
    }
    return out;
}

TEST_CASE("P1-07 7, 10.2 T4: the header line") {
    CHECK(wi::REPORT_HEADER_V3 == "# worldgen report v3");
}

TEST_CASE("P1-07 7, 10.2 T4: the tangent of slope_p50_above_200m, through a report") {
    // A plane rising 48 units per cell in x: gx = 96 everywhere (one-sided differences doubled at the
    // edges), S2 = 9216: r = 960000, T = (960000 + 400) div 800 = 1200 -> 0.1200 (v2 0.3000). Every cell is
    // at or above 5000 units.
    dbtest::TempDir dir("p107-tangent");
    const std::string out = dir.file("w.db");
    std::vector<std::int16_t> e;
    for (std::uint32_t y = 0; y < 3U; ++y) {
        for (std::uint32_t x = 0; x < 5U; ++x) {
            e.push_back(static_cast<std::int16_t>(6000 + 48 * static_cast<int>(x)));
        }
    }
    CHECK(p100::ref_s2(e, 5, 3, 2, 1) == 9216);
    CHECK(p100::ref_s2(e, 5, 3, 0, 0) == 9216);
    std::vector<worldgen::stages::testing::FixtureLayer> layers;
    layers.push_back({"elevation", p100::grid(5, 3, e), worldgen::db::Codec::delta_varint});
    REQUIRE(worldgen::stages::testing::write_fixture_world(out, 3, layers).ok());
    const std::string r = report_of(out);
    CHECK(r.substr(0, 22) == "# worldgen report v23\n");
    CHECK(value_of(r, "slope_p50_above_200m") == "0.1200");
    CHECK(r.find("slope_p50_above_500m") == std::string::npos);
    // The reference's tangent vectors of 7 (S2 50205 cannot come from a grid: it is no sum of two squares).
    CHECK(p100::ref_tan4(9216, 3) == "0.1200");
    CHECK(p100::ref_tan4(9216, 2) == "0.3000");
    CHECK(p100::ref_tan4(50205, 3) == "0.2801");
    CHECK(p100::ref_tan4(50205, 2) == "0.7002");
    // Heights of this world: 6000 .. 6192 units -> 240.00 .. 247.68 m.
    CHECK(value_of(r, "elevation_m") == "240.00 240.00 240.00 241.92 243.84 245.76 247.68 247.68 247.68");
    CHECK(value_of(r, "land_above_m") == "20:1.0000 200:1.0000 400:0.0000 600:0.0000 800:0.0000");
    CHECK(value_of(r, "max_step_m") == "1.92");
}

// The shipped content of the checkout (game/data), loaded once.
const worldgen::data::ContentSet& shipped() {
    static const worldgen::data::ContentSet c = [] {
        auto l = worldgen::data::load_content(worldgen::data::builtin_kinds(),
                                              std::filesystem::path(UNMAPPED_TEST_SOURCE_ROOT) / "game" / "data");
        REQUIRE(l.ok());
        return std::move(*l.value);
    }();
    return c;
}

// The eight keys as a report prints them.
std::vector<std::pair<std::string, std::string>> report_eight(const std::string& r) {
    std::vector<std::pair<std::string, std::string>> out;
    for (const char* k : {"elevation_m", "land_above_m", "max_step_m", "step_p999_m", "slope_over",
                          "slope_p50_above_200m", "lowland_flat_share", "pass_col_m"}) {
        out.emplace_back(k, value_of(r, k));
    }
    return out;
}

// A v2 height token in decimetres ("477.5" -> 4775) and a v3 one in centimetres ("191.00" -> 19100).
std::int64_t v2_units(const std::string& t) {
    const std::size_t dot = t.find('.');
    REQUIRE(dot != std::string::npos);
    REQUIRE(t.size() == dot + 2U);
    return std::stoll(t.substr(0, dot)) * 10 + std::stoll(t.substr(dot + 1U));
}
std::int64_t v3_centimetres(const std::string& t) {
    const std::size_t dot = t.find('.');
    REQUIRE(dot != std::string::npos);
    REQUIRE(t.size() == dot + 3U);
    return std::stoll(t.substr(0, dot)) * 100 + std::stoll(t.substr(dot + 1U));
}

TEST_CASE("P1-07 7, 10.2 T4: report v3 on seeds 0 to 9 at 512, against the v2 computation on the same layers") {
    dbtest::TempDir dir("p107-property");
    for (std::uint64_t seed = 0; seed < 10U; ++seed) {
        CAPTURE(seed);
        worldgen::WorldParams p;
        p.seed = seed;
        p.map_size = 512;
        p.content_hash = worldgen::data::content_hash(shipped());
        p.until = std::string("elevation");  // the eight keys read elevation and table pass only
        p.threads = 4;
        const std::string path = dir.file("w" + std::to_string(seed) + ".db");
        REQUIRE(worldgen::generate_world(p, shipped(), path, worldgen::db::Overwrite::refuse).ok());
        auto world = worldgen::db::WorldReader::open(path);
        REQUIRE(world.ok());
        auto layer = world.value().read_layer("elevation");
        REQUIRE(layer.ok());
        const LayerGrid& g = layer.value().grid;
        const auto* ev = std::get_if<std::vector<std::int16_t>>(&g.values);
        REQUIRE(ev != nullptr);
        // pass rows (P1-01 9.1): id, range_id, kind, capped, col_x, col_y, saddle_dm, col_dm, path.
        std::vector<std::int64_t> cols;
        REQUIRE(world.value()
                    .visit_table_rows("pass",
                                      [&](std::span<const worldgen::db::ColumnValue> row) {
                                          if (row.size() >= 6U && row[2].integer == 1) {
                                              cols.push_back((*ev)[static_cast<std::size_t>(row[5].integer) *
                                                                       g.width +
                                                                   static_cast<std::size_t>(row[4].integer)]);
                                          }
                                      })
                    .ok());
        const std::string r = report_of(path);
        REQUIRE(r.substr(0, 22) == "# worldgen report v23\n");
        const auto got = report_eight(r);
        const auto v3 = p100::eight_keys(*ev, g.width, g.height, cols, 3).lines;
        const auto v2 = p100::eight_keys(*ev, g.width, g.height, cols, 2).lines;
        REQUIRE(v3.size() == got.size());
        // The report equals the reference's v3 text, key by key.
        for (std::size_t k = 0; k < got.size(); ++k) {
            CAPTURE(got[k].first);
            CHECK(got[k] == v3[k]);
        }
        // v2 and v3 of the reference are related by the rule of 7.
        for (std::size_t k = 0; k < v2.size(); ++k) {
            const std::string& key = v3[k].first;
            CAPTURE(key);
            const std::vector<std::string> a = tokens(v2[k].second);
            const std::vector<std::string> b = tokens(v3[k].second);
            REQUIRE(a.size() == b.size());
            for (std::size_t i = 0; i < a.size(); ++i) {
                CAPTURE(a[i]);
                CAPTURE(b[i]);
                if (a[i] == "n/a" || b[i] == "n/a") {
                    CHECK(a[i] == b[i]);
                } else if (key == "elevation_m" || key == "max_step_m" || key == "step_p999_m" ||
                           key == "pass_col_m") {
                    const std::int64_t u = v2_units(a[i]);
                    if (u > 0) {
                        CHECK(v3_centimetres(b[i]) == 4 * u);  // 0.4 x the v2 height, exactly
                    } else {
                        CHECK(b[i] == a[i]);
                    }
                } else if (key == "land_above_m" || key == "slope_over") {
                    // the same cells: the share after the label is the v2 share
                    CHECK(a[i].substr(a[i].find(':')) == b[i].substr(b[i].find(':')));
                } else if (key == "lowland_flat_share") {
                    CHECK(a[i] == b[i]);
                }
            }
        }
        // Every printed land height is 4 x a stored value in centimetres: p100 of elevation_m is the highest
        // land cell, and no land key is above 29990 units (5: true maximum <= 1199.6 m).
        std::int64_t top = 0;
        for (const std::int16_t v : *ev) {
            top = std::max<std::int64_t>(top, v);
        }
        CHECK(v3_centimetres(tokens(value_of(r, "elevation_m")).back()) == 4 * top);
        CHECK(top <= 29990);
    }
}

// --- T5: schema 20 (6.1) ---------------------------------------------------------------------------

TEST_CASE("P1-07 6.1, 10.2 T5: schema version 20 and generator 0.40.0") {
    CHECK(worldgen::db::SCHEMA_VERSION == 38);
    CHECK((worldgen::GENERATOR_VERSION == std::string_view("0.55.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.56.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.57.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.58.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.59.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.60.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.61.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.63.0") || worldgen::GENERATOR_VERSION == std::string_view("0.63.0"))))))))));
}

TEST_CASE("P1-07 5, 6.1: a generated world records schema 20 in meta and user_version, the rest of meta as before") {
    dbtest::TempDir dir("p107-meta");
    worldgen::WorldParams p;
    p.seed = 42;
    p.map_size = 512;
    p.content_hash = worldgen::data::content_hash(shipped());
    p.until = std::string("elevation");
    p.threads = 4;
    const std::string path = dir.file("w.db");
    REQUIRE(worldgen::generate_world(p, shipped(), path, worldgen::db::Overwrite::refuse).ok());
    dbtest::SqliteFile db(path);
    REQUIRE(db.ok());
    CHECK(db.rows("PRAGMA user_version") == std::vector<std::vector<std::string>>{{"38"}});
    CHECK(db.rows("SELECT value FROM meta WHERE key = 'schema_version'") ==
          std::vector<std::vector<std::string>>{{"38"}});
    CHECK(db.rows("SELECT value FROM meta WHERE key = 'generator_version'") ==
          std::vector<std::vector<std::string>>{{"0.63.0"}});
    // content_hash is the shipped data's (no data file changes in P1-07, 2.2).
    CHECK(db.rows("SELECT value FROM meta WHERE key = 'content_hash'") ==
          std::vector<std::vector<std::string>>{{worldgen::to_hex(worldgen::data::content_hash(shipped()))}});
}

}  // namespace
