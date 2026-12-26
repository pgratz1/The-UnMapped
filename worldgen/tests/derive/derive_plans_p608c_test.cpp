// P6-08c kit character and the faerie veil [C] (docs/specs/p6-08b-richer-race-kits.md r4, L-C1 to L-C9), 25.6
// `worldgen-tests-plans-p608c`: the data (22 kit fields, 40 tuning fields, ranges, absent defaults; r4 adds gov_m,
// guild_halls, shops and 23 tuning fields, gate_only_mm 500, the gov_m and guild-hall order checks), schema 32, the 157
// meta keys, the reader changes PL0 (A2 guard), PL2, PL3, PL5 (A3), PL6 and the split of 17 (`load` runs PL0 to PL6,
// `verify` runs PL7) on corrupt copies with the golden file's exact first errors, report v15 (19), the words and the
// PlanIndex readers of 16.
//
// The corrupt copies are those of the reference's `corruptions_056` (p6_08_plans_reference.py --056), applied to the
// stored world by SQL; the expected messages are the golden file's `reader <name> load|verify <message>` lines ("-" for
// none). Two of the reference's cases cannot be made in a world file and are the reference's only: `end_year` (R-9: the
// world reader refuses a history_end_year that differs from param.history_span; checked here by the A1 case) and
// `kit_short` (a kit row with 42 columns cannot be stored in a 46-column table). r4 adds the corruptions of uses 31 and 32,
// a lot row's width, the shop flag (`shop_width_cleared` is verify-only), the form column and the r4 kit and meta fields. Every case that reads an engine world
// needs generator 0.56.0 and UNMAPPED_P608C_API; the cases on the golden and fixture files run now.

#include <algorithm>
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
#include "p6_08c_api.hpp"
#include "worldgen/inspect/report.hpp"

namespace {

using namespace p608c_f;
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

// The reader case world (READER_CASE_056: plans-small seed 0 at 512).
const std::string& reader_world() {
    static const std::string p = p608capi::generated(0, 512, p608capi::plans_content("small"), "small-0");
    return p;
}

std::vector<std::string> fields_of(const std::string& prefix) {
    std::vector<std::string> out;
    for (const std::string& l : golden_c(prefix)) out.push_back(l.substr(prefix.size(), l.find(' ', prefix.size()) - prefix.size()));
    return out;
}

struct Corrupt {
    std::string name, sql;
};
// corruptions_056 in the reference's order (end_year and kit_short excepted, see the head comment).
std::vector<Corrupt> corruptions(const World& w) {
    std::vector<Corrupt> out;
    const auto first_of = [&](auto&& pred) -> const Part* {
        for (const Part& p : w.parts) {
            if (pred(p)) return &p;
        }
        return nullptr;
    };
    const auto where = [](const Part& p) { return " WHERE plan = " + d(p.plan) + " AND seq = " + d(p.seq); };
    const auto row_where = [](const std::vector<Cell>& r) { return " WHERE id = " + d(r[0].integer); };
    const auto meta_set = [](const std::string& k, const std::string& v) { return "UPDATE meta SET value = '" + v + "' WHERE key = '" + k + "'"; };
    const auto bump = [&](const std::string& k) { return meta_set(k, d(std::stoll(w.meta.at(k)) + 1)); };
    const std::vector<Cell>* stand = nullptr;
    const std::vector<Cell>* ruin = nullptr;
    for (const auto& r : w.plan_rows) {
        if (stand == nullptr && r[14].integer == 0 && !w.parts_of(r[0].integer).empty()) stand = &r;
        if (ruin == nullptr && r[14].integer > 0) ruin = &r;
    }
    REQUIRE(stand != nullptr);
    out.push_back({"veil_negative", "UPDATE site_plan SET veil = -1" + row_where(*stand)});
    out.push_back({"veil_welcome_below", "UPDATE site_plan SET veil = 30, veil_welcome = 20" + row_where(*stand)});
    out.push_back({"welcome_without_veil", (*stand)[20].integer == 0 ? "UPDATE site_plan SET veil_welcome = 5" + row_where(*stand)
                                                                      : "UPDATE site_plan SET veil = 0" + row_where(*stand)});
    if (ruin != nullptr) out.push_back({"veil_on_ruin", "UPDATE site_plan SET veil = 10, veil_welcome = 10" + row_where(*ruin)});
    const Part* gate = first_of([](const Part& p) { return p.kind == 4; });
    const Part* st = first_of([](const Part& p) { return p.kind == 5 && p.use == 1; });
    REQUIRE(gate != nullptr);
    REQUIRE(st != nullptr);
    out.push_back({"kind_16", "UPDATE plan_part SET kind = 16" + where(*gate)});
    out.push_back({"street_use_8", "UPDATE plan_part SET use = 8" + where(*st)});
    out.push_back({"arc_ref", "UPDATE plan_part SET use = 7, ref = " + d(st->seq) + where(*st)});
    if (const Part* pl = first_of([](const Part& p) { return p.kind == 7 && p.use >= 17 && p.use <= 23; })) {
        out.push_back({"plot_use_33", "UPDATE plan_part SET use = 33" + where(*pl)});   // r4: 31 and 32 are valid uses
        out.push_back({"gov_ref", "UPDATE plan_part SET use = 31, ref = 99" + where(*pl)});
        out.push_back({"guild_ref_0", "UPDATE plan_part SET use = 32, ref = 0" + where(*pl)});
        out.push_back({"guild_ref_above_max", "UPDATE plan_part SET use = 32, ref = 9" + where(*pl)});
        out.push_back({"great_ref", "UPDATE plan_part SET use = 30, ref = 99" + where(*pl)});
        out.push_back({"chapter_ref", "UPDATE plan_part SET use = 29, ref = 1000000" + where(*pl)});
        out.push_back({"shrine_ref", "UPDATE plan_part SET use = 24, ref = 1000000" + where(*pl)});
        out.push_back({"old_seat_ref", "UPDATE plan_part SET use = 27, ref = 1000000" + where(*pl)});
        out.push_back({"civic_use_changed", "UPDATE plan_part SET use = " + d(pl->use != 17 ? 17 : 18) + where(*pl)});
        std::vector<Pt> q = pl->pts;
        for (Pt& x : q) x.first += 2;
        out.push_back({"plot_moved", "UPDATE plan_part SET points = x'" + hex(encode_points(q)) + "'" + where(*pl)});
    }
    // r4: a repeated guild hall ref (the first two plots of uses 17 to 23 or 32 of the first plan holding two)
    {
        std::map<I64, std::vector<const Part*>> by_plan;
        for (const Part& p : w.parts) {
            if (p.kind == 7 && ((p.use >= 17 && p.use <= 23) || p.use == 32)) by_plan[p.plan].push_back(&p);
        }
        for (const auto& [pid, v] : by_plan) {
            if (v.size() < 2U) continue;
            out.push_back({"guild_ref_repeat", "UPDATE plan_part SET use = 32, ref = 1 WHERE plan = " + d(pid) + " AND seq IN (" + d(v[0]->seq) + ", " + d(v[1]->seq) + ")"});
            break;
        }
    }
    if (const Part* lw = first_of([](const Part& p) { return p.kind == 12; })) out.push_back({"lot_width_2", "UPDATE plan_part SET width = 2" + where(*lw)});
    if (const Part* sh = first_of([](const Part& p) { return p.kind == 12 && p.width == 1; }))
        out.push_back({"shop_width_cleared", "UPDATE plan_part SET width = 0" + where(*sh)});   // verify-only
    if (const Part* ns = first_of([](const Part& p) { return p.kind == 12 && p.width == 0; }))
        out.push_back({"shop_width_set", "UPDATE plan_part SET width = 1" + where(*ns)});
    // r4: the form column (PL2)
    out.push_back({"form_3", "UPDATE site_plan SET form = 3" + row_where(*stand)});
    for (const auto& r : w.plan_rows) {
        if (r[22].integer == 0 && !w.parts_of(r[0].integer).empty()) {
            out.push_back({"form_on_flat_kit", "UPDATE site_plan SET form = 1" + row_where(r)});
            break;
        }
    }
    for (const auto& r : w.plan_rows) {
        if (r[22].integer != 1) continue;
        const I64 pid = r[0].integer;
        const Part* ig = first_of([pid](const Part& p) { return p.plan == pid && (p.kind == 3 || p.kind == 15); });
        if (ig == nullptr) ig = first_of([pid](const Part& p) { return p.plan == pid && p.kind == 4; });   // no wall: its first gate becomes one
        std::string q = "UPDATE site_plan SET form = 2" + row_where(r);
        if (ig != nullptr) q += "; UPDATE plan_part SET kind = 3" + where(*ig);
        out.push_back({"form_2_with_wall", q});
        break;
    }
    if (const Part* tn = first_of([](const Part& p) { return p.kind == 11; })) {
        out.push_back({"tunnel_use_4", "UPDATE plan_part SET use = 4" + where(*tn)});
        out.push_back({"gallery_ref", "UPDATE plan_part SET use = 3, ref = " + d(tn->ref != 0 ? tn->ref : 1) + where(*tn)});
    }
    const Part* al = first_of([](const Part& p) { return p.kind == 5 && p.use == 6; });
    if (al == nullptr) al = first_of([](const Part& p) { return p.kind == 12; });
    if (al != nullptr) out.push_back({"ref_huge", "UPDATE plan_part SET ref = 4611686018427387904" + where(*al)});   // 2^62 (A3)
    if (const Part* tw = first_of([](const Part& p) { return p.kind == 15; })) {
        out.push_back({"tower_ref_street", "UPDATE plan_part SET ref = " + d(st->plan == tw->plan ? st->seq : 1) + where(*tw)});
        out.push_back({"tower_width", "UPDATE plan_part SET width = 2" + where(*tw)});
    }
    if (const Part* tr = first_of([](const Part& p) { return p.kind == 14; })) {
        out.push_back({"trunk_width0", "UPDATE plan_part SET width = 0" + where(*tr)});
        out.push_back({"trunk_use0", "UPDATE plan_part SET use = 0" + where(*tr)});
    }
    if (const Part* te = first_of([](const Part& p) { return p.kind == 13; })) {
        out.push_back({"terrace_two_points", "UPDATE plan_part SET points = x'" + hex(encode_points({te->pts[0], te->pts[1], te->pts[0]})) + "'" + where(*te)});
        out.push_back({"terrace_ref0", "UPDATE plan_part SET ref = 0" + where(*te)});
    }
    if (const Part* lr = first_of([](const Part& p) { return p.kind == 12; })) {
        const Part* plot = first_of([lr](const Part& p) { return p.plan == lr->plan && p.kind == 7; });
        REQUIRE(plot != nullptr);
        out.push_back({"lot_ref_plot", "UPDATE plan_part SET ref = " + d(plot->seq) + where(*lr)});
    }
    out.push_back({"meta_rmax_huge", meta_set("plans.r_max_city", "9223372036854775000")});   // A2: no abort under UBSan
    out.push_back({"meta_needle_500", meta_set("plans.needle_permille", "500")});
    const I64 rmax = std::stoll(w.meta.at("plans.r_max_town"));
    out.push_back({"meta_rmin_above_rmax", meta_set("plans.r_min_town", d(rmax + 2))});
    out.push_back({"meta_key_missing", "DELETE FROM meta WHERE key = 'plans.great_missed'"});
    out.push_back({"meta_empty", bump("plans.empty")});
    for (const char* cn : {"gate_only", "needle_capped", "great_missed", "dwelling_missed", "recentred", "gov_missed", "guild_hall_unplaced", "shop_missed", "needle_undone"})
        out.push_back({std::string("meta_") + cn, bump(std::string("plans.") + cn)});
    out.push_back({"meta_guild_halls_order", meta_set("plans.guild_halls_town", d(std::stoll(w.meta.at("plans.guild_halls_max_town")) + 1))});
    I64 dwarf = -1, human = -1;
    for (const auto& k : w.kit_rows) {
        if (k[1].bytes == "dwarf") dwarf = k[0].integer;
        if (k[1].bytes == "human") human = k[0].integer;
    }
    REQUIRE(dwarf >= 0);
    REQUIRE(human >= 0);
    const auto kit_set = [](const std::string& col, I64 v, I64 race) { return "UPDATE plan_kit SET " + col + " = " + d(v) + " WHERE race = " + d(race); };
    I64 human_great_m = 0;
    for (const auto& k : w.kit_rows) {
        if (k[0].integer == human) human_great_m = k[kit_col_c("great_m")].integer;
    }
    out.push_back({"kit_gov_above_great", kit_set("gov_m", human_great_m + 2, human)});   // r4
    out.push_back({"kit_gate_only_499", kit_set("gate_only_mm", 499, dwarf)});
    out.push_back({"kit_gate_only_500", kit_set("gate_only_mm", 500, dwarf)});
    out.push_back({"kit_guild_halls_2", kit_set("guild_halls", 2, human)});
    out.push_back({"kit_shops_2", kit_set("shops", 2, human)});
    out.push_back({"kit_galleries_3", kit_set("galleries", 3, dwarf)});
    out.push_back({"kit_court_above_1000", kit_set("court_m2k", 340, human)});
    out.push_back({"kit_arc_2_alone", kit_set("arc_2", 500, human)});
    out.push_back({"kit_terrace_500", kit_set("terrace_mm", 500, human)});
    out.push_back({"kit_veil_welcome_low", kit_set("veil_m", 50, human)});
    out.push_back({"kit_great_7", kit_set("great", 7, human)});
    if (const Part* gr = first_of([](const Part& p) { return p.kind == 7 && p.use == 30; })) {
        I64 g = 0;
        for (const auto& k : w.kit_rows) {
            if (k[0].integer == gr->race) g = k[kit_col_c("great")].integer;
        }
        out.push_back({"kit_great_changed", kit_set("great", g % 6 + 1, gr->race)});
    }
    return out;
}

// r5 (25.6b): corruptions_r5 of the reference, in its order, on the r5 reader world (READER5_CASE: plans-small seed 1 at
// 512, which holds a plan with sliver 1 and a link).
const std::string& reader5_world() {
    static const std::string p = p608capi::generated(1, 512, p608capi::plans_content("small"), "small-1");
    return p;
}
I64 floor_half(I64 v) { return v >= 0 ? v / 2 : -((-v + 1) / 2); }
std::vector<Corrupt> corruptions_r5(const World& w) {
    std::vector<Corrupt> out;
    const auto where = [](const Part& p) { return " WHERE plan = " + d(p.plan) + " AND seq = " + d(p.seq); };
    const auto row_where = [](I64 id) { return " WHERE id = " + d(id); };
    const auto pts_sql = [&](const Part& p, const std::vector<Pt>& v) { return "UPDATE plan_part SET points = x'" + hex(encode_points(v)) + "'" + where(p); };
    const Part* link = nullptr;
    for (const Part& p : w.parts) {
        if (link == nullptr && p.kind == 5 && p.use == 8) link = &p;
    }
    REQUIRE(link != nullptr);
    const std::vector<Cell>* lrow = nullptr;
    const std::vector<Cell>* stand = nullptr;
    const std::vector<Cell>* empty = nullptr;
    for (const auto& r : w.plan_rows) {
        const bool has = !w.parts_of(r[0].integer).empty();
        if (r[0].integer == link->plan) lrow = &r;
        if (stand == nullptr && r[23].integer == 0 && has) stand = &r;
        if (empty == nullptr && !has) empty = &r;
    }
    REQUIRE(lrow != nullptr);
    REQUIRE(stand != nullptr);
    const I64 lid = (*lrow)[0].integer, sid = (*lrow)[2].integer;
    const Pt G = link->pts.front();
    out.push_back({"sliver_6", "UPDATE site_plan SET sliver = 6" + row_where(lid)});
    if (empty != nullptr) out.push_back({"sliver_on_empty", "UPDATE site_plan SET sliver = 1" + row_where((*empty)[0].integer)});
    out.push_back({"sliver_far", "UPDATE site_plan SET cx = 242, cy = 0" + row_where(lid)});
    const Part* fp = nullptr;
    for (const Part* p : w.parts_of((*stand)[0].integer)) {
        if (fp == nullptr && p->kind == 1) fp = p;
    }
    REQUIRE(fp != nullptr);
    std::vector<Pt> thin;
    const I64 c0x = (*stand)[9].integer, c0y = (*stand)[10].integer;
    for (int k = 0; k < 16; ++k) thin.push_back(Pt{c0x + (k == 4 ? 2 : k == 12 ? -2 : 0), c0y});
    out.push_back({"sliver0_fails", pts_sql(*fp, thin)});
    out.push_back({"link_use_9", "UPDATE plan_part SET use = 9" + where(*link)});
    out.push_back({"link_3_points", pts_sql(*link, {G, Pt{floor_half(G.first), floor_half(G.second)}, Pt{0, 0}})});
    out.push_back({"link_not_origin", pts_sql(*link, {G, Pt{1, 0}})});
    const Part* main_st = nullptr;
    for (const Part* p : w.parts_of(lid)) {
        if (main_st == nullptr && p->kind == 5 && p->use == 1) main_st = p;
    }
    REQUIRE(main_st != nullptr);
    out.push_back({"two_links", "UPDATE plan_part SET use = 8, points = x'" + hex(link->blob) + "'" + where(*main_st)});
    out.push_back({"link_on_sliver_0", "UPDATE site_plan SET sliver = 0" + row_where(lid)});
    out.push_back({"link_foreign_road", "UPDATE plan_part SET ref = (SELECT id FROM road WHERE from_settlement != " + d(sid) + " AND to_settlement != " + d(sid) +
                                            " ORDER BY id LIMIT 1)" + where(*link)});
    out.push_back({"meta_sliver_moved", "UPDATE meta SET value = '" + d(std::stoll(w.meta.at("plans.sliver_moved")) + 1) + "' WHERE key = 'plans.sliver_moved'"});
    out.push_back({"link_point_moved", pts_sql(*link, {Pt{G.first + 2, G.second}, Pt{0, 0}})});
    for (const Part& p : w.parts) {
        if (p.kind == 6 && p.use != 8) {
            out.push_back({"bridge_use_8", "UPDATE plan_part SET use = 8" + where(p)});
            break;
        }
    }
    return out;
}

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-08c 12, 13 (golden file): 64 kit fields, 150 tuning fields, 172 meta keys in key order, the constants") {
    CHECK(golden_c("kit_field ").size() == 64U);
    CHECK(golden_c("field ").size() == 150U);   // r5: 140 + 10
    CHECK(golden_c("meta_key ").size() == 172U);
    std::set<std::string> keys;
    for (const std::string& f : fields_of("field ")) keys.insert("plans." + f);
    for (const std::string& c : counters_c()) keys.insert("plans." + c);
    CHECK(keys.size() == 172U);
    CHECK(std::vector<std::string>(keys.begin(), keys.end()) == fields_of("meta_key "));
    // the 100 fields of P6-08b and its 42 kit fields keep their names and order at the head of the lists (13)
    const auto f = fields_of("field ");
    const auto kf = fields_of("kit_field ");
    REQUIRE(f.size() == 150U);
    REQUIRE(kf.size() == 64U);
    REQUIRE(new_tuning_fields_c().size() == 50U);
    REQUIRE(new_kit_fields_c().size() == 22U);
    for (std::size_t i = 0; i < 50; ++i) CHECK(f[100 + i] == new_tuning_fields_c()[i]);
    for (std::size_t i = 0; i < 22; ++i) CHECK(kf[42 + i] == new_kit_fields_c()[i]);
    CHECK(kit_columns_c().size() == 46U);
    CHECK(kit_col_c("gov_m") == 43U);
    CHECK(kit_col_c("guild_halls") == 44U);
    CHECK(kit_col_c("shops") == 45U);
    CHECK(counters_c().size() == 22U);   // r5: the five sliver counters
    CHECK(kit_col_c("terrace_mm") == 24U);
    CHECK(kit_col_c("galleries") == 29U);
    CHECK(kit_col_c("great") == 41U);
    CHECK(kit_col_c("great_m") == 42U);
    CHECK(golden_c("constant ") == std::vector<std::string>{"constant version 0.62.0", "constant schema 37", "constant report_header # worldgen report v22",
                                                              "constant streams 185"});   // P6-09 (L-M1)   // P6-08d (L-M1); P6-08a (L-M1)
    CHECK(golden_c("stream ") == std::vector<std::string>{"stream derive.plans.shape 169", "stream derive.plans.layout 170", "stream derive.plans.trunk 171",
                                                            "stream derive.plans.lot 172"});
    CHECK(golden_c("absent ").size() == 50U);
    CHECK(golden_c("absent_kit ").size() == 22U);
    // r4 shipped values (13): towns governed, guild halls and shop rows in towns, cities and fortresses
    const auto shipped_of = [&](const std::string& n) {
        for (const std::string& l : golden_c("field " + n + " ")) return static_cast<I64>(std::stoll(l.substr(l.rfind(' ') + 1)));
        return I64{-1};
    };
    CHECK(shipped_of("gov_town") == 1);
    CHECK(shipped_of("gov_city") == 0);
    CHECK(shipped_of("guild_hall_pop") == 3000);
    CHECK(shipped_of("guild_halls_max_city") == 4);
    CHECK(shipped_of("shop_m") == 40);
    CHECK(shipped_of("shops_city") == 3);
    // r5 shipped values (10.16.7)
    CHECK(shipped_of("sliver_fill_permille") == 250);
    CHECK(shipped_of("sliver_across_hamlet") == 0);
    CHECK(shipped_of("sliver_across_village") == 24);
    CHECK(shipped_of("sliver_across_town") == 40);
    CHECK(shipped_of("sliver_across_city") == 64);
    CHECK(shipped_of("sliver_across_fortress") == 40);
    CHECK(shipped_of("sliver_move_max_m") == 240);
    CHECK(shipped_of("sliver_grade_max") == 4000);
    CHECK(shipped_of("sliver_old_ruins") == 1);
    CHECK(shipped_of("sliver_floor_permille") == 600);
    for (const std::string& n : r5_tuning_fields_c()) {   // absent 0: the r4 plan
        CAPTURE(n);
        CHECK(golden_c("absent " + n + " ") == std::vector<std::string>{"absent " + n + " 0"});
    }
}

TEST_CASE("P6-08c 25.6 (fixture files): each fixture holds the shipped values with the golden's edits; p608c-055 lacks every [C] field") {
    std::map<std::string, I64> shipped;
    for (const std::string& l : golden_c("field ")) {
        std::istringstream in(l.substr(6));
        std::string n;
        I64 lo = 0, hi = 0, v = 0;
        in >> n >> lo >> hi >> v;
        shipped[n] = v;
    }
    for (const std::string& fx : p608capi::fixtures()) {
        CAPTURE(fx);
        const Tuning t = p608capi::fixture_tuning(fx);
        const auto kits = p608capi::fixture_kits(fx);
        if (fx == "055") {
            CHECK(t.size() == 100U);
            for (const std::string& n : new_tuning_fields_c()) CHECK(t.count(n) == 0U);
            for (const auto& [key, k] : kits) {
                CAPTURE(key);
                CHECK(k.size() == 42U);
                for (const std::string& n : new_kit_fields_c()) CHECK(k.count(n) == 0U);
                if (key == "orc") CHECK(k.at("grid") == 24);       // the 0.55.0 values (25.6)
                if (key == "goblin") CHECK(k.at("above") == 600);
                if (key == "faerie") {   // r4: the 0.55.0 civic list
                    CHECK(k.at("civic_2") == 18);
                    CHECK(k.at("civic_3") == 23);
                    CHECK(k.at("civic_4") == 17);
                }
            }
            continue;
        }
        CHECK(t.size() == (fx == "sliver-off" ? 140U : 150U));   // r5: sliver-off lacks the ten r5 fields
        std::map<std::string, I64> want = shipped;
        if (fx == "sliver-off") {
            for (const std::string& n : r5_tuning_fields_c()) {
                CHECK(t.count(n) == 0U);
                want.erase(n);
            }
        }
        for (const std::string& l : golden_c("fixture " + fx + " ")) {
            std::istringstream in(l.substr(9 + fx.size()));
            std::string n;
            in >> n;
            if (n == "kit") continue;
            I64 v = 0;
            in >> v;
            want[n] = v;
        }
        CHECK(std::map<std::string, I64>(t.begin(), t.end()) == want);
        for (const auto& [key, k] : kits) {
            CAPTURE(key);
            CHECK(k.size() == 64U);
            for (const std::string& l : golden_c("fixture " + fx + " kit " + key + " ")) {
                std::istringstream in(l.substr(14 + fx.size() + key.size()));
                std::string n;
                I64 v = 0;
                in >> n >> v;
                CAPTURE(n);
                CHECK(k.at(n) == v);
            }
        }
    }
}

TEST_CASE("P6-08c 12, 13: the shipped data gives the golden's fields and kits; p608c-055 gives the absent values") {
    P608C_REQUIRE_INTEGRATED();
    const Tuning t = p608api::tuning_of(p608api::shipped());
    for (const std::string& l : golden_c("field ")) {
        std::istringstream in(l.substr(6));
        std::string n;
        I64 lo = 0, hi = 0, v = 0;
        in >> n >> lo >> hi >> v;
        CAPTURE(n);
        REQUIRE(t.count(n) == 1U);
        CHECK(t.at(n) == v);
    }
    {   // integration: the spec gives no order for the tuning table (the engine pairs r_min_<kind> and r_max_<kind>); compare as sets
        auto a = p608capi::field_names("derive");
        auto b = fields_of("field ");
        std::sort(a.begin(), a.end());
        std::sort(b.begin(), b.end());
        CHECK(a == b);
    }
    CHECK(p608capi::field_names("plan_kit") == fields_of("kit_field "));
    const auto kits = p608api::kits_of(p608api::shipped());
    for (const std::string& l : golden_c("kit_c ")) {   // kit_c <race> <the 22 new fields in order>
        std::istringstream in(l.substr(6));
        std::string race;
        in >> race;
        CAPTURE(race);
        REQUIRE(kits.count(race) == 1U);
        for (const std::string& n : new_kit_fields_c()) {
            I64 v = 0;
            in >> v;
            CAPTURE(n);
            CHECK(kits.at(race).at(n) == v);
        }
    }
    const Tuning t055 = p608api::tuning_of(p608capi::plans_content("055"));
    for (const std::string& l : golden_c("absent ")) {
        std::istringstream in(l.substr(7));
        std::string n;
        I64 v = 0;
        in >> n >> v;
        CAPTURE(n);
        CHECK(t055.at(n) == v);
    }
    const auto k055 = p608api::kits_of(p608capi::plans_content("055"));
    for (const std::string& l : golden_c("absent_kit ")) {
        std::istringstream in(l.substr(11));
        std::string n;
        I64 v = 0;
        in >> n >> v;
        for (const auto& [key, k] : k055) CHECK(k.at(n) == v);
    }
    CHECK(p608api::data_messages(source_path("game/data")).empty());
    for (const std::string& fx : p608capi::fixtures()) {   // whole fixture roots pass the data checks
        if (fx == "small") continue;
        CAPTURE(fx);
        dbtest::TempDir tmp("p608c-fx-" + fx);
        const fs::path root = tmp.path() / "data";
        fs::copy(fs::path(source_path("game/data")), root, fs::copy_options::recursive);
        fs::copy(fs::path(p608capi::fixture_root(fx)), root, fs::copy_options::recursive | fs::copy_options::overwrite_existing);
        CHECK(p608api::data_messages(root.string()).empty());
    }
}

TEST_CASE("P6-08c 12: plan_kit_values refuses the [C] values and combinations, each message naming its field; the bounds pass") {
    P608C_REQUIRE_INTEGRATED();
    dbtest::TempDir tmp("p608c-data");
    const fs::path root = tmp.path() / "data";
    fs::copy(fs::path(source_path("game/data")), root, fs::copy_options::recursive);
    // Edits a shipped kit file: each pair replaces the field's line, or appends it when the kit leaves it out (absent).
    const auto with = [&](const std::string& kit, const std::vector<std::pair<std::string, std::string>>& kv) {
        const fs::path file = root / "plan_kits" / (kit + ".toml");
        std::string text;
        {
            std::ifstream in(file, std::ios::binary);
            std::stringstream ss;
            ss << in.rdbuf();
            text = ss.str();
        }
        const std::string keep = text;
        for (const auto& [k, v] : kv) {
            const std::size_t a2 = text.find("\n" + k + " = ");
            if (a2 == std::string::npos) {
                text += k + " = " + v + "\n";
            } else {
                const std::size_t b2 = text.find('\n', a2 + 1);
                text = text.substr(0, a2 + 1) + k + " = " + v + text.substr(b2);
            }
        }
        { std::ofstream(file, std::ios::binary) << text; }
        const auto msgs = p608api::data_messages(root.string());
        { std::ofstream(file, std::ios::binary) << keep; }
        return msgs;
    };
    using KV = std::vector<std::pair<std::string, std::string>>;
    struct Bad {
        std::string kit, field;
        KV kv;
    };
    const std::vector<Bad> bad = {
        {"human", "terrace_mm", {{"terrace_mm", "999"}}},       {"human", "terrace_mm", {{"terrace_mm", "20001"}}},
        {"dwarf", "gate_only_mm", {{"gate_only_mm", "499"}}},   {"human", "arc", {{"arc", "199"}}},   // r4: 0 or 500..100000
        {"human", "arc", {{"arc", "901"}}},                     {"human", "arc_2", {{"arc", "0"}, {"arc_2", "500"}}},
        {"goblin", "arc_2", {{"arc", "600"}, {"arc_2", "600"}}}, {"faerie", "trunk_gap_m", {{"trunk_gap_m", "3"}}},
        {"faerie", "trunk_gap_m", {{"trunk_gap_m", "33"}}},     {"dwarf", "court_m2k", {{"court_m2k", "9"}}},
        {"dwarf", "court_m2k", {{"court_m2k", "2001"}}},        {"human", "court_m2k", {{"court_m2k", "340"}}},   // above 1000
        {"dwarf", "court_max", {{"court_max", "200"}}},         // court_max below above
        {"dwarf", "galleries", {{"galleries", "3"}}},           {"human", "galleries", {{"galleries", "2"}}},     // not a below kit
        {"human", "great", {{"great", "7"}}},                   {"human", "veil_welcome_m", {{"veil_m", "50"}, {"veil_welcome_m", "20"}}},
        {"human", "gov_m", {{"great_m", "16"}, {"gov_m", "18"}}},   // r4: plan_kit: gov_m is above great_m
        {"human", "gov_m", {{"gov_m", "5"}}},                       {"human", "gov_m", {{"gov_m", "49"}}},
        {"human", "guild_halls", {{"guild_halls", "2"}}},           {"human", "shops", {{"shops", "2"}}},
    };
    for (const Bad& b : bad) {
        CAPTURE(b.kit);
        CAPTURE(b.field);
        CAPTURE(b.kv.back().second);
        const auto msgs = with(b.kit, b.kv);
        REQUIRE_FALSE(msgs.empty());
        CHECK(msgs.front().find(b.field) != std::string::npos);
    }
    const std::vector<std::pair<std::string, KV>> good = {
        {"human", {{"terrace_mm", "0"}}},  {"human", {{"terrace_mm", "1000"}}}, {"human", {{"terrace_mm", "20000"}}}, {"dwarf", {{"gate_only_mm", "2000"}}},
        {"goblin", {{"arc", "200"}, {"arc_2", "900"}}}, {"faerie", {{"trunk_gap_m", "4"}}}, {"faerie", {{"trunk_gap_m", "32"}}},
        {"dwarf", {{"court_m2k", "10"}}}, {"dwarf", {{"galleries", "16"}}}, {"human", {{"great", "0"}}}, {"human", {{"great", "6"}}},
        {"human", {{"veil_m", "50"}, {"veil_welcome_m", "50"}}}, {"dwarf", {{"gate_only_mm", "500"}}}, {"dwarf", {{"gate_only_mm", "0"}}},
        {"human", {{"great_m", "16"}, {"gov_m", "16"}}}, {"human", {{"guild_halls", "0"}}}, {"human", {{"shops", "0"}}}};
    for (const auto& [kit, kv] : good) {
        CAPTURE(kit);
        CAPTURE(kv.front().first);
        CHECK(with(kit, kv).empty());
    }
    CHECK(p608api::data_messages(root.string()).empty());
    // r4: the order check of guild_halls_<kind> against guild_halls_max_<kind>, for one kind
    {
        const fs::path file = root / "derive" / "plans.toml";
        std::string text;
        {
            std::ifstream in(file, std::ios::binary);
            std::stringstream ss;
            ss << in.rdbuf();
            text = ss.str();
        }
        const std::string keep = text;
        const std::size_t a2 = text.find("\nguild_halls_town = ");
        REQUIRE(a2 != std::string::npos);
        const std::size_t b2 = text.find('\n', a2 + 1);
        text = text.substr(0, a2 + 1) + "guild_halls_town = 3" + text.substr(b2);   // max_town is 2
        { std::ofstream(file, std::ios::binary) << text; }
        const auto msgs = p608api::data_messages(root.string());
        { std::ofstream(file, std::ios::binary) << keep; }
        REQUIRE_FALSE(msgs.empty());
        CHECK(msgs.front().find("guild_halls_town is above guild_halls_max_town") != std::string::npos);
    }
}

TEST_CASE("P6-08c 15, 16: schema 32, the 172 meta keys, the 46-column kit table, 24-column site_plan (form, then r5 sliver, last), the meta tuning") {
    P608C_REQUIRE_INTEGRATED();
    const std::string& path = reader_world();
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    CHECK(opened.value().schema_version() == SCHEMA_C);
    const World w = load_world(path);
    CHECK(w.stages.back() == "matter");   // P6-08a 3 [r2]: hooks runs last;
    std::vector<std::string> keys;
    for (const auto& [k, v] : w.meta) {
        if (k.rfind("plans.", 0) == 0) keys.push_back(k);
    }
    CHECK(keys == fields_of("meta_key "));
    for (const auto& r : w.kit_rows) CHECK(r.size() == 46U);
    for (const auto& r : w.plan_rows) CHECK(r.size() == 24U);   // r5: sliver last
    {   // r4: the DDL names site_plan.form and (r5) sliver last, and the three kit columns after great_m
        const auto ddl_of = [&](const std::string& table) {
            sqlite3* db = nullptr;
            REQUIRE(sqlite3_open_v2(path.c_str(), &db, SQLITE_OPEN_READONLY, nullptr) == SQLITE_OK);
            sqlite3_stmt* st = nullptr;
            REQUIRE(sqlite3_prepare_v2(db, ("SELECT sql FROM sqlite_master WHERE name = '" + table + "'").c_str(), -1, &st, nullptr) == SQLITE_OK);
            std::string out;
            if (sqlite3_step(st) == SQLITE_ROW) out = reinterpret_cast<const char*>(sqlite3_column_text(st, 0));
            sqlite3_finalize(st);
            sqlite3_close(db);
            return out;
        };
        const std::string ddl_plan = ddl_of("site_plan"), ddl_kit = ddl_of("plan_kit");
        CHECK(ddl_plan.find("form INTEGER NOT NULL") != std::string::npos);
        CHECK(ddl_plan.find("veil_welcome INTEGER NOT NULL") < ddl_plan.find("form INTEGER NOT NULL"));
        CHECK(ddl_plan.find("form INTEGER NOT NULL") < ddl_plan.find("sliver INTEGER NOT NULL"));
        CHECK(ddl_plan.find("sliver INTEGER NOT NULL") != std::string::npos);
        CHECK(ddl_kit.find("great_m INTEGER NOT NULL") < ddl_kit.find("gov_m INTEGER NOT NULL"));
        CHECK(ddl_kit.find("gov_m INTEGER NOT NULL") < ddl_kit.find("guild_halls INTEGER NOT NULL"));
        CHECK(ddl_kit.find("guild_halls INTEGER NOT NULL") < ddl_kit.find("shops INTEGER NOT NULL"));
    }
    const auto t = p608api::meta_tuning(path);
    REQUIRE(t.has_value());
    CHECK(*t == p608api::tuning_of(p608api::shipped()));
    CHECK(p608api::index_problem(path).empty());
    CHECK(p608capi::index_verify(path).empty());
}

TEST_CASE("P6-08c 17: `load` runs PL0 to PL6 and `verify` PL7; each corrupt copy gives the golden's first error from each") {
    P608C_REQUIRE_INTEGRATED();
    const World w = load_world(reader_world());
    const auto cs = corruptions(w);
    std::map<std::string, std::string> load_want, verify_want;
    for (const std::string& l : golden_c("reader ")) {
        std::istringstream in(l.substr(7));
        std::string name, which;
        in >> name >> which;
        const std::string msg = l.substr(7 + name.size() + 1 + which.size() + 1);
        (which == "load" ? load_want : verify_want)[name] = msg == "-" ? "" : msg;
    }
    CHECK(cs.size() + 2U == load_want.size());   // end_year and kit_short are the reference's only
    CHECK(load_want.count("end_year") == 1U);
    CHECK(load_want.count("kit_short") == 1U);
    dbtest::TempDir tmp("p608c-reader");
    std::size_t verify_only = 0;
    for (const Corrupt& c : cs) {
        CAPTURE(c.name);
        REQUIRE(load_want.count(c.name) == 1U);
        const std::string copy = tmp.file(c.name + ".db");
        fs::copy_file(fs::path(reader_world()), fs::path(copy));
        sql(copy, c.sql);
        const std::string lp = p608api::index_problem(copy);
        CHECK(lp == load_want[c.name]);
        const std::string vp = p608capi::index_verify(copy);   // load's error when load fails, else verify's
        CHECK(vp == verify_want[c.name]);
        if (lp.empty() && !vp.empty()) ++verify_only;
    }
    CHECK(verify_only > 0U);   // the split is seen: a corruption only PL7 finds (moved plot, a counter)
    // r4: a shop row's width set from 1 to 0 passes load and fails verify; the r4 PL2, PL3 and PL5 cases fail load
    if (load_want.count("shop_width_cleared") != 0U) {
        CHECK(load_want["shop_width_cleared"].empty());
        CHECK_FALSE(verify_want["shop_width_cleared"].empty());
    }
    for (const char* n : {"form_3", "form_on_flat_kit", "form_2_with_wall", "plot_use_33", "lot_width_2", "gov_ref", "guild_ref_0", "guild_ref_above_max", "guild_ref_repeat"}) {
        CAPTURE(n);
        if (load_want.count(n) != 0U) CHECK_FALSE(load_want[n].empty());
    }
}

TEST_CASE("P6-08c 17 A1: a world file whose history_end_year differs from param.history_span is refused by the world reader") {
    P608C_REQUIRE_INTEGRATED();
    dbtest::TempDir tmp("p608c-a1");
    const std::string copy = tmp.file("a1.db");
    fs::copy_file(fs::path(reader_world()), fs::path(copy));
    const World w = load_world(reader_world());
    sql(copy, "UPDATE meta SET value = '" + d(w.E + 1) + "' WHERE key = 'history_end_year'");
    CHECK_FALSE(p608api::index_problem(copy).empty());
}

TEST_CASE("P6-08c 19: report v15 appends the thirteen [C] lines and r4's ten to [plans] in order, the v14 lines unchanged") {
    P608C_REQUIRE_INTEGRATED();
    auto opened = worldgen::db::WorldReader::open(reader_world());
    REQUIRE(opened.ok());
    const auto rep = worldgen::inspect::build_report(opened.value());
    REQUIRE(rep.ok());
    const std::string& t = rep.value();
    CHECK(t.rfind(std::string(REPORT_HEADER_C) + "\n", 0) == 0);
    const std::size_t at = t.find("\n[plans]\n");
    REQUIRE(at != std::string::npos);
    std::vector<std::string> keys;
    std::istringstream in(t.substr(at + 9));
    for (std::string l; std::getline(in, l);) {
        if (l.empty() || l[0] == '[') break;
        keys.push_back(l.substr(0, l.find(" = ")));
    }
    // the golden's order for every case (the reference's plans_lines_v15)
    std::vector<std::string> want;
    for (const std::string& l : golden_c("case plans-small-0-512 ")) {
        const std::size_t eq = l.find(" = ");
        if (eq == std::string::npos) continue;
        want.push_back(l.substr(std::string("case plans-small-0-512 ").size(), eq - std::string("case plans-small-0-512 ").size()));
    }
    REQUIRE(want.size() == 67U);   // r5: eight lines at the end
    CHECK(keys == want);
    const std::vector<std::string> tail(want.end() - 32, want.end());
    CHECK(tail == std::vector<std::string>{"terraces", "trunks", "towers", "arcs", "galleries", "lots_below", "dwellings_p50_town", "gate_only", "needle_capped",
                                           "great_missed", "dwelling_missed", "veiled", "landmarks_more", "hill", "mountain", "mountain_p_standing", "governing",
                                           "gov_missed", "guild_halls", "guild_hall_unplaced", "shop_rows", "shops", "shop_missed", "needle_undone",
                                           "sliver_moved", "sliver_steep", "sliver_ruin", "sliver_forced", "sliver_failed", "links", "moved_far",
                                           "moved_max"});
}

TEST_CASE("P6-08c r5 17 (25.6b): the sliver and link corruptions give the golden's reader5 first errors from load and verify") {
    P608C_REQUIRE_INTEGRATED();
    const World w = load_world(reader5_world());
    const auto cs = corruptions_r5(w);
    std::map<std::string, std::string> load_want, verify_want;
    for (const std::string& l : golden_c("reader5 ")) {
        std::istringstream in(l.substr(8));
        std::string name, which;
        in >> name >> which;
        const std::string msg = l.substr(8 + name.size() + 1 + which.size() + 1);
        (which == "load" ? load_want : verify_want)[name] = msg == "-" ? "" : msg;
    }
    CHECK(cs.size() == load_want.size());
    dbtest::TempDir tmp("p608c-reader5");
    for (const Corrupt& c : cs) {
        CAPTURE(c.name);
        REQUIRE(load_want.count(c.name) == 1U);
        const std::string copy = tmp.file(c.name + ".db");
        fs::copy_file(fs::path(reader5_world()), fs::path(copy));
        sql(copy, c.sql);
        CHECK(p608api::index_problem(copy) == load_want[c.name]);
        CHECK(p608capi::index_verify(copy) == verify_want[c.name]);
    }
    for (const char* n : {"link_point_moved"}) {   // load passes, verify finds it
        CAPTURE(n);
        if (load_want.count(n) == 0U) continue;
        CHECK(load_want[n].empty());
        CHECK_FALSE(verify_want[n].empty());
    }
}

TEST_CASE("P6-08c r5 16 (10.16.6): PlanIndex sliver, link_of, moved_m agree with the stored rows; plan_text names a move and a floor shape; words") {
    P608C_REQUIRE_INTEGRATED();
    CHECK(p608capi::link_word(5) == "link");
    CHECK(p608capi::sliver_word(0).empty());
    for (int v = 1; v <= 5; ++v) {
        CAPTURE(v);
        CHECK_FALSE(p608capi::sliver_word(v).empty());
    }
    const std::string& path = reader5_world();
    const World w = load_world(path);
    std::size_t moved = 0;
    for (const auto& r : w.plan_rows) {
        const I64 pid = r[0].integer;
        CAPTURE(pid);
        CHECK(p608capi::index_sliver(path, pid) == r[23].integer);
        bool link = false;
        for (const Part* p : w.parts_of(pid)) link = link || (p->kind == 5 && p->use == 8);
        CHECK(p608capi::index_has_link(path, pid) == link);
        const I64 cx = r[9].integer, cy = r[10].integer;
        const I64 m = p608capi::index_moved_m(path, pid);
        CHECK(m * m <= cx * cx + cy * cy);
        CHECK((m + 1) * (m + 1) > cx * cx + cy * cy);
        const std::string text = p608capi::plan_text_of(path, pid);
        if (r[23].integer >= 1 && r[23].integer <= 4) {
            ++moved;
            if (m > 0) CHECK(text.find(", moved " + d(m) + " m") != std::string::npos);
        }
        if (r[23].integer == 4) CHECK(text.find(", floor shape") != std::string::npos);
    }
    CHECK(moved > 0U);
}

TEST_CASE("P6-08c r5 10.16.1: plan_sliver_test gives the golden's sliver_test vectors") {
    P608C_REQUIRE_INTEGRATED();
    const auto lines = golden_c("sliver_test ");
    REQUIRE_FALSE(lines.empty());
    for (const std::string& l : lines) {
        CAPTURE(l);
        // sliver_test <name> c <x> <y> r <R> across <a> fill_min <f> v <x,y;...16> -> <fill> <across> <need> <passes>
        std::istringstream in(l.substr(12));
        std::string name, tok;
        I64 cx = 0, cy = 0, R = 0, a = 0, f = 0;
        std::string vs;
        in >> name >> tok >> cx >> cy >> tok >> R >> tok >> a >> tok >> f >> tok >> vs >> tok;
        std::array<I64, 4> want{};
        in >> want[0] >> want[1] >> want[2] >> want[3];
        std::vector<std::pair<I64, I64>> v;
        std::istringstream vin(vs);
        for (std::string pt; std::getline(vin, pt, ';');) {
            const std::size_t comma = pt.find(',');
            v.emplace_back(std::stoll(pt.substr(0, comma)), std::stoll(pt.substr(comma + 1)));
        }
        CHECK(p608capi::sliver_test(v, {cx, cy}, R, a, f) == want);
    }
}

TEST_CASE("P6-08c 16, 10.7.4, 10.7.5, 10.2 (d): part and use words, plan_great_word, plan_gov_word, plan_form_word") {
    P608C_REQUIRE_INTEGRATED();
    CHECK(p608capi::part_words_c() == std::vector<std::string>{"terrace", "trunk ring", "tower"});
    std::vector<std::string> uw = {"arc", "hall tunnel", "loop", "gallery"};
    for (const std::string& s : landmark_words_c()) uw.push_back(s);
    CHECK(p608capi::use_words_c() == uw);
    for (const std::string& l : golden_c("great_word ")) {
        std::istringstream in(l.substr(11));
        int code = 0;
        in >> code;
        std::string word = l.substr(11 + std::to_string(code).size() + 1);
        CAPTURE(code);
        CHECK(p608capi::great_word(code) == (word == "-" ? std::string() : word));
    }
    for (const std::string& l : golden_c("gov_word ")) {   // r4
        std::istringstream in(l.substr(9));
        int code = 0;
        in >> code;
        const std::string word = l.substr(9 + std::to_string(code).size() + 1);
        CAPTURE(code);
        CHECK(p608capi::gov_word(code) == (word == "-" ? std::string() : word));
    }
    REQUIRE(golden_c("form_word ").size() == 4U);
    for (const std::string& l : golden_c("form_word ")) {
        std::istringstream in(l.substr(10));
        int code = 0;
        in >> code;
        const std::string word = l.substr(10 + std::to_string(code).size() + 1);
        CAPTURE(code);
        CHECK(p608capi::form_word(code) == (word == "-" ? std::string() : word));
    }
}

TEST_CASE("P6-08c 16: PlanIndex veil, veil_welcome, lots_below, dwellings, below_lot agree with the stored rows; plan_text names them") {
    P608C_REQUIRE_INTEGRATED();
    const std::string& path = reader_world();
    const World w = load_world(path);
    std::size_t veiled = 0, great = 0;
    for (const auto& r : w.plan_rows) {
        const I64 pid = r[0].integer;
        CAPTURE(pid);
        CHECK(p608capi::index_veil(path, pid) == r[20].integer);
        CHECK(p608capi::index_veil_welcome(path, pid) == r[21].integer);
        const auto ps = w.parts_of(pid);
        CHECK(p608capi::index_dwellings(path, pid) == dwellings_of(ps));
        const std::string text = p608capi::plan_text_of(path, pid);
        if (r[20].integer > 0) {
            ++veiled;
            CHECK(text.find(", veiled " + d(r[20].integer) + " m") != std::string::npos);
        }
        for (const Part* p : ps) {
            if (p->kind == 7 && p->use == 30) {
                ++great;
                CHECK(text.find(", " + p608capi::great_word(static_cast<int>(p->ref))) != std::string::npos);
            }
        }
    }
    CHECK(veiled > 0U);
    CHECK(great > 0U);
}

TEST_CASE("P6-08c r4 16: PlanIndex form, guild_halls, shops agree with the stored rows; plan_text names the governing house, halls, shops and form") {
    P608C_REQUIRE_INTEGRATED();
    const std::string& path = reader_world();
    const World w = load_world(path);
    std::size_t governed = 0, halls = 0, shops = 0;
    for (const auto& r : w.plan_rows) {
        const I64 pid = r[0].integer;
        CAPTURE(pid);
        CHECK(p608capi::index_form(path, pid) == r[22].integer);
        const auto ps = w.parts_of(pid);
        I64 g = 0, n = 0;
        std::string gov;
        for (const Part* p : ps) {
            if (p->kind == 7 && p->use == 32) ++g;
            if (p->kind == 12 && p->width == 1) n += p->use;
            if (p->kind == 7 && p->use == 31) gov = p608capi::gov_word(static_cast<int>(p->ref));
        }
        CHECK(p608capi::index_guild_halls(path, pid) == g);
        CHECK(p608capi::index_shops(path, pid) == n);
        const std::string text = p608capi::plan_text_of(path, pid);
        if (!gov.empty()) {
            ++governed;
            CHECK(text.find(", " + gov) != std::string::npos);
        }
        if (g > 0) {
            ++halls;
            CHECK(text.find(g == 1 ? std::string(", 1 guild hall") : ", " + d(g) + " guild halls") != std::string::npos);
        }
        if (n > 0) {
            ++shops;
            CHECK(text.find(", " + d(n) + " shops") != std::string::npos);
        }
        if (r[22].integer > 0) CHECK(text.find(", " + p608capi::form_word(static_cast<int>(r[22].integer)) + " ") != std::string::npos);
    }
    CHECK(governed > 0U);
    CHECK(halls > 0U);
    CHECK(shops > 0U);
}

}  // TEST_SUITE
