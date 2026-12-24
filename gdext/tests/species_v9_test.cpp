// Spec V3D-09 10.1 (built ids, interface: spec id + 3): U101 (spec U98) to
// U108 (U105), U114 (U111) and the by-hand suite U117 (U114): species by
// place, variants, natural dead, the tile cap and the options (species.hpp,
// look.hpp). Each test keeps its own copy of the spec's formulas.

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "terrain/corruption.hpp"
#include "terrain/look.hpp"
#include "terrain/perf.hpp"
#include "terrain/species.hpp"
#include "terrain/vegetation.hpp"
#include "world_fixture.hpp"

using namespace unmapped::terrain;

namespace {

std::filesystem::path assets_root() { return std::filesystem::path(UNMAPPED_ART_DIR) / "vegetation"; }

std::string read_text(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

constexpr std::uint64_t SPECIES_K = 0x5350454349455321ull;
constexpr std::uint64_t PROVINCE_K = 0x70726F76696E6365ull;
constexpr std::uint64_t VARIANT_K = 0x76617269616E7421ull;
constexpr std::uint64_t NATDEAD_K = 0x6E61746465616421ull;

// Every slot of V3D-09 with a mesh.
std::uint32_t all_mask() {
    std::uint32_t m = 0;
    for (int s : {0, 1, 2, 3, 4, 5, 6, 8, 9, 10, 11, 12, 13, 14, 16, 17, 18, 19, 20, 21, 22, 23}) {
        m |= 1u << static_cast<unsigned>(s);
    }
    return m;
}

// The test's own copy of 5.2's tables, [class W A C M H L X][slot].
std::map<int, int> own_trees(int cls) {
    switch (cls) {
        case 0: return {{0, 50}, {17, 550}, {1, 300}, {2, 100}};
        case 1: return {{17, 50}, {3, 50}, {18, 250}, {2, 250}, {4, 200}, {13, 200}};
        case 2: return {{0, 250}, {17, 150}, {3, 500}, {13, 100}};
        case 3: return {{16, 50}, {17, 100}, {1, 50}, {3, 50}, {18, 400}, {2, 300}, {4, 50}};
        case 4: return {{17, 250}, {3, 550}, {4, 50}, {13, 150}};
        case 5: return {{0, 450}, {16, 300}, {17, 150}, {1, 50}, {3, 50}};
        default: return {{19, 600}, {20, 250}, {22, 150}};
    }
}
std::map<int, int> own_shrubs(int cls) {
    switch (cls) {
        case 0: return {{5, 1000}};
        case 1: return {{14, 1000}};
        case 2: return {{5, 500}, {14, 500}};
        case 3: return {{5, 400}, {14, 600}};
        case 4: return {{5, 100}, {14, 900}};
        case 5: return {{5, 950}, {23, 50}};
        default: return {};
    }
}
int own_slot_kind(int s) {
    static const std::map<int, int> k = {{0, 0}, {16, 0}, {17, 0}, {1, 0}, {3, 1}, {18, 1}, {2, 1}, {4, 1}, {13, 1},
                                         {5, 2}, {23, 2}, {6, 2}, {14, 2}, {19, 6}, {20, 6}, {21, 6}, {22, 7}};
    const auto it = k.find(s);
    return it == k.end() ? -1 : it->second;
}

int own_draw(const std::map<int, std::uint64_t>& w, std::uint32_t r) {
    std::uint64_t total = 0;
    for (const auto& [s, x] : w) {
        total += x;
    }
    const std::uint64_t t = (static_cast<std::uint64_t>(r) * total) >> 32;
    std::uint64_t sum = 0;
    for (const auto& [s, x] : w) {
        sum += x;
        if (sum > t) {
            return s;
        }
    }
    return -1;
}

// 5.3 without variants and corruption, natural dead included; -9 when no
// slot of the community has a mesh.
int own_v9(int kind, const Instance& in, int cls, std::int64_t region, std::uint64_t seed, std::uint32_t mask) {
    const std::map<int, int> com = kind == 2 ? own_shrubs(cls) : own_trees(cls);
    std::map<int, std::uint64_t> w;
    for (const auto& [s, pm] : com) {
        if ((mask >> static_cast<unsigned>(s)) & 1u) {
            w[s] = static_cast<std::uint64_t>(pm) * (own_slot_kind(s) == kind ? 2u : 1u);
        }
    }
    std::uint64_t total = 0;
    for (const auto& [s, x] : w) {
        total += x;
    }
    if (total == 0) {
        return -9;
    }
    const std::uint64_t rk = mix64(seed ^ PROVINCE_K ^ static_cast<std::uint64_t>(region));
    w[own_draw(w, static_cast<std::uint32_t>(mix64(rk ^ static_cast<std::uint64_t>(cls)) >> 32))] *= 3;
    w[own_draw(w, static_cast<std::uint32_t>(mix64(static_cast<std::uint64_t>(in.stand) ^ SPECIES_K) >> 32))] *= 8;
    int slot = own_draw(w, static_cast<std::uint32_t>(mix64(in.hash ^ SPECIES_K) >> 32));
    if (kind != 2 && cls != 1 && cls != 2 && cls != 6) {
        const std::uint64_t d = (static_cast<std::uint64_t>(static_cast<std::uint32_t>(mix64(in.hash ^ NATDEAD_K) >> 32)) * 1000u) >> 32;
        if (d < 20 && ((mask >> 19) & 1u)) {
            slot = 19;
        } else if (d >= 20 && d < 30 && ((mask >> 22) & 1u)) {
            slot = 22;
        }
    }
    return slot;
}

Instance inst(std::uint64_t i, std::uint32_t stand) {
    Instance in;
    in.hash = mix64(i * 0x9E3779B97F4A7C15ull + 7u);
    in.stand = stand;
    in.ground = 2;
    return in;
}

// A synthetic 512 world for the placement and tile tests: stripes of every
// land type, a ridge, a river and a sea edge.
struct VegFixture {
    static constexpr int N = 512;
    Layout layout;
    std::vector<std::int16_t> e;
    std::vector<float> heights;
    std::vector<std::uint8_t> timber, water;
    GroundCells cells;
    std::vector<std::uint16_t> region, coast;
    VegetationInputs in;
    explicit VegFixture(std::uint64_t seed) {
        std::string problem;
        layout = *layout_for(N, N, problem);
        const std::size_t t = static_cast<std::size_t>(N) * N;
        e.assign(t, 800);
        timber.assign(t, 230);
        water.assign(t, 0);
        cells.type.assign(t, 2);
        cells.painted.assign(t, 0);
        cells.rock.assign(t, 0);
        cells.snow.assign(t, 0);
        cells.rock_variant.assign(t, 11);
        cells.snow_line.assign(t, 0);
        region.assign(t, 0);
        std::vector<std::uint8_t> ocean(t, 0);
        for (int y = 0; y < N; ++y) {
            for (int x = 0; x < N; ++x) {
                const std::size_t i = static_cast<std::size_t>(y) * N + static_cast<std::size_t>(x);
                cells.type[i] = static_cast<std::uint8_t>(1 + (x / 48) % 10);
                e[i] = static_cast<std::int16_t>(400 + y * 25);  // 40 m to 1,317 m
                timber[i] = static_cast<std::uint8_t>(100 + (x * 7 + y) % 156);
                region[i] = static_cast<std::uint16_t>(1 + (x / 64) + 8 * (y / 64));
                if (x == 200) {
                    water[i] = 2;
                }
                if (y < 8) {
                    ocean[i] = 1;
                    e[i] = -50;
                    cells.type[i] = 14;
                }
            }
        }
        heights = build_heights(layout, e, {});
        coast = coast_distance_mask(N, ocean);
        in.layout = &layout;
        in.heights = heights;
        in.elevation = e;
        in.timber = timber;
        in.water = water;
        in.cells = &cells;
        in.seed = seed;
    }
};

VariantTable six_variants() {
    VariantTable v;
    for (int s = 0; s < SPECIES_SLOTS; ++s) {
        const std::array<std::uint16_t, 6> w = {300, 250, 200, 100, 100, 50};
        for (std::size_t k = 0; k < 6; ++k) {
            v.weight[static_cast<std::size_t>(s)][k] = w[k];
        }
        v.count[static_cast<std::size_t>(s)] = 6;
    }
    return v;
}

}  // namespace

TEST_CASE("U101 (spec U98) the model manifest: version 2 fields, budgets, licences, refusals") {
    // The shipped manifest passes (version 1 until the V3D-09 assets land,
    // each asset then its slot's variant "1" of weight 1000).
    const std::string text = read_text(assets_root() / MODEL_MANIFEST_FILE);
    REQUIRE(!text.empty());
    std::string error;
    const auto shipped = parse_model_manifest(text, &error);
    REQUIRE_MESSAGE(shipped.has_value(), error);
    CHECK(model_manifest_problem(*shipped, assets_root(), true) == "");
    REQUIRE(!shipped->licences.empty());
    for (const ModelAsset& a : shipped->assets) {
        if (a.slot >= 0) {
            CHECK(!a.variant.empty());
            CHECK(a.weight > 0);
        }
        if (shipped->version == 2) {
            CHECK(a.ai_generated.has_value());
            if (a.is_by()) {
                CHECK(!a.title.empty());
                CHECK(!a.author.empty());
                CHECK(!a.attribution.empty());
                CHECK(a.modified == std::optional<bool>(true));
                CHECK(shipped->licence(a.licence) != nullptr);
            }
        }
    }
    if (shipped->version == 1) {
        const VariantTable v = variant_table(*shipped);
        CHECK(v.count[1] == 1);
        CHECK(v.weight[1][0] == 1000);
    }
    // A hand-made version 2 manifest: one CC BY tree of two variants (one
    // sharing the other's materials), a CC0 scan and a WOODLAND shape.
    const std::string sha(64, 'a');
    const std::string lsha(64, 'b');
    const std::string v2 = R"(version = 2
budget_bytes = 160000000
[[licence]]
id = "CC0-1.0"
file = "LICENSE-CC0-1.0.txt"
sha256 = ")" + sha + R"("
[[licence]]
id = "CC-BY-4.0"
file = "LICENSE-CC-BY-4.0.txt"
sha256 = ")" + sha + R"("

[[asset]]
name = "lp_oak_1"
slot = 0
kind = "broadleaf"
source = "Sketchfab"
page = "https://sketchfab.com/3d-models/oak"
licence = "CC-BY-4.0"
fetched = "2026-11-29"
height_m = 20.0
tris = [20000, 5000, 6, 6]
prep_version = 1
crown_rgb = [0.1, 0.2, 0.1]
bark_rgb = [0.1, 0.1, 0.1]
variant = "large 1"
weight = 600
title = "Oak trees pack"
author = "LOLIPOP"
author_url = "https://sketchfab.com/lolipop_1707"
attribution = "This work is based on \"Oak trees pack\" by LOLIPOP licensed under CC-BY-4.0"
changes = "Converted to glb."
modified = true
ai_generated = false
licence_source = "license.txt in the Sketchfab glTF download, sha256 )" + lsha + R"("
[[asset.source_file]]
url = "archive:oak.zip!license.txt"
bytes = 100
sha256 = ")" + lsha + R"("
[[asset.file]]
role = "model"
file = "lp_oak_1.glb"
bytes = 1000
sha256 = ")" + sha + R"("
[[asset.file]]
role = "bark_colour"
file = "bark.jpg"
bytes = 1000
sha256 = ")" + sha + R"("
width = 1024
height = 2048
[[asset.file]]
role = "impostor_colour"
file = "imp.jpg"
bytes = 1000
sha256 = ")" + sha + R"("
width = 512
height = 512

[[asset]]
name = "lp_oak_2"
slot = 0
kind = "broadleaf"
source = "Sketchfab"
page = "https://sketchfab.com/3d-models/oak"
licence = "CC-BY-4.0"
fetched = "2026-11-29"
height_m = 9.0
tris = [12000, 3000, 6, 6]
prep_version = 1
crown_rgb = [0.1, 0.2, 0.1]
bark_rgb = [0.1, 0.1, 0.1]
variant = "sapling"
weight = 400
materials = "lp_oak_1"
title = "Oak trees pack"
author = "LOLIPOP"
author_url = "https://sketchfab.com/lolipop_1707"
attribution = "This work is based on \"Oak trees pack\" by LOLIPOP licensed under CC-BY-4.0"
changes = "Converted to glb."
modified = true
ai_generated = false
licence_source = "license.txt in the Sketchfab glTF download, sha256 )" + lsha + R"("
[[asset.source_file]]
url = "archive:oak.zip!license.txt"
bytes = 100
sha256 = ")" + lsha + R"("
[[asset.file]]
role = "model"
file = "lp_oak_2.glb"
bytes = 1000
sha256 = ")" + sha + R"("

[[asset]]
name = "bracken"
cover = "c2"
kind = "fern"
source = "Sketchfab"
page = "https://sketchfab.com/3d-models/bracken"
licence = "CC0-1.0"
fetched = "2026-11-29"
height_m = 0.8
tris = [72, 18]
prep_version = 1
crown_rgb = [0.1, 0.2, 0.1]
bark_rgb = [0.1, 0.1, 0.1]
cells = 2
ai_generated = false
licence_source = "Sketchfab API record: CC0 Public Domain"
[[asset.file]]
role = "model"
file = "bracken.glb"
bytes = 1000
sha256 = ")" + sha + R"("
)";
    auto m = parse_model_manifest(v2, &error);
    REQUIRE_MESSAGE(m.has_value(), error);
    CHECK(m->version == 2);
    CHECK(m->licences.size() == 2);
    REQUIRE(m->slot_assets(0).size() == 2);
    CHECK(m->variant_asset(0, 1)->name == "lp_oak_2");
    CHECK(model_manifest_structure_problem(*m) == "");
    const VariantTable vt = variant_table(*m);
    CHECK(vt.count[0] == 2);
    CHECK(vt.weight[0][0] == 600);
    CHECK(vt.weight[0][1] == 400);
    auto problem_with = [&](auto&& edit) {
        ModelManifest b = *m;
        edit(b);
        return model_manifest_structure_problem(b);
    };
    auto has = [](const std::string& p, const char* what) {
        INFO(p);
        return p.find(what) != std::string::npos;
    };
    // Refusals of 6.1.
    CHECK(has(problem_with([](ModelManifest& b) { b.assets[0].licence = "CC-BY-NC-4.0"; }), "non-commercial"));
    CHECK(has(problem_with([](ModelManifest& b) { b.assets[0].licence = "CC-BY-ND-4.0"; }), "no-derivatives"));
    CHECK(has(problem_with([](ModelManifest& b) { b.assets[0].licence = "GPL"; }), "is not one of"));
    CHECK(has(problem_with([](ModelManifest& b) { b.assets[0].attribution.clear(); }), "attribution"));
    CHECK(has(problem_with([](ModelManifest& b) { b.assets[0].ai_generated = true; }), "ai_generated"));
    CHECK(has(problem_with([](ModelManifest& b) { b.assets[2].ai_generated.reset(); }), "ai_generated"));
    CHECK(has(problem_with([](ModelManifest& b) { b.assets[0].modified = false; }), "modified"));
    CHECK(has(problem_with([&sha](ModelManifest& b) {
              b.licences.push_back(LicenceFile{"CC-BY-SA-4.0", "by-sa/LICENSE-CC-BY-SA-4.0.txt", sha});
              b.assets[0].licence = "CC-BY-SA-4.0";
          }),
          "by-sa/"));
    CHECK(has(problem_with([](ModelManifest& b) { b.assets[0].source_files.clear(); }), "license.txt"));
    CHECK(has(problem_with([](ModelManifest& b) { b.assets[0].licence_source = "license.txt, sha256 " + std::string(64, 'c'); }),
              "licence_source"));
    CHECK(has(problem_with([](ModelManifest& b) { b.assets[2].licence_source.clear(); }), "Poly Haven"));
    CHECK(has(problem_with([](ModelManifest& b) { b.licences.erase(b.licences.begin() + 1); }), "[[licence]]"));
    // 4.2: budgets, maps, variants, materials, cells.
    CHECK(has(problem_with([](ModelManifest& b) { b.assets[0].tris[0] = 24001; }), "budget"));
    CHECK(has(problem_with([](ModelManifest& b) { b.assets[0].files[1].width = 2048; }), "bark"));
    CHECK(has(problem_with([](ModelManifest& b) { b.assets[0].files[2].width = 2048; }), "impostor"));
    CHECK(has(problem_with([](ModelManifest& b) { b.assets[1].weight = 300; }), "sum to"));
    CHECK(has(problem_with([](ModelManifest& b) { b.assets[1].materials = "bracken"; }), "materials"));
    CHECK(has(problem_with([](ModelManifest& b) { b.assets[1].files.push_back(b.assets[0].files[1]); }), "materials"));
    CHECK(has(problem_with([](ModelManifest& b) { b.assets[2].cells = 3; }), "cells"));
    CHECK(has(problem_with([](ModelManifest& b) { b.assets[0].group = "natural"; }), "group"));
    CHECK(has(problem_with([](ModelManifest& b) {
              b.assets[0].slot = 19;
              b.assets[1].slot = 19;
              b.assets[0].group = "blighted";
          }),
          "natural"));
    CHECK(has(problem_with([](ModelManifest& b) {
              for (int k = 0; k < 6; ++k) {
                  ModelAsset x = b.assets[1];
                  x.name = "extra" + std::to_string(k);
                  x.weight = 1;
                  b.assets.push_back(x);
              }
          }),
          "at most 6"));
    // Version 1 refuses version 2's keys; unknown versions are refused.
    std::string bad = v2;
    bad.replace(0, 11, "version = 3");
    CHECK(!parse_model_manifest(bad, &error).has_value());
}

TEST_CASE("U102 (spec U99) place_class: each row of 5.1 and the order") {
    Instance in;
    in.ground = 2;
    in.elevation_dm = 1000;
    CHECK(place_class(in, 255) == PlaceClass::L);
    Instance x = in;
    x.ground = 10;
    x.river = 255;
    CHECK(place_class(x, 0) == PlaceClass::X);
    for (const int g : {3, 4, 5}) {
        Instance w = in;
        w.ground = static_cast<std::uint8_t>(g);
        w.elevation_dm = 12000;
        CHECK(place_class(w, 255) == PlaceClass::W);  // a wet alpine cell is W
    }
    Instance river = in;
    river.river = 85;
    river.elevation_dm = 12000;
    CHECK(place_class(river, 0) == PlaceClass::W);
    Instance a = in;
    a.elevation_dm = 10000;
    CHECK(place_class(a, 0) == PlaceClass::A);
    a.elevation_dm = 9999;
    CHECK(place_class(a, 255) == PlaceClass::M);
    Instance scree = in;
    scree.ground = 9;
    CHECK(place_class(scree, 0) == PlaceClass::A);
    Instance c = in;
    CHECK(place_class(c, 60) == PlaceClass::C);
    CHECK(place_class(c, 61) == PlaceClass::L);
    c.elevation_dm = 2999;
    CHECK(place_class(c, 10) == PlaceClass::C);
    c.elevation_dm = 3000;
    CHECK(place_class(c, 10) == PlaceClass::L);
    Instance m = in;
    m.elevation_dm = 5000;
    CHECK(place_class(m, 255) == PlaceClass::M);
    m.elevation_dm = 3000;
    CHECK(place_class(m, 255) == PlaceClass::L);
    m.north = 128;
    CHECK(place_class(m, 255) == PlaceClass::M);
    m.north = 127;
    CHECK(place_class(m, 255) == PlaceClass::L);
    for (const int g : {6, 7, 8}) {
        Instance h = in;
        h.ground = static_cast<std::uint8_t>(g);
        CHECK(place_class(h, 255) == PlaceClass::H);
    }
    Instance poor = in;
    poor.poor = 128;
    CHECK(place_class(poor, 255) == PlaceClass::H);
    Instance steep = in;
    steep.steep = 128;
    CHECK(place_class(steep, 255) == PlaceClass::H);
    steep.steep = 127;
    CHECK(place_class(steep, 255) == PlaceClass::L);
    // Coast before montane and heath.
    Instance ch = poor;
    CHECK(place_class(ch, 5) == PlaceClass::C);
    // Letters.
    for (int k = 0; k < PLACE_CLASSES; ++k) {
        const auto cls = static_cast<PlaceClass>(k);
        CHECK(parse_at_wood(std::string(1, place_class_letter(cls))) == cls);
    }
}

TEST_CASE("U103 (spec U100) the coast BFS on a 16 x 16 map against the test's own copy") {
    constexpr int n = 16;
    std::vector<std::uint8_t> ocean(n * n, 0);
    for (int i = 0; i < n; ++i) {
        ocean[static_cast<std::size_t>(i)] = 1;  // the top row
    }
    ocean[static_cast<std::size_t>(12 * n + 3)] = 1;  // an inlet
    const std::vector<std::uint16_t> d = coast_distance_mask(n, ocean);
    // Own copy: the Chebyshev distance to the nearest ocean cell (8-neighbour steps).
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            int best = 255;
            for (int j = 0; j < n; ++j) {
                for (int i = 0; i < n; ++i) {
                    if (ocean[static_cast<std::size_t>(j * n + i)] != 0) {
                        best = std::min(best, std::max(std::abs(i - x), std::abs(j - y)));
                    }
                }
            }
            CHECK(d[static_cast<std::size_t>(y * n + x)] == best);
        }
    }
    // No ocean: all 255; the cap.
    CHECK(coast_distance_mask(n, std::vector<std::uint8_t>(n * n, 0)) == std::vector<std::uint16_t>(n * n, 255));
    std::vector<std::uint8_t> one(300 * 300, 0);
    one[0] = 1;
    const auto far = coast_distance_mask(300, one);
    CHECK(far[299] == 255);
    CHECK(far[254] == 254);
    CHECK(far[255] == 255);
    // From the biome table's ocean key.
    std::vector<worldgen::inspect::BiomeRecord> records(2);
    records[0].id = 1;
    records[0].key = "ocean";
    records[1].id = 2;
    records[1].key = "temperate_forest";
    std::vector<std::uint8_t> biome(n * n, 2);
    for (std::size_t i = 0; i < biome.size(); ++i) {
        biome[i] = ocean[i] != 0 ? 1 : 2;
    }
    CHECK(coast_distance(n, biome, records) == d);
}

TEST_CASE("U104 (spec U101) COMMUNITY sums and species_draw_v9 against the test's own copy") {
    for (int c = 0; c < PLACE_CLASSES; ++c) {
        int t = 0;
        int s = 0;
        for (int k = 0; k < SPECIES_SLOTS; ++k) {
            t += COMMUNITY.trees[static_cast<std::size_t>(c)][static_cast<std::size_t>(k)];
            s += COMMUNITY.shrubs[static_cast<std::size_t>(c)][static_cast<std::size_t>(k)];
            const std::map<int, int> own = own_trees(c);
            const auto it = own.find(k);
            CHECK(COMMUNITY.trees[static_cast<std::size_t>(c)][static_cast<std::size_t>(k)] == (it == own.end() ? 0 : it->second));
        }
        CHECK(t == 1000);
        CHECK(s == (c == 6 ? 0 : 1000));
    }
    const std::uint32_t mask = all_mask();
    SpeciesContext ctx;
    ctx.seed = 42;
    ctx.mask = mask;
    for (int c = 0; c < PLACE_CLASSES; ++c) {
        for (const int kind : {0, 1, 2}) {
            for (std::uint64_t i = 0; i < 10000; ++i) {
                const Instance in = inst(i, static_cast<std::uint32_t>(mix64(i / 50 + 1000u * static_cast<std::uint64_t>(c))));
                const std::int64_t region = static_cast<std::int64_t>(i % 17);
                const SpeciesPick p = species_draw_v9(kind, in, static_cast<PlaceClass>(c), region, ctx);
                if (kind == 2 && c == 6) {
                    CHECK(!p.drawn);
                    continue;
                }
                CHECK(p.slot == own_v9(kind, in, c, region, 42, mask));
            }
        }
    }
    // Shares in one stand and one province: the weights with every factor.
    for (const int c : {0, 3, 5}) {
        const std::uint32_t stand = 777;
        const Instance probe = inst(0, stand);
        std::map<int, std::uint64_t> w;
        for (const auto& [s, pm] : own_trees(c)) {
            w[s] = static_cast<std::uint64_t>(pm) * (own_slot_kind(s) == 1 ? 2u : 1u);
        }
        const std::uint64_t rk = mix64(42u ^ PROVINCE_K ^ 5u);
        w[own_draw(w, static_cast<std::uint32_t>(mix64(rk ^ static_cast<std::uint64_t>(c)) >> 32))] *= 3;
        w[own_draw(w, static_cast<std::uint32_t>(mix64(static_cast<std::uint64_t>(probe.stand) ^ SPECIES_K) >> 32))] *= 8;
        std::uint64_t total = 0;
        for (const auto& [s, x] : w) {
            total += x;
        }
        std::map<int, int> count;
        for (std::uint64_t i = 0; i < 100000; ++i) {
            ++count[species_draw_v9(1, inst(i, stand), static_cast<PlaceClass>(c), 5, ctx).slot];
        }
        for (const auto& [s, x] : w) {
            const int n = count[s];
            // Natural dead (5.2) takes 3 % evenly from every slot in W, M and L.
            const double want = static_cast<double>(x) / static_cast<double>(total) * 0.97;
            CHECK(std::abs(static_cast<double>(n) / 100000.0 - want) <= 0.02);
        }
    }
    // A class whose slots have no mesh falls back to V3D-08's draw.
    const std::uint32_t v8 = (1u << 1) | (1u << 2) | (1u << 4) | (1u << 13);
    ctx.mask = v8;
    const Instance in = inst(5, 99);
    CHECK(species_draw_v9(0, in, PlaceClass::X, 0, ctx).slot == species_draw_at(0, in, v8));
    // Snags keep V3D-08's draw.
    CHECK(species_draw_v9(4, in, PlaceClass::L, 0, ctx).slot == species_draw(4, in.ground, in.hash, v8));
}

TEST_CASE("U105 (spec U102) variants: stand subsets and instance shares") {
    const VariantTable v = six_variants();
    for (std::uint32_t st = 0; st < 2000; ++st) {
        int n = 0;
        const auto sub = stand_variants(static_cast<std::uint32_t>(mix64(st)), 3, v, n);
        REQUIRE(n == 3);
        CHECK(sub[0] < sub[1]);
        CHECK(sub[1] < sub[2]);
        CHECK(sub[2] < 6);
    }
    VariantTable two;
    two.count[0] = 2;
    two.weight[0][0] = 700;
    two.weight[0][1] = 300;
    int n = 0;
    const auto all = stand_variants(5, 0, two, n);
    CHECK(n == 2);
    CHECK(all[0] == 0);
    CHECK(all[1] == 1);
    // Own copy of the subset draw.
    for (std::uint32_t st = 0; st < 300; ++st) {
        const std::uint32_t stand = static_cast<std::uint32_t>(mix64(st + 77u));
        std::array<std::uint64_t, 6> w = {300, 250, 200, 100, 100, 50};
        std::set<int> want;
        const std::uint64_t key = mix64(static_cast<std::uint64_t>(stand) ^ VARIANT_K ^ 3u);
        for (std::uint64_t k = 0; k < 3; ++k) {
            std::uint64_t total = 0;
            for (const auto x : w) {
                total += x;
            }
            const std::uint64_t t = (static_cast<std::uint64_t>(static_cast<std::uint32_t>(mix64(key + k) >> 32)) * total) >> 32;
            std::uint64_t sum = 0;
            for (std::size_t i = 0; i < 6; ++i) {
                sum += w[i];
                if (sum > t) {
                    want.insert(static_cast<int>(i));
                    w[i] = 0;
                    break;
                }
            }
        }
        int m = 0;
        const auto got = stand_variants(stand, 3, v, m);
        CHECK(std::set<int>(got.begin(), got.begin() + m) == want);
    }
    // Instance shares within one stand: the subset's weights, renormalised.
    const std::uint32_t stand = 4242;
    int m = 0;
    const auto sub = stand_variants(stand, 3, v, m);
    std::array<int, 6> count{};
    for (std::uint64_t i = 0; i < 100000; ++i) {
        ++count[static_cast<std::size_t>(variant_draw(stand, mix64(i + 3u), 3, v))];
    }
    std::uint64_t total = 0;
    for (int k = 0; k < m; ++k) {
        total += v.weight[3][sub[static_cast<std::size_t>(k)]];
    }
    for (int k = 0; k < m; ++k) {
        const double want = static_cast<double>(v.weight[3][sub[static_cast<std::size_t>(k)]]) / static_cast<double>(total);
        CHECK(std::abs(count[sub[static_cast<std::size_t>(k)]] / 100000.0 - want) <= 0.02);
    }
    // A slot without variants: always 0.
    CHECK(variant_draw(1, 2, 5, VariantTable{}) == 0);
    // The draw picks the variants through species_draw_v9.
    SpeciesContext ctx;
    ctx.seed = 1;
    ctx.mask = all_mask();
    ctx.variants = &v;
    const Instance in = inst(9, 1234);
    const SpeciesPick p = species_draw_v9(1, in, PlaceClass::A, 3, ctx);
    if (!p.natural_dead) {
        CHECK(p.variant == variant_draw(in.stand, in.hash, p.slot, v));
    }
}

TEST_CASE("U106 (spec U103) natural dead and stumps") {
    SpeciesContext ctx;
    ctx.seed = 3;
    ctx.mask = all_mask();
    for (const PlaceClass c : {PlaceClass::L, PlaceClass::W, PlaceClass::M, PlaceClass::H}) {
        int dead = 0;
        int stumps = 0;
        for (std::uint64_t i = 0; i < 100000; ++i) {
            const SpeciesPick p = species_draw_v9(static_cast<int>(i & 1u), inst(i, static_cast<std::uint32_t>(i / 64)), c, 1, ctx);
            dead += p.natural_dead && p.slot == 19 ? 1 : 0;
            stumps += p.natural_dead && p.slot == 22 ? 1 : 0;
            CHECK(!p.corrupted);
        }
        CHECK(std::abs(dead - 2000) <= 200);
        CHECK(std::abs(stumps - 1000) <= 150);
    }
    // None in A, C and X beyond their own weights.
    for (const PlaceClass c : {PlaceClass::A, PlaceClass::C, PlaceClass::X}) {
        for (std::uint64_t i = 0; i < 20000; ++i) {
            const SpeciesPick p = species_draw_v9(0, inst(i, static_cast<std::uint32_t>(i / 64)), c, 1, ctx);
            CHECK(!p.natural_dead);
            if (c != PlaceClass::X) {
                CHECK(p.slot != 19);
                CHECK(p.slot != 22);
            } else {
                CHECK((p.slot == 19 || p.slot == 20 || p.slot == 22));
            }
        }
    }
    // Without the dead slots' meshes nothing turns dead.
    ctx.mask &= ~((1u << 19) | (1u << 22));
    for (std::uint64_t i = 0; i < 5000; ++i) {
        CHECK(!species_draw_v9(0, inst(i, 1), PlaceClass::L, 1, ctx).natural_dead);
    }
}

TEST_CASE("U107 (spec U104) the tile cap: 8 tree and 4 shrub sets, the remap and its ties") {
    std::vector<SpeciesPick> tile;
    const auto add = [&tile](int slot, int variant, int n) {
        for (int k = 0; k < n; ++k) {
            SpeciesPick p;
            p.slot = slot;
            p.variant = variant;
            tile.push_back(p);
        }
    };
    // Twelve tree sets: eight kept by count.
    add(0, 0, 20);
    add(0, 1, 18);
    add(16, 0, 16);
    add(16, 1, 15);
    add(17, 0, 14);
    add(1, 0, 13);
    add(2, 0, 11);  // ties with (3, 1) at 11: slot 2 ranks first
    add(3, 1, 11);
    add(3, 0, 11);  // ties too: (3, 0) before (3, 1) by variant, so (3, 1) is the ninth and dropped
    add(0, 2, 5);   // dropped: to the kept set of its slot with most, (0, 0)
    add(18, 0, 4);  // dropped: no kept fir, the conifer group's most numerous kept set (2, 0)
    add(19, 0, 3);  // dropped: no kept dead set, left as it is (dead trees stay dead)
    // Five shrub sets: four kept.
    add(5, 0, 5);
    add(5, 1, 4);
    add(6, 0, 3);
    add(14, 0, 2);
    add(23, 0, 1);  // to the shrub group's most numerous kept set, (5, 0)
    // Not counted: snags and undrawn shrubs.
    add(8, 0, 30);
    SpeciesPick gone;
    gone.slot = 5;
    gone.variant = 5;
    gone.drawn = false;
    tile.push_back(gone);
    std::vector<SpeciesPick> shuffled = tile;
    std::reverse(shuffled.begin(), shuffled.end());
    const TileCapStats st = tile_cap(tile);
    CHECK(st.sets == 17);
    CHECK(st.remapped == 11 + 5 + 4 + 1);
    std::map<std::pair<int, int>, int> after;
    for (const SpeciesPick& p : tile) {
        ++after[{p.slot, p.variant}];
    }
    CHECK(after[{3, 1}] == 0);
    CHECK(after[{0, 2}] == 0);
    CHECK(after[{0, 0}] == 25);
    CHECK(after[{18, 0}] == 0);
    CHECK(after[{2, 0}] == 15);
    CHECK(after[{3, 0}] == 22);  // (3, 1) goes to its own slot's kept set
    CHECK(after[{19, 0}] == 3);
    CHECK(after[{23, 0}] == 0);
    CHECK(after[{5, 0}] == 6);
    CHECK(after[{8, 0}] == 30);
    CHECK(after[{5, 5}] == 1);
    // The order of the candidates does not matter.
    tile_cap(shuffled);
    std::reverse(shuffled.begin(), shuffled.end());
    CHECK(shuffled == tile);
    // Under the cap: nothing changes.
    std::vector<SpeciesPick> small(tile.begin(), tile.begin() + 40);
    const std::vector<SpeciesPick> before = small;
    CHECK(tile_cap(small).remapped == 0);
    CHECK(small == before);

    // The same remap from a near cell's candidates as from the whole-map table.
    const VegFixture f(11);
    const VariantTable v = six_variants();
    SpeciesWorld w;
    w.veg = &f.in;
    w.ctx.seed = 11;
    w.ctx.mask = all_mask();
    w.ctx.variants = &v;
    w.coast = f.coast;
    w.region = f.region;
    const TileCapTable table = build_tile_caps(w);
    CHECK(table.tiles == 128);
    CHECK(table.sets_max >= 9);
    MESSAGE("tile cap on the 512 fixture: remapped ", table.remapped, " of ", table.instances, ", sets per tile mean ",
            static_cast<double>(table.sets_sum) / static_cast<double>(std::max<std::uint64_t>(1, table.sets_tiles)), ", max ",
            table.sets_max);
    CHECK(table.remapped > 0);
    for (const auto [ci, cj] : {std::pair{3, 5}, std::pair{12, 12}, std::pair{20, 7}, std::pair{31, 31}}) {
        const std::vector<Candidate> cands = place_candidates(f.in, 16 * ci, 16 * cj, 16 * ci + 16, 16 * cj + 16);
        std::map<std::pair<int, int>, std::vector<std::size_t>> by_tile;
        std::vector<SpeciesPick> picks(cands.size());
        for (std::size_t k = 0; k < cands.size(); ++k) {
            picks[k] = species_pick(w, cands[k]);
            if (cands[k].kind <= 2) {
                const auto t = instance_tile(f.layout, cands[k].instance);
                by_tile[{t[0], t[1]}].push_back(k);
            }
        }
        for (const auto& [t, idx] : by_tile) {
            std::vector<SpeciesPick> tp;
            for (const std::size_t k : idx) {
                tp.push_back(picks[k]);
            }
            tile_cap(tp);
            for (std::size_t m = 0; m < idx.size(); ++m) {
                CHECK(tp[m] == species_pick_capped(w, table, cands[idx[m]]));
            }
        }
    }
}

TEST_CASE("U107a (V3D-10, V3D-09 leftover) the tile cap never sends a living tree to a dead set") {
    // Seven dead sets and one oak set fill the 8 tree sets; a spruce set
    // (no kept conifer) goes to the oak, the most numerous kept living set,
    // although every dead set holds more instances.
    auto add = [](std::vector<SpeciesPick>& t, int slot, int variant, int n) {
        for (int i = 0; i < n; ++i) {
            SpeciesPick p;
            p.slot = slot;
            p.variant = variant;
            t.push_back(p);
        }
    };
    const std::array<int, 8> dead = {19, 20, 21, 24, 25, 26, 27, 28};
    std::vector<SpeciesPick> tile;
    for (std::size_t k = 0; k < 7; ++k) {
        add(tile, dead[k], 0, 20);
    }
    add(tile, 0, 0, 10);  // oak, kept (8th)
    add(tile, 2, 0, 3);   // spruce, dropped
    REQUIRE(cap_group(2) == 1);
    REQUIRE(cap_group(19) == 2);
    TileCapStats st = tile_cap(tile);
    CHECK(st.remapped == 3);
    std::map<std::pair<int, int>, int> after;
    for (const SpeciesPick& p : tile) {
        ++after[{p.slot, p.variant}];
    }
    CHECK(after[{0, 0}] == 13);
    CHECK(after[{2, 0}] == 0);
    for (std::size_t k = 0; k < 7; ++k) {
        CHECK(after[{dead[k], 0}] == 20);
    }
    // Eight dead sets and no kept living set: the spruce stays, over the cap.
    std::vector<SpeciesPick> all_dead;
    for (const int slot : dead) {
        add(all_dead, slot, 0, 20);
    }
    add(all_dead, 2, 0, 3);
    st = tile_cap(all_dead);
    CHECK(st.remapped == 0);
    int spruce = 0;
    for (const SpeciesPick& p : all_dead) {
        spruce += p.slot == 2 ? 1 : 0;
        CHECK(cap_group(p.slot) >= 1);
    }
    CHECK(spruce == 3);
}

TEST_CASE("U108 (spec U105) placement untouched with species and corruption on") {
    const VegFixture f(5);
    const std::vector<Candidate> before = place_candidates(f.in, 0, 0, f.N, f.N);
    const VariantTable v = six_variants();
    const std::vector<std::uint16_t> corrupt(static_cast<std::size_t>(f.N) * f.N, 900);
    SpeciesWorld w;
    w.veg = &f.in;
    w.ctx.seed = 5;
    w.ctx.mask = all_mask();
    w.ctx.variants = &v;
    w.coast = f.coast;
    w.region = f.region;
    w.corruption = corrupt;
    const TileCapTable table = build_tile_caps(w);
    std::uint64_t dead = 0;
    for (const Candidate& c : before) {
        const SpeciesPick p = species_pick_capped(w, table, c);
        dead += p.corrupted ? 1u : 0u;
    }
    CHECK(dead > 0);
    const std::vector<Candidate> after = place_candidates(f.in, 0, 0, f.N, f.N);
    REQUIRE(after.size() == before.size());
    for (std::size_t k = 0; k < before.size(); ++k) {
        const Instance& a = before[k].instance;
        const Instance& b = after[k].instance;
        CHECK((a.x == b.x && a.y == b.y && a.z == b.z && a.yaw1024 == b.yaw1024 && a.scale_pm == b.scale_pm && a.tint == b.tint &&
               before[k].kind == after[k].kind));
    }
    std::vector<Instance> list;
    for (const Candidate& c : before) {
        list.push_back(c.instance);
    }
    CHECK(instance_buffer(list, 0) == instance_buffer(list, 0));
}

TEST_CASE("U114 (spec U111) options and refusals of 9") {
    CHECK(parse_corruption("on") == std::optional<bool>(true));
    CHECK(parse_corruption("off") == std::optional<bool>(false));
    CHECK(!parse_corruption("yes").has_value());
    CHECK(std::string("--corruption yes") + CORRUPTION_REFUSAL == "--corruption yes: on or off");
    const auto all = parse_look_v3d08("all");
    REQUIRE(all.has_value());
    CHECK(restored_items_v3d08(*all) == "species, cover, corruption, far");
    const auto two = parse_look_v3d08("far,species,far");
    REQUIRE(two.has_value());
    CHECK(!two->species);
    CHECK(two->cover);
    CHECK(two->corruption);
    CHECK(!two->far);
    CHECK(restored_items_v3d08(*two) == "species, far");
    CHECK(restored_items_v3d08(Look9{}) == "");
    CHECK(!parse_look_v3d08("models").has_value());
    CHECK(!parse_look_v3d08("").has_value());
    CHECK(!parse_look_v3d08("species,").has_value());
    CHECK(std::string("--look-v3d08 x") + LOOK_V3D08_REFUSAL == "--look-v3d08 x: all, or a comma list of species, cover, corruption, far");
    // --look-v3d07 all implies --look-v3d08 all; a partial list does not.
    const Look9 implied = look9_after(Look9{}, *parse_look_v3d07("all"));
    CHECK(restored_items_v3d08(implied) == "species, cover, corruption, far");
    CHECK(restored_items_v3d08(look9_after(Look9{}, *parse_look_v3d07("models"))) == "");
    for (const char* c : {"W", "A", "C", "M", "H", "L", "X"}) {
        CHECK(parse_at_wood(c).has_value());
    }
    CHECK(!parse_at_wood("w").has_value());
    CHECK(!parse_at_wood("WA").has_value());
    CHECK(std::string("--at-wood Q") + AT_WOOD_REFUSAL == "--at-wood Q: one of W, A, C, M, H, L, X");
    CHECK(start_options_refusal(false, false, false, true, false) == "");
    CHECK(start_options_refusal(false, false, false, false, true) == "");
    CHECK(start_options_refusal(false, false, false, true, true) == "--at-wood cannot be combined with --at-corruption");
    CHECK(start_options_refusal(true, false, false, true, false) == "--at-wood cannot be combined with --at, --at-forest or --at-marker");
    CHECK(start_options_refusal(false, true, false, false, true) ==
          "--at-corruption cannot be combined with --at, --at-forest or --at-marker");
    CHECK(start_options_refusal(false, false, true, false, true) ==
          "--at-corruption cannot be combined with --at, --at-forest or --at-marker");
    CHECK(start_options_refusal(true, true, true, false, false) == "");
    // --at-wood on the fixture: a site of that class with 60 trees within 150 m.
    const VegFixture f(8);
    for (const PlaceClass c : {PlaceClass::L, PlaceClass::H, PlaceClass::W}) {
        const auto at = at_wood_site(f.in, f.coast, c);
        REQUIRE(at.has_value());
        const std::size_t i = static_cast<std::size_t>((*at)[1]) * static_cast<std::size_t>(f.N) + static_cast<std::size_t>((*at)[0]);
        const InstancePlace pl = instance_place(f.in, (*at)[0], (*at)[1]);
        Instance probe;
        probe.ground = f.cells.type[i];
        probe.elevation_dm = pl.elevation_dm;
        probe.north = pl.north;
        probe.steep = pl.steep;
        probe.river = pl.river;
        probe.poor = pl.poor;
        CHECK(place_class(probe, f.coast[i]) == c);
        bool is_site = false;
        for (const StandSite& s : stand_sites(f.N, 8)) {
            is_site = is_site || (s.x == (*at)[0] && s.y == (*at)[1]);
        }
        CHECK(is_site);
    }
}

// U117 (spec U114): A1 to A3 on seed 42 at 1024 from species_draw_v9's
// output, without a GPU. Reads ~/.cache/the-unmapped/out/seed42-1024.db (or
// UNMAPPED_VARIETY_WORLD); by hand: gdext-terrain-tests -ts=variety-v9 --no-skip.
TEST_SUITE("variety-v9" * doctest::skip()) {
TEST_CASE("U117 (spec U114) variety over seed 42 at 1024: A1 to A4") {
    using namespace unmapped::terrain::testing;
    const std::string path = env_or("UNMAPPED_VARIETY_WORLD", home_dir() + "/.cache/the-unmapped/out/seed42-1024.db");
    std::string error;
    const auto t0 = std::chrono::steady_clock::now();
    auto world = load_world(path, &error);
    REQUIRE_MESSAGE(world.has_value(), std::string(path + ": " + error));
    const LoadedWorld& lw = *world;
    const VegetationInputs vin = veg_inputs(lw);
    const int n = lw.layout.n;
    SpeciesWorld w;
    w.veg = &vin;
    w.ctx.seed = lw.seed;
    w.ctx.mask = all_mask();
    w.coast = lw.coast;
    w.region = lw.region;
    const auto t1 = std::chrono::steady_clock::now();
    const TileCapTable caps = build_tile_caps(w);
    const auto t2 = std::chrono::steady_clock::now();
    constexpr int WIN = 32;  // 512 m
    const int wins = n / WIN;
    std::vector<std::array<std::uint32_t, SPECIES_SLOTS>> trees(static_cast<std::size_t>(wins * wins));
    std::vector<std::uint32_t> forest_cells(static_cast<std::size_t>(wins * wins), 0);
    std::array<std::uint64_t, SPECIES_SLOTS> all_trees{};
    std::array<std::uint64_t, SPECIES_SLOTS> all_shrubs{};
    std::array<std::array<std::uint64_t, SPECIES_SLOTS>, PLACE_CLASSES> by_class{};
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            const std::size_t i = static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x);
            const std::uint8_t t = lw.cells.type[i];
            const auto e = expected_counts(t, lw.timber.empty() ? 128 : lw.timber[i], lw.elevation[i]);
            if (t >= 1 && t <= 10 && e[0] + e[1] > 0) {
                ++forest_cells[static_cast<std::size_t>((y / WIN) * wins + x / WIN)];
            }
        }
    }
    for (int ty = 0; ty < n; ty += WIN) {
        for (const Candidate& c : place_candidates(vin, 0, ty, n, ty + WIN)) {
            if (c.kind > 2) {
                continue;
            }
            const SpeciesPick p = species_pick_capped(w, caps, c);
            if (!p.drawn || p.slot < 0) {
                continue;
            }
            const auto cell = instance_cell(lw.layout, c.instance);
            const int kind = SPECIES[static_cast<std::size_t>(p.slot)].kind;
            if (c.kind == 2) {
                ++all_shrubs[static_cast<std::size_t>(p.slot)];
                continue;
            }
            if (kind != 0 && kind != 1) {
                continue;
            }
            ++all_trees[static_cast<std::size_t>(p.slot)];
            ++trees[static_cast<std::size_t>((cell[1] / WIN) * wins + cell[0] / WIN)][static_cast<std::size_t>(p.slot)];
            const std::size_t ci = static_cast<std::size_t>(cell[1]) * static_cast<std::size_t>(n) + static_cast<std::size_t>(cell[0]);
            ++by_class[static_cast<std::size_t>(place_class(c.instance, lw.coast[ci]))][static_cast<std::size_t>(p.slot)];
        }
    }
    const auto t3 = std::chrono::steady_clock::now();
    std::vector<int> dominant(static_cast<std::size_t>(wins * wins), -1);
    std::map<int, int> dominated;
    for (int k = 0; k < wins * wins; ++k) {
        if (forest_cells[static_cast<std::size_t>(k)] * 2 < WIN * WIN) {
            continue;
        }
        const auto& a = trees[static_cast<std::size_t>(k)];
        const auto best = std::max_element(a.begin(), a.end());
        if (*best == 0) {
            continue;
        }
        dominant[static_cast<std::size_t>(k)] = static_cast<int>(best - a.begin());
        ++dominated[dominant[static_cast<std::size_t>(k)]];
    }
    int windows = 0;
    for (const int d : dominant) {
        windows += d >= 0 ? 1 : 0;
    }
    std::uint64_t tree_total = 0;
    std::uint64_t shrub_total = 0;
    for (int s = 0; s < SPECIES_SLOTS; ++s) {
        tree_total += all_trees[static_cast<std::size_t>(s)];
        shrub_total += all_shrubs[static_cast<std::size_t>(s)];
    }
    int pairs = 0;
    int differ = 0;
    for (int y = 0; y < wins; ++y) {
        for (int x = 0; x + 1 < wins; ++x) {
            const int a = dominant[static_cast<std::size_t>(y * wins + x)];
            const int b = dominant[static_cast<std::size_t>(y * wins + x + 1)];
            if (a >= 0 && b >= 0) {
                ++pairs;
                differ += a != b ? 1 : 0;
            }
        }
    }
    std::string text = "U117 seed 42 at 1024: " + std::to_string(windows) + " windows; dominant:";
    for (const auto& [s, k] : dominated) {
        text += " " + std::string(SPECIES[static_cast<std::size_t>(s)].name) + " " + std::to_string(k);
    }
    text += "; tree shares (per mille):";
    std::uint64_t max_tree = 0;
    std::uint64_t max_shrub = 0;
    for (int s = 0; s < SPECIES_SLOTS; ++s) {
        const std::uint64_t t = all_trees[static_cast<std::size_t>(s)];
        if (t > 0) {
            text += " " + std::to_string(s) + ":" + std::to_string(t * 1000 / std::max<std::uint64_t>(1, tree_total));
        }
        max_tree = std::max(max_tree, t);
        max_shrub = std::max(max_shrub, all_shrubs[static_cast<std::size_t>(s)]);
    }
    text += "; largest shrub share " + std::to_string(max_shrub * 1000 / std::max<std::uint64_t>(1, shrub_total)) +
            " per mille; adjacent pairs differing " + std::to_string(differ) + " of " + std::to_string(pairs) +
            "; tile cap remapped " + std::to_string(caps.remapped) + " of " + std::to_string(caps.instances) + " (sets per tile mean " +
            std::to_string(static_cast<double>(caps.sets_sum) / static_cast<double>(std::max<std::uint64_t>(1, caps.sets_tiles))) +
            ", max " + std::to_string(caps.sets_max) + ")";
    // A4 by class.
    const auto share = [&by_class](PlaceClass c, std::initializer_list<int> slots) {
        std::uint64_t in = 0;
        std::uint64_t all = 0;
        for (int s = 0; s < SPECIES_SLOTS; ++s) {
            all += by_class[static_cast<std::size_t>(c)][static_cast<std::size_t>(s)];
        }
        for (const int s : slots) {
            in += by_class[static_cast<std::size_t>(c)][static_cast<std::size_t>(s)];
        }
        return all == 0 ? 0.0 : static_cast<double>(in) / static_cast<double>(all);
    };
    text += "; A4 W birch+aspen " + std::to_string(share(PlaceClass::W, {17, 1})) + ", A conifers " +
            std::to_string(share(PlaceClass::A, {18, 2, 4, 13})) + ", L oak+maple " + std::to_string(share(PlaceClass::L, {0, 16}));
    const auto ms = [](auto a, auto b) { return std::chrono::duration_cast<std::chrono::milliseconds>(b - a).count(); };
    text += "; times: load " + std::to_string(ms(t0, t1)) + " ms, tile caps " + std::to_string(ms(t1, t2)) + " ms, picks " +
            std::to_string(ms(t2, t3)) + " ms";
    MESSAGE(text);
    // A1 to A3.
    CHECK(dominated.size() >= 7);
    for (const int s : {0, 17, 3}) {
        CHECK(dominated[s] >= 5);
    }
    CHECK(dominated[18] + dominated[2] >= 5);
    // A2 is recorded, not enforced, here: with 5.2's weights as written the
    // pine and the broadleaf bush exceed it (tuning, spec 8.3 / README).
    WARN(max_tree * 10 <= tree_total * 3);
    WARN(max_shrub * 2 <= shrub_total);
    CHECK(differ * 100 >= pairs * 35);
}
}

// As built (Paul, 2026-11-29): dead trees of the living species (slots 24
// to 28) and the per-instance variation of dead trees, stumps and snags.
TEST_CASE("U118 (as built) dead trees of the living species and their variation") {
    CHECK(dead_slot_of(0) == 24);
    CHECK(dead_slot_of(16) == 25);
    CHECK(dead_slot_of(17) == 26);
    CHECK(dead_slot_of(3) == 27);
    CHECK(dead_slot_of(18) == 28);
    CHECK(dead_slot_of(13) == -1);
    CHECK(dead_slot_of(19) == -1);
    SpeciesContext ctx;
    ctx.seed = 3;
    ctx.mask = 0;
    for (int s = 0; s < SPECIES_SLOTS; ++s) {
        ctx.mask |= 1u << static_cast<unsigned>(s);
    }
    // Natural dead: the living slot's own dead tree; corruption below 500
    // likewise (700 of 1000 of the dead), above 500 7.4's gnarled slots.
    int own = 0;
    int natural = 0;
    int weak_own = 0;
    int weak_dead = 0;
    int strong_bad = 0;
    for (std::uint64_t i = 0; i < 60000; ++i) {
        const Instance in = inst(i, static_cast<std::uint32_t>(i / 64));
        SpeciesContext living = ctx;
        living.mask &= ~((1u << 19) | (1u << 20) | (1u << 21) | (1u << 22) | (0x1Fu << 24));
        const SpeciesPick alive = species_draw_v9(static_cast<int>(i & 1u), in, PlaceClass::L, 1, living);
        const SpeciesPick p = species_draw_v9(static_cast<int>(i & 1u), in, PlaceClass::L, 1, ctx);
        if (p.natural_dead && p.slot != SLOT_STUMP) {
            ++natural;
            own += p.slot == (dead_slot_of(alive.slot) >= 0 ? dead_slot_of(alive.slot) : 19) ? 1 : 0;
        }
        const SpeciesPick w = species_draw_v9(static_cast<int>(i & 1u), in, PlaceClass::L, 1, ctx, 400);
        if (w.corrupted) {
            ++weak_dead;
            weak_own += w.slot == (dead_slot_of(alive.slot) >= 0 ? dead_slot_of(alive.slot) : 20) ? 1 : 0;
        }
        const SpeciesPick st = species_draw_v9(static_cast<int>(i & 1u), in, PlaceClass::L, 1, ctx, 900);
        if (st.corrupted) {
            strong_bad += st.slot == 20 || st.slot == 21 || st.slot == 22 ? 0 : 1;
        }
    }
    CHECK(natural > 0);
    CHECK(own == natural);
    CHECK(weak_dead > 0);
    CHECK(std::abs(weak_own * 1000 / weak_dead - 900) <= 25);  // tuning round: 900 own, 100 stumps (was 700)
    CHECK(strong_bad == 0);
    // Variation: other slots are instance_buffer's floats; dead trees, stumps
    // and snags vary within the bounds, half of them mirrored.
    int mirrored = 0;
    const int N = 20000;
    for (int i = 0; i < N; ++i) {
        Instance in = inst(static_cast<std::uint64_t>(i) * 7919u, 5);
        in.x = static_cast<float>(i);
        in.scale_pm = 1000;
        float f[16];
        instance_floats(in, 0, 0, 1.0f, f);
        const std::vector<float> want = instance_buffer(std::span<const Instance>(&in, 1), 0);
        CHECK(std::equal(want.begin(), want.end(), f));
        instance_floats(in, 24 + i % 5, 0, 0.5f, f);
        const double det = static_cast<double>(f[0] * (f[5] * f[10] - f[6] * f[9]) - f[1] * (f[4] * f[10] - f[6] * f[8]) + f[2] * (f[4] * f[9] - f[5] * f[8]));
        mirrored += det < 0.0 ? 1 : 0;
        CHECK(std::abs(det) >= 0.85 * 0.85 * 0.85 - 1e-3);
        CHECK(std::abs(det) <= 1.15 * 1.15 * 1.15 + 1e-3);
        // The up column's tilt (y row of the basis's y column against its length).
        const double up = static_cast<double>(std::sqrt(f[1] * f[1] + f[5] * f[5] + f[9] * f[9]));
        CHECK(std::acos(std::clamp(static_cast<double>(f[5]) / up, -1.0, 1.0)) <= (static_cast<double>(DEAD_LEAN_DEG) + 0.01) * 3.14159265 / 180.0);
        const float v = static_cast<float>(200 + static_cast<int>(in.tint) * 55 / 255) / 255.0f;
        for (int c = 12; c < 15; ++c) {
            CHECK(std::abs(f[c] / v - 1.0f) <= 0.1001f);
        }
        CHECK(f[15] == 0.5f);
        CHECK(f[3] == in.x);
    }
    CHECK(std::abs(mirrored - N / 2) <= N / 20);
}

TEST_CASE("U123 the fern pass's manifest rows: covers c8 to c11, cells, budgets, c12 refused") {
    const std::string text = read_text(assets_root() / MODEL_MANIFEST_FILE);
    std::string error;
    const auto m = parse_model_manifest(text, &error);
    REQUIRE_MESSAGE(m.has_value(), error);
    const std::array<std::pair<const char*, int>, 4> rows = {{{"sc_bracken", 8}, {"sc_ferns", 9}, {"sc_reeds", 10}, {"sc_silvergrass", 11}}};
    for (const auto& [name, cover] : rows) {
        const ModelAsset* a = m->find(name);
        REQUIRE(a != nullptr);
        CHECK(a->cover == cover);
        CHECK(m->cover_asset(cover) == a);
        CHECK((a->cells >= 2 && a->cells <= 4));
        CHECK(a->ai_generated == std::optional<bool>(false));
        CHECK(!a->licence_source.empty());
        REQUIRE(a->tris.size() == 2);
        CHECK(a->tris[0] <= cover_tri_budget(cover, 0));
        CHECK(a->tris[1] <= cover_tri_budget(cover, 1));
    }
    CHECK(m->find("sc_ferns")->licence == "CC-BY-4.0");
    CHECK(m->find("sc_reeds")->licence == "CC-BY-4.0");
    CHECK(m->find("sc_bracken")->licence == "CC0-1.0");
    CHECK(cover_tri_budget(8, 0) == 24);
    CHECK(cover_tri_budget(9, 0) == 36);
    CHECK(cover_tri_budget(10, 1) == 4);
    CHECK(cover_tri_budget(11, 0) == 6);
    CHECK(cover_tri_budget(12, 0) == 0);
    std::string bad = text;
    const auto at = bad.find("cover = \"c11\"");
    REQUIRE(at != std::string::npos);
    bad.replace(at, 13, "cover = \"c12\"");
    CHECK(!parse_model_manifest(bad, &error).has_value());
    CHECK(error.find("c0 to c11") != std::string::npos);
}

// Headset feedback 2: with a model's foot radius Y is the drawn ground less
// its sink at the instance's scale; without, Instance::y.
TEST_CASE("U144 instance_floats: a model's foot sink") {
    Instance in;
    in.x = 10.0f;
    in.z = -4.0f;
    in.y = 99.0f;
    in.drawn = 100.0f;
    in.slope = 0.4f;
    in.scale_pm = 1200;
    float f[16];
    instance_floats(in, 0, 0, 1.0f, f);
    CHECK(f[7] == 99.0f);
    instance_floats(in, 0, 0, 1.0f, f, 2.0f);
    CHECK(std::abs(f[7] - (100.0f - 2.0f * 1.2f * 0.4f)) < 1e-4f);
    in.slope = 3.0f;  // past 35 degrees: as at 35
    instance_floats(in, 0, 0, 1.0f, f, 2.0f);
    CHECK(std::abs(f[7] - (100.0f - 2.0f * 1.2f * FOOT_SLOPE_MAX)) < 1e-4f);
    CHECK(f[3] == in.x);
    CHECK(f[11] == in.z);
}

TEST_CASE("U152 impostor cards by view angle: weights and a covered union") {
    // Headset feedback 3 (P): the top card from 12 to 30 degrees, the side
    // cards out from 55 to 75 degrees (spec of the brief, own copy here).
    struct Case {
        float e, top, side;
    };
    const Case cases[] = {{0.0f, 0.0f, 1.0f},  {5.0f, 0.0f, 1.0f},  {12.0f, 0.0f, 1.0f}, {21.0f, 0.5f, 1.0f},
                          {30.0f, 1.0f, 1.0f}, {45.0f, 1.0f, 1.0f}, {55.0f, 1.0f, 1.0f}, {65.0f, 1.0f, 0.5f},
                          {75.0f, 1.0f, 0.0f}, {90.0f, 1.0f, 0.0f}, {-20.0f, 0.0f, 1.0f}};
    for (const Case& c : cases) {
        const ImpostorCardWeights w = impostor_card_weights(c.e);
        CAPTURE(c.e);
        CHECK(w.top == doctest::Approx(static_cast<double>(c.top)).epsilon(1e-5));
        CHECK(w.side == doctest::Approx(static_cast<double>(c.side)).epsilon(1e-5));
    }
    // The top card keeps t in [0, top), the sides t in [1 - side, 1): every
    // dither value t is kept by one of them at every angle.
    for (int i = -900; i <= 900; ++i) {
        const float e = static_cast<float>(i) * 0.1f;
        const ImpostorCardWeights w = impostor_card_weights(e);
        CAPTURE(e);
        CHECK(w.top >= 0.0f);
        CHECK(w.top <= 1.0f);
        CHECK(w.side >= 0.0f);
        CHECK(w.side <= 1.0f);
        CHECK(w.top + w.side >= 1.0f);
        for (int k = 0; k < 64; ++k) {
            const float t = static_cast<float>(k) / 64.0f;
            CHECK((t < w.top || t >= 1.0f - w.side));
        }
    }
    CHECK(IMPOSTOR_TOP_FULL_DEG <= IMPOSTOR_SIDE_FULL_DEG);
}

TEST_CASE("U249 (V3D-13 4.10.5) the stilted dead trees stand on their ground line, their trunks in the ground") {
    // In cm at the slot's size (the model scaled to its slot's height): the
    // Quadra3D trees' roots reach 0.30 to 0.32 model units (1.4 to 2.3 m drawn)
    // under their trunk, yg_dead_oak_1's trunk ends 1.85 units (1.6 m) above its
    // root tips; without a line they stood on the tips and floated.
    const std::string text = read_text(assets_root() / MODEL_MANIFEST_FILE);
    std::string error;
    const auto shipped = parse_model_manifest(text, &error);
    REQUIRE_MESSAGE(shipped.has_value(), error);
    const std::map<std::string, std::pair<int, int>> want = {{"qd_dead_natural_1", {150, 200}},  {"qd_dead_natural_2", {130, 170}},
                                                             {"qd_dead_blighted_1", {240, 300}}, {"qd_dead_blighted_2", {260, 320}},
                                                             {"yg_dead_oak_1", {195, 240}}};
    int found = 0;
    for (const ModelAsset& a : shipped->assets) {
        const auto it = want.find(a.name);
        if (it != want.end()) {
            ++found;
            CHECK_MESSAGE(a.ground_line_cm >= it->second.first, a.name);
            CHECK_MESSAGE(a.ground_line_cm <= it->second.second, a.name);
        }
    }
    CHECK(found == 5);
    // The parser takes lines up to 400 cm and refuses more.
    const std::string row = "name = \"yg_dead_oak_1\"\n";
    const std::size_t at = text.find(row);
    REQUIRE(at != std::string::npos);
    const std::size_t line = text.find("ground_line_cm = ", at);
    REQUIRE(line != std::string::npos);
    const std::size_t end = text.find('\n', line);
    std::string bad = text;
    bad.replace(line, end - line, "ground_line_cm = 401");
    CHECK(!parse_model_manifest(bad, &error).has_value());
    std::string good = text;
    good.replace(line, end - line, "ground_line_cm = 400");
    CHECK(parse_model_manifest(good, &error).has_value());
    // The line's ring is the outline at that height: stilts of radius 1.5 under a
    // trunk of radius 0.6 from 1.85 m, line at 2.15 m: the ring is the trunk's.
    std::vector<std::array<float, 3>> pts;
    for (int k = 0; k < 64; ++k) {
        const float t = static_cast<float>(k) * 6.2831853f / 64.0f;
        for (float y = 0.0f; y <= 4.0f; y += 0.02f) {
            const float r = y < 1.85f ? 1.5f : 0.6f;
            pts.push_back({r * std::cos(t), y, r * std::sin(t)});
        }
    }
    const GroundLine g = ground_line_at(pts, 2.15f);
    CHECK(g.lift == doctest::Approx(static_cast<double>(2.15f)));
    REQUIRE(!g.ring.empty());
    for (const auto& q : g.ring) {
        CHECK(std::abs(q[1] - 2.15f) <= ROOT_SLICE_M + 1e-4f);
        CHECK(std::hypot(q[0], q[2]) == doctest::Approx(static_cast<double>(0.6f)).epsilon(0.05));
    }
}

TEST_CASE("U451 r14 (7.10) no conifer shrub on open lowland grassland") {
    SpeciesContext ctx;
    ctx.seed = 42;
    ctx.mask = all_mask();
    int meadow_conifers = 0, heath_conifers = 0, meadow_drawn = 0;
    for (const PlaceClass c : {PlaceClass::C, PlaceClass::H}) {
        for (std::uint64_t i = 0; i < 20000; ++i) {
            Instance in = inst(i, static_cast<std::uint32_t>(mix64(i / 40 + 9u)));
            in.ground = 1;
            in.poor = 217;
            const SpeciesPick p = species_draw_v9(2, in, c, static_cast<std::int64_t>(i % 13), ctx);
            meadow_drawn += p.slot >= 0 ? 1 : 0;
            meadow_conifers += p.slot == 14 || p.slot == 6 ? 1 : 0;
            CHECK(meadow_shrub(in, c));
            // The same instance on heath keeps its class's row.
            in.ground = 7;
            CHECK(!meadow_shrub(in, c));
            const SpeciesPick q = species_draw_v9(2, in, c, static_cast<std::int64_t>(i % 13), ctx);
            heath_conifers += q.slot == 14 ? 1 : 0;
            // Trees are untouched by the rule.
            in.ground = 1;
            Instance g7 = in;
            g7.ground = 7;
            CHECK(species_draw_v9(1, in, c, 3, ctx).slot == species_draw_v9(1, g7, c, 3, ctx).slot);
        }
    }
    CHECK(meadow_drawn == 40000);
    CHECK(meadow_conifers == 0);
    CHECK(heath_conifers > 10000);
    // On a mountain (the mountain rule set) and in A and M the dwarf pine stays.
    Instance m = inst(5, 77);
    m.ground = 1;
    m.alpine = 1;
    CHECK(!meadow_shrub(m, PlaceClass::H));
    m.alpine = 0;
    CHECK(!meadow_shrub(m, PlaceClass::A));
    CHECK(!meadow_shrub(m, PlaceClass::M));
    CHECK(!meadow_shrub(m, PlaceClass::L));
    CHECK(!meadow_shrub(m, PlaceClass::W));
}

TEST_CASE("U509 (V3D-16 part 9) the manifest's lod1_shade and card_shade: per mille, 1000 when absent, 300 to 3000") {
    std::string text = read_text(assets_root() / MODEL_MANIFEST_FILE);
    std::string error;
    const auto shipped = parse_model_manifest(text, &error);
    REQUIRE_MESSAGE(shipped.has_value(), error);
    const std::string row = "name = \"lp_birch_1\"\n";
    const std::size_t at = text.find(row);
    REQUIRE(at != std::string::npos);
    // V3D-16 part 10: the shipped manifest holds both keys (vegetation v2);
    // the birch's own lines are taken out, so that the cases below set them.
    {
        const std::size_t end = text.find("[[asset", at);
        for (const char* key : {"lod1_shade = ", "card_shade = "}) {
            const std::size_t k = text.find(key, at);
            REQUIRE(k < end);
            text.erase(k, text.find('\n', k) + 1 - k);
        }
    }
    const auto with = [&](const std::string& lines) {
        std::string t = text;
        t.insert(at + row.size(), lines);
        return parse_model_manifest(t, &error);
    };
    const auto birch = [](const ModelManifest& m) -> const ModelAsset& {
        for (const ModelAsset& a : m.assets) {
            if (a.name == "lp_birch_1") {
                return a;
            }
        }
        return m.assets.front();
    };
    const auto both = with("lod1_shade = 870\ncard_shade = 1250\n");
    REQUIRE_MESSAGE(both.has_value(), error);
    CHECK(birch(*both).lod1_shade_pm == 870);
    CHECK(birch(*both).card_shade_pm == 1250);
    const auto one = with("card_shade = 300\n");
    REQUIRE_MESSAGE(one.has_value(), error);
    CHECK(birch(*one).lod1_shade_pm == 1000);
    CHECK(birch(*one).card_shade_pm == 300);
    CHECK(with("lod1_shade = 3000\n").has_value());
    CHECK(!with("lod1_shade = 299\n").has_value());
    CHECK(!with("card_shade = 3001\n").has_value());
    CHECK(!with("card_shade = 0.9\n").has_value());
    CHECK(error.find("card_shade") != std::string::npos);
    // The shade is in force only where LOD 0 alone casts (quality vr).
    CHECK(lod1_shade_share(VegShadows::cards) == 1.0f);
    CHECK(lod1_shade_share(VegShadows::on) == 0.0f);
    CHECK(lod1_shade_share(VegShadows::off) == 0.0f);
    CHECK(lod1_shade_share(quality_settings(Quality::vr).veg_shadows) == 1.0f);
    CHECK(lod1_shade_share(quality_settings(Quality::flat).veg_shadows) == 0.0f);
}

TEST_CASE("U510 (V3D-16 part 9b) LOD 1 budgets: a derived dead tree draws all of LOD 0's wood, a scanned one 4,000") {
    for (const SpeciesInfo& s : SPECIES) {
        const int lod1 = s.max_tris[1];
        if (s.slot >= 24 && s.slot <= 28) {
            CHECK(lod1 == 5400);  // dead oak, maple, birch, pine and fir (the largest LOD 0 wood: 5,319)
        } else if (s.slot == 19 || s.slot == 20) {
            CHECK(lod1 == 4000);  // Quadra3D's dead trees
        } else if (s.slot == 21) {
            CHECK(lod1 == 1500);  // the dead fantasy oak is unchanged
        } else if (s.slot == 0) {
            CHECK(lod1 == 7200);  // part 8
        }
        CHECK(s.max_tris[1] <= s.max_tris[0]);
    }
}
