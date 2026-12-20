// Spec V3D-09 10.1 (built ids, interface: spec id + 3): U109 (spec U106) to
// U112 (U109) and U116 (U113): corruption sources, the grid, c_eff, the
// effects and the info text (corruption.hpp), each against the test's own
// copy of the spec's formulas; and the by-hand suite corruption-dump of
// gate 3 (the figures of 7.2 and 7.3 on generated worlds).

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "terrain/corruption.hpp"
#include "terrain/species.hpp"
#include "terrain/vegetation.hpp"
#include "world_fixture.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/markers.hpp"

using namespace unmapped::terrain;

namespace {

// One fact of each row of 7.2 (the events at years 1000 to 1400).
CorruptionFacts fixture(std::int64_t year) {
    CorruptionFacts f;
    f.year = year;
    CorruptionFacts::Lair awake{10, 100, 100, 1, true, true, 1, "Gloomhollow", "Skarn", "wyrm"};
    CorruptionFacts::Lair asleep{11, 120, 100, 2, true, false, 1, "Deepden", "Hrolf", "troll"};
    CorruptionFacts::Lair undead{12, 140, 100, 3, true, true, 2, "Barrowmere", "the Pale King", "wight"};
    CorruptionFacts::Lair deep{13, 150, 100, 4, true, false, 3, "Ymrach's Gate", "Ysgarth", "ysgarth"};
    CorruptionFacts::Lair empty{14, 160, 100, 0, false, false, 1, "Old Hole", "", ""};
    CorruptionFacts::Lair dead{15, 170, 100, 5, false, false, 1, "Bone Pit", "Grak", "ogre"};
    f.lairs = {awake, asleep, undead, deep, empty, dead};
    f.roamers = {{6, 200, 50, "Morvath"}};
    f.blights = {{100, 1000, 300, 300}};
    f.holds = {{101, 1100, 310, 300, 7, year < 1250, 1250}, {102, 1100, 320, 300, 0, false, -1}};
    f.ruins = {{20, 2, 1200, 330, 300, "Ashford"}, {21, 3, 1300, 340, 300, "Millbrook"}};
    f.lands = {{4, 3, "the Horde of Gul", "orcs"}};
    return f;
}

int own_s(int row, std::int64_t Y, std::int64_t year, std::int64_t died, bool alive) {
    const auto clamp0 = [](std::int64_t v) { return static_cast<int>(std::max<std::int64_t>(0, v)); };
    switch (row) {
        case 1: return 800;
        case 2: return 500;
        case 3: return 1000;
        case 4: return 200;
        case 5: return 400;
        case 6: return clamp0(1000 * (400 - (Y - year)) / 400);
        case 7: return alive ? 900 : clamp0(900 * (300 - (Y - died)) / 300);
        case 8: return clamp0(400 * (500 - (Y - year)) / 500);
        case 9: return clamp0(200 * (200 - (Y - year)) / 200);
        default: return 100;
    }
}

const CorruptionSource* find(const std::vector<CorruptionSource>& v, int row, std::int64_t id) {
    for (const CorruptionSource& s : v) {
        if (s.row == row && s.id == id) {
            return &s;
        }
    }
    return nullptr;
}

std::int64_t own_isqrt(std::int64_t v) {
    std::int64_t r = static_cast<std::int64_t>(std::sqrt(static_cast<double>(v)));
    while (r * r > v) {
        --r;
    }
    while ((r + 1) * (r + 1) <= v) {
        ++r;
    }
    return r;
}

// 7.3 as a full scan of every cell and every source.
CorruptionGrid own_grid(int n, const std::vector<CorruptionSource>& src, const std::vector<std::uint16_t>& region) {
    CorruptionGrid g;
    g.n = n;
    g.c.assign(static_cast<std::size_t>(n) * static_cast<std::size_t>(n), 0);
    g.nearest.assign(g.c.size(), -1);
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            const std::size_t c = static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x);
            int best = 0;
            int who = -1;
            for (std::size_t i = 0; i < src.size(); ++i) {
                const CorruptionSource& s = src[i];
                int v = 0;
                if (s.row == 10) {
                    v = !region.empty() && region[c] == s.id ? s.s : 0;
                } else {
                    const std::int64_t dx = 16 * (x - s.x);
                    const std::int64_t dy = 16 * (y - s.y);
                    const std::int64_t d = own_isqrt(dx * dx + dy * dy);
                    const int fall = d <= s.r0 ? 1000 : d >= s.r1 ? 0 : static_cast<int>((s.r1 - d) * 1000 / (s.r1 - s.r0));
                    v = s.s * fall / 1000;
                }
                if (v > best) {
                    best = v;
                    who = static_cast<int>(i);
                }
            }
            g.c[c] = static_cast<std::uint16_t>(std::min(1000, best));
            g.nearest[c] = who;
        }
    }
    return g;
}

}  // namespace

TEST_CASE("U109 (spec U106) corruption sources: one of each row of 7.2 before, at and after each event") {
    for (const std::int64_t Y : {900, 1000, 1001, 1100, 1200, 1249, 1250, 1300, 1399, 1400, 1450, 1499, 1500, 1550, 1700, 2000}) {
        const std::vector<CorruptionSource> s = corruption_sources(fixture(Y));
        INFO("year ", Y);
        CHECK(find(s, 1, 10)->s == 800);
        CHECK(find(s, 1, 10)->text == "lair Gloomhollow of Skarn (wyrm)");
        CHECK(find(s, 2, 11)->s == 500);
        CHECK(find(s, 3, 12)->s == 1000);
        CHECK(find(s, 3, 13)->s == 1000);  // a deep horror, asleep or not
        CHECK(find(s, 4, 14)->s == 200);
        CHECK(find(s, 4, 14)->text == "lair Old Hole");
        CHECK(find(s, 4, 15)->s == 200);
        CHECK(find(s, 5, 6)->text == "Morvath abroad");
        CHECK(find(s, 10, 4)->text == "land of the Horde of Gul (orcs)");
        CHECK(find(s, 10, 4)->s == 100);
        const auto check_row = [&](int row, std::int64_t id, std::int64_t year, std::int64_t died, bool alive) {
            const int want = Y < year ? 0 : own_s(row, Y, year, died, alive);
            const CorruptionSource* got = find(s, row, id);
            if (want <= 0) {
                CHECK(got == nullptr);
            } else {
                REQUIRE(got != nullptr);
                CHECK(got->s == want);
                CHECK(got->r0 == SOURCE_RADII[static_cast<std::size_t>(row - 1)][0]);
                CHECK(got->r1 == SOURCE_RADII[static_cast<std::size_t>(row - 1)][1]);
            }
        };
        check_row(6, 100, 1000, 0, false);
        check_row(7, 101, 1100, 1250, Y < 1250);
        check_row(7, 102, 1100, 1100, false);  // no monster: from the event's year
        check_row(8, 20, 1200, 0, false);
        check_row(9, 21, 1300, 0, false);
        // Table order, then ascending id.
        for (std::size_t k = 1; k < s.size(); ++k) {
            CHECK((s[k - 1].row < s[k].row || (s[k - 1].row == s[k].row && s[k - 1].id < s[k].id)));
        }
    }
    // A10: a blight's contribution is 0 at its year + 400, a lost hold's at its monster's death + 300.
    CHECK(find(corruption_sources(fixture(1400)), 6, 100) == nullptr);
    CHECK(find(corruption_sources(fixture(1399)), 6, 100)->s == 2);
    CHECK(find(corruption_sources(fixture(1550)), 7, 101) == nullptr);
    CHECK(find(corruption_sources(fixture(1549)), 7, 101)->s == 3);
    // Texts of 9.
    const auto s = corruption_sources(fixture(1300));
    CHECK(find(s, 6, 100)->text == "blight of 1000");
    CHECK(find(s, 7, 101)->text == "hold lost in 1100");
    CHECK(find(s, 8, 20)->text == "ruin of Ashford (overrun, 1200)");
    CHECK(find(s, 9, 21)->text == "ruin of Millbrook (plague, 1300)");
}

TEST_CASE("U110 (spec U107) the grid: fall, max not sum, nearest and ties, boxes against a full scan") {
    CHECK(corruption_fall(0, 200, 1200) == 1000);
    CHECK(corruption_fall(200, 200, 1200) == 1000);
    CHECK(corruption_fall(201, 200, 1200) == 999);
    CHECK(corruption_fall(700, 200, 1200) == 500);
    CHECK(corruption_fall(1199, 200, 1200) == 1);
    CHECK(corruption_fall(1200, 200, 1200) == 0);
    for (const std::int64_t v : {0LL, 1LL, 2LL, 3LL, 4LL, 15LL, 16LL, 17LL, 99999999LL, 4611686018427387903LL, 1000000000000LL}) {
        CHECK(isqrt64(v) == own_isqrt(v));
    }
    constexpr int n = 160;
    auto src = [](int row, std::int64_t id, int x, int y, int s) {
        CorruptionSource c;
        c.row = row;
        c.id = id;
        c.x = x;
        c.y = y;
        c.s = s;
        c.r0 = SOURCE_RADII[static_cast<std::size_t>(row - 1)][0];
        c.r1 = SOURCE_RADII[static_cast<std::size_t>(row - 1)][1];
        c.text = "s" + std::to_string(id);
        return c;
    };
    // Two equal sources side by side (ties to the earlier), a strong one
    // near the edge, a weak region, overlapping without adding up.
    const std::vector<CorruptionSource> sources = {src(1, 1, 40, 40, 800), src(1, 2, 60, 40, 800), src(3, 3, 2, 150, 1000),
                                                   src(6, 4, 100, 100, 300), src(8, 5, 110, 100, 400), src(10, 9, 0, 0, 100)};
    std::vector<std::uint16_t> region(static_cast<std::size_t>(n) * n, 0);
    for (int y = 0; y < n; ++y) {
        for (int x = 120; x < n; ++x) {
            region[static_cast<std::size_t>(y) * n + static_cast<std::size_t>(x)] = 9;
        }
    }
    const CorruptionGrid g = corruption_grid(n, sources, region);
    const CorruptionGrid want = own_grid(n, sources, region);
    CHECK(g.c == want.c);
    CHECK(g.nearest == want.nearest);
    const auto at = [](int x, int y) { return static_cast<std::size_t>(y) * n + static_cast<std::size_t>(x); };
    CHECK(g.c[at(40, 40)] == 800);
    CHECK(g.c[at(50, 40)] == 800);       // 160 m from both: max, not 1600
    CHECK(g.nearest[at(50, 40)] == 0);   // the tie to the earlier
    CHECK(g.c[at(60, 40)] == 800);
    CHECK(g.nearest[at(60, 40)] == 1);
    CHECK(g.c[at(105, 100)] == 400);     // ruin 400 over blight 300 at 80 m both
    CHECK(g.c[at(150, 10)] == 100);      // the region
    CHECK(g.nearest[at(150, 10)] == 5);
    for (std::size_t c = 0; c < g.c.size(); ++c) {
        CHECK((g.c[c] == 0) == (g.nearest[c] == -1));
    }
    // No region layer: row 10 gives nothing (the blight's 66 shows).
    const CorruptionGrid no_region = corruption_grid(n, sources, {});
    CHECK(no_region.c[at(150, 10)] == 66);
    CHECK(no_region.nearest[at(150, 10)] == 3);
    // Stats, peak, status line.
    const CorruptionStats st = corruption_stats(g);
    CHECK(st.largest == 1000);
    const auto first_max = std::find(want.c.begin(), want.c.end(), std::uint16_t{1000}) - want.c.begin();
    CHECK(st.largest_cell == first_max);  // the lowest index at 1,000
    CHECK(first_max == static_cast<std::ptrdiff_t>(at(0, 132)));  // within 300 m of (2, 150)
    CHECK(corruption_peak(g) == std::optional<std::array<int, 2>>(std::array<int, 2>{0, 132}));
    CHECK(!corruption_peak(corruption_grid(n, {}, {})).has_value());
    CHECK(corruption_fraction(625) == "0.62");
    CHECK(corruption_fraction(1000) == "1.00");
    CHECK(corruption_fraction(5) == "0.00");
    const std::string line = corruption_status_line(sources, 1234, g);
    CHECK(line.starts_with("corruption: 6 sources at year 1234, "));
    CHECK(line.find(" km\xC2\xB2 above 0.3, largest 1.00 at s3") != std::string::npos);
}

TEST_CASE("U111 (spec U108) c_eff: 0 stays 0, range and clamp") {
    for (std::uint32_t st = 0; st < 70000; st += 7) {
        const std::uint32_t stand = static_cast<std::uint32_t>(mix64(st));
        CHECK(corruption_c_eff(0, stand) == 0);
        for (const int c : {1, 100, 500, 990, 1000}) {
            // Own copy: (S >> 40) & 0xFF of the 64-bit site hash S = stand << 32.
            const std::uint64_t S = static_cast<std::uint64_t>(stand) << 32;
            const int want = std::clamp(c + (static_cast<int>((S >> 40) & 0xFF) - 128) * 150 / 128, 0, 1000);
            CHECK(corruption_c_eff(c, stand) == want);
            CHECK(std::abs(corruption_c_eff(c, stand) - c) <= 150);
        }
    }
    CHECK(corruption_c_eff(1000, 0xFFFFFFFFu) == 1000);
    CHECK(corruption_c_eff(10, 0) == 0);
    CHECK(corruption_c_eff(500, 0x00008000u) == 500);
}

TEST_CASE("U112 (spec U109) effects: each share of 7.4 over 10^5 instances") {
    CHECK(corruption_dead_share(0) == 0);
    CHECK(corruption_dead_share(100) == 0);
    CHECK(corruption_dead_share(300) == 452);
    CHECK(corruption_dead_share(600) == 950);
    CHECK(corruption_dead_share(500) == 904);
    CHECK(corruption_dead_share(1000) == 950);
    CHECK(corruption_shrub_keep(300) == 790);
    CHECK(corruption_shrub_keep(1000) == 300);
    CHECK(corruption_dry_share(300) == 450);
    CHECK(corruption_dry_share(1000) == 1000);
    CHECK(corruption_bare_raise(600) == 450);
    CHECK(corruption_bare_raise(1000) == 750);
    CHECK(corruption_flower_keep(100) == 500);
    CHECK(corruption_flower_keep(300) == 0);
    std::vector<std::uint8_t> px = {255, 255, 255, 255, 100, 100, 100, 255, 255, 255, 255, 255};
    const std::vector<std::uint16_t> c = {1000, 500, 1000};
    corrupt_colours(px, 4, c, std::vector<std::uint8_t>{1, 1, 0});
    CHECK(px[0] == 148);  // tune 2: (580, 580, 700) from c 500
    CHECK(px[1] == 148);
    CHECK(px[2] == 179);
    CHECK(px[3] == 255);
    CHECK(px[4] == 58);  // 100 x 580 / 1000
    CHECK(px[5] == 58);
    CHECK(px[6] == 70);
    CHECK(px[8] == 255);  // not land
    SpeciesContext ctx;
    ctx.seed = 9;
    for (int s : {1, 2, 4, 13, 18, 3, 5, 6, 14, 20, 21, 22}) {
        ctx.mask |= 1u << static_cast<unsigned>(s);
    }
    for (const int cv : {0, 100, 300, 600, 1000}) {
        int dead = 0;
        int dry = 0;
        int flowers = 0;
        int shrubs = 0;
        std::map<int, int> model;
        for (std::uint64_t i = 0; i < 100000; ++i) {
            Instance in;
            in.hash = mix64(i + 17u);
            in.stand = static_cast<std::uint32_t>(i / 100);
            in.ground = 2;
            // Class A: no natural dead, so every dead tree is corrupted.
            const SpeciesPick p = species_draw_v9(1, in, PlaceClass::A, 2, ctx, cv);
            if (p.corrupted) {
                ++dead;
                ++model[p.slot];
            }
            shrubs += species_draw_v9(2, in, PlaceClass::A, 2, ctx, cv).drawn ? 1 : 0;
            // Own copy of the draw.
            const auto r = [&in](int e) {
                return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(mix64(in.hash ^ std::uint64_t{0x636F727275707421} ^ static_cast<std::uint64_t>(e)))) *
                        1000u) >> 32;
            };
            CHECK(corruption_draw(in.hash, 4) == r(4));
            dry += cv > 0 && r(4) < static_cast<std::uint64_t>(corruption_dry_share(cv)) ? 1 : 0;
            flowers += cv == 0 || r(6) < static_cast<std::uint64_t>(corruption_flower_keep(cv)) ? 1 : 0;
        }
        INFO("c = ", cv);
        CHECK(std::abs(dead / 1000.0 - corruption_dead_share(cv) / 10.0) <= 1.5);
        CHECK(std::abs(shrubs / 1000.0 - (cv == 0 ? 100.0 : corruption_shrub_keep(cv) / 10.0)) <= 1.5);
        CHECK(std::abs(dry / 1000.0 - (cv == 0 ? 0.0 : corruption_dry_share(cv) / 10.0)) <= 1.5);
        CHECK(std::abs(flowers / 1000.0 - (cv == 0 ? 100.0 : corruption_flower_keep(cv) / 10.0)) <= 1.5);
        if (dead > 2000) {
            const double total = dead;
            if (cv < 500) {
                CHECK(std::abs(model[20] / total - 0.9) <= 0.02);  // tuning round (spec 0.7, 0.3)
                CHECK(std::abs(model[22] / total - 0.1) <= 0.02);
            } else {
                CHECK(std::abs(model[20] / total - 0.45) <= 0.02);
                CHECK(std::abs(model[21] / total - 0.45) <= 0.02);
                CHECK(std::abs(model[22] / total - 0.10) <= 0.02);
            }
        }
    }
}

TEST_CASE("U116 (spec U113) info text: licence forms, each source text, natural and corrupted dead") {
    std::string problem;
    const Layout layout = *layout_for(512, 512, problem);
    ModelAsset by;
    by.name = "lp_oak_1";
    by.variant = "large 1";
    by.licence = "CC-BY-4.0";
    by.title = "Oak trees pack (17var, LODs, seasons, gameready)";
    by.author = "LOLIPOP";
    ModelAsset cc0;
    cc0.name = "dead_tree_trunk";
    cc0.variant = "1";
    cc0.licence = "CC0-1.0";
    cc0.source = "Poly Haven";
    ModelAsset wl;
    wl.name = "wl_spruce";
    wl.variant = "1";
    wl.licence = "CC0-1.0";
    wl.source = WOODLAND_SOURCE;
    wl.author = "Outobugi";
    ModelInfo info;
    info.slot = 0;
    info.asset = &by;
    CHECK(model_info_text(info, layout) ==
          "oak (large 1), asset lp_oak_1; \"Oak trees pack (17var, LODs, seasons, gameready)\" by LOLIPOP, CC-BY-4.0; corruption 0");
    info.slot = 8;
    info.asset = &cc0;
    CHECK(model_info_text(info, layout) == "snag (1), asset dead_tree_trunk; Poly Haven, CC0-1.0; corruption 0");
    info.slot = 2;
    info.asset = &wl;
    CHECK(model_info_text(info, layout) ==
          "spruce (1), asset wl_spruce; WOODLAND shape by Outobugi, CC0-1.0; CC0 textures; corruption 0");
    // Each source text, with distance and bearing; the land without.
    const std::vector<CorruptionSource> s = corruption_sources(fixture(1300));
    info.slot = 20;
    info.asset = &cc0;
    info.c_eff = 620;
    info.corrupted = true;
    const Vec2 lair = cell_to_world(layout, 100, 100);
    info.X = lair.x;
    info.Z = lair.z + 500.0f;  // 500 m south of the lair
    info.source = find(s, 1, 10);
    CHECK(model_info_text(info, layout) ==
          "gnarled dead tree (1), asset dead_tree_trunk; Poly Haven, CC0-1.0; corruption 0.62 from lair Gloomhollow of Skarn (wyrm), 500 m N; "
          "dead by corruption");
    const std::map<std::pair<int, std::int64_t>, std::string> texts = {
        {{2, 11}, "lair Deepden of Hrolf (troll)"}, {{3, 12}, "lair Barrowmere of the Pale King (wight)"},
        {{4, 15}, "lair Bone Pit"},                 {{5, 6}, "Morvath abroad"},
        {{6, 100}, "blight of 1000"},               {{7, 101}, "hold lost in 1100"},
        {{8, 20}, "ruin of Ashford (overrun, 1200)"}, {{9, 21}, "ruin of Millbrook (plague, 1300)"},
    };
    for (const auto& [key, text] : texts) {
        info.source = find(s, key.first, key.second);
        REQUIRE(info.source != nullptr);
        CHECK(model_info_text(info, layout).find("from " + text + ", ") != std::string::npos);
    }
    info.source = find(s, 10, 4);
    info.slot = 19;
    info.corrupted = false;
    CHECK(model_info_text(info, layout) ==
          "standing dead tree (1), asset dead_tree_trunk; Poly Haven, CC0-1.0; corruption 0.62 from land of the Horde of Gul (orcs); natural dead");
    info.slot = 22;
    info.asset = nullptr;
    info.c_eff = 0;
    CHECK(model_info_text(info, layout) == "stump (placeholder); corruption 0; natural dead");
}

// Gate 3 (by hand): the corruption grid of the terrain check's world (seed
// 49 at 512) and of seed 42 at 1024 at the present and at a year before the
// first source. UNMAPPED_CORRUPTION_WORLD names one world; else both
// default paths. gdext-terrain-tests -ts=corruption-dump --no-skip.
TEST_SUITE("corruption-dump" * doctest::skip()) {
TEST_CASE("gate 3: corruption sources and grids") {
    using namespace unmapped::terrain::testing;
    namespace history = worldgen::history;
    std::vector<std::string> paths;
    const std::string one = env_or("UNMAPPED_CORRUPTION_WORLD", "");
    if (!one.empty()) {
        paths.push_back(one);
    } else {
        paths.push_back(home_dir() + "/.cache/the-unmapped/build/The-UnMapped/linux-gcc-release/gdext/terrain-check/w512/world.db");
        paths.push_back(home_dir() + "/.cache/the-unmapped/out/seed42-1024.db");
    }
    for (const std::string& path : paths) {
        auto opened = worldgen::db::WorldReader::open(path);
        REQUIRE_MESSAGE(opened.ok(), path);
        const worldgen::db::WorldReader& reader = opened.value();
        auto loaded = history::load_history(reader);
        REQUIRE_MESSAGE(loaded.ok(), path);
        const history::LoadedHistory& h = loaded.value();
        auto index = worldgen::inspect::MarkerIndex::load(reader, h);
        REQUIRE(index.ok());
        std::vector<std::uint16_t> region;
        read_layer_into(reader, "region", region);
        const int n = static_cast<int>(reader.map_size());
        const std::int64_t end = h.timeline.end_year();
        const std::int64_t first = first_corruption_year(h, index.value());
        std::vector<std::int64_t> years = {end};
        if (first > 0) {
            years.push_back(first - 1);
        }
        for (const std::int64_t y : years) {
            const auto t0 = std::chrono::steady_clock::now();
            const std::vector<CorruptionSource> src = corruption_sources(corruption_facts(h, index.value(), y));
            const auto t1 = std::chrono::steady_clock::now();
            const CorruptionGrid g = corruption_grid(n, src, region);
            const auto t2 = std::chrono::steady_clock::now();
            std::array<int, 11> per_row{};
            const CorruptionSource* strongest = nullptr;
            for (const CorruptionSource& s : src) {
                ++per_row[static_cast<std::size_t>(s.row)];
                if (strongest == nullptr || s.s > strongest->s) {
                    strongest = &s;
                }
            }
            const CorruptionStats st = corruption_stats(g);
            std::string text = path + " year " + std::to_string(y) + " (end " + std::to_string(end) + ", first source " +
                               std::to_string(first) + "): sources " + std::to_string(src.size()) + " by row";
            for (int r = 1; r <= 10; ++r) {
                text += " " + std::to_string(r) + ":" + std::to_string(per_row[static_cast<std::size_t>(r)]);
            }
            if (strongest != nullptr) {
                text += "; strongest row " + std::to_string(strongest->row) + " s " + std::to_string(strongest->s) + " (" +
                        strongest->text + ") at cell " + std::to_string(strongest->x) + "," + std::to_string(strongest->y);
            }
            text += "; cells above 300: " + std::to_string(st.above_300) + "; largest c " + std::to_string(st.largest);
            if (st.largest_cell >= 0) {
                const std::int32_t i = g.nearest[static_cast<std::size_t>(st.largest_cell)];
                text += " at cell " + std::to_string(st.largest_cell % n) + "," + std::to_string(st.largest_cell / n) + " from " +
                        src[static_cast<std::size_t>(i)].text;
            }
            text += "; sources " + std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count()) +
                    " ms, grid " + std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(t2 - t1).count()) + " ms";
            text += "\n  " + corruption_status_line(src, y, g);
            MESSAGE(text);
            if (y < end) {
                CHECK(src.empty());
                CHECK(st.largest == 0);
            }
        }
    }
}
}
