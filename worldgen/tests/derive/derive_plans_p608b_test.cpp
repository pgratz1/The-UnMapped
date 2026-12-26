// P6-08b richer race kits [B] (docs/specs/p6-08b-richer-race-kits.md r1), 25.1 `worldgen-tests-plans-p608b`: the data
// (the new kit fields and ranges, distinct civic entries, absent defaults, 12 and 13), schema 31, the 109 meta keys, the
// reader changes PL0, PL3, PL5, PL6 (audit A1) and PL7 on corrupt copies with the golden file's exact first errors, report
// v14 (19), the decay styles of 8.3, the words and legend rows of 8.2 and 16.
//
// The corrupt copies are those of the reference's `corruptions_055` (p6_08_plans_reference.py --055), applied to the
// stored world by SQL; the expected messages are the golden file's `reader` lines. Every case that reads an engine
// world needs generator 0.55.0 and UNMAPPED_P608B_API; the cases on the golden and fixture files run now.

#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>
#include <sqlite3.h>

#include "../db_test_support.hpp"
#include "p6_08b_api.hpp"
#include "worldgen/inspect/report.hpp"

namespace {

using namespace p608b_f;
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
    static const std::string p = p608bapi::generated(0, 512, p608bapi::plans_content("small"), "small-0");
    return p;
}
struct Corrupt {
    std::string name, sql;
};
// The reference's corruptions (P6-08's list without kind_11, which is a tunnel at schema 31), then corruptions_055's.
std::vector<Corrupt> corruptions(const World& w) {
    std::vector<Corrupt> out;
    const auto first_of = [&](auto&& pred) -> const Part* {
        for (const Part& p : w.parts) {
            if (pred(p)) return &p;
        }
        return nullptr;
    };
    const auto first = [&](I64 kind) -> const Part& {
        const Part* p = first_of([kind](const Part& q) { return q.kind == kind; });
        REQUIRE_MESSAGE(p != nullptr, "no part of kind " << kind);
        return *p;
    };
    const auto where = [](const Part& p) { return " WHERE plan = " + d(p.plan) + " AND seq = " + d(p.seq); };
    const auto meta_set = [](const std::string& k, const std::string& v) { return "UPDATE meta SET value = '" + v + "' WHERE key = '" + k + "'"; };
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
    out.push_back({"no_plans_stage_rows", meta_set("stages", stages)});
    out.push_back({"kit_missing", "DELETE FROM plan_kit WHERE race = " + d(w.plan_rows.front()[3].integer)});
    out.push_back({"row_deleted", "DELETE FROM site_plan WHERE id = 3"});
    out.push_back({"owner_type", "UPDATE site_plan SET owner_type = 9 WHERE id = 2"});
    out.push_back({"bad_unit", "UPDATE site_plan SET unit = 999 WHERE id = 1"});
    out.push_back({"bad_axis", "UPDATE site_plan SET axis = 16 WHERE id = 1"});
    out.push_back({"bad_walled", "UPDATE site_plan SET walled = 2 WHERE id = 1"});
    out.push_back({"bad_year", "UPDATE site_plan SET year = 1 WHERE id = 1"});
    out.push_back({"blob_trailing", "UPDATE plan_part SET points = x'" + hex(gate.blob) + "00'" + where(gate)});
    out.push_back({"gate_use", "UPDATE plan_part SET use = 7" + where(gate)});
    out.push_back({"gate_one_point", "UPDATE plan_part SET points = x'" + hex(encode_points({gate.pts.front()})) + "'" + where(gate)});
    out.push_back({"no_footprint", "UPDATE plan_part SET kind = 8, use = 2" + where(fp)});
    out.push_back({"gate_ref", "UPDATE plan_part SET ref = 999999" + where(gate)});
    if (const Part* p = first_of([](const Part& q) { return q.kind == 4 && q.use == 3; })) out.push_back({"field_gate_ref", "UPDATE plan_part SET ref = 1" + where(*p)});
    out.push_back({"meta_counter", meta_set("plans.rays_cut", d(std::stoll(w.meta.at("plans.rays_cut")) + 1))});
    Bytes rays30;
    for (const auto& r : w.kit_rows) {
        if (r[0].integer == kit0) rays30.assign(r[3].bytes.begin(), r[3].bytes.begin() + 30);
    }
    out.push_back({"kit_rays_short", "UPDATE plan_kit SET rays = x'" + hex(rays30) + "' WHERE race = " + d(kit0)});
    out.push_back({"kit_size_in_range", "UPDATE plan_kit SET size = 500 WHERE race = " + d(kit0)});
    out.push_back({"street_moved", "UPDATE plan_part SET points = x'" + hex(encode_points(moved)) + "'" + where(street)});
    // corruptions_055. end_year: the reference moves the history tables' end year by +1. In a world file both E of
    // plans_end_year and the tables' end year read meta history_end_year, and the world reader refuses a value that
    // differs from param.history_span before any plan check, so PL0 cannot be reached from a file (integration R-9):
    // the case is checked by the reference only.
    out.push_back({"kind_13", "UPDATE plan_part SET kind = 13" + where(gate)});
    const auto first_in_plan = [&](I64 plan, I64 kind) {
        const Part* p = first_of([plan, kind](const Part& q) { return q.plan == plan && q.kind == kind; });
        REQUIRE(p != nullptr);
        return p->seq;
    };
    if (const Part* lr = first_of([](const Part& q) { return q.kind == 12; })) {
        out.push_back({"lot_use_high", "UPDATE plan_part SET use = " + d(std::stoll(w.meta.at("plans.lot_run_max")) + 1) + where(*lr)});
        out.push_back({"lot_width", "UPDATE plan_part SET width = 2" + where(*lr)});
        out.push_back({"lot_ref_plot", "UPDATE plan_part SET ref = " + d(first_in_plan(lr->plan, 7)) + where(*lr)});
        std::vector<Pt> q = lr->pts;
        for (Pt& x : q) x.first += 2;
        out.push_back({"lot_moved", "UPDATE plan_part SET points = x'" + hex(encode_points(q)) + "'" + where(*lr)});
    }
    if (const Part* tn = first_of([](const Part& q) { return q.kind == 11; })) {
        out.push_back({"tunnel_width0", "UPDATE plan_part SET width = 0" + where(*tn)});
        std::vector<Pt> q = tn->pts;
        q.push_back(q.back());
        out.push_back({"tunnel_three_points", "UPDATE plan_part SET points = x'" + hex(encode_points(q)) + "'" + where(*tn)});
        out.push_back({"tunnel_ref_street", "UPDATE plan_part SET ref = " + d(first_in_plan(tn->plan, 5)) + where(*tn)});
    }
    if (const Part* al = first_of([](const Part& q) { return q.kind == 5 && q.use == 6; }))
        out.push_back({"access_ref_footprint", "UPDATE plan_part SET ref = " + d(first_in_plan(al->plan, 1)) + where(*al)});
    if (const Part* cv = first_of([](const Part& q) { return q.kind == 7 && q.use >= 17 && q.use <= 23; }))
        out.push_back({"civic_ref", "UPDATE plan_part SET ref = 1" + where(*cv)});
    const std::string& cb = w.kit_rows.front()[kit_col("civic")].bytes;
    const Bytes civic(cb.begin(), cb.end());
    out.push_back({"kit_civic_short", "UPDATE plan_kit SET civic = x'" + hex(Bytes(civic.begin(), civic.begin() + 10)) + "' WHERE race = " + d(kit0)});
    out.push_back({"kit_tunnel_1", "UPDATE plan_kit SET tunnel = 1 WHERE race = " + d(kit0)});
    Bytes dup = civic;
    if (dup[0] == 0 && dup[1] == 0) dup[0] = 17;
    dup[2] = dup[0];
    dup[3] = dup[1];
    out.push_back({"kit_civic_dup", "UPDATE plan_kit SET civic = x'" + hex(dup) + "' WHERE race = " + d(kit0)});
    const I64 rmax = std::stoll(w.meta.at("plans.r_max_town"));
    out.push_back({"meta_rmin_above_rmax", meta_set("plans.r_min_town", d(rmax + 2))});
    out.push_back({"meta_centre_step_range", meta_set("plans.centre_step_m", "33")});
    out.push_back({"meta_recentred", meta_set("plans.recentred", d(std::stoll(w.meta.at("plans.recentred")) + 1))});
    out.push_back({"meta_lot_run_max_range", meta_set("plans.lot_run_max", "33")});
    return out;
}

std::vector<std::string> fields_of(const std::string& prefix) {
    std::vector<std::string> out;
    for (const std::string& l : golden_b(prefix)) out.push_back(l.substr(prefix.size(), l.find(' ', prefix.size()) - prefix.size()));
    return out;
}

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-08b 12, 13 (golden file): 42 kit fields, 100 tuning fields, 109 meta keys in key order") {
    CHECK(golden_b("kit_field ").size() == 42U);
    CHECK(golden_b("field ").size() == 100U);
    CHECK(golden_b("absent ").size() == 26U);
    CHECK(golden_b("absent_kit ").size() == 9U);
    std::set<std::string> keys;
    for (const std::string& f : fields_of("field ")) keys.insert("plans." + f);
    for (const std::string& c : counters()) keys.insert("plans." + c);
    CHECK(keys.size() == 109U);
    CHECK(std::vector<std::string>(keys.begin(), keys.end()) == fields_of("meta_key "));
    // the 74 fields of P6-08 keep their names and order at the head of the list (13)
    const auto f = fields_of("field ");
    REQUIRE(f.size() >= 74U);
    for (std::size_t i = 0; i < 74; ++i) CHECK(f[i] == tuning_fields()[i].name);
    CHECK(golden_b("constant ") == std::vector<std::string>{"constant version 0.55.0", "constant schema 31", "constant report_header # worldgen report v14",
                                                              "constant streams 170"});
}

TEST_CASE("P6-08b 25.4 (fixture files): each fixture holds the shipped values with the golden's edits; plans-054 lacks every new field") {
    std::map<std::string, I64> shipped;
    for (const std::string& l : golden_b("field ")) {
        std::istringstream in(l.substr(6));
        std::string n;
        I64 lo = 0, hi = 0, v = 0;
        in >> n >> lo >> hi >> v;
        shipped[n] = v;
    }
    for (const std::string& fx : p608bapi::fixtures()) {
        CAPTURE(fx);
        const Tuning t = p608bapi::fixture_tuning(fx);
        if (fx == "054") {
            CHECK(t.size() == 74U);
            for (const std::string& n : p608bapi::new_tuning_fields()) CHECK(t.count(n) == 0U);
            for (const auto& [key, k] : p608bapi::fixture_kits(fx)) {
                CHECK(k.size() == 33U);
                for (const std::string& n : p608bapi::new_kit_fields()) CHECK(k.count(n) == 0U);
            }
            continue;
        }
        CHECK(t.size() == 100U);
        std::map<std::string, I64> want = shipped;
        for (const std::string& l : golden_b("fixture " + fx + " ")) {
            std::istringstream in(l.substr(9 + fx.size()));
            std::string n;
            I64 v = 0;
            in >> n >> v;
            want[n] = v;
        }
        CHECK(std::map<std::string, I64>(t.begin(), t.end()) == want);
        for (const auto& [key, k] : p608bapi::fixture_kits(fx)) CHECK(k.size() == 42U);
    }
}

TEST_CASE("P6-08b 12, 13: the shipped data and plans-054 give the golden's fields; absent fields take their absent values") {
    P608B_REQUIRE_INTEGRATED();
    const Tuning t = p608api::tuning_of(p608api::shipped());
    for (const std::string& l : golden_b("field ")) {
        std::istringstream in(l.substr(6));
        std::string n;
        I64 lo = 0, hi = 0, v = 0;
        in >> n >> lo >> hi >> v;
        CAPTURE(n);
        REQUIRE(t.count(n) == 1U);
        CHECK(t.at(n) == v);
    }
    const Tuning t054 = p608api::tuning_of(p608bapi::plans_content("054"));
    for (const std::string& l : golden_b("absent ")) {
        std::istringstream in(l.substr(7));
        std::string n;
        I64 v = 0;
        in >> n >> v;
        CAPTURE(n);
        CHECK(t054.at(n) == v);
    }
    const auto k054 = p608api::kits_of(p608bapi::plans_content("054"));
    for (const std::string& l : golden_b("absent_kit ")) {
        std::istringstream in(l.substr(11));
        std::string n;
        I64 v = 0;
        in >> n >> v;
        for (const auto& [key, k] : k054) CHECK(k.at(n) == v);
    }
    CHECK(p608api::data_messages(source_path("game/data")).empty());
    for (const char* fx : {"frontage-off", "floor", "sliver"}) {   // whole fixture roots pass the data checks
        CAPTURE(fx);
        dbtest::TempDir tmp(std::string("p608b-fx-") + fx);
        const fs::path root = tmp.path() / "data";
        fs::copy(fs::path(source_path("game/data")), root, fs::copy_options::recursive);
        fs::copy(fs::path(p608bapi::fixture_root(fx)), root, fs::copy_options::recursive | fs::copy_options::overwrite_existing);
        CHECK(p608api::data_messages(root.string()).empty());
    }
}

TEST_CASE("P6-08b 12: plan_kit_values refuses lot_w 1 to 3, tunnel 1, a civic use below 17 and repeated civic entries") {
    P608B_REQUIRE_INTEGRATED();
    dbtest::TempDir tmp("p608b-data");
    const fs::path root = tmp.path() / "data";
    fs::copy(fs::path(source_path("game/data")), root, fs::copy_options::recursive);
    const fs::path human = root / "plan_kits" / "human.toml";
    std::string text;
    {
        std::ifstream in(human);
        std::stringstream ss;
        ss << in.rdbuf();
        text = ss.str();
    }
    const auto with = [&](const std::string& k, const std::string& v) {
        std::string t = text;
        const std::size_t a = t.find("\n" + k + " = ");
        REQUIRE_MESSAGE(a != std::string::npos, k << " is not in the shipped human kit");
        const std::size_t b = t.find('\n', a + 1);
        t = t.substr(0, a + 1) + k + " = " + v + t.substr(b);
        std::ofstream(human, std::ios::binary) << t;
        return p608api::data_messages(root.string());
    };
    for (const auto& [k, v] : std::vector<std::pair<std::string, std::string>>{{"lot_w", "3"}, {"lot_w", "25"}, {"tunnel", "1"}, {"tunnel", "9"}, {"civic_1", "16"},
                                                                               {"civic_2", "17"}, {"lot_d", "3"}}) {
        CAPTURE(k);
        CAPTURE(v);
        CHECK_FALSE(with(k, v).empty());
    }
    for (const auto& [k, v] : std::vector<std::pair<std::string, std::string>>{{"lot_w", "0"}, {"lot_w", "4"}, {"tunnel", "2"}, {"civic_6", "0"}}) {
        CAPTURE(k);
        CHECK(with(k, v).empty());
    }
    std::ofstream(human, std::ios::binary) << text;
    CHECK(p608api::data_messages(root.string()).empty());
}

TEST_CASE("P6-08b 15, 16: schema 31, the 109 meta keys, the 24-column kit table with a 12-byte civic blob, the meta tuning") {
    P608B_RETIRED_AT_056();   // P6-08c integration: superseded at 0.56.0
    P608B_REQUIRE_INTEGRATED();
    const std::string& path = reader_world();
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    CHECK(opened.value().schema_version() == SCHEMA_B);
    const World w = load_world(path);
    CHECK(w.stages.back() == "matter");   // P6-08a 3 [r2]: hooks runs last;
    std::vector<std::string> keys;
    for (const auto& [k, v] : w.meta) {
        if (k.rfind("plans.", 0) == 0) keys.push_back(k);
    }
    CHECK(keys == fields_of("meta_key "));
    for (const auto& r : w.kit_rows) {
        REQUIRE(r.size() == 24U);
        CHECK(r[kit_col("civic")].bytes.size() == 12U);
    }
    const auto t = p608api::meta_tuning(path);
    REQUIRE(t.has_value());
    CHECK(*t == p608api::tuning_of(p608api::shipped()));
    CHECK(p608api::index_problem(path).empty());
    const auto e = p608bapi::engine_end_year(path);
    REQUIRE(e.has_value());
    CHECK(*e == w.E);
}

TEST_CASE("P6-08b 9, 17: PL0, PL3, PL5, PL6 (A1) and PL7 on corrupt copies give the golden's first error") {
    P608B_RETIRED_AT_056();   // P6-08c integration: superseded at 0.56.0
    P608B_REQUIRE_INTEGRATED();
    const World w = load_world(reader_world());
    const auto cs = corruptions(w);
    const std::vector<std::string> want = golden_b("reader ");
    std::map<std::string, std::string> by_name;
    for (const std::string& l : want) by_name[l.substr(7, l.find(' ', 7) - 7)] = l;
    CHECK(cs.size() + 1U == want.size());   // integration R-9: the golden's end_year case is the reference's only
    CHECK(by_name.count("end_year") == 1U);
    dbtest::TempDir tmp("p608b-reader");
    for (const Corrupt& c : cs) {
        CAPTURE(c.name);
        REQUIRE(by_name.count(c.name) == 1U);
        const std::string copy = tmp.file(c.name + ".db");
        fs::copy_file(fs::path(reader_world()), fs::path(copy));
        sql(copy, c.sql);
        CHECK(("reader " + c.name + " " + p608api::index_problem(copy)) == by_name[c.name]);
    }
}

TEST_CASE("P6-08b 19: report v14 appends the twelve lines to [plans] in order, the v13 lines unchanged") {
    P608B_RETIRED_AT_056();   // P6-08c integration: superseded at 0.56.0
    P608B_REQUIRE_INTEGRATED();
    auto opened = worldgen::db::WorldReader::open(reader_world());
    REQUIRE(opened.ok());
    const auto rep = worldgen::inspect::build_report(opened.value());
    REQUIRE(rep.ok());
    const std::string& t = rep.value();
    CHECK(t.rfind(std::string(REPORT_HEADER_B) + "\n", 0) == 0);
    const std::size_t at = t.find("\n[plans]\n");
    REQUIRE(at != std::string::npos);
    std::vector<std::string> keys;
    std::istringstream in(t.substr(at + 9));
    for (std::string l; std::getline(in, l);) {
        if (!l.empty()) keys.push_back(l.substr(0, l.find(" = ")));
    }
    CHECK(keys == std::vector<std::string>{"plans",        "standing",       "ruins",          "by_kit",           "two_kit",             "mixed",
                                           "walled",       "gates",          "field_gates",    "streets",          "lanes",               "bridges",
                                           "landmarks",    "landmarks_unplaced", "across_p50", "across_max",       "rays_cut_permille",   "quays",
                                           "landings",     "empty",          "floor_applied",  "parts",            "point_bytes",         "recentred",
                                           "squares",      "civic",          "civic_unplaced", "floor_missed",     "access_lanes",        "landmarks_by_access",
                                           "landmarks_unreached", "tunnels", "lot_rows",       "lots",             "lots_p50_town"});
}

TEST_CASE("P6-08b 8.3: plan_decay_style gives the table of 8.3") {
    P608B_REQUIRE_INTEGRATED();
    // {fill16, plot16, wall_mod, wall_keep_lt, street_dotted, streets, plots_filled} (B-27: wall_mod and wall_keep_lt read
    // as "(i div 6) mod wall_mod < wall_keep_lt"; decay 0 keeps every sample)
    CHECK(p608bapi::decay_style(0) == std::vector<I64>{16, 16, 1, 1, 0, 1, 1});
    // P6-08d: rows 1 and 2 as replaced by 8.5 (a) [D] (fill16 8 and 4, plots 10/16 and 6/16, decay 2 dotted streets)
    CHECK(p608bapi::decay_style(1) == std::vector<I64>{8, 10, 6, 5, 0, 1, 1});
    CHECK(p608bapi::decay_style(2) == std::vector<I64>{4, 6, 3, 2, 1, 1, 1});
    CHECK(p608bapi::decay_style(3) == std::vector<I64>{0, 16, 2, 1, 1, 1, 0});   // "outline only": at full strength (B-27)
    CHECK(p608bapi::decay_style(4) == std::vector<I64>{0, 8, 4, 1, 0, 0, 0});
}

TEST_CASE("P6-08b 8.2, 16: part and use words and the legend's new rows") {
    P608B_REQUIRE_INTEGRATED();
    const auto pw = p608bapi::part_words();
    REQUIRE(pw.size() == 12U);
    CHECK(pw[10] == "tunnel");
    CHECK(pw[11] == "lot row");
    CHECK(p608bapi::use_words() == std::vector<std::string>{"access", "market", "hall", "inn", "well", "smithy", "granary", "wayshrine"});
    const auto lg = p608bapi::legend_labels();
    for (const char* l : {"lot row", "access lane", "tunnel", "hall below", "below", "market", "hall", "inn", "well", "smithy", "granary", "wayshrine"}) {
        CAPTURE(l);
        CHECK(std::find(lg.begin(), lg.end(), std::string(l)) != lg.end());
    }
}

TEST_CASE("P6-08b 16: PlanIndex lots, tunnel_of and fronts agree with the stored parts and the port") {
    P608B_RETIRED_AT_056();   // P6-08c integration: superseded at 0.56.0
    P608B_REQUIRE_INTEGRATED();
    const std::string& path = reader_world();
    const World w = load_world(path);
    std::map<I64, I64> lots;
    for (const Part& p : w.parts) {
        if (p.kind == 12) lots[p.plan] += p.use;
    }
    for (const auto& r : w.plan_rows) CHECK(p608bapi::index_lots(path, r[0].integer) == (lots.count(r[0].integer) ? lots[r[0].integer] : 0));
    for (const Part& p : w.parts) {
        if (p.kind != 11 || p.use != 1) continue;
        CHECK(p608bapi::index_tunnel_of(path, p.plan, p.ref) == p.seq);
    }
    const I64 fm = meta_int(w, "plans.front_m", 3);
    std::size_t n = 0;
    for (const auto& row : w.plan_rows) {
        PlanView v;
        v.parts = w.parts_of(row[0].integer);
        if (v.parts.empty() || n > 12) continue;
        ++n;
        v.O = {16 * row[6].integer + 8, 16 * row[7].integer + 8};
        v.C = {row[9].integer, row[10].integer};
        v.V = v.parts[0]->pts;
        REQUIRE(ring_of(w, row, v));
        for (std::size_t i = 0; i < v.parts.size(); ++i) {
            if (v.parts[i]->kind != 7 && v.parts[i]->kind != 12) continue;
            CAPTURE(row[0].integer);
            CAPTURE(i + 1);
            CHECK(p608bapi::index_fronts(path, row[0].integer, static_cast<I64>(i + 1)) == part_fronts(v, i, fm));
        }
    }
}

}  // TEST_SUITE
