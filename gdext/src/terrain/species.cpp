#include "terrain/species.hpp"
#include "terrain/alpine.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <initializer_list>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <limits>
#include <set>
#include <system_error>
#include <utility>

#include <toml.hpp>

#include "terrain/boulders.hpp"
#include "terrain/corruption.hpp"
#include "terrain/near_cells.hpp"
#include "terrain/vegetation.hpp"
#include "worldgen/core/sha256.hpp"
#include "worldgen/inspect/geography.hpp"

namespace unmapped::terrain {

namespace {

constexpr LodRange R(float a, float b) { return LodRange{a, b}; }

// The tree, snag, shrub and rock range sets of 6.3 (near tier: impostor to
// 1,200 m with V3D-03's fade beyond).
constexpr std::array<LodRange, MAX_MODEL_LODS> TREE_NEAR = {R(0, 40), R(40, 150), R(150, 600), R(600, 1200)};
constexpr std::array<LodRange, MAX_MODEL_LODS> SNAG_NEAR = {R(0, 40), R(40, 150), R(150, 600), R(600, 1200)};
// Second tuning round: shrubs take the impostor from 80 m (was 120), so the
// dithered switch draws about as many shrub models as the hard one did.
constexpr std::array<LodRange, MAX_MODEL_LODS> SHRUB_NEAR = {R(0, 30), R(30, 80), R(80, 1000), R(0, 0)};
constexpr std::array<LodRange, MAX_MODEL_LODS> ROCK_NEAR = {R(0, 30), R(30, 150), R(150, 600), R(0, 0)};
constexpr std::array<int, MAX_MODEL_LODS> TREE_TRIS = {24000, 6000, 400, 6};
constexpr std::array<int, MAX_MODEL_LODS> SNAG_TRIS = {8000, 1500, 200, 6};
constexpr std::array<int, MAX_MODEL_LODS> SHRUB_TRIS = {4000, 800, 6, 0};
constexpr std::array<int, MAX_MODEL_LODS> ROCK_TRIS = {4000, 800, 120, 0};
// V3D-09 4.2 (interface): dead trees LOD 0 8,000, LOD 1 1,500; stumps 1,500
// and 1,500; LOD 2 and 3 the impostor as trees and snags.
constexpr std::array<int, MAX_MODEL_LODS> DEAD_TRIS = {8000, 1500, 400, 6};
constexpr std::array<int, MAX_MODEL_LODS> STUMP_TRIS = {1500, 1500, 200, 6};
// V3D-16 part 8: LOD 1's wood is LOD 0's trunk and main limbs, kept where
// they are; three slots hold a model whose main wood does not fit the
// kind's LOD 1 budget (oak large 1 7,079 and large 2 6,573 triangles).
constexpr std::array<int, MAX_MODEL_LODS> OAK_TRIS = {24000, 7200, 400, 6};
// V3D-16 part 9b (Paul in the headset, 2026-12-23: a bare tree changed its
// shape as he came near): a dead tree derived from a living one draws all
// of LOD 0's wood as LOD 1, since its twigs are its outline. The largest
// is dead birch 2 with 5,319 triangles (part 8's budgets were 3,000 for
// the dead oaks, 2,200 for the dead birches and 1,500 for the others).
constexpr std::array<int, MAX_MODEL_LODS> DEAD_DERIVED_TRIS = {8000, 5400, 400, 6};
// Quadra3D's four dead trees: LOD 1 collapsed to 1,500 lost 15 to 27 % of
// LOD 0's cover.
constexpr std::array<int, MAX_MODEL_LODS> DEAD_SCAN_TRIS = {8000, 4000, 400, 6};

// V3D-08's heights of its 16 slots (species_box_top, --look-v3d08 species).
constexpr std::array<float, V3D08_SPECIES_SLOTS> V3D08_HEIGHT_M = {12.0f, 14.0f, 18.0f, 15.0f, 4.0f, 1.6f, 1.5f, 0.8f,
                                                                   7.0f,  5.0f,  1.0f,  1.0f,  1.0f, 3.5f, 1.2f, 1.0f};

}  // namespace

const std::array<SpeciesInfo, SPECIES_SLOTS> SPECIES = {{
    {0, 0, "oak", "lp_oak", "tree_small_02", false, 20.0f, 4, TREE_NEAR, 6000.0f, OAK_TRIS},
    {1, 0, "aspen", "wl_aspen", "tree_small_02", true, 14.0f, 4, TREE_NEAR, 6000.0f, TREE_TRIS},
    {2, 1, "spruce", "wl_spruce", "fir_tree_01", true, 18.0f, 4, TREE_NEAR, 6000.0f, TREE_TRIS},
    {3, 1, "pine", "lp_pine", "pine_tree_01", false, 18.0f, 4, TREE_NEAR, 6000.0f, TREE_TRIS},
    {4, 1, "young spruce", "wl_small_spruce", "fir_sapling_medium", true, 4.0f, 4, TREE_NEAR, 6000.0f, TREE_TRIS},
    {5, 2, "broadleaf bush", "lp_bush", "shrub_01", false, 2.5f, 3, SHRUB_NEAR, 0.0f, SHRUB_TRIS},
    {6, 2, "juniper", "wl_juniper", "shrub_03", true, 1.5f, 3, SHRUB_NEAR, 0.0f, SHRUB_TRIS},
    {7, 2, "low shrub", "shrub_sorrel_01", "nettle_plant", false, 0.8f, 3, SHRUB_NEAR, 0.0f, SHRUB_TRIS},
    {8, 4, "snag", "dead_tree_trunk", "", false, 7.0f, 4, SNAG_NEAR, 3000.0f, SNAG_TRIS},
    {9, 4, "snag", "dead_tree_trunk_02", "tree_stump_01", false, 5.0f, 4, SNAG_NEAR, 3000.0f, SNAG_TRIS},
    {10, ROCK_KIND, "rock", "boulder_01", "rock_07", false, 1.0f, 3, ROCK_NEAR, 0.0f, ROCK_TRIS},
    {11, ROCK_KIND, "mossy rock", "rock_moss_set_01", "rock_moss_set_02", false, 1.0f, 3, ROCK_NEAR, 0.0f, ROCK_TRIS},
    {12, ROCK_KIND, "arid rock", "namaqualand_boulder_02", "namaqualand_boulder_03", false, 1.0f, 3, ROCK_NEAR, 0.0f, ROCK_TRIS},
    {13, 1, "small pine", "wl_small_pine", "pine_sapling_medium", true, 3.5f, 4, TREE_NEAR, 6000.0f, TREE_TRIS},
    {14, 2, "dwarf pine", "wl_pine_shrub", "shrub_04", true, 1.2f, 3, SHRUB_NEAR, 0.0f, SHRUB_TRIS},
    {15, 2, "snowberry", "wl_snowberry", "shrub_02", true, 1.0f, 3, SHRUB_NEAR, 0.0f, SHRUB_TRIS},
    {16, 0, "maple", "lp_maple", "", false, 18.0f, 4, TREE_NEAR, 6000.0f, TREE_TRIS},
    {17, 0, "silver birch", "lp_birch", "", false, 17.0f, 4, TREE_NEAR, 6000.0f, TREE_TRIS},
    {18, 1, "fir", "lp_fir", "", false, 22.0f, 4, TREE_NEAR, 6000.0f, TREE_TRIS},
    {19, DEAD_KIND, "standing dead tree", "q3d_dead", "", false, 12.0f, 4, TREE_NEAR, 6000.0f, DEAD_SCAN_TRIS},
    {20, DEAD_KIND, "gnarled dead tree", "q3d_gnarled", "", false, 12.0f, 4, TREE_NEAR, 6000.0f, DEAD_SCAN_TRIS},
    {21, DEAD_KIND, "dead fantasy oak", "yag_dead_oak", "", false, 14.0f, 4, TREE_NEAR, 6000.0f, DEAD_TRIS},
    {22, STUMP_KIND, "stump", "tcj_stump", "", false, 0.8f, 4, SNAG_NEAR, 3000.0f, STUMP_TRIS},
    {23, 2, "lilac", "lp_lilac", "", false, 3.0f, 3, SHRUB_NEAR, 0.0f, SHRUB_TRIS},
    // As built (Paul, 2026-11-29): dead trees made from the living LOLIPOP trees.
    {24, DEAD_KIND, "dead oak", "lp_dead_oak", "", false, 20.0f, 4, TREE_NEAR, 6000.0f, DEAD_DERIVED_TRIS},
    {25, DEAD_KIND, "dead maple", "lp_dead_maple", "", false, 18.0f, 4, TREE_NEAR, 6000.0f, DEAD_DERIVED_TRIS},
    {26, DEAD_KIND, "dead birch", "lp_dead_birch", "", false, 17.0f, 4, TREE_NEAR, 6000.0f, DEAD_DERIVED_TRIS},
    {27, DEAD_KIND, "dead pine", "lp_dead_pine", "", false, 18.0f, 4, TREE_NEAR, 6000.0f, DEAD_DERIVED_TRIS},
    {28, DEAD_KIND, "dead fir", "lp_dead_fir", "", false, 22.0f, 4, TREE_NEAR, 6000.0f, DEAD_DERIVED_TRIS},
}};

bool small_plant_slot(int slot, float max_height_m) noexcept {
    if (slot < 0 || slot >= SPECIES_SLOTS) {
        return false;
    }
    const SpeciesInfo& s = SPECIES[static_cast<std::size_t>(slot)];
    return (s.kind == 2 || s.kind == STUMP_KIND) && s.height_m < max_height_m;
}

int far_id_of_slot(int slot) noexcept {
    for (std::size_t i = 0; i < FAR_SLOTS.size(); ++i) {
        if (FAR_SLOTS[i] == slot) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

namespace {

// species_weights without the heap (the draw runs for every instance).
struct FixedWeights {
    std::array<SlotWeight, 5> w{};
    std::size_t n = 0;
    FixedWeights() = default;
    FixedWeights(std::initializer_list<SlotWeight> list) {
        for (const SlotWeight& x : list) {
            w[n++] = x;
        }
    }
};

FixedWeights fixed_weights(int kind, int g) {
    switch (kind) {
        case 0: {
            int a = 1000;
            if (g >= 1 && g <= 5) {
                a = 850;
            } else if (g == 6 || g == 7) {
                a = 600;
            } else if (g == 8 || g == 9) {
                a = 200;
            }
            return {{0, a}, {1, 1000 - a}};
        }
        case 1: {
            std::array<int, 4> w = {600, 250, 100, 50};
            if (g == 6 || g == 7) {
                w = {300, 450, 50, 200};
            } else if (g == 8) {
                w = {300, 300, 150, 250};
            } else if (g == 9) {
                w = {350, 150, 250, 250};
            } else if (g == 10) {
                w = {600, 400, 0, 0};
            }
            return {{2, w[0]}, {3, w[1]}, {4, w[2]}, {13, w[3]}};
        }
        case 2: {
            std::array<int, 5> w = {500, 150, 0, 0, 350};  // types 1 and 6 (and the rest)
            if (g == 2 || g == 3) {
                w = {350, 0, 400, 0, 250};
            } else if (g == 4 || g == 5) {
                w = {0, 0, 1000, 0, 0};
            } else if (g == 7) {
                w = {0, 600, 0, 200, 200};
            } else if (g == 8) {
                w = {0, 500, 0, 400, 100};
            } else if (g == 9) {
                w = {0, 300, 0, 700, 0};
            } else if (g == 10) {
                w = {0, 600, 0, 400, 0};
            }
            return {{5, w[0]}, {6, w[1]}, {7, w[2]}, {14, w[3]}, {15, w[4]}};
        }
        case 4:
            return {{8, 600}, {9, 400}};
        case ROCK_KIND: {
            std::array<int, 3> w = {1000, 0, 0};  // 9, 0, 11 to 16
            if ((g >= 1 && g <= 5) || g == 7 || g == 8) {
                w = {200, 800, 0};
            } else if (g == 6 || g == 10) {
                w = {300, 0, 700};
            }
            return {{10, w[0]}, {11, w[1]}, {12, w[2]}};
        }
        default:
            return {};
    }
}

}  // namespace

std::vector<SlotWeight> species_weights(int kind, int g) {
    const FixedWeights f = fixed_weights(kind, g);
    return std::vector<SlotWeight>(f.w.begin(), f.w.begin() + static_cast<std::ptrdiff_t>(f.n));
}

int species_of(int kind, int ground, std::uint64_t h) {
    const FixedWeights w = fixed_weights(kind, ground);
    if (w.n == 0) {
        return -1;
    }
    const auto r = static_cast<std::uint32_t>(mix64(h ^ SPECIES_KEY) >> 32);
    const std::uint64_t t = (static_cast<std::uint64_t>(r) * 1000u) >> 32;
    std::uint64_t sum = 0;
    for (std::size_t k = 0; k < w.n; ++k) {
        sum += static_cast<std::uint64_t>(w.w[k].pm);
        if (sum > t) {
            return w.w[k].slot;
        }
    }
    return w.w[w.n - 1].slot;  // unreachable: the weights sum to 1000
}

int species_draw(int kind, int ground, std::uint64_t h, std::uint32_t available_mask) {
    const int slot = species_of(kind, ground, h);
    if (slot < 0) {
        return -1 - kind;
    }
    if ((available_mask & (1u << static_cast<unsigned>(slot))) != 0) {
        return slot;
    }
    // As built (README, V3D-08 deviations): a slot without a mesh is drawn
    // by the kind's other slots with a mesh, their weights renormalised and
    // the same draw r; only a kind with none takes its placeholder.
    std::vector<SlotWeight> w = species_weights(kind, ground);
    std::uint64_t total = 0;
    for (const SlotWeight& x : w) {
        total += (available_mask & (1u << static_cast<unsigned>(x.slot))) != 0 ? static_cast<std::uint64_t>(x.pm) : 0u;
    }
    if (total == 0) {
        // Not on this ground: any slot of the kind with a mesh, the first.
        for (const SpeciesInfo& s : SPECIES) {
            if (s.kind == kind && (available_mask & (1u << static_cast<unsigned>(s.slot))) != 0) {
                return s.slot;
            }
        }
        return -1 - kind;
    }
    const auto r = static_cast<std::uint32_t>(mix64(h ^ SPECIES_KEY) >> 32);
    const std::uint64_t t = (static_cast<std::uint64_t>(r) * total) >> 32;
    std::uint64_t sum = 0;
    for (const SlotWeight& x : w) {
        if ((available_mask & (1u << static_cast<unsigned>(x.slot))) == 0) {
            continue;
        }
        sum += static_cast<std::uint64_t>(x.pm);
        if (sum > t) {
            return x.slot;
        }
    }
    return -1 - kind;
}

namespace {

// One weighted draw (any non-negative weights) with a 32-bit r.
int weighted_pick(std::span<const std::pair<int, double>> w, std::uint32_t r) {
    double total = 0.0;
    for (const auto& x : w) {
        total += x.second;
    }
    if (total <= 0.0) {
        return -1;
    }
    const double t = static_cast<double>(r) / 4294967296.0 * total;
    double sum = 0.0;
    for (const auto& x : w) {
        sum += x.second;
        if (x.second > 0.0 && sum > t) {
            return x.first;
        }
    }
    for (auto it = w.rbegin(); it != w.rend(); ++it) {
        if (it->second > 0.0) {
            return it->first;
        }
    }
    return -1;
}

}  // namespace

int species_draw_at(int kind, const Instance& in, std::uint32_t available_mask) {
    if (kind != 0 && kind != 1 && kind != 2) {
        return species_draw(kind, in.ground, in.hash, available_mask);
    }
    const double alt = std::clamp((static_cast<double>(in.elevation_dm) - 2000.0) / 6000.0, 0.0, 1.0);
    const double north = static_cast<double>(in.north) / 255.0;
    const double steep = static_cast<double>(in.steep) / 255.0;
    const double river = static_cast<double>(in.river) / 255.0;
    const double poor = static_cast<double>(in.poor) / 255.0;
    const double hard = std::max(poor, steep);
    std::array<std::pair<int, double>, 5> wa{};
    std::size_t wn = 0;
    if (kind == 2) {
        const FixedWeights f = fixed_weights(2, in.ground);
        for (std::size_t k = 0; k < f.n; ++k) {
            const SlotWeight& s = f.w[k];
            double x = static_cast<double>(s.pm);
            if (s.slot == 6) {
                x = (x + 100.0) * (1.0 + 3.0 * hard);
            } else if (s.slot == 14) {
                x = (x + 50.0) * (1.0 + 2.0 * alt + 2.0 * steep);
            }
            wa[wn++] = {s.slot, x};
        }
    } else {
        double conifer = (kind == 1 ? 0.7 : 0.3) + 0.45 * alt + 0.25 * north - 0.5 * river;
        conifer = std::clamp(conifer, 0.03, 0.97);
        double c2 = 0.0;
        double c4 = 0.0;
        double c13 = 0.0;
        const FixedWeights f = fixed_weights(1, in.ground);
        for (std::size_t k = 0; k < f.n; ++k) {
            const SlotWeight& s = f.w[k];
            const double x = static_cast<double>(s.pm);
            if (s.slot == 2) {
                c2 += x;
            } else if (s.slot == 3) {
                c2 += 0.5 * x;  // the pine slot, empty: half to spruce, half to small pine
                c13 += 0.5 * x;
            } else if (s.slot == 4) {
                c4 += x;
            } else if (s.slot == 13) {
                c13 += x;
            }
        }
        c13 = (c13 + 50.0) * (1.0 + 4.0 * hard);
        const double sum = std::max(1.0, c2 + c4 + c13);
        wa = {{{1, 1.0 - conifer}, {2, conifer * c2 / sum}, {4, conifer * c4 / sum}, {13, conifer * c13 / sum}, {0, 0.0}}};
        wn = 4;
    }
    const std::span<std::pair<int, double>> w(wa.data(), wn);
    for (auto& x : w) {
        if ((available_mask & (1u << static_cast<unsigned>(x.first))) == 0) {
            x.second = 0.0;
        }
    }
    const int dominant = weighted_pick(w, static_cast<std::uint32_t>(mix64(static_cast<std::uint64_t>(in.stand) ^ SPECIES_KEY) >> 32));
    if (dominant < 0) {
        // No slot of these with a mesh: as species_draw (the kind's placeholder or another slot).
        return species_draw(kind, in.ground, in.hash, available_mask);
    }
    for (auto& x : w) {
        if (x.first == dominant) {
            x.second *= static_cast<double>(STAND_DOMINANCE);
        }
    }
    return weighted_pick(w, static_cast<std::uint32_t>(mix64(in.hash ^ SPECIES_KEY) >> 32));
}

namespace {

float smooth01(float a, float b, float x) noexcept {
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

}  // namespace

std::array<float, 2> lod_fade(float in_m, float out_m, float d, float h) noexcept {
    const float k = 1.0f + LOD_SPREAD * (h - 0.5f);
    const float si = in_m * k;
    const float so = out_m * k;
    return {in_m > 0.0f ? smooth01(si * (1.0f - LOD_SOFT), si * (1.0f + LOD_SOFT), d) : 1.0f,
            out_m > 0.0f ? 1.0f - smooth01(so * (1.0f - LOD_SOFT), so * (1.0f + LOD_SOFT), d) : 1.0f};
}

std::array<float, 2> lod_node_range(float in_m, float out_m, float slack) noexcept {
    const float lo = 1.0f - 0.5f * LOD_SPREAD;
    const float hi = 1.0f + 0.5f * LOD_SPREAD;
    return {in_m >= LOD_DITHER_MIN ? std::max(0.0f, in_m * lo * (1.0f - LOD_SOFT) - slack) : in_m,
            out_m >= LOD_DITHER_MIN ? out_m * hi * (1.0f + LOD_SOFT) + slack : out_m};
}

std::array<float, 2> lod_switch(int slot, int lod) noexcept {
    if (slot < 0 || slot >= SPECIES_SLOTS || lod < 0 || lod >= SPECIES[static_cast<std::size_t>(slot)].lods) {
        return {0.0f, 0.0f};
    }
    const SpeciesInfo& sp = SPECIES[static_cast<std::size_t>(slot)];
    const LodRange lr = sp.near[static_cast<std::size_t>(lod)];
    float end = lr.end;
    if (lod + 1 == sp.lods) {
        if (sp.far_last_end > 0.0f) {
            end += 0.5f * static_cast<float>(NEAR_FADE);
        } else if (sp.kind == ROCK_KIND) {
            end += 0.5f * BOULDER_FADE;
        }
    }
    return {lr.begin, end};
}

std::array<float, 2> lod_dither_switch(int slot, int lod) noexcept {
    std::array<float, 2> s = lod_switch(slot, lod);
    for (float& v : s) {
        v = v >= LOD_DITHER_MIN ? v : 0.0f;
    }
    return s;
}

std::array<float, 2> lod_tile_switch(int slot, int lod) noexcept {
    return lod < LOD_TILES ? lod_switch(slot, lod) : lod_dither_switch(slot, lod);
}

std::array<float, 2> lod_tile_node_range(float in_m, float out_m, float slack) noexcept {
    const float lo = 1.0f - 0.5f * LOD_SPREAD;
    const float hi = 1.0f + 0.5f * LOD_SPREAD;
    return {in_m > 0.0f ? std::max(0.0f, in_m * lo * (1.0f - LOD_SOFT) - slack) : 0.0f, out_m > 0.0f ? out_m * hi * (1.0f + LOD_SOFT) + slack : 0.0f};
}

double species_box_top() noexcept {
    double top = 0.0;
    for (std::size_t i = 0; i < V3D08_HEIGHT_M.size(); ++i) {
        const SpeciesInfo& s = SPECIES[i];
        if (s.kind == ROCK_KIND) {
            continue;
        }
        const VegetationKindInfo& k = VEGETATION_KINDS_INFO[static_cast<std::size_t>(s.kind)];
        top = std::max(top, static_cast<double>(V3D08_HEIGHT_M[i]) * k.scale_max_pm / 1000.0 + 2.0);
    }
    return top;
}

double species_box_top_v9() noexcept {
    double top = 0.0;
    for (const SpeciesInfo& s : SPECIES) {
        if (s.kind == ROCK_KIND) {
            continue;
        }
        // Dead trees and stumps stand at tree instances: the larger tree scale.
        const int scale_max = s.kind < VEGETATION_KINDS ? VEGETATION_KINDS_INFO[static_cast<std::size_t>(s.kind)].scale_max_pm
                                                        : std::max(VEGETATION_KINDS_INFO[0].scale_max_pm, VEGETATION_KINDS_INFO[1].scale_max_pm);
        top = std::max(top, static_cast<double>(s.height_m) * scale_max / 1000.0 + 2.0);
    }
    return top;
}

std::array<float, 3> model_tint(const std::array<double, 3>& m, std::uint32_t map_rgb, double k) {
    auto lin = [](std::uint32_t v) {
        const double c = static_cast<double>(v & 0xFFu) / 255.0;
        return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
    };
    const std::array<double, 3> c = {lin(map_rgb >> 16), lin(map_rgb >> 8), lin(map_rgb)};
    auto lum = [](const std::array<double, 3>& x) { return 0.2126 * x[0] + 0.7152 * x[1] + 0.0722 * x[2]; };
    const double lm = std::max(lum(m), 1e-6);
    const double lc = std::max(lum(c), 1e-6);
    std::array<double, 3> t{};
    for (std::size_t i = 0; i < 3; ++i) {
        t[i] = m[i] * (1.0 - k) + c[i] * (lm / lc) * k;  // the map's hue at the texture's luminance
    }
    const double rho = std::clamp(lc / lm, 1.0 / 3.0, 3.0);
    std::array<float, 3> out{};
    for (std::size_t i = 0; i < 3; ++i) {
        out[i] = static_cast<float>(std::clamp(t[i] * rho / std::max(m[i], 1e-6), 0.0, 4.0));
    }
    return out;
}

// --- Manifest --------------------------------------------------------------------------------

namespace {

constexpr std::array<const char*, MODEL_ROLES> ROLE_NAMES = {
    "model",           "bark_colour",      "bark_normal_gl", "bark_rough",   "leaf_colour",    "leaf_opacity",
    "leaf_normal_gl",  "impostor_colour",  "impostor_opacity", "rock_colour", "rock_normal_gl", "rock_rough",
};

bool is_hex64(const std::string& s) {
    return s.size() == 64 && std::all_of(s.begin(), s.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

bool read_file(const std::filesystem::path& path, std::vector<std::uint8_t>& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return false;
    }
    out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return true;
}

struct Reader {
    std::string* error;
    bool fail(const std::string& text) {
        if (error != nullptr && error->empty()) {
            *error = text;
        }
        return false;
    }
    bool keys_only(const toml::table& t, std::initializer_list<const char*> keys, const std::string& where) {
        for (const auto& [k, v] : t) {
            (void)v;
            bool ok = false;
            for (const char* key : keys) {
                if (k.str() == key) {
                    ok = true;
                }
            }
            if (!ok) {
                return fail(where + ": unknown key " + std::string(k.str()));
            }
        }
        return true;
    }
    bool str(const toml::table& t, const char* key, std::string& out, const std::string& where, bool required = true) {
        const auto v = t[key].value<std::string>();
        if (!v) {
            return required ? fail(where + ": missing " + key) : true;
        }
        out = *v;
        return true;
    }
    bool integer(const toml::table& t, const char* key, std::int64_t& out, const std::string& where, bool required = true) {
        const auto v = t[key].value<std::int64_t>();
        if (!v) {
            return required ? fail(where + ": missing " + key) : true;
        }
        out = *v;
        return true;
    }
    bool number(const toml::table& t, const char* key, double& out, const std::string& where) {
        const auto v = t[key].value<double>();
        if (!v) {
            return fail(where + ": missing " + key);
        }
        out = *v;
        return true;
    }
    bool rgb(const toml::table& t, const char* key, std::array<double, 3>& out, const std::string& where) {
        const toml::array* a = t[key].as_array();
        if (a == nullptr || a->size() != 3) {
            return fail(where + ": " + key + " must be three numbers");
        }
        for (std::size_t i = 0; i < 3; ++i) {
            const auto v = (*a)[i].value<double>();
            if (!v) {
                return fail(where + ": " + key + " must be three numbers");
            }
            out[i] = *v;
        }
        return true;
    }
};

}  // namespace

const char* role_name(ModelRole role) noexcept { return ROLE_NAMES[static_cast<std::size_t>(role)]; }

std::optional<ModelRole> role_from_name(std::string_view name) noexcept {
    for (std::size_t i = 0; i < ROLE_NAMES.size(); ++i) {
        if (name == ROLE_NAMES[i]) {
            return static_cast<ModelRole>(i);
        }
    }
    return std::nullopt;
}

const ModelFile* ModelAsset::file(ModelRole role) const noexcept {
    for (const ModelFile& f : files) {
        if (f.role == role) {
            return &f;
        }
    }
    return nullptr;
}

const ModelAsset* ModelManifest::find(std::string_view name) const noexcept {
    for (const ModelAsset& a : assets) {
        if (a.name == name) {
            return &a;
        }
    }
    return nullptr;
}

const ModelAsset* ModelManifest::slot_asset(int slot) const noexcept {
    for (const ModelAsset& a : assets) {
        if (a.slot == slot) {
            return &a;
        }
    }
    return nullptr;
}

const ModelAsset* ModelManifest::cover_asset(int cover) const noexcept {
    for (const ModelAsset& a : assets) {
        if (a.cover == cover) {
            return &a;
        }
    }
    return nullptr;
}

std::vector<const ModelAsset*> ModelManifest::slot_assets(int slot) const {
    std::vector<const ModelAsset*> out;
    for (const ModelAsset& a : assets) {
        if (a.slot == slot && slot >= 0) {
            out.push_back(&a);
        }
    }
    return out;
}

const ModelAsset* ModelManifest::variant_asset(int slot, int variant) const noexcept {
    int k = 0;
    for (const ModelAsset& a : assets) {
        if (a.slot == slot && slot >= 0) {
            if (k == variant) {
                return &a;
            }
            ++k;
        }
    }
    return nullptr;
}

const LicenceFile* ModelManifest::licence(std::string_view id) const noexcept {
    for (const LicenceFile& l : licences) {
        if (l.id == id) {
            return &l;
        }
    }
    return nullptr;
}

std::uint64_t ModelManifest::total_bytes() const noexcept {
    std::uint64_t n = 0;
    for (const ModelAsset& a : assets) {
        for (const ModelFile& f : a.files) {
            n += f.bytes;
        }
    }
    return n;
}

std::optional<ModelManifest> parse_model_manifest(std::string_view text, std::string* error) {
    if (error != nullptr) {
        error->clear();
    }
    Reader r{error};
    toml::table root;
    try {
        root = toml::parse(text);
    } catch (const toml::parse_error& e) {
        r.fail(std::string("manifest: ") + std::string(e.description()));
        return std::nullopt;
    }
    ModelManifest m;
    std::int64_t version = 0;
    std::int64_t budget = 0;
    if (!r.integer(root, "version", version, "manifest")) {
        return std::nullopt;
    }
    if (version == 1) {
        // V3D-08's manifest: one licence file, the CC0 legal code.
        LicenceFile lf;
        lf.id = "CC0-1.0";
        if (!r.keys_only(root, {"version", "budget_bytes", "licence_file", "licence_sha256", "asset", "substitution"}, "manifest") ||
            !r.integer(root, "budget_bytes", budget, "manifest") || !r.str(root, "licence_file", lf.file, "manifest") ||
            !r.str(root, "licence_sha256", lf.sha256, "manifest")) {
            return std::nullopt;
        }
        m.licences.push_back(std::move(lf));
    } else if (version == 2) {
        if (!r.keys_only(root, {"version", "budget_bytes", "licence", "asset", "substitution"}, "manifest") ||
            !r.integer(root, "budget_bytes", budget, "manifest")) {
            return std::nullopt;
        }
        const toml::array* lic = root["licence"].as_array();
        if (lic == nullptr) {
            r.fail("manifest: no [[licence]] row");
            return std::nullopt;
        }
        for (const toml::node& n : *lic) {
            const toml::table* t = n.as_table();
            LicenceFile lf;
            if (t == nullptr || !r.keys_only(*t, {"id", "file", "sha256"}, "licence") || !r.str(*t, "id", lf.id, "licence") ||
                !r.str(*t, "file", lf.file, "licence") || !r.str(*t, "sha256", lf.sha256, "licence") || !is_hex64(lf.sha256)) {
                r.fail("manifest: bad [[licence]] row");
                return std::nullopt;
            }
            for (const LicenceFile& x : m.licences) {
                if (x.id == lf.id) {
                    r.fail("manifest: two [[licence]] rows of id " + lf.id);
                    return std::nullopt;
                }
            }
            m.licences.push_back(std::move(lf));
        }
    } else {
        r.fail("manifest: version must be 1 or 2");
        return std::nullopt;
    }
    m.version = static_cast<int>(version);
    m.budget_bytes = static_cast<std::uint64_t>(std::max<std::int64_t>(0, budget));
    std::set<std::string> names;
    if (const toml::array* assets = root["asset"].as_array()) {
        for (const toml::node& node : *assets) {
            const toml::table* t = node.as_table();
            if (t == nullptr) {
                r.fail("manifest: asset is not a table");
                return std::nullopt;
            }
            ModelAsset a;
            std::string where = "asset";
            if (!r.str(*t, "name", a.name, where)) {
                return std::nullopt;
            }
            where = "asset " + a.name;
            if (!names.insert(a.name).second) {
                r.fail(where + ": duplicate");
                return std::nullopt;
            }
            std::int64_t slot = -1;
            std::string cover;
            std::int64_t prep = 0;
            const bool v2 = version == 2;
            const bool keys_ok =
                v2 ? r.keys_only(*t, {"name", "slot", "cover", "kind", "source", "page", "licence", "fetched", "height_m", "tris",
                                      "prep_version", "crown_rgb", "bark_rgb", "set", "statement", "statement_date",
                                      "statement_note", "textures", "source_file", "file", "texture_source", "variant", "weight",
                                      "materials", "group", "cells", "title", "author", "author_url", "attribution", "changes",
                                      "licence_source", "licence_confirmed", "modified", "ai_generated", "tint", "ground_line_cm", "lod1_shade",
                                      "card_shade"},
                                 where)
                   : r.keys_only(*t, {"name", "slot", "cover", "kind", "source", "page", "licence", "fetched", "height_m", "tris",
                                      "prep_version", "crown_rgb", "bark_rgb", "set", "statement", "statement_date",
                                      "statement_note", "textures", "source_file", "file", "texture_source"},
                                 where);
            if (!keys_ok ||
                !r.integer(*t, "slot", slot, where, false) || !r.str(*t, "cover", cover, where, false) ||
                !r.str(*t, "kind", a.kind, where) || !r.str(*t, "source", a.source, where) || !r.str(*t, "page", a.page, where) ||
                !r.str(*t, "licence", a.licence, where) || !r.str(*t, "fetched", a.fetched, where) ||
                !r.number(*t, "height_m", a.height_m, where) || !r.integer(*t, "prep_version", prep, where) ||
                !r.rgb(*t, "crown_rgb", a.crown_rgb, where) || !r.rgb(*t, "bark_rgb", a.bark_rgb, where) ||
                !r.str(*t, "set", a.set, where, false) || !r.str(*t, "statement", a.statement, where, false) ||
                !r.str(*t, "statement_date", a.statement_date, where, false) ||
                !r.str(*t, "statement_note", a.statement_note, where, false) || !r.str(*t, "textures", a.textures, where, false)) {
                return std::nullopt;
            }
            a.slot = static_cast<int>(slot);
            a.prep_version = static_cast<int>(prep);
            const int max_cover = v2 ? COVER_KINDS - 1 : 5;
            if (!cover.empty()) {
                int k = -1;
                if (cover.size() == 2 && cover[0] == 'c' && cover[1] >= '0' && cover[1] <= '9') {
                    k = cover[1] - '0';
                } else if (cover.size() == 3 && cover[0] == 'c' && cover[1] == '1' && cover[2] >= '0' && cover[2] <= '9') {
                    k = 10 + (cover[2] - '0');
                }
                if (k < 0 || k > max_cover) {
                    r.fail(where + (v2 ? ": cover must be c0 to c11" : ": cover must be c0 to c5"));
                    return std::nullopt;
                }
                a.cover = k;
            }
            const int max_slot = v2 ? SPECIES_SLOTS : V3D08_SPECIES_SLOTS;
            if ((a.slot < 0) == (a.cover < 0) || a.slot >= max_slot) {
                r.fail(where + ": exactly one of slot (0 to " + std::to_string(max_slot - 1) + ") and cover");
                return std::nullopt;
            }
            if (v2) {
                std::int64_t weight = 0;
                std::int64_t cells = 1;
                if (!r.str(*t, "variant", a.variant, where, false) || !r.integer(*t, "weight", weight, where, false) ||
                    !r.str(*t, "materials", a.materials, where, false) || !r.str(*t, "group", a.group, where, false) ||
                    !r.integer(*t, "cells", cells, where, false) || !r.str(*t, "title", a.title, where, false) ||
                    !r.str(*t, "author", a.author, where, false) || !r.str(*t, "author_url", a.author_url, where, false) ||
                    !r.str(*t, "attribution", a.attribution, where, false) || !r.str(*t, "changes", a.changes, where, false) ||
                    !r.str(*t, "licence_source", a.licence_source, where, false) ||
                    !r.str(*t, "licence_confirmed", a.licence_confirmed, where, false)) {
                    return std::nullopt;
                }
                if (weight < 0 || weight > 1000 || cells < 1 || cells > 8) {
                    r.fail(where + ": weight must be 0 to 1000 and cells 1 to 8");
                    return std::nullopt;
                }
                a.weight = static_cast<int>(weight);
                a.cells = static_cast<int>(cells);
                if (t->get("tint") != nullptr && !r.rgb(*t, "tint", a.tint, where)) {
                    return std::nullopt;
                }
                if (t->get("ground_line_cm") != nullptr) {
                    std::int64_t g = -1;
                    if (!r.integer(*t, "ground_line_cm", g, where) || g < 0 || g > 400) {
                        r.fail(where + ": ground_line_cm must be a whole number from 0 to 400");
                        return std::nullopt;
                    }
                    a.ground_line_cm = static_cast<int>(g);
                }
                // V3D-16 part 9: the two measured shades, per mille.
                for (const auto& [key, out] : {std::pair<const char*, int*>{"lod1_shade", &a.lod1_shade_pm}, {"card_shade", &a.card_shade_pm}}) {
                    if (t->get(key) == nullptr) {
                        continue;
                    }
                    std::int64_t g = 0;
                    if (!r.integer(*t, key, g, where) || g < MODEL_SHADE_MIN_PM || g > MODEL_SHADE_MAX_PM) {
                        r.fail(where + ": " + key + " must be a whole number from " + std::to_string(MODEL_SHADE_MIN_PM) + " to " +
                               std::to_string(MODEL_SHADE_MAX_PM));
                        return std::nullopt;
                    }
                    *out = static_cast<int>(g);
                }
                if (const auto* flag = t->get("modified")) {
                    const auto b = flag->value<bool>();
                    if (!b) {
                        r.fail(where + ": modified must be true or false");
                        return std::nullopt;
                    }
                    a.modified = *b;
                }
                if (const auto* flag = t->get("ai_generated")) {
                    const auto b = flag->value<bool>();
                    if (!b) {
                        r.fail(where + ": ai_generated must be true or false");
                        return std::nullopt;
                    }
                    a.ai_generated = *b;
                }
            } else if (a.slot >= 0) {
                // V3D-09 (interface): a version 1 asset is its slot's variant "1", weight 1000.
                a.variant = "1";
                a.weight = 1000;
            }
            const toml::array* tris = (*t)["tris"].as_array();
            if (tris == nullptr || tris->empty() || tris->size() > MAX_MODEL_LODS) {
                r.fail(where + ": tris must list 1 to 4 counts");
                return std::nullopt;
            }
            for (const toml::node& n : *tris) {
                const auto v = n.value<std::int64_t>();
                if (!v || *v < 0) {
                    r.fail(where + ": tris must be whole numbers");
                    return std::nullopt;
                }
                a.tris.push_back(static_cast<int>(*v));
            }
            if (const toml::array* sf = (*t)["source_file"].as_array()) {
                for (const toml::node& n : *sf) {
                    const toml::table* ft = n.as_table();
                    SourceFile s;
                    std::int64_t bytes = 0;
                    if (ft == nullptr || !r.keys_only(*ft, {"url", "bytes", "sha256"}, where) || !r.str(*ft, "url", s.url, where) ||
                        !r.integer(*ft, "bytes", bytes, where) || !r.str(*ft, "sha256", s.sha256, where) || !is_hex64(s.sha256)) {
                        r.fail(where + ": bad source_file");
                        return std::nullopt;
                    }
                    s.bytes = static_cast<std::uint64_t>(std::max<std::int64_t>(0, bytes));
                    a.source_files.push_back(std::move(s));
                }
            }
            if (const toml::array* ts = (*t)["texture_source"].as_array()) {
                for (const toml::node& n : *ts) {
                    const toml::table* tt = n.as_table();
                    TextureSource s;
                    if (tt == nullptr || !r.keys_only(*tt, {"role", "asset", "page", "licence"}, where) ||
                        !r.str(*tt, "role", s.role, where) || !r.str(*tt, "asset", s.asset, where) ||
                        !r.str(*tt, "page", s.page, where) || !r.str(*tt, "licence", s.licence, where)) {
                        r.fail(where + ": bad texture_source");
                        return std::nullopt;
                    }
                    a.texture_sources.push_back(std::move(s));
                }
            }
            const toml::array* files = (*t)["file"].as_array();
            if (files == nullptr) {
                r.fail(where + ": no file");
                return std::nullopt;
            }
            for (const toml::node& n : *files) {
                const toml::table* ft = n.as_table();
                ModelFile f;
                std::string role;
                std::int64_t bytes = 0;
                std::int64_t w = 0;
                std::int64_t h = 0;
                if (ft == nullptr || !r.keys_only(*ft, {"role", "file", "bytes", "sha256", "width", "height"}, where) ||
                    !r.str(*ft, "role", role, where) || !r.str(*ft, "file", f.file, where) ||
                    !r.integer(*ft, "bytes", bytes, where) || !r.str(*ft, "sha256", f.sha256, where) ||
                    !r.integer(*ft, "width", w, where, false) || !r.integer(*ft, "height", h, where, false)) {
                    return std::nullopt;
                }
                const auto rl = role_from_name(role);
                if (!rl || !is_hex64(f.sha256) || bytes <= 0 || w < 0 || h < 0 || w > 16384 || h > 16384) {
                    r.fail(where + ": " + f.file + ": bad role, sha256, bytes or size");
                    return std::nullopt;
                }
                if (a.file(*rl) != nullptr) {
                    r.fail(where + ": two files of role " + role);
                    return std::nullopt;
                }
                f.role = *rl;
                f.bytes = static_cast<std::uint64_t>(bytes);
                f.width = static_cast<int>(w);
                f.height = static_cast<int>(h);
                a.files.push_back(std::move(f));
            }
            m.assets.push_back(std::move(a));
        }
    }
    if (const toml::array* subs = root["substitution"].as_array()) {
        for (const toml::node& node : *subs) {
            const toml::table* t = node.as_table();
            ModelSubstitution s;
            if (t == nullptr || !r.keys_only(*t, {"slot", "planned", "used", "reason"}, "substitution") ||
                !r.str(*t, "slot", s.slot, "substitution") || !r.str(*t, "planned", s.planned, "substitution") ||
                !r.str(*t, "used", s.used, "substitution") || !r.str(*t, "reason", s.reason, "substitution")) {
                if (t == nullptr) {
                    r.fail("substitution: not a table");
                }
                return std::nullopt;
            }
            m.substitutions.push_back(std::move(s));
        }
    }
    return m;
}

int slot_tri_budget(int slot, int lod) noexcept {
    if (slot < 0 || slot >= SPECIES_SLOTS || lod < 0 || lod >= MAX_MODEL_LODS) {
        return 0;
    }
    return SPECIES[static_cast<std::size_t>(slot)].max_tris[static_cast<std::size_t>(lod)];
}

int cover_tri_budget(int cover, int lod) noexcept {
    // 5.4: c0 and c1 48 and 12, c2 96 and 24, c3 8 and 4, c4 120 and 24, c5 80 and 16;
    // V3D-09 3.4: c6 10 and 4, c7 74 and 28; the fern pass: c8 bracken 24
    // and 12, c9 ferns 36 and 12, c10 reeds 8 and 4, c11 silver grass 6 and 4.
    static constexpr std::array<std::array<int, 2>, COVER_KINDS> B = {
        {{48, 12}, {48, 12}, {96, 24}, {8, 4}, {120, 24}, {80, 16}, {10, 4}, {74, 28}, {24, 12}, {36, 12}, {8, 4}, {6, 4}}};
    if (cover < 0 || cover >= COVER_KINDS || lod < 0 || lod > 1) {
        return 0;
    }
    return B[static_cast<std::size_t>(cover)][static_cast<std::size_t>(lod)];
}

namespace {

constexpr std::array<const char*, 5> CC_LICENCES = {"CC0-1.0", "CC-BY-3.0", "CC-BY-4.0", "CC-BY-SA-3.0", "CC-BY-SA-4.0"};

bool known_licence(const std::string& id) {
    return std::find_if(CC_LICENCES.begin(), CC_LICENCES.end(), [&id](const char* x) { return id == x; }) != CC_LICENCES.end();
}

// The 64-hex SHA-256 values in a licence_source text (after "sha256 ",
// comma-separated when an asset merges several packs).
std::set<std::string> licence_source_shas(const std::string& text) {
    std::set<std::string> out;
    for (std::size_t i = 0; i + 64 <= text.size(); ++i) {
        const std::string hex = text.substr(i, 64);
        const bool bounded = (i == 0 || !std::isxdigit(static_cast<unsigned char>(text[i - 1]))) &&
                             (i + 64 == text.size() || !std::isxdigit(static_cast<unsigned char>(text[i + 64])));
        if (bounded && is_hex64(hex)) {
            out.insert(hex);
            i += 63;
        }
    }
    return out;
}

// V3D-09 6.1 and the interface: the checks of a version 2 asset's licence fields.
std::string v2_licence_problem(const ModelManifest& m, const ModelAsset& a) {
    const std::string w = "asset " + a.name + ": ";
    if (!a.ai_generated.has_value() || *a.ai_generated) {
        return w + "ai_generated must be present and false";
    }
    const bool in_by_sa = a.name.starts_with("by-sa/");
    if (a.is_woodland()) {
        // The author's confirmation of 2026-12-17: CC0, credited to him.
        if (a.licence != "CC0-1.0") {
            return w + "a WOODLAND asset is CC0-1.0 (the author's confirmation of " + WOODLAND_CONFIRMED + ")";
        }
        if (a.author != WOODLAND_AUTHOR || a.licence_confirmed != WOODLAND_CONFIRMED) {
            return w + "a WOODLAND asset needs author \"" + WOODLAND_AUTHOR + "\" and licence_confirmed \"" + WOODLAND_CONFIRMED + "\"";
        }
        if (in_by_sa) {
            return w + "only a CC BY-SA asset may be under by-sa/";
        }
        return m.licence("CC0-1.0") == nullptr ? w + "no [[licence]] row for CC0-1.0" : std::string();
    }
    if (a.licence.find("NC") != std::string::npos || a.licence.find("ND") != std::string::npos) {
        return w + "licence " + a.licence + ": non-commercial and no-derivatives licences are refused";
    }
    if (!known_licence(a.licence)) {
        return w + "licence " + a.licence + " is not one of CC0-1.0, CC-BY-3.0, CC-BY-4.0, CC-BY-SA-3.0, CC-BY-SA-4.0";
    }
    const LicenceFile* lf = m.licence(a.licence);
    if (lf == nullptr) {
        return w + "no [[licence]] row for " + a.licence;
    }
    if (a.is_by_sa() != in_by_sa) {
        return w + (a.is_by_sa() ? "a CC BY-SA asset must be under by-sa/" : "only a CC BY-SA asset may be under by-sa/");
    }
    if (a.licence == "CC0-1.0") {
        if (a.source != "Poly Haven" && a.source != "ambientCG" && a.licence_source.empty()) {
            return w + "source must be Poly Haven or ambientCG unless licence_source is given";
        }
        if (!a.set.empty() || !a.statement.empty()) {
            return w + "WOODLAND fields on a CC0 asset";
        }
        // An author is optional on a CC0 asset (credited when given); a
        // confirmation date only with an author.
        if (!a.licence_confirmed.empty() && a.author.empty()) {
            return w + "licence_confirmed without author";
        }
        return {};
    }
    if (!a.licence_confirmed.empty()) {
        return w + "licence_confirmed only on a CC0 asset";
    }
    // CC BY and BY-SA.
    const std::array<std::pair<const char*, const std::string*>, 7> fields = {{{"title", &a.title},
                                                                              {"author", &a.author},
                                                                              {"author_url", &a.author_url},
                                                                              {"page", &a.page},
                                                                              {"attribution", &a.attribution},
                                                                              {"changes", &a.changes},
                                                                              {"licence_source", &a.licence_source}}};
    for (const auto& [key, value] : fields) {
        if (value->empty()) {
            return w + "a " + a.licence + " asset needs " + key;
        }
    }
    if (!a.modified.has_value()) {
        return w + "a " + a.licence + " asset needs modified";
    }
    if (!*a.modified) {
        return w + "modified must be true (every file is converted)";
    }
    if (!a.is_by_sa() && a.source != "Sketchfab") {
        return w + "the source of a CC BY asset must be Sketchfab";
    }
    if (a.is_by_sa() && !lf->file.starts_with("by-sa/")) {
        return w + "the BY-SA licence text must be under by-sa/";
    }
    // Every pack's license.txt row (an asset merged from several packs lists
    // each), its SHA-256 named in licence_source.
    const std::set<std::string> named = licence_source_shas(a.licence_source);
    int texts = 0;
    for (const SourceFile& f : a.source_files) {
        if (f.url.ends_with("!license.txt")) {
            ++texts;
            if (named.count(f.sha256) == 0) {
                return w + "the SHA-256 in licence_source differs from the license.txt row " + f.url;
            }
        }
    }
    if (texts == 0) {
        return w + "a pack without license.txt: no [[asset.source_file]] row ending in !license.txt";
    }
    if (!a.set.empty() || !a.statement.empty()) {
        return w + "WOODLAND fields on a CC BY asset";
    }
    return {};
}

// The variant, materials, group and cells checks of version 2.
std::string v2_variant_problem(const ModelManifest& m) {
    std::array<int, SPECIES_SLOTS> sum{};
    std::array<int, SPECIES_SLOTS> count{};
    for (const ModelAsset& a : m.assets) {
        const std::string w = "asset " + a.name + ": ";
        if (a.slot >= 0) {
            if (a.variant.empty()) {
                return w + "a slot asset needs variant";
            }
            if (a.weight <= 0) {
                return w + "a slot asset needs a weight of 1 to 1000";
            }
            sum[static_cast<std::size_t>(a.slot)] += a.weight;
            ++count[static_cast<std::size_t>(a.slot)];
            if (a.cells != 1) {
                return w + "cells is for cover assets";
            }
            const bool group_slot = a.slot == 19 || a.slot == 20;
            if (group_slot && a.group != (a.slot == 19 ? "natural" : "blighted")) {
                return w + (a.slot == 19 ? "slot 19 needs group = \"natural\"" : "slot 20 needs group = \"blighted\"");
            }
            if (!group_slot && !a.group.empty()) {
                return w + "group is for slots 19 and 20 only";
            }
            if (!a.materials.empty()) {
                const ModelAsset* base = m.find(a.materials);
                if (base == nullptr || base->slot != a.slot || !base->materials.empty()) {
                    return w + "materials must name an asset of the same slot that has no materials itself";
                }
                for (const ModelFile& f : a.files) {
                    if (f.role != ModelRole::model && f.role != ModelRole::impostor_colour && f.role != ModelRole::impostor_opacity) {
                        return w + "an asset with materials has only model, impostor_colour and impostor_opacity files";
                    }
                }
            }
        } else {
            if (!a.variant.empty() || a.weight != 0 || !a.materials.empty() || !a.group.empty()) {
                return w + "variant, weight, materials and group are for slot assets";
            }
            const int max_cells = a.cover == 2 ? 2 : a.cover == 6 ? 8 : a.cover >= 8 ? 4 : 1;
            if (a.cells > max_cells) {
                return w + "cells must be 1 to " + std::to_string(max_cells) + " for c" + std::to_string(a.cover);
            }
        }
    }
    for (int s = 0; s < SPECIES_SLOTS; ++s) {
        const std::size_t i = static_cast<std::size_t>(s);
        if (count[i] > MAX_VARIANTS) {
            return "slot " + std::to_string(s) + ": " + std::to_string(count[i]) + " variants, at most 6";
        }
        if (count[i] > 0 && sum[i] != 1000) {
            return "slot " + std::to_string(s) + ": variant weights sum to " + std::to_string(sum[i]) + ", not 1000";
        }
    }
    return {};
}

// 4.2 (interface): the map sizes of version 2.
std::string v2_size_problem(const ModelAsset& a, const ModelFile& f) {
    const std::string w = "asset " + a.name + ": " + f.file + ": ";
    switch (f.role) {
        case ModelRole::bark_colour:
        case ModelRole::bark_normal_gl:
        case ModelRole::bark_rough:
            if (f.width > 2048 || f.height > 2048 || f.width * f.height > 1024 * 2048) {
                return w + "a bark map is at most 1024 x 2048";
            }
            break;
        case ModelRole::leaf_colour:
        case ModelRole::leaf_opacity:
        case ModelRole::leaf_normal_gl:
            if (f.width > 2048 || f.height > 2048) {
                return w + "a leaf map is at most 2048 x 2048";
            }
            break;
        case ModelRole::impostor_colour:
        case ModelRole::impostor_opacity:
            // 512 x 512 per new variant; V3D-08's assets kept in version 2
            // keep their maps (1024 x 1024, shrubs 1024 x 512), which the
            // scene scales to the far atlas cell: at most 1024 either way.
            if (f.width < 256 || f.height < 256 || f.width > 1024 || f.height > 1024) {
                return w + "an impostor map is 512 x 512 (V3D-08's at most 1024 x 1024)";
            }
            break;
        default:
            break;
    }
    return {};
}

}  // namespace

std::string model_manifest_structure_problem(const ModelManifest& m) {
    if (m.version != 1 && m.version != 2) {
        return "manifest: version must be 1 or 2";
    }
    if (m.version == 2) {
        for (const ModelAsset& a : m.assets) {
            if (std::string p = v2_licence_problem(m, a); !p.empty()) {
                return p;
            }
            for (const ModelFile& f : a.files) {
                if (std::string p = v2_size_problem(a, f); !p.empty()) {
                    return p;
                }
            }
        }
        if (std::string p = v2_variant_problem(m); !p.empty()) {
            return p;
        }
    }
    if (m.budget_bytes == 0 || m.budget_bytes > MODEL_BUDGET_BYTES) {
        return "manifest: budget_bytes must be 1 to " + std::to_string(MODEL_BUDGET_BYTES);
    }
    for (const ModelAsset& a : m.assets) {
        const std::string w = "asset " + a.name + ": ";
        if (a.is_woodland()) {
            if (std::find_if(WOODLAND_SETS.begin(), WOODLAND_SETS.end(), [&a](const char* s) { return a.set == s; }) ==
                WOODLAND_SETS.end()) {
                return w + "set \"" + a.set + "\" is not one of WOODLAND's seven";
            }
            if (a.statement != WOODLAND_STATEMENT) {
                return w + "statement differs from the author's";
            }
            if (a.statement_date.empty() || a.statement_note.empty()) {
                return w + "statement_date and statement_note are required";
            }
            // Second tuning round (Paul, 2026-11-29): the author's statement
            // covers the models only; every map of a WOODLAND asset is CC0,
            // named by a texture_source row, and no mod texture is a source.
            if (a.textures != "cc0") {
                return w + "textures must be cc0 (no WOODLAND texture may be used)";
            }
            for (const SourceFile& f : a.source_files) {
                if (f.url.starts_with("nexus:") && f.url.find(".nif") == std::string::npos) {
                    return w + "only the model geometry may come from WOODLAND: " + f.url;
                }
            }
            for (const ModelFile& f : a.files) {
                if (f.role == ModelRole::model) {
                    continue;
                }
                const std::string role = role_name(f.role);
                if (std::none_of(a.texture_sources.begin(), a.texture_sources.end(),
                                 [&role](const TextureSource& t) { return t.role == role; })) {
                    return w + f.file + " has no CC0 texture_source row for role " + role;
                }
            }
            if (a.page != WOODLAND_PAGE) {
                return w + "source and page must name WOODLAND";
            }
            if (a.licence != "CC0-1.0") {
                return w + "a WOODLAND asset is CC0-1.0 (the author's confirmation of " + WOODLAND_CONFIRMED + ")";
            }
            if (a.slot < 0 || !SPECIES[static_cast<std::size_t>(a.slot)].woodland) {
                return w + "a WOODLAND asset needs a WOODLAND slot";
            }
        } else if (a.licence == "CC0-1.0") {
            if (m.version == 1 && a.source != "Poly Haven" && a.source != "ambientCG") {
                return w + "source must be Poly Haven or ambientCG";
            }
            if (!a.set.empty() || !a.statement.empty()) {
                return w + "WOODLAND fields on a CC0 asset";
            }
        } else if (m.version == 1 || !a.is_by()) {
            return w + (m.version == 1 ? "licence must be CC0-1.0" : "licence must be CC0-1.0 or CC BY");
        }
        for (const TextureSource& t : a.texture_sources) {
            if (t.licence != "CC0-1.0") {
                return w + "texture source " + t.asset + " is not CC0-1.0";
            }
        }
        if (a.height_m <= 0.0) {
            return w + "height_m must be positive";
        }
        const int lods = a.slot >= 0 ? SPECIES[static_cast<std::size_t>(a.slot)].lods : 2;
        if (static_cast<int>(a.tris.size()) != lods) {
            return w + "tris must list " + std::to_string(lods) + " LODs";
        }
        for (std::size_t l = 0; l < a.tris.size(); ++l) {
            const int budget = a.slot >= 0 ? slot_tri_budget(a.slot, static_cast<int>(l)) : cover_tri_budget(a.cover, static_cast<int>(l));
            if (a.tris[l] <= 0 || a.tris[l] > budget) {
                return w + "LOD " + std::to_string(l) + " has " + std::to_string(a.tris[l]) + " triangles, budget " +
                       std::to_string(budget);
            }
        }
        if (a.file(ModelRole::model) == nullptr) {
            return w + "no model file";
        }
        for (const ModelFile& f : a.files) {
            if (f.bytes > 50ull * 1024ull * 1024ull) {
                return w + f.file + " is over 50 MiB";
            }
            const auto dot = f.file.rfind('.');
            const std::string ext = dot == std::string::npos ? "" : f.file.substr(dot);
            const bool image = f.role != ModelRole::model;
            if ((image && ext != ".jpg" && ext != ".png") || (!image && ext != ".glb")) {
                return w + f.file + ": wrong extension for its role";
            }
            if (image && (f.width <= 0 || f.height <= 0)) {
                return w + f.file + ": an image needs width and height";
            }
        }
    }
    if (m.total_bytes() > m.budget_bytes) {
        return "manifest: " + std::to_string(m.total_bytes()) + " bytes, over the budget of " + std::to_string(m.budget_bytes);
    }
    return {};
}

std::string model_manifest_problem(const ModelManifest& m, const std::filesystem::path& root, bool hashes) {
    if (std::string p = model_manifest_structure_problem(m); !p.empty()) {
        return p;
    }
    for (const ModelAsset& a : m.assets) {
        for (const ModelFile& f : a.files) {
            const std::filesystem::path path = root / a.name / f.file;
            std::error_code ec;
            const std::uintmax_t size = std::filesystem::file_size(path, ec);
            if (ec) {
                return a.name + "/" + f.file + ": missing";
            }
            if (size != f.bytes) {
                return a.name + "/" + f.file + ": " + std::to_string(size) + " bytes, the manifest says " + std::to_string(f.bytes);
            }
            if (hashes) {
                std::vector<std::uint8_t> bytes;
                if (!read_file(path, bytes) || worldgen::sha256_hex(bytes) != f.sha256) {
                    return a.name + "/" + f.file + ": SHA-256 differs from the manifest";
                }
            }
        }
    }
    std::error_code ec;
    for (auto it = std::filesystem::recursive_directory_iterator(root, ec); !ec && it != std::filesystem::recursive_directory_iterator();
         it.increment(ec)) {
        std::string ext = it->path().extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), [](char c) { return static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c); });
        if (ext == ".nif" || ext == ".dds" || ext == ".esp" || ext == ".bsa" || ext == ".blend") {
            return it->path().filename().string() + ": a " + ext + " file must never be under the assets";
        }
    }
    if (hashes) {
        for (const LicenceFile& lf : m.licences) {
            std::vector<std::uint8_t> bytes;
            if (!read_file(root / lf.file, bytes)) {
                return lf.file + ": missing";
            }
            if (worldgen::sha256_hex(bytes) != lf.sha256) {
                return lf.file + ": SHA-256 differs from the manifest";
            }
        }
    }
    return {};
}

// --- Foliage -----------------------------------------------------------------------------------

std::vector<MipLevel> mip_levels(int w, int h, int channels) {
    std::vector<MipLevel> out;
    std::size_t offset = 0;
    while (true) {
        out.push_back({w, h, offset});
        offset += static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * static_cast<std::size_t>(channels);
        if (w == 1 && h == 1) {
            break;
        }
        w = std::max(1, w / 2);
        h = std::max(1, h / 2);
    }
    return out;
}

std::uint32_t coverage_factor(std::span<const std::uint8_t> alpha, std::uint64_t target) {
    // count(f) = texels with min(255, a f / 1000) >= 128, i.e. a f >= 128000:
    // non-decreasing in f. The smallest f with count >= target, then the
    // closer of it and f - 1 (ties the smaller).
    std::array<std::uint64_t, 256> hist{};
    for (const std::uint8_t a : alpha) {
        ++hist[a];
    }
    auto count = [&hist](std::uint32_t f) {
        std::uint64_t n = 0;
        for (std::uint32_t a = 1; a < 256; ++a) {
            if (static_cast<std::uint64_t>(a) * f >= 128000u) {
                n += hist[a];
            }
        }
        return n;
    };
    std::uint32_t lo = 0;
    std::uint32_t hi = 4000;
    if (count(hi) < target) {
        return hi;
    }
    while (lo < hi) {
        const std::uint32_t mid = (lo + hi) / 2;
        if (count(mid) >= target) {
            hi = mid;
        } else {
            lo = mid + 1;
        }
    }
    if (lo > 0) {
        const std::uint64_t above = count(lo) - target;
        const std::uint64_t below = target - count(lo - 1);
        if (below <= above) {
            return lo - 1;
        }
    }
    return lo;
}

std::vector<std::uint8_t> pack_foliage(std::span<const std::uint8_t> rgb, std::span<const std::uint8_t> opacity, int w, int h) {
    const std::vector<MipLevel> levels = mip_levels(w, h, 4);
    const std::size_t total = levels.back().offset + 4;
    std::vector<std::uint8_t> out(total);
    const std::size_t n0 = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
    if (rgb.size() != 3 * n0 || opacity.size() != n0) {
        return {};
    }
    std::uint64_t covered0 = 0;
    // V3D-08 tuning round: a texel under alpha 32 takes the mean colour of
    // the covered ones (alpha >= 128), so filtering at an edge does not
    // blend in the black (or any) colour of the empty part of the map.
    std::array<std::uint64_t, 3> sum{};
    for (std::size_t i = 0; i < n0; ++i) {
        if (opacity[i] >= 128) {
            ++covered0;
            for (std::size_t k = 0; k < 3; ++k) {
                sum[k] += rgb[3 * i + k];
            }
        }
    }
    std::array<std::uint8_t, 3> fill{};
    for (std::size_t k = 0; k < 3; ++k) {
        fill[k] = static_cast<std::uint8_t>(covered0 > 0 ? (sum[k] + covered0 / 2) / covered0 : 0u);
    }
    for (std::size_t i = 0; i < n0; ++i) {
        const bool empty = opacity[i] < 32;
        out[4 * i] = empty ? fill[0] : rgb[3 * i];
        out[4 * i + 1] = empty ? fill[1] : rgb[3 * i + 1];
        out[4 * i + 2] = empty ? fill[2] : rgb[3 * i + 2];
        out[4 * i + 3] = opacity[i];
    }
    // Box averages of the previous level (unscaled alpha kept separately so
    // the scale of one level does not feed the next); RGB weighted by that
    // alpha (as tuned: an unweighted mean darkened far impostors to black),
    // the plain mean where all four are empty.
    std::vector<std::uint8_t> alpha_prev(opacity.begin(), opacity.end());
    for (std::size_t l = 1; l < levels.size(); ++l) {
        const MipLevel& p = levels[l - 1];
        const MipLevel& c = levels[l];
        std::vector<std::uint8_t> alpha(static_cast<std::size_t>(c.w) * static_cast<std::size_t>(c.h));
        for (int y = 0; y < c.h; ++y) {
            for (int x = 0; x < c.w; ++x) {
                const int x0 = std::min(2 * x, p.w - 1);
                const int x1 = std::min(2 * x + 1, p.w - 1);
                const int y0 = std::min(2 * y, p.h - 1);
                const int y1 = std::min(2 * y + 1, p.h - 1);
                const std::size_t ci = static_cast<std::size_t>(y) * static_cast<std::size_t>(c.w) + static_cast<std::size_t>(x);
                auto pa = [&](int xx, int yy) {
                    return static_cast<int>(alpha_prev[static_cast<std::size_t>(yy) * static_cast<std::size_t>(p.w) + static_cast<std::size_t>(xx)]);
                };
                const std::array<int, 4> wts = {pa(x0, y0), pa(x1, y0), pa(x0, y1), pa(x1, y1)};
                const int wsum = wts[0] + wts[1] + wts[2] + wts[3];
                for (int ch = 0; ch < 3; ++ch) {
                    auto at = [&](int xx, int yy) {
                        return static_cast<int>(out[p.offset + 4 * (static_cast<std::size_t>(yy) * static_cast<std::size_t>(p.w) +
                                                                     static_cast<std::size_t>(xx)) +
                                                    static_cast<std::size_t>(ch)]);
                    };
                    const std::array<int, 4> v = {at(x0, y0), at(x1, y0), at(x0, y1), at(x1, y1)};
                    out[c.offset + 4 * ci + static_cast<std::size_t>(ch)] =
                        wsum > 0 ? static_cast<std::uint8_t>((v[0] * wts[0] + v[1] * wts[1] + v[2] * wts[2] + v[3] * wts[3] + wsum / 2) / wsum)
                                 : static_cast<std::uint8_t>((v[0] + v[1] + v[2] + v[3] + 2) / 4);
                }
                alpha[ci] = static_cast<std::uint8_t>((pa(x0, y0) + pa(x1, y0) + pa(x0, y1) + pa(x1, y1) + 2) / 4);
            }
        }
        const std::uint64_t nl = alpha.size();
        // The target count: level 0's share of covered texels, rounded.
        const std::uint64_t target = (covered0 * nl + n0 / 2) / n0;
        const std::uint32_t f = coverage_factor(alpha, target);
        for (std::size_t i = 0; i < nl; ++i) {
            out[c.offset + 4 * i + 3] = static_cast<std::uint8_t>(std::min<std::uint32_t>(255u, alpha[i] * f / 1000u));
        }
        alpha_prev = std::move(alpha);
    }
    return out;
}

void summer_foliage(std::span<std::uint8_t> rgb) {
    static const std::array<float, 256> TO_LIN = [] {
        std::array<float, 256> t{};
        for (std::size_t i = 0; i < t.size(); ++i) {
            const double c = static_cast<double>(i) / 255.0;
            t[i] = static_cast<float>(c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4));
        }
        return t;
    }();
    auto to_srgb = [](double v) {
        v = std::clamp(v, 0.0, 1.0);
        const double s = v <= 0.0031308 ? v * 12.92 : 1.055 * std::pow(v, 1.0 / 2.4) - 0.055;
        return static_cast<std::uint8_t>(std::clamp(static_cast<int>(std::lround(s * 255.0)), 0, 255));
    };
    constexpr double SRC = 0.08;
    constexpr double TARGET = 0.25;
    constexpr double SAT = 0.85;
    for (std::size_t i = 0; i + 3 <= rgb.size(); i += 3) {
        const double r = static_cast<double>(TO_LIN[rgb[i]]);
        const double g = static_cast<double>(TO_LIN[rgb[i + 1]]);
        const double b = static_cast<double>(TO_LIN[rgb[i + 2]]);
        const double mx = std::max({r, g, b});
        const double mn = std::min({r, g, b});
        const double d = mx - mn;
        if (mx <= 0.0 || d <= 0.0) {
            continue;
        }
        double h = mx == r ? std::fmod((g - b) / d + 6.0, 6.0) : mx == g ? (b - r) / d + 2.0 : (r - g) / d + 4.0;
        h /= 6.0;
        const double s = d / mx;
        const double hh = h >= 0.5 ? h - 1.0 : h;  // -0.5 .. 0.5
        const double w_hue = std::clamp((0.22 - std::abs(hh - SRC)) / 0.08, 0.0, 1.0);
        const double w_sat = std::clamp((s - 0.15) / 0.25, 0.0, 1.0);
        const double w = w_hue * w_sat;
        if (w <= 0.0) {
            continue;
        }
        const double h2 = std::fmod(h + w * (TARGET - SRC) + 1.0, 1.0);
        const double s2 = s * (1.0 - w * (1.0 - SAT));
        // HSV to RGB at value mx.
        std::array<double, 3> out{};
        const std::array<double, 3> off = {1.0, 2.0 / 3.0, 1.0 / 3.0};
        for (std::size_t k = 0; k < 3; ++k) {
            const double p = std::abs(std::fmod(h2 + off[k], 1.0) * 6.0 - 3.0);
            out[k] = mx * (1.0 + s2 * (std::clamp(p - 1.0, 0.0, 1.0) - 1.0));
        }
        rgb[i] = to_srgb(out[0]);
        rgb[i + 1] = to_srgb(out[1]);
        rgb[i + 2] = to_srgb(out[2]);
    }
}


// --- V3D-09 species by place, variants, tile cap ------------------------------------------

int far_class_of_slot(int slot) noexcept {
    if (slot < 0 || slot >= SPECIES_SLOTS) {
        return -1;
    }
    switch (SPECIES[static_cast<std::size_t>(slot)].kind) {
        case 0:
            return 0;
        case 1:
            return 1;
        case DEAD_KIND:
            return 2;
        case 4:
        case STUMP_KIND:
            return 3;
        default:
            return -1;
    }
}

char place_class_letter(PlaceClass c) noexcept { return PLACE_CLASS_LETTERS[static_cast<std::size_t>(c)]; }

std::optional<PlaceClass> parse_at_wood(std::string_view v) {
    for (std::size_t i = 0; i < PLACE_CLASS_LETTERS.size(); ++i) {
        if (v.size() == 1 && v[0] == PLACE_CLASS_LETTERS[i]) {
            return static_cast<PlaceClass>(i);
        }
    }
    return std::nullopt;
}

PlaceClass place_class(const Instance& in, int coast) noexcept {
    const int g = in.ground;
    const std::int32_t e = in.elevation_dm;
    if (g == 10) {
        return PlaceClass::X;
    }
    if (in.river > 0 || g == 3 || g == 4 || g == 5) {
        return PlaceClass::W;
    }
    if (in.alpine > 0) {
        // V3D-13 4.10: on a mountain the relative height decides.
        const int te = in.alpine - 1;
        if (te >= ALP_ALPINE_T) {
            return PlaceClass::A;
        }
        if (te >= ALP_MONTANE_T) {
            return PlaceClass::M;
        }
    }
    if (e >= PLACE_ALPINE_DM || g == 9) {
        return PlaceClass::A;
    }
    if (coast <= PLACE_COAST_CELLS && e < PLACE_COAST_MAX_DM) {
        return PlaceClass::C;
    }
    if (e >= PLACE_MONTANE_DM || (e >= PLACE_MONTANE_NORTH_DM && in.north >= PLACE_FLAG_MIN)) {
        return PlaceClass::M;
    }
    if (g == 6 || g == 7 || g == 8 || in.poor >= PLACE_FLAG_MIN || in.steep >= PLACE_FLAG_MIN) {
        return PlaceClass::H;
    }
    return PlaceClass::L;
}

std::vector<std::uint16_t> coast_distance_mask(int n, std::span<const std::uint8_t> ocean) {
    const std::size_t total = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    constexpr std::uint16_t UNSEEN = 0xFFFF;
    std::vector<std::uint16_t> d(total, UNSEEN);
    if (ocean.size() != total) {
        std::fill(d.begin(), d.end(), COAST_NONE);
        return d;
    }
    std::vector<std::uint32_t> queue;
    for (std::size_t i = 0; i < total; ++i) {
        if (ocean[i] != 0) {
            d[i] = 0;
            queue.push_back(static_cast<std::uint32_t>(i));
        }
    }
    static constexpr std::array<int, 8> DX = {-1, 0, 1, -1, 1, -1, 0, 1};
    static constexpr std::array<int, 8> DY = {-1, -1, -1, 0, 0, 1, 1, 1};
    for (std::size_t q = 0; q < queue.size(); ++q) {
        const std::uint32_t i = queue[q];
        const std::uint16_t di = d[i];
        if (di >= COAST_NONE) {
            continue;
        }
        const int x = static_cast<int>(i % static_cast<std::uint32_t>(n));
        const int y = static_cast<int>(i / static_cast<std::uint32_t>(n));
        for (std::size_t k = 0; k < 8; ++k) {
            const int xx = x + DX[k];
            const int yy = y + DY[k];
            if (xx < 0 || yy < 0 || xx >= n || yy >= n) {
                continue;
            }
            const std::size_t j = static_cast<std::size_t>(yy) * static_cast<std::size_t>(n) + static_cast<std::size_t>(xx);
            if (d[j] == UNSEEN) {
                d[j] = static_cast<std::uint16_t>(di + 1);
                queue.push_back(static_cast<std::uint32_t>(j));
            }
        }
    }
    for (std::uint16_t& v : d) {
        v = std::min<std::uint16_t>(v, COAST_NONE);
    }
    return d;
}

std::vector<std::uint16_t> coast_distance(int n, std::span<const std::uint8_t> biome,
                                          std::span<const worldgen::inspect::BiomeRecord> records) {
    std::array<bool, 256> is_ocean{};
    for (const worldgen::inspect::BiomeRecord& r : records) {
        if (r.key == "ocean" && r.id >= 0 && r.id < 256) {
            is_ocean[static_cast<std::size_t>(r.id)] = true;
        }
    }
    std::vector<std::uint8_t> mask(biome.size());
    for (std::size_t i = 0; i < biome.size(); ++i) {
        mask[i] = is_ocean[biome[i]] ? 1 : 0;
    }
    return coast_distance_mask(n, mask);
}

namespace {

constexpr std::array<std::uint16_t, SPECIES_SLOTS> row(std::initializer_list<std::pair<int, int>> list) {
    std::array<std::uint16_t, SPECIES_SLOTS> r{};
    for (const auto& [slot, pm] : list) {
        r[static_cast<std::size_t>(slot)] = static_cast<std::uint16_t>(pm);
    }
    return r;
}

}  // namespace

// 5.2, rows W, A, C, M, H, L, X. Trees: 0 oak, 16 maple, 17 birch, 1 aspen,
// 3 pine, 18 fir, 2 spruce, 4 young spruce, 13 small pine. Shrubs: 5 bush,
// 23 lilac, 6 juniper, 14 dwarf pine (lilac 50 in L: Paul, Q-V3D-09-6).
// Tune 2 (Paul: a young tree a few metres off drew as a flat card): that was
// the WOODLAND juniper, whose leaf atlas is one nearly opaque blob on a few
// large cards; its weight goes to the dwarf pine (slot 6 stays for
// --look-v3d08 species).
// V3D-13 4.10: the trees of the belt below the tree line: small pine, young
// spruce, and the dead pine, fir and standing dead tree.
const std::array<std::uint16_t, SPECIES_SLOTS> ALP_STUNTED_ROW = row({{13, 430}, {4, 300}, {27, 130}, {28, 60}, {19, 80}});

const Community COMMUNITY = {
    {{
        row({{0, 50}, {17, 550}, {1, 300}, {2, 100}}),
        row({{17, 50}, {3, 50}, {18, 250}, {2, 250}, {4, 200}, {13, 200}}),
        row({{0, 250}, {17, 150}, {3, 500}, {13, 100}}),
        row({{16, 50}, {17, 100}, {1, 50}, {3, 50}, {18, 400}, {2, 300}, {4, 50}}),
        row({{17, 250}, {3, 550}, {4, 50}, {13, 150}}),
        row({{0, 450}, {16, 300}, {17, 150}, {1, 50}, {3, 50}}),
        row({{19, 600}, {20, 250}, {22, 150}}),
    }},
    {{
        row({{5, 1000}}),
        row({{14, 1000}}),
        row({{5, 500}, {14, 500}}),
        row({{5, 400}, {14, 600}}),
        row({{5, 100}, {14, 900}}),
        row({{5, 950}, {23, 50}}),
        row({}),
    }},
};

VariantTable variant_table(const ModelManifest& m) {
    VariantTable v;
    for (const ModelAsset& a : m.assets) {
        if (a.slot < 0 || a.slot >= SPECIES_SLOTS) {
            continue;
        }
        const std::size_t s = static_cast<std::size_t>(a.slot);
        if (v.count[s] >= MAX_VARIANTS) {
            continue;
        }
        v.weight[s][v.count[s]] = static_cast<std::uint16_t>(std::clamp(a.weight, 0, 1000));
        ++v.count[s];
    }
    return v;
}

int weighted_draw_u64(std::span<const std::uint64_t> w, std::uint32_t r) noexcept {
    std::uint64_t total = 0;
    for (const std::uint64_t x : w) {
        total += x;
    }
    if (total == 0) {
        return -1;
    }
    // total stays far below 2^32 (per mille times at most 2 x 3 x 8), so the
    // product fits in 64 bits.
    const std::uint64_t t = (static_cast<std::uint64_t>(r) * total) >> 32;
    std::uint64_t sum = 0;
    for (std::size_t i = 0; i < w.size(); ++i) {
        sum += w[i];
        if (sum > t) {
            return static_cast<int>(i);
        }
    }
    return -1;  // unreachable: t < total
}

std::array<std::uint8_t, STAND_VARIANTS> stand_variants(std::uint32_t stand, int slot, const VariantTable& v, int& n_out) noexcept {
    std::array<std::uint8_t, STAND_VARIANTS> out{};
    const int n = slot >= 0 && slot < SPECIES_SLOTS ? v.count[static_cast<std::size_t>(slot)] : 0;
    if (n <= STAND_VARIANTS) {
        for (int i = 0; i < n; ++i) {
            out[static_cast<std::size_t>(i)] = static_cast<std::uint8_t>(i);
        }
        n_out = std::max(n, 1);  // count 0: one implied variant, index 0
        return out;
    }
    const std::size_t s = static_cast<std::size_t>(slot);
    std::array<std::uint64_t, MAX_VARIANTS> w{};
    for (int i = 0; i < n; ++i) {
        w[static_cast<std::size_t>(i)] = v.weight[s][static_cast<std::size_t>(i)];
    }
    const std::uint64_t key = mix64(static_cast<std::uint64_t>(stand) ^ VARIANT_KEY ^ static_cast<std::uint64_t>(slot));
    std::array<bool, MAX_VARIANTS> taken{};
    for (std::uint64_t k = 0; k < static_cast<std::uint64_t>(STAND_VARIANTS); ++k) {
        const auto r = static_cast<std::uint32_t>(mix64(key + k) >> 32);
        int pick = weighted_draw_u64(std::span<const std::uint64_t>(w.data(), static_cast<std::size_t>(n)), r);
        if (pick < 0) {
            // Only zero weights left: the first variant not taken.
            for (int i = 0; i < n; ++i) {
                if (!taken[static_cast<std::size_t>(i)]) {
                    pick = i;
                    break;
                }
            }
        }
        taken[static_cast<std::size_t>(pick)] = true;
        w[static_cast<std::size_t>(pick)] = 0;
    }
    int m = 0;
    for (int i = 0; i < n; ++i) {
        if (taken[static_cast<std::size_t>(i)]) {
            out[static_cast<std::size_t>(m++)] = static_cast<std::uint8_t>(i);
        }
    }
    n_out = m;
    return out;
}

int variant_draw(std::uint32_t stand, std::uint64_t h, int slot, const VariantTable& v) noexcept {
    int n = 0;
    const std::array<std::uint8_t, STAND_VARIANTS> sub = stand_variants(stand, slot, v, n);
    if (slot < 0 || slot >= SPECIES_SLOTS || v.count[static_cast<std::size_t>(slot)] <= 1) {
        return 0;
    }
    std::array<std::uint64_t, STAND_VARIANTS> w{};
    for (int i = 0; i < n; ++i) {
        w[static_cast<std::size_t>(i)] = v.weight[static_cast<std::size_t>(slot)][sub[static_cast<std::size_t>(i)]];
    }
    const int k = weighted_draw_u64(std::span<const std::uint64_t>(w.data(), static_cast<std::size_t>(n)),
                                    static_cast<std::uint32_t>(mix64(h ^ VARIANT_KEY) >> 32));
    return sub[static_cast<std::size_t>(std::max(k, 0))];
}

namespace {

bool has_mesh(std::uint32_t mask, int slot) { return slot >= 0 && slot < 32 && (mask & (1u << static_cast<unsigned>(slot))) != 0; }

int pick_variant(const SpeciesContext& ctx, const Instance& in, int slot) {
    return ctx.variants != nullptr ? variant_draw(in.stand, in.hash, slot, *ctx.variants) : 0;
}

// The per-mille draw of 7.4's corruption choice "dead model" among the
// rows' slots with a mesh (renormalised); -1 when none has one.
int dead_model(int c, std::uint64_t h, std::uint32_t mask, int living) {
    std::array<std::pair<int, int>, 3> w{};
    std::size_t n = 0;
    if (c < 500) {
        // As built: the dead tree of the living species, else 7.4's slot 20;
        // stumps 100 per mille, as above 500 (spec 300: the tuning round,
        // so that a killed wood keeps its standing dead trees, A8).
        const int own = dead_slot_of(living);
        w[n++] = {own >= 0 && has_mesh(mask, own) ? own : 20, 900};
        w[n++] = {22, 100};
    } else {
        w[n++] = {20, 450};
        w[n++] = {21, 450};
        w[n++] = {22, 100};
    }
    std::uint64_t total = 0;
    for (std::size_t i = 0; i < n; ++i) {
        total += has_mesh(mask, w[i].first) ? static_cast<std::uint64_t>(w[i].second) : 0u;
    }
    if (total == 0) {
        return -1;
    }
    const std::uint64_t t = static_cast<std::uint64_t>(corruption_draw(h, CORRUPT_DEAD_MODEL)) * total;
    std::uint64_t sum = 0;
    for (std::size_t i = 0; i < n; ++i) {
        if (!has_mesh(mask, w[i].first)) {
            continue;
        }
        sum += static_cast<std::uint64_t>(w[i].second);
        if (sum * 1000u > t) {
            return w[i].first;
        }
    }
    return -1;
}

}  // namespace

bool meadow_shrub(const Instance& in, PlaceClass cls) noexcept {
    return in.ground == 1 /* grassland */ && in.alpine == 0 && (cls == PlaceClass::C || cls == PlaceClass::H);
}

SpeciesPick species_draw_v9(int kind, const Instance& in, PlaceClass cls, std::int64_t region, const SpeciesContext& ctx,
                            int c_eff) {
    SpeciesPick p;
    if (kind != 0 && kind != 1 && kind != 2) {
        p.slot = species_draw(kind, in.ground, in.hash, ctx.mask);
        return p;
    }
    if (kind == 2 && cls == PlaceClass::X) {
        p.slot = -1 - kind;
        p.drawn = false;
        return p;
    }
    // V3D-13 4.10: near the tree line, small, stunted and dead conifers.
    const bool stunted = kind != 2 && in.alpine - 1 >= ALP_STUNTED_T;
    // V3D-14 r14 (7.10): shrubs of open lowland grassland take L's row.
    const PlaceClass row_cls = kind == 2 && meadow_shrub(in, cls) ? PlaceClass::L : cls;
    const std::array<std::uint16_t, SPECIES_SLOTS>& com =
        stunted ? ALP_STUNTED_ROW : (kind == 2 ? COMMUNITY.shrubs : COMMUNITY.trees)[static_cast<std::size_t>(row_cls)];
    std::array<std::uint64_t, SPECIES_SLOTS> w{};
    std::uint64_t total = 0;
    for (std::size_t s = 0; s < w.size(); ++s) {
        if (com[s] != 0 && has_mesh(ctx.mask, static_cast<int>(s))) {
            w[s] = com[s];
            if (SPECIES[s].kind == kind) {
                w[s] *= static_cast<std::uint64_t>(KIND_FAVOUR);
            }
            total += w[s];
        }
    }
    if (total == 0) {
        // No slot of the community with a mesh: V3D-08's draw.
        p.slot = species_draw_at(kind, in, ctx.mask);
        if (p.slot >= 0) {
            p.variant = pick_variant(ctx, in, p.slot);
        }
    } else {
        const std::uint64_t region_key = mix64(ctx.seed ^ PROVINCE_KEY ^ static_cast<std::uint64_t>(region));
        const int fav = weighted_draw_u64(w, static_cast<std::uint32_t>(mix64(region_key ^ static_cast<std::uint64_t>(cls)) >> 32));
        w[static_cast<std::size_t>(fav)] *= static_cast<std::uint64_t>(PROVINCE_FAVOUR);
        const int dom = weighted_draw_u64(w, static_cast<std::uint32_t>(mix64(static_cast<std::uint64_t>(in.stand) ^ SPECIES_KEY) >> 32));
        w[static_cast<std::size_t>(dom)] *= static_cast<std::uint64_t>(STAND_DOMINANCE);
        p.slot = weighted_draw_u64(w, static_cast<std::uint32_t>(mix64(in.hash ^ SPECIES_KEY) >> 32));
        p.variant = pick_variant(ctx, in, p.slot);
    }
    if (p.slot < 0) {
        return p;
    }
    if (kind == 2) {
        // 7.4 row 3: shrubs thinned.
        if (c_eff > 0 && corruption_draw(in.hash, CORRUPT_SHRUB) >= static_cast<std::uint32_t>(corruption_shrub_keep(c_eff))) {
            p.drawn = false;
        }
        return p;
    }
    const int slot_kind = SPECIES[static_cast<std::size_t>(p.slot)].kind;
    if (slot_kind != 0 && slot_kind != 1) {
        p.natural_dead = stunted;
        return p;  // class X: dead trees and stumps of its own weights; the stunted row's dead
    }
    // 5.2: natural dead in L, W, M and H.
    if (cls == PlaceClass::L || cls == PlaceClass::W || cls == PlaceClass::M || cls == PlaceClass::H) {
        const std::uint64_t d = (static_cast<std::uint64_t>(static_cast<std::uint32_t>(mix64(in.hash ^ NATDEAD_KEY) >> 32)) * 1000u) >> 32;
        int dead = -1;
        if (d < static_cast<std::uint64_t>(NATURAL_DEAD_PM)) {
            dead = SLOT_NATURAL_DEAD;
        } else if (d < static_cast<std::uint64_t>(NATURAL_DEAD_PM + NATURAL_STUMP_PM)) {
            dead = SLOT_STUMP;
        }
        if (dead == SLOT_NATURAL_DEAD) {
            // As built: the dead tree of the living species where it has a mesh.
            const int own = dead_slot_of(p.slot);
            dead = own >= 0 && has_mesh(ctx.mask, own) ? own : dead;
        }
        if (dead >= 0 && has_mesh(ctx.mask, dead)) {
            p.slot = dead;
            p.variant = pick_variant(ctx, in, dead);
            p.natural_dead = true;
            return p;
        }
    }
    // 7.4 rows 1 and 2.
    if (c_eff > 0 && corruption_draw(in.hash, CORRUPT_DEAD) < static_cast<std::uint32_t>(corruption_dead_share(c_eff))) {
        const int dead = dead_model(c_eff, in.hash, ctx.mask, p.slot);
        if (dead >= 0) {
            p.slot = dead;
            p.variant = pick_variant(ctx, in, dead);
            p.corrupted = true;
        }
    }
    return p;
}

int dead_slot_of(int living) noexcept {
    switch (living) {
        case 0:
            return 24;
        case 16:
            return 25;
        case 17:
            return 26;
        case 3:
            return 27;
        case 18:
            return 28;
        default:
            return -1;
    }
}

bool varied_slot(int slot) noexcept {
    if (slot < 0 || slot >= SPECIES_SLOTS) {
        return false;
    }
    const int k = SPECIES[static_cast<std::size_t>(slot)].kind;
    return k == DEAD_KIND || k == STUMP_KIND || k == 4;
}

void instance_floats(const Instance& in, int slot, std::uint8_t tint_mode, float alpha, float* p, float foot_r) noexcept {
    const float s = static_cast<float>(in.scale_pm) / 1000.0f;
    float yaw = static_cast<float>(in.yaw1024) * (6.28318530717958647692f / 1024.0f);
    const float v = static_cast<float>(200 + static_cast<int>(in.tint) * 55 / 255) / 255.0f;
    std::array<float, 3> rgb = {v, tint_mode == 1 ? 0.45f * v : v, tint_mode == 1 ? 0.45f * v : v};
    // Basis = lean x yaw x diag(sx, sy, sz) x s (rows).
    float sx = s;
    float sy = s;
    float sz = s;
    float lean = 0.0f;
    float dir = 0.0f;
    if (varied_slot(slot)) {
        const std::uint64_t k = mix64(in.hash ^ DEAD_VARIATION_KEY);
        const auto field = [k](int shift, int bits) { return static_cast<int>((k >> shift) & ((1ull << bits) - 1)); };
        const auto span = [](int x10, int pm) { return 1.0f + static_cast<float>((x10 - 512) * 2 * pm) / (1023.0f * 1000.0f); };
        yaw += static_cast<float>(field(0, 10)) * (6.28318530717958647692f / 1024.0f);
        sx *= span(field(10, 10), DEAD_SCALE_PM);
        sy *= span(field(20, 10), DEAD_SCALE_PM);
        sz *= span(field(30, 10), DEAD_SCALE_PM);
        lean = static_cast<float>(field(40, 8)) / 255.0f * DEAD_LEAN_DEG * (3.14159265358979f / 180.0f);
        dir = static_cast<float>(field(48, 8)) / 256.0f * 6.28318530717958647692f;
        if (field(56, 1) != 0) {
            sx = -sx;  // mirrored
        }
        for (std::size_t c = 0; c < 3; ++c) {
            rgb[c] *= span(field(57 + static_cast<int>(c) * 2, 2) * 341, DEAD_TINT_PM);
        }
    }
    // Yaw about +Y (rows as instance_buffer), then the scale per column.
    const float c = std::cos(yaw);
    const float sn = std::sin(yaw);
    std::array<std::array<float, 3>, 3> m = {{{c * sx, 0.0f, sn * sz}, {0.0f, sy, 0.0f}, {-sn * sx, 0.0f, c * sz}}};
    if (lean > 0.0f) {
        // Rotation by `lean` about the horizontal axis (cos dir, 0, sin dir) (Rodrigues).
        const float ax = std::cos(dir);
        const float az = std::sin(dir);
        const float cl = std::cos(lean);
        const float sl = std::sin(lean);
        const float t = 1.0f - cl;
        const std::array<std::array<float, 3>, 3> r = {{{t * ax * ax + cl, -sl * az, t * ax * az},
                                                         {sl * az, cl, -sl * ax},
                                                         {t * ax * az, sl * ax, t * az * az + cl}}};
        std::array<std::array<float, 3>, 3> o{};
        for (std::size_t i = 0; i < 3; ++i) {
            for (std::size_t j = 0; j < 3; ++j) {
                o[i][j] = r[i][0] * m[0][j] + r[i][1] * m[1][j] + r[i][2] * m[2][j];
            }
        }
        m = o;
    }
    p[0] = m[0][0];
    p[1] = m[0][1];
    p[2] = m[0][2];
    p[3] = in.x;
    p[4] = m[1][0];
    p[5] = m[1][1];
    p[6] = m[1][2];
    p[7] = foot_r >= 0.0f ? in.drawn - foot_sink_r(foot_r * std::max(std::abs(sx), std::abs(sz)), in.slope) : in.y;
    p[8] = m[2][0];
    p[9] = m[2][1];
    p[10] = m[2][2];
    p[11] = in.z;
    p[12] = rgb[0];
    p[13] = rgb[1];
    p[14] = rgb[2];
    p[15] = alpha;
}

float settle_foot(const GroundField& field, const float* f, std::span<const std::array<float, 3>> foot0,
                  std::span<const std::array<float, 3>> foot1, float foot_radius, float drawn,
                  std::span<const std::array<float, 3>> ring, float lift) noexcept {
    float max_sink = foot_sink_r(foot_radius * std::hypot(f[0], f[8]), FOOT_SLOPE_MAX) + FOOT_CURVE_M;
    if (!ring.empty() && lift > 0.0f) {
        max_sink += lift * std::sqrt(f[1] * f[1] + f[5] * f[5] + f[9] * f[9]);
    }
    float need = 0.0f;
    for (const std::span<const std::array<float, 3>> foot : {foot0, foot1, ring}) {
        for (const auto& q : foot) {
            const float px = f[0] * q[0] + f[1] * q[1] + f[2] * q[2] + f[3];
            const float py = f[4] * q[0] + f[5] * q[1] + f[6] * q[2];
            const float pz = f[8] * q[0] + f[9] * q[1] + f[10] * q[2] + f[11];
            need = std::max(need, drawn + py - ground_drawn(field, px, pz));
        }
    }
    return drawn - std::min(need, max_sink);
}

float branch_burial(const GroundField& field, const float* f, float y, const BranchProfile& profile, bool quick) noexcept {
    if (profile.points.empty()) {
        return -std::numeric_limits<float>::infinity();
    }
    const float sv = std::sqrt(f[1] * f[1] + f[5] * f[5] + f[9] * f[9]);
    const float sh = std::hypot(f[0], f[8]);
    if (quick) {
        // The lowest branch's height above the instance's origin (the model's
        // lowest point is at y less its base, scaled).
        const float low_y = y + sv * (profile.base + profile.low);
        const float reach = sh * profile.reach;
        float top = -std::numeric_limits<float>::infinity();
        for (int d = 0; d < BRANCH_QUICK_DIRS; ++d) {
            // Directions from a fixed table (no trigonometry): the 8 compass points.
            static constexpr float DX[BRANCH_QUICK_DIRS] = {1.0f, 0.70710678f, 0.0f, -0.70710678f, -1.0f, -0.70710678f, 0.0f, 0.70710678f};
            static constexpr float DZ[BRANCH_QUICK_DIRS] = {0.0f, 0.70710678f, 1.0f, 0.70710678f, 0.0f, -0.70710678f, -1.0f, -0.70710678f};
            for (const float r : {0.5f * reach, reach}) {
                top = std::max(top, ground_drawn(field, f[3] + r * DX[d], f[11] + r * DZ[d]));
            }
        }
        // Between the samples the ground may bend up: half a metre of slack.
        if (top + 0.5f < low_y - BRANCH_TOUCH_M) {
            return top + 0.5f - low_y;
        }
    }
    float worst = -std::numeric_limits<float>::infinity();
    for (const auto& q : profile.points) {
        const float px = f[0] * q[0] + f[1] * q[1] + f[2] * q[2] + f[3];
        const float py = f[4] * q[0] + f[5] * q[1] + f[6] * q[2] + y;
        const float pz = f[8] * q[0] + f[9] * q[1] + f[10] * q[2] + f[11];
        worst = std::max(worst, ground_drawn(field, px, pz) - py);
    }
    return worst;
}

float stem_float(const GroundField& field, const float* f, float y, std::span<const std::array<float, 3>> stems) noexcept {
    float worst = -std::numeric_limits<float>::infinity();
    for (const auto& q : stems) {
        const float px = f[0] * q[0] + f[1] * q[1] + f[2] * q[2] + f[3];
        const float py = f[4] * q[0] + f[5] * q[1] + f[6] * q[2] + y;
        const float pz = f[8] * q[0] + f[9] * q[1] + f[10] * q[2] + f[11];
        worst = std::max(worst, py - ground_drawn(field, px, pz));
    }
    return worst;
}

int cap_group(int slot) noexcept {
    if (slot < 0 || slot >= SPECIES_SLOTS) {
        return -1;
    }
    switch (SPECIES[static_cast<std::size_t>(slot)].kind) {
        case 0:
            return 0;
        case 1:
            return 1;
        case DEAD_KIND:
        case STUMP_KIND:
            return 2;
        case 2:
            return 3;
        default:
            return -1;
    }
}

namespace {

struct SetCount {
    int slot = 0;
    int variant = 0;
    int group = 0;
    std::uint32_t count = 0;
    bool kept = false;
};

}  // namespace

TileCapStats tile_cap(std::span<SpeciesPick> tile) {
    TileCapStats st;
    std::vector<SetCount> sets;
    for (const SpeciesPick& p : tile) {
        const int g = p.drawn ? cap_group(p.slot) : -1;
        if (g < 0) {
            continue;
        }
        ++st.instances;
        auto it = std::find_if(sets.begin(), sets.end(), [&p](const SetCount& s) { return s.slot == p.slot && s.variant == p.variant; });
        if (it == sets.end()) {
            sets.push_back(SetCount{p.slot, p.variant, g, 1, false});
        } else {
            ++it->count;
        }
    }
    st.sets = static_cast<std::uint32_t>(sets.size());
    std::sort(sets.begin(), sets.end(), [](const SetCount& a, const SetCount& b) {
        if (a.count != b.count) {
            return a.count > b.count;
        }
        if (a.slot != b.slot) {
            return a.slot < b.slot;
        }
        return a.variant < b.variant;
    });
    int trees = 0;
    int shrubs = 0;
    bool dropped = false;
    for (SetCount& s : sets) {
        int& n = s.group == 3 ? shrubs : trees;
        const int cap = s.group == 3 ? TILE_SHRUB_SETS : TILE_TREE_SETS;
        s.kept = n < cap;
        n += s.kept ? 1 : 0;
        dropped = dropped || !s.kept;
    }
    if (!dropped) {
        return st;
    }
    for (SpeciesPick& p : tile) {
        const int g = p.drawn ? cap_group(p.slot) : -1;
        if (g < 0) {
            continue;
        }
        const auto own = std::find_if(sets.begin(), sets.end(), [&p](const SetCount& s) { return s.slot == p.slot && s.variant == p.variant; });
        if (own->kept) {
            continue;
        }
        // Ranked order: the first kept set of the same slot, else of the same group.
        auto to = std::find_if(sets.begin(), sets.end(), [&p](const SetCount& s) { return s.kept && s.slot == p.slot; });
        if (to == sets.end()) {
            to = std::find_if(sets.begin(), sets.end(), [g](const SetCount& s) { return s.kept && s.group == g; });
        }
        if (to == sets.end() && g <= 1) {
            // As built: a living tree set whose group has no kept set takes
            // the most numerous kept living tree set (D3 leaves the case
            // open; V3D-10: never a dead set, so no living tree is drawn
            // dead); with none it stays, over the cap. A dead set stays
            // dead, over the cap, so corrupted woods keep their dead trees.
            to = std::find_if(sets.begin(), sets.end(), [](const SetCount& s) { return s.kept && s.group <= 1; });
        }
        if (to == sets.end()) {
            continue;
        }
        p.slot = to->slot;
        p.variant = to->variant;
        ++st.remapped;
    }
    return st;
}

std::array<int, 2> instance_cell(const Layout& layout, const Instance& in) noexcept {
    const int n = layout.n;
    const double o = static_cast<double>(layout.origin);
    const int x = static_cast<int>(std::floor((static_cast<double>(in.x) - o) / 16.0 + 0.5));
    const int y = static_cast<int>(std::floor((static_cast<double>(in.z) - o) / 16.0 + 0.5));
    return {std::clamp(x, 0, n - 1), std::clamp(y, 0, n - 1)};
}

std::array<int, 2> instance_tile(const Layout& layout, const Instance& in) noexcept {
    const std::array<int, 2> c = instance_cell(layout, in);
    return {c[0] / TILE_CELLS, c[1] / TILE_CELLS};
}

SpeciesPick species_pick(const SpeciesWorld& world, const Candidate& c) {
    const Layout& layout = *world.veg->layout;
    const std::array<int, 2> cell = instance_cell(layout, c.instance);
    const std::size_t i = static_cast<std::size_t>(cell[1]) * static_cast<std::size_t>(layout.n) + static_cast<std::size_t>(cell[0]);
    const int coast = world.coast.empty() ? COAST_NONE : world.coast[i];
    const std::int64_t region = world.region.empty() ? 0 : world.region[i];
    const int c_eff = world.corruption.empty() ? 0 : corruption_c_eff(world.corruption[i], c.instance.stand);
    return species_draw_v9(c.kind, c.instance, place_class(c.instance, coast), region, world.ctx, c_eff);
}

bool TileCapTable::holds(int tx, int ty, int slot, int variant) const noexcept {
    if (tx < 0 || ty < 0 || tx >= tiles || ty >= tiles || kept_offsets.empty()) {
        return false;
    }
    const std::size_t t = static_cast<std::size_t>(ty) * static_cast<std::size_t>(tiles) + static_cast<std::size_t>(tx);
    for (std::uint32_t k = kept_offsets[t]; k < kept_offsets[t + 1]; ++k) {
        if (kept[k][0] == slot && kept[k][1] == variant) {
            return true;
        }
    }
    return false;
}

SpeciesPick TileCapTable::apply(int tx, int ty, SpeciesPick p) const noexcept {
    if (tx < 0 || ty < 0 || tx >= tiles || ty >= tiles || !p.drawn || cap_group(p.slot) < 0) {
        return p;
    }
    const std::size_t t = static_cast<std::size_t>(ty) * static_cast<std::size_t>(tiles) + static_cast<std::size_t>(tx);
    for (std::uint32_t k = offsets[t]; k < offsets[t + 1]; ++k) {
        const TileRemap& r = remaps[k];
        if (r.from_slot == p.slot && r.from_variant == p.variant) {
            p.slot = r.to_slot;
            p.variant = r.to_variant;
            break;
        }
    }
    return p;
}

TileCapTable build_tile_caps(const SpeciesWorld& world) {
    TileCapTable out;
    const Layout& layout = *world.veg->layout;
    const int n = layout.n;
    out.tiles = (n + TILE_CELLS - 1) / TILE_CELLS;
    const std::size_t tiles = static_cast<std::size_t>(out.tiles);
    out.offsets.assign(tiles * tiles + 1, 0);
    out.kept_offsets.assign(tiles * tiles + 1, 0);
    std::vector<std::vector<SpeciesPick>> row(tiles);
    for (int ty = 0; ty < out.tiles; ++ty) {
        for (auto& r : row) {
            r.clear();
        }
        const std::vector<Candidate> cands = place_candidates(*world.veg, 0, ty * TILE_CELLS, n, ty * TILE_CELLS + TILE_CELLS);
        for (const Candidate& c : cands) {
            if (c.kind > 2) {
                continue;
            }
            const std::array<int, 2> t = instance_tile(layout, c.instance);
            row[static_cast<std::size_t>(t[0])].push_back(species_pick(world, c));
        }
        for (std::size_t tx = 0; tx < tiles; ++tx) {
            std::vector<SpeciesPick>& picks = row[tx];
            const std::vector<SpeciesPick> before = picks;
            const TileCapStats st = tile_cap(picks);
            out.remapped += st.remapped;
            out.instances += st.instances;
            if (st.instances > 0) {
                out.sets_sum += st.sets;
                ++out.sets_tiles;
                out.sets_max = std::max(out.sets_max, st.sets);
            }
            const std::size_t t = static_cast<std::size_t>(ty) * tiles + tx;
            if (st.remapped > 0) {
                for (std::size_t k = 0; k < picks.size(); ++k) {
                    if (picks[k] == before[k]) {
                        continue;
                    }
                    const TileRemap r{static_cast<std::uint8_t>(before[k].slot), static_cast<std::uint8_t>(before[k].variant),
                                      static_cast<std::uint8_t>(picks[k].slot), static_cast<std::uint8_t>(picks[k].variant)};
                    const bool seen = std::any_of(out.remaps.begin() + static_cast<std::ptrdiff_t>(out.offsets[t]), out.remaps.end(),
                                                  [&r](const TileRemap& x) { return x.from_slot == r.from_slot && x.from_variant == r.from_variant; });
                    if (!seen) {
                        out.remaps.push_back(r);
                    }
                }
            }
            out.offsets[t + 1] = static_cast<std::uint32_t>(out.remaps.size());
            const std::size_t k0 = out.kept.size();
            for (const SpeciesPick& pk : picks) {
                if (!pk.drawn || cap_group(pk.slot) < 0) {
                    continue;
                }
                const std::array<std::uint8_t, 2> e{static_cast<std::uint8_t>(pk.slot), static_cast<std::uint8_t>(pk.variant)};
                if (std::find(out.kept.begin() + static_cast<std::ptrdiff_t>(k0), out.kept.end(), e) == out.kept.end()) {
                    out.kept.push_back(e);
                }
            }
            out.kept_offsets[t + 1] = static_cast<std::uint32_t>(out.kept.size());
        }
    }
    return out;
}

SpeciesPick species_pick_capped(const SpeciesWorld& world, const TileCapTable& caps, const Candidate& c) {
    const std::array<int, 2> t = instance_tile(*world.veg->layout, c.instance);
    return caps.apply(t[0], t[1], species_pick(world, c));
}

std::vector<StandSite> stand_sites(int n, std::uint64_t seed) {
    std::vector<StandSite> out;
    const std::uint64_t key = mix64(seed ^ STAND_KEY);
    const int blocks = (n + STAND_CELLS - 1) / STAND_CELLS;
    for (int j = 0; j < blocks; ++j) {
        for (int i = 0; i < blocks; ++i) {
            const std::uint64_t hs = mix64(key ^ ((static_cast<std::uint64_t>(static_cast<std::uint32_t>(i)) << 32) |
                                                  static_cast<std::uint64_t>(static_cast<std::uint32_t>(j))));
            const int sx = i * STAND_CELLS + static_cast<int>(hs % STAND_CELLS);
            const int sy = j * STAND_CELLS + static_cast<int>((hs >> 16) % STAND_CELLS);
            if (sx < n && sy < n) {
                out.push_back(StandSite{sx, sy, static_cast<std::uint32_t>(hs >> 32)});
            }
        }
    }
    return out;
}

std::optional<std::array<int, 2>> at_wood_site(const VegetationInputs& in, std::span<const std::uint16_t> coast, PlaceClass cls) {
    const Layout& layout = *in.layout;
    const int n = layout.n;
    std::vector<StandSite> sites = stand_sites(n, in.seed);
    const auto key = [n](const StandSite& s) {
        const std::int64_t dx = s.x - n / 2;
        const std::int64_t dy = s.y - n / 2;
        return std::make_pair(dx * dx + dy * dy, static_cast<std::int64_t>(s.y) * n + s.x);
    };
    std::sort(sites.begin(), sites.end(), [&key](const StandSite& a, const StandSite& b) { return key(a) < key(b); });
    const int reach = static_cast<int>(AT_WOOD_RADIUS_M / 16.0) + 2;
    for (const StandSite& s : sites) {
        const std::size_t i = static_cast<std::size_t>(s.y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(s.x);
        const InstancePlace pl = instance_place(in, s.x, s.y);
        Instance probe;
        probe.ground = in.cells->type[i];
        probe.elevation_dm = pl.elevation_dm;
        probe.north = pl.north;
        probe.steep = pl.steep;
        probe.river = pl.river;
        probe.poor = pl.poor;
        if (place_class(probe, coast.empty() ? COAST_NONE : coast[i]) != cls) {
            continue;
        }
        const Vec2 at = cell_to_world(layout, s.x, s.y);
        int trees = 0;
        for (const Candidate& c : place_candidates(in, s.x - reach, s.y - reach, s.x + reach + 1, s.y + reach + 1)) {
            if (c.kind > 1) {
                continue;
            }
            const double dx = static_cast<double>(c.instance.x) - static_cast<double>(at.x);
            const double dz = static_cast<double>(c.instance.z) - static_cast<double>(at.z);
            trees += dx * dx + dz * dz <= AT_WOOD_RADIUS_M * AT_WOOD_RADIUS_M ? 1 : 0;
        }
        if (trees >= AT_WOOD_MIN_TREES) {
            return std::array<int, 2>{s.x, s.y};
        }
    }
    return std::nullopt;
}

}  // namespace unmapped::terrain
