// P6-09 site plans (docs/specs/p6-09-site-plans.md r2), 27.1 `worldgen-tests-structures`: the two data kinds and their
// checks with exact messages (13, 14), `structures_order` (15), the echo rows of `digs` (13.1, 17.1), the schema-35 refusal
// of 34, the 53 meta keys (17.3 with rulings R2-1, R3-2 and R4-2), `--until` (3), the reader checks ST0 to ST13 on corrupt copies through
// StructureIndex::load and through the report (first error, both readers) and ST14 through verify (19), the queries of
// StructureIndex (18), the word tables and structure_text, report v18 (21) and the buffers of render_structure (22).
// The corrupting SQL and each expected first error are the golden's `reader_sql` and `reader` lines, chosen by the
// reference from its own rows of structures-small and structures-dug seed 0 at 512.
//
// Runs now: the fixture files, the golden's constants, field tables, kit and style lines and the data-check messages of the
// port. Everything else needs generator 0.59.0 (P609_REQUIRE_INTEGRATED).

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "../db_test_support.hpp"
#include "p6_09_api.hpp"
#include "worldgen/db/testing.hpp"

namespace {

using namespace p609_f;

const std::string& base_path(const std::string& world) {
    static std::map<std::string, std::string> cache;
    const auto it = cache.find(world);
    if (it != cache.end()) return it->second;
    const std::string name = "structures-" + world;
    return cache.emplace(world, p609api::generated(0, 512, p609api::structures_content(name), name + "-0-512")).first->second;
}
std::string copy_of(const std::string& world, const std::string& name, const std::string& sql) {
    static dbtest::TempDir dir("p609-corrupt");
    const std::string path = dir.file(name + ".db");
    dbtest::write_file(path, dbtest::read_file(base_path(world)));
    if (!sql.empty()) REQUIRE_MESSAGE(worldgen::db::testing::execute_on_file(path, sql).ok(), "SQL rejected: " << sql);
    return path;
}
Map with(Map m, const std::string& edits) {   // "a=1 b=2" or "-"
    for (const std::string& e : words(edits)) {
        const auto eq = e.find('=');
        if (eq != std::string::npos) m[e.substr(0, eq)] = std::stoll(e.substr(eq + 1));
    }
    return m;
}
struct CheckLine {
    std::string word, edits, want;
};
// `kitcheck <word> <edits> : <message>` and `order <edits> : <message>` of the golden.
std::vector<CheckLine> check_lines(const std::string& prefix, bool has_word) {
    std::vector<CheckLine> out;
    for (const std::string& l : golden_after(prefix)) {
        const auto at = l.find(" : ");
        REQUIRE(at != std::string::npos);
        CheckLine c;
        std::string head = l.substr(0, at);
        if (has_word) {
            c.word = head.substr(0, head.find(' '));
            head = head.substr(head.find(' ') + 1);
        }
        c.edits = head;
        c.want = l.substr(at + 3);
        out.push_back(c);
    }
    return out;
}

}  // namespace

TEST_SUITE("derive") {

// --- 13 to 15, 27.4: data -------------------------------------------------------------------------------------------------------

TEST_CASE("P6-09 13 to 15, 17.3, R2-1, R3-2, R4-2: 30 kit fields, 6 style fields, 63 tuning fields and 82 meta keys, as the golden has them") {
    CHECK(kit_fields().size() == 30U);
    CHECK(style_fields().size() == 6U);
    CHECK(fields().size() == 65U);                        // P6-09d 10 (r4): the 42 of 0.59.0 and 23 optional fields
    REQUIRE(FIELDS_059 == 42U);
    CHECK(fields()[41].name == "great_count");            // R4-2: after great_rank, the last field of 0.59.0
    CHECK(fields()[40].name == "great_rank");             // R3-2: after great_min
    CHECK(fields()[39].name == "great_min");              // R2-1 (T-31)
    CHECK(fields()[42].name == "hold_rich");              // P6-09d 10: appended after great_count
    CHECK(fields()[49].name == "hold_wear");
    CHECK(fields().back().name == "hold_den_deep_min");   // P6-09d 10 (r4)
    CHECK(counters().size() == 19U);                      // P6-09d 12: four hold counters of r2 and four of r3
    CHECK(meta_keys().size() == 84U);
    CHECK(type_words().size() == 14U);
    std::vector<std::string> kf, sf, ff;
    for (const Field& f : kit_fields()) kf.push_back("kit_field " + f.name + " " + d(f.lo) + " " + d(f.hi));
    for (const Field& f : style_fields()) sf.push_back("style_field " + f.name + " " + d(f.lo) + " " + d(f.hi));
    for (const Field& f : fields()) ff.push_back("field " + f.name + " " + d(f.lo) + " " + d(f.hi) + " " + d(f.shipped));
    CHECK(golden_with("kit_field ") == kf);
    CHECK(golden_with("style_field ") == sf);
    CHECK(golden_with("field ") == ff);
    const auto mk = golden_with("meta_keys ");
    REQUIRE(mk.size() == 1U);
    const auto w = words(mk[0]);
    CHECK(std::stoll(w.at(1)) == 84);
    CHECK(std::vector<std::string>(w.begin() + 2, w.end()) == meta_keys());
    CHECK(golden_with("constant generator_version ") == std::vector<std::string>{std::string("constant generator_version ") + VERSION});
    CHECK(golden_with("constant schema ") == std::vector<std::string>{"constant schema " + d(SCHEMA)});
    CHECK(golden_with("constant report_header ") == std::vector<std::string>{std::string("constant report_header ") + REPORT_HEADER});
    CHECK(golden_with("constant streams ") == std::vector<std::string>{"constant streams " + d(STREAM_COUNT)});
    std::string tables = "constant tables";
    for (const std::string& t : new_tables()) tables += " " + t;
    CHECK(golden_with("constant tables ") == std::vector<std::string>{tables});
    for (std::size_t ty = 1; ty <= 13; ++ty) CHECK(golden_with("type " + d(static_cast<I64>(ty)) + " ") == std::vector<std::string>{"type " + d(static_cast<I64>(ty)) + " " + type_words()[ty]});
}

TEST_CASE("P6-09 13, 15, 27.4: the fixture files hold every field in order and in range; structures-small is the shipped data") {
    for (const std::string name : {"structures-small", "structures-deep", "structures-dug", "structures-flat"}) {
        CAPTURE(name);
        std::vector<std::string> order, want;
        for (const auto& [k, v] : read_fields(tuning_path(name))) order.push_back(k);
        // P6-09d 19: structures-small is the shipped file of 0.60.0 (50 fields); the other three keep the 42 of 0.59.0,
        // so the eight optional fields take their absent values (fixture_tuning fills them in)
        const std::size_t held = name == "structures-small" ? fields().size() : FIELDS_059;
        for (std::size_t i = 0; i < held; ++i) want.push_back(fields()[i].name);
        CHECK(order == want);
        const Map t = fixture_tuning(name);
        CHECK(in_range(fields(), t));
        CHECK(structures_order(t).empty());
        for (std::size_t ty = 1; ty <= 13; ++ty) {
            const std::string& word = type_words()[ty];
            CAPTURE(word);
            std::vector<std::string> korder, kwant;
            for (const auto& [k, v] : read_fields(kit_path(name, word))) korder.push_back(k);
            for (const Field& f : kit_fields()) kwant.push_back(f.name);
            CHECK(korder == kwant);
            const Map k = fixture_kit(name, word);
            CHECK(in_range(kit_fields(), k));
            CHECK(kit_problem(word, k).empty());
        }
    }
    const Map t = shipped_tuning();
    for (const Field& f : fields()) CHECK_MESSAGE(t.at(f.name) == f.shipped, f.name);
    // the golden's kit lines are the shipped kits (13's table)
    for (std::size_t ty = 1; ty <= 13; ++ty) {
        const std::string& word = type_words()[ty];
        std::string line = "kit " + word;
        const Map k = shipped_kit(word);
        for (const Field& f : kit_fields()) line += " " + d(k.at(f.name));
        CHECK(golden_with("kit " + word + " ") == std::vector<std::string>{line});
    }
    CHECK(fixture_digs("structures-small") == "shipped");
    CHECK(fixture_digs("structures-dug") == "all");
    CHECK(fixture_digs("structures-flat") == "none");
    // 27.4: what each fixture changes
    const Map deep = fixture_tuning("structures-deep"), dug = fixture_tuning("structures-dug"), flat = fixture_tuning("structures-flat");
    CHECK(deep.at("split_permille") == 1000);
    CHECK(deep.at("collapse_2") == 1000);
    CHECK(deep.at("storeys_lost_2") == 6);
    CHECK(deep.at("catacomb_tombs") == 2);
    CHECK(deep.at("floor_great") == 0);
    CHECK(fixture_kit("structures-deep", "mine").at("count_min") == 6);
    CHECK(fixture_kit("structures-deep", "mine").at("count_max") == 6);
    CHECK(fixture_kit("structures-deep", "tower").at("span_min") == fixture_kit("structures-deep", "tower").at("span_max"));
    CHECK(dug.at("burrow_joins") == 4);
    CHECK(dug.at("burrow_vault_permille") == 1000);
    CHECK(flat.at("quarter_levels_max") == 1);
    CHECK(flat.at("attempts") == 1);
    CHECK(flat.at("veil") == 0);
    CHECK(flat.at("burrow_cross") == 0);
}

TEST_CASE("P6-09 13: structure_kit_values gives the golden's messages, joined by `; ` in the spec's order (the port)") {
    const auto lines = check_lines("kitcheck ", true);
    REQUIRE(lines.size() >= 18U);
    std::set<std::string> seen;
    for (const CheckLine& c : lines) {
        CAPTURE(c.word);
        CAPTURE(c.edits);
        const Map k = with(shipped_kit(c.word), c.edits);
        if (c.want == "range") {
            CHECK_FALSE(in_range(kit_fields(), k));
            continue;
        }
        REQUIRE(in_range(kit_fields(), k));
        CHECK(kit_problem(c.word, k) == (c.want == "ok" ? "" : c.want));
        seen.insert(c.want);
    }
    // every message of 13 occurs at least once, alone or joined
    std::string all;
    for (const std::string& s : seen) all += s + "\n";
    for (const char* m : {"up_min above up_max", "count_min above count_max", "span_min above span_max", "sub_min above sub_max",
                          "gap_min above gap_max", "room_min above room_max", "main_min above main_max", "family 5 is the hold's",
                          "core without storeys", "storeys without core", "storeys outside a building", "footprint above the yard",
                          "built with counts", "mine without drifts", "cavern without extent", "sealed door outside a crypt",
                          "shape outside {1, 2, 5}", "yard outside {0, 4..32}", "extent outside {0, 4..64}"}) {
        CHECK_MESSAGE(all.find(m) != std::string::npos, m);
    }
    // the three the golden's cases do not reach, by hand
    CHECK(kit_problem("seat", with(shipped_kit("seat"), "top=-1")).find("yard below the top") != std::string::npos);
    CHECK(kit_problem("tower", with(shipped_kit("tower"), "span_min=3")).find("footprint too small") != std::string::npos);
    CHECK(kit_problem("tomb", with(shipped_kit("tomb"), "extent=0")).find("crypt without galleries") != std::string::npos);
}

TEST_CASE("P6-09 15, ruling R2-1: great_min is the last field but two, shipped 12, in range 0 to 64, and 0 is a valid value (the port)") {
    const Map t = shipped_tuning();
    CHECK(t.at("great_min") == 12);
    CHECK(golden_with("field great_min ") == std::vector<std::string>{"field great_min 0 64 12"});
    for (const std::string name : {"structures-small", "structures-deep", "structures-dug", "structures-flat"}) {
        CAPTURE(name);
        const auto file = read_fields(tuning_path(name));
        REQUIRE(!file.empty());
        REQUIRE(file.size() >= 42U);
        CHECK(file[39].first == "great_min");   // great_rank of R3-2 and great_count of R4-2 follow it (then P6-09d's fields)
        CHECK(fixture_tuning(name).at("great_min") == 12);   // no fixture changes it
    }
    CHECK(in_range(fields(), with(t, "great_min=0")));    // 0 switches the rule off
    CHECK(in_range(fields(), with(t, "great_min=64")));
    CHECK_FALSE(in_range(fields(), with(t, "great_min=65")));
    CHECK_FALSE(in_range(fields(), with(t, "great_min=-1")));
    CHECK(structures_order(with(t, "great_min=64")).empty());   // no order message names it
    const auto keys = meta_keys();
    CHECK(std::find(keys.begin(), keys.end(), "structures.great_min") != keys.end());
}

TEST_CASE("P6-09 15, rulings R3-2 and R4-1: great_rank is the last field but one, shipped 1, in range 0 to 1, with the meta key structures.great_rank (the port)") {
    const Map t = shipped_tuning();
    REQUIRE(t.count("great_rank") == 1U);
    CHECK(t.at("great_rank") == 1);   // R4-1 (Paul, Q-P6-09-11): prizes before size
    CHECK(golden_with("field great_rank ") == std::vector<std::string>{"field great_rank 0 1 1"});
    // the shipped file and the four fixtures hold it right after great_min, before great_count
    std::vector<std::string> paths = {source_path("game/data/derive/structures.toml")};
    for (const std::string name : {"structures-small", "structures-deep", "structures-dug", "structures-flat"}) paths.push_back(tuning_path(name));
    for (const std::string& path : paths) {
        CAPTURE(path);
        const auto file = read_fields(path);
        REQUIRE(file.size() >= 42U);   // 42, or 50 with the optional fields of P6-09d
        CHECK(file[40].first == "great_rank");
        CHECK(file[40].second == 1);   // no fixture changes it; the hand grid great_rank_0 covers the value 0
        CHECK(file[39].first == "great_min");
    }
    CHECK(in_range(fields(), with(t, "great_rank=0")));
    CHECK(in_range(fields(), with(t, "great_rank=1")));
    CHECK_FALSE(in_range(fields(), with(t, "great_rank=2")));
    CHECK_FALSE(in_range(fields(), with(t, "great_rank=-1")));
    CHECK(structures_order(with(t, "great_rank=1")).empty());   // no order message names it
    // required: a tuning without it is not the tuning of 15 (the loader's refusal is the CLI test's)
    Map without = t;
    without.erase("great_rank");
    CHECK(without.size() + 1 == fields().size());
    const auto keys = meta_keys();
    CHECK(keys.size() == 84U);
    CHECK(std::find(keys.begin(), keys.end(), "structures.great_rank") != keys.end());
    CHECK(golden_with("meta_keys 84 ").size() == 1U);
    // every world case of the golden echoes the shipped 1
    for (const std::string name : {"structures-small-0-512", "structures-deep-0-512", "structures-dug-0-512", "shipped-0-1024", "shipped-1-1024"}) {
        CAPTURE(name);
        CHECK(golden_with("case " + name + " meta structures.great_rank ") == std::vector<std::string>{"case " + name + " meta structures.great_rank 1"});
    }
}

TEST_CASE("P6-09 15, ruling R4-2: great_count is the last field, shipped 3, in range 1 to 8, with the meta key structures.great_count (the port)") {
    const Map t = shipped_tuning();
    REQUIRE(t.count("great_count") == 1U);
    CHECK(t.at("great_count") == 3);
    CHECK(golden_with("field great_count ") == std::vector<std::string>{"field great_count 1 8 3"});
    // the shipped file and the four fixtures end with it, right after great_rank; no fixture changes it (structures-deep
    // has floor_great 0, where the field has no effect)
    std::vector<std::string> paths = {source_path("game/data/derive/structures.toml")};
    for (const std::string name : {"structures-small", "structures-deep", "structures-dug", "structures-flat"}) paths.push_back(tuning_path(name));
    for (const std::string& path : paths) {
        CAPTURE(path);
        const auto file = read_fields(path);
        REQUIRE(file.size() >= 42U);   // 42, or 50 with the optional fields of P6-09d
        CHECK(file[41].first == "great_count");
        CHECK(file[41].second == 3);
        CHECK(file[40].first == "great_rank");
    }
    CHECK(in_range(fields(), with(t, "great_count=1")));   // 1 is round 3: one great dungeon
    CHECK(in_range(fields(), with(t, "great_count=8")));
    CHECK_FALSE(in_range(fields(), with(t, "great_count=0")));   // floor_great 0 is the way to have none
    CHECK_FALSE(in_range(fields(), with(t, "great_count=9")));
    CHECK_FALSE(in_range(fields(), with(t, "great_count=-1")));
    CHECK(structures_order(with(t, "great_count=8")).empty());   // no order message names it
    Map without = t;
    without.erase("great_count");
    CHECK(without.size() + 1 == fields().size());   // required (the loader's refusal is the CLI test's)
    const auto keys = meta_keys();
    CHECK(std::find(keys.begin(), keys.end(), "structures.great_count") != keys.end());
    for (const std::string name : {"structures-small-0-512", "structures-deep-0-512", "structures-dug-0-512", "shipped-0-1024", "shipped-1-1024"}) {
        CAPTURE(name);
        CHECK(golden_with("case " + name + " meta structures.great_count ") == std::vector<std::string>{"case " + name + " meta structures.great_count 3"});
    }
    // R4-3: the quarter thresholds ship as 1000 and 3000; structures-deep keeps its 0 and 0 (27.4)
    CHECK(t.at("quarter_pop_2") == 1000);
    CHECK(t.at("quarter_pop_3") == 3000);
    CHECK(golden_with("field quarter_pop_2 ") == std::vector<std::string>{"field quarter_pop_2 0 1000000 1000"});
    CHECK(golden_with("field quarter_pop_3 ") == std::vector<std::string>{"field quarter_pop_3 0 1000000 3000"});
    const auto shipped_file = fields_of(source_path("game/data/derive/structures.toml"));
    CHECK(shipped_file.at("quarter_pop_2") == 1000);
    CHECK(shipped_file.at("quarter_pop_3") == 3000);
    CHECK(shipped_file.at("great_rank") == 1);
    CHECK(fixture_tuning("structures-deep").at("quarter_pop_2") == 0);
    CHECK(fixture_tuning("structures-deep").at("quarter_pop_3") == 0);
    CHECK(fixture_tuning("structures-flat").at("quarter_pop_2") == 1000);
    // ST3 as R4-2 has it, on the golden's corrupt copies: more than great_count rows with great 1 and the row
    // structures.great names without it are static errors; a flag within the count that the rules do not give, and a
    // further great dungeon without its flag, are seen by the recomputation alone (the reader test runs all four)
    for (const char* c : {"st3_great_count", "st3_great_first", "st14_great_extra", "st14_great_unset"}) {
        CAPTURE(c);
        CHECK(golden_with(std::string("reader_sql ") + c + " small UPDATE structure SET great = ").size() == 1U);
    }
    CHECK(golden_with("reader st3_great_count : structure: x").size() == 1U);
    CHECK(golden_with("reader st14_great_unset : structure: x").size() == 1U);
}

TEST_CASE("P6-09 15: structures_order gives the golden's messages (the port)") {
    const auto lines = check_lines("order ", false);
    REQUIRE(lines.size() == 9U);
    for (const CheckLine& c : lines) {
        CAPTURE(c.edits);
        const auto m = structures_order(with(shipped_tuning(), c.edits));
        CHECK((m.empty() ? std::string("ok") : m[0]) == c.want);
    }
}

TEST_CASE("P6-09 13 to 15: the engine's data checks give the same messages, and the shipped data is structures-small") {
    P609_REQUIRE_INTEGRATED();
    for (const CheckLine& c : check_lines("kitcheck ", true)) {
        CAPTURE(c.word);
        CAPTURE(c.edits);
        if (c.want == "range") continue;   // the loader's range message (as P6-05 8): the CLI test
        CHECK(p609api::engine_kit_problem(c.word, with(shipped_kit(c.word), c.edits)) == (c.want == "ok" ? "" : c.want));
    }
    for (const CheckLine& c : check_lines("order ", false)) {
        CAPTURE(c.edits);
        const auto m = p609api::engine_order(with(shipped_tuning(), c.edits));
        CHECK((m.empty() ? std::string("ok") : m[0]) == c.want);
    }
    CHECK(p609api::structures_tuning(p609api::shipped()) == shipped_tuning());
    // StructuresTuning{}: the shipped values for the 42 fields of 0.59.0; for an optional field of P6-09d the shipped or
    // the absent value (P6-09d tests notes T-21: the spec does not say which the struct default is)
    {
        const Map dflt = p609api::engine_default_tuning();
        REQUIRE(dflt.size() == fields().size());
        for (std::size_t i = 0; i < fields().size(); ++i) {
            const Field& f = fields()[i];
            CAPTURE(f.name);
            if (i < FIELDS_059) {
                CHECK(dflt.at(f.name) == f.shipped);
            } else {
                CHECK((dflt.at(f.name) == f.shipped || dflt.at(f.name) == absent_060().at(f.name)));
            }
        }
    }
    for (std::size_t ty = 1; ty <= 13; ++ty) CHECK(p609api::kit_of(p609api::shipped(), type_words()[ty]) == shipped_kit(type_words()[ty]));
    for (const std::string& l : golden_after("style ")) {
        const auto w = words(l);
        REQUIRE(w.size() == 7U);
        const Map s = p609api::style_of(p609api::shipped(), w[0] == "-" ? "" : w[0]);
        CAPTURE(l);
        REQUIRE(s.size() == 6U);
        for (std::size_t i = 0; i < 6; ++i) CHECK(s.at(style_fields()[i].name) == std::stoll(w[i + 1]));
    }
    for (const char* name : {"structures-deep", "structures-dug", "structures-flat"}) {
        CHECK(p609api::structures_tuning(p609api::structures_content(name)) == fixture_tuning(name));
        CHECK(p609api::kit_of(p609api::structures_content(name), "mine") == fixture_kit(name, "mine"));
    }
}

// --- 13.1, 17.1: digs and the echo rows ---------------------------------------------------------------------------------------------

TEST_CASE("P6-09 13.1, 17.1: the echo rows are the kits, the styles of race 0 and every race, and the kinds that dig") {
    P609_REQUIRE_INTEGRATED();
    const World w = load_world(base_path("small"));
    REQUIRE(w.kits.size() == 13U);
    for (std::size_t ty = 1; ty <= 13; ++ty) {
        const Map k = shipped_kit(type_words()[ty]);
        const IRow& row = w.kits[ty - 1];   // type, word, then the 30 fields
        CHECK(row[0] == static_cast<I64>(ty));
        for (std::size_t i = 0; i < 30; ++i) CHECK(row.at(i + 2) == k.at(kit_fields()[i].name));
    }
    REQUIRE(w.styles.size() == 7U);
    for (std::size_t i = 0; i < 6; ++i) CHECK(w.styles[0].at(i + 2) == style_fields()[i].shipped);
    // the shipped diggers by key (golden `digs <class> <keys>`)
    auto opened = worldgen::db::WorldReader::open(base_path("small"));
    REQUIRE(opened.ok());
    const char* tables[] = {"", "monster_kind", "beast", "creature_kind"};
    std::vector<IRow> want;
    for (I64 cl = 1; cl <= 3; ++cl) {
        const auto keys = words(golden_after("digs " + d(cl) + " ").at(0));
        for (const Cells& c : table(opened.value(), tables[cl])) {
            if (std::find(keys.begin(), keys.end(), c[1].bytes) != keys.end()) want.push_back({cl, c[0].integer});
        }
    }
    CHECK(w.diggers == want);
    CHECK(load_world(base_path("flat")).diggers.empty());   // no `digs`: the earlier rule, nothing digs
    const World dug = load_world(base_path("dug"));
    std::size_t kinds = 0;
    auto od = worldgen::db::WorldReader::open(base_path("dug"));
    REQUIRE(od.ok());
    for (I64 cl = 1; cl <= 3; ++cl) kinds += table(od.value(), tables[cl]).size();
    CHECK(dug.diggers.size() == kinds);
    CHECK(std::is_sorted(dug.diggers.begin(), dug.diggers.end()));
    for (const IRow& l : load_world(base_path("flat")).links) CHECK(l[col::L_KIND] != 8);
}

// --- 17: schema and meta ------------------------------------------------------------------------------------------------------------

TEST_CASE("P6-09 17, 17.3: schema 35 refuses 34, and a world that ran structures holds the 82 meta keys, canonical") {
    P609_REQUIRE_INTEGRATED();
    const std::string old = copy_of("small", "schema34", "UPDATE meta SET value = '34' WHERE key = 'schema_version'; PRAGMA user_version = 34");
    auto r = worldgen::db::WorldReader::open(old);
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().message.find("world schema version 34, this build reads 37") != std::string::npos);
    const World w = load_world(base_path("small"));
    CHECK(w.meta.at("schema_version") == "37"); /* P6-09a (L-A2): schema 36 */
    CHECK(w.meta.at("generator_version") == VERSION);
    CHECK(w.ran());
    const Map t = shipped_tuning();
    std::size_t n = 0;
    for (const auto& [k, v] : w.meta) {
        if (k.rfind("structures.", 0) != 0) continue;
        ++n;
        CAPTURE(k);
        CHECK(std::to_string(std::stoll(v)) == v);
        const auto f = t.find(k.substr(11));
        if (f != t.end()) CHECK(std::stoll(v) == f->second);
    }
    CHECK(n == 84U);
    for (const std::string& k : meta_keys()) CHECK_MESSAGE(w.meta.count(k) == 1U, k);
    CHECK(w.meta_int("structures.count") == static_cast<I64>(w.st.size()));
    I64 burrows = 0, catacombs = 0;
    for (const IRow& l : w.links) burrows += l[col::L_KIND] == 8 ? 1 : 0;
    for (const IRow& s : w.st) catacombs += s[col::S_CATACOMB];
    CHECK(w.meta_int("structures.burrows") == burrows);
    // T-22 and R4-2: structures.great is the first great dungeon's structure id, 0 when none; great = 1 on at most
    // great_count rows, that row among them
    const std::vector<I64> greats = great_ids(w);
    CHECK(static_cast<I64>(greats.size()) <= w.meta_int("structures.great_count"));
    CHECK((w.meta_int("structures.great") != 0) == !greats.empty());
    if (!greats.empty()) CHECK(std::find(greats.begin(), greats.end(), w.meta_int("structures.great")) != greats.end());
    CHECK(w.meta_int("structures.catacombs") == catacombs);
}

TEST_CASE("P6-09 3: --until creatures writes no structures; --until structures writes them and neither sky nor hooks") {
    P609_REQUIRE_INTEGRATED();
    const World c = load_world(p609api::generated_until(0, 512, p609api::shipped(), "until-creatures", "creatures"));
    CHECK_FALSE(c.ran());
    CHECK(c.st.empty());
    CHECK(c.kits.empty());
    for (const auto& [k, v] : c.meta) CHECK(k.rfind("structures.", 0) != 0);
    const std::string sp = p609api::generated_until(0, 512, p609api::shipped(), "until-structures", "structures");
    const World s = load_world(sp);
    CHECK(s.ran());
    CHECK(("," + s.meta.at("stages") + ",").find(",sky,") == std::string::npos);
    CHECK(("," + s.meta.at("stages") + ",").find(",hooks,") == std::string::npos);
    CHECK(table_lines(sp) == table_lines(base_path("small")));   // the full run changes no structures row
    CHECK(p609api::index_problem(sp).empty());
}

// --- 19: reader checks on corrupt copies --------------------------------------------------------------------------------------------

TEST_CASE("P6-09 19, 27.1: ST0 to ST14 give each check's exact first error on the golden's corrupt copies, in both readers") {
    P609_REQUIRE_INTEGRATED();
    REQUIRE(table_lines(base_path("small")) == case_lines("structures-small-0-512", "table"));   // the rows the SQL was made for
    REQUIRE(table_lines(base_path("dug")) == case_lines("structures-dug-0-512", "table"));
    for (const char* world : {"small", "dug"}) {
        CHECK(p609api::index_problem(base_path(world)).empty());
        CHECK(p609api::verify_problem(base_path(world)).empty());
        CHECK(p609api::report_problem(base_path(world)).empty());
    }
    const auto sql = golden_after("reader_sql "), msg = golden_after("reader ");
    REQUIRE(sql.size() == msg.size());
    REQUIRE(sql.size() >= 34U);   // with the four great cases of R4-2
    std::set<std::string> checks;
    for (std::size_t i = 0; i < sql.size(); ++i) {
        const auto w = words(sql[i]);
        const std::string name = w.at(0), world = w.at(1);
        const std::string statement = sql[i].substr(name.size() + world.size() + 2);
        REQUIRE(msg[i].rfind(name + " : ", 0) == 0);
        const std::string want = msg[i].substr(name.size() + 3);
        CAPTURE(name);
        CAPTURE(statement);
        const std::string path = copy_of(world, name, statement);
        checks.insert(name.substr(0, name.find('_')));
        if (want.rfind("code ", 0) == 0) {
            CHECK_FALSE(p609api::index_problem(path).empty());
            CHECK(p609api::index_code(path) == want.substr(5));
        } else if (name.rfind("st14_", 0) == 0) {
            CHECK(p609api::index_problem(path).empty());   // ST0 to ST13 pass: only the recomputation sees it
            CHECK(p609api::verify_problem(path) == want);
            // report runs verify (18). P6-09b 15, 17 (0.62.0): the report loads MatterIndex for its [great_matter] block
            // before it verifies the structures, and GM4 holds matter_dungeon against the great structures ("a great
            // one, and every great one present"), so a planted change of `great` is that reader's first error, in the
            // spec's single form (lead ruling L-B9; a great structure without a row has no matter: m0)
            const std::string rep = p609api::report_problem(path);
            if (name == "st14_great_extra") {
                CHECK(rep == "matter_dungeon: m0 names a missing structure");
            } else if (name == "st14_great_unset") {
                const std::string head = "matter_dungeon: m", tail = " names a missing structure";
                REQUIRE(rep.size() > head.size() + tail.size());
                CHECK(rep.rfind(head, 0) == 0);
                CHECK(rep.compare(rep.size() - tail.size(), tail.size(), tail) == 0);
                const std::string id = rep.substr(head.size(), rep.size() - head.size() - tail.size());
                CHECK(id.find_first_not_of("0123456789") == std::string::npos);
                CHECK(id != "0");   // the row of x30 names its matter
            } else {
                CHECK(rep == want);
            }
        } else {
            CHECK(p609api::index_problem(path) == want);
            CHECK(p609api::report_problem(path) == want);
        }
    }
    for (const char* c : {"st0", "st1", "st2", "st3", "st4", "st5", "st6", "st7", "st8", "st10", "st11", "st12", "st13", "st14"})
        CHECK_MESSAGE(checks.count(c) == 1U, c);   // ST9 has a hand grid (unit test) when the base world has no locked unit
}

TEST_CASE("P6-09 19: a world without the stage needs all nine tables empty and runs no other check") {
    P609_REQUIRE_INTEGRATED();
    const std::string cre = p609api::generated_until(0, 512, p609api::shipped(), "until-creatures", "creatures");
    CHECK(p609api::index_problem(cre).empty());
    CHECK_FALSE(p609api::idx_has_structures(cre));
    CHECK(p609api::idx_has_structures(base_path("small")));
}

// --- 18: StructureIndex ---------------------------------------------------------------------------------------------------------------

TEST_CASE("P6-09 18: the queries of StructureIndex agree with the stored rows") {
    P609_REQUIRE_INTEGRATED();
    using namespace col;
    for (const char* world : {"small", "dug"}) {
        const std::string path = base_path(world);
        const World w = load_world(path);
        std::map<I64, std::vector<I64>> children;
        for (const IRow& s : w.st) {
            if (s[S_PARENT] > 0) children[s[S_PARENT]].push_back(s[S_ID]);
        }
        for (const IRow& r : w.sites) {
            CHECK(p609api::idx_site_role(path, r[0]) == r[2]);
            CHECK(p609api::idx_structure_of_site(path, r[0]) == ((r[2] == 1 || r[2] == 2) ? r[1] : 0));
        }
        for (const auto& [id, site] : w.site) {
            if (!site_kind_planned(site[0])) CHECK(p609api::idx_site_role(path, id) == 0);   // a battlefield, a grave
        }
        CHECK(p609api::idx_site_role(path, 99999999) == 0);
        for (const IRow& s : w.st) {
            const I64 id = s[S_ID];
            CAPTURE(id);
            if (s[S_OWNER_TYPE] == 4) CHECK(p609api::idx_hold_of(path, s[S_OWNER]) == id);
            CHECK(p609api::idx_children(path, id) == children[id]);
            I64 count = 0, main = 0;
            std::vector<I64> burrows;
            for (const IRow& r : w.rooms) count += r[0] == id && r[R_ROLE] != 15 ? 1 : 0;
            for (const IRow& l : w.levels) {
                if (l[0] != id) continue;
                main += l[3] > 0 ? 1 : 0;
                // 4.3; of a hold only the delving levels (kind 9) can be rough (10.5; integration ruling L-12)
                CHECK(p609api::idx_level_rough(path, id, l[1]) == (level_rough(s[S_FAMILY], s[S_SHAPE]) && (s[S_FAMILY] != 5 || l[2] == 9)));
            }
            for (const IRow& l : w.links) {
                if (l[0] == id && l[L_KIND] == 8) burrows.push_back(l[L_SEQ]);
            }
            CHECK(p609api::idx_room_count(path, id) == count);
            CHECK(p609api::idx_main_levels(path, id) == main);
            CHECK(p609api::idx_burrows(path, id) == burrows);
            const Pt en = p609api::idx_entrance_metres(path, id);
            CHECK(en.first == 16 * s[10] + 8 + s[13]);    // O + En (6): anchor cell centre plus (eu, ev)
            CHECK(en.second == 16 * s[11] + 8 + s[14]);
            const auto at = p609api::idx_at_cell(path, fdiv(en.first, 16), fdiv(en.second, 16));
            CHECK(std::find(at.begin(), at.end(), id) != at.end());
            CHECK(p609api::idx_tree_link(path, id, 1) == (s[S_OWNER_TYPE] == 4 ? 0 : 1));   // 12.3: 0 for the first room of a hold
            for (const IRow& r : w.rooms) {
                if (r[0] != id || r[R_SEQ] == 1) continue;
                const I64 tl = p609api::idx_tree_link(path, id, r[R_SEQ]);
                bool touches = false;
                for (const IRow& l : w.links) touches = touches || (l[0] == id && l[L_SEQ] == tl && l[L_KIND] != 8 && (l[L_A] == r[R_SEQ] || l[L_B] == r[R_SEQ]));
                CHECK_MESSAGE(touches, "room " << r[R_SEQ] << " tree link " << tl);
            }
        }
        CHECK(p609api::idx_hold_of(path, 99999999) == 0);
        // a site's occupant room and goal room hold its items (11)
        for (const IRow& r : w.sites) {
            if (r[2] != 1 && r[2] != 2) continue;
            const auto q = occupant(w, r[0]);
            const I64 room = p609api::idx_occupant_room(path, r[0]);
            CHECK((room != 0) == (q.first != 0));
            if (room == 0) continue;
            bool found = false;
            for (const IRow& it : w.items) found = found || (it[0] == r[1] && it[2] == room && (it[3] == 1 || it[3] == 2));
            CHECK(found);
        }
        // digs (2): by the echo rows; types 3, 4 and 5 never dig
        for (const auto& [site, g] : w.dungeon) {
            if (g[0] >= 3 && g[0] <= 5) CHECK_FALSE(p609api::idx_digs(path, g[0], g[1]));
        }
    }
}

TEST_CASE("P6-09 17.2, 18: the word tables are the golden's, and structure_text names type, state and size") {
    P609_REQUIRE_INTEGRATED();
    const auto lines = golden_after("word ");
    REQUIRE(lines.size() > 70U);
    for (const std::string& l : lines) {
        const auto w = words(l);
        CAPTURE(l);
        CHECK(p609api::word(w.at(0), std::stoi(w.at(1))) == l.substr(w[0].size() + w[1].size() + 2));
    }
    const std::string path = base_path("small");
    const World w = load_world(path);
    for (const IRow& s : w.st) {
        const std::string text = p609api::structure_text_of(path, s[col::S_ID]);
        CAPTURE(text);
        CHECK(text.find(p609api::word("type", static_cast<int>(s[col::S_TYPE]))) != std::string::npos);
        CHECK(text.find(p609api::word("state", static_cast<int>(s[col::S_STATE]))) != std::string::npos);
        // 18's examples name the shape only when it is not masonry (integration ruling L-10)
        CHECK((text.find(p609api::word("shape", static_cast<int>(s[col::S_SHAPE]))) != std::string::npos) == (s[col::S_SHAPE] != 1));
        CHECK(text.find(" level") != std::string::npos);
        CHECK((text.find("a major catacomb") != std::string::npos) == (s[col::S_CATACOMB] == 1));
    }
}

// --- 21, 22 ---------------------------------------------------------------------------------------------------------------------------

TEST_CASE("P6-09 21, P6-09d 15: report v19 holds the golden's [structures] block after the creatures block and before [sky]") {
    P609_REQUIRE_INTEGRATED();
    const std::string report = p609api::world_report(base_path("small"));
    CHECK(report.rfind(std::string(REPORT_HEADER) + "\n", 0) == 0);
    const auto block = structures_block(report);
    REQUIRE(block.size() == 41U);   // P6-09d 15 (r3): nine hold lines after child_mines
    CHECK(block == case_lines("structures-small-0-512", "report"));
    const auto at = report.find("\n[structures]\n"), sky = report.find("\n[sky]\n"), cre = report.find("\n[creatures]\n");
    REQUIRE(at != std::string::npos);
    REQUIRE(sky != std::string::npos);
    REQUIRE(cre != std::string::npos);
    CHECK(cre < at);
    CHECK(at < sky);
    const std::string none = p609api::world_report(p609api::generated_until(0, 512, p609api::shipped(), "until-creatures", "creatures"));
    CHECK(none.rfind(std::string(REPORT_HEADER) + "\n", 0) == 0);
    CHECK(structures_block(none).empty());
}

TEST_CASE("P6-09 22: render_structure draws one panel per level, the box grown by 6 m at S pixels per metre, alpha 255") {
    P609_REQUIRE_INTEGRATED();
    using namespace col;
    const std::string path = base_path("small");
    const World w = load_world(path);
    std::set<I64> families;
    for (const IRow& s : w.st) {
        if (!families.insert(s[S_FAMILY]).second) continue;   // the first structure of each family
        const I64 id = s[S_ID];
        CAPTURE(id);
        I64 u0 = 1 << 20, v0 = 1 << 20, u1 = -(1 << 20), v1 = -(1 << 20), levels = 0, lowest = 0;
        const auto grow = [&](I64 u, I64 v) {
            u0 = std::min(u0, u);
            v0 = std::min(v0, v);
            u1 = std::max(u1, u);
            v1 = std::max(v1, v);
        };
        for (const IRow& r : w.rooms) {
            if (r[0] != id) continue;
            grow(r[R_U0], r[R_V0]);
            grow(r[R_U1], r[R_V1]);
        }
        for (std::size_t i = 0; i < w.links.size(); ++i) {
            if (w.links[i][0] != id) continue;
            const auto pts = decode_points(w.points[i]);
            REQUIRE(pts.has_value());
            for (const Pt& p : *pts) grow(p.first, p.second);
        }
        for (const IRow& l : w.levels) {
            if (l[0] != id) continue;
            ++levels;
            lowest = std::min(lowest, l[1]);
        }
        for (const int scale : {1, 4}) {
            const auto all = p609api::engine_render(path, id, p609api::ALL_LEVELS, scale);
            REQUIRE(all.has_value());
            const I64 pw = (u1 - u0 + 12) * scale, ph = (v1 - v0 + 12) * scale;
            CHECK(all->width == levels * pw + (levels - 1) * 8);
            CHECK(all->height == ph);
            REQUIRE(all->rgba.size() == static_cast<std::size_t>(all->width) * static_cast<std::size_t>(all->height) * 4U);
            bool opaque = true;
            for (std::size_t i = 3; i < all->rgba.size(); i += 4) opaque = opaque && all->rgba[i] == 255U;
            CHECK(opaque);
            const auto again = p609api::engine_render(path, id, p609api::ALL_LEVELS, scale);
            CHECK(again->rgba == all->rgba);
            const auto one = p609api::engine_render(path, id, static_cast<int>(lowest), scale);
            REQUIRE(one.has_value());
            CHECK(one->width == pw);
            CHECK(one->height == ph);
        }
    }
    CHECK(families.size() >= 4U);
}

}  // TEST_SUITE
