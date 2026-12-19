// P6-08c: the generator engineer's measurement of generated worlds. Runs only
// when UNMAPPED_P608C_WORLDS names world files (separated by ':'); prints one
// line per world: the time of PlanIndex::load (no PL7) and of verify (PL7),
// and a few counts of 23. Not a test of the spec (the test writer's files are).

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "worldgen/db/reader.hpp"
#include "worldgen/derive/plans.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/plan_index.hpp"
#include "worldgen/inspect/route_index.hpp"

namespace {

// An environment variable, portably (MSVC deprecates std::getenv, C4996).
std::optional<std::string> engineer_env_c(const char* name) {
#if defined(_MSC_VER)
    char* value = nullptr;
    std::size_t len = 0;
    if (_dupenv_s(&value, &len, name) != 0 || value == nullptr) {
        return std::nullopt;
    }
    std::string out(value);
    std::free(value);
    return out;
#else
    const char* value = std::getenv(name);
    if (value == nullptr) {
        return std::nullopt;
    }
    return std::string(value);
#endif
}

namespace wd = worldgen::derive;
namespace wi = worldgen::inspect;

}  // namespace

TEST_CASE("p6-08c engineer: measure worlds") {
    const std::optional<std::string> env = engineer_env_c("UNMAPPED_P608C_WORLDS");
    if (!env) {
        return;
    }
    std::stringstream list(*env);
    std::string path;
    while (std::getline(list, path, ':')) {
        auto opened = worldgen::db::WorldReader::open(path);
        REQUIRE(opened.ok());
        auto hist = worldgen::history::load_history(opened.value());
        REQUIRE(hist.ok());
        const auto t0 = std::chrono::steady_clock::now();
        auto idx = wi::PlanIndex::load(opened.value(), &hist.value());
        const auto t1 = std::chrono::steady_clock::now();
        REQUIRE_MESSAGE(idx.ok(), path << ": " << (idx.ok() ? std::string() : idx.error().message));
        wi::PlanIndex& ix = idx.value();
        const worldgen::db::Status vs = ix.verify(opened.value(), &hist.value());
        const auto t2 = std::chrono::steady_clock::now();
        REQUIRE_MESSAGE(vs.ok(), path << ": " << (vs.ok() ? std::string() : vs.error().message));
        std::int64_t towns = 0, town_min = -1, great = 0, old_seats = 0, mines = 0, chapters = 0, trunks_lt6 = 0,
                     faerie = 0;
        // r4 measures (spec 23 PC6, PC10, PC15, PC22 to PC24, invariant 15, the [B] hard targets)
        std::int64_t town_ungov = 0, citfort_ungov = 0, gh_short = 0, shop_short = 0, shop_few_rows = 0, dwarf_std = 0,
                     dwarf_mtn = 0, orc_walled = 0, orc_tw4 = 0, hum_walled = 0, hum_tw2 = 0, inv15 = 0, no_dw = 0,
                     fort_nosq = 0, crossings = 0, wet = 0, gov_n = 0, gh_n = 0, shop_rows_n = 0, shop_lots = 0;
        std::string ungov_ids, reliefs;
        // the ground for the wet test (2): the layers through the inspect reader
        std::vector<std::int16_t> elev;
        std::vector<std::uint8_t> water, river, flow;
        {
            const auto get = [&](const char* name) {
                auto lv = wi::read_layer_values(opened.value(), name);
                REQUIRE(lv.ok());
                return std::move(lv).value();
            };
            for (const std::int64_t x : get("elevation")) elev.push_back(static_cast<std::int16_t>(x));
            for (const std::int64_t x : get("water")) water.push_back(static_cast<std::uint8_t>(x));
            for (const std::int64_t x : get("river")) river.push_back(static_cast<std::uint8_t>(x));
            for (const std::int64_t x : get("flow_dir")) flow.push_back(static_cast<std::uint8_t>(x));
        }
        const wd::PlansMeta pm = wd::plans_tuning_from_meta([&](const std::string& k) { return opened.value().meta(k); });
        wd::PlanGround ground;
        ground.n = static_cast<std::int64_t>(ix.map_size());
        ground.elevation = elev;
        ground.water = water;
        ground.river = river;
        ground.flow_dir = flow;
        ground.river_hw = pm.tuning.river_hw;
        const auto kit_of = [&ix](std::int64_t race) -> const worldgen::db::PlanKitRow* {
            for (const auto& k : ix.kits()) {
                if (k.race == race) return &k;
            }
            return nullptr;
        };
        const auto vec = [](const wi::PlanPart& p) {
            std::vector<wd::PlanVec> out;
            for (const wi::PlanPoint& q : p.points) out.push_back(wd::PlanVec{q.u, q.v});
            return out;
        };
        for (const wi::PlanRow& r : ix.rows()) {
            const auto ps = ix.parts(r.id);
            if (ps.empty()) {
                continue;
            }
            bool gov = false, grt = false, square = false, wall = false;
            std::int64_t towers = 0, halls = 0, shop_rows = 0, lot_rows = 0;
            for (const wi::PlanPart& p : ps) {
                if (p.kind == wd::PART_PLOT) {
                    great += p.use == wd::PLOT_GREAT ? 1 : 0;
                    old_seats += p.use == wd::PLOT_OLD_SEAT ? 1 : 0;
                    mines += p.use == wd::PLOT_MINE ? 1 : 0;
                    chapters += p.use == wd::PLOT_CHAPTER ? 1 : 0;
                    gov = gov || p.use == wd::PLOT_SEAT || p.use == wd::PLOT_OLD_SEAT || p.use == wd::PLOT_GOV;
                    grt = grt || p.use == wd::PLOT_SEAT || p.use == wd::PLOT_OLD_SEAT || p.use == wd::PLOT_GREAT;
                    square = square || p.use == wd::PLOT_SQUARE;
                    halls += p.use == wd::PLOT_GUILD_HALL ? 1 : 0;
                    gov_n += p.use == wd::PLOT_GOV ? 1 : 0;
                }
                wall = wall || p.kind == wd::PART_WALL;
                towers += p.kind == wd::PART_TOWER ? 1 : 0;
                if (p.kind == wd::PART_LOT_ROW) {
                    ++lot_rows;
                    shop_rows += p.width == 1 ? 1 : 0;
                    shop_lots += p.width == 1 ? p.use : 0;
                }
            }
            gh_n += halls;
            shop_rows_n += shop_rows;
            const int kind = ix.kind(r.id);
            const bool standing = r.decay == 0;
            const worldgen::db::PlanKitRow* fk = kit_of(r.kit);
            const worldgen::db::PlanKitRow* ok = kit_of(r.owner_kit);
            if (standing && kind == 3 && !gov) {
                ++town_ungov;
                ungov_ids += " p" + std::to_string(r.id);
            }
            if (standing && (kind == 4 || kind == 5) && !grt) {
                ++citfort_ungov;
                ungov_ids += " p" + std::to_string(r.id) + "c";
            }
            if (standing && fk != nullptr && fk->guild_halls == 1 && kind >= 3) {
                gh_short += halls < (kind == 4 ? 2 : 1) ? 1 : 0;
            }
            if (standing && fk != nullptr && fk->shops == 1 && kind >= 3) {
                const std::int64_t f = kind == 4 ? 3 : 1;
                if (lot_rows < f) {
                    ++shop_few_rows;
                } else {
                    shop_short += shop_rows < f ? 1 : 0;
                }
            }
            if (standing && kind >= 3 && fk != nullptr && fk->key == "dwarf") {
                ++dwarf_std;
                dwarf_mtn += r.form == wd::FORM_MOUNTAIN ? 1 : 0;
                // 10.2 (b) r4: the relief over C and the stored footprint points (after the cap), for 10.13
                const wd::PlanVec o0{16 * std::int64_t{r.anchor_x} + 8, 16 * std::int64_t{r.anchor_y} + 8};
                std::int64_t lo = wd::plan_height_mm(ground, o0.x + r.cx, o0.y + r.cy), hi = lo;
                for (const wd::PlanVec pv : vec(ps[0])) {
                    const std::int64_t hv = wd::plan_height_mm(ground, o0.x + pv.x, o0.y + pv.y);
                    lo = std::min(lo, hv);
                    hi = std::max(hi, hv);
                }
                reliefs += " " + std::to_string(hi - lo);
            }
            if (wall && ok != nullptr && ok->key == "orc") {
                ++orc_walled;
                orc_tw4 += towers >= 4 ? 1 : 0;
            }
            if (wall && ok != nullptr && ok->key == "human") {
                ++hum_walled;
                hum_tw2 += towers >= 2 ? 1 : 0;
            }
            {   // invariant 15: the footprint holds the anchor or is near it there
                const std::vector<wd::PlanVec> fp = vec(ps[0]);
                const bool holds = ix.inside(r.id, 16 * r.anchor_x + 8, 16 * r.anchor_y + 8) ||
                                   wd::plan_within_polygon(wd::PlanVec{}, fp, 3);
                inv15 += holds ? 0 : 1;
            }
            if (standing && kind >= 2 && ix.dwellings(r.id) == 0) {
                ++no_dw;
                ungov_ids += " p" + std::to_string(r.id) + "d" + std::to_string(kind) + (fk != nullptr ? fk->key : std::string("?")) + (ok != nullptr ? "/" + ok->key : std::string()) + "r" + std::to_string(r.radius);
            }
            if (standing && kind == 5 && !square) {
                ++fort_nosq;
            }
            // crossings (invariant 10) and wet ground (invariant 18) over plots, lot rows and towers
            const wd::PlanVec o{16 * std::int64_t{r.anchor_x} + 8, 16 * std::int64_t{r.anchor_y} + 8};
            std::vector<std::vector<wd::PlanVec>> samples;
            for (const wi::PlanPart& p : ps) {
                if (p.kind == wd::PART_STREET || p.kind == wd::PART_BRIDGE) {
                    samples.push_back(wd::plan_samples(vec(p)));
                }
            }
            for (const wi::PlanPart& p : ps) {
                const bool area = (p.kind == wd::PART_PLOT && p.use != wd::PLOT_SQUARE) || p.kind == wd::PART_LOT_ROW ||
                                  p.kind == wd::PART_TOWER;
                if (!area || p.points.size() != 4U) {
                    continue;
                }
                const std::vector<wd::PlanVec> q = vec(p);
                bool crossed = false;
                for (const auto& ss : samples) {
                    for (const wd::PlanVec sv : ss) {
                        crossed = crossed || wd::plan_strictly_inside(q, sv);
                    }
                }
                crossings += crossed ? 1 : 0;
                std::int64_t lx = q[0].x, hx = lx, ly = q[0].y, hy = ly;
                for (const wd::PlanVec pv : q) {
                    lx = std::min(lx, pv.x);
                    hx = std::max(hx, pv.x);
                    ly = std::min(ly, pv.y);
                    hy = std::max(hy, pv.y);
                }
                bool w = false;
                for (std::int64_t y = ly; y <= hy && !w; ++y) {
                    for (std::int64_t x = lx; x <= hx && !w; ++x) {
                        w = wd::plan_in_quad(q, wd::PlanVec{x, y}) && wd::plan_wet(ground, o.x + x, o.y + y);
                    }
                }
                wet += w ? 1 : 0;
            }
            if (r.decay == 0 && kind == 3) {
                ++towns;
                const std::int64_t d = ix.dwellings(r.id);
                town_min = town_min < 0 ? d : std::min(town_min, d);
            }
            if (r.decay == 0 && kind >= 2 && kind <= 4 && ix.race_key(r.kit) == "faerie") {
                ++faerie;
                std::int64_t t = 0;
                for (const wi::PlanPart& p : ps) {
                    t += p.kind == wd::PART_TRUNK ? static_cast<std::int64_t>(p.points.size()) : 0;
                }
                trunks_lt6 += t < 6 ? 1 : 0;
            }
        }
        const auto& m = ix.counters();
        std::cout << "p6-08c-r4 " << path << " town_ungov=" << town_ungov << " citfort_ungov=" << citfort_ungov
                  << " gh_short=" << gh_short << " shop_short=" << shop_short << " shop_few_rows=" << shop_few_rows
                  << " dwarf_std=" << dwarf_std << " dwarf_mtn=" << dwarf_mtn << " orc_walled=" << orc_walled
                  << " orc_tw4=" << orc_tw4 << " hum_walled=" << hum_walled << " hum_tw2=" << hum_tw2
                  << " inv15=" << inv15 << " no_dw=" << no_dw << " fort_nosq=" << fort_nosq
                  << " unreached=" << m.landmarks_unreached << " crossings=" << crossings << " wet=" << wet
                  << " gov=" << gov_n << " gov_missed=" << m.gov_missed << " great_missed=" << m.great_missed
                  << " guild_halls=" << gh_n << " gh_unplaced=" << m.guild_hall_unplaced << " shop_rows=" << shop_rows_n
                  << " shop_lots=" << shop_lots << " shop_missed=" << m.shop_missed << " dwelling_missed=" << m.dwelling_missed
                  << " needle_capped=" << m.needle_capped << " needle_undone=" << m.needle_undone
                  << " ids=[" << ungov_ids << " ] reliefs=[" << reliefs << " ]\n";
        const auto ms = [](auto a, auto b) {
            return std::chrono::duration_cast<std::chrono::milliseconds>(b - a).count();
        };
        std::cout << "p6-08c " << path << " load_ms=" << ms(t0, t1) << " verify_ms=" << ms(t1, t2)
                  << " towns=" << towns << " town_dwellings_min=" << town_min << " great=" << great
                  << " old_seats=" << old_seats << " mine_heads=" << mines << " chapter_houses=" << chapters
                  << " faerie_plans=" << faerie << " faerie_trunks_lt6=" << trunks_lt6 << "\n";
    }
}
