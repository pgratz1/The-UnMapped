// Spec V3D-14 part 3 (r11, section 7): the core of the wind and the low mist.

#include "terrain/wind.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>

#include "terrain/atmosphere.hpp"
#include "terrain/species.hpp"
#include "terrain/terrain_data.hpp"
#include "terrain/vegetation.hpp"
#include "terrain/water.hpp"

namespace unmapped::terrain {

namespace {

constexpr double TAU_D = 6.28318530717958647692;
constexpr std::array<const char*, 8> DIR_NAMES = {"E", "SE", "S", "SW", "W", "NW", "N", "NE"};

double smooth(double e0, double e1, double x) noexcept {
    const double t = std::clamp((x - e0) / (e1 - e0), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

// Linear between (x0, y0) and (x1, y1), truncating toward zero; x0 < x1.
int lerp_pm(std::int64_t x, std::int64_t x0, std::int64_t y0, std::int64_t x1, std::int64_t y1) noexcept {
    if (x <= x0) {
        return static_cast<int>(y0);
    }
    if (x >= x1) {
        return static_cast<int>(y1);
    }
    return static_cast<int>(y0 + (y1 - y0) * (x - x0) / (x1 - x0));
}

std::string fixed2(int pm) {
    // pm / 1000 as a two-decimal fraction, truncated (as corruption_fraction).
    const int v = std::clamp(pm, 0, 1000) / 10;
    char buf[16];
    std::snprintf(buf, sizeof buf, "%d.%02d", v / 100, v % 100);
    return buf;
}

std::string num(double v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.6f", v);
    return buf;
}

}  // namespace

// --- 7.1 -------------------------------------------------------------------------------------

WindDirection wind_direction(std::optional<std::int64_t> code) noexcept {
    WindDirection d;
    if (code && *code >= 0 && *code <= 7) {
        d.code = static_cast<int>(*code);
        d.assumed = false;
    }
    const auto c = static_cast<std::size_t>(d.code);
    const double dx = W_D8_DX[c];
    const double dz = W_D8_DY[c];
    const double l = std::sqrt(dx * dx + dz * dz);
    d.x = dx / l;
    d.z = dz / l;
    return d;
}

const char* wind_direction_name(int code) noexcept { return DIR_NAMES[static_cast<std::size_t>(code & 7)]; }

int wind_strength_pm(const MoodValues& w_prime, int base_pm, std::optional<int> fixed) noexcept {
    if (fixed) {
        return std::clamp(*fixed, 0, 1000);
    }
    std::int64_t sum = 0;
    for (std::size_t m = 0; m < MOOD_COUNT; ++m) {
        sum += static_cast<std::int64_t>(w_prime[m]) * MOOD_TARGETS[m].wind;
    }
    return static_cast<int>(std::clamp<std::int64_t>(base_pm + sum / 1000, 0, 1000));
}

// --- 7.2 -------------------------------------------------------------------------------------

SwayClass cover_sway_class(int kind) noexcept {
    switch (kind) {
        case 0:
        case 1:
        case 7:
        case 10:
        case 11:
            return SwayClass::grass;
        case 2:
        case 6:
        case 8:
        case 9:
            return SwayClass::herb;
        default:
            return SwayClass::still;
    }
}

SwayClass model_sway_class(int species_kind) noexcept {
    switch (species_kind) {
        case 0:
        case 1:
            return SwayClass::tree;
        case 2:
            return SwayClass::shrub;
        case DEAD_KIND:
            return SwayClass::dead;
        default:
            return SwayClass::still;
    }
}

SwayLook sway_look(SwayClass c, bool leaf) noexcept {
    switch (c) {
        // r13 (Paul's run, 2026-12-17: grass "a bit slower but bend more",
        // leaves "barely visible as moving"): cover at 0.6 x the frequency and
        // 2 x the bend (r12: 0.14 and 0.08 m at 1.3 Hz); the leaves' flutter
        // 8 x on trees and about 7 x on shrubs at FLUTTER_HZ (r12: 0.02 and
        // 0.015 m at 1.8 Hz); trunks and boughs as before.
        case SwayClass::grass:
            return {0.28, 0.0, 0.78, 0.0};
        case SwayClass::herb:
            return {0.16, 0.0, 0.78, 0.0};
        case SwayClass::tree:
            return {0.015, 0.25, 0.35, leaf ? 0.16 : 0.0};
        case SwayClass::shrub:
            return {0.04, 0.0, 0.6, leaf ? 0.10 : 0.0};
        case SwayClass::dead:
            return {0.006, 0.25, 0.35, 0.0};
        // r14 (7.10): a stiff conifer bends as one from its foot (h0 0, the
        // offset growing with the square of the height), its needles rigid
        // with the stem (no flutter, the phase of the origin), two thirds of
        // a broadleaf's bough per metre at 0.7 x its frequency; a conifer
        // shrub (dwarf pine, juniper) half a broadleaf shrub's.
        case SwayClass::conifer:
            return {0.010, 0.0, 0.25, 0.0, 1.0};
        case SwayClass::conifer_shrub:
            return {0.020, 0.0, 0.40, 0.0, 1.0};
        case SwayClass::still:
            break;
    }
    return {};
}

SwayKind slot_sway_kind(int slot) noexcept {
    if (slot < 0 || slot >= SPECIES_SLOTS) {
        return SwayKind::still;
    }
    switch (slot) {
        case 2:   // spruce
        case 3:   // pine
        case 4:   // young spruce
        case 6:   // juniper
        case 13:  // small pine
        case 14:  // dwarf pine
        case 18:  // fir
            return SwayKind::stiff_conifer;
        case 1:   // aspen
        case 17:  // silver birch
            return SwayKind::dangly_broadleaf;
        default:
            break;
    }
    switch (SPECIES[static_cast<std::size_t>(slot)].kind) {
        case 0:
        case 1:
        case 2:
            return SwayKind::broadleaf;
        case DEAD_KIND:
            return SwayKind::dead;
        default:
            return SwayKind::still;
    }
}

const char* sway_kind_name(SwayKind k) noexcept {
    switch (k) {
        case SwayKind::stiff_conifer:
            return "stiff conifer";
        case SwayKind::dangly_broadleaf:
            return "dangly broadleaf";
        case SwayKind::broadleaf:
            return "broadleaf";
        case SwayKind::dead:
            return "dead";
        case SwayKind::still:
            break;
    }
    return "still";
}

SwayClass slot_sway_class(int slot) noexcept {
    const SwayKind k = slot_sway_kind(slot);
    const bool shrub = slot >= 0 && slot < SPECIES_SLOTS && SPECIES[static_cast<std::size_t>(slot)].kind == 2;
    switch (k) {
        case SwayKind::stiff_conifer:
            return shrub ? SwayClass::conifer_shrub : SwayClass::conifer;
        case SwayKind::dangly_broadleaf:
        case SwayKind::broadleaf:
            return shrub ? SwayClass::shrub : SwayClass::tree;
        case SwayKind::dead:
            return SwayClass::dead;
        case SwayKind::still:
            break;
    }
    return SwayClass::still;
}

double impostor_reach_unit(int slot) noexcept {
    if (slot < 0 || slot >= SPECIES_SLOTS || SPECIES[static_cast<std::size_t>(slot)].lods < 3) {
        return 0.0;
    }
    const double in = static_cast<double>(lod_switch(slot, 2)[0]);
    return in * (1.0 - 0.5 * static_cast<double>(LOD_SPREAD)) * (1.0 - static_cast<double>(LOD_SOFT));
}

double sway_reach(double radius_m, double r_imp) noexcept { return std::max(0.0, std::min(radius_m, r_imp)); }

// --- 7.3 mirror ------------------------------------------------------------------------------

double sway_fade(double dist, double reach) noexcept {
    if (reach <= 0.0) {
        return 0.0;
    }
    return 1.0 - smooth(std::max(reach - SWAY_FADE_M, 0.0), reach, dist);
}

double sway_gust(double x, double t) noexcept { return 0.75 + 0.25 * std::sin(TAU_D * (0.11 * t - x / 37.0)); }

std::array<double, 3> sway_offset(const SwayInput& in) noexcept {
    std::array<double, 3> d{0.0, 0.0, 0.0};
    const double dist = std::sqrt((in.o[0] - in.head[0]) * (in.o[0] - in.head[0]) + (in.o[1] - in.head[1]) * (in.o[1] - in.head[1]) +
                                  (in.o[2] - in.head[2]) * (in.o[2] - in.head[2]));
    const double fade = sway_fade(dist, in.reach);
    const double ws = in.strength * (in.shadow ? (in.shadows_sway ? 1.0 : 0.0) : 1.0);
    if (!(fade > 0.0 && ws > 0.0)) {
        return d;
    }
    const double h0 = in.look.h0;
    const double h = std::clamp((in.local_y / in.height - h0) / (1.0 - h0), 0.0, 1.0);
    // r14: a rigid plant takes its phase and gust at its origin.
    const std::array<double, 3>& q = in.look.rigid > 0.5 ? in.o : in.p;
    const double x = q[0] * in.dir[0] + q[2] * in.dir[1];
    const double g = sway_gust(x, in.t);
    const double b = 0.35 + 0.65 * std::sin(TAU_D * (in.look.freq * in.t - x / 8.0 + 0.5 * in.u));
    const double c = 0.30 * std::sin(TAU_D * (1.7 * in.look.freq * in.t + in.u));
    const double a = in.model ? in.look.amp * in.h_world : in.look.amp;
    const double w = ws * a * g * fade * h * h;
    d[0] = in.dir[0] * (w * b) - in.dir[1] * (w * c);
    d[2] = in.dir[1] * (w * b) + in.dir[0] * (w * c);
    if (in.look.flutter > 0.0) {
        d[1] += ws * in.look.flutter * fade * std::clamp(in.local_y / in.height, 0.0, 1.0) *
                std::sin(TAU_D * (FLUTTER_HZ * in.t + in.p[0] * 0.9 + in.p[1] * 0.6 + in.p[2] * 1.3));
    }
    return d;
}

std::string sway_glsl_declarations(SwayTarget target) {
    // unmapped_camera and unmapped_impostor_scale come with the LOD block's
    // declarations (lod_fade_glsl), which every swaying shader holds.
    std::string s =
        "global uniform vec2 unmapped_wind_dir;\n"
        "global uniform float unmapped_wind_strength;\n"
        "global uniform float unmapped_wind_radius;\n"
        "global uniform float unmapped_wind_shadows;\n"
        "global uniform float unmapped_wind_time;\n"
        "uniform float sway_amp = 0.0;\n"
        "uniform float sway_h0 = 0.0;\n"
        "uniform float sway_freq = 1.0;\n"
        "uniform float sway_height = 1.0;\n"
        "uniform float sway_reach = 0.0;\n";
    if (target != SwayTarget::cover) {
        s += "uniform float sway_rigid = 0.0;\n";  // r14 (7.10): 1 for stiff conifers
    }
    if (target == SwayTarget::leaf) {
        s += "uniform float leaf_flutter = 0.0;\n";
    }
    return s;
}

std::string sway_glsl_block(SwayTarget target) {
    // V3D-14 7.3. The fade reads the head centre (unmapped_camera: the same
    // for both eyes and in the shadow pass); the directional splits are the
    // only orthographic pass (W100).
    const bool cover = target == SwayTarget::cover;
    std::string s =
        "\t{\n"
        "\t\tmat3 sb = mat3(MODEL_MATRIX);\n"
        "\t\tvec3 so = MODEL_MATRIX[3].xyz;\n"
        "\t\tvec3 sp = so + sb * VERTEX;\n"
        "\t\tbool sshadow = PROJECTION_MATRIX[3][3] > 0.5;\n";
    s += cover ? "\t\tfloat sr = min(unmapped_wind_radius, cover_end);\n"
               : "\t\tfloat sr = min(unmapped_wind_radius, sway_reach * unmapped_impostor_scale);\n";
    s +=
        "\t\tfloat sfade = sr > 0.0 ? 1.0 - smoothstep(max(sr - 9.0, 0.0), sr, distance(so, unmapped_camera)) : 0.0;\n"
        "\t\tfloat sws = unmapped_wind_strength * (sshadow ? unmapped_wind_shadows : 1.0);\n"
        "\t\tif (sfade > 0.0 && sws > 0.0) {\n";
    if (cover) {
        s +=
            "\t\t\tfloat sh = hfrac;\n"
            "\t\t\tfloat su = fract(INSTANCE_CUSTOM.y * 41.7);\n"
            "\t\t\tfloat sa = sway_amp;\n";
    } else {
        s +=
            "\t\t\tfloat sh = clamp((VERTEX.y / sway_height - sway_h0) / (1.0 - sway_h0), 0.0, 1.0);\n"
            "\t\t\tuint shx = uint(int(floor(so.x * 2.0)) + 262144) * 2654435761u;\n"
            "\t\t\tshx ^= uint(int(floor(so.z * 2.0)) + 262144) * 2246822519u;\n"
            "\t\t\tshx ^= shx >> 15u;\n"
            "\t\t\tshx *= 739982445u;\n"
            "\t\t\tshx ^= shx >> 12u;\n"
            "\t\t\tfloat su = float(shx & 65535u) / 65535.0;\n"
            "\t\t\tfloat sa = sway_amp * sway_height * length(MODEL_MATRIX[1].xyz);\n";
    }
    // r14 (7.10): models take the phase at mix(vertex, origin, sway_rigid).
    s += cover ? "\t\t\tfloat sx = dot(sp.xz, unmapped_wind_dir);\n" : "\t\t\tfloat sx = dot(mix(sp.xz, so.xz, sway_rigid), unmapped_wind_dir);\n";
    s +=
        "\t\t\tfloat st = unmapped_wind_time;\n"
        "\t\t\tfloat sg = 0.75 + 0.25 * sin(TAU * (0.11 * st - sx / 37.0));\n"
        "\t\t\tfloat sbw = 0.35 + 0.65 * sin(TAU * (sway_freq * st - sx / 8.0 + 0.5 * su));\n"
        "\t\t\tfloat sc = 0.30 * sin(TAU * (1.7 * sway_freq * st + su));\n"
        "\t\t\tfloat sw = sws * sa * sg * sfade * sh * sh;\n"
        "\t\t\tvec3 sd = vec3(unmapped_wind_dir.x, 0.0, unmapped_wind_dir.y) * (sw * sbw) + vec3(-unmapped_wind_dir.y, 0.0, unmapped_wind_dir.x) * (sw * sc);\n";
    if (target == SwayTarget::leaf) {
        s += "\t\t\tsd.y += sws * leaf_flutter * sfade * clamp(VERTEX.y / sway_height, 0.0, 1.0) * sin(TAU * (" + num(FLUTTER_HZ) + " * st + dot(sp, vec3(0.9, 0.6, 1.3))));\n";
    }
    s += cover ? "\t\t\tVERTEX += transpose(sb) * sd / dot(sb[0], sb[0]);\n" : "\t\t\tVERTEX += inverse(sb) * sd;\n";
    s += "\t\t}\n\t}\n";
    return s;
}

// --- 7.5 -------------------------------------------------------------------------------------

int mist_bog(int i_mist, bool masked) noexcept { return masked ? 0 : std::clamp(i_mist, 0, 1000); }

int mist_evil(int i_corrupt, bool masked) noexcept { return masked ? 0 : std::clamp(2 * (i_corrupt - 250), 0, 1000); }

int mist_water(int points) noexcept { return 1000 * std::clamp(points, 0, 9) / 9; }

MistTime mist_time(std::int64_t e) noexcept {
    MistTime f;
    f.bog = lerp_pm(e, 600, 1000, 1400, 600);
    f.evil = 1000;
    if (e <= -600) {
        f.water = lerp_pm(e, -1200, 0, -600, 1000);
    } else if (e <= 600) {
        f.water = 1000;
    } else {
        f.water = lerp_pm(e, 600, 1000, 1400, 0);
    }
    return f;
}

std::int64_t elevation_cd(double degrees) noexcept { return static_cast<std::int64_t>(degrees * 100.0); }

MistWeight mist_weight(const MistCell& c, const MistTime& f, int weather_pm) noexcept {
    const std::array<std::int64_t, 3> v = {static_cast<std::int64_t>(c.bog) * f.bog, static_cast<std::int64_t>(c.evil) * f.evil,
                                           static_cast<std::int64_t>(c.water) * f.water};
    std::size_t best = 0;
    for (std::size_t i = 1; i < 3; ++i) {
        if (v[i] > v[best]) {
            best = i;
        }
    }
    MistWeight w;
    std::int64_t m = v[best] / 1000;
    m = m * (1000 - std::clamp(c.fairy, 0, 1000)) / 1000;
    m = m * std::clamp(weather_pm, 0, 1000) / 1000;
    w.m = static_cast<int>(m);
    w.source = w.m > 0 ? static_cast<MistSource>(best + 1) : MistSource::none;
    return w;
}

const MistCell* MistWindow::at(int x, int y) const noexcept {
    if (!valid() || x < 0 || y < 0 || x >= n || y >= n) {
        return nullptr;
    }
    const int i = x - x0();
    const int j = y - y0();
    if (i < 0 || j < 0 || i >= MIST_WINDOW || j >= MIST_WINDOW) {
        return nullptr;
    }
    return &cells[static_cast<std::size_t>(j) * MIST_WINDOW + static_cast<std::size_t>(i)];
}

bool mist_window_stale(const MistWindow& w, int head_x, int head_y) noexcept {
    return !w.valid() || std::abs(head_x - w.cx) > MIST_REBUILD_CELLS || std::abs(head_y - w.cy) > MIST_REBUILD_CELLS;
}

std::optional<float> level_water_at(const WaterModel& water, const GroundField& ground, float x, float z) {
    if (water.grid.v <= 1) {
        return std::nullopt;
    }
    const float s = static_cast<float>(water.grid.s_mm) / 1000.0f;
    const float half = static_cast<float>(water.grid.v / 2);
    const float top = static_cast<float>(water.grid.v - 1);
    const int i = static_cast<int>(std::lround(std::clamp(x / s + half, 0.0f, top)));
    const int j = static_cast<int>(std::lround(std::clamp(z / s + half, 0.0f, top)));
    if (water.lake_of_vertex(i, j) < 0 && !water.pool_at_vertex(i, j)) {
        return std::nullopt;
    }
    const std::optional<float> level = water.water_level(ground, x, z);
    if (!level || *level <= ground_drawn(ground, x, z)) {
        return std::nullopt;
    }
    return level;
}

int level_water_points(const WaterModel& water, const GroundField& ground, float cx, float cz) {
    int count = 0;
    for (int dz = -1; dz <= 1; ++dz) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (level_water_at(water, ground, cx + 8.0f * static_cast<float>(dx), cz + 8.0f * static_cast<float>(dz))) {
                ++count;
            }
        }
    }
    return count;
}

MistWindow build_mist_window(const MistSourceData& src, int cx, int cy) {
    MistWindow w;
    w.cx = cx;
    w.cy = cy;
    w.n = src.field != nullptr ? src.field->n : 0;
    w.cells.assign(static_cast<std::size_t>(MIST_WINDOW) * MIST_WINDOW, MistCell{});
    if (src.field == nullptr || w.n <= 0) {
        return w;
    }
    const bool bog_masked = (src.moods_off & (1u << mi(Mood::mist))) != 0;
    const bool evil_masked = (src.moods_off & (1u << mi(Mood::corrupt))) != 0;
    const bool fairy_masked = (src.moods_off & (1u << mi(Mood::fairy_standin))) != 0;
    for (int j = 0; j < MIST_WINDOW; ++j) {
        const int y = w.y0() + j;
        if (y < 0 || y >= w.n) {
            continue;
        }
        for (int i = 0; i < MIST_WINDOW; ++i) {
            const int x = w.x0() + i;
            if (x < 0 || x >= w.n) {
                continue;
            }
            MistCell& c = w.cells[static_cast<std::size_t>(j) * MIST_WINDOW + static_cast<std::size_t>(i)];
            const MoodValues ind = mood_indicators(*src.field, x, y);
            c.bog = mist_bog(ind[mi(Mood::mist)], bog_masked);
            c.evil = mist_evil(ind[mi(Mood::corrupt)], evil_masked);
            c.fairy = fairy_masked ? 0 : ind[mi(Mood::fairy_standin)];
            const float X = src.origin + 16.0f * static_cast<float>(x);
            const float Z = src.origin + 16.0f * static_cast<float>(y);
            if (src.ground != nullptr) {
                c.floor = ground_drawn(*src.ground, X, Z);
                if (src.water != nullptr) {
                    c.water = mist_water(level_water_points(*src.water, *src.ground, X, Z));
                    if (c.water > 0) {
                        if (const std::optional<float> lv = level_water_at(*src.water, *src.ground, X, Z)) {
                            c.floor = std::max(c.floor, *lv);
                        }
                    }
                }
            }
        }
    }
    return w;
}

MistWeight mist_head(const MistWindow& w, std::int64_t x_mm, std::int64_t z_mm, const MistTime& f, int weather_pm) noexcept {
    MistWeight out;
    if (!w.valid() || w.n < 2) {
        return out;
    }
    const MoodCell mc = mood_cell(x_mm, z_mm, w.n);
    constexpr std::int64_t S = 16000;
    const std::array<std::array<int, 2>, 4> corner = {{{mc.i0, mc.j0}, {mc.i0 + 1, mc.j0}, {mc.i0, mc.j0 + 1}, {mc.i0 + 1, mc.j0 + 1}}};
    const std::array<std::int64_t, 4> k = {(S - mc.fx) * (S - mc.fz), mc.fx * (S - mc.fz), (S - mc.fx) * mc.fz, mc.fx * mc.fz};
    std::int64_t m = 0;
    std::array<std::int64_t, 3> ch{0, 0, 0};
    for (std::size_t q = 0; q < 4; ++q) {
        const MistCell* c = w.at(corner[q][0], corner[q][1]);
        if (c == nullptr) {
            continue;
        }
        const MistWeight cw = mist_weight(*c, f, weather_pm);
        m += cw.m * k[q];
        const std::int64_t clear = static_cast<std::int64_t>(1000 - std::clamp(c->fairy, 0, 1000)) * std::clamp(weather_pm, 0, 1000);
        ch[0] += static_cast<std::int64_t>(c->bog) * f.bog / 1000 * clear / 1000 * k[q] / 1000;
        ch[1] += static_cast<std::int64_t>(c->evil) * f.evil / 1000 * clear / 1000 * k[q] / 1000;
        ch[2] += static_cast<std::int64_t>(c->water) * f.water / 1000 * clear / 1000 * k[q] / 1000;
    }
    out.m = static_cast<int>(m / (S * S));
    std::size_t best = 0;
    for (std::size_t i = 1; i < 3; ++i) {
        if (ch[i] > ch[best]) {
            best = i;
        }
    }
    out.source = out.m > 0 ? static_cast<MistSource>(best + 1) : MistSource::none;
    return out;
}

int mist_near(const MistWindow& w, int hx, int hy, const MistTime& f, int weather_pm) noexcept {
    int best = 0;
    for (int dy = -MIST_NEAR_CELLS; dy <= MIST_NEAR_CELLS; ++dy) {
        for (int dx = -MIST_NEAR_CELLS; dx <= MIST_NEAR_CELLS; ++dx) {
            if (const MistCell* c = w.at(hx + dx, hy + dy)) {
                best = std::max(best, mist_weight(*c, f, weather_pm).m);
            }
        }
    }
    return best;
}

bool mist_clear(const MistWindow& w, int hx, int hy, const MistTime& f, int weather_pm) noexcept {
    const std::int64_t wpm = std::clamp(weather_pm, 0, 1000);
    for (int dy = -MIST_CLEAR_CELLS; dy <= MIST_CLEAR_CELLS; ++dy) {
        for (int dx = -MIST_CLEAR_CELLS; dx <= MIST_CLEAR_CELLS; ++dx) {
            const MistCell* c = w.at(hx + dx, hy + dy);
            if (c == nullptr) {
                continue;
            }
            const std::int64_t v = std::max({static_cast<std::int64_t>(std::max(c->bog, 0)) * std::max(f.bog, 0),
                                             static_cast<std::int64_t>(std::max(c->evil, 0)) * std::max(f.evil, 0),
                                             static_cast<std::int64_t>(std::max(c->water, 0)) * std::max(f.water, 0)});
            if (v * (1000 - std::clamp(c->fairy, 0, 1000)) * wpm > MIST_CLEAR_LIMIT) {
                return false;
            }
        }
    }
    return true;
}

std::optional<double> mist_ceiling(const MistWindow& w, int hx, int hy) noexcept {
    std::optional<double> top;
    for (int dy = -MIST_NEAR_CELLS; dy <= MIST_NEAR_CELLS; ++dy) {
        for (int dx = -MIST_NEAR_CELLS; dx <= MIST_NEAR_CELLS; ++dx) {
            if (const MistCell* c = w.at(hx + dx, hy + dy)) {
                top = std::max(top.value_or(-1.0e9), static_cast<double>(c->floor));
            }
        }
    }
    if (top) {
        *top += MIST_CEILING_TOPS * MIST_TOP_M;
    }
    return top;
}

std::vector<float> mist_texels(const MistWindow& w, double base_y) {
    std::vector<float> out(static_cast<std::size_t>(MIST_WINDOW) * MIST_WINDOW * 4, 0.0f);
    for (std::size_t i = 0; i < w.cells.size() && i * 4 + 3 < out.size(); ++i) {
        const MistCell& c = w.cells[i];
        const double clear = static_cast<double>(1000 - std::clamp(c.fairy, 0, 1000)) / 1000.0;
        out[i * 4 + 0] = static_cast<float>(c.bog / 1000.0 * clear);
        out[i * 4 + 1] = static_cast<float>(c.evil / 1000.0 * clear);
        out[i * 4 + 2] = static_cast<float>(c.water / 1000.0 * clear);
        out[i * 4 + 3] = static_cast<float>(static_cast<double>(c.floor) - base_y);
    }
    return out;
}

std::vector<std::uint8_t> mist_noise_bytes() {
    std::vector<std::uint8_t> out(static_cast<std::size_t>(MIST_NOISE_SIZE) * MIST_NOISE_SIZE * 2);
    for (std::uint64_t y = 0; y < static_cast<std::uint64_t>(MIST_NOISE_SIZE); ++y) {
        for (std::uint64_t x = 0; x < static_cast<std::uint64_t>(MIST_NOISE_SIZE); ++x) {
            const std::uint64_t h = mix64(MIST_NOISE_KEY ^ (y << 32 | x));
            const std::size_t i = static_cast<std::size_t>(y * MIST_NOISE_SIZE + x) * 2;
            out[i] = static_cast<std::uint8_t>(h >> 56);
            out[i + 1] = static_cast<std::uint8_t>((h >> 48) & 0xFFu);
        }
    }
    return out;
}

std::string low_fog_mist_shader_code(bool mist) {
    std::string code = low_fog_shader_code();
    if (!mist) {
        return code;
    }
    // 7.5: the march. Uniforms after the layer's; the march before
    // fragment(); the layer's optical depth kept as tl; the colour mixed by
    // optical depth, the alpha from the sum.
    const std::string uniforms =
        "global uniform float unmapped_wind_time;\n"
        "uniform bool mist_on = false;\n"
        "uniform sampler2D mist_tex : filter_linear, repeat_disable;\n"
        "uniform sampler2D mist_noise : filter_linear, repeat_enable;\n"
        "uniform vec3 mist_rect = vec3(0.0, 0.0, 1.0);\n"
        "uniform float mist_base_y = 0.0;\n"
        "uniform float mist_ceiling = -100000.0;\n"
        "uniform vec3 mist_time = vec3(1.0, 1.0, 0.0);\n"
        "uniform float mist_weather = 1.0;\n"
        "uniform float mist_speed = 0.5;\n"
        "uniform vec2 mist_dir = vec2(0.0, -1.0);\n"
        "uniform vec2 mist_off = vec2(0.0);\n"
        "uniform vec2 mist_off_w = vec2(0.0);\n"
        "uniform vec3 mist_colour : source_color = vec3(0.6);\n"
        "uniform float mist_top = " + num(MIST_TOP_M) + ";\n"
        "uniform float mist_density = " + num(MIST_DENSITY) + ";\n"
        "uniform float mist_range = " + num(MIST_RANGE_M) + ";\n"
        "uniform vec4 mist_slice = vec4(" + num(MIST_FINE_M) + ", " + num(MIST_COARSE_M) + ", " + num(MIST_SPLIT_M) + ", " + num(MIST_SLICE_Y_M) + ");\n"
        "uniform vec4 mist_blend = vec4(" + std::to_string(MIST_SLICE_Y_CAP) + ".0, " + num(MIST_XZ_BLEND) + ", " + num(MIST_Y_FROM) + ", " + num(MIST_Y_FULL) + ");\n"
        "uniform vec3 mist_scale = vec3(" + num(MIST_PATCH_M) + ", " + num(MIST_DETAIL_M) + ", " + num(MIST_WARP_M) + ");\n"
        "uniform vec3 mist_gate = vec3(" + num(MIST_GATE_LOW) + ", " + num(MIST_GATE_HIGH) + ", " + num(MIST_GATE_SLOPE) + ");\n";
    const std::string anchor_u = "uniform float sky_haze_top = 0.4;\n";
    code.insert(code.find(anchor_u) + anchor_u.size(), uniforms);
    const std::string march = "const int MIST_XZ_MAX = " + std::to_string(MIST_XZ_MAX) + ";\nconst int MIST_Y_MAX = " + std::to_string(MIST_Y_MAX) + ";\n" + R"(
// V3D-14 7.5: wisps of low mist, marched along the eye's ray below the
// ceiling. The noise is value noise of 64 x 64 keyed texels, one texel per
// mist_scale metres (x: the patches, y: the detail, z: the swirl's warp);
// patches drift downwind at mist_speed and churn as the warp drifts slower
// and sideways. The layer's own density is subtracted, so the two together
// are max(layer, mist) along the ray.
// r16 (7.11): the column profile's integral from below (the smoothstep's
// integral is w (t^3 - t^4 / 2)), so an interval takes the exact mean of the
// profile over the heights it spans: the slab's floor and top no longer fall
// between samples.
float mist_ssi(float h, float e0, float e1) {
	float w = e1 - e0;
	float t = clamp((h - e0) / w, 0.0, 1.0);
	return w * t * t * t * (1.0 - 0.5 * t) + max(h - e1, 0.0);
}
float mist_column_mean(float h0, float h1, float thick) {
	float dh = h1 - h0;
	if (abs(dh) < 1e-3) {
		float h = 0.5 * (h0 + h1);
		return max(0.0, smoothstep(-0.5, 0.4, h) - smoothstep(0.35 * thick, thick, h));
	}
	float i1 = mist_ssi(h1, -0.5, 0.4) - mist_ssi(h1, 0.35 * thick, thick);
	float i0 = mist_ssi(h0, -0.5, 0.4) - mist_ssi(h0, 0.35 * thick, thick);
	return max(0.0, (i1 - i0) / dh);
}

// One interval of the ray, [lo, hi], with its place weight and noise taken
// at distance sh (a point on a world-fixed half-plane): its optical depth.
float mist_seg(vec3 eye, vec3 dir, float sh, float lo, float hi) {
	float t = unmapped_wind_time;
	float nsz = 64.0;
	vec3 p = eye + dir * sh;
	vec2 uv = (p.xz - mist_rect.xy) * mist_rect.z;
	if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) {
		return 0.0;  // r13: off the window (a stale one after a jump): no mist, not its edge's
	}
	vec4 c = textureLod(mist_tex, uv, 0.0);
	float m = max(max(c.r * mist_time.x, c.g * mist_time.y), c.b * mist_time.z) * mist_weather;
	float fl = mist_base_y + c.a;
	float h0 = eye.y + dir.y * lo - fl;
	float h1 = eye.y + dir.y * hi - fl;
	if (m <= 0.002 || max(h0, h1) < -0.5 || min(h0, h1) > 1.4 * mist_top) {
		return 0.0;
	}
	// r13: the drift so far, summed on the CPU (mist_off, mist_off_w):
	// v t jumped whenever the speed (the wind's strength, which follows
	// the moods round the head) changed while t was large.
	vec2 q = p.xz - mist_off;
	vec2 qw = p.xz - mist_off_w;
	vec2 wv = textureLod(mist_noise, qw / (mist_scale.z * nsz) + vec2(0.0, 0.013 * t / nsz), 0.0).rg - 0.5;
	vec2 qq = q + 9.0 * wv;
	float n = 0.7 * textureLod(mist_noise, qq / (mist_scale.x * nsz), 0.0).r
		+ 0.3 * textureLod(mist_noise, qq / (mist_scale.y * nsz) + vec2(0.31 * p.y / nsz, 0.0), 0.0).g;
	float thick = mist_top * (0.6 + 0.8 * n);
	float sm = 0.5 * (lo + hi);
	float rho = mist_density * m * mist_column_mean(h0, h1, thick)
		* smoothstep(mist_gate.x - mist_gate.z * m, mist_gate.y - mist_gate.z * m, n) * smoothstep(0.3, 2.0, sm) * (1.0 - smoothstep(0.6 * mist_range, mist_range, sm));
	float ym = eye.y + dir.y * sm;
	float rl = density * min(1.0, exp(-(ym - top) / falloff)) * clamp((sm - clear_near) / ramp, 0.0, 1.0);
	return max(0.0, rho - rl) * (hi - lo);
}

// r16 (7.11): the intervals between the planes coord = k spacing (e: the
// eye's coord, d: dir's) that meet [lo, hi], each clipped to it; interval i
// (u_i = (s_i - lo) / ds, s_i its first plane) weighs clamp(cap - u_i, 0, 1).
float mist_planes(vec3 eye, vec3 dir, float e, float d, float lo, float hi, float spacing, int nmax, float cap) {
	if (abs(d) < 1e-4 || hi <= lo) {
		return 0.0;
	}
	float ds = spacing / abs(d);
	float ua = (e + d * lo) / spacing;
	float k = d > 0.0 ? floor(ua) : ceil(ua);
	float s0 = (k * spacing - e) / d;
	float tau = 0.0;
	for (int i = 0; i < nmax; i++) {
		if (s0 >= hi) {
			break;
		}
		float wc = clamp(cap - (s0 - lo) / ds, 0.0, 1.0);
		if (wc <= 0.0) {
			break;
		}
		float s1 = s0 + ds;
		float l = max(s0, lo);
		float h = min(s1, hi);
		if (h > l) {
			tau += wc * mist_seg(eye, dir, s0 + 0.5 * ds, l, h);
		}
		s0 = s1;
	}
	return tau;
}

float mist_tau(vec3 eye, vec3 dir, float lim) {
	float b = min(lim, mist_range);
	float a = 0.3;
	if (eye.y >= mist_ceiling) {
		if (dir.y >= -1e-5) {
			return 0.0;
		}
		a = max(a, (mist_ceiling - eye.y) / dir.y);
	} else if (dir.y > 1e-5) {
		b = min(b, (mist_ceiling - eye.y) / dir.y);
	}
	if (b <= a) {
		return 0.0;
	}
	// r16 (7.11; Paul's headset run of 2026-12-18: hard lines and a V on
	// the lake): intervals between world-fixed planes, each with its exact
	// clipped length and column mean (r15 took point samples on the planes,
	// so a plane crossing the ground or the slab's floor dropped a whole
	// spacing's weight at once). The y planes for a steep ray, else x or z.
	float wy = smoothstep(mist_blend.z, mist_blend.w, abs(dir.y));
	float wx = (1.0 - wy) * smoothstep(-mist_blend.y, mist_blend.y, abs(dir.x) - abs(dir.z));
	float wz = 1.0 - wy - wx;
	float sp = clamp(mist_slice.z, a, b);
	float tau = 0.0;
	if (wx > 0.0) {
		tau += wx * (mist_planes(eye, dir, eye.x, dir.x, a, sp, mist_slice.x, MIST_XZ_MAX, 1e6) + mist_planes(eye, dir, eye.x, dir.x, sp, b, mist_slice.y, MIST_XZ_MAX, 1e6));
	}
	if (wz > 0.0) {
		tau += wz * (mist_planes(eye, dir, eye.z, dir.z, a, sp, mist_slice.x, MIST_XZ_MAX, 1e6) + mist_planes(eye, dir, eye.z, dir.z, sp, b, mist_slice.y, MIST_XZ_MAX, 1e6));
	}
	if (wy > 0.0) {
		tau += wy * mist_planes(eye, dir, eye.y, dir.y, a, b, mist_slice.w, MIST_Y_MAX, mist_blend.x);
	}
	return tau;
}

)";
    const std::string anchor_f = "void fragment() {\n";
    code.insert(code.find(anchor_f), march);
    const auto replace = [&code](const std::string& from, const std::string& to) {
        const std::size_t at = code.find(from);
        if (at != std::string::npos) {
            code.replace(at, from.size(), to);
        }
    };
    replace("\tfloat a = 0.0;\n", "\tfloat a = 0.0;\n\tfloat tl = 0.0;\n");
    replace("\t\ta = 1.0 - exp(-density * p);\n", "\t\ttl = density * p;\n\t\ta = 1.0 - exp(-tl);\n");
    replace("\tif (sky && sky_haze > 0.0) {\n",
            "\tvec3 col = fog_colour;\n"
            "\tif (mist_on) {\n"
            "\t\tfloat tw = mist_tau(eye, dir, dist);\n"
            "\t\tif (tw > 0.0) {\n"
            "\t\t\tcol = (tl * fog_colour + tw * mist_colour) / (tl + tw);\n"
            "\t\t\ta = 1.0 - exp(-(tl + tw));\n"
            "\t\t}\n"
            "\t}\n"
            "\tif (sky && sky_haze > 0.0) {\n");
    replace("\tALBEDO = fog_colour;\n", "\tALBEDO = col;\n");
    return code;
}

// --- 10.1, 10.4 -------------------------------------------------------------------------------

std::optional<std::optional<int>> parse_wind_strength(std::string_view text) {
    if (text == "auto") {
        return std::optional<int>{};
    }
    int v = 0;
    const auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), v);
    if (text.empty() || ec != std::errc() || ptr != text.data() + text.size() || v < 0 || v > 1000) {
        return std::nullopt;
    }
    return std::optional<int>{v};
}

std::optional<int> parse_wind_radius(std::string_view text) {
    int v = 0;
    const auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), v);
    if (text.empty() || ec != std::errc() || ptr != text.data() + text.size() || v < 0 || v > WIND_RADIUS_MAX) {
        return std::nullopt;
    }
    return v;
}

double mist_column(double h, double thick) noexcept {
    const auto ss = [](double e0, double e1, double x) {
        const double t = std::clamp((x - e0) / (e1 - e0), 0.0, 1.0);
        return t * t * (3.0 - 2.0 * t);
    };
    return std::max(0.0, ss(-0.5, 0.4, h) - ss(0.35 * thick, thick, h));
}

double mist_column_mean(double h0, double h1, double thick) noexcept {
    // As the shader's mist_column_mean (7.11 r16).
    const auto ssi = [](double h, double e0, double e1) {
        const double w = e1 - e0;
        const double t = std::clamp((h - e0) / w, 0.0, 1.0);
        return w * t * t * t * (1.0 - 0.5 * t) + std::max(h - e1, 0.0);
    };
    const double dh = h1 - h0;
    if (std::abs(dh) < 1e-3) {
        return mist_column(0.5 * (h0 + h1), thick);
    }
    const double i1 = ssi(h1, -0.5, 0.4) - ssi(h1, 0.35 * thick, thick);
    const double i0 = ssi(h0, -0.5, 0.4) - ssi(h0, 0.35 * thick, thick);
    return std::max(0.0, (i1 - i0) / dh);
}

namespace {

void mist_planes_cpp(std::vector<MistSample>& out, double e, double d, double lo, double hi, double spacing, int nmax, double cap, double w, int family) {
    if (std::abs(d) < 1e-4 || hi <= lo || !(w > 0.0)) {
        return;
    }
    const double ds = spacing / std::abs(d);
    const double ua = (e + d * lo) / spacing;
    const double k = d > 0.0 ? std::floor(ua) : std::ceil(ua);
    double s0 = (k * spacing - e) / d;
    for (int i = 0; i < nmax; ++i) {
        if (s0 >= hi) {
            break;
        }
        const double wc = std::clamp(cap - (s0 - lo) / ds, 0.0, 1.0);
        if (wc <= 0.0) {
            break;
        }
        const double s1 = s0 + ds;
        const double l = std::max(s0, lo), h = std::min(s1, hi);
        if (h > l) {
            out.push_back({s0 + 0.5 * ds, l, h, w * wc, family, spacing});
        }
        s0 = s1;
    }
}

double smooth01(double e0, double e1, double x) noexcept {
    const double t = std::clamp((x - e0) / (e1 - e0), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

}  // namespace

std::vector<MistSample> mist_march_samples(const std::array<double, 3>& eye, const std::array<double, 3>& dir, double a, double b) {
    // As mist_tau and mist_planes in the shader (7.11 r16).
    std::vector<MistSample> out;
    if (b <= a) {
        return out;
    }
    const double wy = smooth01(MIST_Y_FROM, MIST_Y_FULL, std::abs(dir[1]));
    const double wx = (1.0 - wy) * smooth01(-MIST_XZ_BLEND, MIST_XZ_BLEND, std::abs(dir[0]) - std::abs(dir[2]));
    const double wz = 1.0 - wy - wx;
    const double sp = std::clamp(MIST_SPLIT_M, a, b);
    mist_planes_cpp(out, eye[0], dir[0], a, sp, MIST_FINE_M, MIST_XZ_MAX, 1e6, wx, 0);
    mist_planes_cpp(out, eye[0], dir[0], sp, b, MIST_COARSE_M, MIST_XZ_MAX, 1e6, wx, 0);
    mist_planes_cpp(out, eye[2], dir[2], a, sp, MIST_FINE_M, MIST_XZ_MAX, 1e6, wz, 1);
    mist_planes_cpp(out, eye[2], dir[2], sp, b, MIST_COARSE_M, MIST_XZ_MAX, 1e6, wz, 1);
    mist_planes_cpp(out, eye[1], dir[1], a, b, MIST_SLICE_Y_M, MIST_Y_MAX, static_cast<double>(MIST_SLICE_Y_CAP), wy, 2);
    return out;
}

std::string wind_status_text(const WindStatus& s) {
    if (s.as_v3d13) {
        return "wind as V3D-13";
    }
    if (!s.on) {
        return "wind off";
    }
    std::string out = "wind " + fixed2(s.strength_pm) + " toward " + wind_direction_name(s.dir_code) + " to " + std::to_string(s.radius_m) + " m";
    if (s.assumed) {
        out += ", direction assumed";
    }
    if (!s.shadows) {
        out += ", shadows still";
    }
    return out;
}

std::string mist_status_text(const MistStatus& s) {
    if (s.as_v3d13) {
        return "mist as V3D-13";
    }
    if (!s.on) {
        return "mist off";
    }
    if (s.head.m <= 0) {
        return "mist none";
    }
    static constexpr std::array<const char*, 4> SRC = {"none", "bog", "evil", "water"};
    return "mist " + fixed2(s.head.m) + " (" + SRC[static_cast<std::size_t>(s.head.source)] + ")";
}

}  // namespace unmapped::terrain
