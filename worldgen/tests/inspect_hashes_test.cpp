// File and logical hashes (spec P0-04 sections 8 and 12.5) and raw row
// access of the reader (P0-02 amendment 10), with the amendments of P0-04
// section 14. Every expected logical hash is built here by hand from the
// encodings of section 8 (p0_04_reference.hpp).

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <limits>
#include <ostream>
#include <string>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

#include "db_test_support.hpp"
#include "p0_04_reference.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/core/sha256.hpp"
#include "worldgen/db/layer_blob.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/db/testing.hpp"
#include "worldgen/generate.hpp"
#include "worldgen/inspect/hashes.hpp"
#include "worldgen/stages/testing.hpp"

namespace {

using worldgen::FatalError;
using worldgen::to_hex;
using worldgen::db::Codec;
using worldgen::db::ColumnValue;
using worldgen::db::ErrorCode;
using worldgen::db::Overwrite;
using worldgen::db::ValueType;
using worldgen::db::WorldReader;
using worldgen::inspect::detail_hashes;
using worldgen::inspect::layer_hash;

WorldReader open_world(const std::string& path) {
    auto r = WorldReader::open(path);
    INFO("open: ", r.ok() ? std::string() : r.error().message);
    REQUIRE(r.ok());
    return std::move(r).value();
}

worldgen::WorldParams params_for(std::uint64_t seed, bool pattern) {
    worldgen::WorldParams p;
    p.seed = seed;
    p.content_hash = worldgen::sha256(std::string_view{});
    p.test_pattern = pattern;
    if (!pattern) {
        p.until = std::string("none");  // the P0 empty world (P1-00 10.1)
    }
    return p;
}

ColumnValue text(std::string_view s) { return {ValueType::text, 0, std::string(s)}; }
ColumnValue integer(std::int64_t v) { return {ValueType::integer, v, {}}; }
ColumnValue null_value() { return {ValueType::null, 0, {}}; }
ColumnValue blob(const std::vector<std::uint8_t>& b) { return {ValueType::blob, 0, std::string(b.begin(), b.end())}; }

// layer_hash by hand for any element type.
template <class T>
worldgen::Sha256Digest hand_layer_hash(std::uint32_t w, std::uint32_t h, std::uint8_t code, const std::vector<T>& v) {
    p004::Encoder e;
    e.u32(w);
    e.u32(h);
    e.u8(code);
    for (const T x : v) {
        auto u = static_cast<std::uint64_t>(static_cast<std::make_unsigned_t<T>>(x));
        for (std::size_t i = 0; i < sizeof(T); ++i) {
            e.u8(static_cast<std::uint8_t>(u >> (8 * i)));
        }
    }
    return e.digest();
}

}  // namespace

TEST_CASE("hashes 8: hash_file is SHA-256 of the bytes") {
    dbtest::TempDir dir("p004-hash-file");
    const std::string world = dir.file("w.db");
    REQUIRE(worldgen::generate_world(params_for(0, false), world, Overwrite::refuse).ok());
    const auto h = worldgen::inspect::hash_file(world);
    REQUIRE(h.ok());
    CHECK(to_hex(h.value()) == dbtest::file_sha256(world));
    dbtest::write_file(dir.file("abc"), {'a', 'b', 'c'});
    CHECK(to_hex(worldgen::inspect::hash_file(dir.file("abc")).value()) ==
          "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    dbtest::write_file(dir.file("empty"), {});
    CHECK(to_hex(worldgen::inspect::hash_file(dir.file("empty")).value()) == p004::EMPTY_CONTENT_HASH);
    // Larger than any plausible read buffer, not a multiple of 64.
    std::vector<std::uint8_t> big(1000003);
    for (std::size_t i = 0; i < big.size(); ++i) {
        big[i] = static_cast<std::uint8_t>(i * 31 + 7);
    }
    dbtest::write_file(dir.file("big"), big);
    CHECK(to_hex(worldgen::inspect::hash_file(dir.file("big")).value()) == worldgen::sha256_hex(big));

    const auto missing = worldgen::inspect::hash_file(dir.file("missing"));
    REQUIRE(!missing.ok());
    CHECK(missing.code() == ErrorCode::file_unreadable);
    const auto directory = worldgen::inspect::hash_file(worldgen::db::path_to_utf8(dir.path()));
    REQUIRE(!directory.ok());
    CHECK(directory.code() == ErrorCode::file_unreadable);
}

TEST_CASE("hashes 8: layer_hash by hand, every element type") {
    using p004::grid_of;
    const std::vector<std::uint8_t> u8v = {0, 1, 255};
    CHECK(layer_hash(grid_of(3, 1, u8v)) == hand_layer_hash<std::uint8_t>(3, 1, 1, u8v));
    const std::vector<std::int8_t> i8v = {-128, 0, 127, -1};
    CHECK(layer_hash(grid_of(2, 2, i8v)) == hand_layer_hash<std::int8_t>(2, 2, 2, i8v));
    const std::vector<std::uint16_t> u16v = {0x1234, 0xFFFF};
    CHECK(layer_hash(grid_of(1, 2, u16v)) == hand_layer_hash<std::uint16_t>(1, 2, 3, u16v));
    const std::vector<std::int16_t> i16v = {-32767, 0, 32767};
    CHECK(layer_hash(grid_of(3, 1, i16v)) == hand_layer_hash<std::int16_t>(3, 1, 4, i16v));
    CHECK(layer_hash(grid_of(3, 1, i16v)) == p004::layer_hash_i16(3, 1, i16v));
    const std::vector<std::uint32_t> u32v = {0xDEADBEEF};
    CHECK(layer_hash(grid_of(1, 1, u32v)) == hand_layer_hash<std::uint32_t>(1, 1, 5, u32v));
    const std::vector<std::int32_t> i32v = {std::numeric_limits<std::int32_t>::min(), 5};
    CHECK(layer_hash(grid_of(2, 1, i32v)) == hand_layer_hash<std::int32_t>(2, 1, 6, i32v));
    const std::vector<std::uint64_t> u64v = {0x0102030405060708ULL};
    CHECK(layer_hash(grid_of(1, 1, u64v)) == hand_layer_hash<std::uint64_t>(1, 1, 7, u64v));
    const std::vector<std::int64_t> i64v = {std::numeric_limits<std::int64_t>::min(), -2};
    CHECK(layer_hash(grid_of(1, 2, i64v)) == hand_layer_hash<std::int64_t>(1, 2, 8, i64v));
    // The exact bytes of a tiny layer, written out: width 2, height 1, u16,
    // values 0x1234, 0x00FF.
    const std::vector<std::uint8_t> bytes = {2, 0, 0, 0, 1, 0, 0, 0, 3, 0x34, 0x12, 0xFF, 0x00};
    CHECK(layer_hash(grid_of<std::uint16_t>(2, 1, {0x1234, 0x00FF})) == worldgen::sha256(bytes));
    // Width and height are part of the hash.
    CHECK(layer_hash(grid_of<std::uint8_t>(2, 1, {1, 2})) != layer_hash(grid_of<std::uint8_t>(1, 2, {1, 2})));
    CHECK_THROWS_AS((void)layer_hash(grid_of<std::uint8_t>(2, 2, {1})), FatalError);
}

TEST_CASE("hashes 8, 12.5: detail hashes of the empty world") {
    dbtest::TempDir dir("p004-detail-empty");
    const std::string out = dir.file("w.db");
    REQUIRE(worldgen::generate_world(params_for(0, false), out, Overwrite::refuse).ok());
    const WorldReader w = open_world(out);
    const auto d = detail_hashes(w);
    REQUIRE(d.ok());
    CHECK(d.value().schema == p004::p0_schema_hash());
    // Schema 7: twenty-six tables in ascending name; all but layer and meta
    // empty (the meta hash built by hand over the seventeen known rows, 12.5).
    const auto want = p004::empty_world_tables(p004::layer_table_hash({}), p004::meta_table_hash(p004::meta_rows(0)));
    REQUIRE(d.value().tables.size() == want.size());
    for (std::size_t k = 0; k < want.size(); ++k) {
        CAPTURE(want[k].first);
        CHECK(d.value().tables[k].name == want[k].first);
        CHECK(d.value().tables[k].digest == want[k].second);
    }
    CHECK(d.value().layers.empty());

    // The --detail text.
    const auto file = worldgen::inspect::hash_file(out);
    REQUIRE(file.ok());
    std::string expected = "file " + to_hex(file.value()) + "\nschema " + to_hex(p004::p0_schema_hash()) + "\n";
    for (const auto& [name, digest] : want) {
        expected += "table " + name + " " + to_hex(digest) + "\n";
    }
    CHECK(worldgen::inspect::format_detail(file.value(), d.value()) == expected);
}

TEST_CASE("hashes 8: table meta by hand for other meta contents") {
    dbtest::TempDir dir("p004-detail-meta");
    const worldgen::PhraseSeed ps = worldgen::seed_from_phrase("\xC3\x9Cnmapped W\xC3\xB6rld");
    REQUIRE(ps.ok());
    CHECK(ps.phrase == "nmapped w rld");  // scrubbed (P0-01 7.3)
    worldgen::WorldParams p = params_for(ps.seed, true);
    p.seed_phrase = ps.phrase;
    p.map_size = 512;
    const std::string out = dir.file("w.db");
    REQUIRE(worldgen::generate_world(p, out, Overwrite::refuse).ok());
    const auto d = detail_hashes(open_world(out));
    REQUIRE(d.ok());
    REQUIRE(d.value().tables.size() == 88)   /* P6-09 17.1: nine structure tables */   /* P6-08d 11: five sky tables */;   // P6-08 16: plan_kit, plan_part, site_plan;   // P6-06 8.1: spellbook;   // P6-04a 12.1: dungeon_prize;   // P6-05 9.1: land_mark;   // P6-04 12.1: four tables;   // P6-03 13.1: road;   // schema 18: guild_kind (FA-03 12.1);  // schema 15: 37 tables (P5-03 16.1)
    CHECK(d.value().tables[45].digest ==
          p004::meta_table_hash(p004::meta_rows(ps.seed, ps.phrase, "test_pattern", "512")));
    CHECK(d.value().tables[48].digest == p004::pass_table_hash({}));
}

TEST_CASE("hashes 8, 12.5: detail hashes of a test-pattern world") {
    dbtest::TempDir dir("p004-detail-pattern");
    const std::string out = dir.file("w.db");
    REQUIRE(worldgen::generate_world(params_for(0, true), out, Overwrite::refuse).ok());
    const auto d = detail_hashes(open_world(out));
    REQUIRE(d.ok());
    const auto ramp = p004::ramp_cells();
    const auto hash = p004::hash_cells(0);
    const auto noise = p004::noise_cells(0);
    CHECK(d.value().schema == p004::p0_schema_hash());
    const std::vector<p004::LayerRow> rows = {
        {1, "test.ramp", 256, 256, "u8", worldgen::db::encode_layer_blob(p004::grid_of(256, 256, ramp))},
        {2, "test.hash", 256, 256, "u8", worldgen::db::encode_layer_blob(p004::grid_of(256, 256, hash))},
        {3, "test.noise", 256, 256, "i16", worldgen::db::encode_layer_blob(p004::grid_of(256, 256, noise))},
    };
    REQUIRE(d.value().tables.size() == 88)   /* P6-09 17.1: nine structure tables */   /* P6-08d 11: five sky tables */;   // P6-06 8.1: spellbook;   // P6-04a 12.1: dungeon_prize;   // P6-05 9.1: land_mark;   // P6-04 12.1: four tables;   // P6-03 13.1: road;   // schema 18: guild_kind (FA-03 12.1);  // schema 15: 37 tables (P5-03 16.1)
    CHECK(d.value().tables[32].digest == p004::layer_table_hash(rows));
    CHECK(d.value().tables[48].name == "pass");
    CHECK(d.value().tables[48].digest == p004::pass_table_hash({}));  // a test-pattern world: empty
    CHECK(d.value().tables[45].digest == p004::meta_table_hash(p004::meta_rows(0, "", "test_pattern")));
    REQUIRE(d.value().layers.size() == 3);
    CHECK(d.value().layers[0].name == "test.ramp");
    CHECK(d.value().layers[0].digest == p004::layer_hash_u8(256, 256, ramp));
    CHECK(d.value().layers[1].name == "test.hash");
    CHECK(d.value().layers[1].digest == p004::layer_hash_u8(256, 256, hash));
    CHECK(d.value().layers[2].name == "test.noise");
    CHECK(d.value().layers[2].digest == p004::layer_hash_i16(256, 256, noise));
    std::string listing;
    for (const auto& l : d.value().layers) {
        listing += "layer " + l.name + " " + to_hex(l.digest) + "\n";
    }
    MESSAGE("seed-0 test-pattern layer hashes:\n", listing);
}

TEST_CASE("hashes 8, 12.5: the layer hash is codec-independent") {
    dbtest::TempDir dir("p004-detail-codec");
    using worldgen::stages::testing::FixtureLayer;
    std::vector<std::int32_t> cells(11 * 3);
    for (std::size_t i = 0; i < cells.size(); ++i) {
        cells[i] = static_cast<std::int32_t>(i * i * 7919) - 50000;
    }
    std::vector<FixtureLayer> layers;
    layers.push_back({"test.raw", p004::grid_of(11, 3, cells), Codec::raw});
    layers.push_back({"test.varint", p004::grid_of(11, 3, cells), Codec::delta_varint});
    const std::string out = dir.file("w.db");
    REQUIRE(worldgen::stages::testing::write_fixture_world(out, 0, layers).ok());
    const WorldReader w = open_world(out);
    const auto list = w.layers();
    REQUIRE(list.ok());
    REQUIRE(list.value().size() == 2);
    CHECK(list.value()[0].codec == Codec::raw);
    CHECK(list.value()[1].codec == Codec::delta_varint);
    CHECK(list.value()[0].encoded_size != list.value()[1].encoded_size);
    const auto d = detail_hashes(w);
    REQUIRE(d.ok());
    REQUIRE(d.value().layers.size() == 2);
    CHECK(d.value().layers[0].digest == d.value().layers[1].digest);
    CHECK(d.value().layers[0].digest == hand_layer_hash<std::int32_t>(11, 3, 6, cells));
}

TEST_CASE("hashes 8: is_sha256_hex") {
    const std::string lower(p004::EMPTY_CONTENT_HASH);
    std::string upper = lower;
    for (char& c : upper) {
        if (c >= 'a' && c <= 'f') {
            c = static_cast<char>(c - 'a' + 'A');
        }
    }
    CHECK(worldgen::inspect::is_sha256_hex(lower));
    CHECK(worldgen::inspect::is_sha256_hex(upper));
    CHECK(worldgen::inspect::is_sha256_hex(std::string(64, '0')));
    CHECK(!worldgen::inspect::is_sha256_hex(""));
    CHECK(!worldgen::inspect::is_sha256_hex(lower.substr(1)));
    CHECK(!worldgen::inspect::is_sha256_hex(lower + "0"));
    CHECK(!worldgen::inspect::is_sha256_hex("g" + lower.substr(1)));
    CHECK(!worldgen::inspect::is_sha256_hex(" " + lower.substr(1)));
    CHECK(!worldgen::inspect::is_sha256_hex(lower.substr(0, 63) + "\n"));
}

TEST_CASE("hashes 8: REAL values and tables without a primary key are errors") {
    dbtest::TempDir dir("p004-detail-errors");
    const std::string out = dir.file("w.db");
    REQUIRE(worldgen::generate_world(params_for(0, false), out, Overwrite::refuse).ok());
    SUBCASE("REAL") {
        REQUIRE(worldgen::db::testing::execute_on_file(
                    out, "CREATE TABLE extra (id INTEGER PRIMARY KEY, v ANY) STRICT; INSERT INTO extra VALUES (1, 2), "
                         "(2, 0.5)")
                    .ok());
        const WorldReader w = open_world(out);
        const auto d = detail_hashes(w);
        REQUIRE(!d.ok());
        CHECK(d.code() == ErrorCode::real_value);
        const auto rows = w.table_rows("extra");
        REQUIRE(!rows.ok());
        CHECK(rows.code() == ErrorCode::real_value);
        // Rows before the REAL are visited first (reader.hpp).
        int visited = 0;
        const auto st = w.visit_table_rows("extra", [&](std::span<const ColumnValue>) { ++visited; });
        CHECK(!st.ok());
        CHECK(visited == 1);
    }
    SUBCASE("no primary key") {
        REQUIRE(worldgen::db::testing::execute_on_file(out, "CREATE TABLE extra (v INTEGER NOT NULL) STRICT").ok());
        const WorldReader w = open_world(out);
        const auto d = detail_hashes(w);
        REQUIRE(!d.ok());
        CHECK(d.code() == ErrorCode::no_primary_key);
        const auto pk = w.primary_key_columns("extra");
        REQUIRE(!pk.ok());
        CHECK(pk.code() == ErrorCode::no_primary_key);
    }
    SUBCASE("sqlite_* tables (sqlite_stat1 from ANALYZE) are excluded") {
        REQUIRE(worldgen::db::testing::execute_on_file(out, "ANALYZE").ok());
        const auto d = detail_hashes(open_world(out));
        REQUIRE(d.ok());
        const std::vector<std::string> names = {"age", "artifact", "artifact_holding", "artifact_kind", "beast", "beast_population", "biome", "book", "chronicle", "civilization", "climate", "creature_kind", "creature_place", "creature_rule", "culture", "derived_site", "dungeon", "dungeon_prize", "event", "event_cause", "event_kind", "event_kind_role", "event_kind_value", "event_participant", "event_site", "event_value", "faction", "figure", "god", "guild_kind", "land_mark", "land_mood", "layer", "matter", "matter_actor", "matter_dungeon", "matter_ending", "matter_event", "matter_hook", "matter_key", "matter_kind", "matter_link", "matter_place", "matter_rumour", "matter_side", "meta", "monster", "monster_kind", "pass", "phase", "plan_kit", "plan_part", "quest_hook", "quest_hook_param", "quest_template", "quest_template_param", "race", "race_biome", "race_relation", "region", "region_biome", "region_border", "region_control", "region_name", "relation", "road", "rock_district", "settlement", "settlement_census", "settlement_race", "site", "site_layout", "site_plan", "sky_constellation", "sky_day", "sky_line", "sky_star", "sky_tide", "spellbook", "structure", "structure_digger", "structure_item", "structure_kit", "structure_level", "structure_link", "structure_room", "structure_site", "structure_style"};
        REQUIRE(d.value().tables.size() == names.size());
        for (std::size_t k = 0; k < names.size(); ++k) {
            CHECK(d.value().tables[k].name == names[k]);
        }
    }
    SUBCASE("corrupt layer") {
        worldgen::db::WorldWriter writer;
        dbtest::set_standard_meta(writer, 0);
        {
            worldgen::db::StageWriter s = writer.begin_stage("broken");
            const std::vector<std::uint8_t> junk = {9, 9, 9, 9};
            worldgen::db::testing::WriterAccess::insert_layer_row(s, 1, "test.junk", 1, 1, "u8", junk);
            s.commit();
        }
        const std::string bad = dir.file("bad.db");
        REQUIRE(writer.finalize(bad, Overwrite::refuse).ok());
        const auto d = detail_hashes(open_world(bad));
        REQUIRE(!d.ok());
        CHECK(d.code() == ErrorCode::corrupt_layer);
    }
}

TEST_CASE("reader raw rows (P0-02 amendment 10): tables, columns, keys, rows") {
    dbtest::TempDir dir("p004-raw-rows");
    const std::string out = dir.file("w.db");
    REQUIRE(worldgen::generate_world(params_for(0, true), out, Overwrite::refuse).ok());
    const WorldReader w = open_world(out);

    const auto tables = w.tables();
    REQUIRE(tables.ok());
    REQUIRE(tables.value().size() == 88)   /* P6-09 17.1: nine structure tables */   /* P6-08d 11: five sky tables */;   // P6-08a 13.1: four tables;   // P6-06 8.1: spellbook;   // P6-04a 12.1: dungeon_prize;   // P6-05 9.1: land_mark;   // P6-04 12.1: four tables;   // schema 18;  // schema 10 (P5-03 16.1)
    CHECK(tables.value()[0].name == "age");
    CHECK(tables.value()[0].row_count == 0U);
    CHECK(tables.value()[6].name == "biome");
    CHECK(tables.value()[6].row_count == 0U);
    CHECK(tables.value()[10].name == "climate");
    CHECK(tables.value()[10].row_count == 0U);
    CHECK(tables.value()[32].name == "layer");   // P6-05: land_mark before it;   // schema 18: guild_kind before it
    CHECK(tables.value()[32].row_count == 3U);
    CHECK(tables.value()[45].name == "meta");
    CHECK(tables.value()[45].row_count == 17U);
    CHECK(tables.value()[48].name == "pass");
    CHECK(tables.value()[48].row_count == 0U);

    CHECK(w.table_columns("meta").value() == std::vector<std::string>{"key", "value"});
    CHECK(w.table_columns("layer").value() ==
          std::vector<std::string>{"id", "name", "width", "height", "format", "data"});
    CHECK(w.primary_key_columns("meta").value() == std::vector<std::string>{"key"});
    CHECK(w.primary_key_columns("layer").value() == std::vector<std::string>{"id"});
    for (const char* missing : {"nope", "Meta", "META"}) {
        CAPTURE(std::string_view(missing));
        const auto r = w.table_columns(missing);
        REQUIRE(!r.ok());
        CHECK(r.code() == ErrorCode::table_not_found);
        CHECK(w.table_rows(missing).code() == ErrorCode::table_not_found);
    }

    const auto meta = w.table_rows("meta");
    REQUIRE(meta.ok());
    const p004::MetaRows expected = p004::meta_rows(0, "", "test_pattern");
    REQUIRE(meta.value().size() == expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        CHECK(meta.value()[i] == std::vector<ColumnValue>{text(expected[i].first), text(expected[i].second)});
    }

    const auto layer = w.table_rows("layer");
    REQUIRE(layer.ok());
    REQUIRE(layer.value().size() == 3);
    const std::vector<ColumnValue> first = {integer(1),   text("test.ramp"), integer(256), integer(256), text("u8"),
                                            blob(worldgen::db::encode_layer_blob(
                                                p004::grid_of(256, 256, p004::ramp_cells())))};
    CHECK(layer.value()[0] == first);
    CHECK(layer.value()[2][4] == text("i16"));

    const auto schema = w.schema_rows();
    REQUIRE(schema.ok());
    const std::vector<std::vector<ColumnValue>> expected_schema = {
        {text("index"), text("sqlite_autoindex_artifact_kind_1"), text("artifact_kind"), null_value()},   // P5-11 9
        {text("index"), text("sqlite_autoindex_beast_1"), text("beast"), null_value()},   // P5-02 11.1
        {text("index"), text("sqlite_autoindex_biome_1"), text("biome"), null_value()},
        {text("index"), text("sqlite_autoindex_creature_kind_1"), text("creature_kind"), null_value()},   // P6-08a 13.1
        {text("index"), text("sqlite_autoindex_culture_1"), text("culture"), null_value()},
        {text("index"), text("sqlite_autoindex_event_kind_1"), text("event_kind"), null_value()},
        {text("index"), text("sqlite_autoindex_guild_kind_1"), text("guild_kind"), null_value()},   // FA-03 12.1
        {text("index"), text("sqlite_autoindex_layer_1"), text("layer"), null_value()},
        {text("index"), text("sqlite_autoindex_matter_kind_1"), text("matter_kind"), null_value()},   // P6-09b
        {text("index"), text("sqlite_autoindex_monster_kind_1"), text("monster_kind"), null_value()},
        {text("index"), text("sqlite_autoindex_plan_kit_1"), text("plan_kit"), null_value()},   // P6-08 16
        {text("index"), text("sqlite_autoindex_quest_template_1"), text("quest_template"), null_value()},   // P6-07 9.1
        {text("index"), text("sqlite_autoindex_race_1"), text("race"), null_value()},
        {text("index"), text("sqlite_autoindex_structure_kit_1"), text("structure_kit"), null_value()},   // P6-09 17.1
        {text("index"), text("sqlite_autoindex_structure_style_1"), text("structure_style"), null_value()},
        {text("table"), text("age"), text("age"), text(p004::DDL_AGE)},
        {text("table"), text("artifact"), text("artifact"), text(p004::DDL_ARTIFACT)},   // P5-11 9
        {text("table"), text("artifact_holding"), text("artifact_holding"), text(p004::DDL_ARTIFACT_HOLDING)},
        {text("table"), text("artifact_kind"), text("artifact_kind"), text(p004::DDL_ARTIFACT_KIND)},
        {text("table"), text("beast"), text("beast"), text(p004::DDL_BEAST)},   // P5-02 11.1
        {text("table"), text("beast_population"), text("beast_population"), text(p004::DDL_BEAST_POPULATION)},
        {text("table"), text("biome"), text("biome"), text(p004::DDL_BIOME)},
        {text("table"), text("book"), text("book"), text(p004::DDL_BOOK)},   // P5-06 9.3
        {text("table"), text("chronicle"), text("chronicle"), text(p004::DDL_CHRONICLE)},   // P6-07 9.1
        {text("table"), text("civilization"), text("civilization"), text(p004::DDL_CIVILIZATION)},
        {text("table"), text("climate"), text("climate"), text(p004::DDL_CLIMATE)},
        {text("table"), text("creature_kind"), text("creature_kind"), text(p004::DDL_CREATURE_KIND)},   // P6-08a 13.1
        {text("table"), text("creature_place"), text("creature_place"), text(p004::DDL_CREATURE_PLACE)},
        {text("table"), text("creature_rule"), text("creature_rule"), text(p004::DDL_CREATURE_RULE)},
        {text("table"), text("culture"), text("culture"), text(p004::DDL_CULTURE)},
        {text("table"), text("derived_site"), text("derived_site"), text(p004::DDL_DERIVED_SITE)},   // P6-04 12.1
        {text("table"), text("dungeon"), text("dungeon"), text(p004::DDL_DUNGEON)},   // P6-04 12.1
        {text("table"), text("dungeon_prize"), text("dungeon_prize"), text(p004::DDL_DUNGEON_PRIZE)},   // P6-04a 12.1
        {text("table"), text("event"), text("event"), text(p004::DDL_EVENT)},
        {text("table"), text("event_cause"), text("event_cause"), text(p004::DDL_EVENT_CAUSE)},
        {text("table"), text("event_kind"), text("event_kind"), text(p004::DDL_EVENT_KIND)},
        {text("table"), text("event_kind_role"), text("event_kind_role"), text(p004::DDL_EVENT_KIND_ROLE)},
        {text("table"), text("event_kind_value"), text("event_kind_value"), text(p004::DDL_EVENT_KIND_VALUE)},
        {text("table"), text("event_participant"), text("event_participant"), text(p004::DDL_EVENT_PARTICIPANT)},
        {text("table"), text("event_site"), text("event_site"), text(p004::DDL_EVENT_SITE)},   // P6-04 12.1
        {text("table"), text("event_value"), text("event_value"), text(p004::DDL_EVENT_VALUE)},
        {text("table"), text("faction"), text("faction"), text(p004::DDL_FACTION)},   // P5-08 9
        {text("table"), text("figure"), text("figure"), text(p004::DDL_FIGURE)},   // P5-06 9.1
        {text("table"), text("god"), text("god"), text(p004::DDL_GOD)},
        {text("table"), text("guild_kind"), text("guild_kind"), text(p004::DDL_GUILD_KIND)},   // FA-03 12.1
        {text("table"), text("land_mark"), text("land_mark"), text(p004::DDL_LAND_MARK)},   // P6-05 9.1
        {text("table"), text("land_mood"), text("land_mood"), text(p004::DDL_LAND_MOOD)},   // P6-08a 13.1
        {text("table"), text("layer"), text("layer"), text(p004::DDL_LAYER)},
        {text("table"), text("matter"), text("matter"), text(p004::DDL_MATTER)},   // P6-09b
        {text("table"), text("matter_actor"), text("matter_actor"), text(p004::DDL_MATTER_ACTOR)},   // P6-09b
        {text("table"), text("matter_dungeon"), text("matter_dungeon"), text(p004::DDL_MATTER_DUNGEON)},   // P6-09b
        {text("table"), text("matter_ending"), text("matter_ending"), text(p004::DDL_MATTER_ENDING)},   // P6-09e
        {text("table"), text("matter_event"), text("matter_event"), text(p004::DDL_MATTER_EVENT)},   // P6-09b
        {text("table"), text("matter_hook"), text("matter_hook"), text(p004::DDL_MATTER_HOOK)},   // P6-09b
        {text("table"), text("matter_key"), text("matter_key"), text(p004::DDL_MATTER_KEY)},   // P6-09b
        {text("table"), text("matter_kind"), text("matter_kind"), text(p004::DDL_MATTER_KIND)},   // P6-09b
        {text("table"), text("matter_link"), text("matter_link"), text(p004::DDL_MATTER_LINK)},   // P6-09e
        {text("table"), text("matter_place"), text("matter_place"), text(p004::DDL_MATTER_PLACE)},   // P6-09b
        {text("table"), text("matter_rumour"), text("matter_rumour"), text(p004::DDL_MATTER_RUMOUR)},   // P6-09e
        {text("table"), text("matter_side"), text("matter_side"), text(p004::DDL_MATTER_SIDE)},   // P6-09e
        {text("table"), text("meta"), text("meta"), text(p004::DDL_META)},
        {text("table"), text("monster"), text("monster"), text(p004::DDL_MONSTER)},
        {text("table"), text("monster_kind"), text("monster_kind"), text(p004::DDL_MONSTER_KIND)},
        {text("table"), text("pass"), text("pass"), text(p004::DDL_PASS)},
        {text("table"), text("phase"), text("phase"), text(p004::DDL_PHASE)},
        {text("table"), text("plan_kit"), text("plan_kit"), text(p004::DDL_PLAN_KIT)},   // P6-08 16
        {text("table"), text("plan_part"), text("plan_part"), text(p004::DDL_PLAN_PART)},
        {text("table"), text("quest_hook"), text("quest_hook"), text(p004::DDL_QUEST_HOOK)},   // P6-07 9.1
        {text("table"), text("quest_hook_param"), text("quest_hook_param"), text(p004::DDL_QUEST_HOOK_PARAM)},
        {text("table"), text("quest_template"), text("quest_template"), text(p004::DDL_QUEST_TEMPLATE)},
        {text("table"), text("quest_template_param"), text("quest_template_param"), text(p004::DDL_QUEST_TEMPLATE_PARAM)},
        {text("table"), text("race"), text("race"), text(p004::DDL_RACE)},
        {text("table"), text("race_biome"), text("race_biome"), text(p004::DDL_RACE_BIOME)},
        {text("table"), text("race_relation"), text("race_relation"), text(p004::DDL_RACE_RELATION)},   // P5-03 16.1
        {text("table"), text("region"), text("region"), text(p004::DDL_REGION)},
        {text("table"), text("region_biome"), text("region_biome"), text(p004::DDL_REGION_BIOME)},
        {text("table"), text("region_border"), text("region_border"), text(p004::DDL_REGION_BORDER)},
        {text("table"), text("region_control"), text("region_control"), text(p004::DDL_REGION_CONTROL)},
        {text("table"), text("region_name"), text("region_name"), text(p004::DDL_REGION_NAME)},
        {text("table"), text("relation"), text("relation"), text(p004::DDL_RELATION)},
        {text("table"), text("road"), text("road"), text(p004::DDL_ROAD)},   // P6-03 13.1
        {text("table"), text("rock_district"), text("rock_district"), text(p004::DDL_ROCK_DISTRICT)},   // P6-07a 9.1
        {text("table"), text("settlement"), text("settlement"), text(p004::DDL_SETTLEMENT)},
        {text("table"), text("settlement_census"), text("settlement_census"), text(p004::DDL_SETTLEMENT_CENSUS)},
        {text("table"), text("settlement_race"), text("settlement_race"), text(p004::DDL_SETTLEMENT_RACE)},
        {text("table"), text("site"), text("site"), text(p004::DDL_SITE)},
        {text("table"), text("site_layout"), text("site_layout"), text(p004::DDL_SITE_LAYOUT)},   // P6-04 12.1
        {text("table"), text("site_plan"), text("site_plan"), text(p004::DDL_SITE_PLAN)},   // P6-08 16
        {text("table"), text("sky_constellation"), text("sky_constellation"), text(p004::DDL_SKY_CONSTELLATION)},   // P6-08d 11
        {text("table"), text("sky_day"), text("sky_day"), text(p004::DDL_SKY_DAY)},
        {text("table"), text("sky_line"), text("sky_line"), text(p004::DDL_SKY_LINE)},
        {text("table"), text("sky_star"), text("sky_star"), text(p004::DDL_SKY_STAR)},
        {text("table"), text("sky_tide"), text("sky_tide"), text(p004::DDL_SKY_TIDE)},
        {text("table"), text("spellbook"), text("spellbook"), text(p004::DDL_SPELLBOOK)},   // P6-06 8.1
        {text("table"), text("structure"), text("structure"), text(p004::DDL_STRUCTURE)},   // P6-09 17.1
        {text("table"), text("structure_digger"), text("structure_digger"), text(p004::DDL_STRUCTURE_DIGGER)},
        {text("table"), text("structure_item"), text("structure_item"), text(p004::DDL_STRUCTURE_ITEM)},
        {text("table"), text("structure_kit"), text("structure_kit"), text(p004::DDL_STRUCTURE_KIT)},
        {text("table"), text("structure_level"), text("structure_level"), text(p004::DDL_STRUCTURE_LEVEL)},
        {text("table"), text("structure_link"), text("structure_link"), text(p004::DDL_STRUCTURE_LINK)},
        {text("table"), text("structure_room"), text("structure_room"), text(p004::DDL_STRUCTURE_ROOM)},
        {text("table"), text("structure_site"), text("structure_site"), text(p004::DDL_STRUCTURE_SITE)},
        {text("table"), text("structure_style"), text("structure_style"), text(p004::DDL_STRUCTURE_STYLE)},
    };
    CHECK(schema.value() == expected_schema);
    CHECK(worldgen::db::SCHEMA_ROW_COLUMNS == std::array<std::string_view, 4>{"type", "name", "tbl_name", "sql"});

    std::size_t visited = 0;
    REQUIRE(w.visit_schema_rows([&](std::span<const ColumnValue> row) {
                 CHECK(row.size() == 4);
                 ++visited;
             })
                .ok());
    CHECK(visited == 103);  // P6-09e 15.1: four matter tables, no index;  // P6-09 17.1: nine tables and the indexes of structure_kit.key and structure_style.key;  // P6-08d 11: five tables, no index;  // P6-08a 13.1: four tables and the index of creature_kind.key;  // P6-06 8.1: spellbook (no automatic index);  // P6-04a 12.1: dungeon_prize (no automatic index);  // P6-05 9.1: land_mark (no automatic index);  // P6-04 12.1: four tables, no automatic index;  // P6-03: road (no automatic index); 41 tables and 9 automatic indexes (schema 18: guild_kind and its key index)
    CHECK(std::string(worldgen::db::sqlite_library_version()) == sqlite3_libversion());
}

TEST_CASE("reader raw rows: primary-key order with BINARY collation, composite keys") {
    dbtest::TempDir dir("p004-raw-order");
    const std::string out = dir.file("w.db");
    REQUIRE(worldgen::generate_world(params_for(0, false), out, Overwrite::refuse).ok());
    REQUIRE(worldgen::db::testing::execute_on_file(
                out,
                "CREATE TABLE pair (a INTEGER NOT NULL, b TEXT NOT NULL, c BLOB, PRIMARY KEY (b, a)) STRICT, WITHOUT "
                "ROWID; INSERT INTO pair VALUES (2, 'b', x'00'), (1, 'b', NULL), (5, 'a', x''), (9, 'B', x'FF01'), "
                "(-3, 'b', x'7F')")
                .ok());
    const WorldReader w = open_world(out);
    CHECK(w.table_columns("pair").value() == std::vector<std::string>{"a", "b", "c"});
    CHECK(w.primary_key_columns("pair").value() == std::vector<std::string>{"b", "a"});
    const auto rows = w.table_rows("pair");
    REQUIRE(rows.ok());
    const std::vector<std::vector<ColumnValue>> expected = {
        {integer(9), text("B"), blob({0xFF, 0x01})},  // 'B' (0x42) sorts before 'a' (0x61)
        {integer(5), text("a"), blob({})},
        {integer(-3), text("b"), blob({0x7F})},
        {integer(1), text("b"), null_value()},
        {integer(2), text("b"), blob({0x00})},
    };
    CHECK(rows.value() == expected);

    // The table hash of section 8 over these rows, by hand.
    p004::Encoder e;
    e.u64(3);
    e.col_integer(9);
    e.col_text("B");
    e.col_blob(std::vector<std::uint8_t>{0xFF, 0x01});
    e.col_integer(5);
    e.col_text("a");
    e.col_blob(std::vector<std::uint8_t>{});
    e.col_integer(-3);
    e.col_text("b");
    e.col_blob(std::vector<std::uint8_t>{0x7F});
    e.col_integer(1);
    e.col_text("b");
    e.col_null();
    e.col_integer(2);
    e.col_text("b");
    e.col_blob(std::vector<std::uint8_t>{0x00});
    const auto d = detail_hashes(w);
    REQUIRE(d.ok());
    REQUIRE(d.value().tables.size() == 89)   /* P6-09 17.1: nine structure tables */;   /* P6-08d 11: five sky tables */  // P6-08a 13.1: four tables before pair;  // P6-06 8.1: spellbook;  // P6-04a 12.1: dungeon_prize;  // P6-05 9.1: land_mark;  // P6-04 12.1: four tables;  // P6-03: road; schema 18 (41 tables) and pair
    CHECK(d.value().tables[48].name == "pair");   // P6-05: land_mark before it;   // guild_kind before it (schema 18)
    CHECK(d.value().tables[48].digest == e.digest());   // the same index as the name above (a stale 23 after part 2)
    // The schema hash now covers the new table too (and is no longer the P0 one).
    CHECK(d.value().schema != p004::p0_schema_hash());
}
