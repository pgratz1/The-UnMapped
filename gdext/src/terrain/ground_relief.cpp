#include "terrain/ground_relief.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>

namespace unmapped::terrain {

namespace {

constexpr double PI = 3.14159265358979323846;

// By texture id (spec 4.9): rock, scree and bare ground strong; stony heath
// and moor, mud and forest floor medium; steppe, grass and sand weak; none
// on snow and water. Ids 18 to 31 are unused (0).
constexpr std::array<int, RELIEF_ID_COUNT> STRENGTH_PM = {
    500,   // 0 unknown (generated tile)
    350,   // 1 grassland (Grass004)
    600,   // 2 forest floor (forest_leaves_03)
    600,   // 3 carr (mud_forest)
    550,   // 4 marsh (brown_mud_03)
    550,   // 5 fen (brown_mud_02)
    450,   // 6 steppe (grass_ground)
    650,   // 7 heath (coast_land_rocks_01)
    650,   // 8 moor (coast_sand_rocks_02)
    1000,  // 9 scree (gray_rocks)
    1000,  // 10 waste (dry_ground_01)
    1000,  // 11 rock (Rock030)
    0,     // 12 snow
    0,     // 13 water, bed
    300,   // 14 shore (coast_sand_01)
    1000,  // 15 pale rock (rock_08)
    1000,  // 16 brown rock (rock_face)
    1000,  // 17 scree kind (rocks_ground_01)
};

// Terrain3D's normal_depth by slot with the relief on (spec 4.9 item 2).
constexpr std::array<float, 18> NORMAL_DEPTH = {
    1.0f,   // 0
    1.0f,   // 1 Grass004
    1.25f,  // 2 forest_leaves_03
    1.2f,   // 3 mud_forest
    1.2f,   // 4 brown_mud_03
    1.2f,   // 5 brown_mud_02
    1.4f,   // 6 grass_ground
    1.0f,   // 7 coast_land_rocks_01
    1.0f,   // 8 coast_sand_rocks_02
    1.3f,   // 9 gray_rocks
    1.3f,   // 10 dry_ground_01
    1.2f,   // 11 Rock030
    1.0f,   // 12 Snow006
    1.0f,   // 13
    1.4f,   // 14 coast_sand_01
    1.2f,   // 15 rock_08
    1.2f,   // 16 rock_face
    1.2f,   // 17 rocks_ground_01
};

std::uint32_t gr_hash(std::uint32_t x, std::uint32_t y, std::uint32_t salt) noexcept {
    std::uint32_t h = x * 0x8DA6B343u ^ y * 0xD8163841u ^ salt * 0xCB1AB31Fu;
    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    h *= 0x846CA68Bu;
    h ^= h >> 16;
    return h;
}

// Gradient noise of period P cells (tileable) and its derivative, at p in cells.
std::array<double, 3> gr_noise(double px, double py, int P, std::uint32_t salt) noexcept {
    const double fx0 = std::floor(px), fy0 = std::floor(py);
    const int ix = static_cast<int>(fx0), iy = static_cast<int>(fy0);
    const double fx = px - fx0, fy = py - fy0;
    const auto g = [&](int cx, int cy) {
        const auto ux = static_cast<std::uint32_t>(((cx % P) + P) % P), uy = static_cast<std::uint32_t>(((cy % P) + P) % P);
        const double a = static_cast<double>(gr_hash(ux, uy, salt)) * (2.0 * PI / 4294967296.0);
        return std::array<double, 2>{std::cos(a), std::sin(a)};
    };
    const auto ga = g(ix, iy), gb = g(ix + 1, iy), gc = g(ix, iy + 1), gd = g(ix + 1, iy + 1);
    const double va = ga[0] * fx + ga[1] * fy, vb = gb[0] * (fx - 1.0) + gb[1] * fy;
    const double vc = gc[0] * fx + gc[1] * (fy - 1.0), vd = gd[0] * (fx - 1.0) + gd[1] * (fy - 1.0);
    const double ux = fx * fx * (3.0 - 2.0 * fx), uy = fy * fy * (3.0 - 2.0 * fy);
    const double dux = 6.0 * fx * (1.0 - fx), duy = 6.0 * fy * (1.0 - fy);
    const double k = va - vb - vc + vd;
    const double v = va + ux * (vb - va) + uy * (vc - va) + ux * uy * k;
    const double dx = ga[0] + ux * (gb[0] - ga[0]) + uy * (gc[0] - ga[0]) + ux * uy * (ga[0] - gb[0] - gc[0] + gd[0]) + dux * (uy * k + vb - va);
    const double dy = ga[1] + ux * (gb[1] - ga[1]) + uy * (gc[1] - ga[1]) + ux * uy * (ga[1] - gb[1] - gc[1] + gd[1]) + duy * (ux * k + vc - va);
    return {v, dx, dy};
}

std::uint8_t encode(double v, double range) noexcept {
    const double b = std::round((v / range + 1.0) * 127.5);
    return static_cast<std::uint8_t>(std::clamp(b, 0.0, 255.0));
}

// One pass of a box blur of radius r along x (dx 1) or y, wrapping.
void box_blur(std::vector<double>& a, int N, int r, bool along_x) {
    std::vector<double> out(a.size());
    const double inv = 1.0 / (2 * r + 1);
    for (int line = 0; line < N; ++line) {
        auto at = [&](int i) -> double& {
            const int w = ((i % N) + N) % N;
            const auto n = static_cast<std::size_t>(N);
            return along_x ? a[static_cast<std::size_t>(line) * n + static_cast<std::size_t>(w)]
                           : a[static_cast<std::size_t>(w) * n + static_cast<std::size_t>(line)];
        };
        double s = 0.0;
        for (int i = -r; i <= r; ++i) {
            s += at(i);
        }
        for (int i = 0; i < N; ++i) {
            const auto n = static_cast<std::size_t>(N);
            const std::size_t o = along_x ? static_cast<std::size_t>(line) * n + static_cast<std::size_t>(i)
                                          : static_cast<std::size_t>(i) * n + static_cast<std::size_t>(line);
            out[o] = s * inv;
            s += at(i + r + 1) - at(i - r);
        }
    }
    a.swap(out);
}

std::string fmt(double v) {
    char b[48];
    std::snprintf(b, sizeof b, "%.6f", v);
    return b;
}

}  // namespace

int relief_strength_pm(int id) noexcept {
    return id >= 0 && id < RELIEF_ID_COUNT ? STRENGTH_PM[static_cast<std::size_t>(id)] : 0;
}

float ground_normal_depth(int id) noexcept {
    return id >= 0 && id < static_cast<int>(NORMAL_DEPTH.size()) ? NORMAL_DEPTH[static_cast<std::size_t>(id)] : 1.0f;
}

std::vector<std::uint8_t> ground_relief_texels() {
    constexpr int N = GROUND_RELIEF_SIZE;
    constexpr int C = GROUND_RELIEF_CELLS;
    constexpr double per = static_cast<double>(C) / N;  // cells a texel
    const std::size_t count = static_cast<std::size_t>(N) * N;
    std::vector<double> h(count), gx(count), gy(count);
    for (int y = 0; y < N; ++y) {
        for (int x = 0; x < N; ++x) {
            const double px = (x + 0.5) * per, py = (y + 0.5) * per;
            double v = 0.0, dx = 0.0, dy = 0.0;
            // Octaves at 1, 2 and 4 cycles a cell.
            const int freq[3] = {1, 2, 4};
            const double amp[3] = {1.0, 0.5, 0.25};
            for (int o = 0; o < 3; ++o) {
                const auto n = gr_noise(px * freq[o], py * freq[o], C * freq[o], 11u + static_cast<std::uint32_t>(o));
                v += amp[o] * n[0];
                dx += amp[o] * freq[o] * n[1];
                dy += amp[o] * freq[o] * n[2];
            }
            // Low ridges: 0.6 (0.35 - sqrt(n^2 + 0.01)) of a noise at 0.75 cycles a cell (period 12 of 16).
            const auto r = gr_noise(px * 0.75, py * 0.75, C * 3 / 4, 17u);
            const double sq = std::sqrt(r[0] * r[0] + 0.01);
            v += 0.6 * (0.35 - sq);
            dx += -0.6 * (r[0] / sq) * 0.75 * r[1];
            dy += -0.6 * (r[0] / sq) * 0.75 * r[2];
            const std::size_t i = static_cast<std::size_t>(y) * N + static_cast<std::size_t>(x);
            h[i] = v;
            gx[i] = dx;
            gy[i] = dy;
        }
    }
    // Scale: the gradient's RMS length 1; the cavity (h minus h blurred over
    // about 0.4 cell, two box passes each way) and h to unit deviation.
    double g2 = 0.0, hm = 0.0;
    for (std::size_t i = 0; i < count; ++i) {
        g2 += gx[i] * gx[i] + gy[i] * gy[i];
        hm += h[i];
    }
    const double gs = 1.0 / std::sqrt(g2 / static_cast<double>(count));
    hm /= static_cast<double>(count);
    std::vector<double> blur = h;
    const int radius = static_cast<int>(0.2 * N / C);
    for (int pass = 0; pass < 2; ++pass) {
        box_blur(blur, N, radius, true);
        box_blur(blur, N, radius, false);
    }
    double c2 = 0.0, h2 = 0.0;
    for (std::size_t i = 0; i < count; ++i) {
        blur[i] = h[i] - blur[i];
        c2 += blur[i] * blur[i];
        h2 += (h[i] - hm) * (h[i] - hm);
    }
    const double cs = 1.0 / std::sqrt(c2 / static_cast<double>(count));
    const double hs = 1.0 / std::sqrt(h2 / static_cast<double>(count));
    std::vector<std::uint8_t> out(count * 4);
    for (std::size_t i = 0; i < count; ++i) {
        out[4 * i + 0] = encode(gx[i] * gs, GROUND_RELIEF_GRAD_RANGE);
        out[4 * i + 1] = encode(gy[i] * gs, GROUND_RELIEF_GRAD_RANGE);
        out[4 * i + 2] = encode(blur[i] * cs, GROUND_RELIEF_CAVITY_RANGE);
        out[4 * i + 3] = encode((h[i] - hm) * hs, GROUND_RELIEF_CAVITY_RANGE);
    }
    return out;
}

std::string ground_relief_functions(std::uint64_t seed) {
    std::string s;
    s += std::string(GROUND_RELIEF_MARK) + ": functions (spec V3D-13 4.9)\n";
    s += "uniform sampler2D " + std::string(GROUND_RELIEF_PARAM) + " : filter_linear_mipmap, repeat_enable;\n";
    s += "const float UNM_GR_S[32] = float[32](";
    for (int id = 0; id < RELIEF_ID_COUNT; ++id) {
        char b[16];
        std::snprintf(b, sizeof b, "%s%.3f", id == 0 ? "" : ", ", relief_strength_pm(id) / 1000.0);
        s += b;
    }
    s += ");\n";
    // Per field: cos and sin of the turn over (wavelength x cells) in .xy, the
    // seed's offset in texture units in .zw.
    const double off[4] = {static_cast<double>(seed % 1009u) / 1009.0, static_cast<double>((seed / 1009u) % 1013u) / 1013.0,
                           static_cast<double>((seed / 7u) % 1019u) / 1019.0, static_cast<double>((seed / 13u) % 1021u) / 1021.0};
    const char* name[2] = {"UNM_GR_A", "UNM_GR_B"};
    std::string rot = "const vec4 UNM_GR_ROT = vec4(";
    for (int f = 0; f < 2; ++f) {
        const double t = static_cast<double>(RELIEF_TURN_DEG[f]) * PI / 180.0;
        const double k = 1.0 / (static_cast<double>(RELIEF_WAVELENGTH_M[f]) * GROUND_RELIEF_CELLS);
        s += std::string("const vec4 ") + name[f] + " = vec4(" + fmt(std::cos(t) * k) + ", " + fmt(std::sin(t) * k) + ", " + fmt(off[2 * f]) +
             ", " + fmt(off[2 * f + 1]) + ");\n";
        rot += fmt(std::cos(t)) + ", " + fmt(std::sin(t)) + (f == 0 ? ", " : ");\n");
    }
    s += rot;
    char c[512];
    std::snprintf(c, sizeof c,
                  "const vec2 UNM_GR_SLOPE = vec2(%.3f, %.3f);\nconst vec4 UNM_GR_FADE = vec4(%.2f, %.2f, %.2f, %.2f);\n"
                  "const vec4 UNM_GR_OCC = vec4(%.2f, %.2f, %.2f, %.2f);\nconst vec2 UNM_GR_GATE = vec2(%.2f, %.2f);\n"
                  "const vec2 UNM_GR_RANGE = vec2(%.1f, %.1f);\n",
                  static_cast<double>(RELIEF_SLOPE[0]), static_cast<double>(RELIEF_SLOPE[1]), static_cast<double>(RELIEF_FADE_A[0]),
                  static_cast<double>(RELIEF_FADE_A[1]), static_cast<double>(RELIEF_FADE_B[0]), static_cast<double>(RELIEF_FADE_B[1]),
                  static_cast<double>(RELIEF_OCC[0]), static_cast<double>(RELIEF_OCC[1]), static_cast<double>(RELIEF_OCC_ALBEDO),
                  static_cast<double>(RELIEF_OCC_AO), static_cast<double>(RELIEF_SLOPE_GATE[0]), static_cast<double>(RELIEF_SLOPE_GATE[1]),
                  2.0 * GROUND_RELIEF_GRAD_RANGE, 2.0 * GROUND_RELIEF_CAVITY_RANGE);
    s += c;
    s += R"(// The relief's strength over a pixel's four control words (bilinear, with each word's blend).
float unm_gr_strength(uvec4 c, vec4 w) {
	float s = 0.0;
	for (int i = 0; i < 4; i++) {
		float bl = float(c[i] >> 14u & 0xFFu) * (1.0 / 255.0);
		s += w[i] * ((1.0 - bl) * UNM_GR_S[int(c[i] >> 27u & 0x1Fu)] + bl * UNM_GR_S[int(c[i] >> 22u & 0x1Fu)]);
	}
	return clamp(s, 0.0, 1.0);
}
// The field's gradient (per cell, turned back into world x, z) from a texel.
vec2 unm_gr_grad(vec4 t, vec2 cs) {
	vec2 g = (t.xy - 0.5) * UNM_GR_RANGE.x;
	return vec2(cs.x * g.x + cs.y * g.y, cs.x * g.y - cs.y * g.x);
}
)";
    return s;
}

std::string ground_relief_pixel_code() {
    std::string s;
    s += std::string(GROUND_RELIEF_MARK) + ": pixel (spec V3D-13 4.9)\n";
    s += R"(	vec2 ugr_x = v_vertex.xz;
	vec2 ugr_ua = vec2(UNM_GR_A.x * ugr_x.x - UNM_GR_A.y * ugr_x.y, UNM_GR_A.y * ugr_x.x + UNM_GR_A.x * ugr_x.y) + UNM_GR_A.zw;
	vec2 ugr_ub = vec2(UNM_GR_B.x * ugr_x.x - UNM_GR_B.y * ugr_x.y, UNM_GR_B.y * ugr_x.x + UNM_GR_B.x * ugr_x.y) + UNM_GR_B.zw;
	// Derivatives outside the branch; the reads only where the relief is drawn (r13 cost).
	vec2 ugr_dax = dFdx(ugr_ua), ugr_day = dFdy(ugr_ua), ugr_dbx = dFdx(ugr_ub), ugr_dby = dFdy(ugr_ub);
	float ugr_px = max(length(dFdx(v_vertex)), length(dFdy(v_vertex)));
	float ugr_s = smoothstep(UNM_GR_GATE.x, UNM_GR_GATE.y, w_normal.y);
	ugr_s = ugr_s > 0.0 ? ugr_s * unm_gr_strength(control, weights) : 0.0;
	float ugr_fa = ugr_s * (1.0 - smoothstep(UNM_GR_FADE.x, UNM_GR_FADE.y, ugr_px));
	float ugr_fb = ugr_s * (1.0 - smoothstep(UNM_GR_FADE.z, UNM_GR_FADE.w, ugr_px));
	if (ugr_fa + ugr_fb > 0.0) {
		vec4 ugr_ta = ugr_fa > 0.0 ? textureGrad(unm_gr_tex, ugr_ua, ugr_dax, ugr_day) : vec4(0.5);
		vec4 ugr_tb = textureGrad(unm_gr_tex, ugr_ub, ugr_dbx, ugr_dby);
		vec2 ugr_g = (UNM_GR_SLOPE.x * ugr_fa) * unm_gr_grad(ugr_ta, UNM_GR_ROT.xy) + (UNM_GR_SLOPE.y * ugr_fb) * unm_gr_grad(ugr_tb, UNM_GR_ROT.zw);
		vec3 ugr_v = vec3(ugr_g.x, 0.0, ugr_g.y);
		ugr_v -= w_normal * dot(ugr_v, w_normal);
		ugr_v /= max(mat.normal_map_depth, 0.25);
		mat.normal_rough.x -= dot(ugr_v, w_tangent);
		mat.normal_rough.z -= dot(ugr_v, w_binormal);
		// Hollows: the cavity below zero darkens a little.
		float ugr_occ = UNM_GR_OCC.x * ugr_fa * clamp((0.5 - ugr_ta.z) * UNM_GR_RANGE.y, 0.0, 1.5) +
			UNM_GR_OCC.y * ugr_fb * clamp((0.5 - ugr_tb.z) * UNM_GR_RANGE.y, 0.0, 1.5);
		mat.albedo_height.rgb *= 1.0 - UNM_GR_OCC.z * ugr_occ;
		mat.ao *= 1.0 - UNM_GR_OCC.w * ugr_occ;
	}
)";
    return s;
}

std::string ground_relief_refusal(std::string_view v) { return "--ground-relief " + std::string(v) + ": on or off"; }

}  // namespace unmapped::terrain
