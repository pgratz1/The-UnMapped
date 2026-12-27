// worldgen-cli and P6-08c kit character and the faerie veil [C] (docs/specs/p6-08b-richer-race-kits.md r4) 25.6
// `worldgen-cli-tests-plans-p608c`: report v15's thirteen [C] and ten r4 [plans] lines against the stored tables and meta (19);
// `report --db` on a copy with one plan point moved fails with `verify`'s message (17: the world report runs PL7); `render
// --plan` on a gate-only hold, a plan with below lot rows and a veiled plan, and (r4) a town with shop rows, a guild hall
// and a governing house; and in the slow suite `plans-p608c-cli-slow`
// the identity of every table, layer and history report but meta and the three plan tables on shipped seeds 0 and 1 at
// 1024 against 0.55.0 (worldgen/tests/golden/p6-08c-identity.txt).
//
// Every case needs generator 0.56.0 and the switch UNMAPPED_P608C_API (worldgen/tests/derive/p6_08c_api.hpp); before
// integration each returns with a MESSAGE.

#include <doctest/doctest.h>
#include <sqlite3.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "../../../worldgen/tests/derive/p6_08c_checks.hpp"
#include "../../../worldgen/tests/p6_09a_identity.hpp"
#include "cli_test_support.hpp"
#include "png_decode.hpp"
#include "worldgen/core/sha256.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P608C_API 1   // (the same switch as worldgen/tests/derive/p6_08c_api.hpp)

namespace {

using namespace clitest;
namespace pc = p608c_f;

bool integrated() {
#if defined(UNMAPPED_P608C_API)
    return (worldgen::GENERATOR_VERSION == std::string_view("0.56.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.57.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.58.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.59.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.60.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.61.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.63.0") || worldgen::GENERATOR_VERSION == std::string_view("0.63.0"))))))));
#else
    return false;
#endif
}
#define P608C_CLI_REQUIRE_INTEGRATED()                                                               \
    do {                                                                                             \
        if (!integrated()) {                                                                         \
            MESSAGE("P6-08c not integrated (UNMAPPED_P608C_API, generator 0.56.0): case not run");   \
            return;                                                                                  \
        }                                                                                            \
    } while (false)

// `control`: the control root of P6-09a (L-A42 (a)), on which the engine writes the 0.60.0 world; the identity case uses it.
fs::path make(const Sandbox& sb, const std::string& name, std::uint64_t seed = 0, int size = 512, bool control = false) {
    return sb.generate({"--out", u8(sb.file(name + ".db")), "--data", u8(control ? clitest::control_data() : fs::path(UNMAPPED_TEST_SOURCE_ROOT) / "game" / "data"), "--seed",
                        std::to_string(seed), "--map-size", std::to_string(size)});
}
std::string run_ok(const Sandbox& sb, const std::vector<std::string>& args) {
    const ProcessResult r = sb.cli(args);
    INFO("stderr: ", r.err);
    REQUIRE(r.exit_code == EXIT_OK);
    return r.out;
}
std::map<std::string, std::string> plans_block(const std::string& report) {
    std::map<std::string, std::string> kv;
    const std::size_t at = report.find("\n[plans]\n");
    REQUIRE(at != std::string::npos);
    for (const std::string& l : lines_of(report.substr(at + 9))) {
        if (!l.empty() && l[0] == '[') break;
        const std::size_t eq = l.find(" = ");
        if (eq != std::string::npos) kv[l.substr(0, eq)] = l.substr(eq + 3);
    }
    return kv;
}
void sql(const fs::path& path, const std::string& text) {
    sqlite3* db = nullptr;
    REQUIRE(sqlite3_open_v2(u8(path).c_str(), &db, SQLITE_OPEN_READWRITE, nullptr) == SQLITE_OK);
    char* err = nullptr;
    const int rc = sqlite3_exec(db, text.c_str(), nullptr, nullptr, &err);
    const std::string msg = err ? err : "";
    sqlite3_free(err);
    sqlite3_close(db);
    REQUIRE_MESSAGE(rc == SQLITE_OK, text << ": " << msg);
}

}  // namespace

TEST_SUITE("plans") {

TEST_CASE("cli P6-08c 19: report v15's thirteen [C] lines and r4's ten [plans] lines agree with the stored tables and meta") {
    P608C_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path db = make(sb, "world");
    const std::string rep = run_ok(sb, {"report", "--db", u8(db)});
    CHECK(starts_with(rep, "# worldgen report v23\n"));
    const auto kv = plans_block(rep);
    const pc::World w = pc::load_world(u8(db));
    std::int64_t terraces = 0, trunks = 0, towers = 0, arcs = 0, galleries = 0, below = 0, veiled = 0;
    std::vector<std::int64_t> more(7, 0);
    std::int64_t governing = 0, halls = 0, shop_rows = 0, shops = 0, hill = 0, mountain = 0, standing_formed = 0, standing_mountain = 0;   // r4
    for (const pc::Part& p : w.parts) {
        terraces += p.kind == 13;
        trunks += p.kind == 14 ? static_cast<std::int64_t>(p.pts.size()) : 0;
        towers += p.kind == 15;
        arcs += p.kind == 5 && p.use == 7;
        galleries += p.kind == 11 && p.use == 3;
        if (p.kind == 7 && p.use >= 24 && p.use <= 30) ++more[static_cast<std::size_t>(p.use - 24)];
        governing += p.kind == 7 && p.use == 31;
        halls += p.kind == 7 && p.use == 32;
        shop_rows += p.kind == 12 && p.width == 1;
        shops += p.kind == 12 && p.width == 1 ? p.use : 0;
    }
    std::vector<std::int64_t> town;
    for (const auto& r : w.plan_rows) {
        veiled += r[20].integer > 0;
        hill += r[22].integer == 1;
        mountain += r[22].integer == 2;
        const std::int64_t kd = pc::plan_kind(w, r[2].integer);
        if (r[14].integer == 0 && kd >= 3 && kd <= 5 && r[22].integer > 0) {
            ++standing_formed;
            standing_mountain += r[22].integer == 2;
        }
        const auto ps = w.parts_of(r[0].integer);
        for (const pc::Part* p : ps) {
            if (p->kind == 12 && p->ref >= 1 && p->ref <= static_cast<std::int64_t>(ps.size()) && ps[static_cast<std::size_t>(p->ref - 1)]->kind == 11) below += p->use;
        }
        if (r[14].integer == 0 && pc::plan_kind(w, r[2].integer) == 3) town.push_back(pc::dwellings_of(ps));
    }
    std::sort(town.begin(), town.end());
    std::string mv;
    for (std::size_t i = 0; i < 7; ++i) mv += (i ? "/" : "") + pc::d(more[i]);
    CHECK(kv.at("terraces") == pc::d(terraces));
    CHECK(kv.at("trunks") == pc::d(trunks));
    CHECK(kv.at("towers") == pc::d(towers));
    CHECK(kv.at("arcs") == pc::d(arcs));
    CHECK(kv.at("galleries") == pc::d(galleries));
    CHECK(kv.at("lots_below") == pc::d(below));
    CHECK(kv.at("dwellings_p50_town") == pc::d(town.empty() ? 0 : town[(town.size() - 1) / 2]));
    CHECK(kv.at("veiled") == pc::d(veiled));
    CHECK(kv.at("landmarks_more") == mv);
    for (const std::string& k : pc::new_counters_c()) CHECK(kv.at(k) == w.meta.at("plans." + k));
    CHECK(kv.at("hill") == pc::d(hill));   // r4
    CHECK(kv.at("mountain") == pc::d(mountain));
    CHECK(kv.at("mountain_p_standing") == pc::d(standing_formed > 0 ? standing_mountain * 1000 / standing_formed : 0));
    CHECK(kv.at("governing") == pc::d(governing));
    CHECK(kv.at("guild_halls") == pc::d(halls));
    CHECK(kv.at("shop_rows") == pc::d(shop_rows));
    CHECK(kv.at("shops") == pc::d(shops));
    CHECK(governing > 0);
    CHECK(halls > 0);
    CHECK(shop_rows > 0);
}

TEST_CASE("cli P6-08c 17: report --db refuses a copy with one plot moved by 2 m (PL7, run by verify), with load's exit code") {
    P608C_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path db = make(sb, "world");
    const pc::World w = pc::load_world(u8(db));
    const pc::Part* pl = nullptr;
    for (const pc::Part& p : w.parts) {
        if (pl == nullptr && p.kind == 7 && p.use >= 17 && p.use <= 23) pl = &p;
    }
    REQUIRE(pl != nullptr);
    std::vector<pc::Pt> q = pl->pts;
    for (pc::Pt& x : q) x.first += 2;
    const fs::path bad = sb.file("moved.db");
    fs::copy_file(db, bad);
    sql(bad, "UPDATE plan_part SET points = x'" + pc::hex(pc::encode_points(q)) + "' WHERE plan = " + pc::d(pl->plan) + " AND seq = " + pc::d(pl->seq));
    // render loads only (PL0 to PL6): it accepts the copy
    run_ok(sb, {"render", "--db", u8(bad), "--plan", pc::d(w.plan_rows.front()[2].integer), "--scale", "1", "--out", u8(sb.file("moved.png"))});
    const ProcessResult r = sb.cli({"report", "--db", u8(bad)});
    CHECK(r.exit_code != EXIT_OK);
    CHECK(r.err.find("site_plan: p" + pc::d(pl->plan) + " differs from the rules") != std::string::npos);
    // a PL0 to PL6 corruption gives the same exit code from load
    const fs::path bad2 = sb.file("kind16.db");
    fs::copy_file(db, bad2);
    sql(bad2, "UPDATE plan_part SET kind = 16 WHERE plan = " + pc::d(pl->plan) + " AND seq = " + pc::d(pl->seq));
    const ProcessResult r2 = sb.cli({"report", "--db", u8(bad2)});
    CHECK(r2.exit_code == r.exit_code);
}

TEST_CASE("cli P6-08c 8: render --plan draws a gate-only hold, a plan with below lot rows, a veiled plan and a governed town with shops") {
    P608C_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path db = make(sb, "world", 0, 512);
    const pc::World w = pc::load_world(u8(db));
    const pc::KitView kv(w);
    std::int64_t gate_only = -1, below = -1, veiled = -1, trade = -1;
    for (const auto& r : w.plan_rows) {
        const auto ps = w.parts_of(r[0].integer);
        if (ps.empty()) continue;
        if (veiled < 0 && r[20].integer > 0) veiled = r[2].integer;
        bool shop = false, hall = false, gov = false;   // r4: a town with all three
        for (const pc::Part* p : ps) {
            shop = shop || (p->kind == 12 && p->width == 1);
            hall = hall || (p->kind == 7 && p->use == 32);
            gov = gov || (p->kind == 7 && p->use == 31);
        }
        if (trade < 0 && shop && hall && gov) trade = r[2].integer;
        if (gate_only < 0 && pc::gate_only_plan(kv, r, ps, {r[9].integer, r[10].integer})) gate_only = r[2].integer;
        for (const pc::Part* p : ps) {
            if (below < 0 && p->kind == 12 && p->ref >= 1 && p->ref <= static_cast<std::int64_t>(ps.size()) && ps[static_cast<std::size_t>(p->ref - 1)]->kind == 11)
                below = r[2].integer;
        }
    }
    int drawn = 0, role = 0;
    for (const std::int64_t s : {gate_only, below, veiled, trade}) {
        ++role;   // integration: one plan may serve two roles, so each role draws its own file
        if (s < 0) continue;
        CAPTURE(s);
        const fs::path png = sb.file("plan-" + pc::d(role) + "-" + pc::d(s) + ".png");
        run_ok(sb, {"render", "--db", u8(db), "--plan", pc::d(s), "--scale", "1", "--out", u8(png)});
        const pngtest::Image img = pngtest::decode(read_bytes(u8(png)));
        REQUIRE(img.ok);
        CHECK(img.width > 0);
        ++drawn;
    }
    if (gate_only < 0 || below < 0 || veiled < 0 || trade < 0)
        MESSAGE("seed 0 at 512 lacks " << (gate_only < 0 ? "a gate-only hold " : "") << (below < 0 ? "below lot rows " : "") << (veiled < 0 ? "a veiled plan " : "")
                                       << (trade < 0 ? "a governed town with shops and a guild hall" : ""));
    CHECK(drawn == 4);   // the golden's plans-small-0-512 has 3 gate-only plans, 7 veiled plans and galleries with below lots
}

}  // TEST_SUITE

TEST_SUITE("plans-p608c-cli-slow" * doctest::skip()) {

TEST_CASE("cli P6-08c 25.6 (slow): shipped seeds 0 and 1 at 1024 keep every 0.55.0 table but the plan tables, every layer and both history reports") {
    P608C_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    // From 0.57.0 the four hooks tables move (P6-08a 13.4: T26 `creature_sought` appends rows; the row test of P6-08a
    // 23.2 item 7 and p6-08a-identity.txt cover them), so they leave this comparison; every other line still holds.
    const bool hooks_move = worldgen::GENERATOR_VERSION != std::string_view("0.56.0");
    auto hooks_line = [](const std::string& l) {
        return starts_with(l, "table quest_template ") || starts_with(l, "table quest_template_param ") ||
               starts_with(l, "table quest_hook ") || starts_with(l, "table quest_hook_param ");
    };
    std::vector<std::string> want;
    for (const std::string& l : pc::identity_lines_c()) {
        const std::size_t sp = l.find(' ');
        if (hooks_move && sp != std::string::npos && hooks_line(l.substr(sp + 1))) continue;
        want.push_back(l);
    }
    std::vector<std::string> got;
    for (const std::uint64_t seed : {std::uint64_t{0}, std::uint64_t{1}}) {
        const std::string name = "shipped-" + std::to_string(seed) + "-1024";
        const fs::path db = make(sb, name, seed, 1024, true);   // P6-09a L-A42: the control root
        for (const std::string& line : lines_of(run_ok(sb, {"hash", "--db", u8(db), "--detail"}))) {
            if (hooks_move && hooks_line(line)) continue;
            if (starts_with(line, "file ") || starts_with(line, "schema ") || starts_with(line, "table meta ") || starts_with(line, "table plan_kit ") ||
                starts_with(line, "table site_plan ") || starts_with(line, "table plan_part ") || starts_with(line, "table land_mood ") || starts_with(line, "table creature_kind ") || starts_with(line, "table creature_rule ") || (starts_with(line, "table creature_place ") || (starts_with(line, "table sky_") || starts_with(line, "table structure"))))
                continue;
            got.push_back(name + " " + line);
        }
        for (const std::string level : {"summary", "full"}) {
            const std::string out = run_ok(sb, {"report", "--db", u8(db), "--history", "--level", level});
            std::string txt;
            bool firstl = true;
            std::size_t a = 0;
            while (true) {
                const std::size_t b = out.find('\n', a);
                const std::string l = out.substr(a, b == std::string::npos ? std::string::npos : b - a);
                if (l.find("generator_version") == std::string::npos) {
                    txt += (firstl ? "" : "\n") + l;
                    firstl = false;
                }
                if (b == std::string::npos) break;
                a = b + 1;
            }
            got.push_back(name + " history " + level + " " + worldgen::sha256_hex(std::string_view(txt)));
        }
    }
    CHECK(p609a_identity::narrowed(got) == p609a_identity::narrowed(want));   // P6-09a 20.2 step 9: without the catalogue lines and the report hashes
}

}  // TEST_SUITE
