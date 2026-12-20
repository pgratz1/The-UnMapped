// Spec V3D-08 12.1: U80, U87 to U89, U91 to U94 (species.hpp, look.hpp).

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <string>
#include <vector>

#include "terrain/boulders.hpp"
#include "terrain/look.hpp"
#include "terrain/near_cells.hpp"
#include "terrain/species.hpp"
#include "terrain/vegetation.hpp"

using namespace unmapped::terrain;

namespace {

std::filesystem::path assets_root() { return std::filesystem::path(UNMAPPED_ART_DIR) / "vegetation"; }

std::string read_text(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

int own_species(int kind, int ground, std::uint64_t h) {
    const auto w = species_weights(kind, ground);
    const auto r = static_cast<std::uint32_t>(mix64(h ^ 0x5350454349455321ull) >> 32);
    const std::uint64_t t = (static_cast<std::uint64_t>(r) * 1000u) >> 32;
    std::uint64_t s = 0;
    for (const auto& x : w) {
        s += static_cast<std::uint64_t>(x.pm);
        if (s > t) {
            return x.slot;
        }
    }
    return -2;
}

}  // namespace

TEST_CASE("U80 the shipped model manifest") {
    const std::string text = read_text(assets_root() / MODEL_MANIFEST_FILE);
    REQUIRE(!text.empty());
    std::string error;
    const auto m = parse_model_manifest(text, &error);
    REQUIRE_MESSAGE(m.has_value(), error);
    CHECK(model_manifest_problem(*m, assets_root(), true) == "");
    CHECK(m->total_bytes() <= MODEL_BUDGET_BYTES);
    CHECK(std::filesystem::exists(assets_root() / ".gdignore"));
    // The WOODLAND rules.
    for (const ModelAsset& a : m->assets) {
        if (!a.is_woodland()) {
            continue;
        }
        ModelManifest bad = *m;
        ModelAsset* b = nullptr;
        for (ModelAsset& x : bad.assets) {
            if (x.name == a.name) {
                b = &x;
            }
        }
        b->set = "Mountain flowers";
        CHECK(model_manifest_structure_problem(bad).find("not one of") != std::string::npos);
        b->set = a.set;
        b->statement += " ";
        CHECK(model_manifest_structure_problem(bad).find("statement") != std::string::npos);
        b->statement = a.statement;
        b->statement_note.clear();
        CHECK(model_manifest_structure_problem(bad).find("statement_note") != std::string::npos);
        b->statement_note = a.statement_note;
        // Second tuning round: no WOODLAND texture, every map CC0.
        CHECK(a.textures == "cc0");
        b->textures = "author";
        CHECK(model_manifest_structure_problem(bad).find("cc0") != std::string::npos);
        b->textures = a.textures;
        b->source_files.push_back(SourceFile{"nexus:48926/x.zip!Data/textures/a.dds", 1, "00"});
        CHECK(model_manifest_structure_problem(bad).find("geometry") != std::string::npos);
        b->source_files.pop_back();
        b->texture_sources.clear();
        CHECK(model_manifest_structure_problem(bad).find("texture_source") != std::string::npos);
        b->texture_sources = a.texture_sources;
        // The author's confirmation (2026-12-17): CC0, credited to Outobugi.
        CHECK(a.licence == "CC0-1.0");
        CHECK(a.author == "Outobugi");
        CHECK(a.licence_confirmed == "2026-12-17");
        b->licence = "author-statement";
        CHECK(model_manifest_structure_problem(bad).find("CC0-1.0") != std::string::npos);
        b->licence = a.licence;
        b->author.clear();
        CHECK(model_manifest_structure_problem(bad).find("author") != std::string::npos);
        b->author = a.author;
        b->licence_confirmed.clear();
        CHECK(model_manifest_structure_problem(bad).find("licence_confirmed") != std::string::npos);
        b->licence_confirmed = a.licence_confirmed;
        CHECK(model_manifest_structure_problem(bad) == "");
        break;
    }
    // Every WOODLAND asset is CC0 since the author's confirmation, and an
    // asset not from WOODLAND carries no WOODLAND fields; a CC0 asset's
    // confirmation date needs its author.
    for (const ModelAsset& a : m->assets) {
        CHECK(a.licence != "author-statement");
        if (a.is_woodland() || a.licence != "CC0-1.0" || !a.author.empty()) {
            continue;
        }
        ModelManifest bad = *m;
        for (ModelAsset& x : bad.assets) {
            if (x.name == a.name) {
                x.licence_confirmed = "2026-12-17";
            }
        }
        if (m->version == 2) {
            CHECK(model_manifest_structure_problem(bad).find("licence_confirmed without author") != std::string::npos);
        }
        break;
    }
    // A .nif under the root is refused.
    const std::filesystem::path tmp = std::filesystem::temp_directory_path() / ("u80-" + std::to_string(std::random_device{}()));
    std::filesystem::create_directories(tmp);
    std::filesystem::copy(assets_root(), tmp, std::filesystem::copy_options::recursive);
    std::ofstream(tmp / "x.nif") << "x";
    CHECK(model_manifest_problem(*m, tmp, false).find(".nif") != std::string::npos);
    std::filesystem::remove_all(tmp);
}

TEST_CASE("U87 species_of") {
    for (const int kind : {0, 1, 2, 4, ROCK_KIND}) {
        for (int g = 0; g <= 16; ++g) {
            const auto w = species_weights(kind, g);
            int sum = 0;
            for (const auto& x : w) {
                sum += x.pm;
            }
            CHECK(sum == 1000);
            std::vector<int> count(SPECIES_SLOTS, 0);
            for (std::uint64_t i = 0; i < 1000; ++i) {
                const std::uint64_t h = mix64(i * 7919 + static_cast<std::uint64_t>(g));
                CHECK(species_of(kind, g, h) == own_species(kind, g, h));
            }
            if (g == 1 || g == 8) {
                for (std::uint64_t i = 0; i < 100000; ++i) {
                    ++count[static_cast<std::size_t>(species_of(kind, g, mix64(i)))];
                }
                for (const auto& x : w) {
                    CHECK(std::abs(count[static_cast<std::size_t>(x.slot)] - x.pm * 100) <= 1000);
                    if (x.pm == 0) {
                        CHECK(count[static_cast<std::size_t>(x.slot)] == 0);
                    }
                }
            }
        }
    }
    CHECK(species_of(3, 4, 12345) == -1);
    CHECK(species_draw(1, 2, 7, 0u) == -2);
}

TEST_CASE("U88 species leave placement alone") {
    // The species fields are read only; the hash is the instance's h of 6.4.
    Instance a;
    a.hash = 99;
    const std::vector<Instance> one{a};
    Instance b = a;
    b.hash = 12345;
    b.ground = 7;
    const std::vector<Instance> two{b};
    CHECK(instance_buffer(one, 0) == instance_buffer(two, 0));
}

TEST_CASE("U89 pack_foliage") {
    const int S = 256;
    std::vector<std::uint8_t> rgb(3 * S * S);
    std::vector<std::uint8_t> op(S * S);
    std::mt19937 rng(7);
    for (int y = 0; y < S; ++y) {
        for (int x = 0; x < S; ++x) {
            const int dx = x % 32 - 16;
            const int dy = y % 32 - 16;
            op[static_cast<std::size_t>(y * S + x)] =
                static_cast<std::uint8_t>(std::clamp((90 - dx * dx - dy * dy) * 255 / 60, 0, 255));  // soft-edged leaf blobs
            for (int c = 0; c < 3; ++c) {
                rgb[static_cast<std::size_t>(3 * (y * S + x) + c)] = static_cast<std::uint8_t>(rng() & 0xFF);
            }
        }
    }
    const auto levels = mip_levels(S, S, 4);
    REQUIRE(levels.size() == 9);
    CHECK(levels[1].offset == static_cast<std::size_t>(4 * S * S));
    const auto packed = pack_foliage(rgb, op, S, S);
    REQUIRE(packed.size() == levels.back().offset + 4);
    std::uint64_t c0 = 0;
    for (const auto a : op) {
        c0 += a >= 128 ? 1u : 0u;
    }
    const double share0 = static_cast<double>(c0) / (S * S);
    for (std::size_t l = 1; levels[l].w >= 64; ++l) {  // while a blob spans more than one texel
        std::uint64_t c = 0;
        const std::size_t n = static_cast<std::size_t>(levels[l].w) * static_cast<std::size_t>(levels[l].h);
        for (std::size_t i = 0; i < n; ++i) {
            c += packed[levels[l].offset + 4 * i + 3] >= 128 ? 1u : 0u;
        }
        CHECK(std::abs(static_cast<double>(c) / static_cast<double>(n) - share0) <= 0.01 + 4.0 / static_cast<double>(n));
    }
    // RGB mip of level 1 at texel (8, 8), four opaque sources (a blob's
    // centre): the plain box mean.
    auto src = [&](int x, int y) { return static_cast<int>(rgb[static_cast<std::size_t>(3 * (y * S + x))]); };
    const int want = (src(16, 16) + src(17, 16) + src(16, 17) + src(17, 17) + 2) / 4;
    CHECK(packed[levels[1].offset + 4 * static_cast<std::size_t>(8 * (S / 2) + 8)] == want);
    // Empty texels (alpha under 32) take the covered texels' mean colour,
    // and a level 1 texel over four empty ones keeps it (tuning round).
    std::uint64_t r_sum = 0;
    for (std::size_t i = 0; i < op.size(); ++i) {
        r_sum += op[i] >= 128 ? rgb[3 * i] : 0u;
    }
    const auto fill_r = static_cast<int>((r_sum + c0 / 2) / c0);
    CHECK(op[0] < 32);
    CHECK(packed[0] == fill_r);
    CHECK(packed[levels[1].offset] == fill_r);
    // coverage_factor: ties to the smaller factor.
    const std::vector<std::uint8_t> half{64, 64, 64, 64};
    CHECK(coverage_factor(half, 4) == 2000);
    CHECK(coverage_factor(half, 0) == 0);
}

TEST_CASE("U91 options: parse_look_v3d07") {
    const Look8 d{};
    CHECK(d.models);
    CHECK(d.cover);
    CHECK(d.veg_shadows);
    const auto all = parse_look_v3d07("all");
    REQUIRE(all);
    CHECK(!all->models);
    CHECK(!all->cover);
    CHECK(!all->veg_shadows);
    CHECK(!all->fog);
    CHECK(!all->grade);
    CHECK(d.fog);
    CHECK(d.grade);
    const auto fg = parse_look_v3d07("grade,fog");
    REQUIRE(fg);
    CHECK(fg->models);
    CHECK(restored_items_v3d07(*fg) == "fog, grade");
    const auto two = parse_look_v3d07("cover,veg-shadows");
    REQUIRE(two);
    CHECK(two->models);
    CHECK(!two->cover);
    CHECK(restored_items_v3d07(*two) == "cover, veg-shadows");
    CHECK(!parse_look_v3d07("trees"));
    CHECK(!parse_look_v3d07("models,"));
    CHECK(!parse_look_v3d07(""));
}

TEST_CASE("U92 the species table") {
    REQUIRE(SPECIES.size() == 29);  // V3D-09 3.1, and the dead slots 24 to 28 as built
    for (std::size_t i = 0; i < SPECIES.size(); ++i) {
        const SpeciesInfo& s = SPECIES[i];
        CHECK(s.slot == static_cast<int>(i));
        CHECK(s.height_m > 0.0f);
        if (s.woodland) {
            CHECK(std::string(s.fallback).size() > 0);
        }
        for (int l = 1; l < s.lods; ++l) {
            CHECK(s.near[static_cast<std::size_t>(l)].begin == s.near[static_cast<std::size_t>(l - 1)].end);
        }
        if (s.kind == 0 || s.kind == 1) {
            CHECK(s.far_last_end == 6000.0f);
        } else if (s.kind == 4) {
            CHECK(s.far_last_end == 3000.0f);
        }
    }
    const int kinds[29] = {0, 0, 1, 1, 1, 2, 2, 2, 4, 4, ROCK_KIND, ROCK_KIND, ROCK_KIND, 1, 2, 2,
                           0, 0, 1, DEAD_KIND, DEAD_KIND, DEAD_KIND, STUMP_KIND, 2,
                           DEAD_KIND, DEAD_KIND, DEAD_KIND, DEAD_KIND, DEAD_KIND};
    for (std::size_t i = 0; i < 29; ++i) {
        CHECK(SPECIES[i].kind == kinds[i]);
    }
}

TEST_CASE("U93 the near box top") {
    CHECK(species_box_top() == doctest::Approx(27.2));
    CHECK(species_box_top() > NEAR_BOX_ABOVE);
}

TEST_CASE("U94 summer_foliage: warm saturated texels turn green, grey stays") {
    std::vector<std::uint8_t> px = {200, 150, 60, 128, 128, 128, 40, 90, 30, 130, 128, 126};
    summer_foliage(px);
    // Gold to green: green the largest channel, value (the maximum) kept.
    CHECK(px[1] > px[0]);
    CHECK(px[1] > px[2]);
    CHECK(std::max({px[0], px[1], px[2]}) == 200);
    // Grey, an already green texel and a near-grey warm one are unchanged.
    CHECK(px[3] == 128);
    CHECK(px[4] == 128);
    CHECK(px[5] == 128);
    CHECK(px[6] == 40);
    CHECK(px[7] == 90);
    CHECK(px[8] == 30);
    CHECK(px[9] == 130);
    CHECK(px[10] == 128);
    CHECK(px[11] == 126);
}

TEST_CASE("U96 species by place: stands, altitude, north slopes, rivers, poor ground") {
    // Second tuning round (Paul, 2026-11-29): different trees in different
    // places. Only the species draw changes: it is a pure function of the
    // instance, keyed by its hash and its stand.
    const std::uint32_t mask = (1u << 1) | (1u << 2) | (1u << 4) | (1u << 13) | (1u << 6) | (1u << 14);
    auto share = [&](int kind, Instance in, int slot, int n = 4000) {
        int hit = 0;
        for (int i = 0; i < n; ++i) {
            in.hash = mix64(static_cast<std::uint64_t>(i) * 7919u + 11u);
            in.stand = static_cast<std::uint32_t>(mix64(static_cast<std::uint64_t>(i / 40) + 99u));  // 100 stands of 40
            const int d = species_draw_at(kind, in, mask);
            REQUIRE(d >= 0);
            REQUIRE(((mask >> static_cast<unsigned>(d)) & 1u) != 0);
            hit += d == slot ? 1 : 0;
        }
        return static_cast<double>(hit) / n;
    };
    Instance base;
    base.ground = 2;  // forest floor
    base.elevation_dm = 1500;
    // Conifers gain with altitude and on north slopes; aspen near rivers.
    Instance high = base;
    high.elevation_dm = 8000;
    CHECK(share(0, high, 1) < share(0, base, 1) - 0.15);
    Instance north = base;
    north.north = 255;
    CHECK(share(0, north, 1) < share(0, base, 1) - 0.05);
    Instance river = base;
    river.river = 255;
    CHECK(share(1, river, 1) > share(1, base, 1) + 0.15);
    // Small pine on poor or steep ground; juniper too.
    Instance poor = base;
    poor.poor = 255;
    CHECK(share(1, poor, 13) > share(1, base, 13) + 0.15);
    Instance open = base;
    open.ground = 1;  // grassland
    Instance open_poor = open;
    open_poor.poor = 255;
    CHECK(share(2, open_poor, 6) > share(2, open, 6) + 0.05);
    Instance open_high = open;
    open_high.elevation_dm = 8000;
    CHECK(share(2, open_high, 14) > share(2, open, 14) + 0.1);
    // Stands: within one stand one species holds most instances.
    int dominated = 0;
    for (std::uint32_t st = 0; st < 50; ++st) {
        std::array<int, SPECIES_SLOTS> count{};
        Instance in = base;
        in.stand = static_cast<std::uint32_t>(mix64(st + 1000u));
        for (int i = 0; i < 200; ++i) {
            in.hash = mix64(static_cast<std::uint64_t>(i) + 31u * st);
            ++count[static_cast<std::size_t>(species_draw_at(1, in, mask))];
        }
        dominated += *std::max_element(count.begin(), count.end()) >= 100 ? 1 : 0;
    }
    CHECK(dominated >= 40);
    // Deterministic, and snags keep 6.2's draw.
    Instance a = base;
    a.hash = 12345;
    a.stand = 678;
    CHECK(species_draw_at(1, a, mask) == species_draw_at(1, a, mask));
    CHECK(species_draw_at(4, a, (1u << 8) | (1u << 9)) == species_draw(4, a.ground, a.hash, (1u << 8) | (1u << 9)));
    // No tree slot with a mesh: the kind's placeholder, as species_draw.
    CHECK(species_draw_at(1, a, 0u) == -2);
}

TEST_CASE("U97 the LOD dither: complementary, spread, node range") {
    // Second tuning round: two neighbouring LODs keep complementary pixels
    // at every distance, the switch moves with the instance's hash over
    // 1 +- LOD_SPREAD / 2, and the node range holds every kept pixel.
    for (const float h : {0.0f, 0.3f, 0.5f, 0.99f}) {
        for (float d = 0.0f; d < 400.0f; d += 0.5f) {
            const auto a = lod_fade(40.0f, 150.0f, d, h);
            const auto b = lod_fade(150.0f, 600.0f, d, h);
            CHECK(std::abs(b[0] - (1.0f - a[1])) < 1e-6f);
            // Drawn by LOD k where 1 - in <= t < out: never both, never neither.
            for (float t = 0.0f; t < 1.0f; t += 0.0625f) {
                const bool ka = t >= 1.0f - a[0] && t < a[1];
                const bool kb = t >= 1.0f - b[0] && t < b[1];
                if (d > 60.0f && d < 400.0f) {
                    CHECK(ka != kb);
                }
            }
        }
    }
    const auto lo = lod_fade(0.0f, 150.0f, 150.0f * (1.0f - 0.5f * LOD_SPREAD) * (1.0f - LOD_SOFT) - 0.01f, 0.0f);
    CHECK(lo[1] == doctest::Approx(1.0));
    const auto hi = lod_fade(0.0f, 150.0f, 150.0f * (1.0f + 0.5f * LOD_SPREAD) * (1.0f + LOD_SOFT) + 0.01f, 0.999f);
    CHECK(hi[1] < 0.01f);
    const auto nr = lod_node_range(150.0f, 600.0f, 10.0f);
    CHECK(nr[0] == doctest::Approx(static_cast<double>(150.0f * (1.0f - 0.5f * LOD_SPREAD) * (1.0f - LOD_SOFT) - 10.0f)));
    CHECK(nr[1] == doctest::Approx(static_cast<double>(600.0f * (1.0f + 0.5f * LOD_SPREAD) * (1.0f + LOD_SOFT) + 10.0f)));
    CHECK(lod_node_range(0.0f, 40.0f, 5.0f)[0] == 0.0f);
    CHECK(lod_node_range(0.0f, 40.0f, 5.0f)[1] == 40.0f);  // below LOD_DITHER_MIN: hard
    CHECK(lod_node_range(40.0f, 150.0f, 5.0f)[0] == 40.0f);
    CHECK(lod_dither_switch(2, 1)[0] == 0.0f);
    CHECK(lod_dither_switch(2, 1)[1] == 150.0f);
    CHECK(lod_switch(2, 0)[0] == 0.0f);
    CHECK(lod_switch(2, 0)[1] == 40.0f);
    CHECK(lod_switch(2, 3)[1] == 1250.0f);
    CHECK(lod_switch(10, 2)[1] == 650.0f);
    CHECK(lod_switch(6, 2)[1] == 1000.0f);
}
