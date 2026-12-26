// P6-08 settlement plans (docs/specs/p6-08-settlement-plans.md r3a), 27.1 `worldgen-tests-plans`: the data (14, 15) and
// its checks `plan_kits_races` and `plans_order`, schema 30, the meta keys (16), the reader checks PL0 to PL7 (18) on
// corrupt copies of a generated world with their exact messages and first-error order, and report v13 (20).
//
// The corrupt copies are those of the reference's `corruptions` (p6_08_plans_reference.py), applied to the stored world
// by SQL; the expected messages are the golden file's `reader` lines, which the reference's model reader gives. Every case
// needs generator 0.54.0 and UNMAPPED_P608A_API.

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>
#include <sqlite3.h>

#include "../db_test_support.hpp"
#include "p6_08_api.hpp"
#include "worldgen/inspect/report.hpp"

namespace {

using namespace p608_f;
namespace fs = std::filesystem;

void sql(const std::string& path, const std::string& text) {
    sqlite3* db = nullptr;
    REQUIRE(sqlite3_open_v2(path.c_str(), &db, SQLITE_OPEN_READWRITE, nullptr) == SQLITE_OK);
    char* err = nullptr;
    const int rc = sqlite3_exec(db, text.c_str(), nullptr, nullptr, &err);
    const std::string msg = err ? err : "";
    sqlite3_free(err);
    sqlite3_close(db);
    REQUIRE_MESSAGE(rc == SQLITE_OK, text << ": " << msg);
}

// The reader case world (plans-small seed 0 at 512) and a corrupt copy of it.
const std::string& reader_world() {
    static const std::string p = p608api::generated(0, 512, p608api::plans_content("small"), "small-0");
    return p;
}
struct Corrupt {
    std::string name, sql;
};
std::vector<Corrupt> corruptions(const World& w) {
    std::vector<Corrupt> out;
    const auto first = [&](I64 kind) -> const Part& {
        for (const Part& p : w.parts) {
            if (p.kind == kind) return p;
        }
        FAIL("no part of kind " << kind);
        return w.parts.front();
    };
    const auto where = [](const Part& p) { return " WHERE plan = " + d(p.plan) + " AND seq = " + d(p.seq); };
    std::string stages;
    for (const std::string& s : w.stages) {
        if (s != "plans") stages += (stages.empty() ? "" : ",") + s;
    }
    const I64 kit0 = w.kit_rows.front()[0].integer;
    const Part& gate = first(4);
    const Part& street = first(5);
    const Part& fp = first(1);
    std::vector<Pt> moved = street.pts;
    moved.back().first += 2;
    out.push_back({"no_plans_stage_rows", "UPDATE meta SET value = '" + stages + "' WHERE key = 'stages'"});
    out.push_back({"kit_missing", "DELETE FROM plan_kit WHERE race = " + d(w.plan_rows.front()[3].integer)});
    out.push_back({"row_deleted", "DELETE FROM site_plan WHERE id = 3"});
    out.push_back({"owner_type", "UPDATE site_plan SET owner_type = 9 WHERE id = 2"});
    out.push_back({"bad_unit", "UPDATE site_plan SET unit = 999 WHERE id = 1"});
    out.push_back({"bad_axis", "UPDATE site_plan SET axis = 16 WHERE id = 1"});
    out.push_back({"bad_walled", "UPDATE site_plan SET walled = 2 WHERE id = 1"});
    out.push_back({"bad_year", "UPDATE site_plan SET year = 1 WHERE id = 1"});
    out.push_back({"blob_trailing", "UPDATE plan_part SET points = x'" + hex(gate.blob) + "00'" + where(gate)});
    out.push_back({"kind_11", "UPDATE plan_part SET kind = 11" + where(gate)});
    out.push_back({"gate_use", "UPDATE plan_part SET use = 7" + where(gate)});
    out.push_back({"gate_one_point", "UPDATE plan_part SET points = x'" + hex(encode_points({gate.pts.front()})) + "'" + where(gate)});
    out.push_back({"no_footprint", "UPDATE plan_part SET kind = 8, use = 2" + where(fp)});
    out.push_back({"gate_ref", "UPDATE plan_part SET ref = 999999" + where(gate)});
    for (const Part& p : w.parts) {   // r3: a field gate (use 3) must have ref 0 (PL5)
        if (p.kind == 4 && p.use == 3) {
            out.push_back({"field_gate_ref", "UPDATE plan_part SET ref = 1" + where(p)});
            break;
        }
    }
    out.push_back({"meta_counter", "UPDATE meta SET value = '" + d(std::stoll(w.meta.at("plans.rays_cut")) + 1) + "' WHERE key = 'plans.rays_cut'"});
    Bytes rays30;
    for (const auto& r : w.kit_rows) {
        if (r[0].integer == kit0) rays30.assign(r[3].bytes.begin(), r[3].bytes.begin() + 30);
    }
    out.push_back({"kit_rays_short", "UPDATE plan_kit SET rays = x'" + hex(rays30) + "' WHERE race = " + d(kit0)});
    out.push_back({"kit_size_in_range", "UPDATE plan_kit SET size = 500 WHERE race = " + d(kit0)});
    out.push_back({"street_moved", "UPDATE plan_part SET points = x'" + hex(encode_points(moved)) + "'" + where(street)});
    return out;
}

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-08 14, 15: the shipped data holds the port's kits and tuning") {
    P608_RETIRED_AT_055();
    P608A_REQUIRE_INTEGRATED();
    CHECK(p608api::tuning_of(p608api::shipped()) == shipped_tuning());
    CHECK(p608api::kits_of(p608api::shipped()) == shipped_kits());
    CHECK(p608api::data_messages(source_path("game/data")).empty());
}

TEST_CASE("P6-08 14, 15: the data checks plan_kits_races and plans_order give the spec's messages") {
    P608A_REQUIRE_INTEGRATED();
    dbtest::TempDir tmp("p608-data");
    const fs::path root = tmp.path() / "data";
    fs::copy(fs::path(source_path("game/data")), root, fs::copy_options::recursive);
    {   // a race without a kit
        fs::remove(root / "plan_kits" / "orc.toml");
        const auto m = p608api::data_messages(root.string());
        REQUIRE_FALSE(m.empty());
        CHECK(m.front() == "plan_kit: no kit for race 'orc'");
        fs::copy_file(fs::path(source_path("game/data/plan_kits/orc.toml")), root / "plan_kits" / "orc.toml");
    }
    {   // slots not ascending and decay years not ascending: both messages, joined by "; " in the order of 15
        std::ifstream in(root / "derive" / "plans.toml");
        std::stringstream ss;
        ss << in.rdbuf();
        std::string t = ss.str();
        const auto put = [&t](const std::string& k, const std::string& v) {
            const std::size_t a = t.find("\n" + k + " = ");
            REQUIRE(a != std::string::npos);
            const std::size_t b = t.find('\n', a + 1);
            t = t.substr(0, a + 1) + k + " = " + v + t.substr(b);
        };
        put("slot_1", "700");
        put("decay_years_2", "50");
        std::ofstream(root / "derive" / "plans.toml", std::ios::binary) << t;
        const auto m = p608api::data_messages(root.string());
        REQUIRE_FALSE(m.empty());
        CHECK(m.front() == "plans: slots are not ascending; plans: decay years are not ascending");
    }
}

TEST_CASE("P6-08 16: schema 30, the stage last in meta.stages, and the 78 meta keys") {
    P608_RETIRED_AT_055();
    P608A_REQUIRE_INTEGRATED();
    const std::string& path = reader_world();
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    CHECK(opened.value().schema_version() == SCHEMA);
    const World w = load_world(path);
    REQUIRE_FALSE(w.stages.empty());
    CHECK(w.stages.back() == "matter");   // P6-08a 3 [r2]: hooks runs last;
    std::vector<std::string> keys;
    for (const auto& [k, v] : w.meta) {
        if (k.rfind("plans.", 0) == 0) keys.push_back(k);
    }
    CHECK(keys == meta_keys());
    const auto t = p608api::meta_tuning(path);
    REQUIRE(t.has_value());
    CHECK(*t == shipped_tuning());
    CHECK(p608api::index_problem(path).empty());
}

TEST_CASE("P6-08 18: PL0 to PL7 on corrupt copies give the golden's first error") {
    P608_RETIRED_AT_055();
    P608A_REQUIRE_INTEGRATED();
    const World w = load_world(reader_world());
    const auto cs = corruptions(w);
    const std::vector<std::string> want = golden_with("reader ");
    REQUIRE(want.size() == cs.size());
    dbtest::TempDir tmp("p608-reader");
    for (std::size_t i = 0; i < cs.size(); ++i) {
        CAPTURE(cs[i].name);
        const std::string copy = tmp.file(cs[i].name + ".db");
        fs::copy_file(fs::path(reader_world()), fs::path(copy));
        sql(copy, cs[i].sql);
        const std::string got = p608api::index_problem(copy);
        CHECK(("reader " + cs[i].name + " " + got) == want[i]);
    }
}

TEST_CASE("P6-08 20: report v13 has [plans] last, with the keys in order; a world run --until rock has none") {
    P608_RETIRED_AT_055();
    P608A_REQUIRE_INTEGRATED();
    auto opened = worldgen::db::WorldReader::open(reader_world());
    REQUIRE(opened.ok());
    const auto rep = worldgen::inspect::build_report(opened.value());
    REQUIRE(rep.ok());
    const std::string& t = rep.value();
    CHECK(t.rfind(std::string(REPORT_HEADER) + "\n", 0) == 0);
    const std::size_t at = t.find("\n[plans]\n");
    REQUIRE(at != std::string::npos);
    CHECK(t.find("\n[", at + 1) == std::string::npos);
    std::vector<std::string> keys;
    std::istringstream in(t.substr(at + 9));
    for (std::string l; std::getline(in, l);) {
        if (!l.empty()) keys.push_back(l.substr(0, l.find(" = ")));
    }
    CHECK(keys == std::vector<std::string>{"plans", "standing", "ruins", "by_kit", "two_kit", "mixed", "walled", "gates", "field_gates", "streets",
                                           "lanes", "bridges", "landmarks", "landmarks_unplaced", "across_p50", "across_max", "rays_cut_permille",
                                           "quays", "landings", "empty", "floor_applied", "parts", "point_bytes"});
    const std::string before = p608api::generated_until(0, 512, p608api::shipped(), "until-rock-0", "rock");
    auto o2 = worldgen::db::WorldReader::open(before);
    REQUIRE(o2.ok());
    const auto r2 = worldgen::inspect::build_report(o2.value());
    REQUIRE(r2.ok());
    CHECK(r2.value().find("[plans]") == std::string::npos);
    const World w2 = load_world(before);
    CHECK(w2.plan_rows.empty());
    CHECK(w2.part_rows.empty());
    CHECK(w2.kit_rows.empty());
}

TEST_CASE("P6-08 17: PlanIndex inside and at_cell agree with the port on the stored footprints") {
    P608A_REQUIRE_INTEGRATED();
    const std::string& path = reader_world();
    const World w = load_world(path);
    for (std::size_t i = 0; i < std::min<std::size_t>(w.plan_rows.size(), 8); ++i) {
        const auto& r = w.plan_rows[i];
        const I64 pid = r[0].integer;
        const auto ps = w.parts_of(pid);
        if (ps.empty()) continue;
        const Pt O = {16 * r[6].integer + 8, 16 * r[7].integer + 8}, C = {r[9].integer, r[10].integer};
        for (I64 dv = -60; dv <= 60; dv += 7) {
            for (I64 du = -60; du <= 60; du += 7) {
                const Pt q = {C.first + du, C.second + dv};
                CHECK(p608api::index_inside(path, pid, O.first + q.first, O.second + q.second) == inside(ps[0]->pts, C, q));
            }
        }
        const auto at = p608api::index_at_cell(path, floordiv(O.first + C.first, 16), floordiv(O.second + C.second, 16));
        CHECK(std::find(at.begin(), at.end(), pid) != at.end());
    }
    const auto wd = p608api::words();   // plan_part_word 1..10, decay_word 0..4, wall_kind_word 0..4
    REQUIRE(wd.size() == 20U);
    CHECK(std::vector<std::string>(wd.begin() + 10, wd.begin() + 15) == std::vector<std::string>{"", "fresh", "weathered", "old", "ancient"});
}

}  // TEST_SUITE
