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

#include "worldgen/db/reader.hpp"
#include "worldgen/derive/plans.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/plan_index.hpp"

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
        const worldgen::db::Status v = ix.verify(opened.value(), &hist.value());
        const auto t2 = std::chrono::steady_clock::now();
        REQUIRE_MESSAGE(v.ok(), path << ": " << (v.ok() ? std::string() : v.error().message));
        std::int64_t towns = 0, town_min = -1, great = 0, old_seats = 0, mines = 0, chapters = 0, trunks_lt6 = 0,
                     faerie = 0;
        for (const wi::PlanRow& r : ix.rows()) {
            const auto ps = ix.parts(r.id);
            if (ps.empty()) {
                continue;
            }
            for (const wi::PlanPart& p : ps) {
                if (p.kind == wd::PART_PLOT) {
                    great += p.use == wd::PLOT_GREAT ? 1 : 0;
                    old_seats += p.use == wd::PLOT_OLD_SEAT ? 1 : 0;
                    mines += p.use == wd::PLOT_MINE ? 1 : 0;
                    chapters += p.use == wd::PLOT_CHAPTER ? 1 : 0;
                }
            }
            const int kind = ix.kind(r.id);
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
        const auto ms = [](auto a, auto b) {
            return std::chrono::duration_cast<std::chrono::milliseconds>(b - a).count();
        };
        std::cout << "p6-08c " << path << " load_ms=" << ms(t0, t1) << " verify_ms=" << ms(t1, t2)
                  << " towns=" << towns << " town_dwellings_min=" << town_min << " great=" << great
                  << " old_seats=" << old_seats << " mine_heads=" << mines << " chapter_houses=" << chapters
                  << " faerie_plans=" << faerie << " faerie_trunks_lt6=" << trunks_lt6 << "\n";
    }
}
