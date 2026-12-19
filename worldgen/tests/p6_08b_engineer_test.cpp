// P6-08b: the generator engineer's measurement of generated worlds. Runs only
// when UNMAPPED_P608B_WORLDS names world files (separated by ':'); prints one
// line per world. Not a test of the spec (the test writer's files are).

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "worldgen/db/reader.hpp"
#include "worldgen/derive/plans.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/plan_index.hpp"

namespace {

// An environment variable, portably (MSVC deprecates std::getenv, C4996).
std::optional<std::string> engineer_env(const char* name) {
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

std::vector<wd::PlanVec> vecs(const std::vector<wi::PlanPoint>& p) {
    std::vector<wd::PlanVec> out;
    for (const wi::PlanPoint& v : p) {
        out.push_back(wd::PlanVec{v.u, v.v});
    }
    return out;
}

}  // namespace

TEST_CASE("p6-08b engineer: measure worlds") {
    const std::optional<std::string> env = engineer_env("UNMAPPED_P608B_WORLDS");
    if (!env) {
        return;
    }
    std::stringstream list(*env);
    std::string path;
    while (std::getline(list, path, ':')) {
        auto opened = worldgen::db::WorldReader::open(path);
        REQUIRE(opened.ok());
        auto hist = worldgen::history::load_history(opened.value());
        const auto t0 = std::chrono::steady_clock::now();
        auto idx = wi::PlanIndex::load(opened.value(), hist.ok() ? &hist.value() : nullptr);
        const auto t1 = std::chrono::steady_clock::now();
        REQUIRE_MESSAGE(idx.ok(), path << ": " << (idx.ok() ? std::string() : idx.error().message));
        const wi::PlanIndex& ix = idx.value();
        std::int64_t unreached = 0, crossings = 0, no_square = 0, civic_short = 0, half_before = 0, sliver = 0;
        std::int64_t towns = 0;
        std::map<std::int64_t, std::pair<std::int64_t, std::int64_t>> lot_rows_by_kit;  // kit: (towns, rows)
        for (const wi::PlanRow& r : ix.rows()) {
            const auto ps = ix.parts(r.id);
            if (ps.empty()) {
                continue;
            }
            const int kind = ix.kind(r.id);
            std::vector<std::vector<wd::PlanVec>> plots, lotq;
            bool square = false;
            std::int64_t civic = 0, rows = 0;
            for (const wi::PlanPart& p : ps) {
                if (p.kind == wd::PART_PLOT && p.use != wd::PLOT_SQUARE && !ix.below(p)) {
                    plots.push_back(vecs(p.points));
                }
                if (p.kind == wd::PART_LOT_ROW) {
                    lotq.push_back(vecs(p.points));
                    ++rows;
                }
                square = square || (p.kind == wd::PART_PLOT && p.use == wd::PLOT_SQUARE);
                civic += p.kind == wd::PART_PLOT && p.use >= wd::PLOT_MARKET && p.use <= wd::PLOT_WAYSHRINE ? 1 : 0;
                if (p.kind == wd::PART_PLOT && ((p.use >= 11 && p.use <= 15) || (p.use >= 17 && p.use <= 23)) &&
                    !ix.fronts(r.id, p.seq)) {
                    ++unreached;
                }
                if (p.kind == wd::PART_FOOTPRINT) {
                    const std::vector<wd::PlanVec> v = vecs(p.points);
                    if (wd::plan_fill(wd::PlanVec{r.cx, r.cy}, v, r.radius) < 500) {
                        ++sliver;
                    }
                }
            }
            for (const wi::PlanPart& p : ps) {
                if (p.kind != wd::PART_STREET && p.kind != wd::PART_BRIDGE) {
                    continue;
                }
                bool counted = false;
                for (const wd::PlanVec q : wd::plan_samples(vecs(p.points))) {
                    for (const wi::PlanPart& o : ps) {
                        const bool plot = o.kind == wd::PART_PLOT && o.use != wd::PLOT_SQUARE && !ix.below(o);
                        const bool lot = o.kind == wd::PART_LOT_ROW;
                        if ((plot || lot) && wd::plan_strictly_inside(vecs(o.points), q)) {
                            if (!counted && engineer_env("UNMAPPED_P608B_DETAIL").has_value()) {
                                std::cout << "  cross plan " << r.id << " kind " << ix.kind(r.id) << " kit " << r.kit
                                          << " decay " << r.decay << " part " << p.seq << " k" << p.kind << " u"
                                          << p.use << " in " << o.seq << " k" << o.kind << " u" << o.use << " at "
                                          << q.x << "," << q.y << "\n";
                            }
                            counted = true;
                        }
                    }
                }
                crossings += counted ? 1 : 0;
            }
            if (r.decay == 0 && (kind == 3 || kind == 4)) {
                no_square += square ? 0 : 1;
                std::int64_t uses = 0;
                for (const worldgen::db::PlanKitRow& k : ix.kits()) {
                    for (std::size_t b = 0; k.race == r.kit && b + 1 < k.civic.size(); b += 2) {
                        uses += k.civic[b] != 0 || k.civic[b + 1] != 0 ? 1 : 0;
                    }
                }
                civic_short += civic < std::min<std::int64_t>(kind == 3 ? 3 : 5, uses) ? 1 : 0;
            }
            if (r.decay == 0 && kind == 3) {
                ++towns;
                lot_rows_by_kit[r.kit].first += 1;
                lot_rows_by_kit[r.kit].second += rows;
            }
        }
        (void)half_before;
        std::cout << path << " load_ms " << std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count()
                  << " unreached " << unreached << " crossings " << crossings << " towns_cities_no_square "
                  << no_square << " towns_cities_civic_short " << civic_short << " under_half " << sliver
                  << " towns " << towns << " lot_rows_by_kit";
        for (const auto& [kit, v] : lot_rows_by_kit) {
            std::cout << " " << kit << ":" << v.first << "/" << v.second;
        }
        std::cout << "\n";
    }
}
