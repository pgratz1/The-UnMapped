#include "terrain/water.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <limits>
#include <map>
#include <stdexcept>

#include "terrain/detail.hpp"
#include "terrain/ground.hpp"

namespace unmapped::terrain {

namespace {

std::size_t at(int n, int x, int y) {
    return static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x);
}

bool inside(int n, int x, int y) { return x >= 0 && y >= 0 && x < n && y < n; }

std::int64_t sq(std::int64_t v) { return v * v; }

// The cell index downstream of k (-1 off the map or no direction).
std::int32_t down_of(const WaterInputs& in, std::size_t k) {
    const std::uint8_t d = in.flow_dir[k];
    if (d > 7) {
        return -1;
    }
    const int x = static_cast<int>(k % static_cast<std::size_t>(in.n)) + W_D8_DX[d];
    const int y = static_cast<int>(k / static_cast<std::size_t>(in.n)) + W_D8_DY[d];
    return inside(in.n, x, y) ? static_cast<std::int32_t>(at(in.n, x, y)) : -1;
}

bool is_river(const WaterInputs& in, std::size_t k) { return in.water[k] == 1 && in.river[k] >= 1; }

std::array<float, 2> unit(std::int64_t dx, std::int64_t dz) {
    const double l = std::sqrt(static_cast<double>(dx) * static_cast<double>(dx) + static_cast<double>(dz) * static_cast<double>(dz));
    if (l <= 0.0) {
        return {0.0f, -1.0f};
    }
    return {static_cast<float>(static_cast<double>(dx) / l), static_cast<float>(static_cast<double>(dz) / l)};
}

std::array<float, 2> mean_dir(std::array<float, 2> a, std::array<float, 2> b) {
    const float x = a[0] + b[0];
    const float z = a[1] + b[1];
    const float l = std::sqrt(x * x + z * z);
    if (l < 1e-6f) {
        return a;
    }
    return {x / l, z / l};
}

float heading_to(float fx, float fz, float tx, float tz) {
    // 0 north (-Z), 90 east (+X).
    double h = std::atan2(static_cast<double>(tx - fx), static_cast<double>(-(tz - fz))) * 180.0 / 3.14159265358979323846;
    if (h < 0.0) {
        h += 360.0;
    }
    return static_cast<float>(h);
}

// Appends a triangle so that it is clockwise seen from above (Godot's front face).
void tri(std::vector<std::uint32_t>& idx, const std::vector<float>& pos, std::uint32_t a, std::uint32_t b, std::uint32_t c) {
    const float ax = pos[3 * a], az = pos[3 * a + 2];
    const float bx = pos[3 * b], bz = pos[3 * b + 2];
    const float cx = pos[3 * c], cz = pos[3 * c + 2];
    const float cross_y = (bz - az) * (cx - ax) - (bx - ax) * (cz - az);
    idx.push_back(a);
    if (cross_y <= 0.0f) {
        idx.push_back(b);
        idx.push_back(c);
    } else {
        idx.push_back(c);
        idx.push_back(b);
    }
}

}  // namespace

// --- Tables -------------------------------------------------------------------------

std::int32_t river_depth_mm(int c) noexcept { return std::min(2500, 400 + 150 * (std::max(c, 1) - 1)); }

std::int32_t river_speed_mms(int c) noexcept { return std::min(1200, 300 + 70 * std::max(c, 1)); }

std::int64_t hydraulic_width_mm(std::int64_t a, std::int64_t t) noexcept {
    if (t <= 0) {
        return WIDTH_MAX_MM;
    }
    return std::min<std::int64_t>(WIDTH_MAX_MM, isqrt64(4000000 * std::max<std::int64_t>(a, 0) / t));
}

std::int64_t node_width_mm(std::int64_t a, std::int64_t t, std::int64_t u) noexcept {
    const std::int64_t wa = hydraulic_width_mm(a, t);
    return TRICKLE_MM + fdiv((wa - TRICKLE_MM) * std::clamp<std::int64_t>(u, 0, TAPER_MM), TAPER_MM);
}

std::optional<std::int64_t> river_threshold(const WaterInputs& in) {
    if (in.water.empty() || in.river.empty() || in.flow_accum.empty()) {
        return std::nullopt;
    }
    std::optional<std::int64_t> one;
    std::optional<std::int64_t> any;
    for (std::size_t k = 0; k < in.water.size(); ++k) {
        if (!is_river(in, k)) {
            continue;
        }
        const std::int64_t a = in.flow_accum[k];
        any = any ? std::min(*any, a) : a;
        if (in.river[k] == 1) {
            one = one ? std::min(*one, a) : a;
        }
    }
    return one ? one : any;
}

// --- Lakes ----------------------------------------------------------------------------

Lakes build_lakes(const WaterInputs& in) {
    Lakes out;
    const int n = in.n;
    const std::size_t cells = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    out.of_cell.assign(cells, -1);
    if (in.water.empty() || in.elevation.empty()) {
        return out;
    }
    auto level = [&in](std::size_t k) {
        const std::int64_t d = in.water_depth.empty() ? 0 : in.water_depth[k];
        return 100 * (static_cast<std::int64_t>(in.elevation[k]) + d);
    };
    if (!in.lake.empty()) {
        std::map<std::uint32_t, std::size_t> first;
        for (std::size_t k = 0; k < cells; ++k) {
            if (in.water[k] == 2) {
                first.emplace(in.lake[k], k);
            }
        }
        std::map<std::uint32_t, std::int32_t> slot;
        for (const auto& [id, k] : first) {
            slot[id] = static_cast<std::int32_t>(out.lakes.size());
            out.lakes.push_back(Lake{id, level(k), 0, false});
        }
        for (std::size_t k = 0; k < cells; ++k) {
            if (in.water[k] == 2) {
                out.of_cell[k] = slot[in.lake[k]];
            }
        }
    } else {
        std::vector<std::size_t> stack;
        for (std::size_t k = 0; k < cells; ++k) {
            if (in.water[k] != 2 || out.of_cell[k] >= 0) {
                continue;
            }
            const auto idx = static_cast<std::int32_t>(out.lakes.size());
            const std::int64_t L = level(k);
            out.lakes.push_back(Lake{static_cast<std::uint32_t>(idx + 1), L, 0, false});
            out.of_cell[k] = idx;
            stack.push_back(k);
            while (!stack.empty()) {
                const std::size_t c = stack.back();
                stack.pop_back();
                const int x = static_cast<int>(c % static_cast<std::size_t>(n));
                const int y = static_cast<int>(c / static_cast<std::size_t>(n));
                const int nx[4] = {x + 1, x, x - 1, x};
                const int ny[4] = {y, y + 1, y, y - 1};
                for (int q = 0; q < 4; ++q) {
                    if (!inside(n, nx[q], ny[q])) {
                        continue;
                    }
                    const std::size_t m = at(n, nx[q], ny[q]);
                    if (in.water[m] == 2 && out.of_cell[m] < 0 && level(m) == L) {
                        out.of_cell[m] = idx;
                        stack.push_back(m);
                    }
                }
            }
        }
    }
    // Cell counts and the stained rule (5.2).
    std::vector<std::int32_t> seen(cells, -1);
    std::vector<std::uint32_t> land(out.lakes.size(), 0);
    std::vector<std::uint32_t> wet(out.lakes.size(), 0);
    for (std::size_t k = 0; k < cells; ++k) {
        const std::int32_t li = out.of_cell[k];
        if (li < 0) {
            continue;
        }
        ++out.lakes[static_cast<std::size_t>(li)].cells;
        const int x = static_cast<int>(k % static_cast<std::size_t>(n));
        const int y = static_cast<int>(k / static_cast<std::size_t>(n));
        for (int q = 0; q < 8; ++q) {
            const int ax = x + W_D8_DX[static_cast<std::size_t>(q)];
            const int ay = y + W_D8_DY[static_cast<std::size_t>(q)];
            if (!inside(n, ax, ay)) {
                continue;
            }
            const std::size_t m = at(n, ax, ay);
            if (in.water[m] >= 2 || seen[m] == li) {
                continue;
            }
            seen[m] = li;
            ++land[static_cast<std::size_t>(li)];
            if (!in.ground_type.empty() && (in.ground_type[m] == 4 || in.ground_type[m] == 5)) {
                ++wet[static_cast<std::size_t>(li)];
            }
        }
    }
    for (std::size_t i = 0; i < out.lakes.size(); ++i) {
        out.lakes[i].stained = 2 * wet[i] > land[i];
    }
    return out;
}

// --- Tracing ------------------------------------------------------------------------------

PointMm cell_centre_mm(int n, int x, int y) noexcept {
    return {16000 * (static_cast<std::int64_t>(x) - n / 2), 16000 * (static_cast<std::int64_t>(y) - n / 2)};
}

std::size_t RiverNet::channel_count() const noexcept {
    return static_cast<std::size_t>(std::count_if(pieces.begin(), pieces.end(), [](const Piece& p) { return p.is_channel(); }));
}

std::size_t RiverNet::ribbon_count() const noexcept { return pieces.size() - channel_count(); }

RiverNet water_net_only(const WaterInputs& in, const Lakes& lakes, std::int64_t s_mm, bool detail) {
    RiverNet net;
    net.n = in.n;
    net.s_mm = s_mm;
    const std::size_t cells = static_cast<std::size_t>(in.n) * static_cast<std::size_t>(in.n);
    net.first.assign(cells + 1, 0);
    net.has_channel.assign(cells, 0);
    net.u_out.assign(cells, -1);
    net.s_out.assign(cells, 0);
    net.down.assign(cells, -1);
    net.down_water.assign(cells, 0);
    if (!detail || in.water.empty() || in.river.empty() || in.flow_dir.empty() || in.flow_accum.empty() ||
        in.elevation.empty()) {
        return net;
    }
    const std::optional<std::int64_t> T = river_threshold(in);
    if (!T || *T <= 0) {
        return net;
    }
    net.threshold = *T;
    const int n = in.n;
    // The order of 3.5 pass 1: ascending flow_accum, ties ascending index.
    for (std::size_t k = 0; k < cells; ++k) {
        if (is_river(in, k) && down_of(in, k) >= 0) {
            net.order.push_back(static_cast<std::uint32_t>(k));
            net.down[k] = down_of(in, k);
            net.down_water[k] = in.water[static_cast<std::size_t>(net.down[k])];
        }
    }
    std::stable_sort(net.order.begin(), net.order.end(),
                     [&in](std::uint32_t a, std::uint32_t b) { return in.flow_accum[a] < in.flow_accum[b]; });
    auto traced = [&net](std::size_t k) { return net.down[k] >= 0; };
    auto half = [](std::uint8_t code) { return (code & 1u) != 0 ? HALF_DIAG_MM : HALF_ORTH_MM; };
    // The in-nodes of k: (u, kind) in D8 code order.
    auto in_nodes = [&](std::size_t k, std::vector<std::pair<std::int32_t, InKind>>& out) {
        out.clear();
        const int x = static_cast<int>(k % static_cast<std::size_t>(n));
        const int y = static_cast<int>(k / static_cast<std::size_t>(n));
        for (int c = 0; c < 8; ++c) {
            const int ux = x + W_D8_DX[static_cast<std::size_t>(c)];
            const int uy = y + W_D8_DY[static_cast<std::size_t>(c)];
            if (!inside(n, ux, uy)) {
                continue;
            }
            const std::size_t u = at(n, ux, uy);
            if (down_of(in, u) != static_cast<std::int32_t>(k)) {
                continue;
            }
            if (in.water[u] == 1 && traced(u)) {
                out.emplace_back(static_cast<std::int32_t>(u), InKind::river);
            } else if (in.water[u] == 2) {
                out.emplace_back(static_cast<std::int32_t>(u), InKind::lake);
            }
        }
    };
    std::vector<std::pair<std::int32_t, InKind>> ins;
    // U (3.3 taper).
    for (const std::uint32_t k : net.order) {
        in_nodes(k, ins);
        const std::int64_t h_out = half(in.flow_dir[k]);
        std::int64_t u = -1;
        for (const auto& [from, kind] : ins) {
            const std::int64_t ui = kind == InKind::lake ? TAPER_MM : std::max<std::int64_t>(0, net.u_out[static_cast<std::size_t>(from)]);
            u = std::max(u, ui + half(in.flow_dir[static_cast<std::size_t>(from)]) + h_out);
        }
        net.u_out[k] = ins.empty() ? h_out : u;
    }
    // Pieces in (k, u) order.
    for (std::size_t k = 0; k < cells; ++k) {
        net.first[k] = static_cast<std::uint32_t>(net.pieces.size());
        if (!traced(k)) {
            continue;
        }
        in_nodes(k, ins);
        const int x = static_cast<int>(k % static_cast<std::size_t>(n));
        const int y = static_cast<int>(k / static_cast<std::size_t>(n));
        const auto d = static_cast<std::size_t>(net.down[k]);
        const PointMm C = cell_centre_mm(n, x, y);
        const PointMm Cd = cell_centre_mm(n, static_cast<int>(d % static_cast<std::size_t>(n)), static_cast<int>(d / static_cast<std::size_t>(n)));
        const PointMm O{(C.x + Cd.x) / 2, (C.z + Cd.z) / 2};
        const std::int64_t A = in.flow_accum[k];
        const std::int64_t w_out = node_width_mm(A, *T, net.u_out[k]);
        auto make = [&](PointMm I, std::int32_t from, InKind kind, std::int64_t w_in) {
            Piece p;
            p.cell = static_cast<std::uint32_t>(k);
            p.from = from;
            p.in = kind;
            p.down = static_cast<std::int32_t>(d);
            for (int j = 0; j <= 4; ++j) {
                const std::int64_t a = sq(4 - j);
                const std::int64_t b = 2 * j * (4 - j);
                const std::int64_t c = sq(j);
                p.p[static_cast<std::size_t>(j)] = {(a * I.x + b * C.x + c * O.x) / 16, (a * I.z + b * C.z + c * O.z) / 16};
            }
            p.cls = in.river[k];
            p.depth_mm = river_depth_mm(p.cls);
            p.w_in = w_in;
            p.w_out = w_out;
            p.kind = w_in >= channel_min_width_mm(s_mm) ? PieceKind::channel : PieceKind::ribbon;
            p.stained = !in.ground_type.empty() && (in.ground_type[k] == 4 || in.ground_type[k] == 5);
            p.fade_in = kind == InKind::lake;
            p.fade_out = in.water[d] == 2 || in.water[d] == 3;
            net.pieces.push_back(p);
        };
        if (ins.empty()) {
            make(C, -1, InKind::source, node_width_mm(A, *T, 0));
        }
        for (const auto& [from, kind] : ins) {
            const auto u = static_cast<std::size_t>(from);
            const PointMm Cu = cell_centre_mm(n, static_cast<int>(u % static_cast<std::size_t>(n)), static_cast<int>(u / static_cast<std::size_t>(n)));
            const PointMm I{(Cu.x + C.x) / 2, (Cu.z + C.z) / 2};
            const std::int64_t w_in = kind == InKind::lake ? node_width_mm(A, *T, TAPER_MM)
                                                           : node_width_mm(in.flow_accum[u], *T, net.u_out[u]);
            make(I, from, kind, w_in);
        }
    }
    net.first[cells] = static_cast<std::uint32_t>(net.pieces.size());
    // Entry pieces and per-cell channel flags; class range.
    for (std::size_t k = 0; k < cells; ++k) {
        for (std::uint32_t i = net.first[k]; i < net.first[k + 1]; ++i) {
            if (net.pieces[i].is_channel()) {
                net.has_channel[k] = 1;
            }
        }
    }
    bool any = false;
    for (Piece& p : net.pieces) {
        if (p.kind == PieceKind::channel &&
            (p.in == InKind::source || (p.in == InKind::river && net.has_channel[static_cast<std::size_t>(p.from)] == 0))) {
            p.kind = PieceKind::entry;
        }
        net.class_min = any ? std::min(net.class_min, p.cls) : p.cls;
        net.class_max = any ? std::max(net.class_max, p.cls) : p.cls;
        any = true;
    }
    (void)lakes;
    return net;
}

RiverNet trace_rivers(const WaterInputs& in, const Lakes& lakes, std::int64_t s_mm) {
    return water_net_only(in, lakes, s_mm, true);
}

PieceHit piece_hit(const Piece& p, PointMm v) noexcept {
    PieceHit best;
    bool have = false;
    for (int j = 0; j < 4; ++j) {
        const PointMm& A = p.p[static_cast<std::size_t>(j)];
        const PointMm& B = p.p[static_cast<std::size_t>(j + 1)];
        const std::int64_t dx = B.x - A.x;
        const std::int64_t dz = B.z - A.z;
        const std::int64_t b = std::max<std::int64_t>(1, dx * dx + dz * dz);
        std::int64_t a = (v.x - A.x) * dx + (v.z - A.z) * dz;
        std::int64_t r2 = 0;
        if (a > 0 && a < b) {
            r2 = sq(v.x - A.x) + sq(v.z - A.z) - (a * a) / b;
        } else if (a <= 0) {
            a = 0;
            r2 = sq(v.x - A.x) + sq(v.z - A.z);
        } else {
            a = b;
            r2 = sq(v.x - B.x) + sq(v.z - B.z);
        }
        if (!have || r2 < best.r2) {
            best = PieceHit{j, a, b, r2, 0};
            have = true;
        }
    }
    best.r = isqrt64(best.r2);
    return best;
}

std::int64_t along(std::int64_t x0, std::int64_t x1, const PieceHit& h) noexcept {
    return x0 + fdiv((x1 - x0) * (h.j * h.b + h.a), 4 * h.b);
}

std::int64_t width_at(const Piece& p, const PieceHit& h) noexcept { return along(p.w_in, p.w_out, h); }

std::int64_t level_at(const Piece& p, const PieceHit& h) noexcept { return along(p.s_in, p.s_out, h); }

float piece_opacity(const Piece& p, const PieceHit& h) noexcept {
    const float q = static_cast<float>(static_cast<double>(h.j * h.b + h.a) / static_cast<double>(4 * h.b));
    float o = 1.0f;
    if (p.fade_in) {
        o *= std::min(1.0f, 2.0f * q);
    }
    if (p.fade_out) {
        o *= std::clamp(2.0f * (1.0f - q), 0.0f, 1.0f);
    }
    return o;
}

// --- Levels ---------------------------------------------------------------------------

std::int64_t measure_node_level(const FieldGrid& grid, const FieldMm& field, PointMm p, std::int64_t hc) {
    const std::int64_t R = hc + MEASURE_PAD_MM;
    const std::int64_t s = grid.s_mm;
    const std::int64_t x0 = std::max<std::int64_t>(0, -fdiv(-(p.x - R - grid.origin_mm), s));
    const std::int64_t x1 = std::min<std::int64_t>(grid.v - 1, fdiv(p.x + R - grid.origin_mm, s));
    const std::int64_t z0 = std::max<std::int64_t>(0, -fdiv(-(p.z - R - grid.origin_mm), s));
    const std::int64_t z1 = std::min<std::int64_t>(grid.v - 1, fdiv(p.z + R - grid.origin_mm, s));
    std::optional<std::int64_t> lo;
    for (std::int64_t z = z0; z <= z1; ++z) {
        for (std::int64_t x = x0; x <= x1; ++x) {
            const std::int64_t X = grid.origin_mm + x * s;
            const std::int64_t Z = grid.origin_mm + z * s;
            if (sq(X - p.x) + sq(Z - p.z) > R * R) {
                continue;
            }
            const std::int64_t h = field(static_cast<int>(x), static_cast<int>(z));
            lo = lo ? std::min(*lo, h) : h;
        }
    }
    if (!lo) {
        const auto x = static_cast<int>(std::clamp<std::int64_t>(fdiv(p.x - grid.origin_mm + s / 2, s), 0, grid.v - 1));
        const auto z = static_cast<int>(std::clamp<std::int64_t>(fdiv(p.z - grid.origin_mm + s / 2, s), 0, grid.v - 1));
        lo = field(x, z);
    }
    return *lo - FREEBOARD_MM;
}

namespace {

// Visits the nodes of pass 1 in order: (k, kind 0 = O_k, or 1 = a piece's I), piece.
template <class F>
void visit_level_nodes(const RiverNet& net, F&& f) {
    for (const std::uint32_t k : net.order) {
        if (net.has_channel[k] == 0) {
            continue;
        }
        // O_k: the width there is any piece's w_out.
        const Piece& any = net.pieces[net.first[k]];
        f(k, -1, LevelNode{any.p[4], any.w_out / 2});
        for (std::uint32_t i = net.first[k]; i < net.first[k + 1]; ++i) {
            const Piece& p = net.pieces[i];
            if (!p.is_channel()) {
                continue;
            }
            if (p.in == InKind::source || (p.in == InKind::river && net.has_channel[static_cast<std::size_t>(p.from)] == 0)) {
                f(k, static_cast<std::int32_t>(i), LevelNode{p.p[0], p.w_in / 2});
            }
        }
    }
}

}  // namespace

std::vector<LevelNode> level_nodes(const RiverNet& net) {
    std::vector<LevelNode> out;
    visit_level_nodes(net, [&out](std::uint32_t, std::int32_t, const LevelNode& node) { out.push_back(node); });
    return out;
}

void compute_levels(RiverNet& net, const Lakes& lakes, std::span<const std::int64_t> measured) {
    std::size_t idx = 0;
    auto lake_level = [&lakes](std::int32_t cell) {
        const std::int32_t li = lakes.of_cell.empty() ? -1 : lakes.of_cell[static_cast<std::size_t>(cell)];
        return li >= 0 ? lakes.lakes[static_cast<std::size_t>(li)].level_mm : std::int64_t{0};
    };
    auto next = [&]() {
        const std::int64_t m = idx < measured.size() ? measured[idx] : 0;
        ++idx;
        return m;
    };
    // Pass 1.
    for (const std::uint32_t k : net.order) {
        if (net.has_channel[k] == 0) {
            continue;
        }
        std::int64_t S = next();
        for (std::uint32_t i = net.first[k]; i < net.first[k + 1]; ++i) {
            Piece& p = net.pieces[i];
            if (!p.is_channel()) {
                continue;
            }
            std::int64_t si = 0;
            if (p.in == InKind::river && net.has_channel[static_cast<std::size_t>(p.from)] != 0) {
                si = net.s_out[static_cast<std::size_t>(p.from)];
            } else if (p.in == InKind::lake) {
                si = lake_level(p.from);
            } else {
                si = next() + FREEBOARD_MM;
            }
            p.s_in = si;
            S = std::min(S, si);
        }
        net.s_out[k] = S;
    }
    // Pass 2.
    for (auto it = net.order.rbegin(); it != net.order.rend(); ++it) {
        const std::uint32_t k = *it;
        if (net.has_channel[k] == 0) {
            continue;
        }
        const std::int32_t d = net.down[k];
        std::optional<std::int64_t> base;
        if (d >= 0) {
            const auto dk = static_cast<std::size_t>(d);
            if (net.down_water.size() > k && net.down_water[k] == 3) {
                base = 0;
            } else if (net.down_water.size() > k && net.down_water[k] == 2) {
                base = lake_level(d);
            } else if (net.has_channel[dk] != 0) {
                base = net.s_out[dk];
            }
        }
        if (base) {
            net.s_out[k] = std::max(net.s_out[k], *base);
        }
        for (std::uint32_t i = net.first[k]; i < net.first[k + 1]; ++i) {
            Piece& p = net.pieces[i];
            if (p.is_channel() && !(p.in == InKind::river && net.has_channel[static_cast<std::size_t>(p.from)] != 0)) {
                p.s_in = std::max(p.s_in, net.s_out[k]);
            }
        }
    }
    for (std::size_t k = 0; k + 1 < net.first.size(); ++k) {
        for (std::uint32_t i = net.first[k]; i < net.first[k + 1]; ++i) {
            Piece& p = net.pieces[i];
            if (!p.is_channel()) {
                continue;
            }
            p.s_out = net.s_out[k];
            if (p.in == InKind::river && net.has_channel[static_cast<std::size_t>(p.from)] != 0) {
                p.s_in = net.s_out[static_cast<std::size_t>(p.from)];
            }
        }
    }
}

void compute_levels(RiverNet& net, const Lakes& lakes, const FieldGrid& grid, const FieldMm& field) {
    std::vector<std::int64_t> m;
    for (const LevelNode& node : level_nodes(net)) {
        m.push_back(measure_node_level(grid, field, node.p, node.hc));
    }
    compute_levels(net, lakes, m);
}

// --- Carving ----------------------------------------------------------------------------

std::int64_t carve_piece_mm(const Piece& p, PointMm v, std::int64_t up) noexcept {
    if (!p.is_channel()) {
        return up;
    }
    const PieceHit h = piece_hit(p, v);
    const std::int64_t hc = width_at(p, h) / 2;
    const std::int64_t r = h.r;
    if (hc <= 0 || r >= hc + CARVE_REACH_MM) {
        return up;
    }
    const std::int64_t S = level_at(p, h);
    std::int64_t De = p.depth_mm;
    if (p.kind == PieceKind::entry) {
        De = fdiv(De * std::min(2 * (h.j * h.b + h.a), 4 * h.b), 4 * h.b);
    }
    const std::int64_t t = r <= hc ? S - fdiv(De * (hc * hc - r * r), hc * hc) : S + (r - hc);
    const std::int64_t tau = r <= hc + CARVE_FULL_MM ? 1024 : fdiv(1024 * (hc + CARVE_REACH_MM - r), CARVE_REACH_MM - CARVE_FULL_MM);
    return up - fdiv(std::max<std::int64_t>(0, up - t) * tau, 1024);
}

// --- The model ---------------------------------------------------------------------------

std::span<const std::uint32_t> WaterModel::pieces_near(PointMm v) const noexcept {
    if (index_first.empty()) {
        return {};
    }
    const std::int64_t off = 8000 * static_cast<std::int64_t>(n) + 8000;
    const std::int64_t x = fdiv(v.x + off, 16000);
    const std::int64_t y = fdiv(v.z + off, 16000);
    if (x < 0 || y < 0 || x >= n || y >= n) {
        return {};
    }
    const std::size_t c = at(n, static_cast<int>(x), static_cast<int>(y));
    return std::span<const std::uint32_t>(index_ids.data() + index_first[c], index_first[c + 1] - index_first[c]);
}

NearPiece WaterModel::nearest(PointMm v, bool channels, bool ribbons) const noexcept {
    NearPiece best;
    for (const std::uint32_t i : pieces_near(v)) {
        const Piece& p = net.pieces[i];
        if (p.is_channel() ? !channels : !ribbons) {
            continue;
        }
        const PieceHit h = piece_hit(p, v);
        if (best.piece < 0 || h.r < best.hit.r) {
            best.piece = static_cast<std::int32_t>(i);
            best.hit = h;
            best.half = width_at(p, h) / 2;
        }
    }
    return best;
}

std::int64_t WaterModel::carve_mm(PointMm v, std::int64_t up) const noexcept {
    if (!carve) {
        return up;
    }
    std::int64_t out = up;
    for (const std::uint32_t i : pieces_near(v)) {
        out = std::min(out, carve_piece_mm(net.pieces[i], v, up));
    }
    return out;
}

std::int32_t WaterModel::lake_of_vertex(int xf, int yf) const noexcept {
    if (lakes.lakes.empty()) {
        return -1;
    }
    const int f = static_cast<int>(16000 / grid.s_mm);
    const int i = std::min(xf / f, n - 1);
    const int j = std::min(yf / f, n - 1);
    std::int32_t best = -1;
    for (int dj = -1; dj <= 2; ++dj) {
        for (int di = -1; di <= 2; ++di) {
            if (!inside(n, i + di, j + dj)) {
                continue;
            }
            const std::int32_t li = lakes.of_cell[at(n, i + di, j + dj)];
            if (li >= 0 && (best < 0 || li < best)) {
                best = li;
            }
        }
    }
    return best;
}

std::int32_t WaterModel::level_at_vertex(int xf, int yf) const noexcept {
    if (xf < 0 || yf < 0 || xf >= grid.v || yf >= grid.v || levels.tiles == 0) {
        return NO_LEVEL;
    }
    const int tx = xf / levels.per;
    const int ty = yf / levels.per;
    const std::int32_t slot = levels.slot[at(levels.tiles, tx, ty)];
    if (slot < 0) {
        return NO_LEVEL;
    }
    const int lx = xf - tx * levels.per;
    const int ly = yf - ty * levels.per;
    return levels.pool[static_cast<std::size_t>(slot) * static_cast<std::size_t>(levels.per * levels.per) +
                       static_cast<std::size_t>(ly * levels.per + lx)];
}

namespace {

struct LevelHit {
    std::optional<float> level;
    bool sea = false;
};

LevelHit level_query(const WaterModel& m, const GroundField& field, float X, float Z) {
    LevelHit out;
    if (m.grid.v > 1) {
        const float s = static_cast<float>(m.grid.s_mm) / 1000.0f;
        const float half = static_cast<float>(m.grid.v / 2);
        const float top = static_cast<float>(m.grid.v - 1);
        const float u = std::clamp(X / s + half, 0.0f, top);
        const float w = std::clamp(Z / s + half, 0.0f, top);
        const int i = std::min(static_cast<int>(std::floor(u)), m.grid.v - 2);
        const int j = std::min(static_cast<int>(std::floor(w)), m.grid.v - 2);
        const float fu = u - static_cast<float>(i);
        const float fv = w - static_cast<float>(j);
        const std::int32_t w00 = m.level_at_vertex(i, j);
        const std::int32_t w11 = m.level_at_vertex(i + 1, j + 1);
        const std::int32_t wc = fu >= fv ? m.level_at_vertex(i + 1, j) : m.level_at_vertex(i, j + 1);
        if (w00 != NO_LEVEL && w11 != NO_LEVEL && wc != NO_LEVEL) {
            const float h00 = m.relief.map(static_cast<float>(w00) / 1000.0f);
            const float h11 = m.relief.map(static_cast<float>(w11) / 1000.0f);
            const float hc = m.relief.map(static_cast<float>(wc) / 1000.0f);
            out.level = fu >= fv ? h00 + fu * (hc - h00) + fv * (h11 - hc) : h00 + fv * (hc - h00) + fu * (h11 - hc);
            return out;
        }
    }
    if (!field.heights.empty() && ground_drawn(field, X, Z) < 0.0f) {
        out.level = 0.0f;
        out.sea = true;
    }
    return out;
}

}  // namespace

std::optional<float> WaterModel::water_level(const GroundField& field, float X, float Z) const {
    return level_query(*this, field, X, Z).level;
}

WaterModel build_water_model(const WaterBuild& b) {
    const WaterInputs& in = *b.in;
    WaterModel m;
    m.n = in.n;
    m.grid = b.grid;
    m.relief = b.relief;
    m.lakes = build_lakes(in);
    m.carve = b.detail;
    if (in.wind_toward && *in.wind_toward >= 0 && *in.wind_toward <= 7) {
        m.wind = static_cast<std::uint32_t>(*in.wind_toward);
        m.wind_assumed = false;
    }
    m.net = water_net_only(in, m.lakes, b.grid.s_mm, b.detail);
    const std::size_t cells = static_cast<std::size_t>(in.n) * static_cast<std::size_t>(in.n);
    if (!m.net.pieces.empty()) {
        if (b.measured != nullptr) {
            compute_levels(m.net, m.lakes, *b.measured);
        } else {
            compute_levels(m.net, m.lakes, b.grid, b.field);
        }
    }
    // Piece index (CSR) per coarse cell.
    const int n = in.n;
    m.index_first.assign(cells + 1, 0);
    const std::int64_t off = 8000 * static_cast<std::int64_t>(n) + 8000;
    auto range = [&](const Piece& p, int& x0, int& x1, int& y0, int& y1) {
        const std::int64_t reach = std::max(p.w_in, p.w_out) / 2 + CARVE_REACH_MM;
        std::int64_t lx = p.p[0].x, hx = p.p[0].x, lz = p.p[0].z, hz = p.p[0].z;
        for (const PointMm& q : p.p) {
            lx = std::min(lx, q.x);
            hx = std::max(hx, q.x);
            lz = std::min(lz, q.z);
            hz = std::max(hz, q.z);
        }
        x0 = static_cast<int>(std::clamp<std::int64_t>(fdiv(lx - reach + off, 16000), 0, n - 1));
        x1 = static_cast<int>(std::clamp<std::int64_t>(fdiv(hx + reach + off, 16000), 0, n - 1));
        y0 = static_cast<int>(std::clamp<std::int64_t>(fdiv(lz - reach + off, 16000), 0, n - 1));
        y1 = static_cast<int>(std::clamp<std::int64_t>(fdiv(hz + reach + off, 16000), 0, n - 1));
    };
    for (const Piece& p : m.net.pieces) {
        int x0, x1, y0, y1;
        range(p, x0, x1, y0, y1);
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                ++m.index_first[at(n, x, y) + 1];
            }
        }
    }
    for (std::size_t c = 0; c < cells; ++c) {
        m.index_first[c + 1] += m.index_first[c];
    }
    m.index_ids.assign(m.index_first[cells], 0);
    {
        std::vector<std::uint32_t> fill(m.index_first.begin(), m.index_first.end() - 1);
        for (std::size_t i = 0; i < m.net.pieces.size(); ++i) {
            int x0, x1, y0, y1;
            range(m.net.pieces[i], x0, x1, y0, y1);
            for (int y = y0; y <= y1; ++y) {
                for (int x = x0; x <= x1; ++x) {
                    m.index_ids[fill[at(n, x, y)]++] = static_cast<std::uint32_t>(i);
                }
            }
        }
    }
    // The level grid (3.7): per 64 m tile.
    LevelTiles& lt = m.levels;
    lt.per = static_cast<int>(LEVEL_TILE_M * 1000 / b.grid.s_mm);
    lt.tiles = std::max(1, b.grid.v / lt.per);
    lt.slot.assign(static_cast<std::size_t>(lt.tiles) * static_cast<std::size_t>(lt.tiles), -1);
    std::vector<std::uint8_t> want(lt.slot.size(), 0);
    const int f = static_cast<int>(16000 / b.grid.s_mm);
    auto mark_cells = [&](int cx0, int cy0, int cx1, int cy1) {
        // Vertices of cells cx0..cx1 (with the 4 x 4 upsampling reach).
        const int vx0 = std::max(0, (cx0 - 2) * f);
        const int vx1 = std::min(b.grid.v - 1, (cx1 + 2) * f + f);
        const int vy0 = std::max(0, (cy0 - 2) * f);
        const int vy1 = std::min(b.grid.v - 1, (cy1 + 2) * f + f);
        for (int ty = vy0 / lt.per; ty <= std::min(lt.tiles - 1, vy1 / lt.per); ++ty) {
            for (int tx = vx0 / lt.per; tx <= std::min(lt.tiles - 1, vx1 / lt.per); ++tx) {
                want[at(lt.tiles, tx, ty)] = 1;
            }
        }
    };
    for (std::size_t k = 0; k < cells; ++k) {
        if (m.lakes.of_cell[k] >= 0) {
            const int x = static_cast<int>(k % static_cast<std::size_t>(n));
            const int y = static_cast<int>(k / static_cast<std::size_t>(n));
            mark_cells(x, y, x, y);
        }
    }
    for (const Piece& p : m.net.pieces) {
        if (p.is_channel()) {
            int x0, x1, y0, y1;
            range(p, x0, x1, y0, y1);
            mark_cells(x0, y0, x1, y1);
        }
    }
    const std::size_t per2 = static_cast<std::size_t>(lt.per) * static_cast<std::size_t>(lt.per);
    std::vector<std::int32_t> tile(per2);
    for (int ty = 0; ty < lt.tiles; ++ty) {
        for (int tx = 0; tx < lt.tiles; ++tx) {
            if (want[at(lt.tiles, tx, ty)] == 0) {
                continue;
            }
            bool any = false;
            for (int ly = 0; ly < lt.per; ++ly) {
                for (int lx = 0; lx < lt.per; ++lx) {
                    const int xf = tx * lt.per + lx;
                    const int yf = ty * lt.per + ly;
                    std::int32_t w = NO_LEVEL;
                    const std::int32_t li = m.lake_of_vertex(xf, yf);
                    if (li >= 0) {
                        w = static_cast<std::int32_t>(m.lakes.lakes[static_cast<std::size_t>(li)].level_mm);
                    } else if (m.carve) {
                        const NearPiece np = m.nearest(m.vertex_mm(xf, yf), true, false);
                        if (np.piece >= 0 && np.hit.r <= np.half + b.grid.s_mm) {
                            w = static_cast<std::int32_t>(level_at(m.net.pieces[static_cast<std::size_t>(np.piece)], np.hit));
                        }
                    }
                    tile[static_cast<std::size_t>(ly * lt.per + lx)] = w;
                    any = any || w != NO_LEVEL;
                }
            }
            if (any) {
                lt.slot[at(lt.tiles, tx, ty)] = static_cast<std::int32_t>(lt.pool.size() / per2);
                lt.pool.insert(lt.pool.end(), tile.begin(), tile.end());
            }
        }
    }
    return m;
}

// --- Bed paint and wet band -------------------------------------------------------------

BedPaint bed_paint(const WaterModel& m, PointMm v) noexcept {
    BedPaint out;
    if (!m.carve) {
        return out;
    }
    const NearPiece c = m.nearest(v, true, false);
    if (c.piece >= 0) {
        const Piece& p = m.net.pieces[static_cast<std::size_t>(c.piece)];
        const std::uint32_t rgb = p.stained ? GRAVEL_STAINED_RGB : GRAVEL_RGB;
        if (c.hit.r <= c.half) {
            return BedPaint{BedPaint::Kind::base, 0, rgb};
        }
        if (c.hit.r <= c.half + BANK_MM) {
            return BedPaint{BedPaint::Kind::overlay, 128, rgb};
        }
    }
    const NearPiece r = m.nearest(v, false, true);
    if (r.piece >= 0) {
        const Piece& p = m.net.pieces[static_cast<std::size_t>(r.piece)];
        const std::int64_t s = m.grid.s_mm;
        if (r.hit.r <= std::max(r.half, s / 2)) {
            const std::int64_t w = width_at(p, r.hit);
            const auto blend = static_cast<std::uint32_t>(fdiv(128 * std::min(w, s), s));
            if (blend > 0) {
                return BedPaint{BedPaint::Kind::overlay, blend, p.stained ? GRAVEL_STAINED_RGB : GRAVEL_RGB};
            }
        }
    }
    return out;
}

std::uint32_t wet_band_m(const WaterModel& m, int xf, int yf, std::int64_t h) noexcept {
    std::uint32_t best = 255;
    auto band = [&best](std::int64_t level, std::int64_t hh) {
        if (hh > level + 800) {
            return;
        }
        std::uint32_t mm = 191;
        if (hh > level + 300) {
            mm = static_cast<std::uint32_t>(191 + fdiv(64 * (hh - level - 300), 500));
        }
        best = std::min(best, mm);
    };
    band(0, h);
    const std::int32_t li = m.lake_of_vertex(xf, yf);
    if (li >= 0) {
        band(m.lakes.lakes[static_cast<std::size_t>(li)].level_mm, h);
    }
    if (m.carve) {
        const PointMm v = m.vertex_mm(xf, yf);
        const NearPiece c = m.nearest(v, true, false);
        if (c.piece >= 0 && c.hit.r <= c.half + BANK_MM) {
            best = std::min<std::uint32_t>(best, 191);
        }
        const NearPiece r = m.nearest(v, false, true);
        if (r.piece >= 0 && r.hit.r <= r.half + m.grid.s_mm / 2) {
            const std::int64_t w = width_at(m.net.pieces[static_cast<std::size_t>(r.piece)], r.hit);
            best = std::min(best, static_cast<std::uint32_t>(255 - fdiv(64 * std::min(w, m.grid.s_mm), m.grid.s_mm)));
        }
    }
    return best;
}

void apply_water_ground(const WaterModel& m, int xf, int yf, std::int64_t h_uncarved, std::uint32_t* control,
                        std::uint8_t* rgba) noexcept {
    const BedPaint bp = bed_paint(m, m.vertex_mm(xf, yf));
    if (bp.kind != BedPaint::Kind::none) {
        if (control != nullptr) {
            if (bp.kind == BedPaint::Kind::base) {
                *control = (BED_ID << 27) | (BED_ID << 22);
            } else if (bp.blend > ((*control >> 14) & 0xFFu)) {
                // One overlay slot: the bed takes it only from a weaker
                // overlay (a rock face keeps its rock; see water.hpp).
                const std::uint32_t base = (*control >> 27) & 0x1Fu;
                *control = (base << 27) | (BED_ID << 22) | (bp.blend << 14);
            }
        }
        if (rgba != nullptr) {
            const std::uint32_t t = bp.kind == BedPaint::Kind::base ? 255u : bp.blend * 255u / 255u;
            const std::uint32_t c[3] = {(bp.rgb >> 16) & 0xFFu, (bp.rgb >> 8) & 0xFFu, bp.rgb & 0xFFu};
            for (int ch = 0; ch < 3; ++ch) {
                const std::uint32_t o = rgba[ch];
                rgba[ch] = static_cast<std::uint8_t>((o * (255u - t) + c[ch] * t + 127u) / 255u);
            }
        }
    }
    if (rgba != nullptr) {
        const std::uint32_t mm = wet_band_m(m, xf, yf, h_uncarved);
        if (mm < 255) {
            for (int ch = 0; ch < 3; ++ch) {
                rgba[ch] = wet_byte(rgba[ch], mm);
            }
        }
    }
}

void lake_bed_colours(const WaterInputs& in, const Lakes& lakes, std::span<std::uint8_t> rgba) {
    const std::size_t cells = lakes.of_cell.size();
    if (rgba.size() < 4 * cells) {
        return;
    }
    for (std::size_t k = 0; k < cells; ++k) {
        const std::int32_t li = lakes.of_cell[k];
        if (li < 0) {
            continue;
        }
        const std::uint32_t rgb = lakes.lakes[static_cast<std::size_t>(li)].stained ? SILT_STAINED_RGB : SILT_RGB;
        rgba[4 * k + 0] = static_cast<std::uint8_t>((rgb >> 16) & 0xFF);
        rgba[4 * k + 1] = static_cast<std::uint8_t>((rgb >> 8) & 0xFF);
        rgba[4 * k + 2] = static_cast<std::uint8_t>(rgb & 0xFF);
    }
    (void)in;
}

// --- Inland surface -------------------------------------------------------------------------

int surface_tiles(const WaterModel& m) noexcept {
    const std::int64_t side_mm = static_cast<std::int64_t>(m.grid.v) * m.grid.s_mm;
    return static_cast<int>((side_mm + SURFACE_TILE_M * 1000 - 1) / (SURFACE_TILE_M * 1000));
}

WaterMeshData inland_tile(const WaterModel& m, const FieldMm& uncarved, int tx, int tz, int lod) {
    WaterMeshData out;
    const int f = static_cast<int>(16000 / m.grid.s_mm);
    const int step = lod == 0 ? 1 : std::max(1, f);
    const int per = static_cast<int>(SURFACE_TILE_M * 1000 / m.grid.s_mm);
    const int x0 = tx * per;
    const int z0 = tz * per;
    const int x1 = std::min(m.grid.v - 1, x0 + per);
    const int z1 = std::min(m.grid.v - 1, z0 + per);
    if (x0 >= x1 || z0 >= z1) {
        return out;
    }
    const int cols = (x1 - x0) / step + 1;
    const int rows = (z1 - z0) / step + 1;
    std::vector<std::int32_t> vid(static_cast<std::size_t>(cols) * static_cast<std::size_t>(rows), -2);
    const auto wind = unit(W_D8_DX[m.wind], W_D8_DY[m.wind]);
    auto vertex = [&](int c, int r) -> std::int32_t {
        std::int32_t& id = vid[static_cast<std::size_t>(r) * static_cast<std::size_t>(cols) + static_cast<std::size_t>(c)];
        if (id != -2) {
            return id;
        }
        const int xf = x0 + c * step;
        const int zf = z0 + r * step;
        const std::int32_t w = m.level_at_vertex(xf, zf);
        if (w == NO_LEVEL || (uncarved && uncarved(xf, zf) < 0)) {
            id = -1;
            return id;
        }
        id = static_cast<std::int32_t>(out.alpha.size());
        const PointMm v = m.vertex_mm(xf, zf);
        out.positions.push_back(static_cast<float>(v.x) / 1000.0f);
        out.positions.push_back(m.relief.map(static_cast<float>(w) / 1000.0f));
        out.positions.push_back(static_cast<float>(v.z) / 1000.0f);
        const std::int32_t li = m.lake_of_vertex(xf, zf);
        if (li >= 0) {
            const bool st = m.lakes.lakes[static_cast<std::size_t>(li)].stained;
            out.custom0.insert(out.custom0.end(), {wind[0], wind[1], 0.05f, static_cast<float>(st ? SurfaceKind::stained_lake : SurfaceKind::lake)});
            out.alpha.push_back(1.0f);
        } else {
            const NearPiece np = m.nearest(v, true, false);
            const Piece& p = m.net.pieces[static_cast<std::size_t>(std::max(0, np.piece))];
            const PointMm& A = p.p[static_cast<std::size_t>(np.hit.j)];
            const PointMm& B = p.p[static_cast<std::size_t>(np.hit.j + 1)];
            const auto t = unit(B.x - A.x, B.z - A.z);
            out.custom0.insert(out.custom0.end(), {t[0], t[1], static_cast<float>(river_speed_mms(p.cls)) / 1000.0f,
                                                   static_cast<float>(p.stained ? SurfaceKind::stained_river : SurfaceKind::river)});
            out.alpha.push_back(np.piece >= 0 ? piece_opacity(p, np.hit) : 1.0f);
        }
        return id;
    };
    for (int r = 0; r + 1 < rows; ++r) {
        for (int c = 0; c + 1 < cols; ++c) {
            const std::int32_t a = vertex(c, r);
            const std::int32_t b = vertex(c + 1, r);
            const std::int32_t d = vertex(c + 1, r + 1);
            const std::int32_t e = vertex(c, r + 1);
            if (a >= 0 && b >= 0 && d >= 0) {
                tri(out.indices, out.positions, static_cast<std::uint32_t>(a), static_cast<std::uint32_t>(b), static_cast<std::uint32_t>(d));
            }
            if (a >= 0 && d >= 0 && e >= 0) {
                tri(out.indices, out.positions, static_cast<std::uint32_t>(a), static_cast<std::uint32_t>(d), static_cast<std::uint32_t>(e));
            }
        }
    }
    return out;
}

// --- Ribbons -------------------------------------------------------------------------------

std::vector<PointMm> ribbon_sections(const Piece& p, const FieldGrid& grid) {
    std::vector<PointMm> out;
    const std::int64_t s = grid.s_mm;
    for (int j = 0; j < 4; ++j) {
        const PointMm A = p.p[static_cast<std::size_t>(j)];
        const PointMm B = p.p[static_cast<std::size_t>(j + 1)];
        const std::int64_t dx = B.x - A.x;
        const std::int64_t dz = B.z - A.z;
        struct Cross {
            double t;
            PointMm q;
        };
        std::vector<Cross> cs;
        // Lines of one family: value(t) = g0 + t dg; crossings at multiples of s (relative to base).
        auto family = [&](std::int64_t g0, std::int64_t dg, int kind) {
            if (dg == 0) {
                return;
            }
            const std::int64_t lo = std::min(g0, g0 + dg);
            const std::int64_t hi = std::max(g0, g0 + dg);
            for (std::int64_t g = (fdiv(lo, s) + 1) * s; g < hi; g += s) {
                const std::int64_t num = g - g0;
                PointMm q;
                if (kind == 0) {
                    q = {A.x + num, A.z + dz * num / dx};
                } else if (kind == 1) {
                    q = {A.x + dx * num / dz, A.z + num};
                } else {
                    q = {A.x + dx * num / dg, A.z + dz * num / dg};
                }
                cs.push_back({static_cast<double>(num) / static_cast<double>(dg), q});
            }
        };
        family(A.x - grid.origin_mm, dx, 0);
        family(A.z - grid.origin_mm, dz, 1);
        family(A.x - A.z, dx - dz, 2);
        std::sort(cs.begin(), cs.end(), [](const Cross& a, const Cross& b) { return a.t < b.t; });
        std::vector<PointMm> pts{A};
        for (const Cross& c : cs) {
            if (!(c.q == pts.back()) && !(c.q == B)) {
                pts.push_back(c.q);
            }
        }
        pts.push_back(B);
        for (std::size_t i = 0; i + 1 < pts.size(); ++i) {
            const PointMm q0 = pts[i];
            const PointMm q1 = pts[i + 1];
            out.push_back(q0);
            const std::int64_t L = isqrt64(sq(q1.x - q0.x) + sq(q1.z - q0.z));
            const std::int64_t parts = (L + 2 + RIBBON_STEP_MM - 1) / RIBBON_STEP_MM;
            for (std::int64_t k = 1; k < parts; ++k) {
                out.push_back({q0.x + (q1.x - q0.x) * k / parts, q0.z + (q1.z - q0.z) * k / parts});
            }
        }
    }
    out.push_back(p.p[4]);
    return out;
}

int ribbon_band(const Piece& p) noexcept {
    if (p.kind == PieceKind::entry) {
        return 2;
    }
    return p.w_out < 1000 ? 0 : p.w_out < 3000 ? 1 : 2;
}

float ribbon_band_range(int band, bool vr) noexcept {
    static constexpr std::array<float, 3> flat = {600.0f, 1500.0f, 2500.0f};
    static constexpr std::array<float, 3> vrr = {400.0f, 800.0f, 1200.0f};
    const auto b = static_cast<std::size_t>(std::clamp(band, 0, 2));
    return vr ? vrr[b] : flat[b];
}

float ribbon_speed(int cls, float dh, float dl) noexcept {
    const float v = static_cast<float>(river_speed_mms(cls)) / 1000.0f;
    const float g = dl > 1e-4f ? std::fabs(dh) / dl : 0.0f;
    return std::min(RIBBON_SPEED_MAX, v + 4.0f * g);
}

RibbonSection ribbon_across(PointMm c, std::array<float, 2> normal, std::int64_t hw, float opacity, const GroundFn& ground,
                            int lod) {
    RibbonSection s;
    const float cx = static_cast<float>(c.x) / 1000.0f;
    const float cz = static_cast<float>(c.z) / 1000.0f;
    const float lift = lod == 0 ? RIBBON_LIFT_M : RIBBON_LIFT_LOD1_M;
    std::array<std::int64_t, 5> offs{};
    std::array<float, 5> a{};
    if (lod == 0) {
        offs = {-(hw + RIBBON_EDGE_MM), -hw, 0, hw, hw + RIBBON_EDGE_MM};
        a = {0.0f, 1.0f, 1.0f, 1.0f, 0.0f};
        s.count = 5;
    } else {
        offs = {-(hw + RIBBON_EDGE_MM), 0, hw + RIBBON_EDGE_MM, 0, 0};
        a = {0.0f, 1.0f, 0.0f, 0.0f, 0.0f};
        s.count = 3;
    }
    const float yc = ground(cx, cz) + lift;
    for (int i = 0; i < s.count; ++i) {
        const float o = static_cast<float>(offs[static_cast<std::size_t>(i)]) / 1000.0f;
        const float x = cx + normal[0] * o;
        const float z = cz + normal[1] * o;
        float y = o == 0.0f ? yc : ground(x, z) + lift;
        const float cap = yc + 0.5f * std::fabs(o);
        if (y > cap) {
            y = cap;
        }
        s.pos[static_cast<std::size_t>(i)] = {x, y, z};
        s.alpha[static_cast<std::size_t>(i)] = a[static_cast<std::size_t>(i)] * opacity;
    }
    return s;
}

namespace {

std::array<float, 2> seg_dir(const Piece& p, int j) {
    return unit(p.p[static_cast<std::size_t>(j + 1)].x - p.p[static_cast<std::size_t>(j)].x,
                p.p[static_cast<std::size_t>(j + 1)].z - p.p[static_cast<std::size_t>(j)].z);
}

// The main piece of a cell: the largest w_in, ties lowest index; -1 none.
std::int32_t main_piece(const RiverNet& net, std::size_t k) {
    std::int32_t best = -1;
    for (std::uint32_t i = net.first[k]; i < net.first[k + 1]; ++i) {
        if (best < 0 || net.pieces[i].w_in > net.pieces[static_cast<std::size_t>(best)].w_in) {
            best = static_cast<std::int32_t>(i);
        }
    }
    return best;
}

// The piece of cell d whose in-node is from k; -1 none.
std::int32_t successor(const RiverNet& net, const Piece& p) {
    if (p.down < 0) {
        return -1;
    }
    const auto d = static_cast<std::size_t>(p.down);
    for (std::uint32_t i = net.first[d]; i < net.first[d + 1]; ++i) {
        if (net.pieces[i].from == static_cast<std::int32_t>(p.cell)) {
            return static_cast<std::int32_t>(i);
        }
    }
    return -1;
}

// The tangent at a section on segment j at offset a (P_j when a == 0, P_4 at j 3, a == b).
std::array<float, 2> section_dir(const RiverNet& net, const Piece& p, const PieceHit& h) {
    if (h.a == 0) {
        if (h.j == 0) {
            if (p.in == InKind::river) {
                const std::int32_t mp = main_piece(net, static_cast<std::size_t>(p.from));
                if (mp >= 0) {
                    return mean_dir(seg_dir(net.pieces[static_cast<std::size_t>(mp)], 3), seg_dir(p, 0));
                }
            }
            return seg_dir(p, 0);
        }
        return mean_dir(seg_dir(p, h.j - 1), seg_dir(p, h.j));
    }
    if (h.a >= h.b && h.j == 3) {
        const std::int32_t mp = main_piece(net, p.cell);
        const std::int32_t sp = successor(net, p);
        const auto in_dir = seg_dir(mp >= 0 ? net.pieces[static_cast<std::size_t>(mp)] : p, 3);
        return sp >= 0 ? mean_dir(in_dir, seg_dir(net.pieces[static_cast<std::size_t>(sp)], 0)) : in_dir;
    }
    return seg_dir(p, h.j);
}

PieceHit hit_on(const Piece& p, int j, PointMm q) {
    const PointMm& A = p.p[static_cast<std::size_t>(j)];
    const PointMm& B = p.p[static_cast<std::size_t>(j + 1)];
    const std::int64_t dx = B.x - A.x;
    const std::int64_t dz = B.z - A.z;
    PieceHit h;
    h.j = j;
    h.b = std::max<std::int64_t>(1, dx * dx + dz * dz);
    h.a = std::clamp<std::int64_t>((q.x - A.x) * dx + (q.z - A.z) * dz, 0, h.b);
    return h;
}

// Sections with their hits (segment of each).
std::vector<std::pair<PointMm, PieceHit>> sections_with_hits(const Piece& p, const FieldGrid& grid, int lod) {
    std::vector<std::pair<PointMm, PieceHit>> out;
    if (lod != 0) {
        for (int j = 0; j < 4; ++j) {
            out.emplace_back(p.p[static_cast<std::size_t>(j)], hit_on(p, j, p.p[static_cast<std::size_t>(j)]));
        }
        PieceHit h = hit_on(p, 3, p.p[4]);
        out.emplace_back(p.p[4], h);
        return out;
    }
    const std::vector<PointMm> pts = ribbon_sections(p, grid);
    int j = 0;
    for (const PointMm& q : pts) {
        // Advance j while q is past segment j's end (q == P_{j+1} with j < 3 belongs to j + 1).
        while (j < 3 && q == p.p[static_cast<std::size_t>(j + 1)]) {
            ++j;
        }
        out.emplace_back(q, hit_on(p, j, q));
    }
    return out;
}

}  // namespace

WaterMeshData ribbon_tile(const WaterModel& m, const GroundField& field, int tx, int tz, int band, int lod) {
    WaterMeshData out;
    const std::int64_t tile_mm = SURFACE_TILE_M * 1000;
    std::vector<std::uint32_t> ids;
    for (std::size_t pi = 0; pi < m.net.pieces.size(); ++pi) {
        const Piece& p = m.net.pieces[pi];
        if (p.kind == PieceKind::channel) {
            continue;
        }
        const int k = static_cast<int>(p.cell);
        const PointMm C = cell_centre_mm(m.n, k % m.n, k / m.n);
        if (fdiv(C.x - m.grid.origin_mm, tile_mm) != tx || fdiv(C.z - m.grid.origin_mm, tile_mm) != tz || ribbon_band(p) != band) {
            continue;
        }
        ids.push_back(static_cast<std::uint32_t>(pi));
    }
    ribbon_mesh(m, field, ids, lod, out);
    return out;
}

std::vector<std::vector<std::uint32_t>> ribbon_buckets(const WaterModel& m) {
    const int tiles = surface_tiles(m);
    std::vector<std::vector<std::uint32_t>> lists(static_cast<std::size_t>(tiles) * static_cast<std::size_t>(tiles) * 3);
    const std::int64_t tile_mm = SURFACE_TILE_M * 1000;
    for (std::size_t pi = 0; pi < m.net.pieces.size(); ++pi) {
        const Piece& p = m.net.pieces[pi];
        if (p.kind == PieceKind::channel) {
            continue;
        }
        const int k = static_cast<int>(p.cell);
        const PointMm C = cell_centre_mm(m.n, k % m.n, k / m.n);
        const std::int64_t tx = fdiv(C.x - m.grid.origin_mm, tile_mm);
        const std::int64_t tz = fdiv(C.z - m.grid.origin_mm, tile_mm);
        if (tx < 0 || tz < 0 || tx >= tiles || tz >= tiles) {
            continue;
        }
        lists[static_cast<std::size_t>((tz * tiles + tx) * 3 + ribbon_band(p))].push_back(static_cast<std::uint32_t>(pi));
    }
    return lists;
}

void ribbon_mesh(const WaterModel& m, const GroundField& field, std::span<const std::uint32_t> pieces, int lod, WaterMeshData& out) {
    const GroundFn ground = [&field](float X, float Z) { return ground_drawn(field, X, Z); };
    const float lift = lod == 0 ? RIBBON_LIFT_M : RIBBON_LIFT_LOD1_M;
    for (const std::uint32_t pi : pieces) {
        const Piece& p = m.net.pieces[pi];
        const float anchor_x = static_cast<float>(p.p[2].x) / 1000.0f;
        const float anchor_z = static_cast<float>(p.p[2].z) / 1000.0f;
        const float base_speed = static_cast<float>(river_speed_mms(p.cls)) / 1000.0f;
        const bool entry = p.kind == PieceKind::entry;
        auto secs = sections_with_hits(p, m.grid, lod);
        if (entry) {
            std::erase_if(secs, [](const auto& s) { return s.second.j >= 2; });
            secs.emplace_back(p.p[2], hit_on(p, 2, p.p[2]));
        }
        const std::size_t ns = secs.size();
        std::vector<char> dropped(ns, 0);
        std::vector<float> dist(ns, 0.0f);  // along the path from the first section, m
        for (std::size_t i = 0; i < ns; ++i) {
            const PointMm q = secs[i].first;
            const float X = static_cast<float>(q.x) / 1000.0f;
            const float Z = static_cast<float>(q.z) / 1000.0f;
            if (!entry) {
                const std::optional<float> lv = m.water_level(field, X, Z);
                dropped[i] = lv && *lv >= ground(X, Z) + lift - RIBBON_LIFT_M ? 1 : 0;
            }
            if (i > 0) {
                const PointMm r = secs[i - 1].first;
                dist[i] = dist[i - 1] + static_cast<float>(std::sqrt(static_cast<double>(sq(q.x - r.x) + sq(q.z - r.z)))) / 1000.0f;
            }
        }
        // Look ahead into the successor for a drop within 4 m.
        float ahead_drop = -1.0f;
        if (!entry) {
            const std::int32_t sp = successor(m.net, p);
            if (sp >= 0 && m.net.pieces[static_cast<std::size_t>(sp)].kind == PieceKind::ribbon) {
                const auto next = sections_with_hits(m.net.pieces[static_cast<std::size_t>(sp)], m.grid, lod);
                float d = dist.empty() ? 0.0f : dist.back();
                for (std::size_t i = 1; i < next.size(); ++i) {
                    const PointMm q = next[i].first;
                    const PointMm r = next[i - 1].first;
                    d += static_cast<float>(std::sqrt(static_cast<double>(sq(q.x - r.x) + sq(q.z - r.z)))) / 1000.0f;
                    if (d - dist.back() > RIBBON_FADE_M) {
                        break;
                    }
                    const float X = static_cast<float>(q.x) / 1000.0f;
                    const float Z = static_cast<float>(q.z) / 1000.0f;
                    const std::optional<float> lv = m.water_level(field, X, Z);
                    if (lv && *lv >= ground(X, Z) + lift - RIBBON_LIFT_M) {
                        ahead_drop = d;
                        break;
                    }
                }
            }
        }
        std::vector<std::int32_t> base(ns, -1);
        const float kind = static_cast<float>(p.stained ? SurfaceKind::stained_ribbon : SurfaceKind::ribbon);
        for (std::size_t i = 0; i < ns; ++i) {
            if (dropped[i] != 0) {
                continue;
            }
            const PieceHit& h = secs[i].second;
            float op = piece_opacity(p, h);
            if (entry) {
                const float q = static_cast<float>(static_cast<double>(h.j * h.b + h.a) / static_cast<double>(4 * h.b));
                op = std::clamp(1.0f - 2.0f * q, 0.0f, 1.0f);
            } else {
                float next_drop = ahead_drop;
                for (std::size_t k2 = i + 1; k2 < ns; ++k2) {
                    if (dropped[k2] != 0) {
                        next_drop = dist[k2];
                        break;
                    }
                }
                if (next_drop >= 0.0f) {
                    op *= std::clamp((next_drop - dist[i]) / RIBBON_FADE_M, 0.0f, 1.0f);
                }
            }
            const auto t = section_dir(m.net, p, h);
            const std::array<float, 2> left = {t[1], -t[0]};
            const std::int64_t hw = width_at(p, h) / 2;
            RibbonSection rs = ribbon_across(secs[i].first, left, hw, op, ground, lod);
            // Speed from the slope to the next (or previous) section.
            const std::size_t o = i + 1 < ns ? i + 1 : (i > 0 ? i - 1 : i);
            const float X0 = static_cast<float>(secs[i].first.x) / 1000.0f, Z0 = static_cast<float>(secs[i].first.z) / 1000.0f;
            const float X1 = static_cast<float>(secs[o].first.x) / 1000.0f, Z1 = static_cast<float>(secs[o].first.z) / 1000.0f;
            const float speed = ribbon_speed(p.cls, ground(X1, Z1) - ground(X0, Z0), std::fabs(dist[o] - dist[i]));
            base[i] = static_cast<std::int32_t>(out.alpha.size());
            for (int v = 0; v < rs.count; ++v) {
                const auto& ps = rs.pos[static_cast<std::size_t>(v)];
                out.positions.insert(out.positions.end(), {ps[0], ps[1], ps[2]});
                out.custom0.insert(out.custom0.end(), {t[0], t[1], speed, kind});
                out.alpha.push_back(rs.alpha[static_cast<std::size_t>(v)]);
                out.uv.insert(out.uv.end(), {anchor_x, anchor_z});
                out.uv2.insert(out.uv2.end(), {static_cast<float>(lod), base_speed});
            }
        }
        const std::uint32_t across = lod == 0 ? 5u : 3u;
        for (std::size_t i = 0; i + 1 < ns; ++i) {
            if (base[i] < 0 || base[i + 1] < 0) {
                continue;
            }
            const auto a0 = static_cast<std::uint32_t>(base[i]);
            const auto a1 = static_cast<std::uint32_t>(base[i + 1]);
            for (std::uint32_t v = 0; v + 1 < across; ++v) {
                tri(out.indices, out.positions, a0 + v, a0 + v + 1, a1 + v + 1);
                tri(out.indices, out.positions, a0 + v, a1 + v + 1, a1 + v);
            }
        }
    }
}

// --- Filter -------------------------------------------------------------------------------

bool filter_keeps(FilterKind kind, const FilterPoint& p) noexcept {
    switch (kind) {
    case FilterKind::tree:
        if (p.depth && *p.depth > -0.5f) {
            return false;
        }
        if (p.channel && (*p.channel)[0] < (*p.channel)[1] + 1500) {
            return false;
        }
        if (p.ribbon && (*p.ribbon)[0] < (*p.ribbon)[1] + 600) {
            return false;
        }
        return true;
    case FilterKind::cover:
        if (p.depth && *p.depth > 0.0f) {
            return false;
        }
        return !(p.ribbon && (*p.ribbon)[0] < (*p.ribbon)[1]);
    case FilterKind::reed:
        if ((p.depth && *p.depth > 0.6f) || p.on_sea) {
            return false;
        }
        return !(p.ribbon && 2 * (*p.ribbon)[0] < (*p.ribbon)[1]);
    case FilterKind::boulder:
        return true;
    }
    return true;
}

bool WaterFilter::keep(FilterKind kind, float X, float Z) const {
    if (!on() || kind == FilterKind::boulder) {
        return true;
    }
    FilterPoint fp;
    const LevelHit lh = level_query(*model, *field, X, Z);
    if (lh.level) {
        fp.depth = *lh.level - ground_drawn(*field, X, Z);
        fp.on_sea = lh.sea;
    }
    const PointMm v{std::llround(static_cast<double>(X) * 1000.0), std::llround(static_cast<double>(Z) * 1000.0)};
    if (model->carve) {
        const NearPiece c = model->nearest(v, true, false);
        if (c.piece >= 0) {
            fp.channel = std::array<std::int64_t, 2>{c.hit.r, c.half};
        }
        const NearPiece r = model->nearest(v, false, true);
        if (r.piece >= 0) {
            fp.ribbon = std::array<std::int64_t, 2>{r.hit.r, r.half};
        }
    }
    return filter_keeps(kind, fp);
}

// --- Cameras ---------------------------------------------------------------------------------

float fly_floor_ground(float ground, std::optional<float> level, float margin) noexcept {
    return level ? std::max(ground, *level + EYE_ABOVE_WATER_M - margin) : ground;
}

float wade_support(float ground, std::optional<float> level) noexcept {
    return level ? std::max(ground, *level - WADE_DEPTH_M) : ground;
}

float marker_ground(float ground, std::optional<float> level) noexcept { return level ? std::max(ground, *level) : ground; }

// --- The look ----------------------------------------------------------------------------------

const std::array<WaterColours, 4> WATER_COLOURS = {{
    {0x5B9C94, 0, 3.0f},
    {0x4F8478, 0x1C3440, 2.0f},
    {0x5E8A7A, 0x24403F, 1.5f},
    {0x6E6844, 0x2A2216, 1.0f},
}};

float water_absorb(WaterLook k, float t) noexcept {
    return 1.0f - std::exp(-std::max(0.0f, t) / WATER_COLOURS[static_cast<std::size_t>(k)].length_m);
}

float water_fresnel(float cos_theta) noexcept {
    const float c = std::clamp(1.0f - cos_theta, 0.0f, 1.0f);
    return 0.02f + 0.98f * c * c * c * c * c;
}

float smoothstep01(float e0, float e1, float x) noexcept {
    const float t = std::clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float water_alpha(WaterLook k, float t, float fresnel, float colour_a) noexcept {
    return std::clamp(water_absorb(k, t) + 0.6f * fresnel * smoothstep01(0.0f, 0.4f, t), 0.0f, 1.0f) * colour_a;
}

float ribbon_alpha(float fresnel, float colour_a) noexcept { return std::clamp(0.30f + 0.6f * fresnel, 0.0f, 1.0f) * colour_a; }

std::array<float, 3> water_colour(WaterLook k, float t, std::uint32_t sea_rgb) noexcept {
    const WaterColours& c = WATER_COLOURS[static_cast<std::size_t>(k)];
    const std::uint32_t deep = k == WaterLook::sea ? sea_rgb : c.deep;
    const float a = water_absorb(k, t);
    std::array<float, 3> out{};
    for (int ch = 0; ch < 3; ++ch) {
        const int sh = 16 - 8 * ch;
        const float s = static_cast<float>((c.shallow >> sh) & 0xFFu) / 255.0f;
        const float d = static_cast<float>((deep >> sh) & 0xFFu) / 255.0f;
        out[static_cast<std::size_t>(ch)] = s + (d - s) * a;
    }
    return out;
}

float far_sea_weight(float distance_m) noexcept { return std::clamp((distance_m - 4000.0f) / 4000.0f, 0.0f, 1.0f); }

float ribbon_roughness(float speed, float base_speed) noexcept {
    const float span = RIBBON_SPEED_MAX - base_speed;
    const float t = span > 1e-4f ? std::clamp((speed - base_speed) / span, 0.0f, 1.0f) : 0.0f;
    return 0.10f + 0.12f * t;
}

std::vector<std::uint8_t> water_normal_texture() {
    constexpr int S = WATER_NORMAL_SIZE;
    std::vector<std::int64_t> h(static_cast<std::size_t>(S) * S, 0);
    constexpr std::array<int, 3> cell = {32, 16, 8};
    constexpr std::array<int, 3> weight = {4, 2, 1};
    for (int o = 0; o < 3; ++o) {
        const std::int64_t c = cell[static_cast<std::size_t>(o)];
        const int period = S / static_cast<int>(c);
        auto lat = [&](int i, int j) {
            return static_cast<std::int64_t>(hash32(static_cast<std::uint32_t>(((i % period) + period) % period),
                                                    static_cast<std::uint32_t>(((j % period) + period) % period),
                                                    0x57415445u + static_cast<std::uint32_t>(o)) >>
                                             16);
        };
        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                const int i = x / static_cast<int>(c);
                const int j = y / static_cast<int>(c);
                const std::int64_t fx = x - i * c;
                const std::int64_t fy = y - j * c;
                const std::int64_t c3 = c * c * c;
                const std::int64_t sx = fx * fx * (3 * c - 2 * fx);
                const std::int64_t sy = fy * fy * (3 * c - 2 * fy);
                const std::int64_t top = lat(i, j) * (c3 - sx) + lat(i + 1, j) * sx;
                const std::int64_t bot = lat(i, j + 1) * (c3 - sx) + lat(i + 1, j + 1) * sx;
                const std::int64_t v = (top / c3 * (c3 - sy) + bot / c3 * sy) / c3;
                h[static_cast<std::size_t>(y * S + x)] += weight[static_cast<std::size_t>(o)] * v;
            }
        }
    }
    std::vector<std::uint8_t> out(static_cast<std::size_t>(4 * S * S));
    for (int y = 0; y < S; ++y) {
        for (int x = 0; x < S; ++x) {
            auto H = [&](int a, int b) { return h[static_cast<std::size_t>(((b + S) % S) * S + ((a + S) % S))]; };
            const std::int64_t X = -(H(x + 1, y) - H(x - 1, y)) / 8;
            const std::int64_t Y = -(H(x, y + 1) - H(x, y - 1)) / 8;
            const std::int64_t Z = 6000;
            const std::int64_t L = isqrt64(X * X + Y * Y + Z * Z);
            const std::size_t k = static_cast<std::size_t>(4 * (y * S + x));
            out[k + 0] = static_cast<std::uint8_t>(128 + 127 * X / L);
            out[k + 1] = static_cast<std::uint8_t>(128 + 127 * Y / L);
            out[k + 2] = static_cast<std::uint8_t>(128 + 127 * Z / L);
            out[k + 3] = 255;
        }
    }
    return out;
}

// --- Options and texts ----------------------------------------------------------------------------

namespace {

constexpr std::array<const char*, 6> AT_WATER_NAMES = {"beach", "river", "lake", "mouth", "stream", "join"};
constexpr std::array<const char*, 8> WIND_NAMES = {"E", "SE", "S", "SW", "W", "NW", "N", "NE"};

std::optional<float> number_in(std::string_view v, double lo, double hi) {
    double x = 0.0;
    const auto [ptr, ec] = std::from_chars(v.data(), v.data() + v.size(), x, std::chars_format::fixed);
    if (v.empty() || ec != std::errc{} || ptr != v.data() + v.size() || !std::isfinite(x) || x < lo || x > hi) {
        return std::nullopt;
    }
    return static_cast<float>(x);
}

}  // namespace

std::optional<AtWater> parse_at_water(std::string_view v) {
    for (std::size_t i = 0; i < AT_WATER_NAMES.size(); ++i) {
        if (v == AT_WATER_NAMES[i]) {
            return static_cast<AtWater>(i);
        }
    }
    return std::nullopt;
}

const char* at_water_name(AtWater a) noexcept { return AT_WATER_NAMES[static_cast<std::size_t>(a)]; }

bool parse_look_v3d11(std::string_view v) { return v == "water"; }
std::optional<float> parse_water_time(std::string_view v) { return number_in(v, 0.0, 3600.0); }
std::optional<float> parse_water_fade(std::string_view v) { return number_in(v, 300.0, 3000.0); }
std::optional<bool> parse_water_glint_soft(std::string_view v) {
    if (v == "sharp") {
        return false;
    }
    if (v == "soft") {
        return true;
    }
    return std::nullopt;
}
std::string look_v3d11_refusal(std::string_view v) { return "--look-v3d11 " + std::string(v) + ": water"; }
std::string at_water_refusal(std::string_view v) {
    return "--at-water " + std::string(v) + ": beach, river, lake, mouth, stream or join";
}
std::string water_time_refusal(std::string_view v) { return "--water-time " + std::string(v) + ": 0 to 3600"; }
std::string water_fade_refusal(std::string_view v) { return "--water-fade " + std::string(v) + ": 300 to 3000"; }
std::string water_glint_refusal(std::string_view v) { return "--water-glint " + std::string(v) + ": sharp or soft"; }

std::optional<WaterPlace> at_water_place(AtWater a, const WaterInputs& in, const WaterModel& m) {
    const int n = in.n;
    if (in.water.empty() || n == 0) {
        return std::nullopt;
    }
    const std::size_t cells = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    auto key = [n](std::size_t k) {
        const std::int64_t x = static_cast<std::int64_t>(k % static_cast<std::size_t>(n));
        const std::int64_t y = static_cast<std::int64_t>(k / static_cast<std::size_t>(n));
        return std::array<std::int64_t, 3>{sq(x - n / 2) + sq(y - n / 2), y, x};
    };
    auto nearest = [&](auto&& ok) -> std::optional<std::size_t> {
        std::optional<std::size_t> best;
        for (std::size_t k = 0; k < cells; ++k) {
            if (ok(k) && (!best || key(k) < key(*best))) {
                best = k;
            }
        }
        return best;
    };
    auto centre = [n](std::size_t k) {
        return cell_centre_mm(n, static_cast<int>(k % static_cast<std::size_t>(n)), static_cast<int>(k / static_cast<std::size_t>(n)));
    };
    auto metres = [](std::int64_t mm) { return static_cast<float>(mm) / 1000.0f; };
    WaterPlace out;
    auto set_cell = [&](std::size_t k) {
        out.x = static_cast<int>(k % static_cast<std::size_t>(n));
        out.y = static_cast<int>(k / static_cast<std::size_t>(n));
    };
    // C_k moved `extra` to the left of cell k's flow (main piece I to O); returns hw or hc there.
    auto beside = [&](std::size_t k, std::int64_t extra) {
        const std::int32_t mp = main_piece(m.net, k);
        const Piece& p = m.net.pieces[static_cast<std::size_t>(mp)];
        const auto t = unit(p.p[4].x - p.p[0].x, p.p[4].z - p.p[0].z);
        const PointMm C = centre(k);
        const std::int64_t half = (p.w_in + p.w_out) / 4;
        const float off = metres(half + extra);
        out.cam_x = metres(C.x) + t[1] * off;
        out.cam_z = metres(C.z) - t[0] * off;
    };
    switch (a) {
    case AtWater::beach: {
        auto ocean_nb = [&](std::size_t k) -> int {
            const int x = static_cast<int>(k % static_cast<std::size_t>(n));
            const int y = static_cast<int>(k / static_cast<std::size_t>(n));
            for (int c = 0; c < 8; ++c) {
                const int ax = x + W_D8_DX[static_cast<std::size_t>(c)];
                const int ay = y + W_D8_DY[static_cast<std::size_t>(c)];
                if (inside(n, ax, ay) && in.water[at(n, ax, ay)] == 3) {
                    return c;
                }
            }
            return -1;
        };
        const auto k = nearest([&](std::size_t c) { return in.water[c] == 0 && in.elevation[c] <= 30 && ocean_nb(c) >= 0; });
        if (!k) {
            return std::nullopt;
        }
        set_cell(*k);
        const PointMm C = centre(*k);
        const int c = ocean_nb(*k);
        out.cam_x = metres(C.x);
        out.cam_z = metres(C.z);
        out.heading_deg = heading_to(0.0f, 0.0f, static_cast<float>(W_D8_DX[static_cast<std::size_t>(c)]),
                                     static_cast<float>(W_D8_DY[static_cast<std::size_t>(c)]));
        return out;
    }
    case AtWater::river: {
        int top = 0;
        for (std::size_t k = 0; k < cells; ++k) {
            if (m.net.has_channel.size() == cells && m.net.has_channel[k] != 0) {
                top = std::max<int>(top, in.river[k]);
            }
        }
        if (top == 0) {
            return std::nullopt;
        }
        const int want = std::min(top, 5);
        const auto k = nearest([&](std::size_t c) { return m.net.has_channel[c] != 0 && in.river[c] >= want; });
        set_cell(*k);
        beside(*k, 6000);
        const PointMm C = centre(*k);
        out.heading_deg = heading_to(out.cam_x, out.cam_z, metres(C.x), metres(C.z));
        return out;
    }
    case AtWater::lake: {
        std::int32_t big = -1;
        for (std::size_t i = 0; i < m.lakes.lakes.size(); ++i) {
            if (big < 0 || m.lakes.lakes[i].cells > m.lakes.lakes[static_cast<std::size_t>(big)].cells) {
                big = static_cast<std::int32_t>(i);
            }
        }
        if (big < 0) {
            return std::nullopt;
        }
        constexpr int ex[4] = {1, 0, -1, 0};
        constexpr int ey[4] = {0, 1, 0, -1};
        auto lake_nb = [&](std::size_t k) -> int {
            const int x = static_cast<int>(k % static_cast<std::size_t>(n));
            const int y = static_cast<int>(k / static_cast<std::size_t>(n));
            for (int c = 0; c < 4; ++c) {
                if (inside(n, x + ex[c], y + ey[c]) && m.lakes.of_cell[at(n, x + ex[c], y + ey[c])] == big) {
                    return c;
                }
            }
            return -1;
        };
        const auto k = nearest([&](std::size_t c) { return in.water[c] == 0 && lake_nb(c) >= 0; });
        if (!k) {
            return std::nullopt;
        }
        set_cell(*k);
        const PointMm C = centre(*k);
        out.cam_x = metres(C.x);
        out.cam_z = metres(C.z);
        const int c = lake_nb(*k);
        out.heading_deg = heading_to(0.0f, 0.0f, static_cast<float>(ex[c]), static_cast<float>(ey[c]));
        return out;
    }
    case AtWater::mouth: {
        if (in.river.empty() || in.flow_dir.empty() || in.flow_accum.empty()) {
            return std::nullopt;
        }
        std::optional<std::size_t> best;
        for (std::size_t k = 0; k < cells; ++k) {
            if (!is_river(in, k)) {
                continue;
            }
            const std::int32_t d = down_of(in, k);
            if (d < 0 || in.water[static_cast<std::size_t>(d)] != 3) {
                continue;
            }
            if (!best || in.river[k] > in.river[*best] ||
                (in.river[k] == in.river[*best] && in.flow_accum[k] > in.flow_accum[*best])) {
                best = k;
            }
        }
        if (!best) {
            return std::nullopt;
        }
        std::size_t k = *best;
        for (int step = 0; step < 5; ++step) {
            const int x = static_cast<int>(k % static_cast<std::size_t>(n));
            const int y = static_cast<int>(k / static_cast<std::size_t>(n));
            std::optional<std::size_t> up;
            for (int c = 0; c < 8; ++c) {
                const int ux = x + W_D8_DX[static_cast<std::size_t>(c)];
                const int uy = y + W_D8_DY[static_cast<std::size_t>(c)];
                if (!inside(n, ux, uy)) {
                    continue;
                }
                const std::size_t u = at(n, ux, uy);
                if (is_river(in, u) && down_of(in, u) == static_cast<std::int32_t>(k) &&
                    (!up || in.flow_accum[u] > in.flow_accum[*up])) {
                    up = u;
                }
            }
            if (!up) {
                break;
            }
            k = *up;
        }
        set_cell(k);
        const PointMm C = centre(k);
        const PointMm M = centre(*best);
        out.cam_x = metres(C.x);
        out.cam_z = metres(C.z);
        out.heading_deg = heading_to(out.cam_x, out.cam_z, metres(M.x), metres(M.z));
        return out;
    }
    case AtWater::stream: {
        std::optional<std::size_t> src;
        for (const Piece& p : m.net.pieces) {
            if (p.in == InKind::source && (!src || in.elevation[p.cell] > in.elevation[*src])) {
                src = p.cell;
            }
        }
        if (!src) {
            return std::nullopt;
        }
        std::size_t k = *src;
        for (int step = 0; step < 6; ++step) {
            const std::int32_t d = m.net.down[k];
            if (d < 0 || !is_river(in, static_cast<std::size_t>(d)) || m.net.has_channel[static_cast<std::size_t>(d)] != 0) {
                break;
            }
            k = static_cast<std::size_t>(d);
        }
        set_cell(k);
        beside(k, 3000);
        const PointMm S = centre(*src);
        out.heading_deg = heading_to(out.cam_x, out.cam_z, metres(S.x), metres(S.z));
        return out;
    }
    case AtWater::join: {
        std::optional<std::size_t> best;
        std::int32_t from = -1;
        for (const Piece& p : m.net.pieces) {
            if (p.kind == PieceKind::entry && p.in == InKind::river && (!best || key(p.cell) < key(*best))) {
                best = p.cell;
                from = p.from;
            }
        }
        if (!best) {
            return std::nullopt;
        }
        set_cell(*best);
        beside(static_cast<std::size_t>(from), 6000);
        const PointMm C = centre(*best);
        out.heading_deg = heading_to(out.cam_x, out.cam_z, metres(C.x), metres(C.z));
        return out;
    }
    }
    return std::nullopt;
}

std::string at_water_line(AtWater a, const std::optional<WaterPlace>& p) {
    std::string s = std::string("at-water ") + at_water_name(a) + ": ";
    if (!p) {
        return s + "none in this world";
    }
    char buf[96];
    std::snprintf(buf, sizeof buf, "cell (%d, %d), heading %.0f", p->x, p->y, static_cast<double>(p->heading_deg));
    return s + buf;
}

std::string water_status_text(const WaterModel& m) {
    std::string s = "water: sea, " + std::to_string(m.lakes.lakes.size()) + " lakes, " + std::to_string(m.net.pieces.size()) +
                    " river pieces (" + std::to_string(m.net.channel_count()) + " channel, " + std::to_string(m.net.ribbon_count()) +
                    " ribbon; classes " + std::to_string(m.net.class_min) + " to " + std::to_string(m.net.class_max) +
                    "), wind toward " + WIND_NAMES[m.wind & 7u];
    if (m.wind_assumed) {
        s += " (assumed)";
    }
    return s;
}

std::string water_hud_text(std::optional<float> depth_m, std::string_view what, std::optional<float> ribbon_width_m) {
    if (depth_m && *depth_m > 0.0f) {
        return ", water " + one_decimal(static_cast<double>(*depth_m)) + " m deep (" + std::string(what) + ")";
    }
    if (ribbon_width_m) {
        return ", stream " + one_decimal(static_cast<double>(*ribbon_width_m)) + " m wide";
    }
    return {};
}

// --- Part 2: the shader, the level values and the HUD's water ---------------------------

std::string water_shader_code() {
    // 5.1: one lit shader, blend_mix, depth_draw_never, cull_back, the depth
    // texture only (no screen texture, no SSR, no displacement).
    return R"(shader_type spatial;
render_mode blend_mix, depth_draw_never, cull_back, specular_schlick_ggx;

uniform sampler2D depth_tex : hint_depth_texture, filter_nearest, repeat_disable;
uniform sampler2D normal_tex : filter_linear_mipmap_anisotropic, repeat_enable;
uniform bool sea = false;
uniform vec3 sea_shallow = vec3(0.357, 0.612, 0.580);
uniform vec3 sea_deep = vec3(0.1, 0.2, 0.3);
uniform vec3 lake_shallow = vec3(0.310, 0.518, 0.471);
uniform vec3 lake_deep = vec3(0.110, 0.204, 0.251);
uniform vec3 river_shallow = vec3(0.369, 0.541, 0.478);
uniform vec3 river_deep = vec3(0.141, 0.251, 0.247);
uniform vec3 stained_shallow = vec3(0.431, 0.408, 0.267);
uniform vec3 stained_deep = vec3(0.165, 0.133, 0.086);
uniform vec2 wind = vec2(0.0, -1.0);
uniform float fade_end = 1500.0;
uniform float rough_floor = 0.0;
uniform float time_fixed = -1.0;
uniform float ribbon_lod0 = 300.0;
global uniform vec3 unmapped_camera;

varying vec3 w_pos;
varying vec4 c0;
varying float v_alpha;
varying float v_base;

vec3 lin3(vec3 c) {
    return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c));
}

vec2 turn30(vec2 d) {
    return vec2(0.8660254 * d.x - 0.5 * d.y, 0.5 * d.x + 0.8660254 * d.y);
}

void vertex() {
    w_pos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
    if (sea) {
        c0 = vec4(wind, 0.0, -1.0);
        v_alpha = 1.0;
        v_base = 0.0;
    } else {
        c0 = CUSTOM0;
        v_alpha = COLOR.a;
        v_base = UV2.y;
        if (CUSTOM0.w > 3.5) {
            // 3.8 rule 6, per piece: LOD 0 while the piece's anchor is within
            // ribbon_lod0 of the head (the same for both eyes), LOD 1 beyond;
            // the other LOD's triangles collapse to a point.
            bool near_head = distance(UV, unmapped_camera.xz) <= ribbon_lod0;
            if ((UV2.x < 0.5) != near_head) {
                VERTEX = vec3(0.0);
                w_pos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
            }
        }
    }
}

void fragment() {
    float kind = c0.w;
    bool ribbon = kind > 3.5;
    float dist = length(VERTEX);
    // Thickness t along the view ray to the opaque surface behind (each eye
    // reads its own depth layer).
    float t = 100000.0;
    if (!ribbon) {
        float depth = texture(depth_tex, SCREEN_UV).r;
        if (depth > 0.0) {
            vec4 behind = INV_PROJECTION_MATRIX * vec4(SCREEN_UV * 2.0 - 1.0, depth, 1.0);
            behind.xyz /= behind.w;
            t = max(length(behind.xyz) - dist, 0.0);
        }
    }
    vec3 sh;
    vec3 dp;
    float len;
    vec2 dir;
    float sc1;
    float sp1;
    float sc2;
    float sp2;
    float strength;
    float rough;
    if (kind < -0.5) {
        sh = sea_shallow; dp = sea_deep; len = 3.0;
        dir = wind; sc1 = 7.0; sp1 = 0.35; sc2 = 19.0; sp2 = 0.20; strength = 0.30; rough = 0.06;
    } else if (kind < 0.5 || (kind > 1.5 && kind < 2.5)) {
        bool st = kind > 1.5;
        sh = st ? stained_shallow : lake_shallow; dp = st ? stained_deep : lake_deep; len = st ? 1.0 : 2.0;
        dir = wind; sc1 = 7.0; sp1 = 0.05; sc2 = 19.0; sp2 = 0.03; strength = 0.15; rough = 0.04;
    } else if (!ribbon) {
        bool st = kind > 2.5;
        sh = st ? stained_shallow : river_shallow; dp = st ? stained_deep : river_deep; len = st ? 1.0 : 1.5;
        dir = c0.xy; sc1 = 5.0; sp1 = c0.z; sc2 = 13.0; sp2 = 0.6 * c0.z; strength = 0.25; rough = 0.10;
    } else {
        bool st = kind > 4.5;
        sh = st ? stained_shallow : river_shallow; dp = sh; len = 1.0;
        dir = c0.xy; sc1 = 1.5; sp1 = c0.z; sc2 = 4.0; sp2 = 0.6 * c0.z; strength = 0.35;
        rough = 0.10 + 0.12 * clamp((c0.z - v_base) / max(3.0 - v_base, 0.001), 0.0, 1.0);
    }
    float a = 1.0 - exp(-t / len);
    float shore = smoothstep(0.0, 0.4, t);
    vec3 colour = ribbon ? sh : mix(sh, dp, a);
    // 5.3: two scrolling samples of the normal texture in world XZ.
    float time = time_fixed >= 0.0 ? time_fixed : TIME;
    float dl = length(dir);
    dir = dl > 0.0001 ? dir / dl : vec2(0.0, -1.0);
    vec2 p = w_pos.xz;
    float k = strength * clamp((fade_end - dist) / max(fade_end - 300.0, 1.0), 0.0, 1.0);
    if (!ribbon) {
        k *= shore;
    }
    vec2 slope = vec2(0.0);
    if (k > 0.0) {
        // Past the fade end the surface is flat: no samples (most of the sea).
        vec2 uv1 = (p - dir * sp1 * time) / sc1;
        vec2 uv2 = (p - turn30(dir) * sp2 * time) / sc2;
        vec3 n1 = textureGrad(normal_tex, uv1, dFdx(p) / sc1, dFdy(p) / sc1).rgb * 2.0 - 1.0;
        vec3 n2 = textureGrad(normal_tex, uv2, dFdx(p) / sc2, dFdy(p) / sc2).rgb * 2.0 - 1.0;
        slope = (n1.xy / max(n1.z, 0.1) + n2.xy / max(n2.z, 0.1)) * k;
    }
    vec3 nw = normalize(vec3(slope.x, 1.0, slope.y));
    NORMAL = normalize((VIEW_MATRIX * vec4(nw, 0.0)).xyz);
    float f = 0.02 + 0.98 * pow(1.0 - clamp(dot(NORMAL, VIEW), 0.0, 1.0), 5.0);
    float alpha = ribbon ? clamp(0.30 + 0.6 * f, 0.0, 1.0) : clamp(a + 0.6 * f * shore, 0.0, 1.0);
    ALBEDO = lin3(colour);
    ROUGHNESS = max(rough, rough_floor);
    SPECULAR = 0.25;
    METALLIC = 0.0;
    if (kind < -0.5) {
        // Far sea: 4 to 8 km to V3D-04's unlit deep colour.
        float w = clamp((dist - 4000.0) / 4000.0, 0.0, 1.0);
        ALBEDO *= 1.0 - w;
        SPECULAR *= 1.0 - w;
        EMISSION = lin3(dp) * w;
        alpha = mix(alpha, 1.0, w);
    }
    ALPHA = alpha * v_alpha;
}
)";
}

WaterQuality water_quality(int fade_end_m, bool glint_soft) noexcept {
    return WaterQuality{static_cast<float>(fade_end_m), glint_soft ? 0.10f : 0.0f};
}

std::array<float, 2> wind_vector(std::uint32_t code) noexcept {
    const auto c = static_cast<std::size_t>(code & 7u);
    const float dx = static_cast<float>(W_D8_DX[c]);
    const float dz = static_cast<float>(W_D8_DY[c]);
    const float l = std::sqrt(dx * dx + dz * dz);
    return {dx / l, dz / l};
}

WaterHere water_here(const WaterModel& m, const GroundField& field, float X, float Z) {
    WaterHere h;
    if (m.grid.v == 0) {
        return h;
    }
    const PointMm v{static_cast<std::int64_t>(std::llround(static_cast<double>(X) * 1000.0)),
                    static_cast<std::int64_t>(std::llround(static_cast<double>(Z) * 1000.0))};
    const LevelHit lh = level_query(m, field, X, Z);
    if (lh.level) {
        const float d = *lh.level - ground_drawn(field, X, Z);
        if (d > 0.0f) {
            h.depth = d;
            if (lh.sea) {
                h.what = "sea";
            } else {
                const float s = static_cast<float>(m.grid.s_mm) / 1000.0f;
                const int xf = std::clamp(static_cast<int>(std::lround(X / s)) + m.grid.v / 2, 0, m.grid.v - 1);
                const int yf = std::clamp(static_cast<int>(std::lround(Z / s)) + m.grid.v / 2, 0, m.grid.v - 1);
                if (m.lake_of_vertex(xf, yf) >= 0) {
                    h.what = "lake";
                } else {
                    const NearPiece np = m.nearest(v, true, false);
                    h.what = np.piece >= 0 ? "river class " + std::to_string(m.net.pieces[static_cast<std::size_t>(np.piece)].cls) : "lake";
                }
            }
            return h;
        }
    }
    const NearPiece np = m.nearest(v, false, true);
    if (np.piece >= 0) {
        const Piece& p = m.net.pieces[static_cast<std::size_t>(np.piece)];
        const std::int64_t w = width_at(p, np.hit);
        if (2 * np.hit.r <= w) {
            h.ribbon_width = static_cast<float>(w) / 1000.0f;
        }
    }
    return h;
}

}  // namespace unmapped::terrain
