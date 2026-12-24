// V3D-12 water, part 1 (the core). The spec's U146 to U161 are numbered
// U153 to U168 here, in the same order (lead's note at the end of the spec).
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "terrain/bog.hpp"
#include "terrain/cover.hpp"
#include "terrain/detail.hpp"
#include "terrain/ground.hpp"
#include "terrain/terrain_data.hpp"
#include "terrain/water.hpp"
#include "terrain/water_edges.hpp"

using namespace unmapped::terrain;

namespace {

constexpr std::int64_t T = 489;

// A hand grid of n x n cells, all land at e0 (dm), no water.
struct Grid {
    int n = 16;
    std::vector<std::uint8_t> water, flow_dir, river, type;
    std::vector<std::uint32_t> accum, lake;
    std::vector<std::int16_t> e;
    std::vector<std::uint16_t> depth;
    explicit Grid(int n_ = 16, std::int16_t e0 = 100) : n(n_) {
        const std::size_t c = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
        water.assign(c, 0);
        flow_dir.assign(c, 8);
        river.assign(c, 0);
        type.assign(c, 1);
        accum.assign(c, 1);
        lake.assign(c, 0);
        e.assign(c, e0);
        depth.assign(c, 0);
    }
    std::size_t at(int x, int y) const { return static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x); }
    void riv(int x, int y, int dir, std::uint8_t cls, std::uint32_t a) {
        water[at(x, y)] = 1;
        flow_dir[at(x, y)] = static_cast<std::uint8_t>(dir);
        river[at(x, y)] = cls;
        accum[at(x, y)] = a;
    }
    void ocean(int x, int y) {
        water[at(x, y)] = 3;
        e[at(x, y)] = -50;
    }
    void lakec(int x, int y, std::uint32_t id, std::int16_t ee, std::uint16_t d, int dir = 8) {
        water[at(x, y)] = 2;
        lake[at(x, y)] = id;
        e[at(x, y)] = ee;
        depth[at(x, y)] = d;
        flow_dir[at(x, y)] = static_cast<std::uint8_t>(dir);
        type[at(x, y)] = 13;
    }
    WaterInputs inputs() const {
        WaterInputs in;
        in.n = n;
        in.water = water;
        in.water_depth = depth;
        in.flow_dir = flow_dir;
        in.flow_accum = accum;
        in.river = river;
        in.lake = lake;
        in.elevation = e;
        in.ground_type = type;
        return in;
    }
};

// A field on fine vertices: height (mm) as a function of (X, Z) mm, and the drawn field.
struct Fine {
    FieldGrid grid;
    FieldMm field;
    GroundField drawn;
};
Fine fine(int n, std::int64_t s_mm, const std::function<std::int64_t(std::int64_t, std::int64_t)>& h) {
    Fine f;
    f.grid.v = n * static_cast<int>(16000 / s_mm);
    f.grid.s_mm = s_mm;
    f.grid.origin_mm = -8000 * static_cast<std::int64_t>(n);
    const FieldGrid g = f.grid;
    f.field = [g, h](int x, int y) { return h(g.origin_mm + x * g.s_mm, g.origin_mm + y * g.s_mm); };
    f.drawn.layout.n = g.v;
    f.drawn.layout.spacing = static_cast<float>(s_mm) / 1000.0f;
    f.drawn.layout.origin = static_cast<float>(g.origin_mm) / 1000.0f;
    f.drawn.f = static_cast<int>(16000 / s_mm);
    f.drawn.heights.resize(static_cast<std::size_t>(g.v) * static_cast<std::size_t>(g.v));
    for (int y = 0; y < g.v; ++y) {
        for (int x = 0; x < g.v; ++x) {
            f.drawn.heights[static_cast<std::size_t>(y) * static_cast<std::size_t>(g.v) + static_cast<std::size_t>(x)] =
                static_cast<float>(f.field(x, y)) / 1000.0f;
        }
    }
    return f;
}

WaterModel model(const WaterInputs& in, const Fine& f, bool detail = true) {
    WaterBuild b;
    b.in = &in;
    b.grid = f.grid;
    b.field = f.field;
    b.detail = detail;
    return build_water_model(b);
}

// A straight river along row 8 from x0 (source) to x1, east, into the sea beyond.
Grid straight(int x0, int x1, std::uint32_t a0, std::uint32_t step) {
    Grid g;
    for (int x = x0; x <= x1; ++x) {
        g.riv(x, 8, 0, 1, a0 + step * static_cast<std::uint32_t>(x - x0));
    }
    for (int x = x1 + 1; x < g.n; ++x) {
        for (int y = 0; y < g.n; ++y) {
            g.ocean(x, y);
        }
    }
    return g;
}

const Piece& piece_of(const RiverNet& net, std::size_t cell, std::uint32_t k = 0) { return net.pieces[net.first[cell] + k]; }

// A river from a lake (channels from the lake on) at s = 4000, on a field
// falling 2 cm per metre to the east, into the sea at x >= 12; a class 1
// cell elsewhere gives T.
struct LakeRiver {
    Grid g;
    WaterInputs in;
    Fine f;
    WaterModel m;
    LakeRiver() : f(fine(16, 4000, [](std::int64_t x, std::int64_t) { return 20000 - x / 50; })) {
        g.lakec(1, 8, 3, 150, 20, 0);
        for (int x = 2; x <= 11; ++x) {
            g.riv(x, 8, 0, 6, static_cast<std::uint32_t>(T * 64 + x));
            g.e[g.at(x, 8)] = static_cast<std::int16_t>(200 - 5 * x);
        }
        for (int x = 12; x < 16; ++x) {
            for (int y = 0; y < 16; ++y) {
                g.ocean(x, y);
            }
        }
        g.riv(11, 2, 0, 1, static_cast<std::uint32_t>(T));
        in = g.inputs();
        m = model(in, f);
    }
};

}  // namespace

TEST_CASE("U153 (spec U146): tables of 3.3") {
    constexpr int widths_dm[11] = {20, 28, 40, 57, 80, 113, 160, 226, 320, 453, 640};
    for (int c = 1; c <= 15; ++c) {
        CHECK(river_depth_mm(c) == std::min(2500, 400 + 150 * (c - 1)));
        CHECK(river_speed_mms(c) == std::min(1200, 300 + 70 * c));
        const std::int64_t w = hydraulic_width_mm(T << (c - 1), T);
        CHECK((w + 50) / 100 == widths_dm[std::min(c, 11) - 1]);
    }
    CHECK(river_depth_mm(15) == 2500);
    CHECK(hydraulic_width_mm(T, T) == 2000);
    CHECK(hydraulic_width_mm(2 * T, T) == 2828);
    CHECK(hydraulic_width_mm(16 * T, T) == 8000);
    CHECK(hydraulic_width_mm(1024 * T, T) == 64000);
    CHECK(hydraulic_width_mm(4294967295LL, T) == 64000);
    CHECK(channel_min_width_mm(2000) == 4000);
    CHECK(channel_min_width_mm(4000) == 8000);
    CHECK(channel_min_width_mm(8000) == 16000);
}

TEST_CASE("U154 (spec U147): tracing on hand grids") {
    SUBCASE("source, straight and mouth") {
        Grid g = straight(2, 6, 489, 10);
        const WaterInputs in = g.inputs();
        const RiverNet net = trace_rivers(in, build_lakes(in), 4000);
        REQUIRE(net.pieces.size() == 5);
        const Piece& src = piece_of(net, g.at(2, 8));
        CHECK(src.in == InKind::source);
        CHECK(src.p[0] == cell_centre_mm(16, 2, 8));
        CHECK(src.p[4] == PointMm{(cell_centre_mm(16, 2, 8).x + cell_centre_mm(16, 3, 8).x) / 2, cell_centre_mm(16, 2, 8).z});
        CHECK(src.kind == PieceKind::ribbon);
        CHECK(src.w_in == TRICKLE_MM);
        const Piece& mouth = piece_of(net, g.at(6, 8));
        CHECK(mouth.fade_out);
        CHECK_FALSE(src.fade_out);
        CHECK(mouth.from == static_cast<std::int32_t>(g.at(5, 8)));
        for (std::size_t i = 1; i < net.pieces.size(); ++i) {
            CHECK(net.pieces[i - 1].cell <= net.pieces[i].cell);
        }
        CHECK(piece_opacity(mouth, piece_hit(mouth, mouth.p[2])) == doctest::Approx(1.0));
        CHECK(piece_opacity(mouth, piece_hit(mouth, mouth.p[4])) == doctest::Approx(0.0));
    }
    SUBCASE("bend: the five points exact") {
        Grid g;
        g.riv(4, 4, 0, 1, 489);  // east to (5, 4)
        g.riv(5, 4, 2, 1, 500);  // south to (5, 5)
        g.riv(5, 5, 2, 1, 510);
        g.ocean(5, 6);
        const WaterInputs in = g.inputs();
        const RiverNet net = trace_rivers(in, build_lakes(in), 4000);
        const Piece& p = piece_of(net, g.at(5, 4));
        const PointMm I{(cell_centre_mm(16, 4, 4).x + cell_centre_mm(16, 5, 4).x) / 2, cell_centre_mm(16, 4, 4).z};
        const PointMm C = cell_centre_mm(16, 5, 4);
        const PointMm O{C.x, (C.z + cell_centre_mm(16, 5, 5).z) / 2};
        for (int j = 0; j <= 4; ++j) {
            const std::int64_t a = (4 - j) * (4 - j), b = 2 * j * (4 - j), c = j * j;
            CHECK(p.p[static_cast<std::size_t>(j)] == PointMm{(a * I.x + b * C.x + c * O.x) / 16, (a * I.z + b * C.z + c * O.z) / 16});
            CHECK((a * I.x + b * C.x + c * O.x) % 16 == 0);
            CHECK((a * I.z + b * C.z + c * O.z) % 16 == 0);
        }
    }
    SUBCASE("confluence, lake outlet and inlet") {
        Grid g;
        g.lakec(2, 8, 7, 80, 30, 0);  // the lake cell drains east into (3, 8)
        g.riv(3, 8, 0, 2, 3000);
        g.riv(4, 7, 2, 1, 489);       // a tributary from the north into (4, 8)
        g.riv(4, 8, 0, 2, 3600);
        g.riv(5, 8, 0, 2, 3700);
        g.lakec(6, 8, 9, 40, 10);     // inlet
        const WaterInputs in = g.inputs();
        const RiverNet net = trace_rivers(in, build_lakes(in), 4000);
        const Piece& out = piece_of(net, g.at(3, 8));
        CHECK(out.in == InKind::lake);
        CHECK(out.fade_in);
        CHECK(out.w_in == node_width_mm(3000, net.threshold, TAPER_MM));
        // (4, 8): in-nodes in D8 code order of the neighbour: W (4) before N (6).
        const std::size_t k = g.at(4, 8);
        REQUIRE(net.first[k + 1] - net.first[k] == 2);
        CHECK(piece_of(net, k, 0).from == static_cast<std::int32_t>(g.at(3, 8)));
        CHECK(piece_of(net, k, 1).from == static_cast<std::int32_t>(g.at(4, 7)));
        CHECK(piece_of(net, g.at(5, 8)).fade_out);
        CHECK(net.threshold == 489);
    }
}

TEST_CASE("U155 (spec U148): levels") {
    LakeRiver lr;
    const RiverNet& net = lr.m.net;
    const std::int64_t L = 100 * (150 + 20);
    const Piece& first = piece_of(net, lr.g.at(2, 8));
    REQUIRE(first.is_channel());
    CHECK(first.s_in == L);
    std::int64_t prev = L;
    for (int x = 2; x <= 11; ++x) {
        const Piece& p = piece_of(net, lr.g.at(x, 8));
        CHECK(p.is_channel());
        CHECK(p.s_in <= prev);
        CHECK(p.s_out <= p.s_in);
        CHECK(p.s_out >= 0);
        prev = p.s_out;
        const PieceHit h = piece_hit(p, p.p[2]);
        CHECK(level_at(p, h) == p.s_in + fdiv((p.s_out - p.s_in) * (h.j * h.b + h.a), 4 * h.b));
    }
    // The measured level: the field minimum within hc + 2 m, less 300.
    const Piece& p5 = piece_of(net, lr.g.at(5, 8));
    const std::int64_t m5 = measure_node_level(lr.f.grid, lr.f.field, p5.p[4], p5.w_out / 2);
    const std::int64_t R = p5.w_out / 2 + MEASURE_PAD_MM;
    const std::int64_t xmax = fdiv(p5.p[4].x + R - lr.f.grid.origin_mm, 4000) * 4000 + lr.f.grid.origin_mm;
    CHECK(m5 == 20000 - xmax / 50 - FREEBOARD_MM);
    SUBCASE("ribbon cells are skipped; an entry piece starts at S_meas + 300") {
        Grid g;
        for (int x = 0; x <= 13; ++x) {
            g.riv(x, 8, 0, 1, static_cast<std::uint32_t>(1024 * T + x));
        }
        g.accum[g.at(0, 8)] = static_cast<std::uint32_t>(T);
        g.ocean(14, 8);
        g.ocean(15, 8);
        const WaterInputs in = g.inputs();
        const Fine f = fine(16, 2000, [](std::int64_t, std::int64_t) { return 5000; });
        const WaterModel m = model(in, f);
        int entries = 0;
        for (const Piece& p : m.net.pieces) {
            if (p.kind == PieceKind::entry) {
                ++entries;
                CHECK(p.in == InKind::river);
                CHECK(m.net.has_channel[static_cast<std::size_t>(p.from)] == 0);
                CHECK(p.s_in == 5000);  // S_meas + 300 = (5000 - 300) + 300
            }
        }
        CHECK(entries == 1);
        std::size_t channel_cells = 0;
        for (std::uint8_t c : m.net.has_channel) {
            channel_cells += c;
        }
        CHECK(level_nodes(m.net).size() == channel_cells + 1);  // each channel cell's O and the entry's I
    }
}

TEST_CASE("U156 (spec U149): carving") {
    Piece p;
    p.kind = PieceKind::channel;
    p.depth_mm = 1000;
    p.w_in = p.w_out = 10000;
    p.s_in = p.s_out = 5000;
    for (int j = 0; j <= 4; ++j) {
        p.p[static_cast<std::size_t>(j)] = {4000 * j, 0};
    }
    const std::int64_t hc = 5000;
    // r4: at most CUT_MAX_MM above the level plus the water's depth; the
    // allowance falls 1:1 past hc + CUT_MAX_MM.
    CHECK(carve_piece_mm(p, {8000, 0}, 6500) == 4000);  // S - D at the centre
    CHECK(carve_piece_mm(p, {8000, 0}, 9000) == 4000);  // the bed is always cut to its profile
    CHECK(carve_piece_mm(p, {8000, 2500}, 6500) == 5000 - 1000 * (hc * hc - 2500 * 2500) / (hc * hc));
    CHECK(carve_piece_mm(p, {8000, hc + 1000}, 6500) == 6000);   // the 45 degree bank
    CHECK(carve_piece_mm(p, {8000, hc + 1000}, 9000) == 7000);   // capped at 2 m
    CHECK(carve_piece_mm(p, {8000, hc + 3000}, 20000) == 19000); // 1 m past the bank's top: 1 m
    CHECK(carve_piece_mm(p, {8000, hc + 4000}, 20000) == 20000); // nothing from hc + 4 m
    CHECK(carve_piece_mm(p, {8000, 0}, 3000) == 3000);            // never raises
    Piece rib = p;
    rib.kind = PieceKind::ribbon;
    CHECK(carve_piece_mm(rib, {8000, 0}, 9000) == 9000);
    Piece entry = p;
    entry.kind = PieceKind::entry;
    CHECK(carve_piece_mm(entry, {0, 0}, 6000) == 5000);         // De 0 at I
    CHECK(carve_piece_mm(entry, {4000, 0}, 6000) == 4500);      // half at P1
    CHECK(carve_piece_mm(entry, {8000, 0}, 6000) == 4000);      // full from P2
    SUBCASE("the min over pieces is independent of their order; the model's index finds them all") {
        LakeRiver lr;
        const WaterModel& m = lr.m;
        for (int y = 0; y < m.grid.v; y += 3) {
            for (int x = 0; x < m.grid.v; x += 3) {
                const PointMm v = m.vertex_mm(x, y);
                const std::int64_t u = lr.f.field(x, y);
                std::int64_t a = u;
                for (const Piece& q : m.net.pieces) {
                    a = std::min(a, carve_piece_mm(q, v, u));
                }
                std::int64_t b = u;
                for (auto it = m.net.pieces.rbegin(); it != m.net.pieces.rend(); ++it) {
                    b = std::min(b, carve_piece_mm(*it, v, u));
                }
                CHECK(a == b);
                CHECK(m.carve_mm(v, u) == a);
            }
        }
    }
}

TEST_CASE("U157 (spec U150): lake beds") {
    Grid g(16, 120);
    g.lakec(7, 7, 1, 60, 40);
    g.lakec(8, 7, 1, 60, 40);
    const WaterInputs in = g.inputs();
    const Lakes lakes = build_lakes(in);
    REQUIRE(lakes.lakes.size() == 1);
    CHECK(lakes.lakes[0].level_mm == 10000);
    const std::vector<std::int32_t> hd = coarse_decimetres(g.e, std::span<const std::uint16_t>());
    CHECK(hd[g.at(7, 7)] == 60);
    for (int dir : {-1, 1}) {
        constexpr int f = 4;
        bool below = false;
        bool above = false;
        for (int k = 0; k <= 2 * f; ++k) {
            const int xf = (dir < 0 ? 7 : 8) * f + dir * k;
            const std::int64_t h = upsample_mm(hd, 16, f, xf, 7 * f);
            below = below || h < lakes.lakes[0].level_mm;
            above = above || h > lakes.lakes[0].level_mm;
        }
        CHECK(below);
        CHECK(above);
    }
    SUBCASE("grouping without the lake layer; stained") {
        Grid h(16, 120);
        h.lakec(3, 3, 0, 50, 10);
        h.lakec(4, 3, 0, 50, 10);
        h.lakec(9, 9, 0, 50, 10);
        for (int y = 2; y <= 4; ++y) {
            for (int x = 2; x <= 5; ++x) {
                if (h.water[h.at(x, y)] == 0) {
                    h.type[h.at(x, y)] = 4;  // marsh
                }
            }
        }
        WaterInputs hi = h.inputs();
        hi.lake = {};
        const Lakes l2 = build_lakes(hi);
        REQUIRE(l2.lakes.size() == 2);
        CHECK(l2.lakes[0].cells == 2);
        CHECK(l2.lakes[0].stained);
        CHECK_FALSE(l2.lakes[1].stained);
    }
}

TEST_CASE("U158 (spec U151): the level grid and water_level") {
    LakeRiver lr;
    const WaterModel& m = lr.m;
    const std::int64_t L = 100 * (150 + 20);
    CHECK(m.level_at_vertex(1 * 4, 8 * 4) == L);
    CHECK(m.level_at_vertex(2 * 4, 8 * 4) == L);  // lakes win over rivers
    const Piece& p = piece_of(m.net, lr.g.at(6, 8));
    const PointMm C = p.p[2];
    const int xf = static_cast<int>((C.x - m.grid.origin_mm) / m.grid.s_mm);
    const int yf = static_cast<int>((C.z - m.grid.origin_mm) / m.grid.s_mm);
    CHECK(m.level_at_vertex(xf, yf) == level_at(p, piece_hit(p, m.vertex_mm(xf, yf))));
    CHECK(m.level_at_vertex(xf, 1) == NO_LEVEL);
    const float X = static_cast<float>(C.x) / 1000.0f;
    const float Z = static_cast<float>(C.z) / 1000.0f;
    const std::optional<float> wl = m.water_level(lr.f.drawn, X, Z);
    REQUIRE(wl);
    CHECK(*wl == doctest::Approx(static_cast<double>(static_cast<float>(m.level_at_vertex(xf, yf)) / 1000.0f)));
    CHECK_FALSE(m.water_level(lr.f.drawn, X, -40.0f));
    const Fine low = fine(16, 4000, [](std::int64_t, std::int64_t) { return -3000; });
    const std::optional<float> sea = m.water_level(low.drawn, X, -40.0f);
    REQUIRE(sea);
    CHECK(*sea == 0.0f);
    // The triangle rule: vertices whose uncarved field is below 0 drop it,
    // but for the mouth's cross-fade (r3 D), where the river fades out.
    const WaterMeshData a = inland_tile(m, lr.f.field, 0, 0, 0);
    const WaterMeshData b = inland_tile(m, [](int, int) { return std::int64_t{-1}; }, 0, 0, 0);
    CHECK_FALSE(a.indices.empty());
    CHECK(b.vertex_count() < a.vertex_count() / 4);
    for (std::size_t k = 0; k < b.vertex_count(); ++k) {
        CHECK(b.alpha[k] < 1.0f);
        CHECK(b.uv[2 * k + 1] == doctest::Approx(1.0));  // the sea's look
    }
    const WaterMeshData c = inland_tile(m, lr.f.field, 0, 0, 1);
    CHECK(c.vertex_count() < a.vertex_count());
    for (std::size_t k = 0; k < c.vertex_count(); ++k) {
        const double x = (static_cast<double>(c.positions[3 * k]) * 1000.0 - static_cast<double>(m.grid.origin_mm)) / 16000.0;
        CHECK(std::fabs(x - std::round(x)) < 1e-6);
    }
}

TEST_CASE("U159 (spec U152): bed paint and the wet band") {
    LakeRiver lr;
    const WaterModel& m = lr.m;
    const Piece& p = piece_of(m.net, lr.g.at(6, 8));
    const std::int64_t hc = width_at(p, piece_hit(p, p.p[2])) / 2;
    BedPaint b = bed_paint(m, p.p[2]);
    CHECK(b.kind == BedPaint::Kind::base);
    CHECK(b.rgb == GRAVEL_RGB);
    b = bed_paint(m, {p.p[2].x, p.p[2].z + hc + 1000});
    CHECK(b.kind == BedPaint::Kind::overlay);
    CHECK(b.blend == 128);
    CHECK(bed_paint(m, {p.p[2].x, p.p[2].z + hc + 3000}).kind == BedPaint::Kind::none);
    std::uint32_t control = (2u << 27) | (2u << 22);
    std::uint8_t rgba[4] = {200, 200, 200, 128};
    const int xf = static_cast<int>((p.p[2].x - m.grid.origin_mm) / m.grid.s_mm);
    const int yf = static_cast<int>((p.p[2].z - m.grid.origin_mm) / m.grid.s_mm);
    apply_water_ground(m, xf, yf, 50000, &control, rgba);
    CHECK(control == ((13u << 27) | (13u << 22)));
    CHECK(rgba[0] == wet_byte(0x7A, 191));
    CHECK(rgba[3] == 128);
    Grid dry;
    const WaterInputs di = dry.inputs();
    const Fine f = fine(16, 4000, [](std::int64_t, std::int64_t) { return 5000; });
    const WaterModel dm = model(di, f);
    CHECK(wet_band_m(dm, 3, 3, 300) == 191);
    CHECK(wet_band_m(dm, 3, 3, 550) == 191 + 32);
    CHECK(wet_band_m(dm, 3, 3, 800) == 255);
    CHECK(wet_band_m(dm, 3, 3, 801) == 255);
    std::uint32_t c2 = 0x12345678u;
    std::uint8_t px[4] = {100, 100, 100, 7};
    apply_water_ground(dm, 3, 3, 400, &c2, px);
    CHECK(c2 == 0x12345678u);  // the control is unchanged by the band
    CHECK(px[0] == wet_byte(100, wet_band_m(dm, 3, 3, 400)));
    SUBCASE("ribbon bed blend") {
        Grid g = straight(1, 9, static_cast<std::uint32_t>(T), 1);
        const WaterInputs in = g.inputs();
        const WaterModel rm = model(in, f);
        const Piece& rp = piece_of(rm.net, g.at(1, 8));
        REQUIRE(rp.kind == PieceKind::ribbon);
        const BedPaint rb = bed_paint(rm, rp.p[0]);
        CHECK(rb.kind == BedPaint::Kind::overlay);
        CHECK(rb.blend == static_cast<std::uint32_t>(128 * 400 / 4000));
        const int rx = static_cast<int>((rp.p[0].x - rm.grid.origin_mm) / 4000);
        const int ry = static_cast<int>((rp.p[0].z - rm.grid.origin_mm) / 4000);
        std::uint32_t rock = (9u << 27) | (11u << 22) | (255u << 14);
        apply_water_ground(rm, rx, ry, 50000, &rock, nullptr);
        CHECK(rock == ((9u << 27) | (11u << 22) | (255u << 14)));  // a stronger overlay keeps its slot
        std::uint32_t plain = (2u << 27) | (2u << 22);
        apply_water_ground(rm, rx, ry, 50000, &plain, nullptr);
        CHECK(plain == ((2u << 27) | (13u << 22) | (12u << 14)));
        // r4: at a source the spring's wet patch may be wetter still.
        CHECK(wet_band_m(rm, rx, ry, 50000) <= static_cast<std::uint32_t>(255 - 64 * 400 / 4000));
    }
}

TEST_CASE("U160 (spec U153): what stays out of the water") {
    CHECK(filter_keeps(FilterKind::tree, FilterPoint{}));
    FilterPoint p;
    p.depth = -0.4f;
    CHECK_FALSE(filter_keeps(FilterKind::tree, p));
    CHECK(filter_keeps(FilterKind::cover, p));
    p.depth = -0.6f;
    CHECK(filter_keeps(FilterKind::tree, p));
    p.depth = 0.5f;
    CHECK_FALSE(filter_keeps(FilterKind::cover, p));
    CHECK(filter_keeps(FilterKind::reed, p));
    p.depth = 0.61f;
    CHECK_FALSE(filter_keeps(FilterKind::reed, p));
    CHECK(filter_keeps(FilterKind::boulder, p));
    FilterPoint sea;
    sea.depth = 0.1f;
    sea.on_sea = true;
    CHECK_FALSE(filter_keeps(FilterKind::reed, sea));
    FilterPoint ch;
    ch.channel = std::array<std::int64_t, 2>{5000 + 1499, 5000};
    CHECK_FALSE(filter_keeps(FilterKind::tree, ch));
    ch.channel = std::array<std::int64_t, 2>{5000 + 1500, 5000};
    CHECK(filter_keeps(FilterKind::tree, ch));
    FilterPoint rb;
    rb.ribbon = std::array<std::int64_t, 2>{200 + 599, 200};
    CHECK_FALSE(filter_keeps(FilterKind::tree, rb));
    rb.ribbon = std::array<std::int64_t, 2>{200 + 600, 200};
    CHECK(filter_keeps(FilterKind::tree, rb));
    rb.ribbon = std::array<std::int64_t, 2>{199, 200};
    CHECK_FALSE(filter_keeps(FilterKind::cover, rb));
    rb.ribbon = std::array<std::int64_t, 2>{200 + REED_RIBBON_CLEAR_MM - 1, 200};
    CHECK_FALSE(filter_keeps(FilterKind::reed, rb));
    rb.ribbon = std::array<std::int64_t, 2>{200 + REED_RIBBON_CLEAR_MM, 200};
    CHECK(filter_keeps(FilterKind::reed, rb));
    rb.ribbon = std::array<std::int64_t, 2>{200 + COVER_RIBBON_CLEAR_MM - 1, 200};
    CHECK_FALSE(filter_keeps(FilterKind::cover, rb));
    LakeRiver lr;
    const WaterFilter wf{&lr.m, &lr.f.drawn};
    const Piece& q = piece_of(lr.m.net, lr.g.at(6, 8));
    const float X = static_cast<float>(q.p[2].x) / 1000.0f;
    const float Z = static_cast<float>(q.p[2].z) / 1000.0f;
    CHECK_FALSE(wf.keep(FilterKind::tree, X, Z));
    CHECK(wf.keep(FilterKind::boulder, X, Z));
    CHECK(wf.keep(FilterKind::tree, X, Z - 40.0f));
}

TEST_CASE("U261 V3D-12 r18: trees and cover stay off a ribbon's level surface on a low bank") {
    FilterPoint rb;
    const std::int64_t hw = 3600;
    // 1.2 m past the half width (r9's 600 mm passed it): the strip's surface
    // 0.24 m over the trunk's ground (the 2048 headset run's tree).
    rb.ribbon = std::array<std::int64_t, 2>{hw + 1200, hw};
    rb.ribbon_rise = 0.24f;
    CHECK_FALSE(filter_keeps(FilterKind::tree, rb));
    CHECK_FALSE(filter_keeps(FilterKind::cover, rb));
    CHECK(filter_keeps(FilterKind::reed, rb));  // reeds stand in shallow water
    // Within 0.5 m above the surface a tree still goes (the depth rule of
    // inland water); cover only when the surface is over its ground.
    rb.ribbon_rise = -0.45f;
    CHECK_FALSE(filter_keeps(FilterKind::tree, rb));
    CHECK(filter_keeps(FilterKind::cover, rb));
    rb.ribbon_rise = -0.5f;
    CHECK(filter_keeps(FilterKind::tree, rb));
    // A bank that rises above the strip keeps its trees, and past the reach
    // the level surface has ended (r6 A).
    rb.ribbon_rise = 0.3f;
    rb.ribbon = std::array<std::int64_t, 2>{hw + RIBBON_REACH_MM + RIBBON_REACH_CLEAR_MM, hw};
    CHECK(filter_keeps(FilterKind::tree, rb));
    rb.ribbon = std::array<std::int64_t, 2>{hw + RIBBON_REACH_MM, hw};
    CHECK(filter_keeps(FilterKind::cover, rb));
    rb.ribbon = std::array<std::int64_t, 2>{hw + RIBBON_REACH_MM - 1, hw};
    CHECK_FALSE(filter_keeps(FilterKind::cover, rb));
    // No level on the piece: the rules of r9 alone.
    rb.ribbon_rise.reset();
    rb.ribbon = std::array<std::int64_t, 2>{hw + 1200, hw};
    CHECK(filter_keeps(FilterKind::tree, rb));
    CHECK(filter_keeps(FilterKind::cover, rb));
}

TEST_CASE("U161 (spec U154): camera floors and wading") {
    CHECK(fly_floor_ground(10.0f, std::nullopt, 2.0f) == 10.0f);
    CHECK(fly_floor_ground(10.0f, 12.0f, 2.0f) == doctest::Approx(static_cast<double>(10.3f)));
    CHECK(fly_floor_ground(10.0f, 10.5f, 2.0f) == 10.0f);
    CHECK(wade_support(10.0f, 11.0f) == 10.0f);
    CHECK(wade_support(10.0f, 12.0f) == doctest::Approx(static_cast<double>(10.6f)));
    CHECK(wade_support(10.0f, std::nullopt) == 10.0f);
    CHECK(marker_ground(10.0f, 10.5f) == 10.5f);
    CHECK(marker_ground(10.0f, 9.0f) == 10.0f);
}

TEST_CASE("U162 (spec U155): water_alpha and colours") {
    const float want[4][3] = {{0.10f, 0.28f, 0.63f}, {0.14f, 0.39f, 0.78f}, {0.18f, 0.49f, 0.86f}, {0.26f, 0.63f, 0.95f}};
    const float t[3] = {0.3f, 1.0f, 3.0f};
    for (int k = 0; k < 4; ++k) {
        for (int i = 0; i < 3; ++i) {
            CHECK(std::fabs(water_absorb(static_cast<WaterLook>(k), t[i]) - want[k][i]) <= 0.005f);
        }
    }
    CHECK(water_alpha(WaterLook::lake, 0.0f, 1.0f, 1.0f) == 0.0f);
    // r6 (headset feedback 4, D): shallow water at least 0.30 opaque from 0.10 m.
    CHECK(water_alpha(WaterLook::river, 0.10f, 0.0f, 1.0f) == doctest::Approx(static_cast<double>(0.30f)));
    CHECK(water_alpha(WaterLook::river, 0.30f, 0.0f, 1.0f) == doctest::Approx(static_cast<double>(0.30f)));
    CHECK(water_alpha(WaterLook::river, 0.05f, 0.0f, 1.0f) == doctest::Approx(static_cast<double>(std::max(water_absorb(WaterLook::river, 0.05f), 0.15f))));
    CHECK(water_alpha(WaterLook::sea, 10.0f, 0.02f, 0.5f) == doctest::Approx(static_cast<double>(0.5f * std::min(1.0f, water_absorb(WaterLook::sea, 10.0f) + 0.012f))));
    CHECK(ribbon_alpha(0.02f, 1.0f) == doctest::Approx(static_cast<double>(0.312f)));
    CHECK(ribbon_alpha(1.0f, 1.0f) == doctest::Approx(static_cast<double>(0.9f)));
    CHECK(water_fresnel(1.0f) == doctest::Approx(static_cast<double>(0.02f)));
    CHECK(water_colour(WaterLook::river, 0.0f, 0)[0] == doctest::Approx(static_cast<double>(0x5E / 255.0f)));
    CHECK(water_colour(WaterLook::sea, 1000.0f, 0x183878)[2] == doctest::Approx(static_cast<double>(0x78 / 255.0f)));
    CHECK(far_sea_weight(3000.0f) == 0.0f);
    CHECK(far_sea_weight(6000.0f) == doctest::Approx(0.5));
    CHECK(far_sea_weight(9000.0f) == 1.0f);
    CHECK(ribbon_roughness(0.37f, 0.37f) == doctest::Approx(static_cast<double>(0.10f)));
    CHECK(ribbon_roughness(3.0f, 0.37f) == doctest::Approx(static_cast<double>(0.22f)));
    CHECK(WATER_COLOURS[3].shallow == 0x6E6844u);
    CHECK(WATER_COLOURS[1].deep == 0x1C3440u);
}

TEST_CASE("U163 (spec U156): options, places and texts") {
    CHECK(parse_look_v3d11("water"));
    CHECK_FALSE(parse_look_v3d11("sea"));
    CHECK(look_v3d11_refusal("sea") == "--look-v3d11 sea: water");
    CHECK(parse_at_water("join") == AtWater::join);
    CHECK_FALSE(parse_at_water("pond"));
    CHECK(at_water_refusal("pond") == "--at-water pond: beach, river, lake, mouth, stream or join");
    CHECK(parse_water_time("0"));
    CHECK(parse_water_time("3600"));
    CHECK_FALSE(parse_water_time("3601"));
    CHECK(water_time_refusal("x") == "--water-time x: 0 to 3600");
    CHECK_FALSE(parse_water_fade("299"));
    CHECK(*parse_water_fade("800") == 800.0f);
    CHECK(water_fade_refusal("1") == "--water-fade 1: 300 to 3000");
    CHECK(parse_water_glint_soft("soft") == true);
    CHECK(parse_water_glint_soft("sharp") == false);
    CHECK_FALSE(parse_water_glint_soft("dull"));
    CHECK(water_glint_refusal("dull") == "--water-glint dull: sharp or soft");
    CHECK(std::string(AT_WATER_CONFLICT).find("--at-water cannot be combined with --at,") == 0);
    CHECK(water_hud_text(1.25f, "river class 6", std::nullopt) == ", water 1.2 m deep (river class 6)");
    CHECK(water_hud_text(std::nullopt, "", 0.4f) == ", stream 0.4 m wide");
    CHECK(water_hud_text(-1.0f, "", std::nullopt).empty());
    SUBCASE("places") {
        LakeRiver lr;
        lr.g.e[lr.g.at(11, 7)] = 20;
        const WaterInputs in = lr.g.inputs();
        const std::optional<WaterPlace> beach = at_water_place(AtWater::beach, in, lr.m);
        REQUIRE(beach);
        CHECK(beach->x == 11);
        CHECK(beach->y == 7);
        CHECK(beach->heading_deg == doctest::Approx(90.0));
        const std::optional<WaterPlace> river = at_water_place(AtWater::river, in, lr.m);
        REQUIRE(river);
        CHECK(river->x == 8);
        CHECK(river->y == 8);
        CHECK(river->cam_z < static_cast<float>(cell_centre_mm(16, 8, 8).z) / 1000.0f);  // left of an eastward flow: north
        CHECK(river->heading_deg == doctest::Approx(180.0));
        const std::optional<WaterPlace> mouth = at_water_place(AtWater::mouth, in, lr.m);
        REQUIRE(mouth);
        CHECK(mouth->x == 6);
        CHECK(mouth->heading_deg == doctest::Approx(90.0));
        const std::optional<WaterPlace> lake = at_water_place(AtWater::lake, in, lr.m);
        REQUIRE(lake);
        CHECK(lake->x == 1);
        CHECK(lake->y == 7);  // (1, 7) and (1, 9) tie on distance; the smaller row
        CHECK(lake->heading_deg == doctest::Approx(180.0));
        CHECK_FALSE(at_water_place(AtWater::join, in, lr.m));
        CHECK(at_water_line(AtWater::stream, std::nullopt) == "at-water stream: none in this world");
        CHECK(at_water_line(AtWater::river, river) == "at-water river: cell (8, 8), heading 180");
        CHECK(water_status_text(lr.m) ==
              "water: sea, 1 lakes, 11 river pieces (10 channel, 1 ribbon; classes 1 to 6), wind toward NE (assumed)");
    }
}

TEST_CASE("U164 (spec U157): the normal texture") {
    const std::vector<std::uint8_t> tex = water_normal_texture();
    REQUIRE(tex.size() == 4u * 256u * 256u);
    for (std::size_t k = 0; k < tex.size(); k += 4) {
        const double x = (tex[k] - 128) / 127.0, y = (tex[k + 1] - 128) / 127.0, z = (tex[k + 2] - 128) / 127.0;
        CHECK(std::fabs(std::sqrt(x * x + y * y + z * z) - 1.0) <= 3.0 / 127.0);
        CHECK(tex[k + 3] == 255);
    }
    int edge = 0;
    int inner = 0;
    for (int x = 0; x < 256; ++x) {
        edge = std::max(edge, std::abs(tex[static_cast<std::size_t>(4 * x)] - tex[static_cast<std::size_t>(4 * (255 * 256 + x))]));
        for (int y = 1; y < 256; ++y) {
            inner = std::max(inner, std::abs(tex[static_cast<std::size_t>(4 * (y * 256 + x))] - tex[static_cast<std::size_t>(4 * ((y - 1) * 256 + x))]));
        }
    }
    CHECK(edge <= inner);
    MESSAGE("water normal texture FNV-1a 64: " << fnv1a64(tex.data(), tex.size()));
}

TEST_CASE("U165 (spec U158): the taper") {
    Grid g;
    g.riv(2, 2, 0, 1, 489);  // a source, east
    g.riv(3, 2, 1, 1, 500);  // south-east (diagonal)
    g.riv(4, 3, 0, 1, 520);
    g.riv(4, 2, 2, 1, 490);  // a second source, south into (4, 3)
    g.ocean(5, 3);
    const WaterInputs in = g.inputs();
    const RiverNet net = trace_rivers(in, build_lakes(in), 4000);
    CHECK(net.threshold == 489);
    CHECK(net.u_out[g.at(2, 2)] == HALF_ORTH_MM);
    CHECK(net.u_out[g.at(3, 2)] == HALF_ORTH_MM + HALF_ORTH_MM + HALF_DIAG_MM);
    const std::int64_t via_diag = net.u_out[g.at(3, 2)] + HALF_DIAG_MM + HALF_ORTH_MM;
    const std::int64_t via_north = net.u_out[g.at(4, 2)] + HALF_ORTH_MM + HALF_ORTH_MM;
    CHECK(net.u_out[g.at(4, 3)] == std::max(via_diag, via_north));
    CHECK(piece_of(net, g.at(2, 2)).w_in == 400);
    CHECK(node_width_mm(489, 489, TAPER_MM) == 2000);
    CHECK(node_width_mm(489, 489, 10 * TAPER_MM) == 2000);
    for (const Piece& p : net.pieces) {
        CHECK(p.w_out >= p.w_in);
    }
    LakeRiver lr;
    CHECK(piece_of(lr.m.net, lr.g.at(2, 8)).w_in == node_width_mm(T * 64 + 2, T, TAPER_MM));
}

TEST_CASE("U166 (spec U159): ribbon sections") {
    Piece p;
    p.p = {PointMm{0, 0}, PointMm{5500, 1500}, PointMm{11000, 3000}, PointMm{16500, 6000}, PointMm{22000, 9500}};
    FieldGrid grid;
    grid.v = 64;
    grid.s_mm = 4000;
    grid.origin_mm = -128000;
    const std::vector<PointMm> s = ribbon_sections(p, grid);
    CHECK(s.front() == p.p[0]);
    CHECK(s.back() == p.p[4]);
    CHECK(std::count(s.begin(), s.end(), p.p[4]) == 1);
    for (std::size_t i = 1; i < s.size(); ++i) {
        CHECK(std::hypot(static_cast<double>(s[i].x - s[i - 1].x), static_cast<double>(s[i].z - s[i - 1].z)) <= 1000.0);
    }
    std::set<std::int64_t> xs;
    for (const PointMm& q : s) {
        if ((q.x - grid.origin_mm) % 4000 == 0) {
            xs.insert(q.x);
        }
    }
    for (std::int64_t x = 4000; x < 22000; x += 4000) {
        CHECK(xs.count(x) == 1);
    }
    int diag = 0;
    for (const PointMm& q : s) {
        diag += ((q.x - q.z) % 4000 == 0) ? 1 : 0;
    }
    CHECK(diag >= 3);
    const Fine f = fine(16, 4000, [](std::int64_t x, std::int64_t z) { return 3000 + x / 7 + z / 11; });
    const GroundFn ground = [&f](float X, float Z) { return ground_drawn(f.drawn, X, Z); };
    for (const PointMm& q : s) {
        const RibbonSection rs = ribbon_across(q, {0.0f, -1.0f}, 200, 1.0f, ground, 0);
        CHECK(rs.pos[2][1] == doctest::Approx(static_cast<double>(ground(rs.pos[2][0], rs.pos[2][2]) + ribbon_depth_m(400))));  // r4
    }
}

TEST_CASE("U167 (spec U160): ribbon across") {
    const GroundFn slope = [](float X, float) { return X; };  // 1:1 across, rising with the normal
    const float depth = ribbon_depth_m(600);
    CHECK(depth == doctest::Approx(static_cast<double>(0.078f)));
    // r6 (headset feedback 4, A and B): L = max(level, ground) + depth at the
    // centre, level across to +-hw; each soft edge lies one step past the
    // first sample where the ground reaches L (at L, alpha 1: under the bank),
    // else at the reach (RIBBON_EDGE_RUN depth) on the ground less
    // RIBBON_EDGE_UNDER_M with alpha 0 (the water thins out on a low bank).
    auto check = [&](const RibbonSection& rs, float L, float dep, float op, float hw) {
        const float reach = std::clamp(RIBBON_EDGE_RUN * dep, 0.15f, 2.5f);
        const float step = reach / static_cast<float>(RIBBON_EDGE_STEPS);
        const auto last = static_cast<std::size_t>(rs.count - 1);
        // The bank side (+): the first sample hw + step is above L.
        CHECK(rs.pos[last][0] == doctest::Approx(static_cast<double>(hw + 2.0f * step)));
        CHECK(rs.pos[last][1] == doctest::Approx(static_cast<double>(L)));
        CHECK(rs.alpha[last] == doctest::Approx(static_cast<double>(op)));
        // The low side (-): no bank, the water thins to the ground at the reach.
        CHECK(rs.pos[0][0] == doctest::Approx(static_cast<double>(-(hw + reach))));
        CHECK(rs.pos[0][1] == doctest::Approx(static_cast<double>(-(hw + reach) - RIBBON_EDGE_UNDER_M)));
        CHECK(rs.alpha[0] == 0.0f);
        for (std::size_t i = 1; i < last; ++i) {
            CHECK(rs.pos[i][1] == doctest::Approx(static_cast<double>(L)));  // level across
            CHECK(rs.alpha[i] == doctest::Approx(static_cast<double>(op)));
            CHECK(rs.thick[i] == doctest::Approx(static_cast<double>(L - rs.pos[i][0])));
        }
        for (std::size_t i = 0; i <= last; ++i) {
            CHECK(rs.off[i] == doctest::Approx(static_cast<double>(rs.pos[i][0])));
        }
        CHECK(rs.thick[last] < 0.0f);  // the edge under the bank
    };
    const RibbonSection rs = ribbon_across({0, 0}, {1.0f, 0.0f}, 300, 0.8f, slope, 0);
    CHECK(rs.count == 5);
    CHECK(rs.pos[1][0] == doctest::Approx(static_cast<double>(-0.30f)));
    CHECK(rs.pos[2][0] == doctest::Approx(0.0));
    CHECK(rs.pos[3][0] == doctest::Approx(static_cast<double>(0.30f)));
    check(rs, depth, depth, 0.8f, 0.3f);
    // r3 C: at a level above the ground the centre lies on it plus the depth.
    const RibbonSection lv = ribbon_across({0, 0}, {1.0f, 0.0f}, 300, 1.0f, slope, 0, 0.1f);
    CHECK(lv.pos[2][1] == doctest::Approx(static_cast<double>(0.1f + depth)));
    check(lv, 0.1f + depth, depth, 1.0f, 0.3f);
    // r3 F: narrow strips have four vertices across, no centre.
    const RibbonSection nr = ribbon_across({0, 0}, {1.0f, 0.0f}, 300, 1.0f, slope, 0, std::nullopt, true);
    CHECK(nr.count == 4);
    CHECK(nr.pos[1][0] == doctest::Approx(static_cast<double>(-0.30f)));
    CHECK(nr.pos[2][0] == doctest::Approx(static_cast<double>(0.30f)));
    check(nr, depth, depth, 1.0f, 0.3f);
    CHECK(ribbon_speed(1, 1.0f, 1.0f) == doctest::Approx(3.0));
    CHECK(ribbon_speed(1, 0.0f, 1.0f) == doctest::Approx(static_cast<double>(0.37f)));
    const RibbonSection l1 = ribbon_across({0, 0}, {1.0f, 0.0f}, 300, 1.0f, slope, 1);
    CHECK(l1.count == 3);
    CHECK(l1.alpha[1] == 1.0f);
    CHECK(l1.alpha[0] == 0.0f);
    CHECK(l1.pos[1][1] == doctest::Approx(static_cast<double>(RIBBON_LIFT_LOD1_M)));
    check(l1, RIBBON_LIFT_LOD1_M, RIBBON_LIFT_LOD1_M, 1.0f, 0.3f);
}

TEST_CASE("U168 (spec U161): ribbon ends, the entry cross-fade and the bands") {
    Grid g;
    for (int x = 0; x <= 13; ++x) {
        g.riv(x, 8, 0, 1, static_cast<std::uint32_t>(1024 * T + x));
    }
    g.accum[g.at(0, 8)] = static_cast<std::uint32_t>(T);
    g.ocean(14, 8);
    g.ocean(15, 8);
    const WaterInputs in = g.inputs();
    const Fine f = fine(16, 2000, [](std::int64_t x, std::int64_t) { return 9000 - x / 20; });
    const WaterModel m = model(in, f);
    const Piece* entry = nullptr;
    for (const Piece& p : m.net.pieces) {
        if (p.kind == PieceKind::entry) {
            entry = &p;
        }
    }
    REQUIRE(entry != nullptr);
    const PieceHit hi = piece_hit(*entry, entry->p[0]);
    CHECK(entry->w_in == width_at(*entry, hi));
    CHECK(2 * (width_at(*entry, hi) / 2) >= entry->w_in - 1);  // ribbon w(I) and channel 2 hc agree within 1 mm
    // The upstream ribbon ends at the same node: its w_out is the entry's w_in.
    const Piece& up = piece_of(m.net, static_cast<std::size_t>(entry->from));
    CHECK(up.w_out == entry->w_in);
    CHECK(up.p[4] == entry->p[0]);
    // The entry's strip: alpha 1 at P0 falling to 0 at P2.
    const WaterMeshData d = ribbon_tile(m, f.drawn, 0, 0, 2, 0);
    REQUIRE_FALSE(d.indices.empty());
    bool zero_at_p2 = false;
    bool one_at_p0 = false;
    const float p2x = static_cast<float>(entry->p[2].x) / 1000.0f;
    const float p0x = static_cast<float>(entry->p[0].x) / 1000.0f;
    for (std::size_t k = 0; k < d.vertex_count(); k += 5) {
        if (std::fabs(d.positions[3 * (k + 2)] - p2x) < 1e-3f) {
            zero_at_p2 = zero_at_p2 || d.alpha[k + 2] == 0.0f;
        }
        if (std::fabs(d.positions[3 * (k + 2)] - p0x) < 1e-3f) {
            one_at_p0 = one_at_p0 || d.alpha[k + 2] == 1.0f;
        }
    }
    CHECK(zero_at_p2);
    CHECK(one_at_p0);
    // Under the sea: no ribbon centre where the water level reaches the ground.
    Grid sg = straight(2, 6, static_cast<std::uint32_t>(T), 1);
    const WaterInputs sin = sg.inputs();
    const Fine sf = fine(16, 4000, [](std::int64_t x, std::int64_t) { return x < -36000 ? 4000 : -2000; });
    const WaterModel sm = model(sin, sf);
    const WaterMeshData r = ribbon_tile(sm, sf.drawn, 0, 0, 0, 0);
    REQUIRE_FALSE(r.indices.empty());
    bool faded = false;
    REQUIRE(r.section_first.size() == r.section_count.size());
    for (std::size_t sct = 0; sct < r.section_first.size(); ++sct) {
        const std::size_t k = r.section_first[sct] + 1;  // an inner vertex (narrow: four across)
        CHECK(r.section_count[sct] == 4);
        const float X = 0.5f * (r.positions[3 * k] + r.positions[3 * (k + 1)]);
        const float Z = 0.5f * (r.positions[3 * k + 2] + r.positions[3 * (k + 1) + 2]);
        // r10 (headset feedback 6): the strip ends on the first covered
        // section, drawn at alpha 0 on the other water's level.
        if (r.alpha[k] == 0.0f && r.alpha[k + 1] == 0.0f) {
            continue;
        }
        const std::optional<float> lv = sm.water_level(sf.drawn, X, Z);
        CHECK_FALSE((lv && *lv >= ground_drawn(sf.drawn, X, Z)));
        faded = faded || (r.alpha[k] > 0.0f && r.alpha[k] < 1.0f);
    }
    CHECK(faded);  // the 4 m fade before the drop
    Piece bp;
    bp.w_out = 999;
    CHECK(ribbon_band(bp) == 0);
    bp.w_out = 1000;
    CHECK(ribbon_band(bp) == 1);
    bp.w_out = 3000;
    CHECK(ribbon_band(bp) == 2);
    CHECK(ribbon_band_range(0, false) == 600.0f);
    CHECK(ribbon_band_range(1, false) == 1500.0f);
    CHECK(ribbon_band_range(2, false) == 2500.0f);
    CHECK(ribbon_band_range(0, true) == 400.0f);
    CHECK(ribbon_band_range(1, true) == 800.0f);
    CHECK(ribbon_band_range(2, true) == 1200.0f);
    const WaterMeshData l1 = ribbon_tile(sm, sf.drawn, 0, 0, 0, 1);
    CHECK(l1.vertex_count() % 3 == 0);
    // r3 F: LOD 0 keeps only the sections a straight strip would miss; r5:
    // a narrow stream's wobble and width keep more of them.
    CHECK(r.vertex_count() <= 4 * l1.vertex_count());
    for (const std::uint8_t c : l1.section_count) {
        CHECK(c == 3);
    }
}

TEST_CASE("U170 V3D-12 5.1, 5.3, 6.2: the shader's text, the level values and the wind vector") {
    const std::string code = water_shader_code();
    CHECK(code.find("hint_depth_texture") == std::string::npos);  // r3 A: thickness from data
    CHECK(code.find("uniform sampler2D sea_tex") != std::string::npos);
    CHECK(code.find("CUSTOM1") != std::string::npos);
    CHECK(code.find("hint_screen_texture") == std::string::npos);
    CHECK(code.find("blend_mix") != std::string::npos);
    CHECK(code.find("depth_draw_never") != std::string::npos);
    CHECK(code.find("cull_back") != std::string::npos);
    CHECK(code.find("unshaded") == std::string::npos);
    CHECK(code.find("SCREEN_TEXTURE") == std::string::npos);
    CHECK(code.find("global uniform vec3 unmapped_camera") != std::string::npos);
    const WaterQuality flat = water_quality(1500, false);
    const WaterQuality vr = water_quality(800, true);
    CHECK(flat.fade_end == 1500.0f);
    CHECK(flat.rough_floor == 0.0f);
    CHECK(vr.fade_end == 800.0f);
    CHECK(vr.rough_floor == doctest::Approx(static_cast<double>(0.10f)));
    const auto e = wind_vector(0);
    CHECK(e[0] == doctest::Approx(1.0));
    CHECK(e[1] == doctest::Approx(0.0));
    const auto ne = wind_vector(7);  // NE: x east, z north (negative)
    CHECK(ne[0] == doctest::Approx(static_cast<double>(0.7071068f)));
    CHECK(ne[1] == doctest::Approx(static_cast<double>(-0.7071068f)));
}

TEST_CASE("U171 V3D-12 3.8 rule 6 as built: ribbon_mesh and the buckets give ribbon_tile's data, with each piece's anchor and LOD") {
    Grid g = straight(2, 6, static_cast<std::uint32_t>(T), 1);
    const WaterInputs in = g.inputs();
    const Fine f = fine(16, 4000, [](std::int64_t x, std::int64_t) { return 9000 - x / 20; });
    const WaterModel m = model(in, f);
    const auto buckets = ribbon_buckets(m);
    const int tiles = surface_tiles(m);
    REQUIRE(buckets.size() == static_cast<std::size_t>(tiles * tiles * 3));
    std::size_t listed = 0;
    for (const auto& b : buckets) {
        listed += b.size();
    }
    const auto not_channel = std::count_if(m.net.pieces.begin(), m.net.pieces.end(), [](const Piece& p) { return p.kind != PieceKind::channel; });
    CHECK(listed == static_cast<std::size_t>(not_channel));
    CHECK(listed > 0);
    for (int lod = 0; lod < 2; ++lod) {
        for (int band = 0; band < 3; ++band) {
            const WaterMeshData a = ribbon_tile(m, f.drawn, 0, 0, band, lod);
            WaterMeshData b;
            ribbon_mesh(m, f.drawn, buckets[static_cast<std::size_t>(band)], lod, b);
            CHECK(a.positions == b.positions);
            CHECK(a.indices == b.indices);
            CHECK(a.alpha == b.alpha);
            REQUIRE(b.uv.size() == 2 * b.vertex_count());
            REQUIRE(b.uv2.size() == 2 * b.vertex_count());
            for (std::size_t k = 0; k < b.vertex_count(); ++k) {
                // r14: the LOD flag + MUD_UV_SPAN times the mud weight.
                CHECK(b.uv2[2 * k] >= static_cast<float>(lod));
                CHECK(b.uv2[2 * k] <= static_cast<float>(lod) + MUD_UV_SPAN + 1e-5f);
                CHECK(b.uv2[2 * k + 1] >= 0.37f);
            }
        }
    }
}

TEST_CASE("U172 V3D-12 8.3: the HUD's water under a point") {
    Grid g = straight(2, 6, static_cast<std::uint32_t>(T), 1);
    const WaterInputs in = g.inputs();
    const Fine f = fine(16, 4000, [](std::int64_t x, std::int64_t) { return 9000 - x / 20; });
    const WaterModel m = model(in, f);
    // On a ribbon's centre line: a stream of its width; far from it: nothing.
    const Piece* rib = nullptr;
    for (const Piece& p : m.net.pieces) {
        if (p.kind == PieceKind::ribbon) {
            rib = &p;
            break;
        }
    }
    REQUIRE(rib != nullptr);
    const float X = static_cast<float>(rib->p[2].x) / 1000.0f;
    const float Z = static_cast<float>(rib->p[2].z) / 1000.0f;
    const WaterHere h = water_here(m, f.drawn, X, Z);
    CHECK(!h.depth);
    REQUIRE(h.ribbon_width);
    CHECK(*h.ribbon_width == doctest::Approx(static_cast<double>(static_cast<float>(width_at(*rib, piece_hit(*rib, rib->p[2]))) / 1000.0f)));
    const WaterHere far = water_here(m, f.drawn, X, Z + 60.0f);
    CHECK(!far.depth);
    CHECK(!far.ribbon_width);
    CHECK(water_hud_text(h.depth, h.what, h.ribbon_width).rfind(", stream ", 0) == 0);
}

// --- r3 (headset feedback 1) ------------------------------------------------------------

namespace {

// A stream of ribbons (class 1, near T) along row 8 from x = 2 to 12 on a
// plane falling east 1 in 20, with a round pit of `depth` mm and radius
// `radius` mm centred on cell (7, 8).
struct PitStream {
    Grid g;
    WaterInputs in;
    Fine f;
    WaterModel m;
    PitStream(std::int64_t depth, std::int64_t radius, int n = 16)
        : g(n), f(fine(n, 4000, [depth, radius, n](std::int64_t x, std::int64_t z) {
              const std::int64_t cx = 16000 * (7 - n / 2);
              const std::int64_t r2 = (x - cx) * (x - cx) + z * z;
              const std::int64_t pit = r2 < radius * radius ? depth * (radius * radius - r2) / (radius * radius) : 0;
              return 50000 - x / 20 - pit;
          })) {
        for (int x = 2; x <= 12; ++x) {
            g.riv(x, 8, 0, 1, static_cast<std::uint32_t>(T + static_cast<std::int64_t>(x)));
        }
        in = g.inputs();
        m = model(in, f);
    }
    // The levels of the pieces of row 8, downstream order, as one path.
    std::vector<std::int64_t> path() const {
        std::vector<std::int64_t> out;
        for (int x = 2; x <= 12; ++x) {
            const std::size_t k = g.at(x, 8);
            for (std::uint32_t pi = m.net.first[k]; pi < m.net.first[k + 1]; ++pi) {
                for (std::uint32_t i = m.rl_first[pi]; i < m.rl_first[pi + 1]; ++i) {
                    out.push_back(m.rl_level[i]);
                }
            }
        }
        return out;
    }
};

}  // namespace

TEST_CASE("U173 V3D-12 r3 C: never rising, hollows and the drained path") {
    // A flat (falling) path is unchanged.
    const std::vector<std::int64_t> fall = {9000, 8800, 8500, 8100, 8000};
    CHECK(never_rising(fall, std::nullopt) == fall);
    CHECK(find_hollows(fall, never_rising(fall, std::nullopt), POOL_MIN_DEPTH_MM).empty());
    // A path through a pit: the level is the highest ground still ahead.
    const std::vector<std::int64_t> g = {5000, 4800, 4000, 3900, 4300, 4700, 4500, 4200};
    const std::vector<std::int64_t> L = never_rising(g, std::nullopt);
    CHECK(L == std::vector<std::int64_t>{5000, 4800, 4700, 4700, 4700, 4700, 4500, 4200});
    CHECK(never_rising(g, std::int64_t{4600}).back() == 4600);
    const std::vector<Hollow> hs = find_hollows(g, L, POOL_MIN_DEPTH_MM);
    REQUIRE(hs.size() == 1);
    CHECK(hs[0].a == 2);
    CHECK(hs[0].b == 5);
    CHECK(hs[0].deepest == 3);
    CHECK(hs[0].level == 4700);
    CHECK(hs[0].depth == 800);
    // A dip of 0.15 m or less is no hollow (the strip bridges it).
    const std::vector<std::int64_t> dip = {5000, 4900, 4760, 4800, 4700};
    CHECK(find_hollows(dip, never_rising(dip, std::nullopt), POOL_MIN_DEPTH_MM).empty());
    // A pool at the path's own level: no cut, the level is L.
    std::vector<std::uint8_t> none(g.size(), 0);
    std::vector<std::int64_t> seed(g.size(), NO_SEED);
    for (std::size_t i = 2; i < 5; ++i) {
        seed[i] = 4700;
    }
    std::vector<std::int64_t> level;
    std::vector<std::uint8_t> cut;
    CHECK_FALSE(drain_path(g, L, none, seed, std::nullopt, level, cut));
    CHECK(level == L);
    CHECK(std::count(cut.begin(), cut.end(), 1) == 0);
    // A pool whose 2D spill (4400) is under the path's rim: the rim is cut.
    for (std::size_t i = 2; i < 5; ++i) {
        seed[i] = 4400;
    }
    CHECK_FALSE(drain_path(g, L, none, seed, std::nullopt, level, cut));
    CHECK(level == std::vector<std::int64_t>{5000, 4800, 4400, 4400, 4400, 4400, 4400, 4200});
    CHECK(cut == std::vector<std::uint8_t>{0, 0, 0, 0, 0, 1, 1, 0});
    // Past the cap: the least ground so far, cut until the ground falls to it.
    std::vector<std::uint8_t> cap(g.size(), 0);
    for (std::size_t i = 2; i < 5; ++i) {
        cap[i] = 1;
    }
    std::fill(seed.begin(), seed.end(), NO_SEED);
    const std::optional<std::int64_t> still = drain_path(g, L, cap, seed, std::nullopt, level, cut);
    REQUIRE(still);
    CHECK(*still == 3900);  // still draining at the path's end
    CHECK(level == std::vector<std::int64_t>{5000, 4800, 4000, 3900, 3900, 3900, 3900, 3900});
    for (std::size_t i = 1; i < level.size(); ++i) {
        CHECK(level[i] <= level[i - 1]);
        CHECK(cut[i] == (g[i] > level[i] ? 1 : 0));
    }
    // Still draining at the end: D is carried on.
    const std::optional<std::int64_t> carry = drain_path(std::vector<std::int64_t>{5000, 4000, 4500}, std::vector<std::int64_t>{5000, 4500, 4500},
                                                         std::vector<std::uint8_t>{0, 1, 0}, std::vector<std::int64_t>(3, NO_SEED), std::nullopt, level, cut);
    REQUIRE(carry);
    CHECK(*carry == 4000);
}

TEST_CASE("U174 V3D-12 r3 C: the pool's priority flood") {
    // A 9 x 9 bowl, lowest at (4, 4), its rim at height 10 but for a saddle
    // at (4, 1) of height 6 that falls to 3 at (4, 0).
    const int v = 9;
    auto bowl = [](int x, int y) -> std::int64_t {
        if (x == 4 && y == 0) {
            return 3;  // beyond the saddle the ground falls away
        }
        if (x == 0 || y == 0 || x == 8 || y == 8) {
            return 20;
        }
        if (x == 4 && y == 1) {
            return 6;
        }
        if (x == 1 || y == 1 || x == 7 || y == 7) {
            return 10;
        }
        return std::max(std::abs(x - 4), std::abs(y - 4));  // 0 at the centre, 3 at the inner ring
    };
    auto free_ = [](int, int) { return false; };
    const Flood f = flood_pool(v, bowl, free_, 4, 4, 100, 8);
    REQUIRE(f.kind == Flood::Kind::pool);
    CHECK(f.level == 6);  // the saddle, not the rim
    CHECK(f.bottom == 0);
    CHECK(f.vertices.size() == 25);  // the 5 x 5 inside under 6
    CHECK(std::is_sorted(f.vertices.begin(), f.vertices.end()));
    // The stream's own spill caps the level.
    CHECK(flood_pool(v, bowl, free_, 4, 4, 2, 8).level == 2);
    // Past the cap (2 vertices across) and at other water.
    CHECK(flood_pool(v, bowl, free_, 4, 4, 100, 2).kind == Flood::Kind::capped);
    CHECK(flood_pool(v, bowl, [](int x, int) { return x == 6; }, 4, 4, 100, 8).kind == Flood::Kind::blocked);
}

TEST_CASE("U175 V3D-12 r3 C: a pool on a stream, a pit past the cap, a plain path") {
    // A pit 2 m deep and 20 m across: a pool at its spill, still water.
    PitStream pit(2000, 10000);
    CHECK(pit.m.pools == 1);
    CHECK(pit.m.hollows_cut == 0);
    REQUIRE(pit.m.deepest_pool);
    const std::int64_t cx = 16000 * (7 - 8);
    const int xf = static_cast<int>((cx - pit.m.grid.origin_mm) / pit.m.grid.s_mm);
    const int yf = static_cast<int>((0 - pit.m.grid.origin_mm) / pit.m.grid.s_mm);
    CHECK(pit.m.pool_at_vertex(xf, yf));
    const std::int32_t P = pit.m.level_at_vertex(xf, yf);
    CHECK(P > pit.f.field(xf, yf) + POOL_MIN_DEPTH_MM);
    const std::optional<float> wl = pit.m.water_level(pit.f.drawn, static_cast<float>(cx) / 1000.0f, 0.0f);
    REQUIRE(wl);
    CHECK(*wl == doctest::Approx(static_cast<double>(static_cast<float>(P) / 1000.0f)));
    const InlandVertex iv = inland_vertex(pit.m, pit.f.field, xf, yf);
    CHECK(iv.drawn);
    CHECK(iv.custom0[3] == static_cast<float>(SurfaceKind::lake));  // still water
    CHECK(iv.thickness == doctest::Approx(static_cast<double>(static_cast<float>(P - pit.f.field(xf, yf)) / 1000.0f)));
    const std::vector<std::int64_t> lv = pit.path();
    REQUIRE(lv.size() > 20);
    for (std::size_t i = 1; i < lv.size(); ++i) {
        CHECK(lv[i] <= lv[i - 1]);
    }
    // No ribbon section is drawn in the pool.
    const WaterMeshData r = ribbon_tile(pit.m, pit.f.drawn, 0, 0, 0, 0);
    for (std::size_t sct = 0; sct < r.section_first.size(); ++sct) {
        const std::size_t k = r.section_first[sct] + 1;
        const float X = r.positions[3 * k];
        const float Z = r.positions[3 * k + 2];
        CHECK(std::hypot(static_cast<double>(X) - static_cast<double>(cx) / 1000.0, static_cast<double>(Z)) > 4.0);
    }
    // r4: no section centre under the drawn ground (the sides may lie under
    // a bank by design; the shader cuts them per pixel).
    for (std::size_t sct = 0; sct < r.section_first.size(); ++sct) {
        const std::size_t f0 = r.section_first[sct];
        const std::size_t cn = r.section_count[sct];
        const std::size_t a = cn == 4 ? f0 + 1 : f0 + cn / 2;
        const std::size_t b = cn == 4 ? f0 + 2 : a;
        const float x = 0.5f * (r.positions[3 * a] + r.positions[3 * b]);
        const float y = 0.5f * (r.positions[3 * a + 1] + r.positions[3 * b + 1]);
        const float z = 0.5f * (r.positions[3 * a + 2] + r.positions[3 * b + 2]);
        CHECK(y >= ground_drawn(pit.f.drawn, x, z) - 0.01f);
    }
    // A pit 12 m deep and 160 m across, past the 96 m cap (r4: 40 m before):
    // at most the basin that fits the cap stays a pool, and the outlet is cut
    // down to it.
    PitStream big(12000, 80000);
    CHECK(big.m.pools == big.m.hollows_capped_pool);
    CHECK(big.m.hollows_cut >= 1);
    CHECK(big.m.cut_depth_max_mm > 0);
    const std::vector<std::int64_t> bl = big.path();
    for (std::size_t i = 1; i < bl.size(); ++i) {
        CHECK(bl[i] <= bl[i - 1]);
    }
    // Where cut, the carved ground under the ribbon is at or under its level.
    std::int64_t cut_vertices = 0;
    for (std::size_t pi = 0; pi < big.m.net.pieces.size(); ++pi) {
        if (big.m.piece_cut[pi] == 0) {
            continue;
        }
        const Piece& p = big.m.net.pieces[pi];
        for (std::uint32_t i = big.m.rl_first[pi]; i < big.m.rl_first[pi + 1]; ++i) {
            if (big.m.rl_cut[i] == 0) {
                continue;
            }
            const int j = std::min(3, static_cast<int>(big.m.rl_u[i]));
            const PointMm A = p.p[static_cast<std::size_t>(j)];
            const PointMm B = p.p[static_cast<std::size_t>(j + 1)];
            const double f = static_cast<double>(big.m.rl_u[i]) - j;
            const PointMm q{A.x + static_cast<std::int64_t>(std::llround(f * static_cast<double>(B.x - A.x))),
                            A.z + static_cast<std::int64_t>(std::llround(f * static_cast<double>(B.z - A.z)))};
            const int vx = static_cast<int>(fdiv(q.x - big.m.grid.origin_mm + big.m.grid.s_mm / 2, big.m.grid.s_mm));
            const int vy = static_cast<int>(fdiv(q.z - big.m.grid.origin_mm + big.m.grid.s_mm / 2, big.m.grid.s_mm));
            const std::int64_t carved = big.m.carve_mm(big.m.vertex_mm(vx, vy), big.f.field(vx, vy));
            // r4: at most CUT_MAX_MM is cut (plus the bed); deeper, the
            // ground stays above the level and the section is not drawn.
            CHECK(carved <= std::max<std::int64_t>(big.m.rl_level[i] + 30, big.f.field(vx, vy) - CUT_MAX_MM));
            ++cut_vertices;
        }
    }
    CHECK(cut_vertices > 0);
    // A plain path: no pools, no cuts, the level is the ground.
    PitStream plain(0, 1);
    CHECK(plain.m.pools == 0);
    CHECK(plain.m.hollows_cut == 0);
    CHECK(plain.m.cut_depth_max_mm == 0);
    const std::vector<std::int64_t> pl = plain.path();
    for (std::size_t i = 1; i < pl.size(); ++i) {
        CHECK(pl[i] <= pl[i - 1]);
    }
}

TEST_CASE("U176 V3D-12 r3 A, D, E: the inland vertex's thickness, the mouth and the entry") {
    LakeRiver lr;
    const WaterModel& m = lr.m;
    // Upstream on the river: thickness from data, no sea, the sea hidden under it.
    const Piece& p = piece_of(m.net, lr.g.at(5, 8));
    const int xf = static_cast<int>((p.p[2].x - m.grid.origin_mm) / m.grid.s_mm);
    const int yf = static_cast<int>((p.p[2].z - m.grid.origin_mm) / m.grid.s_mm);
    const InlandVertex up = inland_vertex(m, lr.f.field, xf, yf);
    REQUIRE(up.drawn);
    CHECK(up.thickness == doctest::Approx(static_cast<double>(up.level - static_cast<float>(m.carve_mm(m.vertex_mm(xf, yf), lr.f.field(xf, yf))) / 1000.0f)));
    CHECK(up.sea == 0.0f);
    CHECK(up.sea_w == 0.0f);
    // Toward the mouth (cell 11 flows into the sea at 12): the sea's look
    // grows, then the cross-fade, river alpha and the sea's weight summing to 1.
    float last_sea = -1.0f;
    bool crossed = false;
    for (int x = (5 - 8 + 8) * 4; x < 12 * 4 + 2; ++x) {
        const InlandVertex iv = inland_vertex(m, lr.f.field, x, yf);
        if (!iv.drawn) {
            continue;
        }
        CHECK(iv.sea >= last_sea - 1e-6f);
        last_sea = iv.sea;
        CHECK(iv.alpha + iv.sea_w == doctest::Approx(1.0));
        crossed = crossed || (iv.sea_w > 0.0f && iv.sea_w < 1.0f);
    }
    CHECK(crossed);
    CHECK(last_sea == doctest::Approx(1.0));
    // The sea's texture: hidden (G 0) under the river away from the mouth.
    const SeaTexture st = sea_texture(m, lr.f.field, lr.f.drawn);
    REQUIRE(st.size == m.grid.v);
    CHECK(st.rg[2 * (static_cast<std::size_t>(yf) * static_cast<std::size_t>(st.size) + static_cast<std::size_t>(xf)) + 1] == 0);
    CHECK(st.rg[2 * (1 * static_cast<std::size_t>(st.size) + 1) + 1] == 255);
    // E: the channel fades in along an entry piece from its P_0.
    Grid g;
    for (int x = 0; x <= 13; ++x) {
        g.riv(x, 8, 0, 1, static_cast<std::uint32_t>(1024 * T + x));
    }
    g.accum[g.at(0, 8)] = static_cast<std::uint32_t>(T);
    g.ocean(14, 8);
    g.ocean(15, 8);
    const WaterInputs in = g.inputs();
    const Fine f = fine(16, 2000, [](std::int64_t x, std::int64_t) { return 9000 - x / 20; });
    const WaterModel em = model(in, f);
    const Piece* entry = nullptr;
    for (const Piece& q : em.net.pieces) {
        if (q.kind == PieceKind::entry) {
            entry = &q;
        }
    }
    REQUIRE(entry != nullptr);
    const int ex = static_cast<int>((entry->p[0].x - em.grid.origin_mm) / em.grid.s_mm);
    const int ey = static_cast<int>((entry->p[0].z - em.grid.origin_mm) / em.grid.s_mm);
    const InlandVertex e0 = inland_vertex(em, f.field, ex, ey);
    if (e0.drawn) {
        CHECK(e0.alpha < 0.2f);
    }
    const int ex2 = static_cast<int>((entry->p[3].x - em.grid.origin_mm) / em.grid.s_mm);
    const InlandVertex e3 = inland_vertex(em, f.field, ex2, ey);
    REQUIRE(e3.drawn);
    CHECK(e3.alpha == doctest::Approx(1.0));
}

TEST_CASE("U179 V3D-12 r4 (finding 3): banks cut at most 2 m above the water and never more than 1:1 steeper than the ground") {
    CHECK(cut_allowance_mm(4000, 5000, -3000) == CUT_MAX_MM + 1000);
    CHECK(cut_allowance_mm(7000, 5000, 0) == CUT_MAX_MM);
    CHECK(cut_allowance_mm(7000, 5000, 500) == CUT_MAX_MM - 500);
    CHECK(cut_allowance_mm(7000, 5000, 3000) == 0);
    Piece p;
    p.kind = PieceKind::channel;
    p.depth_mm = 1500;
    p.w_in = p.w_out = 8000;
    p.s_in = p.s_out = 5000;
    for (int j = 0; j <= 4; ++j) {
        p.p[static_cast<std::size_t>(j)] = {4000 * j, 0};
    }
    const std::int64_t hc = 4000;
    for (const std::int64_t rise : {0, 1000, 3000, 10000}) {  // the ground beside rises 0:1 to 10:1
        auto up = [rise](std::int64_t r) { return 5500 + rise * r / 1000; };
        std::int64_t last = carve_piece_mm(p, {8000, 0}, up(0));
        std::int64_t deepest = 0;
        for (std::int64_t r = 250; r <= hc + 6000; r += 250) {
            const std::int64_t now = carve_piece_mm(p, {8000, r}, up(r));
            const std::int64_t S = 5000;
            const std::int64_t t = r <= hc ? S - p.depth_mm * (hc * hc - r * r) / (hc * hc) : S + (r - hc);
            if (r <= hc) {
                CHECK(now == std::min(up(r), t));  // the bed: always its profile
            } else {
                CHECK(up(r) - now <= CUT_MAX_MM + 1);
                deepest = std::max(deepest, up(r) - now);
                if (r > hc + 250) {
                    // past the bed's edge the carved face rises at most 1:1 more than the ground did
                    CHECK(now - last <= (up(r) - up(r - 250)) + 250 + 1);
                }
            }
            last = now;
        }
        CHECK(deepest <= CUT_MAX_MM);
    }
}

TEST_CASE("U180 V3D-12 r4 (finding 2), r6 (feedback 4 A): every edge of the inland mesh is under its ground or fully faded") {
    CHECK(inland_edge_alpha(5.0f, 4.0f, true) == 0.0f);
    CHECK(inland_edge_alpha(5.0f, 4.0f, false) == 1.0f);
    CHECK(inland_edge_alpha(3.0f, 4.0f, true) == 0.0f);  // r10: every edge vertex fades
    LakeRiver lr;
    const WaterModel& m = lr.m;
    for (int lod = 0; lod < 2; ++lod) {
        const WaterMeshData d = inland_tile(m, lr.f.field, 0, 0, lod);
        REQUIRE(!d.indices.empty());
        std::map<std::pair<std::uint32_t, std::uint32_t>, int> edges;
        for (std::size_t t = 0; t + 2 < d.indices.size(); t += 3) {
            for (int e = 0; e < 3; ++e) {
                std::uint32_t a = d.indices[t + static_cast<std::size_t>(e)];
                std::uint32_t b = d.indices[t + static_cast<std::size_t>((e + 1) % 3)];
                if (a > b) {
                    std::swap(a, b);
                }
                ++edges[{a, b}];
            }
        }
        int outer = 0;
        for (const auto& [e, count] : edges) {
            if (count == 1) {
                ++outer;
                // UV.x: the signed thickness; r6: or alpha 0 (it fades out there)
                CHECK((d.uv[2 * e.first] <= 1e-4f || d.alpha[e.first] == 0.0f));
                CHECK((d.uv[2 * e.second] <= 1e-4f || d.alpha[e.second] == 0.0f));
            }
        }
        CHECK(outer > 0);
    }
}

TEST_CASE("U181 V3D-12 r4 (finding 6): the sea is a fixed grid, fine over the map") {
    const SeaGrid g = sea_grid(16384.0f, 400000.0f);
    REQUIRE(g.xs.size() > 2);
    CHECK(g.xs.front() == doctest::Approx(-400000.0));
    CHECK(g.xs.back() == doctest::Approx(400000.0));
    for (std::size_t i = 1; i < g.xs.size(); ++i) {
        CHECK(g.xs[i] > g.xs[i - 1]);
        if (std::fabs(g.xs[i]) <= 8192.0f + 2048.0f && std::fabs(g.xs[i - 1]) <= 8192.0f + 2048.0f) {
            CHECK(g.xs[i] - g.xs[i - 1] <= 128.0f + 1e-3f);  // no long triangle near any camera on the map
        }
    }
    const std::size_t n = g.xs.size();
    CHECK(g.positions.size() == 3 * n * n);
    CHECK(g.indices.size() == 6 * (n - 1) * (n - 1));
    CHECK(g.indices.size() / 3 < 200000);
    // Every triangle wound the same way (faces up).
    int up = 0;
    for (std::size_t t = 0; t + 2 < g.indices.size(); t += 3) {
        const float* a = &g.positions[3 * g.indices[t]];
        const float* b = &g.positions[3 * g.indices[t + 1]];
        const float* c = &g.positions[3 * g.indices[t + 2]];
        const double cy = static_cast<double>(b[2] - a[2]) * static_cast<double>(c[0] - a[0]) -
                          static_cast<double>(b[0] - a[0]) * static_cast<double>(c[2] - a[2]);
        up += cy <= 0.0 ? 1 : 0;
    }
    CHECK(up == static_cast<int>(g.indices.size() / 3));
}

TEST_CASE("U182 V3D-12 r4 (finding 2): the ground atlas gives the drawn ground under the water") {
    LakeRiver lr;
    const GroundAtlas a = ground_atlas(lr.m, lr.f.drawn);
    REQUIRE(a.tiles > 0);
    CHECK(a.per == 16);
    CHECK(static_cast<int>(a.atlas.size()) == a.width() * a.height());
    int inside = 0;
    for (int k = 0; k < 4000; ++k) {
        const float X = -128.0f + 256.0f * static_cast<float>((k * 37) % 1000) / 1000.0f;
        const float Z = -128.0f + 256.0f * static_cast<float>((k * 91) % 997) / 997.0f;
        const std::optional<float> h = atlas_ground(a, lr.f.drawn, X, Z);
        if (h) {
            ++inside;
            CHECK(*h == doctest::Approx(static_cast<double>(ground_drawn(lr.f.drawn, X, Z))).epsilon(1e-5));
        }
    }
    CHECK(inside > 100);
    // Every level vertex lies in a tile of the atlas.
    for (int y = 0; y < lr.m.grid.v; ++y) {
        for (int x = 0; x < lr.m.grid.v; ++x) {
            if (lr.m.level_at_vertex(x, y) != NO_LEVEL) {
                const PointMm v = lr.m.vertex_mm(x, y);
                CHECK(atlas_ground(a, lr.f.drawn, static_cast<float>(v.x) / 1000.0f + 0.5f, static_cast<float>(v.z) / 1000.0f + 0.5f).has_value());
            }
        }
    }
}

TEST_CASE("U183 V3D-12 r4 (finding 1): the flow coordinate runs on unbroken along the net") {
    Grid g = straight(2, 9, static_cast<std::uint32_t>(T), 1);
    const WaterInputs in = g.inputs();
    const Fine f = fine(16, 4000, [](std::int64_t x, std::int64_t) { return 9000 - x / 20; });
    const WaterModel m = model(in, f);
    REQUIRE(m.piece_s0.size() == m.net.pieces.size());
    for (std::size_t i = 0; i < m.net.pieces.size(); ++i) {
        const Piece& p = m.net.pieces[i];
        const float len = m.piece_seg[i][0] + m.piece_seg[i][1] + m.piece_seg[i][2] + m.piece_seg[i][3];
        CHECK(len > 0.0f);
        if (p.down >= 0) {
            for (std::uint32_t k = m.net.first[static_cast<std::size_t>(p.down)]; k < m.net.first[static_cast<std::size_t>(p.down) + 1]; ++k) {
                if (m.net.pieces[k].from == static_cast<std::int32_t>(p.cell)) {
                    CHECK(m.piece_s0[i] + len == doctest::Approx(static_cast<double>(m.piece_s0[k])).epsilon(1e-6));
                }
            }
        }
    }
    // Along each strip the coordinate s rises and the offsets are the vertices' own.
    WaterMeshData d;
    std::vector<std::uint32_t> ids;
    for (std::uint32_t i = 0; i < m.net.pieces.size(); ++i) {
        if (m.net.pieces[i].kind != PieceKind::channel) {
            ids.push_back(i);
        }
    }
    REQUIRE(!ids.empty());
    ribbon_mesh(m, f.drawn, std::span<const std::uint32_t>(ids.data(), 1), 0, d);
    REQUIRE(d.section_first.size() > 2);
    for (std::size_t s = 1; s < d.section_first.size(); ++s) {
        CHECK(d.custom0[4 * d.section_first[s] + 1] > d.custom0[4 * d.section_first[s - 1] + 1]);
    }
}

TEST_CASE("U184 V3D-12 r4 (finding 4): the spring: stones, the strip from nothing, the wet patch") {
    Grid g = straight(2, 9, static_cast<std::uint32_t>(T), 1);
    const WaterInputs in = g.inputs();
    const Fine f = fine(16, 4000, [](std::int64_t x, std::int64_t) { return 9000 - x / 20; });
    const WaterModel m = model(in, f);
    const std::vector<SpringStone> a = spring_stones(m, f.drawn, 42);
    const std::vector<SpringStone> b = spring_stones(m, f.drawn, 42);
    std::size_t sources = 0;
    for (const Piece& p : m.net.pieces) {
        sources += p.kind == PieceKind::ribbon && p.in == InKind::source ? 1u : 0u;
    }
    REQUIRE(sources > 0);
    const auto springs = static_cast<std::size_t>(std::count_if(a.begin(), a.end(), [](const SpringStone& st) { return st.kind == StoneKind::spring; }));
    CHECK(springs >= 6 * sources);
    CHECK(springs <= 9 * sources);  // r6.4: 6 to 9
    REQUIRE(a.size() == b.size());
    for (std::size_t i = 0; i < a.size(); ++i) {
        CHECK(a[i].x == b[i].x);
        CHECK(a[i].z == b[i].z);
        if (a[i].kind == StoneKind::scatter) {
            continue;  // r9: round a spring on rock
        }
        CHECK(a[i].d >= 0.3f);  // r9: 0.3 to 0.9 m
        CHECK(a[i].d <= 0.9f);
        CHECK(a[i].y < ground_drawn(f.drawn, a[i].x, a[i].z));  // bedded
    }
    for (std::uint32_t i = 0; i < m.net.pieces.size(); ++i) {
        const Piece& p = m.net.pieces[i];
        if (p.kind != PieceKind::ribbon || p.in != InKind::source) {
            continue;
        }
        const float X0 = static_cast<float>(p.p[0].x) / 1000.0f;
        const float Z0 = static_cast<float>(p.p[0].z) / 1000.0f;
        for (const SpringStone& s : a) {
            if (std::hypot(s.x - X0, s.z - Z0) < 3.0f) {
                CHECK(std::hypot(s.x - X0, s.z - Z0) <= 2.1f);  // r6.4: two in the line, up to 1.9 m down
            }
        }
        WaterMeshData d;
        ribbon_mesh(m, f.drawn, std::span<const std::uint32_t>(&i, 1), 0, d);
        REQUIRE(!d.section_first.empty());
        for (std::uint32_t v = 0; v < d.section_count[0]; ++v) {
            CHECK(d.alpha[d.section_first[0] + v] == 0.0f);  // nothing at the source point
        }
        const int xf = static_cast<int>((p.p[0].x - m.grid.origin_mm) / m.grid.s_mm);
        const int yf = static_cast<int>((p.p[0].z - m.grid.origin_mm) / m.grid.s_mm);
        CHECK(wet_band_m(m, xf, yf, f.field(xf, yf)) <= 200);
    }
}

TEST_CASE("U185 V3D-12 r5 (finding 7): a swimmer's eye stays above the surface") {
    // Eye 1.2 m above the support (seated): in 3 m of water the support is
    // level + 0.25 - 1.2, so the eye is 0.25 m above the surface.
    CHECK(swim_support(10.0f, 13.0f, 1.2f) == doctest::Approx(static_cast<double>(12.05f)));
    CHECK(swim_support(10.0f, 13.0f, 1.2f) + 1.2f == doctest::Approx(static_cast<double>(13.0f + SWIM_EYE_M)));
    // A tall standing eye: the wading support of r1 still holds.
    CHECK(swim_support(10.0f, 13.0f, 2.0f) == doctest::Approx(static_cast<double>(13.0f - WADE_DEPTH_M)));
    // Shallow water: the ground.
    CHECK(swim_support(10.0f, 10.5f, 1.2f) == 10.0f);
    CHECK(swim_support(10.0f, std::nullopt, 1.2f) == 10.0f);
}

TEST_CASE("U186 V3D-12 r5 (finding 4): a pool's surface is one flat level") {
    PitStream pit(2000, 10000);
    REQUIRE(pit.m.pools == 1);
    std::int64_t pool_tris = 0;
    const int tiles = surface_tiles(pit.m);
    for (int tz = 0; tz < tiles; ++tz) {
        for (int tx = 0; tx < tiles; ++tx) {
            const WaterMeshData d = inland_tile(pit.m, pit.f.field, tx, tz, 0);
            for (std::size_t t = 0; t + 2 < d.indices.size(); t += 3) {
                const float ya = d.positions[3 * d.indices[t] + 1];
                const float yb = d.positions[3 * d.indices[t + 1] + 1];
                const float yc = d.positions[3 * d.indices[t + 2] + 1];
                ++pool_tris;
                CHECK(ya == yb);
                CHECK(yb == yc);
            }
        }
    }
    CHECK(pool_tris > 0);
    // The cover query: the level where drawn, how much is drawn in [0, 1].
    const std::int64_t cx = 16000 * (7 - 8);
    const WaterModel::Cover c = pit.m.water_cover(pit.f.drawn, static_cast<float>(cx) / 1000.0f, 0.0f);
    REQUIRE(c.level);
    CHECK(c.vis == doctest::Approx(1.0));
}

TEST_CASE("U187 V3D-12 r5 (finding 2): a stream runs into and out of its pool with no gap") {
    PitStream pit(2000, 10000);
    std::vector<std::uint32_t> ids;
    for (std::uint32_t i = 0; i < pit.m.net.pieces.size(); ++i) {
        if (pit.m.net.pieces[i].kind == PieceKind::ribbon) {
            ids.push_back(i);
        }
    }
    WaterMeshData d;
    ribbon_mesh(pit.m, pit.f.drawn, ids, 0, d);
    REQUIRE(d.section_piece.size() == d.section_first.size());
    REQUIRE(d.section_u.size() == d.section_first.size());
    std::int64_t overlap = 0;
    std::int64_t full = 0;
    for (std::size_t k = 0; k < d.section_first.size(); ++k) {
        const std::size_t f0 = d.section_first[k];
        const std::size_t cnt = d.section_count[k];
        const std::size_t va = cnt == 4 ? f0 + 1 : f0 + cnt / 2;
        const float X = d.positions[3 * va];
        const float Z = d.positions[3 * va + 2];
        const WaterModel::Cover c = pit.m.water_cover(pit.f.drawn, X, Z);
        if (!c.level || d.alpha[va] <= 0.0f) {
            continue;
        }
        const float under = *c.level - ground_drawn(pit.f.drawn, X, Z);
        const float cov = c.vis * std::clamp(under / RIBBON_XFADE_M, 0.0f, 1.0f);
        overlap += cov > 0.0f ? 1 : 0;  // the strip runs on over thin water: no gap
        full += cov >= 0.999f ? 1 : 0;  // never where the pool is fully there
    }
    CHECK(overlap > 0);
    CHECK(full == 0);
}

// --- r6: rapids and rocks (spec r6.6) ------------------------------------------------------

TEST_CASE("U188 V3D-12 r6.1: the white share of both forms at their bounds; smoothing") {
    CHECK(white_share_ribbon(0.0f) == 0.0f);
    CHECK(white_share_ribbon(0.05f) == 0.0f);
    CHECK(white_share_ribbon(0.22f) == doctest::Approx(1.0));
    CHECK(white_share_ribbon(1.0f) == 1.0f);
    CHECK(white_share_ribbon(0.135f) > 0.3f);
    CHECK(white_share_ribbon(0.135f) < 0.7f);
    CHECK(white_share_channel(0.0f) == 0.0f);
    CHECK(white_share_channel(0.03f) == 0.0f);
    CHECK(white_share_channel(0.12f) == doctest::Approx(0.5));
    CHECK(white_share_channel(2.0f) == doctest::Approx(0.5));  // a wide river never turns wholly white
    std::vector<float> q = {0, 0, 0, 0, 1, 1, 1, 1};
    white_smooth(q);
    for (std::size_t i = 1; i < q.size(); ++i) {
        CHECK(q[i] >= q[i - 1]);
    }
    CHECK(q[2] > 0.0f);  // spread over a few sections both ways
    CHECK(q[5] < 1.0f);
    CHECK(drape_weight(0.2f) == 0.0f);
    CHECK(drape_weight(0.5f) == doctest::Approx(1.0));
    CHECK(drape_weight(0.35f) == doctest::Approx(0.5));
}

TEST_CASE("U189 V3D-12 r6.1: q decays by 0.15 a metre below a rapid, not below a riffle") {
    std::vector<float> q = {1, 0, 0, 0, 0, 0, 0, 0, 0};
    std::vector<float> d = {0, 1, 2, 3, 4, 5, 6, 7, 8};
    const float out = white_decay(q, d, -1.0f);
    CHECK(q[1] == doctest::Approx(static_cast<double>(0.85f)));
    CHECK(q[2] == doctest::Approx(static_cast<double>(0.70f)));
    CHECK(q[3] == doctest::Approx(static_cast<double>(0.55f)));
    CHECK(q[4] == doctest::Approx(static_cast<double>(0.40f)));  // carried on below 0.5 to nothing
    CHECK(q[6] == doctest::Approx(static_cast<double>(0.10f)));
    CHECK(q[8] == doctest::Approx(0.0).epsilon(0.001));
    CHECK(out < 0.0f);
    std::vector<float> r = {0.45f, 0, 0};
    std::vector<float> e = {0, 1, 2};
    (void)white_decay(r, e, -1.0f);
    CHECK(r[1] == 0.0f);  // q < 0.5: no run-out
    std::vector<float> t = {0, 0};
    std::vector<float> te = {0, 2};
    (void)white_decay(t, te, 0.9f);  // carried in from the piece above
    CHECK(t[0] == doctest::Approx(static_cast<double>(0.9f)));
    CHECK(t[1] == doctest::Approx(static_cast<double>(0.6f)));
}

TEST_CASE("U190 V3D-12 r6.3: foam(q, f) is monotone in both and 0 at q 0") {
    for (int a = 0; a <= 20; ++a) {
        const float q = static_cast<float>(a) / 20.0f;
        float prev = -1.0f;
        for (int b = 0; b <= 40; ++b) {
            const float f = static_cast<float>(b) / 40.0f;
            const float v = foam_amount(q, f);
            CHECK(v >= prev);
            prev = v;
            if (a > 0) {
                CHECK(v >= foam_amount(static_cast<float>(a - 1) / 20.0f, f));
            }
            if (a == 0) {
                CHECK(v == 0.0f);
            }
        }
    }
    CHECK(foam_amount(1.0f, 0.5f) == doctest::Approx(1.0));
    const std::vector<std::uint8_t> tex = water_foam_texture();
    REQUIRE(tex.size() == static_cast<std::size_t>(WATER_FOAM_SIZE) * WATER_FOAM_SIZE);
    double mean = 0.0;
    int lo = 255, hi = 0;
    for (const std::uint8_t v : tex) {
        mean += v;
        lo = std::min<int>(lo, v);
        hi = std::max<int>(hi, v);
    }
    mean /= static_cast<double>(tex.size());
    CHECK(mean > 70.0);
    CHECK(mean < 185.0);
    CHECK(lo == 0);
    CHECK(hi == 255);
    // Stretched along v (the flow): neighbours 4 texels apart differ less along v than across.
    double du = 0.0, dv = 0.0;
    for (int y = 0; y < WATER_FOAM_SIZE; ++y) {
        for (int x = 0; x < WATER_FOAM_SIZE; ++x) {
            const int c = tex[static_cast<std::size_t>(y * WATER_FOAM_SIZE + x)];
            du += std::abs(c - tex[static_cast<std::size_t>(y * WATER_FOAM_SIZE + (x + 4) % WATER_FOAM_SIZE)]);
            dv += std::abs(c - tex[static_cast<std::size_t>(((y + 4) % WATER_FOAM_SIZE) * WATER_FOAM_SIZE + x)]);
        }
    }
    CHECK(dv < 0.6 * du);
}

TEST_CASE("U191 V3D-12 r6.4: stones along a line: repeatable, inside their offsets, counts of the table") {
    const GroundFn ground = [](float X, float Z) { return 10.0f - 0.2f * X + 0.05f * Z; };
    auto line_of = [](float half, float q) {
        std::vector<StonePoint> line;
        for (int i = 0; i <= 100; ++i) {
            StonePoint p;
            p.x = static_cast<float>(i);
            p.z = 0.0f;
            p.left = {0.0f, -1.0f};
            p.half = half;
            p.q = q;
            p.s = static_cast<float>(i);
            line.push_back(p);
        }
        return line;
    };
    const RockyFn rock = [](float, float) { return true; };
    const RockyFn soil = [](float, float) { return false; };
    for (const bool rocky : {true, false}) {
        for (const float q : {0.0f, 0.5f, 1.0f}) {
            const std::vector<StonePoint> line = line_of(1.5f, q);
            std::vector<WaterStone> a, b, c;
            std::vector<StoneFoam> foam;
            stones_along(line, 77, true, ground, rocky ? rock : soil, a, &foam);
            stones_along(line, 77, true, ground, rocky ? rock : soil, b);
            stones_along(line, 78, true, ground, rocky ? rock : soil, c);
            REQUIRE(a.size() == b.size());
            for (std::size_t i = 0; i < a.size(); ++i) {
                CHECK(a[i].x == b[i].x);
                CHECK(a[i].z == b[i].z);
                CHECK(a[i].d == b[i].d);
            }
            std::array<int, 2> bank{};
            int stream = 0;
            for (const WaterStone& st : a) {
                const float off = -st.z;  // left is -Z
                CHECK(st.y <= ground(st.x, st.z));
                if (st.kind == StoneKind::bank) {
                    ++bank[off > 0.0f ? 1 : 0];
                    CHECK(std::fabs(off) >= 1.5f - STONE_EDGE_M - 1e-4f);
                    CHECK(std::fabs(off) <= 1.5f + STONE_EDGE_M + 1e-4f);
                    CHECK(st.d >= (rocky ? 0.5f : 0.3f) - 1e-5f);  // r9
                    CHECK(st.d <= (rocky ? 2.0f + q : 1.3f) + 1e-5f);
                } else if (st.kind == StoneKind::scatter) {
                    // r9: only on rocky ground, past the edge and within SCATTER_M of it.
                    CHECK(rocky);
                    CHECK(std::fabs(off) >= 1.5f + STONE_EDGE_M - 1e-3f);
                    CHECK(std::fabs(off) <= 1.5f + STONE_EDGE_M + SCATTER_M + 1e-3f);
                    CHECK(st.d >= 0.4f - 1e-5f);
                    CHECK(st.d <= 2.6f + 1e-4f);
                } else {
                    REQUIRE(st.kind == StoneKind::stream);
                    ++stream;
                    CHECK(std::fabs(off) <= 0.75f + 1e-4f);  // the middle half
                    CHECK(st.d >= 0.4f - 1e-5f);
                    CHECK(st.d <= 1.2f + 1e-5f);  // r9: 0.4 of the width
                }
            }
            const float per_bank = 100.0f * bank_stone_rate(rocky, q);
            for (const int nb : bank) {
                CHECK(static_cast<float>(nb) >= per_bank - 1.0f);
                CHECK(static_cast<float>(nb) <= per_bank + 1.0f);
            }
            const float in = 100.0f * stream_stone_rate(q, 3.0f);
            CHECK(static_cast<float>(stream) >= in - 1.0f);
            CHECK(static_cast<float>(stream) <= in + 1.0f);
            CHECK(foam.size() == static_cast<std::size_t>(stream));
            if (q == 0.0f) {
                CHECK(stream == 0);
            }
            bool same = c.size() == a.size();
            for (std::size_t i = 0; same && i < a.size(); ++i) {
                same = a[i].x == c[i].x;
            }
            CHECK((!same || a.empty()));  // another key, other stones
        }
    }
    // Narrower than 1 m: no stone in the stream.
    std::vector<WaterStone> n;
    stones_along(line_of(0.4f, 1.0f), 5, true, ground, rock, n);
    for (const WaterStone& st : n) {
        CHECK(st.kind != StoneKind::stream);  // banks and (r9) the scatter
    }
    // Plants give way to the stones.
    StoneIndex idx;
    std::vector<WaterStone> one(1);
    one[0].x = 3.0f;
    one[0].z = 4.0f;
    one[0].d = 1.0f;
    idx.build(one);
    CHECK(idx.covers(3.4f, 4.0f, 0.0f));
    CHECK(!idx.covers(3.6f, 4.0f, 0.0f));
    CHECK(idx.covers(3.6f, 4.0f, 0.2f));
    CHECK(stone_cap_scale(1000, STONE_CAP) == 1.0f);
    CHECK(stone_cap_scale(2 * STONE_CAP, STONE_CAP) == doctest::Approx(0.5));
}

TEST_CASE("U260 V3D-12 r18: the stone cap is per area, STONE_CAP at 1024") {
    CHECK(stone_cap_for(1024) == STONE_CAP);
    CHECK(stone_cap_for(2048) == 4 * STONE_CAP);
    CHECK(stone_cap_for(512) == STONE_CAP / 4);
    CHECK(stone_cap_for(0) == STONE_CAP);
    // The 2048 headset run wanted 138871: none dropped now; at 1024 the
    // 53694 wanted were never capped.
    CHECK(stone_cap_scale(138871, stone_cap_for(2048)) == 1.0f);
    CHECK(stone_cap_scale(53694, stone_cap_for(1024)) == 1.0f);
}

TEST_CASE("U192 V3D-12 r6.2: a draped section lies on its ground, at most 1:2 above the centre") {
    const PointMm c{0, 0};
    const std::array<float, 2> left = {0.0f, 1.0f};
    for (const float slope : {0.3f, 1.0f}) {
        const GroundFn ground = [slope](float, float Z) { return 5.0f + slope * Z; };
        const std::int64_t hw = 1500;
        const RibbonSection lv = ribbon_across(c, left, hw, 1.0f, ground, 0, 4.9f);
        const float gc = ground(0.0f, 0.0f);
        const float surface = gc + DRAPE_LIFT_M;
        const RibbonSection d = ribbon_drape(lv, c, left, hw, 1.0f, ground, 0, false, 1.0f, 1.0f, surface);
        CHECK(d.pos[2][1] == doctest::Approx(static_cast<double>(surface)));
        for (const int v : {1, 3}) {
            const float o = d.off[static_cast<std::size_t>(v)];
            CHECK(std::fabs(o) == doctest::Approx(static_cast<double>(1.5f * drape_width_factor(0.0f, v == 1 ? -1 : 1))).epsilon(1e-3));  // r8: varied along
            const float want = std::min(ground(0.0f, o) + DRAPE_LIFT_M, surface + 0.5f * std::fabs(o));
            CHECK(d.pos[static_cast<std::size_t>(v)][1] == doctest::Approx(static_cast<double>(want)).epsilon(1e-4));
        }
        // The soft edge at hw + 150 + 350 q mm, alpha 0, marked as edge.
        CHECK(std::fabs(d.off[0]) == doctest::Approx(static_cast<double>(1.5f * drape_width_factor(0.0f, -1) + 0.5f)).epsilon(1e-3));
        CHECK(d.alpha[0] == 0.0f);
        CHECK(d.edge[0] == 1.0f);
        CHECK(d.edge[2] == 0.0f);
        // Not level: the two sides differ with the cross slope.
        CHECK(std::fabs(d.pos[3][1] - d.pos[1][1]) > 0.1f);
        // Half draped: between the two forms.
        const RibbonSection h = ribbon_drape(lv, c, left, hw, 1.0f, ground, 0, false, 0.35f, 0.5f, surface);
        CHECK(h.drape == doctest::Approx(0.5));
        CHECK(h.pos[1][1] >= std::min(lv.pos[1][1], d.pos[1][1]) - 0.02f);
        CHECK(h.pos[1][1] <= std::max(lv.pos[1][1], d.pos[1][1]) + 0.02f);
        CHECK(h.pos[1][1] != doctest::Approx(static_cast<double>(lv.pos[1][1])));
    }
}

TEST_CASE("U193 V3D-12 r6.1, r6.2: a steep stream is white, draped and has no bed cut; a gentle one is clear") {
    bool wide_seen = false;
    for (const int run : {0, 1, 2}) {
        const bool steep = run != 2;
        Grid g = straight(2, 9, static_cast<std::uint32_t>(T * 64), 1);
        const WaterInputs in = g.inputs();
        const Fine f = fine(16, 4000, [steep](std::int64_t x, std::int64_t) { return 90000 - x / (steep ? 3 : 50); });
        WaterModel m = model(in, f);
        if (run == 1) {
            // The same stream drawn 2 m wide: past the narrow band, so the sheet draws it.
            for (Piece& p : m.net.pieces) {
                if (p.kind == PieceKind::ribbon) {
                    p.w_out = std::max<std::int64_t>(p.w_out, 2000);
                }
            }
        }
        std::int64_t white = 0, clear = 0, bed = 0;
        for (std::size_t i = 0; i < m.rl_white.size(); ++i) {
            white += m.rl_white[i] >= 0.5f ? 1 : 0;
            clear += m.rl_white[i] <= 0.01f ? 1 : 0;
            bed += m.rl_white[i] >= 0.5f && m.rl_cut[i] == 2 ? 1 : 0;
        }
        REQUIRE(!m.rl_white.empty());
        if (steep) {
            CHECK(white > static_cast<std::int64_t>(m.rl_white.size()) / 2);
            CHECK(bed == 0);
        } else {
            CHECK(clear == static_cast<std::int64_t>(m.rl_white.size()));
        }
        std::vector<std::uint32_t> ids;
        for (std::uint32_t i = 0; i < m.net.pieces.size(); ++i) {
            if (!m.net.pieces[i].is_channel()) {
                ids.push_back(i);
            }
        }
        WaterMeshData d;
        ribbon_mesh(m, f.drawn, ids, 0, d);
        white_sheet_levels(f.drawn, d.white_secs);
        REQUIRE(d.section_drape.size() == d.section_first.size());
        REQUIRE(d.white.size() == d.vertex_count());
        REQUIRE(d.edge.size() == d.vertex_count());
        std::int64_t draped = 0;
        for (const float w : d.section_drape) {
            draped += w >= 0.999f ? 1 : 0;
        }
        // r9: a fully white strip 1 m or wider is drawn by the sheet at LOD 0;
        // a narrower one stays a draped strip.
        bool wide = false;
        for (const std::uint32_t i : ids) {
            wide = wide || !ribbon_narrow(m.net.pieces[i]);
        }
        if (steep && wide) {
            wide_seen = true;
            CHECK(draped == 0);
            CHECK(!d.white_secs.empty());
        } else {
            CHECK(d.white_secs.empty());
            CHECK((steep ? draped > 0 : draped == 0));
        }
        if (steep) {
            CHECK(!d.stones.empty());  // banks of a white stream
            const int tiles = surface_tiles(m);
            const float origin = static_cast<float>(m.grid.origin_mm) / 1000.0f;
            const auto buckets = white_sheet_buckets(d.white_secs, origin, tiles);
            std::size_t verts = 0;
            for (int t = 0; t < tiles * tiles; ++t) {
                const WaterMeshData sh = white_sheet_tile(f.drawn, d.white_secs, buckets[static_cast<std::size_t>(t)], {}, t % tiles, t / tiles, origin);
                verts += sh.vertex_count();
                for (std::size_t v = 0; v < sh.vertex_count(); ++v) {
                    const float gv = ground_drawn(f.drawn, sh.positions[3 * v], sh.positions[3 * v + 2]);
                    CHECK(sh.positions[3 * v + 1] <= gv + SHEET_LIFT_M + sh.fill[v] + 1e-3f);
                    CHECK(sh.positions[3 * v + 1] >= gv - SHEET_DIVE_M - 1e-3f);
                }
            }
            CHECK((wide ? verts > 0 : verts == 0));
        }
    }
    CHECK(wide_seen);
}

TEST_CASE("U194 V3D-12 r9: the white sheet lies on its ground and passes under it at the edge") {
    // Height profile: the lift out to the half width, under the ground past the meeting point.
    CHECK(sheet_offset(0.0f, 1.0f, 0.5f) == doctest::Approx(static_cast<double>(SHEET_LIFT_M)));
    CHECK(sheet_offset(1.0f - SHEET_FALL_IN_M, 1.0f, 0.5f) == doctest::Approx(static_cast<double>(SHEET_LIFT_M)));
    CHECK(sheet_offset(1.0f + SHEET_MEET * 0.5f, 1.0f, 0.5f) == doctest::Approx(0.0).epsilon(1e-4));
    CHECK(sheet_offset(3.0f, 1.0f, 0.5f) == doctest::Approx(static_cast<double>(-SHEET_DIVE_M)));
    for (int i = 1; i < 40; ++i) {
        CHECK(sheet_offset(0.05f * static_cast<float>(i), 1.0f, 0.5f) <= sheet_offset(0.05f * static_cast<float>(i - 1), 1.0f, 0.5f));
    }
    CHECK(sheet_weight(0.0f) == 0.0f);
    CHECK(sheet_weight(SHEET_FROM_WD) == 0.0f);
    CHECK(sheet_weight(SHEET_FULL_WD) == doctest::Approx(1.0));
    // A straight segment along +X, left normal -Z: inside, at the edge, past it.
    std::vector<WhiteSec> secs(2);
    for (int k = 0; k < 2; ++k) {
        WhiteSec& w = secs[static_cast<std::size_t>(k)];
        w.x = 10.0f * static_cast<float>(k);
        w.lz = -1.0f;
        w.hl = 1.0f;
        w.hr = 2.0f;
        w.extra = 0.5f;
        w.q = 1.0f;
        w.w = 1.0f;
        w.s = 10.0f * static_cast<float>(k);
        w.brk = k == 0;
    }
    const SheetSample a = sheet_sample(secs, 0, 5.0f, 0.0f);
    CHECK(a.cov == 1.0f);
    CHECK(a.edge == 0.0f);
    CHECK(a.s == doctest::Approx(5.0));
    const SheetSample b = sheet_sample(secs, 0, 5.0f, 1.0f);  // negative offset: hl
    CHECK(b.off < 0.0f);
    CHECK(b.edge == doctest::Approx(0.5));
    const SheetSample c = sheet_sample(secs, 0, 5.0f, -2.25f);  // positive offset: hr 2 + half the edge
    CHECK(c.cov == doctest::Approx(0.5));
    CHECK(c.edge == doctest::Approx(0.75));
    CHECK(!sheet_sample(secs, 0, 5.0f, 9.0f).hit);
    CHECK(!a.cap);
    CHECK(sheet_sample(secs, 0, -1.0f, 0.0f).cap);  // past the first cross line
    // r9: sizes skewed to the small end.
    CHECK(stone_size(0.5f, 2.0f, 0.0f) == doctest::Approx(0.5));
    CHECK(stone_size(0.5f, 2.0f, 1.0f) == doctest::Approx(2.0));
    CHECK(stone_size(0.5f, 2.0f, 0.5f) == doctest::Approx(static_cast<double>(0.5f + 0.25f * 1.5f)));
}

TEST_CASE("U197 V3D-12 r12: the white sheet is one sheet down a steep, rugged gully") {
    // A gully falling 0.6 m a metre along +X, with a rugged floor (steps of
    // up to 1.5 m between the field's vertices) and banks rising 1:1.
    std::string problem;
    const Layout L = *layout_for(512, 512, problem);
    const auto n = static_cast<std::size_t>(L.n);
    std::vector<float> h(n * n, 0.0f);
    for (std::size_t j = 0; j < n; ++j) {
        for (std::size_t i = 0; i < n; ++i) {
            const float X = L.origin + static_cast<float>(i) * L.spacing;
            const float Z = L.origin + static_cast<float>(j) * L.spacing;
            const float rug = static_cast<float>((i * 7 + j * 3) % 4) * 0.5f;
            h[j * n + i] = 500.0f - 0.6f * X + std::fabs(Z) + rug;
        }
    }
    const GroundField f = coarse_field(L, std::move(h));
    // Two pieces' runs along it, the second starting on the first's last cross line.
    std::vector<WhiteSec> secs;
    for (int part = 0; part < 2; ++part) {
        for (int k = 0; k <= 40; ++k) {
            WhiteSec w;
            w.x = -40.0f + 40.0f * static_cast<float>(part) + static_cast<float>(k);
            w.lz = -1.0f;
            w.hl = 2.0f;
            w.hr = 2.0f;
            w.extra = 0.5f;
            w.q = 1.0f;
            w.w = k == 0 && part == 0 ? 0.0f : 1.0f;
            w.s = w.x;
            w.piece = static_cast<std::uint32_t>(part);
            w.brk = k == 0;
            secs.push_back(w);
        }
    }
    white_sheet_levels(f, secs);
    CHECK(secs[40].lv == secs[41].lv);  // the join: one level
    for (std::size_t k = 1; k < secs.size(); ++k) {
        if (!secs[k].brk) {
            CHECK(secs[k].lv < secs[k - 1].lv + 0.5f);  // it falls with the path, no shelf
        }
    }
    const int tiles = static_cast<int>(std::lround(static_cast<float>(L.n) * L.spacing / static_cast<float>(SURFACE_TILE_M)));
    const auto buckets = white_sheet_buckets(secs, L.origin, tiles);
    std::vector<WaterMeshData> sheets(buckets.size());
    std::size_t verts = 0;
    for (int t = 0; t < tiles * tiles; ++t) {
        sheets[static_cast<std::size_t>(t)] = white_sheet_tile(f, secs, buckets[static_cast<std::size_t>(t)], {}, t % tiles, t / tiles, L.origin);
        const WaterMeshData& sh = sheets[static_cast<std::size_t>(t)];
        verts += sh.vertex_count();
        for (std::size_t v = 0; v < sh.vertex_count(); ++v) {
            const float gv = ground_drawn(f, sh.positions[3 * v], sh.positions[3 * v + 2]);
            CHECK(sh.positions[3 * v + 1] <= gv + SHEET_LIFT_M + sh.fill[v] + 1e-3f);
            if (sh.edge[v] >= 0.75f) {
                CHECK(sh.positions[3 * v + 1] < gv);  // the outline goes under the ground
            }
        }
    }
    CHECK(verts > 0);
    const SheetJoinReport r = sheet_join_report(f, secs, sheets);
    CHECK(r.points > 100);
    CHECK(r.holes == 0);
    CHECK(r.steps == 0);  // a straight gully: no lip either
    CHECK(r.mid_points > 0);
    CHECK(r.bare == 0);
}

TEST_CASE("U195 V3D-12 r10: a water edge is visible only above the ground, with alpha, and with no surface beside it") {
    using namespace unmapped::terrain;
    // Two triangles making a 2 m square at height y, alpha a on every vertex.
    auto square = [](float x0, float y, float a, EdgeMeshKind k) {
        EdgeMesh m;
        m.kind = k;
        m.positions = {x0, y, 0.0f, x0 + 2.0f, y, 0.0f, x0 + 2.0f, y, 2.0f, x0, y, 2.0f};
        m.alpha = {a, a, a, a};
        m.indices = {0, 1, 2, 0, 2, 3};
        return m;
    };
    const EdgeGroundFn flat = [](float, float) { return 0.0f; };
    // Above the ground with alpha: all four outer edges show; the diagonal is shared.
    std::vector<EdgeMesh> one{square(0.0f, 0.5f, 1.0f, EdgeMeshKind::pool)};
    EdgeReport r = water_edge_report(one, flat);
    CHECK(r.triangles == 2);
    CHECK(r.boundary == 4);
    CHECK(r.bad.size() == 4);
    // Under the ground, or at alpha 0: none.
    std::vector<EdgeMesh> under{square(0.0f, -0.1f, 1.0f, EdgeMeshKind::pool)};
    CHECK(water_edge_report(under, flat).bad.empty());
    std::vector<EdgeMesh> clear{square(0.0f, 0.5f, 0.0f, EdgeMeshKind::ribbon)};
    CHECK(water_edge_report(clear, flat).bad.empty());
    // A second surface at the same height beyond one edge (overlapping it by
    // 0.5 m) hides that edge only; one 0.1 m lower hides nothing.
    std::vector<EdgeMesh> two{square(0.0f, 0.5f, 1.0f, EdgeMeshKind::sheet), square(1.5f, 0.51f, 1.0f, EdgeMeshKind::pool)};
    r = water_edge_report(two, flat);
    CHECK(r.boundary == 8);
    std::size_t sheet_bad = 0;
    for (const EdgeViolation& v : r.bad) {
        sheet_bad += v.kind == EdgeMeshKind::sheet ? 1 : 0;
    }
    CHECK(sheet_bad == 3);  // its x = 2 edge lies over the pool
    std::vector<EdgeMesh> lower{square(0.0f, 0.5f, 1.0f, EdgeMeshKind::sheet), square(1.5f, 0.4f, 1.0f, EdgeMeshKind::pool)};
    CHECK(water_edge_report(lower, flat).bad.size() == 8);
    CHECK(std::string(edge_mesh_kind_word(EdgeMeshKind::inland)) == "channel");
}

TEST_CASE("U196 V3D-12 r10: a slow stream sinks 0.3 to 0.6 m into its bed by width") {
    using namespace unmapped::terrain;
    CHECK(sink_depth_m(500) == doctest::Approx(static_cast<double>(0.3f)));
    CHECK(sink_depth_m(1000) == doctest::Approx(static_cast<double>(0.3f)));
    CHECK(sink_depth_m(3000) == doctest::Approx(static_cast<double>(0.45f)));
    CHECK(sink_depth_m(8000) == doctest::Approx(static_cast<double>(0.6f)));
    float last = 0.0f;
    for (std::int64_t w = 0; w <= 10000; w += 250) {
        CHECK(sink_depth_m(w) >= last);
        last = sink_depth_m(w);
    }
}

// --- r19 (V3D-13 water round): pools on the drawn ground, canyon ends ------------------

namespace {

// An 8 x 8 grid: a pool of four members (3..4, 3..4) at `level` over
// ground `floor`, its ring (the 8-neighbours) on ground 1000 mm, the rest
// on 1000 mm; `drawn` may be changed per vertex (a carved trench).
struct PoolGrid {
    static constexpr int V = 8;
    std::vector<std::int64_t> ground = std::vector<std::int64_t>(static_cast<std::size_t>(V * V), 1000);
    std::vector<PoolPoint> pool;
    PoolGrid(std::int32_t level, std::int64_t floor) {
        for (int y = 2; y <= 5; ++y) {
            for (int x = 2; x <= 5; ++x) {
                const bool member = x >= 3 && x <= 4 && y >= 3 && y <= 4;
                if (member) {
                    ground[static_cast<std::size_t>(y * V + x)] = floor;
                }
                pool.push_back({static_cast<std::uint32_t>(y * V + x), level, false});
            }
        }
    }
    std::int64_t& at(int x, int y) { return ground[static_cast<std::size_t>(y * V + x)]; }
    PoolGround ground_fn() const {
        PoolGround g;
        g.drawn = [this](int x, int y) { return ground[static_cast<std::size_t>(y * V + x)]; };
        return g;
    }
    std::int32_t level_of(int x, int y) const {
        for (const PoolPoint& p : pool) {
            if (p.vertex == static_cast<std::uint32_t>(y * V + x)) {
                return p.level;
            }
        }
        return NO_LEVEL;
    }
};

}  // namespace

TEST_CASE("U290 V3D-12 r19: a pool stands no higher than its rim on the drawn ground") {
    // A pool in its bowl: unchanged.
    {
        PoolGrid pg(800, 0);
        const std::vector<PoolPoint> before = pg.pool;
        const PoolRelevel rv = pools_on_ground(pg.pool, PoolGrid::V, pg.ground_fn());
        CHECK(rv.rimmed == 0);
        CHECK(rv.dried == 0);
        CHECK(rv.shore == 0);
        REQUIRE(pg.pool.size() == before.size());
        CHECK(pg.level_of(3, 3) == 800);
    }
    // r18's slab: a trench carved through the ring at (5, 3) to (6, 3) after
    // the flood. The pool drains to the trench's ground beyond its ring.
    {
        PoolGrid pg(800, 0);
        pg.at(5, 3) = 300;
        pg.at(6, 3) = 200;
        const PoolRelevel rv = pools_on_ground(pg.pool, PoolGrid::V, pg.ground_fn());
        CHECK(rv.rimmed == 1);
        CHECK(rv.drop_mm == 600);
        CHECK(pg.level_of(3, 3) == 200);
        CHECK(pg.level_of(5, 3) == 200);
        // Every vertex of the pool at its edge now stands at most on its ground.
        for (const PoolPoint& p : pg.pool) {
            const int x = static_cast<int>(p.vertex % PoolGrid::V);
            const int y = static_cast<int>(p.vertex / PoolGrid::V);
            const bool edge = x == 2 || x == 5 || y == 2 || y == 5;
            if (edge && !(x == 5 && y == 3)) {
                CHECK(pg.at(x, y) >= p.level);
            }
        }
    }
    // Too little water left: the pool is removed.
    {
        PoolGrid pg(800, 100);
        pg.at(5, 3) = 300;
        pg.at(6, 3) = 200;
        const PoolRelevel rv = pools_on_ground(pg.pool, PoolGrid::V, pg.ground_fn());
        CHECK(rv.dried == 1);
        CHECK(pg.pool.empty());
    }
    // An outlet (the water leaves there on the flooded ground) does not lower it.
    {
        PoolGrid pg(800, 0);
        pg.at(5, 3) = 600;
        pg.at(6, 3) = 200;
        for (PoolPoint& p : pg.pool) {
            p.outlet = p.vertex == static_cast<std::uint32_t>(3 * PoolGrid::V + 5);
        }
        const PoolRelevel rv = pools_on_ground(pg.pool, PoolGrid::V, pg.ground_fn());
        CHECK(rv.rimmed == 0);
        CHECK(pg.level_of(3, 3) == 800);
    }
    // A carved ring vertex with high ground beyond: the shore moves out one
    // vertex, the level stays.
    {
        PoolGrid pg(800, 0);
        pg.at(5, 3) = 300;
        const PoolRelevel rv = pools_on_ground(pg.pool, PoolGrid::V, pg.ground_fn());
        CHECK(rv.rimmed == 0);
        CHECK(rv.shore == 3);  // (6, 2), (6, 3), (6, 4): ground at or over the level
        CHECK(pg.level_of(6, 3) == 800);
        CHECK(std::is_sorted(pg.pool.begin(), pg.pool.end(), [](const PoolPoint& a, const PoolPoint& b) { return a.vertex < b.vertex; }));
    }
    // Other water beyond the ring (a stream at 500 mm) is the rim: the pool
    // meets it at its level, with no step.
    {
        PoolGrid pg(800, 0);
        pg.at(5, 3) = 300;
        pg.at(6, 3) = 200;
        PoolGround g = pg.ground_fn();
        g.other = [](int x, int y) -> std::optional<std::int64_t> {
            return x == 6 && y == 3 ? std::optional<std::int64_t>(500) : std::nullopt;
        };
        (void)pools_on_ground(pg.pool, PoolGrid::V, g);
        CHECK(pg.level_of(3, 3) == 500);
    }
}

TEST_CASE("U293 V3D-12 r19: toward its own outflow, cut through the ring, a pool keeps its level and fades out") {
    PoolGrid pg(800, 0);
    pg.at(5, 3) = 300;
    pg.at(6, 3) = 200;
    PoolGround g = pg.ground_fn();
    g.stream = [](int x, int y) -> std::optional<std::int64_t> { return x >= 6 && y == 3 ? std::optional<std::int64_t>(450) : std::nullopt; };
    const PoolRelevel rv = pools_on_ground(pg.pool, PoolGrid::V, g);
    CHECK(rv.rimmed == 0);
    CHECK(rv.outlets == 1);
    CHECK(pg.level_of(3, 3) == 800);
    for (const PoolPoint& p : pg.pool) {
        CHECK(p.outlet == (p.vertex == static_cast<std::uint32_t>(3 * PoolGrid::V + 5)));
    }
    // A stream at or over the level beside the ring (one that runs in) is the rim: no change.
    PoolGrid in(800, 0);
    in.at(5, 3) = 300;
    in.at(6, 3) = 200;
    PoolGround gi = in.ground_fn();
    gi.stream = [](int x, int y) -> std::optional<std::int64_t> { return x >= 6 && y == 3 ? std::optional<std::int64_t>(900) : std::nullopt; };
    const PoolRelevel ri = pools_on_ground(in.pool, PoolGrid::V, gi);
    CHECK(ri.rimmed == 0);
    CHECK(ri.outlets == 0);
}

TEST_CASE("U291 V3D-12 r19: a stream held lower through a pool in a carved bed drains it") {
    PoolGrid pg(800, 0);
    PoolGround g = pg.ground_fn();
    g.drain = [](int x, int y) -> std::optional<std::int64_t> { return x == 4 && y == 4 ? std::optional<std::int64_t>(400) : std::nullopt; };
    const PoolRelevel rv = pools_on_ground(pg.pool, PoolGrid::V, g);
    CHECK(rv.rimmed == 1);
    CHECK(pg.level_of(3, 3) == 400);
    // Within POOL_DRAIN_TOL_MM it is the pool's own level (rounding): kept.
    PoolGrid near(800, 0);
    PoolGround gn = near.ground_fn();
    gn.drain = [](int, int) -> std::optional<std::int64_t> { return 800 - POOL_DRAIN_TOL_MM + 1; };
    CHECK(pools_on_ground(near.pool, PoolGrid::V, gn).rimmed == 0);
}

TEST_CASE("U292 V3D-12 r19: a canyon's floor narrows to its stream at the ends of the run") {
    WaterModel m;
    m.grid.s_mm = 4000;
    Piece p;
    p.kind = PieceKind::ribbon;
    p.w_in = 2000;
    p.w_out = 2000;
    for (int j = 0; j < 5; ++j) {
        p.p[static_cast<std::size_t>(j)] = {8000 * j, 0};
    }
    m.net.pieces.push_back(p);
    m.rl_first = {0, 3};
    m.rl_u = {0.0f, 2.0f, 4.0f};
    m.rl_canyon_mm = {100, 100, 100};
    m.piece_canyon = {1};
    m.rl_canyon_end_m = {0.0f, CANYON_TAPER_M / 2.0f, 2.0f * CANYON_TAPER_M};
    auto hit = [](int j) {
        PieceHit h;
        h.j = std::min(j, 3);
        h.b = 1;
        h.a = j >= 4 ? 1 : 0;
        return h;
    };
    const std::int64_t hw = 1000;
    CHECK(m.canyon_half_mm(0, hit(0)) == hw + CANYON_FLOOR_MM);                 // the end: a funnel
    CHECK(m.canyon_half_mm(0, hit(4)) == hw + 3 * m.grid.s_mm / 2);             // inside: r14's floor
    const std::int64_t mid = m.canyon_half_mm(0, hit(2));
    CHECK(mid > hw + CANYON_FLOOR_MM);
    CHECK(mid < hw + 3 * m.grid.s_mm / 2);
    // Without the distances (r18): the full floor everywhere.
    m.rl_canyon_end_m.clear();
    CHECK(m.canyon_half_mm(0, hit(0)) == hw + 3 * m.grid.s_mm / 2);
}

TEST_CASE("U294 V3D-12 r20: the valley's low across the flow, and none on a side slope or a plain") {
    const Fine v = fine(16, 4000, [](std::int64_t x, std::int64_t) { return 10000 + 3 * std::llabs(x - 4000) / 2; });
    const std::array<float, 2> east = {0.0f, 1.0f};  // flow +Z; the left normal is +X
    CHECK(valley_low_offset_mm(v.grid, v.field, PointMm{0, 0}, east) == 4000);
    CHECK(valley_low_offset_mm(v.grid, v.field, PointMm{8000, 0}, east) == -4000);
    CHECK(valley_low_offset_mm(v.grid, v.field, PointMm{4000, 0}, east) == 0);  // on the low already
    // The low past the search: a side slope here.
    CHECK(valley_low_offset_mm(v.grid, v.field, PointMm{-8000, 0}, east) == 0);
    const Fine slope = fine(16, 4000, [](std::int64_t x, std::int64_t z) { return 10000 + x / 2 - z / 10; });
    CHECK(valley_low_offset_mm(slope.grid, slope.field, PointMm{0, 0}, east) == 0);
    const Fine plain = fine(16, 4000, [](std::int64_t, std::int64_t) { return 10000; });
    CHECK(valley_low_offset_mm(plain.grid, plain.field, PointMm{0, 0}, east) == 0);
    // A dip shallower than VALLEY_GAIN_MM is not worth a move.
    const Fine dip = fine(16, 4000, [](std::int64_t x, std::int64_t) { return 10000 + 2 * VALLEY_GAIN_MM / 3 * std::min<std::int64_t>(std::llabs(x - 4000), 4000) / 4000; });
    CHECK(valley_low_offset_mm(dip.grid, dip.field, PointMm{0, 0}, east) == 0);
}

TEST_CASE("U295 V3D-12 r20: a stream's pieces follow the drawn valley's low line and still join") {
    // A small stream along row 8 (centres at Z = 0) east into the sea at
    // x >= 12, in a valley whose low runs along Z = 4 m, 4 m off the centres.
    const Grid g = straight(2, 11, static_cast<std::uint32_t>(T), 1);
    const WaterInputs in = g.inputs();
    const Fine f = fine(16, 4000, [](std::int64_t x, std::int64_t z) { return 20000 - x / 50 + 3 * std::llabs(z - 4000) / 2; });
    WaterBuild b;
    b.in = &in;
    b.grid = f.grid;
    b.field = f.field;
    WaterBuild old = b;
    old.valley_r20 = false;
    const WaterModel m = build_water_model(b);
    const WaterModel m0 = build_water_model(old);
    REQUIRE(m.net.pieces.size() == m0.net.pieces.size());
    CHECK(m0.valley_moved == 0);
    CHECK(m.valley_moved == 9);  // cells 2 to 10; cell 11 runs into the sea
    for (int x = 2; x <= 11; ++x) {
        const Piece& p = piece_of(m.net, g.at(x, 8));
        const Piece& p0 = piece_of(m0.net, g.at(x, 8));
        REQUIRE(p.kind == PieceKind::ribbon);
        CHECK(p0.p[2].z == 0);
        CHECK(p.p[2].x == p0.p[2].x);
        CHECK(p.p[2].z == (x <= 9 ? 4000 : (x == 10 ? 3500 : 500)));  // P2 = (I + 2 C + O) / 4
        if (x < 11) {
            CHECK(p.p[4] == piece_of(m.net, g.at(x + 1, 8)).p[0]);  // the pieces still join
        }
    }
    // T176's measure: off the low line before, on it after.
    const StreamLowStats a = stream_low_stats(m0, f.drawn);
    const StreamLowStats c = stream_low_stats(m, f.drawn);
    CHECK(a.sections > 0);
    CHECK(a.off_low > a.sections / 2);
    CHECK(c.off_low < a.off_low / 4);
    // The levels still never rise downstream.
    for (std::size_t pi = 0; pi + 1 < m.rl_first.size(); ++pi) {
        for (std::uint32_t i = m.rl_first[pi] + 1; i < m.rl_first[pi + 1]; ++i) {
            CHECK(m.rl_level[i] <= m.rl_level[i - 1]);
        }
    }
}

TEST_CASE("U296 V3D-12 r20: the deepest pool is reported as drawn") {
    PitStream pit(2000, 10000);
    REQUIRE(pit.m.deepest_pool);
    CHECK(pit.m.deepest_flood_mm > POOL_MIN_DEPTH_MM);
    CHECK(pit.m.deepest_pool_mm <= pit.m.deepest_flood_mm);
    const int xf = static_cast<int>((pit.m.deepest_pool->x - pit.m.grid.origin_mm) / pit.m.grid.s_mm);
    const int yf = static_cast<int>((pit.m.deepest_pool->z - pit.m.grid.origin_mm) / pit.m.grid.s_mm);
    CHECK(pit.m.pool_at_vertex(xf, yf));
    const std::int64_t drawn = pit.m.carve_mm(pit.m.vertex_mm(xf, yf), pit.f.field(xf, yf));
    CHECK(pit.m.level_at_vertex(xf, yf) - drawn == pit.m.deepest_pool_mm);
}

// --- r21 (r18 B decided by Paul, 2026-12-12: carve a bed) ------------------------------

TEST_CASE("U302 V3D-12 r21: the wide bed's weight by width and fall; the draped share of a sunk section") {
    CHECK(wide_bed_weight(1000, 0.0f) == 0.0f);
    CHECK(wide_bed_weight(WIDE_BED_FROM_MM, 0.0f) == 0.0f);
    CHECK(wide_bed_weight(1750, 0.0f) == doctest::Approx(0.5));
    CHECK(wide_bed_weight(WIDE_BED_MM, 0.0f) == 1.0f);
    CHECK(wide_bed_weight(8000, BED_FALL_FROM) == 1.0f);
    CHECK(wide_bed_weight(8000, BED_FALL_TO) == 0.0f);
    CHECK(wide_bed_weight(8000, 2.0f) == 0.0f);
    float prev = 2.0f;
    for (float g = 0.0f; g <= 1.0f; g += 0.01f) {
        const float w = wide_bed_weight(4000, g);
        CHECK(w <= prev);  // shallower with the fall, never deeper
        prev = w;
    }
    CHECK(drape_form(1.0f, 0.0f) == 1.0f);
    CHECK(drape_form(1.0f, 1.0f) == 0.0f);
    CHECK(drape_form(1.0f, 0.25f) == doctest::Approx(0.75));
    CHECK(drape_form(0.1f, 0.0f) == 0.0f);
}

TEST_CASE("U303 V3D-12 r21: a wide white stream on flat banks lies in a carved bed under them; a cascade keeps its drape") {
    // A stream 4 m wide along row 8 east into the sea, on ground flat across
    // the flow: falling 1 in 7 (white water, q >= 0.5, under BED_FALL_FROM)
    // and 1 in 1 (a cascade, past BED_FALL_TO).
    Grid g = straight(2, 11, static_cast<std::uint32_t>(128 * T), 1);
    g.riv(11, 2, 0, 1, static_cast<std::uint32_t>(T));  // a class 1 cell elsewhere gives T
    const WaterInputs in = g.inputs();
    for (const int run : {7, 1}) {
        const Fine f = fine(16, 4000, [run](std::int64_t x, std::int64_t) { return 200000 - x / run; });
        WaterBuild b;
        b.in = &in;
        b.grid = f.grid;
        b.field = f.field;
        WaterBuild old = b;
        old.bed_r21 = false;
        const WaterModel m = build_water_model(b);
        const WaterModel m0 = build_water_model(old);
        REQUIRE(m.rl_white.size() == m0.rl_white.size());
        std::int64_t white = 0, sunk = 0, sunk0 = 0, under = 0, over0 = 0;
        for (std::size_t pi = 0; pi + 1 < m.rl_first.size(); ++pi) {
            const Piece& p = m.net.pieces[pi];
            if (p.kind != PieceKind::ribbon) {
                continue;
            }
            const auto secs = ribbon_sections(p, m.grid);
            for (std::uint32_t i = m.rl_first[pi]; i < m.rl_first[pi + 1]; ++i) {
                if (m.rl_white[i] < DRAPE_FULL_Q || i - m.rl_first[pi] >= secs.size()) {
                    continue;
                }
                const PointMm q = secs[i - m.rl_first[pi]];
                if (q.x > 40000 || width_at(p, piece_hit(p, q)) < WIDE_BED_MM) {
                    continue;  // not the last cell: a stream into the sea rises out of its bed there
                }
                ++white;
                sunk += m.rl_sink[i] > 0.999f ? 1 : 0;
                sunk0 += m0.rl_sink[i] > 0.0f ? 1 : 0;
                // The land beside the stream (flat across): its uncarved height here.
                const float land_x = static_cast<float>(200000 - q.x / run) / 1000.0f;
                under += m.rl_surf[i] <= land_x - SINK_FREEBOARD_M + 0.02f ? 1 : 0;
                over0 += m0.rl_surf[i] > land_x + 0.05f ? 1 : 0;
            }
            // The drawn surface never rises along the piece.
            for (std::uint32_t i = m.rl_first[pi] + 1; i < m.rl_first[pi + 1]; ++i) {
                CHECK(m.rl_surf[i] <= m.rl_surf[i - 1] + 0.01f);
            }
        }
        REQUIRE(white > 0);
        CHECK(sunk0 == 0);  // r20: a white stream was never sunk
        if (run == 7) {
            CHECK(sunk == white);
            CHECK(under == white);  // its surface at or under its banks
            CHECK(over0 > white / 2);  // before: over the land
            CHECK(m.wide_beds > 0);
        } else {
            CHECK(sunk == 0);  // a cascade keeps r6's drape on its own rock
            CHECK(m.wide_beds == 0);
        }
    }
}

TEST_CASE("U304 V3D-12 r21: sunk, the drape lies level on its surface to the banks; the sheet is clipped at its soft edge") {
    // A carved bed: its floor at 0 out to 3 m, banks rising 1:1.
    const PointMm c{0, 0};
    const std::array<float, 2> left = {0.0f, 1.0f};
    const GroundFn ground = [](float, float Z) { return std::max(0.0f, std::fabs(Z) - 3.0f); };
    const std::int64_t hw = 2500;
    const float surface = 0.5f;
    const RibbonSection lv = ribbon_across(c, left, hw, 1.0f, ground, 0, surface - ribbon_depth_m(2 * hw), false, 1.0f, 1.5f);
    const RibbonSection d0 = ribbon_drape(lv, c, left, hw, 1.0f, ground, 0, false, 1.0f, 1.0f, surface);
    const RibbonSection d1 = ribbon_drape(lv, c, left, hw, 1.0f, ground, 0, false, 1.0f, 1.0f, surface, 0.0f, 1.0f);
    for (const int v : {1, 3}) {
        const auto k = static_cast<std::size_t>(v);
        CHECK(d0.pos[k][1] < surface - 0.3f);  // r6: on its ground (the bed)
        CHECK(d1.pos[k][1] == doctest::Approx(static_cast<double>(surface)).epsilon(1e-4));  // r21: level on the sunk surface
    }
    for (const int v : {0, 4}) {
        const auto k = static_cast<std::size_t>(v);
        CHECK(std::fabs(d1.off[k]) >= 3.4f);  // out to the bank, where the ground reaches the surface
        CHECK(std::fabs(d1.off[k]) > std::fabs(d0.off[k]));
        CHECK(d1.pos[k][1] <= ground(0.0f, d1.off[k]) - RIBBON_EDGE_UNDER_M + 1e-4f);
    }
    // The sheet past its soft edge: with a level hanging 1 m over flat
    // ground, r12 let it come down over 1.5 m (a ring cell standing in the
    // open); clipped, it lies under the ground there.
    const Fine f = fine(4, 4000, [](std::int64_t, std::int64_t) { return 0; });
    SheetSample sm;
    sm.hit = true;
    sm.lv = 1.0f;
    sm.hang = 1.0f;
    sm.h = 2.0f;
    sm.e = 0.2f;
    sm.a = 2.3f;  // past h + e, still on r12's fall (0.15 m over the ground)
    sm.cov = 0.0f;
    sm.edge = 1.0f;
    const SheetVertex open = sheet_vertex(f.drawn, sm, 0.0f, 0.0f);
    CHECK(open.y > 0.0f);
    sm.clip = true;
    const SheetVertex cl = sheet_vertex(f.drawn, sm, 0.0f, 0.0f);
    CHECK(cl.y <= -SHEET_DIVE_M + 1e-5f);
    sm.a = 1.5f;  // inside the width: unchanged
    CHECK(sheet_vertex(f.drawn, sm, 0.0f, 0.0f).y == doctest::Approx(static_cast<double>(1.0f + SHEET_LIFT_M)));
    // Past a run's end by more than the soft edge: clipped too.
    sm.past = 1.0f;
    CHECK(sheet_vertex(f.drawn, sm, 0.0f, 0.0f).y <= -SHEET_DIVE_M + 1e-5f);
}

namespace {

// V3D-14 6.12: cover inputs over a PitStream (a still pool on a stream), all
// one ground type, with the water filter and the bog plants on.
struct BogWorld {
    PitStream pit{2000, 10000};
    Layout layout;
    GroundCells cells;
    WaterFilter wf;
    CoverInputs in;
    CoverV9 v9;
    explicit BogWorld(std::uint8_t type) {
        layout.n = pit.g.n;
        layout.origin = -8.0f * static_cast<float>(pit.g.n);
        const std::size_t c = static_cast<std::size_t>(pit.g.n) * static_cast<std::size_t>(pit.g.n);
        cells.type.assign(c, type);
        cells.painted.assign(c, 0);
        cells.rock.assign(c, 0);
        cells.snow.assign(c, 0);
        wf = WaterFilter{&pit.m, &pit.f.drawn};
        in.layout = &layout;
        in.elevation = pit.g.e;
        in.water = pit.g.water;
        in.cells = &cells;
        in.field = &pit.f.drawn;
        in.seed = 42;
        in.water_filter = &wf;
        in.river_cells = true;
        in.bog = true;
        v9.cells[10] = 4;
    }
    std::array<std::vector<CoverInstance>, 12> draws() const {
        std::array<std::vector<CoverInstance>, 12> out;
        for (int j = 0; j < pit.g.n / 2; ++j) {
            for (int i = 0; i < pit.g.n / 2; ++i) {
                append_bog_plants(in, i, j, v9, {}, out);
            }
        }
        return out;
    }
};

}  // namespace

TEST_CASE("U331 (V3D-14 6.12) bog plants on a pool: in the shallows and on the bank, grounded, deterministic; none on rock or snow, none when off") {
    const BogWorld fen(5);
    const auto a = fen.draws();
    const auto b = fen.draws();
    REQUIRE(a[10].size() > 0);
    REQUIRE(a[7].size() > 0);
    for (const int k : {7, 10}) {
        REQUIRE(a[static_cast<std::size_t>(k)].size() == b[static_cast<std::size_t>(k)].size());
        for (std::size_t q = 0; q < a[static_cast<std::size_t>(k)].size(); ++q) {
            const CoverInstance& x = a[static_cast<std::size_t>(k)][q];
            const CoverInstance& y = b[static_cast<std::size_t>(k)][q];
            CHECK(x.x == y.x);
            CHECK(x.z == y.z);
            CHECK(x.y == y.y);
            CHECK(x.scale_pm == y.scale_pm);
            CHECK(x.cell == y.cell);
        }
    }
    int in_water = 0;
    for (const int k : {7, 10}) {
        for (const CoverInstance& c : a[static_cast<std::size_t>(k)]) {
            // No root above the drawn ground or bed.
            CHECK(c.y <= ground_drawn(fen.pit.f.drawn, c.x, c.z));
            if (const std::optional<float> lv = fen.pit.m.water_level(fen.pit.f.drawn, c.x, c.z)) {
                const float depth = *lv - ground_drawn(fen.pit.f.drawn, c.x, c.z);
                CHECK(depth <= (k == 10 ? BOG_REED_MAX_M : BOG_SEDGE_MAX_M));
                in_water += depth > 0.0f ? 1 : 0;
            }
        }
    }
    CHECK(in_water > 0);  // some stand in the pool's shallows
    // The pool's middle (deeper than the reeds' limit) holds none. r9: the
    // density no longer drops to nothing in the gaps between clumps, so the
    // shallows within the depth rule get plants closer to the middle;
    // the depth rule above is the bound, and the middle stays clear.
    const std::optional<float> mid = fen.pit.m.water_level(fen.pit.f.drawn, -16.0f, 0.0f);
    REQUIRE(mid.has_value());
    CHECK(*mid - ground_drawn(fen.pit.f.drawn, -16.0f, 0.0f) > BOG_REED_MAX_M);
    for (const CoverInstance& c : a[10]) {
        CHECK(std::hypot(c.x + 16.0f, c.z) > 2.0f);
    }
    // Off: nothing. Rock and snow: nothing.
    BogWorld off(5);
    off.in.bog = false;
    const auto o = off.draws();
    CHECK(o[10].empty());
    CHECK(o[7].empty());
    for (const std::uint8_t t : {std::uint8_t{11}, std::uint8_t{12}, std::uint8_t{9}}) {
        const auto r = BogWorld(t).draws();
        CHECK(r[10].empty());
        CHECK(r[7].empty());
    }
    // Fen water gets more than steppe water.
    const auto st = BogWorld(6).draws();
    CHECK(st[10].size() + st[7].size() < a[10].size() + a[7].size());
}

TEST_CASE("U370 (V3D-14 r10 6.15) stone_wake: a soft oval round an in-stream stone, longer downstream, no step") {
    for (const float r : {0.2f, 0.4f, 0.6f}) {
        for (const float hw : {0.6f, 1.5f}) {
            CHECK(stone_wake(0.0f, 0.0f, r, hw) == doctest::Approx(1.0));
            const float tail = 2.0f * r + STONE_WAKE_TAIL_M;
            const float head = r + STONE_WAKE_HEAD_M;
            const float across = r + STONE_WAKE_ACROSS_HW * hw + STONE_WAKE_PAD_M;
            // Nothing at and past the outline, in every direction.
            CHECK(stone_wake(tail, 0.0f, r, hw) == 0.0f);
            CHECK(stone_wake(-head, 0.0f, r, hw) == 0.0f);
            CHECK(stone_wake(0.0f, across, r, hw) == 0.0f);
            CHECK(stone_wake(0.0f, -across, r, hw) == 0.0f);
            CHECK(stone_wake(tail + 1.0f, 0.3f, r, hw) == 0.0f);
            // Longer downstream than upstream, symmetric across.
            CHECK(stone_wake(-0.6f * head, 0.0f, r, hw) < stone_wake(0.6f * head, 0.0f, r, hw));
            CHECK(stone_wake(0.5f, 0.3f, r, hw) == stone_wake(0.5f, -0.3f, r, hw));
            // Falling steadily outward along rays, never by a step (at most
            // 0.35 per 5 cm on the short upstream side of the smallest
            // stone: the old rule jumped from 1 to the strip's q).
            for (const float ang : {0.0f, 0.7f, 1.57f, 2.4f, 3.14f}) {
                float last = 1.0f;
                for (float t = 0.0f; t <= 3.0f; t += 0.05f) {
                    const float w = stone_wake(t * std::cos(ang), t * std::sin(ang), r, hw);
                    CHECK(w >= 0.0f);
                    CHECK(w <= 1.0f);
                    CHECK(w <= last + 1e-6f);
                    CHECK(last - w <= 0.35f);
                    last = w;
                }
                CHECK(last == 0.0f);
            }
        }
    }
}

TEST_CASE("U371 (V3D-14 r10 6.15) a stream's in-stream stones mark a wake in COLOR.b, never q = 1 across their sections") {
    // Streams 2 m wide on slopes from steep (white, drawn by the sheet) to a
    // riffle (q about 0.3 to 0.5, the ribbon's own foam): some carry wakes.
    float most = 0.0f;
    int with_stones = 0;
    for (const int fall : {3, 6, 7, 8, 9, 10, 16}) {
        Grid g = straight(2, 9, static_cast<std::uint32_t>(T * 64), 1);
        const WaterInputs in = g.inputs();
        const Fine f = fine(16, 4000, [fall](std::int64_t x, std::int64_t) { return 90000 - x / fall; });
        WaterModel m = model(in, f);
        for (Piece& p : m.net.pieces) {
            if (p.kind == PieceKind::ribbon) {
                p.w_out = std::max<std::int64_t>(p.w_out, 2000);  // 2 m wide: stones in the stream
            }
        }
        std::vector<std::uint32_t> ids;
        for (std::uint32_t i = 0; i < m.net.pieces.size(); ++i) {
            if (!m.net.pieces[i].is_channel()) {
                ids.push_back(i);
            }
        }
        WaterMeshData d;
        ribbon_mesh(m, f.drawn, ids, 0, d);
        REQUIRE(d.rim.size() == d.vertex_count());
        std::vector<const WaterStone*> stream;
        for (const WaterStone& s : d.stones) {
            if (s.kind == StoneKind::stream) {
                stream.push_back(&s);
            }
        }
        with_stones += stream.empty() ? 0 : 1;
        for (std::size_t v = 0; v < d.vertex_count(); ++v) {
            CHECK(d.rim[v] >= 0.0f);
            CHECK(d.rim[v] <= 1.0f);
            most = std::max(most, d.rim[v]);
            if (d.rim[v] > 0.0f) {
                // Within the wake's reach of some stream stone.
                float nearest = 1.0e9f;
                for (const WaterStone* s : stream) {
                    nearest = std::min(nearest, std::hypot(d.positions[3 * v] - s->x, d.positions[3 * v + 2] - s->z));
                }
                CHECK(nearest <= 3.0f);
            }
        }
        // The white share is one value across each section (no joints here).
        for (std::size_t s = 0; s < d.section_first.size(); ++s) {
            const std::uint32_t f0 = d.section_first[s];
            for (std::uint32_t v = f0 + 1; v < f0 + d.section_count[s]; ++v) {
                CHECK(d.white[v] == d.white[f0]);
            }
        }
        // LOD 1 has no stones and no wake.
        WaterMeshData d1;
        ribbon_mesh(m, f.drawn, ids, 1, d1);
        for (const float r : d1.rim) {
            CHECK(r == 0.0f);
        }
    }
    CHECK(with_stones > 0);
    CHECK(most > 0.3f);
}

TEST_CASE("U372 (V3D-14 r10 6.12) with the bog plants on, the reeds at the water's edge are theirs: no coarse ring reeds") {
    for (const std::uint8_t type : {std::uint8_t{1}, std::uint8_t{4}}) {
        BogWorld r10(type);
        BogWorld r9(type);
        r9.in.bog_r9 = true;
        const auto ordinary = [](const BogWorld& w) {
            // cover_candidates_v9 less the bog draws (the same, deterministic).
            std::vector<CoverInstance> left;
            for (int j = 0; j < w.pit.g.n / 2; ++j) {
                for (int i = 0; i < w.pit.g.n / 2; ++i) {
                    const auto all = cover_candidates_v9(w.in, i, j, w.v9);
                    std::array<std::vector<CoverInstance>, 12> bog;
                    append_bog_plants(w.in, i, j, w.v9, {}, bog);
                    std::multiset<std::pair<float, float>> b;
                    for (const CoverInstance& c : bog[10]) {
                        b.insert({c.x, c.z});
                    }
                    for (const CoverInstance& c : all[10]) {
                        const auto it = b.find({c.x, c.z});
                        if (it != b.end()) {
                            b.erase(it);
                        } else {
                            left.push_back(c);
                        }
                    }
                }
            }
            return left;
        };
        const auto a = ordinary(r10);
        const auto b = ordinary(r9);
        CHECK(a.size() <= b.size());
        const float lo = -8.0f * static_cast<float>(r10.pit.g.n);
        std::size_t unexplained = 0;
        for (const CoverInstance& c : a) {
            // Each left is the ground's own reed bed (marsh) or the slow
            // strip's bank band at its tile's centre; none from the rings.
            const float Xc = 2.0f * std::floor((c.x - lo) / 2.0f) + 1.0f + lo;
            const float Zc = 2.0f * std::floor((c.z - lo) / 2.0f) + 1.0f + lo;
            const CoverGround gr = cover_ground_at(r10.in, static_cast<double>(Xc), static_cast<double>(Zc));
            unexplained += COVER_DENSITY_V9[gr.base][10] == 0 && !(r10.wf.bank_band(Xc, Zc) > 0.0f) ? 1u : 0u;
        }
        CHECK(unexplained == 0);
    }
}
