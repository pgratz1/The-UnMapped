// U227: the fissures' pattern and material (spec V3D-13 4.8; r18, round 7:
// joints as finite discs of random direction, few, drawn as slab edges).
// Plain C++: the pattern from the mirror of the shader's discs
// (fissure_discs in rock_shader.cpp), cut with planar faces of several
// slopes and aspects; the material from the patched text of Terrain3D's
// main.glsl.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include <doctest/doctest.h>

#include "terrain/rock_shader.hpp"

using namespace unmapped::terrain;

namespace {

using V3 = std::array<double, 3>;

V3 sub(const V3& a, const V3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
V3 add(const V3& a, const V3& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
V3 mul(const V3& a, double s) { return {a[0] * s, a[1] * s, a[2] * s}; }
double dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 cross(const V3& a, const V3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
V3 unit(const V3& a) { return mul(a, 1.0 / std::sqrt(dot(a, a))); }

double median_of(std::vector<double> v) {
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}

double quantile(std::vector<double> v, double q) {
    std::sort(v.begin(), v.end());
    return v[static_cast<std::size_t>(q * static_cast<double>(v.size() - 1))];
}

std::size_t count_of(const std::string& s, std::string_view what) {
    std::size_t n = 0;
    for (std::size_t a = s.find(what); a != std::string::npos; a = s.find(what, a + 1)) {
        ++n;
    }
    return n;
}

// A joint's trace on a planar face: a chord in the face's own coordinates
// (u across the slope, v up the fall line).
struct Chord {
    double u0, v0, u1, v1;
    double len() const { return std::hypot(u1 - u0, v1 - v0); }
    double mu() const { return 0.5 * (u0 + u1); }
    double mv() const { return 0.5 * (v0 + v1); }
    // Angle to the fall line (0) or the contour (90), degrees.
    double to_fall() const { return std::atan2(std::abs(u1 - u0), std::abs(v1 - v0)) * 180.0 / 3.141592653589793; }
};

struct Face {
    double slope_deg;
    double aspect_deg;
    V3 origin;
};

// The joints' traces on a square face of side `side` (m): every disc of the
// set that the face's plane cuts with the disc's plane not within about 12
// degrees of the face (the shader's angle fade), whose chord's midpoint lies
// on the face and is at least 3 m long.
std::vector<Chord> traces(const Face& f, double side, int set) {
    const double sl = f.slope_deg * 3.141592653589793 / 180.0, as = f.aspect_deg * 3.141592653589793 / 180.0;
    const V3 down = {std::cos(as), 0.0, std::sin(as)};
    const V3 eu = {-std::sin(as), 0.0, std::cos(as)};                                   // across the slope (contour)
    const V3 ev = unit(add(mul(down, -std::cos(sl)), V3{0.0, std::sin(sl), 0.0}));    // up the fall line
    const V3 nf = unit(cross(eu, ev));
    V3 lo = f.origin, hi = f.origin;
    for (const double a : {0.0, side}) {
        for (const double b : {0.0, side}) {
            const V3 p = add(f.origin, add(mul(eu, a), mul(ev, b)));
            for (std::size_t i = 0; i < 3; ++i) {
                lo[i] = std::min(lo[i], p[i] - 40.0);
                hi[i] = std::max(hi[i], p[i] + 40.0);
            }
        }
    }
    std::vector<Chord> out;
    for (const FissureDisc& d : fissure_discs(set, lo, hi)) {
        const V3 t = cross(d.n, nf);
        const double tl = std::sqrt(dot(t, t));
        if (tl < 0.2) {
            continue;  // the disc lies near the face: faded in the shader
        }
        const double h1 = dot(d.n, d.c), h2 = dot(nf, f.origin);
        const V3 x0 = mul(add(mul(cross(nf, t), h1), mul(cross(t, d.n), h2)), 1.0 / (tl * tl));
        const V3 ut = mul(t, 1.0 / tl);
        const V3 p = add(x0, mul(ut, dot(sub(d.c, x0), ut)));
        const double delta = std::sqrt(dot(sub(p, d.c), sub(p, d.c)));
        if (delta >= d.r) {
            continue;
        }
        const double h = std::sqrt(d.r * d.r - delta * delta);
        const V3 a = sub(sub(p, mul(ut, h)), f.origin), b = sub(add(p, mul(ut, h)), f.origin);
        const Chord c{dot(a, eu), dot(a, ev), dot(b, eu), dot(b, ev)};
        if (c.len() >= 3.0 && c.mu() >= 0.0 && c.mu() < side && c.mv() >= 0.0 && c.mv() < side) {
            out.push_back(c);
        }
    }
    return out;
}

std::vector<Face> faces() {
    std::vector<Face> f;
    const double slopes[] = {25.0, 40.0, 55.0, 70.0};
    const double aspects[] = {10.0, 100.0, 200.0, 290.0};
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            f.push_back({slopes[i], aspects[j], {1000.0 * i - 3000.0, 400.0 * j + 100.0, 700.0 * j - 1700.0 * i}});
        }
    }
    return f;
}

}  // namespace

TEST_CASE("U227 fissures r18: few long joints per area, irregular, no ruled sets, not tied to the slope") {
    constexpr double side = 500.0;
    std::vector<double> per_ha, lens, gaps, fall;
    std::size_t parallel_sets = 0, total = 0;
    for (const Face& f : faces()) {
        const std::vector<Chord> cs = traces(f, side, 0);
        per_ha.push_back(static_cast<double>(cs.size()) / (side * side / 10000.0));
        for (const Chord& c : cs) {
            lens.push_back(c.len());
            fall.push_back(c.to_fall());
            // A ruled set: two or more neighbours (midpoints within 20 m) within 10 degrees of this one.
            int par = 0;
            for (const Chord& o : cs) {
                if (&o == &c || std::hypot(o.mu() - c.mu(), o.mv() - c.mv()) > 20.0) {
                    continue;
                }
                const double cosv = std::abs((c.u1 - c.u0) * (o.u1 - o.u0) + (c.v1 - c.v0) * (o.v1 - o.v0)) / (c.len() * o.len());
                par += cosv >= std::cos(10.0 * 3.141592653589793 / 180.0) ? 1 : 0;
            }
            parallel_sets += par >= 2 ? 1u : 0u;
            ++total;
        }
        // Spacing: where lines across the face every 25 m meet the traces, the gaps between neighbours.
        for (double v = 12.5; v < side; v += 25.0) {
            std::vector<double> at;
            for (const Chord& c : cs) {
                if ((c.v0 - v) * (c.v1 - v) < 0.0) {
                    at.push_back(c.u0 + (c.u1 - c.u0) * (v - c.v0) / (c.v1 - c.v0));
                }
            }
            std::sort(at.begin(), at.end());
            for (std::size_t i = 1; i < at.size(); ++i) {
                gaps.push_back(at[i] - at[i - 1]);
            }
        }
    }
    REQUIRE(total > 300);
    const double within_fall = static_cast<double>(std::count_if(fall.begin(), fall.end(), [](double a) { return a < 15.0; })) / static_cast<double>(fall.size());
    const double within_contour = static_cast<double>(std::count_if(fall.begin(), fall.end(), [](double a) { return a > 75.0; })) / static_cast<double>(fall.size());
    MESSAGE("U227 r18 joints per hectare (before the area mask): median ", median_of(per_ha), ", min ", *std::min_element(per_ha.begin(), per_ha.end()),
            ", max ", *std::max_element(per_ha.begin(), per_ha.end()), "; trace length median ", median_of(lens), " m, p90 ", quantile(lens, 0.9),
            " m; gaps p10 ", quantile(gaps, 0.1), " m, median ", median_of(gaps), " m, p90 ", quantile(gaps, 0.9), " m; within 15 deg of the fall line ",
            within_fall, ", of the contour ", within_contour, "; in a parallel set of three or more ", static_cast<double>(parallel_sets) / static_cast<double>(total));
    // Far fewer than round 6 (joints every 7 m band at 0.80, two more sets): a handful per hectare.
    CHECK(median_of(per_ha) >= 1.0);
    CHECK(median_of(per_ha) <= 5.0);
    // Long: most traces run for tens of metres, none past the largest disc.
    CHECK(median_of(lens) >= 15.0);
    CHECK(*std::max_element(lens.begin(), lens.end()) <= 2.0 * static_cast<double>(FISSURE_JOINT_RADIUS[1]) + 1e-6);
    // Irregular spacing: a spread of at least a factor of four.
    CHECK(quantile(gaps, 0.9) >= 4.0 * quantile(gaps, 0.1));
    // No ruled sets: a joint with two parallel neighbours is rare.
    CHECK(static_cast<double>(parallel_sets) / static_cast<double>(total) <= 0.03);
    // Not tied to the slope (uniform would give 1/6 each).
    CHECK(within_fall <= 0.30);
    CHECK(within_contour <= 0.30);
}

TEST_CASE("U227 fissures r18: the minor joints are short, metres apart, near only") {
    std::vector<double> per_ha, lens;
    for (const Face& f : faces()) {
        const std::vector<Chord> cs = traces(f, 200.0, 1);
        per_ha.push_back(static_cast<double>(cs.size()) / 4.0);
        for (const Chord& c : cs) {
            lens.push_back(c.len());
        }
    }
    MESSAGE("U227 r18 minor joints per hectare: median ", median_of(per_ha), "; length median ", median_of(lens), " m");
    // On foot about one in a view of 10 by 10 m, often none: between 40 and 150 a hectare.
    CHECK(median_of(per_ha) >= 40.0);
    CHECK(median_of(per_ha) <= 150.0);
    CHECK(*std::max_element(lens.begin(), lens.end()) <= 2.0 * static_cast<double>(FISSURE_MINOR_RADIUS[1]) + 1e-6);
}

TEST_CASE("U227 fissures r18: the lattice search sees every disc that can draw") {
    // A pixel reads the 8 cells nearest it; a disc of a farther cell has its centre at least 0.8 of a cell away, so the
    // radius with the reach off its plane must stay within that.
    const double reach_j = 1.4 * static_cast<double>(FISSURE_JOINT_WARP[0] + FISSURE_JOINT_WARP[1]) + static_cast<double>(FISSURE_TONE_REACH[1]) + 0.1;
    const double reach_m = 1.4 * static_cast<double>(FISSURE_MINOR_WARP) + static_cast<double>(FISSURE_MINOR_STEP_HALF[1]) + 0.3;
    CHECK(std::hypot(static_cast<double>(FISSURE_JOINT_RADIUS[1]), reach_j) < 0.8 * static_cast<double>(FISSURE_JOINT_CELL));
    CHECK(std::hypot(static_cast<double>(FISSURE_MINOR_RADIUS[1]), reach_m) < 0.8 * static_cast<double>(FISSURE_MINOR_CELL));
    // The hash: values in [0, 1), different per cell and salt.
    const auto a = fissure_cell_hash(3, -2, 7, 11u), b = fissure_cell_hash(3, -2, 7, 12u), c = fissure_cell_hash(4, -2, 7, 11u);
    for (std::size_t i = 0; i < 4; ++i) {
        CHECK(a[i] >= 0.0f);
        CHECK(a[i] < 1.0f);
    }
    CHECK(a != b);
    CHECK(a != c);
    // Normals uniform over the sphere: about a third within 30 degrees of horizontal planes' normal... |n.y| uniform.
    const std::vector<FissureDisc> ds = fissure_discs(0, {0.0, 0.0, 0.0}, {2000.0, 800.0, 2000.0});
    REQUIRE(ds.size() > 5000);
    const double up = static_cast<double>(std::count_if(ds.begin(), ds.end(), [](const FissureDisc& d) { return std::abs(d.n[1]) > 0.5; })) /
                      static_cast<double>(ds.size());
    CHECK(up > 0.45);
    CHECK(up < 0.55);
}

TEST_CASE("U227 fissures r18: slab edges with a dark core in the rock's own colour, no groove, no pen line") {
    std::ifstream in(std::string(UNMAPPED_SOURCE_DIR) + "/extern/terrain3d/src/shaders/main.glsl", std::ios::binary);
    REQUIRE(in.good());
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    RockShaderParams params;
    params.seed = 42;
    const RockShaderPatch patch = patch_rock_shader(text, params);
    REQUIRE(patch.missing.empty());
    const std::string& c = patch.code;
    // The core darkens the rock's colour (not a black of its own), after the tone; the texture's normal flattened before the slab edge's slope.
    const std::size_t mul = c.find("mat.albedo_height.rgb *= (1.0 - dark) * fis_mul;");
    const std::size_t rep = c.find("mat.albedo_height.rgb *= mix(1.0, UNM_FDARK.x, fis_cv);");
    const std::size_t flat = c.find("mat.normal_rough.xz *= 1.0 - fis_cv;");
    const std::size_t grad = c.find("mat.normal_rough.x -= dot(grad, w_tangent);");
    REQUIRE(mul != std::string::npos);
    REQUIRE(rep != std::string::npos);
    REQUIRE(flat != std::string::npos);
    CHECK(mul < rep);
    CHECK(flat < grad);
    // Gone: the ruled sets and their planes, the black core colour, the shoulder, every groove and parallax.
    for (const std::string_view gone : {"unm_near(", "unm_crack(", "UNM_FBAND", "UNM_FKEEP", "UNM_FDEEP", "UNM_FSHOULDER", "UNM_FCROSS", "unm_groove", "UNM_FDUST",
                                        "normalize(mat3(INV_VIEW_MATRIX) * VIEW)", "uj_lip"}) {
        CHECK_MESSAGE(count_of(c, gone) == 0, gone);
    }
    // The joints' discs, the nearest drawn (r19: the minor set is not drawn); the slab edge's step and its tone; the core only where the gap opens.
    CHECK(count_of(c, "vec4 unm_fis_disc(ivec3 c, vec4 st, uint salt, out vec3 ctr, out vec3 nrm)") == 1);
    CHECK(count_of(c, "unm_fis_nearest(uf_p, UNM_FJ, 11u, UNM_FREACH.x,") == 1);
    CHECK(count_of(c, "unm_fis_nearest(uf_p, UNM_FM, 21u, UNM_FREACH.y,") == 0);
    CHECK(count_of(c, "UNM_FM ") == 0);
    CHECK(count_of(c, "grad += ua * (side * st * 3.0 * t * (1.0 - t) / ra * on);") == 1);  // the step's slope
    CHECK(count_of(c, "unm_fis_edge(") == 2);  // the joints only
    CHECK(count_of(c, "uf_tone = 1.0 + UNM_FTONE.x *") == 1);
    CHECK(count_of(c, "fis_mul = uf_tone * (1.0 - UNM_FLIP.x * uf_lip);") == 1);  // the shade under the proud slab's lip
    CHECK(count_of(c, "* uj_open * uj_along * (0.7 + 0.6 * uj_b.w);") == 1);
    CHECK(count_of(c, "unm_fis_core(") == 3);
    // Widths against a pixel across the trace.
    CHECK(count_of(c, "unm_px_across(") == 2);
    CHECK(count_of(c, "float keep = step(0.8, unm_h21(vec2(cell, 17.0)));") == 1);  // r18: a fifth of the seams
    // r19: distance viewing only, on ground too steep to walk on, on solid rock:
    // the view gate on the joints' weight and on the seams (no 10 to 25 m fade of their own).
    CHECK(count_of(c, "float unm_fis_view = smoothstep(UNM_FVIEW.x, UNM_FVIEW.y, unm_dist) * (1.0 - smoothstep(UNM_FSTEEP.x, UNM_FSTEEP.y, w_normal.y));") == 1);
    CHECK(count_of(c, "float fis_w = smoothstep(UNM_FROCK.x, UNM_FROCK.y, unm_rock) * (1.0 - smoothstep(unm_fis_far.x, unm_fis_far.y, unm_dist)) * unm_fis_view;") == 1);
    CHECK(count_of(c, "(keep * brk * f_seam * seam_ang * unm_fis_view)") == 1);
    CHECK(count_of(c, "smoothstep(10.0, 25.0, unm_dist)") == 0);
    CHECK(c.find("float unm_fis_view") < c.find("vec2 seam = unm_line("));
    CHECK(count_of(c, "const vec2 UNM_FVIEW = vec2(40.000000, 80.000000);") == 1);
    CHECK(count_of(c, "const vec2 UNM_FSTEEP = vec2(0.951000, 0.970000);") == 1);
}

TEST_CASE("U227 fissures r18: constants") {
    // Not paint: the core keeps a share of the rock's colour, and from afar a widened core is a shade line, not a pen line.
    CHECK(FISSURE_CORE_DARK >= 0.12f);
    CHECK(FISSURE_FAR_DARK * (1.0f - FISSURE_CORE_DARK) <= 0.6f);
    CHECK(FISSURE_MIN_PX[0] <= 1.5f);
    CHECK(FISSURE_MIN_PX[1] <= FISSURE_MIN_PX[0]);
    // A slab edge of centimetres over decimetres: no wide groove.
    CHECK(FISSURE_STEP[1] <= 0.15f);
    CHECK(FISSURE_STEP_HALF[1] <= 0.3f);
    CHECK(2.0f * FISSURE_MAJOR_HALF_WIDTH[1] <= 0.10f);
    CHECK(FISSURE_MINOR_HALF_WIDTH[1] <= FISSURE_MAJOR_HALF_WIDTH[0]);
    CHECK(FISSURE_TONE <= 0.1f);
    CHECK(FISSURE_LIP_SHADE[0] <= 0.6f);  // a shade, not paint
    CHECK(FISSURE_LIP_SHADE[0] * FISSURE_LIP_SHADE[2] <= 0.5f);  // a faint shade line from afar
    // The minor cracks fade out within a few tens of metres; the joints far.
    CHECK(FISSURE_NEAR_FADE[1] <= 50.0f);
    CHECK(FISSURE_MINOR_STEP[1] <= FISSURE_STEP[0]);
    CHECK(FISSURE_NEAR_FADE[1] < FISSURE_FAR_FADE[0]);
    CHECK(FISSURE_PX_FADE[0] < FISSURE_PX_FADE[1]);
    CHECK(FISSURE_ANGLE_FADE[0] < FISSURE_ANGLE_FADE[1]);
    CHECK(FISSURE_AREA_EMPTY[0] < FISSURE_AREA_EMPTY[1]);
    // r19: nothing within 40 m, full from 80 m (Paul: "leave it for just
    // distance viewing"), so the minor joints' range lies inside the view fade;
    // only ground steeper than the walk limit (35 degrees in the relief
    // reading, 15.6 degrees on the true surface drawn at --relief 1) carries them.
    CHECK(FISSURE_VIEW_NEAR[0] >= 40.0f);
    CHECK(FISSURE_VIEW_NEAR[1] <= 80.0f);
    CHECK(FISSURE_NEAR_FADE[1] <= FISSURE_VIEW_NEAR[0] + 5.0f);
    CHECK(FISSURE_VIEW_NEAR[1] < FISSURE_FAR_FADE[0]);
    CHECK(FISSURE_STEEP_NY[0] < FISSURE_STEEP_NY[1]);
    CHECK(FISSURE_STEEP_NY[1] <= 0.9703f);  // none on ground under 14 degrees
    CHECK(FISSURE_STEEP_NY[0] >= 0.9510f);  // full on ground over 18 degrees
    CHECK(FISSURE_STEEP_NY[0] < 0.9632f);   // the walk limit, 15.6 degrees, lies between
    CHECK(FISSURE_STEEP_NY[1] > 0.9632f);
    CHECK(FISSURE_ROCK_SHARE[0] < FISSURE_ROCK_SHARE[1]);
}
