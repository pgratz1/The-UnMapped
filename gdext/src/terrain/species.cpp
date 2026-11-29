#include "terrain/species.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <set>
#include <system_error>
#include <utility>

#include <toml.hpp>

#include "terrain/boulders.hpp"
#include "terrain/near_cells.hpp"
#include "terrain/vegetation.hpp"
#include "worldgen/core/sha256.hpp"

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

}  // namespace

const std::array<SpeciesInfo, SPECIES_SLOTS> SPECIES = {{
    {0, 0, "broadleaf", "tree_small_02", "", false, 12.0f, 4, TREE_NEAR, 6000.0f, TREE_TRIS},
    {1, 0, "aspen", "wl_aspen", "tree_small_02", true, 14.0f, 4, TREE_NEAR, 6000.0f, TREE_TRIS},
    {2, 1, "spruce", "wl_spruce", "fir_tree_01", true, 18.0f, 4, TREE_NEAR, 6000.0f, TREE_TRIS},
    {3, 1, "pine", "pine_tree_01", "", false, 15.0f, 4, TREE_NEAR, 6000.0f, TREE_TRIS},
    {4, 1, "young spruce", "wl_small_spruce", "fir_sapling_medium", true, 4.0f, 4, TREE_NEAR, 6000.0f, TREE_TRIS},
    {5, 2, "shrub", "shrub_01", "shrub_02", false, 1.6f, 3, SHRUB_NEAR, 0.0f, SHRUB_TRIS},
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
}};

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

double species_box_top() noexcept {
    double top = 0.0;
    for (const SpeciesInfo& s : SPECIES) {
        if (s.kind == ROCK_KIND) {
            continue;
        }
        const VegetationKindInfo& k = VEGETATION_KINDS_INFO[static_cast<std::size_t>(s.kind)];
        top = std::max(top, static_cast<double>(s.height_m) * k.scale_max_pm / 1000.0 + 2.0);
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
    if (!r.keys_only(root, {"version", "budget_bytes", "licence_file", "licence_sha256", "asset", "substitution"}, "manifest") ||
        !r.integer(root, "version", version, "manifest") || !r.integer(root, "budget_bytes", budget, "manifest") ||
        !r.str(root, "licence_file", m.licence_file, "manifest") || !r.str(root, "licence_sha256", m.licence_sha256, "manifest")) {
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
            if (!r.keys_only(*t, {"name", "slot", "cover", "kind", "source", "page", "licence", "fetched", "height_m", "tris",
                                  "prep_version", "crown_rgb", "bark_rgb", "set", "statement", "statement_date",
                                  "statement_note", "textures", "source_file", "file", "texture_source"},
                             where) ||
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
            if (!cover.empty()) {
                if (cover.size() != 2 || cover[0] != 'c' || cover[1] < '0' || cover[1] > '5') {
                    r.fail(where + ": cover must be c0 to c5");
                    return std::nullopt;
                }
                a.cover = cover[1] - '0';
            }
            if ((a.slot < 0) == (a.cover < 0) || a.slot >= SPECIES_SLOTS) {
                r.fail(where + ": exactly one of slot (0 to 15) and cover");
                return std::nullopt;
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
    // 5.4: c0 and c1 48 and 12, c2 96 and 24, c3 8 and 4, c4 120 and 24, c5 80 and 16.
    static constexpr std::array<std::array<int, 2>, COVER_KINDS> B = {{{48, 12}, {48, 12}, {96, 24}, {8, 4}, {120, 24}, {80, 16}}};
    if (cover < 0 || cover >= COVER_KINDS || lod < 0 || lod > 1) {
        return 0;
    }
    return B[static_cast<std::size_t>(cover)][static_cast<std::size_t>(lod)];
}

std::string model_manifest_structure_problem(const ModelManifest& m) {
    if (m.version != 1) {
        return "manifest: version must be 1";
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
            if (a.source != WOODLAND_SOURCE || a.page != WOODLAND_PAGE) {
                return w + "source and page must name WOODLAND";
            }
            if (a.slot < 0 || !SPECIES[static_cast<std::size_t>(a.slot)].woodland) {
                return w + "a WOODLAND asset needs a WOODLAND slot";
            }
        } else if (a.licence == "CC0-1.0") {
            if (a.source != "Poly Haven" && a.source != "ambientCG") {
                return w + "source must be Poly Haven or ambientCG";
            }
            if (!a.set.empty() || !a.statement.empty()) {
                return w + "WOODLAND fields on a CC0 asset";
            }
        } else {
            return w + "licence must be CC0-1.0 or author-statement";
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
        std::vector<std::uint8_t> bytes;
        if (!read_file(root / m.licence_file, bytes)) {
            return m.licence_file + ": missing";
        }
        if (worldgen::sha256_hex(bytes) != m.licence_sha256) {
            return m.licence_file + ": SHA-256 differs from the manifest";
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
        const double r = TO_LIN[rgb[i]];
        const double g = TO_LIN[rgb[i + 1]];
        const double b = TO_LIN[rgb[i + 2]];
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

}  // namespace unmapped::terrain
