#include "terrain/water.hpp"
#include "terrain/water_edges.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <queue>
#include <unordered_map>
#include <stdexcept>

#include "terrain/detail.hpp"
#include "terrain/ground.hpp"
#include "terrain/vegetation.hpp"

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
        return relief_mm(static_cast<std::int64_t>(in.elevation[k]) + d);  // e and d in one unit (lake: land, sea: sea)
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
            p.ground = in.ground_type.empty() ? std::uint8_t{0} : in.ground_type[k];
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

std::int64_t valley_low_offset_mm(const FieldGrid& grid, const FieldMm& field, PointMm c, std::array<float, 2> t) {
    if (grid.v < 2 || grid.s_mm <= 0) {
        return 0;
    }
    const double s = static_cast<double>(grid.s_mm);
    const double lim = static_cast<double>(grid.v - 1);
    // The field between its vertices as the mesher draws it (two triangles a cell).
    auto h = [&](double X, double Z) {
        const double u = std::clamp((X - static_cast<double>(grid.origin_mm)) / s, 0.0, lim - 1e-6);
        const double w = std::clamp((Z - static_cast<double>(grid.origin_mm)) / s, 0.0, lim - 1e-6);
        const int i = static_cast<int>(u);
        const int j = static_cast<int>(w);
        const double fu = u - i;
        const double fw = w - j;
        const auto f = [&](int a, int b2) { return static_cast<double>(field(a, b2)); };
        if (fu >= fw) {
            return f(i, j) + (f(i + 1, j) - f(i, j)) * fu + (f(i + 1, j + 1) - f(i + 1, j)) * fw;
        }
        return f(i, j) + (f(i + 1, j + 1) - f(i, j + 1)) * fu + (f(i, j + 1) - f(i, j)) * fw;
    };
    const double nx = static_cast<double>(t[1]);
    const double nz = -static_cast<double>(t[0]);
    constexpr int STEPS = static_cast<int>(VALLEY_SEEK_MM / VALLEY_STEP_MM);
    std::array<double, 2 * STEPS + 1> prof{};
    for (int k = -STEPS; k <= STEPS; ++k) {
        const double o = static_cast<double>(k) * static_cast<double>(VALLEY_STEP_MM);
        prof[static_cast<std::size_t>(k + STEPS)] = h(static_cast<double>(c.x) + nx * o, static_cast<double>(c.z) + nz * o);
    }
    int best = STEPS;
    double bh = prof[STEPS];
    for (int k = 0; k <= 2 * STEPS; ++k) {
        // A small cost per metre off the line: of equal lows, the nearer.
        const double off_m = static_cast<double>(std::abs(k - STEPS)) * static_cast<double>(VALLEY_STEP_MM) / 1000.0;
        const double val = prof[static_cast<std::size_t>(k)] + static_cast<double>(VALLEY_COST_PER_M) * off_m;
        if (val < bh) {
            bh = val;
            best = k;
        }
    }
    // A valley, not a side slope: the low lies at least VALLEY_RISE_MM
    // inside the search (the ground rises past it), and it is worth moving to.
    constexpr int edge = static_cast<int>(VALLEY_RISE_MM / VALLEY_STEP_MM);
    if (best < edge || best > 2 * STEPS - edge ||
        prof[STEPS] - prof[static_cast<std::size_t>(best)] < static_cast<double>(VALLEY_GAIN_MM)) {
        return 0;
    }
    // And a wall past it: the ground beyond the low rises at least
    // VALLEY_WALL_MM over it (a wobble on a slope crossed at a slant is no valley).
    double far = prof[static_cast<std::size_t>(best)];
    for (int k = best; k >= 0 && k <= 2 * STEPS; k += best < STEPS ? -1 : 1) {
        far = std::max(far, prof[static_cast<std::size_t>(k)]);
    }
    if (far - prof[static_cast<std::size_t>(best)] < static_cast<double>(VALLEY_WALL_MM)) {
        return 0;
    }
    return static_cast<std::int64_t>(best - STEPS) * VALLEY_STEP_MM;
}

std::int64_t valley_centres(RiverNet& net, const WaterInputs& in, const FieldGrid& grid, const FieldMm& field) {
    const int n = net.n;
    const std::size_t cells = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    if (net.pieces.empty() || net.first.size() != cells + 1 || in.water.size() != cells) {
        return 0;
    }
    auto centre = [n](std::size_t k) {
        return cell_centre_mm(n, static_cast<int>(k % static_cast<std::size_t>(n)), static_cast<int>(k / static_cast<std::size_t>(n)));
    };
    std::vector<PointMm> moved(cells);
    for (std::size_t k = 0; k < cells; ++k) {
        moved[k] = centre(k);
    }
    std::int64_t count = 0;
    for (std::size_t k = 0; k < cells; ++k) {
        if (net.first[k] == net.first[k + 1] || net.down[k] < 0 || net.has_channel[k] != 0) {
            continue;
        }
        const auto d = static_cast<std::size_t>(net.down[k]);
        // A channel's level nodes (its O, an entry's I) stay where they are
        // measured: no cell above a channel moves; nor one into a lake or the sea.
        if (net.has_channel[d] != 0 || in.water[d] != 1) {
            continue;
        }
        // The flow through the cell: from the main in-node's cell (the
        // largest w_in, ties the lowest index), or the cell at a source, to the cell below.
        PointMm from = centre(k);
        std::int64_t wbest = -1;
        for (std::uint32_t i = net.first[k]; i < net.first[k + 1]; ++i) {
            const Piece& p = net.pieces[i];
            if (p.w_in > wbest) {
                wbest = p.w_in;
                from = p.from >= 0 ? centre(static_cast<std::size_t>(p.from)) : centre(k);
            }
        }
        const PointMm to = centre(d);
        const std::array<float, 2> t = unit(to.x - from.x, to.z - from.z);
        const std::int64_t o = valley_low_offset_mm(grid, field, centre(k), t);
        if (o != 0) {
            const PointMm c = centre(k);
            moved[k] = {c.x + std::llround(static_cast<double>(t[1]) * static_cast<double>(o)),
                        c.z - std::llround(static_cast<double>(t[0]) * static_cast<double>(o))};
            ++count;
        }
    }
    if (count == 0) {
        return 0;
    }
    for (std::size_t k = 0; k < cells; ++k) {
        for (std::uint32_t i = net.first[k]; i < net.first[k + 1]; ++i) {
            Piece& p = net.pieces[i];
            const PointMm C = moved[k];
            const PointMm Cd = moved[static_cast<std::size_t>(p.down)];
            const PointMm O{(C.x + Cd.x) / 2, (C.z + Cd.z) / 2};
            PointMm I = C;
            if (p.from >= 0) {
                const PointMm Cu = moved[static_cast<std::size_t>(p.from)];
                I = {(Cu.x + C.x) / 2, (Cu.z + C.z) / 2};
            }
            for (int j = 0; j <= 4; ++j) {
                const std::int64_t a = sq(4 - j);
                const std::int64_t b2 = 2 * j * (4 - j);
                const std::int64_t c = sq(j);
                p.p[static_cast<std::size_t>(j)] = {(a * I.x + b2 * C.x + c * O.x) / 16, (a * I.z + b2 * C.z + c * O.z) / 16};
            }
        }
    }
    return count;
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
    // r4: the bed (r <= hc) is always cut to its profile, so a river never
    // runs under a hump; past it the banks are cut at most CUT_MAX_MM above
    // the level, the allowance falling 1:1 past hc + CUT_MAX_MM (the bank's
    // top). A deeper cut is a short steep run at the bed's edge, not a long
    // stretched wall.
    const std::int64_t need = std::max<std::int64_t>(0, up - t);
    if (r <= hc) {
        return up - need;
    }
    return up - std::min(need, cut_allowance_mm(t, S, r - (hc + CUT_MAX_MM)));
}

std::int64_t cut_allowance_mm(std::int64_t t, std::int64_t level, std::int64_t beyond) noexcept {
    return std::max<std::int64_t>(0, CUT_MAX_MM + std::max<std::int64_t>(0, level - t) - std::max<std::int64_t>(0, beyond));
}

// --- Stream levels and pools (r3 C) -----------------------------------------------------------

std::vector<std::int64_t> never_rising(std::span<const std::int64_t> g, std::optional<std::int64_t> after) {
    std::vector<std::int64_t> L(g.size(), 0);
    std::optional<std::int64_t> next = after;
    for (std::size_t i = g.size(); i-- > 0;) {
        L[i] = next ? std::max(g[i], *next) : g[i];
        next = L[i];
    }
    return L;
}

std::vector<Hollow> find_hollows(std::span<const std::int64_t> g, std::span<const std::int64_t> L, std::int64_t min_depth) {
    std::vector<Hollow> out;
    std::size_t i = 0;
    while (i < g.size()) {
        if (L[i] - g[i] <= 0) {
            ++i;
            continue;
        }
        Hollow h;
        h.a = i;
        h.level = L[i];
        h.deepest = i;
        while (i < g.size() && L[i] - g[i] > 0) {
            if (L[i] - g[i] > h.depth) {
                h.depth = L[i] - g[i];
                h.deepest = i;
            }
            ++i;
        }
        h.b = i;
        if (h.depth > min_depth) {
            out.push_back(h);
        }
    }
    return out;
}

Flood flood_pool(int v, const HeightAt& h, const BlockedAt& blocked, int sx, int sy, std::int64_t max_level, int cap) {
    Flood out;
    if (sx <= 0 || sy <= 0 || sx >= v - 1 || sy >= v - 1) {
        out.kind = Flood::Kind::blocked;
        return out;
    }
    using Item = std::pair<std::int64_t, std::uint32_t>;  // (height, index): ties by index
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> q;
    std::unordered_map<std::uint32_t, char> seen;  // membership only
    std::vector<Item> taken;
    const auto s0 = static_cast<std::uint32_t>(sy * v + sx);
    q.emplace(h(sx, sy), s0);
    seen.emplace(s0, 1);
    std::int64_t W = h(sx, sy);
    out.bottom = W;
    int x0 = sx, x1 = sx, y0 = sy, y1 = sy;
    bool spilled = false;
    while (!q.empty()) {
        const Item it = q.top();
        if (it.first < W || it.first >= max_level) {
            // The saddle: the next vertex is lower than the level so far, or
            // the stream's own spill is reached.
            if (it.first >= max_level) {
                W = max_level;
            }
            spilled = true;
            break;
        }
        q.pop();
        const std::int64_t W_prev = W;
        W = it.first;
        const int x = static_cast<int>(it.second % static_cast<std::uint32_t>(v));
        const int y = static_cast<int>(it.second / static_cast<std::uint32_t>(v));
        if (x == 0 || y == 0 || x == v - 1 || y == v - 1 || blocked(x, y)) {
            out.kind = Flood::Kind::blocked;
            return out;
        }
        x0 = std::min(x0, x);
        x1 = std::max(x1, x);
        y0 = std::min(y0, y);
        y1 = std::max(y1, y);
        if (x1 - x0 > cap || y1 - y0 > cap) {
            // Past the cap: the basin under the level reached so far (every
            // vertex round it is at least that high) is the pool; the outlet
            // is cut down to it.
            out.kind = Flood::Kind::capped;
            out.level = W_prev;
            for (const Item& t : taken) {
                if (t.first < W_prev) {
                    out.vertices.push_back(t.second);
                }
            }
            std::sort(out.vertices.begin(), out.vertices.end());
            return out;
        }
        taken.push_back(it);
        constexpr int dx[4] = {1, -1, 0, 0};
        constexpr int dy[4] = {0, 0, 1, -1};
        for (int k = 0; k < 4; ++k) {
            const auto a = static_cast<std::uint32_t>((y + dy[k]) * v + (x + dx[k]));
            if (seen.emplace(a, 1).second) {
                q.emplace(h(x + dx[k], y + dy[k]), a);
            }
        }
    }
    if (!spilled) {
        out.kind = Flood::Kind::capped;
        return out;
    }
    out.kind = Flood::Kind::pool;
    out.level = W;
    for (const Item& it : taken) {
        if (it.first < W) {
            out.vertices.push_back(it.second);
        }
    }
    std::sort(out.vertices.begin(), out.vertices.end());
    return out;
}

std::optional<std::int64_t> drain_path(std::span<const std::int64_t> g, std::span<const std::int64_t> L, std::span<const std::uint8_t> cap,
                                       std::span<const std::int64_t> seed, std::optional<std::int64_t> carry_in,
                                       std::vector<std::int64_t>& level, std::vector<std::uint8_t>& cut) {
    level.assign(L.begin(), L.end());
    cut.assign(g.size(), 0);
    std::optional<std::int64_t> D = carry_in;
    for (std::size_t i = 0; i < g.size(); ++i) {
        const bool held = cap[i] != 0 || seed[i] != NO_SEED;
        if (cap[i] != 0) {
            D = D ? std::min(*D, g[i]) : g[i];
        }
        if (seed[i] != NO_SEED) {
            D = D ? std::min(*D, seed[i]) : seed[i];
        }
        if (!held && D && g[i] <= *D) {
            D.reset();  // the ground has fallen to the drained level
        }
        if (D) {
            level[i] = std::min(L[i], *D);
        }
        if (i > 0) {
            level[i] = std::min(level[i], level[i - 1]);  // never rising
        }
        cut[i] = g[i] > level[i] ? 1 : 0;
    }
    return D;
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
        const Piece& p = net.pieces[i];
        out = std::min(out, carve_piece_mm(p, v, up));
        if (i + 1 < vf_first.size() && vf_first[i] != vf_first[i + 1]) {
            // r20: the valley floor under a ribbon off its low line.
            const PieceHit h = piece_hit(p, v);
            const std::int64_t full = width_at(p, h) / 2 + grid.s_mm;
            if (h.r < full + CUT_SIDE_RUN * VALLEY_FLOOR_MAX_MM) {
                const std::int32_t F = valley_floor_mm(i, h);
                if (F != NO_LEVEL && up > F) {
                    const std::int64_t beyond = std::max<std::int64_t>(0, h.r - full) / CUT_SIDE_RUN;
                    out = std::min(out, up - std::min(up - F, std::max<std::int64_t>(0, VALLEY_FLOOR_MAX_MM - beyond)));
                }
            }
        }
        if (i < piece_canyon.size() && piece_canyon[i] != 0) {
            // r14 (item 1): a canyon where the ground stood over the surface
            // above it: the floor to the half width + CANYON_FLOOR_MM, walls
            // 1:1 as drawn, the cut allowed falling 1:1 (drawn) to nothing at
            // CANYON_REACH_MM past the floor, so no wall stands vertical.
            const PieceHit h = piece_hit(p, v);
            const std::int32_t T = canyon_floor_mm(i, h);
            if (T != NO_LEVEL) {
                // Every vertex of a ground triangle the stream crosses lies on
                // the floor (as r3 C's cut: hw + 1.5 s), so the drawn ground
                // under the strip is the floor's, not a wall's. r19: the floor
                // narrows to the stream at each end of the canyon.
                const std::int64_t f = canyon_half_mm(i, h);
                const double kr = relief.identity() ? 1.0 : static_cast<double>(relief.k);
                if (h.r <= f) {
                    out = std::min<std::int64_t>(out, T);
                } else if (h.r - f < CANYON_REACH_MM) {
                    const auto beyond = static_cast<double>(h.r - f);
                    const std::int64_t t = T + static_cast<std::int64_t>(std::llround(beyond / kr));
                    const auto allow = static_cast<std::int64_t>(std::llround((static_cast<double>(CANYON_REACH_MM) - beyond) / kr));
                    out = std::min(out, up - std::min(std::max<std::int64_t>(0, up - t), allow));
                }
            }
        }
        if (i < piece_cut.size() && piece_cut[i] != 0) {
            // r3 C: past the pool cap the outlet is cut down under the ribbon,
            // fully to hw + 1.5 s (every vertex of a triangle the strip
            // crosses), falling off over RIBBON_CUT_FALL_MM.
            const PieceHit h = piece_hit(p, v);
            bool is_cut = false;
            const std::int64_t lv = ribbon_level_mm(i, h, &is_cut);
            if (!is_cut) {
                continue;
            }
            // r10 (item 3): a slow stream's sunk bed: the floor to floor_mm,
            // then banks of 1:run up to the ground.
            const SunkBed sb = sunk_bed(i, h);
            if (sb.sigma > 0.0f) {
                const std::int64_t beyond = std::max<std::int64_t>(0, h.r - sb.floor_mm);
                const std::int64_t target = sb.bed_mm + static_cast<std::int64_t>(std::lround(static_cast<float>(beyond) / sb.run));
                // r11 (headset feedback 7, item 1): the sunk bed removes at
                // most CUT_MAX_MM above its surface, the allowance falling 1:1
                // past its wet edge (as r4's cuts). Unbounded, its 1:run banks
                // reached up a steep hillside and stopped at the edge of the
                // piece index (CARVE_REACH_MM): walls of 60 to 70 degrees
                // whose ground texture Terrain3D's projection streaked.
                const std::int64_t wet = sb.floor_mm + static_cast<std::int64_t>(std::lround(sb.run * static_cast<float>(sb.surf_mm - sb.bed_mm)));
                // r21: on a steep fall only the bed's share of the cut (sb.scale).
                auto part = [&sb](std::int64_t cut) {
                    return sb.scale >= 1.0f ? cut : static_cast<std::int64_t>(std::llround(static_cast<double>(sb.scale) * static_cast<double>(cut)));
                };
                if (h.r <= wet) {
                    out = std::min(out, up - part(std::max<std::int64_t>(0, up - target)));  // the wet bed is always cut to its profile
                    continue;
                }
                const std::int64_t allow = cut_allowance_mm(target, sb.surf_mm, h.r - wet);
                out = std::min(out, up - part(std::min(std::max<std::int64_t>(0, up - target), allow)));
                continue;
            }
            // r5 (finding 4): the floor to hw + s, then sides of 1:CUT_SIDE_RUN
            // (r4: to hw + 1.5 s with 1:1 sides, a sharp V notch).
            const std::int64_t full = width_at(p, h) / 2 + grid.s_mm;
            if (h.r >= full + CUT_SIDE_RUN * CUT_MAX_MM) {
                continue;
            }
            // r4: at most CUT_MAX_MM deep.
            const std::int64_t t = lv - RIBBON_CUT_BED_MM;
            out = std::min(out, up - std::min(std::max<std::int64_t>(0, up - t), cut_allowance_mm(t, t, (h.r - full) / CUT_SIDE_RUN)));
        }
    }
    return out;
}

std::int32_t WaterModel::canyon_floor_mm(std::uint32_t piece, const PieceHit& h) const noexcept {
    if (piece >= piece_canyon.size() || piece_canyon[piece] == 0 || piece + 1 >= rl_first.size() || rl_canyon_mm.size() != rl_level.size()) {
        return NO_LEVEL;
    }
    const std::size_t a = rl_first[piece];
    const std::size_t b = rl_first[piece + 1];
    const float u = static_cast<float>(h.j) + static_cast<float>(static_cast<double>(h.a) / static_cast<double>(h.b));
    std::size_t i = a;
    while (i + 1 < b && rl_u[i + 1] <= u) {
        ++i;
    }
    const std::int32_t c0 = rl_canyon_mm[i];
    if (i + 1 >= b || rl_u[i + 1] <= rl_u[i]) {
        return c0;
    }
    const std::int32_t c1 = rl_canyon_mm[i + 1];
    if (c0 == NO_LEVEL || c1 == NO_LEVEL) {
        return c0 == NO_LEVEL ? c1 : c0;
    }
    const float f = std::clamp((u - rl_u[i]) / (rl_u[i + 1] - rl_u[i]), 0.0f, 1.0f);
    return c0 + static_cast<std::int32_t>(std::lround(static_cast<double>(f) * static_cast<double>(c1 - c0)));
}

std::int32_t WaterModel::valley_floor_mm(std::uint32_t piece, const PieceHit& h) const noexcept {
    if (piece + 1 >= vf_first.size() || vf_first[piece] == vf_first[piece + 1]) {
        return NO_LEVEL;
    }
    const std::size_t a = vf_first[piece];
    const std::size_t b = vf_first[piece + 1];
    const float u = static_cast<float>(h.j) + static_cast<float>(static_cast<double>(h.a) / static_cast<double>(h.b));
    std::size_t i = a;
    while (i + 1 < b && vf_u[i + 1] <= u) {
        ++i;
    }
    const std::int32_t c0 = vf_mm[i];
    if (i + 1 >= b || vf_u[i + 1] <= vf_u[i]) {
        return c0;
    }
    const std::int32_t c1 = vf_mm[i + 1];
    if (c0 == NO_LEVEL || c1 == NO_LEVEL) {
        return c0 == NO_LEVEL ? c1 : c0;
    }
    const float f = std::clamp((u - vf_u[i]) / (vf_u[i + 1] - vf_u[i]), 0.0f, 1.0f);
    return c0 + static_cast<std::int32_t>(std::lround(static_cast<double>(f) * static_cast<double>(c1 - c0)));
}

std::int64_t WaterModel::canyon_half_mm(std::uint32_t piece, const PieceHit& h) const noexcept {
    const std::int64_t hw = width_at(net.pieces[piece], h) / 2;
    const std::int64_t full = std::max(CANYON_FLOOR_MM, 3 * grid.s_mm / 2);
    if (piece + 1 >= rl_first.size() || rl_canyon_end_m.size() != rl_u.size()) {
        return hw + full;
    }
    const std::size_t a = rl_first[piece];
    const std::size_t b = rl_first[piece + 1];
    if (a == b) {
        return hw + full;
    }
    const float u = static_cast<float>(h.j) + static_cast<float>(static_cast<double>(h.a) / static_cast<double>(h.b));
    std::size_t i = a;
    while (i + 1 < b && rl_u[i + 1] <= u) {
        ++i;
    }
    float e = rl_canyon_end_m[i];
    if (i + 1 < b && rl_u[i + 1] > rl_u[i]) {
        const float f = std::clamp((u - rl_u[i]) / (rl_u[i + 1] - rl_u[i]), 0.0f, 1.0f);
        e += f * (rl_canyon_end_m[i + 1] - e);
    }
    const float t = smoothstep01(0.0f, CANYON_TAPER_M, e);
    return hw + CANYON_FLOOR_MM + static_cast<std::int64_t>(std::lround(static_cast<double>(t) * static_cast<double>(full - CANYON_FLOOR_MM)));
}

std::int64_t WaterModel::ribbon_level_mm(std::uint32_t piece, const PieceHit& h, bool* cut) const noexcept {
    if (cut != nullptr) {
        *cut = false;
    }
    if (piece + 1 >= rl_first.size() || rl_first[piece] == rl_first[piece + 1]) {
        return NO_LEVEL;
    }
    const std::size_t a = rl_first[piece];
    const std::size_t b = rl_first[piece + 1];
    const float u = static_cast<float>(h.j) + static_cast<float>(static_cast<double>(h.a) / static_cast<double>(h.b));
    std::size_t i = a;
    while (i + 1 < b && rl_u[i + 1] <= u) {
        ++i;
    }
    if (i + 1 >= b || rl_u[i + 1] <= rl_u[i]) {
        if (cut != nullptr) {
            *cut = rl_cut[i] != 0;
        }
        return rl_level[i];
    }
    const float f = std::clamp((u - rl_u[i]) / (rl_u[i + 1] - rl_u[i]), 0.0f, 1.0f);
    if (cut != nullptr) {
        *cut = rl_cut[i] != 0 || rl_cut[i + 1] != 0;
    }
    return rl_level[i] + static_cast<std::int64_t>(std::lround(static_cast<double>(f) * static_cast<double>(rl_level[i + 1] - rl_level[i])));
}

std::optional<float> WaterModel::ribbon_surface_m(std::uint32_t piece, const PieceHit& h) const noexcept {
    if (piece + 1 >= rl_first.size() || rl_first[piece] == rl_first[piece + 1] || rl_surf.size() != rl_level.size()) {
        return std::nullopt;
    }
    const std::size_t a = rl_first[piece];
    const std::size_t b = rl_first[piece + 1];
    const float u = static_cast<float>(h.j) + static_cast<float>(static_cast<double>(h.a) / static_cast<double>(h.b));
    std::size_t i = a;
    while (i + 1 < b && rl_u[i + 1] <= u) {
        ++i;
    }
    if (i + 1 >= b || rl_u[i + 1] <= rl_u[i]) {
        return rl_surf[i];
    }
    const float f = std::clamp((u - rl_u[i]) / (rl_u[i + 1] - rl_u[i]), 0.0f, 1.0f);
    return rl_surf[i] + f * (rl_surf[i + 1] - rl_surf[i]);
}

float WaterModel::ribbon_white(std::uint32_t piece, const PieceHit& h) const noexcept {
    if (piece + 1 >= rl_first.size() || rl_first[piece] == rl_first[piece + 1] || rl_white.size() != rl_level.size()) {
        return 0.0f;
    }
    const std::size_t a = rl_first[piece];
    const std::size_t b = rl_first[piece + 1];
    const float u = static_cast<float>(h.j) + static_cast<float>(static_cast<double>(h.a) / static_cast<double>(h.b));
    std::size_t i = a;
    while (i + 1 < b && rl_u[i + 1] <= u) {
        ++i;
    }
    if (i + 1 >= b || rl_u[i + 1] <= rl_u[i]) {
        return rl_white[i];
    }
    const float f = std::clamp((u - rl_u[i]) / (rl_u[i + 1] - rl_u[i]), 0.0f, 1.0f);
    return rl_white[i] + f * (rl_white[i + 1] - rl_white[i]);
}

namespace {

// An rl array (rl_white, rl_sink, rl_white_up) at h, interpolated along u.
float rl_interp(const WaterModel& m, const std::vector<float>& arr, std::uint32_t piece, const PieceHit& h) noexcept {
    if (piece + 1 >= m.rl_first.size() || m.rl_first[piece] == m.rl_first[piece + 1] || arr.size() != m.rl_level.size()) {
        return 0.0f;
    }
    const std::size_t a = m.rl_first[piece];
    const std::size_t b = m.rl_first[piece + 1];
    const float u = static_cast<float>(h.j) + static_cast<float>(static_cast<double>(h.a) / static_cast<double>(h.b));
    std::size_t i = a;
    while (i + 1 < b && m.rl_u[i + 1] <= u) {
        ++i;
    }
    if (i + 1 >= b || m.rl_u[i + 1] <= m.rl_u[i]) {
        return arr[i];
    }
    const float f = std::clamp((u - m.rl_u[i]) / (m.rl_u[i + 1] - m.rl_u[i]), 0.0f, 1.0f);
    return arr[i] + f * (arr[i + 1] - arr[i]);
}

float rl_interp_i(const WaterModel& m, const std::vector<std::int32_t>& arr, std::uint32_t piece, const PieceHit& h) noexcept {
    if (piece + 1 >= m.rl_first.size() || m.rl_first[piece] == m.rl_first[piece + 1] || arr.size() != m.rl_level.size()) {
        return 0.0f;
    }
    const std::size_t a = m.rl_first[piece];
    const std::size_t b = m.rl_first[piece + 1];
    const float u = static_cast<float>(h.j) + static_cast<float>(static_cast<double>(h.a) / static_cast<double>(h.b));
    std::size_t i = a;
    while (i + 1 < b && m.rl_u[i + 1] <= u) {
        ++i;
    }
    if (i + 1 >= b || m.rl_u[i + 1] <= m.rl_u[i]) {
        return static_cast<float>(arr[i]);
    }
    const float f = std::clamp((u - m.rl_u[i]) / (m.rl_u[i + 1] - m.rl_u[i]), 0.0f, 1.0f);
    return static_cast<float>(arr[i]) + f * static_cast<float>(arr[i + 1] - arr[i]);
}

}  // namespace

float WaterModel::ribbon_sink_mm(std::uint32_t piece, const PieceHit& h) const noexcept { return rl_interp_i(*this, rl_sink_mm, piece, h); }

float WaterModel::ribbon_sink(std::uint32_t piece, const PieceHit& h) const noexcept { return rl_interp(*this, rl_sink, piece, h); }

float WaterModel::ribbon_white_up(std::uint32_t piece, const PieceHit& h) const noexcept { return rl_interp(*this, rl_white_up, piece, h); }

float WaterModel::joint_foam(float X, float Z) const noexcept {
    if (joint_first.empty() || n <= 0) {
        return 0.0f;
    }
    const double off = 8.0 * static_cast<double>(n);
    const int x = static_cast<int>(std::floor((static_cast<double>(X) + off) / 16.0));
    const int y = static_cast<int>(std::floor((static_cast<double>(Z) + off) / 16.0));
    if (x < 0 || y < 0 || x >= n || y >= n) {
        return 0.0f;
    }
    const std::size_t c = at(n, x, y);
    float best = 0.0f;
    for (std::uint32_t k = joint_first[c]; k < joint_first[c + 1]; ++k) {
        const WhiteJoint& w = white_joints[joint_ids[k]];
        const float d = std::max(0.0f, std::hypot(X - w.x, Z - w.z) - 0.5f * w.half);
        best = std::max(best, w.q * std::clamp(1.0f - d / JOINT_FOAM_M, 0.0f, 1.0f));
    }
    return best;
}

float WaterModel::ribbon_mud(std::uint32_t piece, const PieceHit& h) const noexcept { return rl_mud.size() == rl_level.size() ? rl_interp(*this, rl_mud, piece, h) : 0.0f; }

SurfaceKind ribbon_surface_kind(const Piece& p) noexcept {
    if (p.stained) {
        return SurfaceKind::stained_ribbon;
    }
    const auto g = static_cast<GroundType>(p.ground);
    const bool soft = g == GroundType::grassland || g == GroundType::carr || g == GroundType::marsh || g == GroundType::fen || g == GroundType::shore;
    return soft ? SurfaceKind::muddy_ribbon : SurfaceKind::ribbon;
}

float sink_depth_m(std::int64_t w_mm) noexcept {
    return std::clamp(0.3f + 0.075f * (static_cast<float>(w_mm) / 1000.0f - 1.0f), 0.3f, 0.6f);
}

WaterModel::SunkBed WaterModel::sunk_bed(std::uint32_t piece, const PieceHit& h) const noexcept {
    SunkBed out;
    if (piece >= net.pieces.size()) {
        return out;
    }
    out.sigma = ribbon_sink(piece, h);
    if (!(out.sigma > 0.0f)) {
        out.sigma = 0.0f;
        return out;
    }
    const Piece& p = net.pieces[piece];
    const std::int64_t w = width_at(p, h);
    const float k = relief.identity() ? 1.0f : relief.k;
    const std::int64_t lv = ribbon_level_mm(piece, h) - static_cast<std::int64_t>(std::lround(rl_interp_i(*this, rl_sink_mm, piece, h)));
    const auto depth_w = static_cast<std::int64_t>(std::lround(ribbon_depth_m(w) / k * 1000.0f));
    const auto sink_w = static_cast<std::int64_t>(std::lround(out.sigma * sink_depth_m(w) / k * 1000.0f));
    out.surf_mm = lv + depth_w;
    out.bed_mm = out.surf_mm - std::max(sink_w, depth_w + RIBBON_CUT_BED_MM);
    const std::int64_t hw = w / 2;
    const auto narrow_floor = std::max<std::int64_t>(hw, static_cast<std::int64_t>(SINK_FLOOR_FRAC * static_cast<float>(grid.s_mm)));
    const std::int64_t wide_floor = hw + grid.s_mm;
    out.floor_mm = narrow_floor + static_cast<std::int64_t>(std::lround((1.0f - out.sigma) * static_cast<float>(wide_floor - narrow_floor)));
    out.run = static_cast<float>(CUT_SIDE_RUN) + out.sigma * (1.0f - static_cast<float>(CUT_SIDE_RUN));
    if (bed_r21) {
        out.scale = 1.0f - drape_weight(ribbon_white(piece, h)) * (1.0f - out.sigma);
    }
    return out;
}

float WaterModel::channel_white(std::uint32_t piece, const PieceHit& h) const noexcept {
    if (piece >= piece_white_in.size()) {
        return 0.0f;
    }
    const float f = static_cast<float>(static_cast<double>(h.j * h.b + h.a) / static_cast<double>(4 * h.b));
    return piece_white_in[piece] + std::clamp(f, 0.0f, 1.0f) * (piece_white_out[piece] - piece_white_in[piece]);
}

// V3D-12 r22: the stained share along a channel piece (0 clear, 1 stained).
float WaterModel::channel_stain(std::uint32_t piece, const PieceHit& h) const noexcept {
    if (piece >= piece_stain_in.size()) {
        return 0.0f;
    }
    const float f = static_cast<float>(static_cast<double>(h.j * h.b + h.a) / static_cast<double>(4 * h.b));
    return piece_stain_in[piece] + std::clamp(f, 0.0f, 1.0f) * (piece_stain_out[piece] - piece_stain_in[piece]);
}

bool WaterModel::rocky_at(float X, float Z) const noexcept {
    if (rocky.empty() || n <= 0) {
        return false;
    }
    const std::int64_t off = 8000 * static_cast<std::int64_t>(n);
    const std::int64_t x = fdiv(std::llround(static_cast<double>(X) * 1000.0) + off, 16000);
    const std::int64_t y = fdiv(std::llround(static_cast<double>(Z) * 1000.0) + off, 16000);
    if (x < 0 || y < 0 || x >= n || y >= n) {
        return false;
    }
    return rocky[at(n, static_cast<int>(x), static_cast<int>(y))] != 0;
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

bool WaterModel::pool_at_vertex(int xf, int yf) const noexcept {
    if (xf < 0 || yf < 0 || xf >= grid.v || yf >= grid.v || levels.tiles == 0 || levels.flag.empty()) {
        return false;
    }
    const int tx = xf / levels.per;
    const int ty = yf / levels.per;
    const std::int32_t slot = levels.slot[at(levels.tiles, tx, ty)];
    if (slot < 0) {
        return false;
    }
    return (levels.flag[static_cast<std::size_t>(slot) * static_cast<std::size_t>(levels.per * levels.per) +
                        static_cast<std::size_t>((yf - ty * levels.per) * levels.per + (xf - tx * levels.per))] & 1u) != 0;
}

bool WaterModel::pool_outlet_at_vertex(int xf, int yf) const noexcept {
    if (xf < 0 || yf < 0 || xf >= grid.v || yf >= grid.v || levels.tiles == 0 || levels.flag.empty()) {
        return false;
    }
    const int tx = xf / levels.per;
    const int ty = yf / levels.per;
    const std::int32_t slot = levels.slot[at(levels.tiles, tx, ty)];
    if (slot < 0) {
        return false;
    }
    return (levels.flag[static_cast<std::size_t>(slot) * static_cast<std::size_t>(levels.per * levels.per) +
                        static_cast<std::size_t>((yf - ty * levels.per) * levels.per + (xf - tx * levels.per))] & 2u) != 0;
}

WaterModel::PoolEdgeStats WaterModel::pool_edge_stats(const FieldMm& uncarved) const {
    PoolEdgeStats st;
    if (levels.tiles == 0 || levels.flag.empty() || !uncarved) {
        return st;
    }
    const int per = levels.per;
    std::vector<std::int32_t> deep_levels;  // the levels of pools with an edge over 0.30 m (a pool is one level)
    for (int ty = 0; ty < levels.tiles; ++ty) {
        for (int tx = 0; tx < levels.tiles; ++tx) {
            if (levels.slot[static_cast<std::size_t>(ty) * static_cast<std::size_t>(levels.tiles) + static_cast<std::size_t>(tx)] < 0) {
                continue;
            }
            for (int ly = 0; ly < per; ++ly) {
                for (int lx = 0; lx < per; ++lx) {
                    const int x = tx * per + lx;
                    const int y = ty * per + ly;
                    if (!pool_at_vertex(x, y)) {
                        continue;
                    }
                    const std::int32_t W = level_at_vertex(x, y);
                    bool edge = false;
                    for (int dy = -1; dy <= 1 && !edge; ++dy) {
                        for (int dx = -1; dx <= 1 && !edge; ++dx) {
                            edge = level_at_vertex(x + dx, y + dy) != W;
                        }
                    }
                    bool by_outlet = false;
                    for (int dy = -1; dy <= 1 && !by_outlet; ++dy) {
                        for (int dx = -1; dx <= 1 && !by_outlet; ++dx) {
                            const auto key = static_cast<std::uint32_t>((y + dy) * grid.v + (x + dx));
                            by_outlet = std::binary_search(pool_outlets.begin(), pool_outlets.end(), key);
                        }
                    }
                    if (!edge || by_outlet) {
                        continue;
                    }
                    ++st.edge;
                    const float d = relief.map(static_cast<float>(W) / 1000.0f) - relief.map(static_cast<float>(carve_mm(vertex_mm(x, y), uncarved(x, y))) / 1000.0f);
                    st.over10 += d > 0.10f ? 1 : 0;
                    if (d > 0.30f) {
                        ++st.over30;
                        if (std::find(deep_levels.begin(), deep_levels.end(), W) == deep_levels.end()) {
                            deep_levels.push_back(W);
                        }
                    }
                    if (d > st.worst_m) {
                        st.worst_m = d;
                        st.worst_x = static_cast<float>(vertex_mm(x, y).x) / 1000.0f;
                        st.worst_z = static_cast<float>(vertex_mm(x, y).z) / 1000.0f;
                    }
                }
            }
        }
    }
    st.pools_over30 = static_cast<std::int64_t>(deep_levels.size());
    return st;
}

PoolRelevel pools_on_ground(std::vector<PoolPoint>& pool_v, int v, const PoolGround& g) {
    PoolRelevel rv;
    if (pool_v.empty() || v < 2 || !g.drawn) {
        return rv;
    }
    auto find = [&](int x, int y) -> std::ptrdiff_t {
        if (x < 0 || y < 0 || x >= v || y >= v) {
            return -1;
        }
        const auto key = static_cast<std::uint32_t>(y * v + x);
        const auto it = std::lower_bound(pool_v.begin(), pool_v.end(), key, [](const PoolPoint& pv, std::uint32_t kk) { return pv.vertex < kk; });
        return it != pool_v.end() && it->vertex == key ? it - pool_v.begin() : -1;
    };
    auto excluded = [&](int x, int y) { return g.excluded && g.excluded(x, y); };
    auto other = [&](int x, int y) -> std::optional<std::int64_t> { return g.other ? g.other(x, y) : std::nullopt; };
    std::vector<std::int32_t> comp(pool_v.size(), -1);
    std::vector<std::uint8_t> remove(pool_v.size(), 0);
    std::vector<PoolPoint> added;
    std::int32_t next = 0;
    auto xy = [v](std::uint32_t key) { return std::array<int, 2>{static_cast<int>(key % static_cast<std::uint32_t>(v)), static_cast<int>(key / static_cast<std::uint32_t>(v))}; };
    for (std::size_t c0 = 0; c0 < pool_v.size(); ++c0) {
        const auto p0 = xy(pool_v[c0].vertex);
        if (comp[c0] >= 0 || excluded(p0[0], p0[1])) {
            continue;
        }
        // The pool: 8-connected vertices of one level that are drawn as the
        // pool (not a lake's or a channel's).
        const std::int32_t W = pool_v[c0].level;
        std::vector<std::size_t> mem{c0};
        comp[c0] = next;
        for (std::size_t h = 0; h < mem.size(); ++h) {
            const auto p = xy(pool_v[mem[h]].vertex);
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    const std::ptrdiff_t nb = find(p[0] + dx, p[1] + dy);
                    if (nb >= 0 && comp[static_cast<std::size_t>(nb)] < 0 && pool_v[static_cast<std::size_t>(nb)].level == W && !excluded(p[0] + dx, p[1] + dy)) {
                        comp[static_cast<std::size_t>(nb)] = next;
                        mem.push_back(static_cast<std::size_t>(nb));
                    }
                }
            }
        }
        std::sort(mem.begin(), mem.end());
        ++next;
        std::int64_t low = W;
        bool drained = false;
        std::vector<std::uint32_t> shore;
        std::vector<std::size_t> make_outlet;
        for (const std::size_t c : mem) {
            if (pool_v[c].outlet) {
                continue;
            }
            const auto p = xy(pool_v[c].vertex);
            const std::int64_t gu = g.drawn(p[0], p[1]);
            if (g.drain) {
                if (const std::optional<std::int64_t> d = g.drain(p[0], p[1]); d && *d < low - POOL_DRAIN_TOL_MM) {
                    low = *d;
                    drained = true;
                }
            }
            if (gu >= W) {
                continue;  // the ground meets the level here: a shore
            }
            // Water over the ground at the pool's edge: it reaches as far as
            // the neighbour outside the pool lets it (its ground, or other
            // water there), or that neighbour is the shore; toward a stream
            // that leaves lower the vertex is an outlet.
            bool to_outflow = false;
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    const int nx = p[0] + dx;
                    const int ny = p[1] + dy;
                    if ((dx == 0 && dy == 0) || nx < 0 || ny < 0 || nx >= v || ny >= v) {
                        continue;
                    }
                    const std::ptrdiff_t nb = find(nx, ny);
                    if (nb >= 0 && comp[static_cast<std::size_t>(nb)] == comp[c]) {
                        continue;  // the pool itself or one of its outlets
                    }
                    const std::int64_t gn = g.drawn(nx, ny);
                    std::int64_t rim = gn;
                    if (nb >= 0 && pool_v[static_cast<std::size_t>(nb)].level != W) {
                        rim = std::max<std::int64_t>(rim, pool_v[static_cast<std::size_t>(nb)].level);  // another pool
                    }
                    if (const std::optional<std::int64_t> o = other(nx, ny)) {
                        rim = std::max(rim, *o);
                    }
                    if (g.stream && nb < 0) {
                        if (const std::optional<std::int64_t> st = g.stream(nx, ny)) {
                            if (*st < W && rim < W) {
                                to_outflow = true;  // the pool's own outflow: it leaves here
                                continue;
                            }
                            rim = std::max(rim, *st);
                        }
                    }
                    low = std::min(low, rim);
                    if (nb < 0 && gn >= W && !excluded(nx, ny)) {
                        shore.push_back(static_cast<std::uint32_t>(ny * v + nx));
                    }
                }
            }
            if (to_outflow) {
                make_outlet.push_back(c);
            }
        }
        const auto L = static_cast<std::int32_t>(std::min<std::int64_t>(low, W));
        for (const std::size_t c : make_outlet) {
            rv.outlets += pool_v[c].outlet ? 0 : 1;
            pool_v[c].outlet = true;
        }
        if (L < W) {
            ++rv.rimmed;
            rv.drop_mm = std::max<std::int64_t>(rv.drop_mm, W - L);
            rv.by_drain += drained ? 1 : 0;
            const std::int64_t dd = W - L;
            ++rv.drops[dd < 100 ? 0 : (dd < 300 ? 1 : (dd < 1000 ? 2 : 3))];
        }
        std::int64_t deepest = 0;
        for (const std::size_t c : mem) {
            const auto p = xy(pool_v[c].vertex);
            const std::int64_t gu = g.drawn(p[0], p[1]);
            pool_v[c].level = L;
            pool_v[c].outlet = pool_v[c].outlet && gu < L;
            if (!pool_v[c].outlet) {
                deepest = std::max<std::int64_t>(deepest, L - gu);
            }
        }
        if (deepest < POOL_MIN_DEPTH_MM) {
            ++rv.dried;  // too little water left: no pool
            for (const std::size_t c : mem) {
                remove[c] = 1;
            }
            continue;
        }
        for (const std::uint32_t key : shore) {
            const auto p = xy(key);
            if (g.drawn(p[0], p[1]) >= L) {
                added.push_back({key, L, false});
            }
        }
    }
    std::vector<PoolPoint> out;
    out.reserve(pool_v.size() + added.size());
    for (std::size_t c = 0; c < pool_v.size(); ++c) {
        if (remove[c] == 0) {
            out.push_back(pool_v[c]);
        }
    }
    // A shore vertex two pools add keeps the higher level (as r5's rings).
    std::sort(added.begin(), added.end(), [](const PoolPoint& x, const PoolPoint& y) { return x.vertex != y.vertex ? x.vertex < y.vertex : x.level > y.level; });
    for (std::size_t i = 0; i < added.size(); ++i) {
        if (i > 0 && added[i].vertex == added[i - 1].vertex) {
            continue;
        }
        out.push_back(added[i]);
        ++rv.shore;
    }
    std::sort(out.begin(), out.end(), [](const PoolPoint& x, const PoolPoint& y) { return x.vertex < y.vertex; });
    pool_v = std::move(out);
    return rv;
}

namespace {

struct LevelHit {
    std::optional<float> level;
    bool sea = false;
    float vis = 0.0f;  // r5: how much of the inland surface is drawn there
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
        // r5 (finding 4): a triangle that mixes a pool's level with another
        // level is not drawn, so it has no level.
        const int ci = fu >= fv ? i + 1 : i;
        const int cj = fu >= fv ? j : j + 1;
        const bool p00 = m.pool_at_vertex(i, j), p11 = m.pool_at_vertex(i + 1, j + 1), pc = m.pool_at_vertex(ci, cj);
        const bool mixed = (p00 || p11 || pc) && !(w00 == w11 && w11 == wc);
        if (w00 != NO_LEVEL && w11 != NO_LEVEL && wc != NO_LEVEL && !mixed) {
            const float o00 = m.pool_outlet_at_vertex(i, j) ? 0.0f : 1.0f;
            const float o11 = m.pool_outlet_at_vertex(i + 1, j + 1) ? 0.0f : 1.0f;
            const float oc = m.pool_outlet_at_vertex(ci, cj) ? 0.0f : 1.0f;
            out.vis = fu >= fv ? o00 + fu * (oc - o00) + fv * (o11 - oc) : o00 + fv * (oc - o00) + fu * (o11 - oc);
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
        out.vis = 1.0f;
    }
    return out;
}

}  // namespace

std::optional<float> WaterModel::water_level(const GroundField& field, float X, float Z) const {
    return level_query(*this, field, X, Z).level;
}

WaterModel::Cover WaterModel::water_cover(const GroundField& field, float X, float Z) const {
    const LevelHit h = level_query(*this, field, X, Z);
    return Cover{h.level, h.level ? h.vis : 0.0f};
}

namespace {

PieceHit hit_on(const Piece& p, int j, PointMm q);
std::int32_t successor(const RiverNet& net, const Piece& p);
std::int32_t main_piece(const RiverNet& net, std::size_t k);

using PoolVertex = PoolPoint;
using PoolVertices = std::vector<PoolVertex>;  // ascending vertex

// r3 C and D, after the levels and the index: the distance of each river cell
// to its mouth, the ribbons' never-rising levels, the pools and the cuts.
void stream_levels(WaterModel& m, const WaterBuild& b, PoolVertices& pool_out) {
    const RiverNet& net = m.net;
    const int n = m.n;
    const std::size_t cells = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    const std::size_t np = net.pieces.size();
    m.to_mouth_mm.assign(cells, -1);
    m.rl_first.assign(np + 1, 0);
    m.piece_cut.assign(np, 0);
    auto centre = [n](std::size_t k) {
        return cell_centre_mm(n, static_cast<int>(k % static_cast<std::size_t>(n)), static_cast<int>(k / static_cast<std::size_t>(n)));
    };
    auto node_out = [&](std::size_t k) {
        const PointMm C = centre(k);
        const PointMm Cd = centre(static_cast<std::size_t>(net.down[k]));
        return PointMm{(C.x + Cd.x) / 2, (C.z + Cd.z) / 2};
    };
    for (auto it = net.order.rbegin(); it != net.order.rend(); ++it) {
        const std::size_t k = *it;
        if (net.down[k] < 0) {
            continue;
        }
        const auto d = static_cast<std::size_t>(net.down[k]);
        if (net.down_water[k] == 3) {
            m.to_mouth_mm[k] = 0;
        } else if (net.down[d] >= 0 && m.to_mouth_mm[d] >= 0) {
            const PointMm a = node_out(k);
            const PointMm c = node_out(d);
            m.to_mouth_mm[k] = m.to_mouth_mm[d] + isqrt64(sq(c.x - a.x) + sq(c.z - a.z));
        }
    }
    if (np == 0 || !b.field || b.grid.v < 2) {
        return;
    }
    const int v = b.grid.v;
    const std::int64_t s = b.grid.s_mm;
    const std::int64_t o = b.grid.origin_mm;
    auto vh = [&](int x, int y) -> std::int64_t {
        x = std::clamp(x, 0, v - 1);
        y = std::clamp(y, 0, v - 1);
        return m.carve_mm(m.vertex_mm(x, y), b.field(x, y));
    };
    // The drawn triangulation (ground_drawn_on) on the carved world field.
    auto ground = [&](PointMm q) -> std::int64_t {
        const double fx = static_cast<double>(q.x - o) / static_cast<double>(s);
        const double fz = static_cast<double>(q.z - o) / static_cast<double>(s);
        const int i = std::clamp(static_cast<int>(std::floor(fx)), 0, v - 2);
        const int j = std::clamp(static_cast<int>(std::floor(fz)), 0, v - 2);
        const double fu = std::clamp(fx - i, 0.0, 1.0);
        const double fv = std::clamp(fz - j, 0.0, 1.0);
        const double h00 = static_cast<double>(vh(i, j));
        const double h10 = static_cast<double>(vh(i + 1, j));
        const double h01 = static_cast<double>(vh(i, j + 1));
        const double h11 = static_cast<double>(vh(i + 1, j + 1));
        const double h = fu >= fv ? h00 + fu * (h10 - h00) + fv * (h11 - h10) : h00 + fv * (h01 - h00) + fu * (h11 - h01);
        return static_cast<std::int64_t>(std::llround(h));
    };
    std::vector<std::vector<PointMm>> pts(np);
    std::vector<std::vector<std::int64_t>> g(np);
    std::vector<std::vector<float>> u(np);
    std::vector<std::vector<float>> along_(np);  // r6: metres along the path
    for (std::size_t pi = 0; pi < np; ++pi) {
        const Piece& p = net.pieces[pi];
        if (p.kind == PieceKind::channel) {
            continue;
        }
        int j = 0;
        for (const PointMm& q : ribbon_sections(p, b.grid)) {
            while (j < 3 && q == p.p[static_cast<std::size_t>(j + 1)]) {
                ++j;
            }
            if (p.kind == PieceKind::entry && j >= 2) {
                break;  // an entry's strip ends at P_2 (3.8 rule 5)
            }
            const PieceHit h = hit_on(p, j, q);
            pts[pi].push_back(q);
            g[pi].push_back(ground(q));
            u[pi].push_back(static_cast<float>(j) + static_cast<float>(static_cast<double>(h.a) / static_cast<double>(h.b)));
        }
        if (p.kind == PieceKind::entry) {
            pts[pi].push_back(p.p[2]);
            g[pi].push_back(ground(p.p[2]));
            u[pi].push_back(2.0f);
        }
    }
    // Never rising, downstream first.
    std::vector<std::vector<std::int64_t>> L(np);
    std::vector<std::optional<std::int64_t>> start(np);
    for (auto it = net.order.rbegin(); it != net.order.rend(); ++it) {
        const std::size_t k = *it;
        for (std::uint32_t pi = net.first[k]; pi < net.first[k + 1]; ++pi) {
            const Piece& p = net.pieces[pi];
            if (p.kind == PieceKind::channel || g[pi].empty()) {
                continue;
            }
            std::optional<std::int64_t> after;
            if (p.kind == PieceKind::ribbon) {
                const std::int32_t sp = successor(net, p);
                if (sp >= 0) {
                    after = start[static_cast<std::size_t>(sp)];
                }
            }
            L[pi] = never_rising(g[pi], after);
            start[pi] = L[pi].front();
        }
    }
    // Pools: each hollow deeper than POOL_MIN_DEPTH_MM floods at its level;
    // past the cap (or touching other water) it does not.
    // r5: per vertex its pool's level, whether it lies in the pool (its
    // ground under the level) and whether it is an outlet (in the ring round
    // the pool, its ground under the level: where the water leaves).
    struct PoolMark {
        std::int32_t level = 0;
        bool member = false;
    };
    std::unordered_map<std::uint32_t, PoolMark> pool_level;  // membership and level only
    auto blocked = [&](int x, int y) {
        if (b.field(x, y) < 0 || m.lake_of_vertex(x, y) >= 0) {
            return true;
        }
        const NearPiece near = m.nearest(m.vertex_mm(x, y), true, false);
        return near.piece >= 0 && near.hit.r <= near.half + s;
    };
    const int cap_v = static_cast<int>(POOL_CAP_MM / s);
    std::vector<std::vector<std::uint8_t>> cap(np);
    std::vector<std::vector<std::int64_t>> seed(np);
    // r11 (item 4): 1 where the seed's pool is drawn (kept); a shallow hollow
    // drained through a cut keeps its seed level but draws no pool.
    std::vector<std::vector<std::uint8_t>> kept(np);
    for (std::size_t pi = 0; pi < np; ++pi) {
        if (g[pi].empty()) {
            continue;
        }
        cap[pi].assign(g[pi].size(), 0);
        seed[pi].assign(g[pi].size(), NO_SEED);
        kept[pi].assign(g[pi].size(), 0);
        for (const Hollow& h : find_hollows(g[pi], L[pi], POOL_MIN_DEPTH_MM)) {
            const PointMm q = pts[pi][h.deepest];
            const int i0 = std::clamp(static_cast<int>(fdiv(q.x - o, s)), 0, v - 2);
            const int j0 = std::clamp(static_cast<int>(fdiv(q.z - o, s)), 0, v - 2);
            int sx = i0;
            int sy = j0;
            for (int c = 1; c < 4; ++c) {
                if (vh(i0 + (c & 1), j0 + (c >> 1)) < vh(sx, sy)) {
                    sx = i0 + (c & 1);
                    sy = j0 + (c >> 1);
                }
            }
            std::optional<std::int64_t> P;
            bool drawn = false;
            const auto known = pool_level.find(static_cast<std::uint32_t>(sy * v + sx));
            if (known != pool_level.end()) {
                P = known->second.level;  // this hollow's pool is flooded already (from another piece)
                drawn = true;
            } else {
                const Flood fl = flood_pool(v, vh, blocked, sx, sy, h.level, cap_v);
                if (fl.kind == Flood::Kind::capped && fl.level - fl.bottom > POOL_MIN_DEPTH_MM && !fl.vertices.empty()) {
                    ++m.hollows_capped_pool;
                    ++m.hollows_cut;
                }
                // r5 (finding 1): a pool between POOL_MIN_DEPTH_MM and
                // POOL_KEEP_MM deep is drained through a cut instead.
                const bool keep = fl.level - fl.bottom > POOL_KEEP_MM && !fl.vertices.empty();
                const bool middling = fl.level - fl.bottom > POOL_MIN_DEPTH_MM && !keep;
                if (middling) {
                    ++m.hollows_shallow;
                } else if (fl.kind == Flood::Kind::pool ||
                    (fl.kind == Flood::Kind::capped && fl.level - fl.bottom > POOL_MIN_DEPTH_MM && !fl.vertices.empty())) {
                    P = fl.level;
                    if (keep) {
                        drawn = true;
                        ++m.pools;
                        m.pool_vertices += static_cast<std::int64_t>(fl.vertices.size());
                        if (fl.level - fl.bottom > m.deepest_pool_mm) {
                            m.deepest_pool_mm = fl.level - fl.bottom;
                            m.deepest_pool = q;
                        }
                        m.deepest_flood_mm = std::max(m.deepest_flood_mm, fl.level - fl.bottom);
                        // The flooded vertices and the ring round them (under
                        // the ground that rises above the level: the shore).
                        // r5: a member keeps its own pool's level over any
                        // ring; two rings (or two members) take the higher.
                        const auto W = static_cast<std::int32_t>(fl.level);
                        for (const std::uint32_t c : fl.vertices) {
                            auto [itp, fresh] = pool_level.emplace(c, PoolMark{W, true});
                            if (!fresh && (!itp->second.member || itp->second.level < W)) {
                                itp->second = PoolMark{W, true};
                            }
                        }
                        for (const std::uint32_t c : fl.vertices) {
                            const int x = static_cast<int>(c % static_cast<std::uint32_t>(v));
                            const int y = static_cast<int>(c / static_cast<std::uint32_t>(v));
                            for (int dy = -1; dy <= 1; ++dy) {
                                for (int dx = -1; dx <= 1; ++dx) {
                                    const auto a = static_cast<std::uint32_t>((y + dy) * v + (x + dx));
                                    auto [itp, fresh] = pool_level.emplace(a, PoolMark{W, false});
                                    if (!fresh && !itp->second.member) {
                                        itp->second.level = std::max(itp->second.level, W);
                                    }
                                }
                            }
                        }
                    } else {
                        ++m.hollows_shallow;
                    }
                }
            }
            if (P) {
                for (std::size_t i = h.a; i < h.b; ++i) {
                    seed[pi][i] = std::min(*P, h.level);
                    kept[pi][i] = drawn ? 1 : 0;
                }
            } else {
                ++m.hollows_cut;
                for (std::size_t i = h.a; i < h.b; ++i) {
                    cap[pi][i] = 1;
                }
            }
        }
    }
    pool_out.clear();
    pool_out.reserve(pool_level.size());
    for (const auto& [c, mk] : pool_level) {
        // r5: bit 31 of the level marks an outlet: a ring vertex whose ground
        // lies under its pool's level.
        const int x = static_cast<int>(c % static_cast<std::uint32_t>(v));
        const int y = static_cast<int>(c / static_cast<std::uint32_t>(v));
        const bool outlet = !mk.member && vh(x, y) < mk.level;
        pool_out.push_back({c, mk.level, outlet});
    }
    std::sort(pool_out.begin(), pool_out.end(), [](const PoolVertex& x, const PoolVertex& y) { return x.vertex < y.vertex; });
    // Levels through the hollows, upstream first (a drained level carried down the net).
    std::vector<std::optional<std::int64_t>> carry(cells);
    std::vector<std::vector<std::int64_t>> level(np);
    std::vector<std::vector<std::uint8_t>> cut(np);
    for (const std::uint32_t k : net.order) {
        for (std::uint32_t pi = net.first[k]; pi < net.first[k + 1]; ++pi) {
            const Piece& p = net.pieces[pi];
            if (g[pi].empty()) {
                continue;
            }
            const std::optional<std::int64_t> in = p.in == InKind::river ? carry[static_cast<std::size_t>(p.from)] : std::nullopt;
            const std::optional<std::int64_t> out = drain_path(g[pi], L[pi], cap[pi], seed[pi], in, level[pi], cut[pi]);
            if (out) {
                carry[k] = carry[k] ? std::min(*carry[k], *out) : *out;
            }
        }
    }
    // A stream that flows into a channel is never drained below the
    // channel's level where it joins (F, carried up the ribbons from the
    // join, downstream first): level = max(level, min(L, F)).
    std::vector<std::optional<std::int64_t>> floor_of(np);
    for (auto it = net.order.rbegin(); it != net.order.rend(); ++it) {
        const std::size_t k = *it;
        for (std::uint32_t pi = net.first[k]; pi < net.first[k + 1]; ++pi) {
            const Piece& p = net.pieces[pi];
            if (g[pi].empty()) {
                continue;
            }
            if (p.kind == PieceKind::entry) {
                floor_of[pi] = p.s_in;
            } else {
                const std::int32_t sp = successor(net, p);
                if (sp >= 0) {
                    const Piece& q = net.pieces[static_cast<std::size_t>(sp)];
                    floor_of[pi] = q.kind == PieceKind::channel ? std::optional<std::int64_t>(q.s_in) : floor_of[static_cast<std::size_t>(sp)];
                }
            }
            if (floor_of[pi]) {
                for (std::size_t i = 0; i < level[pi].size(); ++i) {
                    level[pi][i] = std::max(level[pi][i], std::min(L[pi][i], *floor_of[pi]));
                    cut[pi][i] = g[pi][i] > level[pi][i] ? 1 : 0;
                }
            }
        }
    }
    // r6 (rapids and rocks, 6.1): the white share of every section, from the
    // fall of the drawn water line (the never-rising level, relief applied)
    // over at least WHITE_RUN_M of path, smoothed 1, 2, 1 twice, then the
    // decay below a rapid carried down the net (upstream first).
    std::vector<std::vector<float>> white(np);
    for (std::size_t pi = 0; pi < np; ++pi) {
        const std::size_t ns = level[pi].size();
        if (ns == 0) {
            continue;
        }
        std::vector<float> d(ns, 0.0f);
        for (std::size_t i = 1; i < ns; ++i) {
            d[i] = d[i - 1] + static_cast<float>(std::sqrt(static_cast<double>(sq(pts[pi][i].x - pts[pi][i - 1].x) + sq(pts[pi][i].z - pts[pi][i - 1].z)))) / 1000.0f;
        }
        auto W = [&](std::size_t i) { return m.relief.map(static_cast<float>(level[pi][i]) / 1000.0f); };
        std::vector<float>& q = white[pi];
        q.assign(ns, 0.0f);
        for (std::size_t i = 0; i < ns; ++i) {
            std::size_t e = i;
            while (e + 1 < ns && d[e] - d[i] < WHITE_RUN_M) {
                ++e;
            }
            std::size_t a = i;
            while (a > 0 && d[e] - d[a] < WHITE_RUN_M) {
                --a;
            }
            const float run = d[e] - d[a];
            q[i] = white_share_ribbon(run > 0.01f ? std::max(0.0f, (W(a) - W(e)) / run) : 0.0f);
        }
        white_smooth(q);
        along_[pi] = std::move(d);
    }
    {
        std::vector<float> carry_cell(cells, -1.0f);
        for (const std::uint32_t k : net.order) {
            const std::int32_t mp = main_piece(net, k);
            for (std::uint32_t pi = net.first[k]; pi < net.first[k + 1]; ++pi) {
                if (white[pi].empty()) {
                    continue;
                }
                const Piece& p = net.pieces[pi];
                const float in_c = p.in == InKind::river && p.from >= 0 ? carry_cell[static_cast<std::size_t>(p.from)] : -1.0f;
                const float c = white_decay(white[pi], along_[pi], in_c);
                if (static_cast<std::int32_t>(pi) == mp) {
                    carry_cell[k] = c;
                }
            }
        }
    }
    // r10 (headset feedback 6, item 1): q carried upstream (into a pool
    // above its outlet), downstream first, from the successor's first section.
    std::vector<std::vector<float>> white_up(np);
    {
        std::vector<std::optional<float>> up_start(np);
        for (auto it = net.order.rbegin(); it != net.order.rend(); ++it) {
            const std::size_t k = *it;
            for (std::uint32_t pi = net.first[k]; pi < net.first[k + 1]; ++pi) {
                const std::size_t ns = white[pi].size();
                if (ns == 0) {
                    continue;
                }
                std::vector<float>& wu = white_up[pi];
                wu = white[pi];
                float up_in = -1.0f;
                const Piece& p = net.pieces[pi];
                if (p.kind == PieceKind::ribbon) {
                    const std::int32_t sp = successor(net, p);
                    if (sp >= 0 && up_start[static_cast<std::size_t>(sp)]) {
                        up_in = *up_start[static_cast<std::size_t>(sp)];
                    }
                }
                wu[ns - 1] = std::max(wu[ns - 1], up_in);
                for (std::size_t i = ns - 1; i-- > 0;) {
                    const float dd = along_[pi].size() == ns ? along_[pi][i + 1] - along_[pi][i] : 0.0f;
                    wu[i] = std::max(wu[i], wu[i + 1] - SHEET_UP_DECAY_PER_M * dd);
                }
                up_start[pi] = wu[0];
            }
        }
    }
    // r10 (items 2 and 3): a slow stream 1 m or wider lies sunk in its bed:
    // its surface SINK_FREEBOARD_M under the lower of its level and its
    // banks, blended by 1 - drape_weight(q). Not in a drawn pool's hollow, nor
    // where the ground stands far over the level; computed for
    // every piece before any is marked, so no piece's bed reads another's.
    std::vector<std::vector<float>> sink(np);
    std::vector<std::vector<std::int32_t>> sink_mm(np);
    {
        const float kr = m.relief.identity() ? 1.0f : m.relief.k;
        const std::vector<std::vector<std::uint8_t>> cut_pre = b.bed_r21 ? cut : std::vector<std::vector<std::uint8_t>>{};
        for (std::size_t pi = 0; pi < np; ++pi) {
            const Piece& p = net.pieces[pi];
            const std::size_t ns = level[pi].size();
            sink[pi].assign(ns, 0.0f);
            sink_mm[pi].assign(ns, 0);
            if (p.kind != PieceKind::ribbon || ribbon_band(p) < 1 || ns < 2) {
                continue;
            }
            // Not into other water: a stream whose successor is no ribbon
            // (an entry, a channel, a lake or the sea) rises out of its bed
            // over its last SINK_END_M, so it meets that water at its level.
            const std::int32_t sp = successor(net, p);
            const bool open_end = p.fade_out || sp < 0 || net.pieces[static_cast<std::size_t>(sp)].kind != PieceKind::ribbon;
            // r14 (item 1): nor into a drawn pool: it rises out of its bed
            // over SINK_END_M before the pool's first section, so it meets
            // the pool at the pool's level (a sunk surface under a pool read
            // as a pool perched over the stream that feeds it).
            std::vector<float> to_pool(ns, 1e9f);
            if (along_[pi].size() == ns) {
                float next = 1e9f;
                if (sp >= 0 && !kept[static_cast<std::size_t>(sp)].empty() && kept[static_cast<std::size_t>(sp)].front() != 0) {
                    next = along_[pi][ns - 1];
                }
                for (std::size_t i = ns; i-- > 0;) {
                    if (kept[pi][i] != 0) {
                        next = along_[pi][i];
                    }
                    to_pool[i] = next - along_[pi][i];
                }
            }
            // r21: the drawn fall per metre over BED_FALL_RUN_M of path (the
            // level's, as the white share's), for the wide bed's weight.
            std::vector<float> fall(ns, 0.0f);
            if (b.bed_r21 && along_[pi].size() == ns) {
                const std::vector<float>& d = along_[pi];
                auto W = [&](std::size_t i) { return m.relief.map(static_cast<float>(level[pi][i]) / 1000.0f); };
                for (std::size_t i = 0; i < ns; ++i) {
                    std::size_t e = i;
                    while (e + 1 < ns && d[e + 1] - d[i] <= 0.5f * BED_FALL_RUN_M) {
                        ++e;
                    }
                    std::size_t a = i;
                    while (a > 0 && d[i] - d[a - 1] <= 0.5f * BED_FALL_RUN_M) {
                        --a;
                    }
                    const float run = d[e] - d[a];
                    fall[i] = run > 0.5f ? std::max(0.0f, (W(a) - W(e)) / run) : 0.0f;
                }
            }
            for (std::size_t i = 0; i < ns; ++i) {
                if (kept[pi][i] != 0 || g[pi][i] - level[pi][i] > CUT_MAX_MM / 2) {
                    continue;
                }
                const std::int64_t wsec = width_at(p, piece_hit(p, pts[pi][i]));
                // r21: a strip WIDE_BED_MM or wider lies in a carved bed
                // whatever its q, shallower with the fall.
                const float wide = b.bed_r21 ? wide_bed_weight(wsec, fall[i]) : 0.0f;
                if (white[pi][i] >= DRAPE_FULL_Q && !(wide > 0.0f)) {
                    continue;
                }
                float sg = std::max(white[pi][i] < DRAPE_FULL_Q ? 1.0f - drape_weight(white[pi][i]) : 0.0f, wide);
                if (open_end && along_[pi].size() == ns) {
                    sg *= std::clamp((along_[pi][ns - 1] - along_[pi][i]) / SINK_END_M, 0.0f, 1.0f);
                }
                sg *= std::clamp(to_pool[i] / SINK_END_M, 0.0f, 1.0f);
                if (!(sg > 0.0f)) {
                    continue;
                }
                const PointMm q = pts[pi][i];
                const PointMm qa = pts[pi][i > 0 ? i - 1 : i];
                const PointMm qb = pts[pi][i + 1 < ns ? i + 1 : i];
                const auto tn = unit(qb.x - qa.x, qb.z - qa.z);
                const std::int64_t w = wsec;
                const double d = static_cast<double>(w / 2 + SINK_BANK_MM);
                const PointMm b1{q.x + static_cast<std::int64_t>(std::llround(static_cast<double>(tn[1]) * d)),
                                 q.z - static_cast<std::int64_t>(std::llround(static_cast<double>(tn[0]) * d))};
                const PointMm b2{q.x - static_cast<std::int64_t>(std::llround(static_cast<double>(tn[1]) * d)),
                                 q.z + static_cast<std::int64_t>(std::llround(static_cast<double>(tn[0]) * d))};
                const std::int64_t bank = std::min(ground(b1), ground(b2));
                const auto depth_w = static_cast<std::int64_t>(std::lround(ribbon_depth_m(w) / kr * 1000.0f));
                const auto free_w = static_cast<std::int64_t>(std::lround(SINK_FREEBOARD_M / kr * 1000.0f));
                const std::int64_t S = std::min(level[pi][i], bank) - free_w;
                const std::int64_t plain = level[pi][i] + depth_w;
                if (S >= plain) {
                    continue;
                }
                const std::int64_t surf = plain - static_cast<std::int64_t>(std::lround(sg * static_cast<float>(plain - S)));
                sink_mm[pi][i] = static_cast<std::int32_t>(plain - surf);
                sink[pi][i] = sg;
                cut[pi][i] = 3;
            }
        }
        // r21: a bed never ends in a step where a stream runs on into a
        // ribbon that is not sunk as deep (a white cascade below a wide
        // reach): the sink weight comes down to the successor's first one
        // over the last SINK_END_M, so the carved bed and the sunk sheet run
        // out along the path instead of ending in a wall across it.
        if (b.bed_r21) {
            for (std::size_t pi = 0; pi < np; ++pi) {
                const Piece& p = net.pieces[pi];
                const std::size_t ns = level[pi].size();
                const std::int32_t sp = successor(net, p);
                if (p.kind != PieceKind::ribbon || ns < 2 || along_[pi].size() != ns || sp < 0 ||
                    net.pieces[static_cast<std::size_t>(sp)].kind != PieceKind::ribbon || sink[static_cast<std::size_t>(sp)].empty()) {
                    continue;
                }
                const float s0 = sink[static_cast<std::size_t>(sp)].front();
                for (std::size_t i = 0; i < ns; ++i) {
                    const float lim = s0 + (along_[pi][ns - 1] - along_[pi][i]) / SINK_END_M;
                    const float sg = sink[pi][i];
                    if (!(sg > lim)) {
                        continue;
                    }
                    const float k = std::max(lim, 0.0f) / sg;
                    sink_mm[pi][i] = static_cast<std::int32_t>(std::lround(k * static_cast<float>(sink_mm[pi][i])));
                    sink[pi][i] = std::max(lim, 0.0f);
                    if (!(sink[pi][i] > 0.0f) || sink_mm[pi][i] == 0) {
                        sink[pi][i] = 0.0f;
                        sink_mm[pi][i] = 0;
                        cut[pi][i] = cut_pre[pi][i];
                    }
                }
            }
            for (std::size_t pi = 0; pi < np; ++pi) {
                for (std::size_t i = 0; i < sink[pi].size(); ++i) {
                    if (sink[pi][i] > 0.0f && white[pi][i] >= DRAPE_FULL_Q) {
                        ++m.wide_beds;
                        m.wide_beds_shallow += sink[pi][i] < 0.999f ? 1 : 0;
                    }
                }
            }
        }
        // r11 (headset feedback 7, item 4): a sunk surface never rises
        // downstream. The never-rising surface (stream_surfaces) is a running
        // maximum from the mouth up, so a sunk reach above a reach that was
        // not sunk (its ground over the level) was lifted back to the lower
        // reach's plain surface and stood over its own lowered banks: a hump,
        // with a straight line where the two pieces met. Instead the sunk
        // surface runs on downstream (upstream first) and lowers each
        // later section to it, its bed carved, until the section's own
        // surface is lower anyway, or white water, a pool's hollow or a piece
        // that is no ribbon ends the run.
        std::vector<std::optional<std::pair<std::int64_t, float>>> inbound(np);
        for (const std::uint32_t k : net.order) {
            for (std::uint32_t pi = net.first[k]; pi < net.first[k + 1]; ++pi) {
                const Piece& p = net.pieces[pi];
                const std::size_t ns = level[pi].size();
                if (p.kind != PieceKind::ribbon || ribbon_band(p) < 1 || ns < 2 || pts[pi].size() != ns) {
                    continue;
                }
                std::optional<std::pair<std::int64_t, float>> run = inbound[pi];
                const std::int32_t sp = successor(net, p);
                const bool into_ribbon = sp >= 0 && net.pieces[static_cast<std::size_t>(sp)].kind == PieceKind::ribbon;
                for (std::size_t i = 0; i < ns; ++i) {
                    // The last section of a piece that ends in a channel or a
                    // lake keeps its own level (T123: it meets the channel).
                    const std::int64_t w = width_at(p, piece_hit(p, pts[pi][i]));
                    // r21: a wide white section takes part (its bed is carved whatever its q).
                    const bool wide_white = b.bed_r21 && w > WIDE_BED_FROM_MM && sink[pi][i] > 0.0f;
                    if (kept[pi][i] != 0 || (white[pi][i] >= DRAPE_FULL_Q && !wide_white) || (!into_ribbon && i + 1 == ns)) {
                        run.reset();
                        continue;
                    }
                    const auto depth_w = static_cast<std::int64_t>(std::lround(ribbon_depth_m(w) / kr * 1000.0f));
                    const std::int64_t plain = level[pi][i] + depth_w;
                    const std::int64_t own = plain - sink_mm[pi][i];
                    if (run && run->first < own) {
                        sink_mm[pi][i] = static_cast<std::int32_t>(plain - run->first);
                        sink[pi][i] = std::max(sink[pi][i], run->second);
                        cut[pi][i] = 3;
                        ++m.sink_carried;
                    } else if (sink[pi][i] > 0.0f) {
                        run = std::make_pair(own, sink[pi][i]);
                    } else {
                        run.reset();
                    }
                }
                if (run && into_ribbon) {
                    auto& in = inbound[static_cast<std::size_t>(sp)];
                    if (!in || run->first < in->first) {
                        in = run;
                    }
                }
            }
        }
    }
    for (std::size_t pi = 0; pi < np; ++pi) {
        m.rl_first[pi] = static_cast<std::uint32_t>(m.rl_level.size());
        // r5 (finding 1): a stream 1 m or wider has its bed cut to its level
        // less RIBBON_CUT_BED_MM out to hw + s (sides 1:CUT_SIDE_RUN, at most
        // CUT_MAX_MM): its surface then lies over the ground across its whole
        // width and ends at its soft edge, not where a level plane meets the
        // 4 m ground triangles (zigzag edges and pinched necks on a slope).
        // r6 (6.2): not under a draped section (q >= 0.5): it lies on its
        // ground; only the cut of r3 C, where the ground rises above the
        // never-rising level, stays, so the stream still never rises.
        const bool bed = net.pieces[pi].kind == PieceKind::ribbon && ribbon_band(net.pieces[pi]) >= 1;
        if (bed) {
            for (std::size_t i = 0; i < level[pi].size(); ++i) {
                if (g[pi][i] - level[pi][i] <= CUT_MAX_MM && cut[pi][i] == 0 && white[pi][i] < DRAPE_FULL_Q) {
                    cut[pi][i] = 2;
                }
            }
        }
        for (std::size_t i = 0; i < level[pi].size(); ++i) {
            m.rl_level.push_back(static_cast<std::int32_t>(level[pi][i]));
            m.rl_u.push_back(u[pi][i]);
            m.rl_cut.push_back(cut[pi][i]);
            m.rl_white.push_back(white[pi][i]);
            m.rl_sink.push_back(i < sink[pi].size() ? sink[pi][i] : 0.0f);
            m.rl_sink_mm.push_back(i < sink_mm[pi].size() ? sink_mm[pi][i] : 0);
            m.rl_white_up.push_back(i < white_up[pi].size() ? white_up[pi][i] : white[pi][i]);
            m.rl_pool.push_back(i < kept[pi].size() ? kept[pi][i] : 0);
            if (white[pi][i] >= DRAPE_FULL_Q) {
                ++m.drape_sections;
                m.drape_cut += cut[pi][i] != 0 ? 1 : 0;
            }
            if (cut[pi][i] != 0) {
                m.piece_cut[pi] = 1;
                m.cut_depth_max_mm = std::max(m.cut_depth_max_mm, g[pi][i] - level[pi][i]);
                if (g[pi][i] - level[pi][i] > CUT_MAX_MM + RIBBON_CUT_BED_MM) {
                    ++m.dry_sections;  // r4: the cut stops at CUT_MAX_MM; the strip is not drawn there
                }
            }
        }
    }
    m.rl_first[np] = static_cast<std::uint32_t>(m.rl_level.size());
    // r14 (headset feedback 10, item 3): the mud weight. Its raw value is the
    // sink weight of a stained or muddy ribbon (0 elsewhere), which switched
    // at a piece's end (the ground kind is per cell): a dead-straight line
    // between muddy and clear water. Smoothed by an exponential filter
    // along the stream from the source down (into the successor) and from the
    // mouth up, the two averaged.
    {
        const std::size_t total = m.rl_level.size();
        std::vector<float> raw(total, 0.0f);
        for (std::size_t pi = 0; pi < np; ++pi) {
            const Piece& p = net.pieces[pi];
            const SurfaceKind sk = p.kind == PieceKind::ribbon ? ribbon_surface_kind(p) : SurfaceKind::ribbon;
            const float ind = sk == SurfaceKind::stained_ribbon || sk == SurfaceKind::muddy_ribbon ? 1.0f : 0.0f;
            for (std::size_t i = m.rl_first[pi]; i < m.rl_first[pi + 1]; ++i) {
                // Foam hides mud: the white share's fade is part of the weight.
                raw[i] = ind * m.rl_sink[i] * (1.0f - smoothstep01(0.05f, 0.25f, m.rl_white[i]));
            }
        }
        auto step = [&](std::size_t pi, std::size_t i0, std::size_t i1) {
            const std::vector<float>& d = along_[pi];
            if (d.size() != m.rl_first[pi + 1] - m.rl_first[pi]) {
                return 1.0f;
            }
            const float dd = std::fabs(d[i1] - d[i0]);
            return 1.0f - std::exp(-dd / MUD_SMOOTH_M);
        };
        std::vector<float> fw(total, 0.0f);
        std::vector<float> bw(total, 0.0f);
        std::vector<std::optional<float>> endf(np);
        for (const std::uint32_t k : net.order) {
            for (std::uint32_t pi = net.first[k]; pi < net.first[k + 1]; ++pi) {
                const Piece& p = net.pieces[pi];
                const std::size_t a = m.rl_first[pi];
                const std::size_t e = m.rl_first[pi + 1];
                if (a == e) {
                    continue;
                }
                std::optional<float> c;
                if (p.in == InKind::river && p.from >= 0) {
                    const std::int32_t up = main_piece(net, static_cast<std::size_t>(p.from));
                    if (up >= 0) {
                        c = endf[static_cast<std::size_t>(up)];
                    }
                }
                float acc = c ? *c : raw[a];
                for (std::size_t i = a; i < e; ++i) {
                    if (i > a) {
                        acc += (raw[i] - acc) * step(pi, i - a - 1, i - a);
                    }
                    fw[i] = acc;
                }
                endf[pi] = acc;
            }
        }
        std::vector<std::optional<float>> startb(np);
        for (auto it = net.order.rbegin(); it != net.order.rend(); ++it) {
            const std::size_t k = *it;
            for (std::uint32_t pi = net.first[k]; pi < net.first[k + 1]; ++pi) {
                const Piece& p = net.pieces[pi];
                const std::size_t a = m.rl_first[pi];
                const std::size_t e = m.rl_first[pi + 1];
                if (a == e) {
                    continue;
                }
                std::optional<float> c;
                if (p.kind == PieceKind::ribbon) {
                    const std::int32_t sp = successor(net, p);
                    if (sp >= 0) {
                        c = startb[static_cast<std::size_t>(sp)];
                    }
                }
                float acc = c ? *c : raw[e - 1];
                for (std::size_t i = e; i-- > a;) {
                    if (i + 1 < e) {
                        acc += (raw[i] - acc) * step(pi, i - a + 1, i - a);
                    }
                    bw[i] = acc;
                }
                startb[pi] = acc;
            }
        }
        m.rl_mud.assign(total, 0.0f);
        for (std::size_t i = 0; i < total; ++i) {
            m.rl_mud[i] = std::clamp(0.5f * (fw[i] + bw[i]), 0.0f, 1.0f);
        }
    }
}

// r6 (headset feedback 4, B and D): the drawn surface along every ribbon,
// from the drawn ground after every cut (the ribbons' own included): the
// level or the ground, whichever is higher, plus the stream's depth, as a
// running maximum from downstream (into the successor's first section; a
// tributary into its main strip at P_2), so it never rises downstream and
// never lies under the ground. Before, a section whose ground stood more than
// 0.10 m over its level (a cut that stopped, or a level drained down to a pool
// below while the 4 m triangles between the cut vertices stayed higher) was
// not drawn (a dry gap), and one less high lifted the water over the ground
// (a rise).
void hold_surfaces(WaterModel& m, const WaterBuild& b, PoolVertices& pool_v);

void stream_surfaces(WaterModel& m, const WaterBuild& b, PoolVertices& pool_v) {
    const RiverNet& net = m.net;
    const std::size_t np = net.pieces.size();
    m.rl_surf.assign(m.rl_level.size(), 0.0f);
    m.rl_capped.assign(m.rl_level.size(), 0);
    m.rl_canyon_mm.assign(m.rl_level.size(), NO_LEVEL);
    m.piece_canyon.assign(np, 0);
    if (np == 0 || !b.field || b.grid.v < 2 || m.rl_first.size() != np + 1) {
        return;
    }
    const int v = b.grid.v;
    const std::int64_t s = b.grid.s_mm;
    const std::int64_t o = b.grid.origin_mm;
    auto vh = [&](int x, int y) -> std::int64_t {
        x = std::clamp(x, 0, v - 1);
        y = std::clamp(y, 0, v - 1);
        return m.carve_mm(m.vertex_mm(x, y), b.field(x, y));
    };
    auto ground_m = [&](PointMm q) -> float {
        const double fx = static_cast<double>(q.x - o) / static_cast<double>(s);
        const double fz = static_cast<double>(q.z - o) / static_cast<double>(s);
        const int i = std::clamp(static_cast<int>(std::floor(fx)), 0, v - 2);
        const int j = std::clamp(static_cast<int>(std::floor(fz)), 0, v - 2);
        const double fu = std::clamp(fx - i, 0.0, 1.0);
        const double fv = std::clamp(fz - j, 0.0, 1.0);
        const float h00 = m.relief.map(static_cast<float>(vh(i, j)) / 1000.0f);
        const float h10 = m.relief.map(static_cast<float>(vh(i + 1, j)) / 1000.0f);
        const float h01 = m.relief.map(static_cast<float>(vh(i, j + 1)) / 1000.0f);
        const float h11 = m.relief.map(static_cast<float>(vh(i + 1, j + 1)) / 1000.0f);
        const auto u = static_cast<float>(fu);
        const auto w = static_cast<float>(fv);
        return u >= w ? h00 + u * (h10 - h00) + w * (h11 - h10) : h00 + w * (h01 - h00) + u * (h11 - h01);
    };
    std::vector<std::optional<float>> start(np);
    auto surface_at = [&](std::size_t pi, float u) -> std::optional<float> {
        const std::size_t a = m.rl_first[pi];
        const std::size_t e = m.rl_first[pi + 1];
        if (a == e) {
            return std::nullopt;
        }
        std::size_t i = a;
        while (i + 1 < e && m.rl_u[i + 1] <= u) {
            ++i;
        }
        if (i + 1 >= e || m.rl_u[i + 1] <= m.rl_u[i]) {
            return m.rl_surf[i];
        }
        const float f = std::clamp((u - m.rl_u[i]) / (m.rl_u[i + 1] - m.rl_u[i]), 0.0f, 1.0f);
        return m.rl_surf[i] + f * (m.rl_surf[i + 1] - m.rl_surf[i]);
    };
    for (auto it = net.order.rbegin(); it != net.order.rend(); ++it) {
        const std::size_t k = *it;
        const std::int32_t mp = main_piece(net, k);
        // The main piece of the cell first: a tributary ends on it at P_2.
        std::vector<std::uint32_t> order;
        if (mp >= 0) {
            order.push_back(static_cast<std::uint32_t>(mp));
        }
        for (std::uint32_t pi = net.first[k]; pi < net.first[k + 1]; ++pi) {
            if (static_cast<std::int32_t>(pi) != mp) {
                order.push_back(pi);
            }
        }
        for (const std::uint32_t pi : order) {
            const Piece& p = net.pieces[pi];
            const std::size_t a = m.rl_first[pi];
            const std::size_t e = m.rl_first[pi + 1];
            if (p.kind == PieceKind::channel || a == e) {
                continue;
            }
            // The section points, as stream_levels laid them out.
            std::vector<std::pair<PointMm, PieceHit>> pts;
            int j = 0;
            for (const PointMm& q : ribbon_sections(p, b.grid)) {
                while (j < 3 && q == p.p[static_cast<std::size_t>(j + 1)]) {
                    ++j;
                }
                if (p.kind == PieceKind::entry && j >= 2) {
                    break;
                }
                pts.emplace_back(q, hit_on(p, j, q));
            }
            if (p.kind == PieceKind::entry) {
                pts.emplace_back(p.p[2], hit_on(p, 2, p.p[2]));
            }
            if (pts.size() != e - a) {
                continue;  // (never: the same layout as stream_levels)
            }
            const bool tributary = p.kind == PieceKind::ribbon && mp != static_cast<std::int32_t>(pi);
            // r13: the height a slow section's surface may stand at and still
            // meet a bank on both sides within its soft edge's reach (as
            // ribbon_across searches it): the lower side's highest ground.
            auto bank_cap = [&](std::size_t si, std::int64_t w, const PieceHit& h) -> float {
                const PointMm q = pts[si].first;
                const PointMm qa = pts[si > 0 ? si - 1 : si].first;
                const PointMm qb = pts[si + 1 < pts.size() ? si + 1 : si].first;
                const auto tn = unit(qb.x - qa.x, qb.z - qa.z);
                const float hwm = static_cast<float>(w / 2) / 1000.0f;
                const float depth = ribbon_depth_m(w);
                float reach = std::clamp(RIBBON_EDGE_RUN * depth, static_cast<float>(RIBBON_EDGE_MM) / 1000.0f, static_cast<float>(RIBBON_REACH_MM) / 1000.0f);
                const WaterModel::SunkBed sb = m.sunk_bed(static_cast<std::uint32_t>(pi), h);
                if (sb.sigma > 0.0f) {
                    const float kr = m.relief.identity() ? 1.0f : m.relief.k;
                    const float up_mm = static_cast<float>(sb.surf_mm - sb.bed_mm) + SINK_FREEBOARD_M / kr * 1000.0f;
                    reach = std::max(reach, (static_cast<float>(sb.floor_mm - w / 2) + sb.run * up_mm) / 1000.0f + 0.5f);
                }
                float cap = std::numeric_limits<float>::max();
                for (const float sg : {1.0f, -1.0f}) {
                    float hi = std::numeric_limits<float>::lowest();
                    for (int st = 1; st <= RIBBON_EDGE_STEPS; ++st) {
                        const double od = static_cast<double>(sg * (hwm + reach * static_cast<float>(st) / static_cast<float>(RIBBON_EDGE_STEPS))) * 1000.0;
                        const PointMm pe{q.x + static_cast<std::int64_t>(std::llround(static_cast<double>(tn[1]) * od)),
                                         q.z - static_cast<std::int64_t>(std::llround(static_cast<double>(tn[0]) * od))};
                        hi = std::max(hi, ground_m(pe));
                    }
                    cap = std::min(cap, hi);
                }
                return cap;
            };
            std::optional<float> run;
            if (tributary && mp >= 0) {
                run = surface_at(static_cast<std::size_t>(mp), 2.0f);
            } else if (p.kind == PieceKind::ribbon) {
                const std::int32_t sp = successor(net, p);
                if (sp >= 0) {
                    run = start[static_cast<std::size_t>(sp)];
                }
            }
            for (std::size_t i = pts.size(); i-- > 0;) {
                const PieceHit& h = pts[i].second;
                const float u = static_cast<float>(h.j) + static_cast<float>(static_cast<double>(h.a) / static_cast<double>(h.b));
                const std::int64_t w = tributary ? p.w_in : width_at(p, h);
                // r6 (6.2): a draped section lies on its ground + DRAPE_LIFT_M
                // (blended from q 0.2 to 0.5); the running maximum below
                // still keeps the line from rising.
                const float gm = ground_m(pts[i].first);
                // r10: a sunk stream's surface lies rl_sink_mm under its level.
                const std::int32_t sunk = a + i < m.rl_sink_mm.size() ? m.rl_sink_mm[a + i] : 0;
                const float level_form = std::max(m.relief.map(static_cast<float>(m.rl_level[a + i] - sunk) / 1000.0f), gm) + ribbon_depth_m(w);
                // r21: a sunk white section lies level on its sunk surface.
                const float sgi = a + i < m.rl_sink.size() ? m.rl_sink[a + i] : 0.0f;
                const float wd = a + i < m.rl_white.size() ? (m.bed_r21 ? drape_form(m.rl_white[a + i], sgi) : drape_weight(m.rl_white[a + i])) : 0.0f;
                float val = level_form + wd * (gm + DRAPE_LIFT_M - level_form);
                // r13: a clear section whose own surface stands over its banks
                // (its level above ground that a neighbour's bed or a cross
                // slope left lower: a tributary's end in the main stream's
                // sunk bed stood 0.4 m over it) is lowered to its lower bank,
                // never under the water below it nor under its own ground +
                // depth (ribbon_across's floor).
                if (p.kind == PieceKind::ribbon && sunk == 0 && wd <= 0.0f && val > gm + ribbon_depth_m(w) + 0.05f && !(tributary && u > 2.0f + 1e-4f)) {
                    const float cap = bank_cap(i, w, h);
                    if (val > cap) {
                        const float lowered = std::max({cap, gm + ribbon_depth_m(w), run ? *run : cap});
                        if (lowered < val) {
                            val = lowered;
                            ++m.surf_lowered;
                        }
                    }
                }
                if (tributary && u > 2.0f + 1e-4f) {
                    m.rl_surf[a + i] = val;  // past P_2 a tributary is not drawn
                    continue;
                }
                // r13 (headset feedback 9): a slow section is never lifted
                // over its banks. The running maximum carried a higher surface
                // from downstream (a pool perched on a ridge, a reach whose
                // ground stands over the level) up a reach whose banks are
                // lower, and the strip hung over its bed as a ridge whose soft
                // edges ran down to the ground on both sides (2.6 m at Paul's
                // shot, X -3696 Z -2512). The lift stops where either bank
                // (the highest ground within the soft edge's reach) is lower;
                // the section keeps its own surface and the run starts again
                // from it. Any width: a trickle hung 0.65 m over flat ground
                // the same way. r14: the sections below are then held at or
                // under it, canyons cut where the ground stands over them
                // (hold_surfaces): no sill.
                if (run && *run > val + 0.01f && p.kind == PieceKind::ribbon && a + i < m.rl_white.size() && (m.rl_white[a + i] < DRAPE_FULL_Q || (m.bed_r21 && sgi > 0.0f))) {
                    const float cap = bank_cap(i, w, h);
                    if (*run > cap) {
                        run = std::max(val, cap);
                        m.rl_capped[a + i] = 1;
                        ++m.surf_capped;
                    }
                }
                run = run ? std::max(*run, val) : val;
                m.rl_surf[a + i] = *run;
            }
            start[pi] = m.rl_surf[a];
        }
    }
    hold_surfaces(m, b, pool_v);
}

// The rl sections of a ribbon or entry piece with their hits, as
// stream_levels lays them out (an entry's strip ends at P_2).
std::vector<std::pair<PointMm, PieceHit>> rl_section_points(const Piece& p, const FieldGrid& grid) {
    std::vector<std::pair<PointMm, PieceHit>> pts;
    int j = 0;
    for (const PointMm& q : ribbon_sections(p, grid)) {
        while (j < 3 && q == p.p[static_cast<std::size_t>(j + 1)]) {
            ++j;
        }
        if (p.kind == PieceKind::entry && j >= 2) {
            break;
        }
        pts.emplace_back(q, hit_on(p, j, q));
    }
    if (p.kind == PieceKind::entry) {
        pts.emplace_back(p.p[2], hit_on(p, 2, p.p[2]));
    }
    return pts;
}

// r14 (headset feedback 10, item 1): water never flows uphill. r13 stopped
// the never-rising surface at a slow section's banks, and the drawn centre
// then climbed from there to the higher surface below it (104 sills on seed
// 42, and at Paul's shot a stream running up over a hump into a pool perched
// on the ridge). Now a second pass from the sources down holds every section
// at or under the surface above it, into the successor (a running minimum);
// where the ground stands over the held surface less the stream's depth, a
// canyon is cut to it (rl_canyon_mm, carve_mm), and a drawn pool standing over
// the stream that comes into it is lowered to that stream. The last section
// of a piece into an entry, a channel or a lake keeps its level (it meets
// that water there); such rises are counted (rises_kept).
void hold_surfaces(WaterModel& m, const WaterBuild& b, PoolVertices& pool_v) {
    const RiverNet& net = m.net;
    const std::size_t np = net.pieces.size();
    const int v = b.grid.v;
    const std::int64_t s = b.grid.s_mm;
    const std::int64_t o = b.grid.origin_mm;
    auto vh = [&](int x, int y) -> std::int64_t {
        x = std::clamp(x, 0, v - 1);
        y = std::clamp(y, 0, v - 1);
        return m.carve_mm(m.vertex_mm(x, y), b.field(x, y));
    };
    auto ground_m = [&](PointMm q) -> float {
        const double fx = static_cast<double>(q.x - o) / static_cast<double>(s);
        const double fz = static_cast<double>(q.z - o) / static_cast<double>(s);
        const int i = std::clamp(static_cast<int>(std::floor(fx)), 0, v - 2);
        const int j = std::clamp(static_cast<int>(std::floor(fz)), 0, v - 2);
        const auto u = static_cast<float>(std::clamp(fx - i, 0.0, 1.0));
        const auto w = static_cast<float>(std::clamp(fz - j, 0.0, 1.0));
        const float h00 = m.relief.map(static_cast<float>(vh(i, j)) / 1000.0f);
        const float h10 = m.relief.map(static_cast<float>(vh(i + 1, j)) / 1000.0f);
        const float h01 = m.relief.map(static_cast<float>(vh(i, j + 1)) / 1000.0f);
        const float h11 = m.relief.map(static_cast<float>(vh(i + 1, j + 1)) / 1000.0f);
        return u >= w ? h00 + u * (h10 - h00) + w * (h11 - h10) : h00 + w * (h01 - h00) + u * (h11 - h01);
    };
    struct Perched {
        PointMm q;
        std::int32_t level;
    };
    std::vector<Perched> perched;
    std::vector<std::optional<float>> end_surf(np);
    std::vector<std::uint8_t> end_canyon(np, 0);
    // The highest surface (before holding) within POOL_LOOK_M upstream: a
    // stream that runs down into a pool under its surface (white water on
    // the pool's bank) stood at the pool's level just before; the pool is
    // perched only when the stream never reached it.
    constexpr float POOL_LOOK_M = 8.0f;
    struct Recent {
        float d;
        float v;
    };
    std::vector<std::vector<Recent>> end_recent(np);
    // Set on the model only at the end, so the ground read here is the one
    // without canyons whatever the order.
    std::vector<std::uint8_t> has_canyon(np, 0);
    // The surface a stream must meet at its end: a stream into a channel,
    // a lake or the sea meets that water at its level (T123). Where the
    // stream coming in already lies under it, no canyon can keep the water
    // from rising, so that run is not held (counted in rises_into_higher,
    // and the pieces marked in piece_into_higher).
    std::vector<std::optional<float>> need(np);
    for (auto it = net.order.rbegin(); it != net.order.rend(); ++it) {
        const std::uint32_t k = *it;
        const std::int32_t mp = main_piece(net, k);
        for (std::uint32_t pi = net.first[k + 1]; pi-- > net.first[k];) {
            const Piece& p = net.pieces[pi];
            const std::size_t a = m.rl_first[pi];
            if (p.kind != PieceKind::ribbon || a == m.rl_first[pi + 1] || mp != static_cast<std::int32_t>(pi)) {
                continue;
            }
            const std::int32_t sp = successor(net, p);
            if (sp >= 0 && net.pieces[static_cast<std::size_t>(sp)].kind == PieceKind::ribbon) {
                need[pi] = need[static_cast<std::size_t>(sp)];
            } else {
                need[pi] = m.rl_surf[a + (m.rl_first[pi + 1] - a) - 1];
            }
        }
    }
    m.piece_into_higher.assign(np, 0);
    std::vector<std::uint8_t> rise_end(np, 0);
    for (const std::uint32_t k : net.order) {
        const std::int32_t mp = main_piece(net, k);
        for (std::uint32_t pi = net.first[k]; pi < net.first[k + 1]; ++pi) {
            const Piece& p = net.pieces[pi];
            const std::size_t a = m.rl_first[pi];
            const std::size_t e = m.rl_first[pi + 1];
            if (p.kind == PieceKind::channel || a == e) {
                continue;
            }
            std::optional<float> run;
            bool prev_canyon = false;
            std::vector<Recent> recent;
            if (p.in == InKind::river && p.from >= 0) {
                const std::int32_t up = main_piece(net, static_cast<std::size_t>(p.from));
                if (up >= 0) {
                    run = end_surf[static_cast<std::size_t>(up)];
                    prev_canyon = end_canyon[static_cast<std::size_t>(up)] != 0;
                    recent = end_recent[static_cast<std::size_t>(up)];
                }
            }
            if (p.kind != PieceKind::ribbon) {
                if (run && m.rl_surf[a] > *run + 0.01f) {
                    ++m.rises_kept;  // an entry: tied to its channel's level
                }
                continue;
            }
            const bool tributary = mp != static_cast<std::int32_t>(pi);
            const std::int32_t sp = successor(net, p);
            const bool into_higher = !tributary && run && need[pi] && *run < *need[pi] - 0.01f;
            const bool into_ribbon = !into_higher && sp >= 0 && net.pieces[static_cast<std::size_t>(sp)].kind == PieceKind::ribbon;
            if (into_higher) {
                m.piece_into_higher[pi] = 1;
            }
            const std::vector<std::pair<PointMm, PieceHit>> pts = rl_section_points(p, b.grid);
            if (pts.size() != e - a) {
                continue;
            }
            // The canyon a section held at surface `sf` (drawn m) needs:
            // its floor the stream's depth under sf where the ground stands
            // over that. Returns whether the section has one.
            auto cut_to = [&](std::size_t i, float sf, bool prev) -> bool {
                const PieceHit& hh = pts[i].second;
                const std::int64_t w = tributary ? p.w_in : width_at(p, hh);
                const float wd = (m.bed_r21 ? drape_form(m.rl_white[a + i], m.rl_sink[a + i]) : drape_weight(m.rl_white[a + i]));
                // The strip's own depth, also for a sunk stream: a floor at
                // the sink's depth under a held surface leaves the strip's
                // soft edges hanging down the canyon (T134 at relief 1).
                const float dep = wd * DRAPE_LIFT_M + (1.0f - wd) * ribbon_depth_m(w);
                const float floor_d = sf - dep;
                const float gm = ground_m(pts[i].first);
                if (!(gm > floor_d + 0.01f)) {
                    return false;
                }
                const auto T = static_cast<std::int32_t>(std::lround(m.relief.unmap(floor_d) * 1000.0f));
                m.rl_canyon_mm[a + i] = T;
                has_canyon[pi] = 1;
                ++m.canyon_sections;
                m.canyon_runs += prev ? 0 : 1;
                const auto depth = static_cast<std::int64_t>(std::lround(m.relief.unmap(gm) * 1000.0f)) - T;
                // Engineer's aid: the deepest point of each run (the check's places file).
                const std::array<float, 3> spot{static_cast<float>(pts[i].first.x) / 1000.0f, static_cast<float>(pts[i].first.z) / 1000.0f,
                                                static_cast<float>(depth) / 1000.0f};
                if (!prev || m.canyon_spots.empty()) {
                    m.canyon_spots.push_back(spot);
                } else if (spot[2] > m.canyon_spots.back()[2]) {
                    m.canyon_spots.back() = spot;
                }
                if (depth > m.canyon_depth_max_mm) {
                    m.canyon_depth_max_mm = depth;
                    m.canyon_deepest = pts[i].first;
                }
                return true;
            };
            for (std::size_t i = 0; i < pts.size(); ++i) {
                const PieceHit& h = pts[i].second;
                const float u = static_cast<float>(h.j) + static_cast<float>(static_cast<double>(h.a) / static_cast<double>(h.b));
                if (tributary && u > 2.0f + 1e-4f) {
                    break;  // past P_2 a tributary is not drawn
                }
                float& val = m.rl_surf[a + i];
                {
                    // Distances: recent's d is metres before this section.
                    const float dd = i > 0 ? static_cast<float>(std::hypot(static_cast<double>(pts[i].first.x - pts[i - 1].first.x),
                                                                           static_cast<double>(pts[i].first.z - pts[i - 1].first.z)) / 1000.0)
                                           : 0.0f;
                    for (Recent& r : recent) {
                        r.d += dd;
                    }
                    std::erase_if(recent, [&](const Recent& r) { return r.d > POOL_LOOK_M; });
                }
                float recent_max = std::numeric_limits<float>::lowest();
                for (const Recent& r : recent) {
                    recent_max = std::max(recent_max, r.v);
                }
                // The lookback keeps the held surfaces (after any hold), so a
                // pool is never kept above a stream cut down into a canyon.
                const auto remember = [&] {
                    if (m.rl_pool[a + i] == 0) {
                        recent.push_back({0.0f, val});
                    }
                };
                // In a drawn pool the water is the pool's: its level, not the
                // section's (which stands the stream's depth over it and is
                // not drawn). A pool at or within 5 cm over the stream that
                // comes in (the flood's rounding) is kept, and the surface
                // below runs on from the section's own value.
                if (m.rl_pool[a + i] != 0 && run && m.relief.map(static_cast<float>(m.rl_level[a + i]) / 1000.0f) <= std::max(*run, recent_max) + 0.01f) {
                    // Held at the higher of the stream above and the pool's
                    // own level (at most 1 cm over the stream); a section at the pool's
                    // edge that the pool does not cover gets its canyon like
                    // any other.
                    val = std::min(val, std::max(*run, m.relief.map(static_cast<float>(m.rl_level[a + i]) / 1000.0f)));
                    run = val;
                    prev_canyon = cut_to(i, val, prev_canyon);
                    continue;
                }
                if (!run || val <= *run + 0.002f) {
                    run = run ? std::min(*run, val) : val;
                    prev_canyon = false;
                    remember();
                    continue;
                }
                if (!into_ribbon && !tributary) {
                    // A piece into a channel, a lake or the sea meets that
                    // water at its level at its end (T123): it is not held,
                    // and no canyon is cut near the channel's entry node.
                    ++(into_higher ? m.rises_into_higher : m.rises_kept);
                    rise_end[pi] = 1;  // r14 (round 10b): backwater, below
                    run = val;
                    remember();
                    continue;
                }
                // A pool within 5 cm of the stream that comes in is that
                // stream's own level (the flood's rounding): kept.
                if (m.rl_pool[a + i] != 0) {
                    perched.push_back({pts[i].first, static_cast<std::int32_t>(std::lround(m.relief.unmap(*run) * 1000.0f))});
                }
                ++m.surf_held;
                val = *run;
                prev_canyon = cut_to(i, val, prev_canyon);
                remember();
            }
            // The canyon reaches two sections past each end of a run, so a
            // ground vertex whose nearest segment lies just outside it (at a
            // bend of the path) is cut too.
            if (has_canyon[pi] != 0) {
                std::vector<std::int32_t> cz(m.rl_canyon_mm.begin() + static_cast<std::ptrdiff_t>(a), m.rl_canyon_mm.begin() + static_cast<std::ptrdiff_t>(e));
                const std::size_t ns = cz.size();
                for (std::size_t i = 0; i < ns; ++i) {
                    if (m.rl_canyon_mm[a + i] != NO_LEVEL) {
                        continue;
                    }
                    std::int32_t best = NO_LEVEL;
                    for (std::size_t d = 1; d <= 2; ++d) {
                        if (i >= d && cz[i - d] != NO_LEVEL) {
                            best = best == NO_LEVEL ? cz[i - d] : std::min(best, cz[i - d]);
                        }
                        if (i + d < ns && cz[i + d] != NO_LEVEL) {
                            best = best == NO_LEVEL ? cz[i + d] : std::min(best, cz[i + d]);
                        }
                    }
                    m.rl_canyon_mm[a + i] = best;
                }
            }
            if (!tributary) {
                end_surf[pi] = run;
                end_canyon[pi] = prev_canyon ? 1 : 0;
                end_recent[pi] = std::move(recent);
            }
        }
    }
    // r14 (round 10b): backwater. A run into a channel, lake or sea is not
    // held at its end (it meets that water's level there), so where the
    // stream coming in lies lower (into higher water, piece_into_higher, or
    // a held reach within the piece) its surface rose to that level. The receiving
    // water's level is now carried back up the stream (a running maximum
    // from the end of each such chain, upstream through main pieces) until
    // the stream's own held surface reaches it: the lower reach is drowned
    // level and the surface never rises.
    for (std::size_t pi = 0; pi < np; ++pi) {
        if (rise_end[pi] == 0) {
            continue;
        }
        std::optional<float> top;
        std::int32_t cur = static_cast<std::int32_t>(pi);
        bool done = false;
        bool lifted = false;
        for (int guard = 0; cur >= 0 && !done && guard < 100000; ++guard) {
            const auto c = static_cast<std::size_t>(cur);
            const Piece& p = net.pieces[c];
            const std::size_t a = m.rl_first[c];
            const std::size_t e = m.rl_first[c + 1];
            if (p.kind != PieceKind::ribbon || a == e) {
                break;
            }
            for (std::size_t i = e; i-- > a;) {
                float& val = m.rl_surf[i];
                if (!top || val >= *top - 0.002f) {
                    if (lifted) {
                        done = true;  // above the drowned reach: the stream's own surface
                        break;
                    }
                    top = top ? std::max(*top, val) : val;
                    continue;
                }
                val = *top;
                lifted = true;
                ++m.surf_backed;
            }
            if (done || p.in != InKind::river || p.from < 0) {
                break;
            }
            cur = main_piece(net, static_cast<std::size_t>(p.from));
        }
    }
    m.piece_canyon = std::move(has_canyon);
    // Perched pools: the pool's vertices (one level, joined) take the level
    // of the stream coming in; a vertex whose ground is not under it is
    // dropped, and so is a pool left with no water.
    if (perched.empty() || pool_v.empty()) {
        return;
    }
    auto find = [&](std::uint32_t key) -> std::ptrdiff_t {
        const auto it = std::lower_bound(pool_v.begin(), pool_v.end(), key, [](const PoolVertex& x, std::uint32_t kk) { return x.vertex < kk; });
        return it != pool_v.end() && it->vertex == key ? it - pool_v.begin() : -1;
    };
    std::vector<std::int32_t> lower_to(pool_v.size(), NO_LEVEL);
    std::vector<std::uint8_t> done(pool_v.size(), 0);
    for (const Perched& pp : perched) {
        const int i0 = std::clamp(static_cast<int>(fdiv(pp.q.x - o, s)), 0, v - 2);
        const int j0 = std::clamp(static_cast<int>(fdiv(pp.q.z - o, s)), 0, v - 2);
        std::ptrdiff_t seed = -1;
        for (int c = 0; c < 4 && seed < 0; ++c) {
            seed = find(static_cast<std::uint32_t>((j0 + (c >> 1)) * v + i0 + (c & 1)));
        }
        if (seed < 0 || pool_v[static_cast<std::size_t>(seed)].level <= pp.level) {
            continue;
        }
        const std::int32_t W = pool_v[static_cast<std::size_t>(seed)].level;
        if (done[static_cast<std::size_t>(seed)] == 0) {
            ++m.pools_lowered;
        }
        std::vector<std::size_t> stack{static_cast<std::size_t>(seed)};
        done[static_cast<std::size_t>(seed)] = 1;
        while (!stack.empty()) {
            const std::size_t c = stack.back();
            stack.pop_back();
            lower_to[c] = lower_to[c] == NO_LEVEL ? pp.level : std::min(lower_to[c], pp.level);
            const int x = static_cast<int>(pool_v[c].vertex % static_cast<std::uint32_t>(v));
            const int y = static_cast<int>(pool_v[c].vertex / static_cast<std::uint32_t>(v));
            constexpr int dx[4] = {1, -1, 0, 0};
            constexpr int dy[4] = {0, 0, 1, -1};
            for (int d = 0; d < 4; ++d) {
                const int nx = x + dx[d];
                const int ny = y + dy[d];
                if (nx < 0 || ny < 0 || nx >= v || ny >= v) {
                    continue;
                }
                const std::ptrdiff_t nb = find(static_cast<std::uint32_t>(ny * v + nx));
                if (nb >= 0 && pool_v[static_cast<std::size_t>(nb)].level == W &&
                    (done[static_cast<std::size_t>(nb)] == 0 || lower_to[static_cast<std::size_t>(nb)] > pp.level)) {
                    done[static_cast<std::size_t>(nb)] = 1;
                    stack.push_back(static_cast<std::size_t>(nb));
                }
            }
        }
    }
    PoolVertices kept_v;
    kept_v.reserve(pool_v.size());
    std::int64_t wet = 0;
    for (std::size_t c = 0; c < pool_v.size(); ++c) {
        PoolVertex pv = pool_v[c];
        if (lower_to[c] != NO_LEVEL) {
            const int x = static_cast<int>(pv.vertex % static_cast<std::uint32_t>(v));
            const int y = static_cast<int>(pv.vertex / static_cast<std::uint32_t>(v));
            pv.level = lower_to[c];
            const bool under = vh(x, y) < pv.level;
            pv.outlet = pv.outlet && under;
            wet += under ? 1 : 0;
        }
        kept_v.push_back(pv);
    }
    m.pools_dropped = wet == 0 ? m.pools_lowered : 0;
    pool_v = std::move(kept_v);
}

// r15: the drawn ground (carved, relief applied) at q, on the grid's triangles.
float carved_ground_m(const WaterModel& m, const WaterBuild& b, PointMm q) {
    const int v = b.grid.v;
    const std::int64_t s = b.grid.s_mm;
    const std::int64_t o = b.grid.origin_mm;
    auto vh = [&](int x, int y) -> std::int64_t {
        x = std::clamp(x, 0, v - 1);
        y = std::clamp(y, 0, v - 1);
        return m.carve_mm(m.vertex_mm(x, y), b.field(x, y));
    };
    const double fx = static_cast<double>(q.x - o) / static_cast<double>(s);
    const double fz = static_cast<double>(q.z - o) / static_cast<double>(s);
    const int i = std::clamp(static_cast<int>(std::floor(fx)), 0, v - 2);
    const int j = std::clamp(static_cast<int>(std::floor(fz)), 0, v - 2);
    const auto u = static_cast<float>(std::clamp(fx - i, 0.0, 1.0));
    const auto w = static_cast<float>(std::clamp(fz - j, 0.0, 1.0));
    const float h00 = m.relief.map(static_cast<float>(vh(i, j)) / 1000.0f);
    const float h10 = m.relief.map(static_cast<float>(vh(i + 1, j)) / 1000.0f);
    const float h01 = m.relief.map(static_cast<float>(vh(i, j + 1)) / 1000.0f);
    const float h11 = m.relief.map(static_cast<float>(vh(i + 1, j + 1)) / 1000.0f);
    return u >= w ? h00 + u * (h10 - h00) + w * (h11 - h10) : h00 + w * (h01 - h00) + u * (h11 - h01);
}

// r15 (headset feedback 11, item 1): a stream joining a larger one comes
// down to the receiver's level at the join. Its own level (measured at its
// nodes on the uncarved ground) stood up to 2 m over the receiver where the
// receiver's bed or canyon had cut the ground under its last piece away: the
// tributary's strip hung over the river's floor, widening, a dome of water
// on the river (Paul's shot 1). Walking up from the join, every section that
// hangs over its drawn ground (by more than its depth, its sink and
// DROP_HANG_M) is lowered to D, the never-rising surface of that ground from
// the receiver's level up: D_i = max(g_i + depth_i, D_{i+1}), D_join = the
// receiver's surface. The walk stops at the first section that does not
// hang. Lowered sections leave their sunk bed (they lie over lower ground)
// and take the white share of their new fall: a short rapid into the river.
void drop_tributaries(WaterModel& m, const WaterBuild& b) {
    const RiverNet& net = m.net;
    const std::size_t np = net.pieces.size();
    m.surf_dropped = 0;
    m.drops = 0;
    m.drop_spots.clear();
    if (np == 0 || !b.field || b.grid.v < 2 || m.rl_first.size() != np + 1 || m.rl_surf.size() != m.rl_level.size()) {
        return;
    }
    auto ground_m = [&](PointMm q) { return carved_ground_m(m, b, q); };
    const float kr = m.relief.identity() ? 1.0f : m.relief.k;
    struct Sec {
        std::size_t i;  // rl index
        PointMm q;
    };
    for (std::size_t ti = 0; ti < np; ++ti) {
        const Piece& tp = net.pieces[ti];
        if (tp.kind != PieceKind::ribbon || main_piece(net, tp.cell) == static_cast<std::int32_t>(ti) || m.rl_first[ti] == m.rl_first[ti + 1]) {
            continue;  // tributaries only: a ribbon that is not its node's main piece
        }
        const std::int32_t sp = successor(net, tp);
        if (sp < 0 || net.pieces[static_cast<std::size_t>(sp)].kind != PieceKind::ribbon || m.rl_first[static_cast<std::size_t>(sp)] == m.rl_first[static_cast<std::size_t>(sp) + 1]) {
            continue;
        }
        const float R = m.rl_surf[m.rl_first[static_cast<std::size_t>(sp)]];
        // The sections from the join up: this piece, then up its main chain.
        std::vector<Sec> walk;
        std::int32_t cur = static_cast<std::int32_t>(ti);
        bool stop = false;
        float D = R;
        std::size_t lowered = 0;
        for (int guard = 0; cur >= 0 && !stop && guard < 64; ++guard) {
            const auto c = static_cast<std::size_t>(cur);
            const Piece& p = net.pieces[c];
            const std::size_t a = m.rl_first[c];
            const std::size_t e = m.rl_first[c + 1];
            if (p.kind != PieceKind::ribbon || a == e) {
                break;
            }
            const std::vector<std::pair<PointMm, PieceHit>> pts = rl_section_points(p, b.grid);
            if (pts.size() != e - a) {
                break;
            }
            const bool trib = c == ti;
            for (std::size_t k = e - a; k-- > 0;) {
                const std::size_t i = a + k;
                const std::int64_t wmm = trib ? p.w_in : width_at(p, pts[k].second);
                const float wd = m.bed_r21 ? drape_form(m.rl_white[i], m.rl_sink[i]) : drape_weight(m.rl_white[i]);
                const float dep = wd * DRAPE_LIFT_M + (1.0f - wd) * ribbon_depth_m(wmm);
                const float g = ground_m(pts[k].first);
                const float sink = static_cast<float>(m.rl_sink_mm[i]) * kr / 1000.0f;
                if (!(m.rl_surf[i] > g + dep + sink + DROP_HANG_M)) {
                    stop = true;
                    break;
                }
                D = std::max(D, g + dep);
                if (m.rl_surf[i] > D) {
                    m.rl_surf[i] = D;
                    m.rl_sink[i] = 0.0f;
                    m.rl_sink_mm[i] = 0;
                    ++lowered;
                }
                walk.push_back({i, pts[k].first});
            }
            if (p.in != InKind::river || p.from < 0) {
                break;
            }
            cur = main_piece(net, static_cast<std::size_t>(p.from));
        }
        if (lowered == 0) {
            continue;
        }
        ++m.drops;
        m.surf_dropped += static_cast<std::int64_t>(lowered);
        m.drop_spots.push_back({static_cast<float>(tp.p[2].x) / 1000.0f, static_cast<float>(tp.p[2].z) / 1000.0f});
        // The white share of the new fall (walk runs upstream): the fall over
        // at least WHITE_RUN_M downstream of each section, the last one the
        // fall into the receiver.
        for (std::size_t k = 0; k < walk.size(); ++k) {
            float run = 0.0f;
            std::size_t j = k;
            while (j > 0 && run < WHITE_RUN_M) {
                run += static_cast<float>(std::hypot(static_cast<double>(walk[j].q.x - walk[j - 1].q.x), static_cast<double>(walk[j].q.z - walk[j - 1].q.z)) / 1000.0);
                --j;
            }
            const float below = j == 0 && run < WHITE_RUN_M ? std::min(R, m.rl_surf[walk[0].i]) : m.rl_surf[walk[j].i];
            const float fall = m.rl_surf[walk[k].i] - below;
            const float q = white_share_ribbon(fall / std::max(run, WHITE_RUN_M));
            m.rl_white[walk[k].i] = std::max(m.rl_white[walk[k].i], q);
        }
    }
}

// r15 (T129): the surface never rises downstream, after every pass. Three
// rises of 1 to 5 cm were left by r14: a drawn pool kept up to the stream's
// surface within POOL_LOOK_M upstream (seed 42, pieces 929 and 1466) and a
// piece's first section (the check world, piece 727). A last running minimum
// from the sources down, through each main chain and into tributaries, as
// hold_surfaces walks it; a run into higher water is left (reported apart).
void surfaces_settle(WaterModel& m, const WaterBuild& b) {
    const RiverNet& net = m.net;
    const std::size_t np = net.pieces.size();
    m.surf_settled = 0;
    m.settle_canyons = 0;
    if (np == 0 || !b.field || b.grid.v < 2 || m.rl_first.size() != np + 1 || m.rl_surf.size() != m.rl_level.size()) {
        return;
    }
    std::vector<std::optional<float>> end_surf(np);
    for (const std::uint32_t k : net.order) {
        for (std::uint32_t pi = net.first[k]; pi < net.first[k + 1]; ++pi) {
            const Piece& p = net.pieces[pi];
            const std::size_t a = m.rl_first[pi];
            const std::size_t e = m.rl_first[pi + 1];
            if (a == e) {
                continue;
            }
            std::optional<float> run;
            if (p.in == InKind::river && p.from >= 0) {
                const std::int32_t up = main_piece(net, static_cast<std::size_t>(p.from));
                if (up >= 0) {
                    run = end_surf[static_cast<std::size_t>(up)];
                }
            }
            const bool skip = p.kind != PieceKind::ribbon || (pi < m.piece_into_higher.size() && m.piece_into_higher[pi] != 0);
            std::vector<std::pair<PointMm, PieceHit>> pts;
            for (std::size_t i = a; i < e; ++i) {
                float& val = m.rl_surf[i];
                if (!skip && run && val > *run + 0.0005f) {
                    // Only where the water stays over its drawn ground: the
                    // strip is drawn at max(surface, ground + 1 cm), so a
                    // surface lowered under the ground would rise again there.
                    if (pts.empty()) {
                        pts = rl_section_points(p, b.grid);
                    }
                    if (pts.size() == e - a) {
                        // Where the drawn ground stands over the lowered
                        // surface (a perched pool's rim, lowered in r14 while
                        // its outlet sections kept the old level), a canyon is
                        // cut to the stream's depth under it, as hold_surfaces
                        // does: the stream runs through the rim.
                        const float g = carved_ground_m(m, b, pts[i - a].first);
                        const std::int64_t wmm = width_at(p, pts[i - a].second);
                        const float wd = m.bed_r21 ? drape_form(m.rl_white[i], m.rl_sink[i]) : drape_weight(m.rl_white[i]);
                        const float dep = wd * DRAPE_LIFT_M + (1.0f - wd) * ribbon_depth_m(wmm);
                        if (g > *run - dep + 0.01f) {
                            const auto T = static_cast<std::int32_t>(std::lround(m.relief.unmap(*run - dep) * 1000.0f));
                            for (std::size_t j = i > a ? i - 1 : i; j <= std::min(i + 1, e - 1); ++j) {
                                m.rl_canyon_mm[j] = m.rl_canyon_mm[j] == NO_LEVEL ? T : std::min(m.rl_canyon_mm[j], T);
                            }
                            m.piece_canyon[pi] = 1;
                            ++m.settle_canyons;
                        }
                        ++m.surf_settled;
                        val = *run;
                    }
                }
                run = run ? std::min(*run, val) : val;
            }
            end_surf[pi] = skip ? std::nullopt : run;
        }
    }
}

// r19 (V3D-13 water round): the distance of each canyon section to the end
// of its canyon run, along the stream both ways (through the main pieces
// above and the successor below), for canyon_half_mm's taper.
void canyon_ends(WaterModel& m, const WaterBuild& b) {
    const RiverNet& net = m.net;
    const std::size_t np = net.pieces.size();
    m.rl_canyon_end_m.assign(m.rl_u.size(), 1.0e9f);
    if (np == 0 || m.rl_first.size() != np + 1 || m.rl_canyon_mm.size() != m.rl_u.size() ||
        std::none_of(m.piece_canyon.begin(), m.piece_canyon.end(), [](std::uint8_t c) { return c != 0; })) {
        return;
    }
    std::vector<std::vector<std::pair<PointMm, PieceHit>>> pts(np);
    auto points = [&](std::size_t pi) -> const std::vector<std::pair<PointMm, PieceHit>>& {
        if (pts[pi].empty()) {
            pts[pi] = rl_section_points(net.pieces[pi], b.grid);
        }
        return pts[pi];
    };
    auto step_m = [](PointMm a, PointMm c) {
        return static_cast<float>(std::hypot(static_cast<double>(a.x - c.x), static_cast<double>(a.z - c.z)) / 1000.0);
    };
    std::vector<float> fwd(m.rl_u.size(), 0.0f);
    std::vector<float> end_fwd(np, 0.0f);
    std::vector<std::optional<PointMm>> end_pt(np);
    for (const std::uint32_t k : net.order) {
        for (std::uint32_t pi = net.first[k]; pi < net.first[k + 1]; ++pi) {
            const Piece& p = net.pieces[pi];
            const std::size_t a = m.rl_first[pi];
            const std::size_t e = m.rl_first[pi + 1];
            if (a == e || p.kind == PieceKind::channel) {
                continue;
            }
            const auto& q = points(pi);
            if (q.size() != e - a) {
                continue;
            }
            float d = 0.0f;
            std::optional<PointMm> prev;
            if (p.in == InKind::river && p.from >= 0) {
                const std::int32_t up = main_piece(net, static_cast<std::size_t>(p.from));
                if (up >= 0) {
                    d = end_fwd[static_cast<std::size_t>(up)];
                    prev = end_pt[static_cast<std::size_t>(up)];
                }
            }
            for (std::size_t i = a; i < e; ++i) {
                const PointMm c = q[i - a].first;
                if (m.rl_canyon_mm[i] == NO_LEVEL) {
                    d = 0.0f;
                } else if (prev) {
                    d += step_m(*prev, c);
                }
                fwd[i] = d;
                prev = c;
            }
            end_fwd[pi] = d;
            end_pt[pi] = prev;
        }
    }
    std::vector<float> start_bwd(np, 0.0f);
    std::vector<std::optional<PointMm>> start_pt(np);
    for (auto it = net.order.rbegin(); it != net.order.rend(); ++it) {
        const std::uint32_t k = *it;
        const std::int32_t mp = main_piece(net, k);
        for (std::uint32_t pi = net.first[k + 1]; pi-- > net.first[k];) {
            const Piece& p = net.pieces[pi];
            const std::size_t a = m.rl_first[pi];
            const std::size_t e = m.rl_first[pi + 1];
            if (a == e || p.kind == PieceKind::channel) {
                continue;
            }
            const auto& q = points(pi);
            if (q.size() != e - a) {
                continue;
            }
            float d = 0.0f;
            std::optional<PointMm> prev;
            const std::int32_t sp = successor(net, p);
            if (mp == static_cast<std::int32_t>(pi) && sp >= 0 && net.pieces[static_cast<std::size_t>(sp)].kind != PieceKind::channel) {
                d = start_bwd[static_cast<std::size_t>(sp)];
                prev = start_pt[static_cast<std::size_t>(sp)];
            }
            for (std::size_t i = e; i-- > a;) {
                const PointMm c = q[i - a].first;
                if (m.rl_canyon_mm[i] == NO_LEVEL) {
                    d = 0.0f;
                } else if (prev) {
                    d += step_m(*prev, c);
                }
                m.rl_canyon_end_m[i] = m.rl_canyon_mm[i] == NO_LEVEL ? 0.0f : std::min(fwd[i], d);
                prev = c;
            }
            start_bwd[pi] = d;
            start_pt[pi] = prev;
        }
    }
}

// r19 (V3D-13 water round; Paul's 2048 run, "plastic sheets laid on the
// ground"): a pool's level was found by its flood on the ground before the
// canyons, sunk beds and cuts were carved, so a carved ring vertex, or a
// stream held lower through the pool, left its flat surface standing over
// the drawn ground where the mesh ends: a slab with straight edges and a
// step down to the stream. On the drawn (carved) ground each pool now stands
// no higher than what its water would spill into: at every vertex of the
// pool whose drawn ground lies under its level and that has a neighbour
// outside the pool (not one of its outlets), the larger of that
// neighbour's drawn ground and any other water there (a channel, a ribbon
// within its half width, another pool); and no higher than a ribbon held
// lower through it. A neighbour whose drawn ground stands at or above the
// (new) level joins the pool's ring, so the shore lies where the level
// meets the ground. A pool left with less than POOL_MIN_DEPTH_MM of water
// is removed.
void pools_on_drawn_ground(WaterModel& m, const WaterBuild& b, PoolVertices& pool_v) {
    m.pools_rimmed = 0;
    m.pools_dried = 0;
    m.pool_shore_added = 0;
    m.pool_rim_drop_mm = 0;
    if (pool_v.empty() || !b.field || b.grid.v < 2) {
        return;
    }
    const int v = b.grid.v;
    const std::int64_t s = b.grid.s_mm;
    PoolGround pg;
    pg.drawn = [&](int x, int y) {
        x = std::clamp(x, 0, v - 1);
        y = std::clamp(y, 0, v - 1);
        return m.carve_mm(m.vertex_mm(x, y), b.field(x, y));
    };
    // Running water at a vertex (world mm): a channel claims it as the level
    // grid does (r <= half + s), a ribbon within its half width.
    auto channel_at = [&](int x, int y) -> std::optional<std::int64_t> {
        const NearPiece c = m.nearest(m.vertex_mm(x, y), true, false);
        if (c.piece >= 0 && c.hit.r <= c.half + s) {
            return level_at(m.net.pieces[static_cast<std::size_t>(c.piece)], c.hit);
        }
        return std::nullopt;
    };
    auto ribbon_at = [&](int x, int y) -> std::optional<std::int64_t> {
        const NearPiece r = m.nearest(m.vertex_mm(x, y), false, true);
        if (r.piece >= 0 && r.hit.r <= r.half) {
            if (const std::optional<float> sf = m.ribbon_surface_m(static_cast<std::uint32_t>(r.piece), r.hit)) {
                return static_cast<std::int64_t>(std::lround(m.relief.unmap(*sf) * 1000.0f));
            }
        }
        return std::nullopt;
    };
    pg.excluded = [&](int x, int y) { return m.lake_of_vertex(x, y) >= 0 || channel_at(x, y).has_value(); };
    pg.stream = [&](int x, int y) -> std::optional<std::int64_t> {
        // A ribbon whose bed or cut reaches the vertex (r3 C: the floor to
        // hw + s, sides of 1:CUT_SIDE_RUN up to CUT_MAX_MM; a canyon's floor).
        const NearPiece r = m.nearest(m.vertex_mm(x, y), false, true);
        if (r.piece < 0 || r.hit.r > r.half + s + CUT_SIDE_RUN * CUT_MAX_MM) {
            return std::nullopt;
        }
        if (const std::optional<float> sf = m.ribbon_surface_m(static_cast<std::uint32_t>(r.piece), r.hit)) {
            return static_cast<std::int64_t>(std::lround(m.relief.unmap(*sf) * 1000.0f));
        }
        return std::nullopt;
    };
    pg.other = [&](int x, int y) -> std::optional<std::int64_t> {
        std::optional<std::int64_t> w = channel_at(x, y);
        if (const std::int32_t li = m.lake_of_vertex(x, y); li >= 0) {
            const std::int64_t l = m.lakes.lakes[static_cast<std::size_t>(li)].level_mm;
            w = w ? std::max(*w, l) : l;
        }
        return w;
    };
    // A ribbon held lower through the pool in a bed carved for it (a canyon,
    // a cut), not the stream that leaves over the outlet on the flooded ground.
    pg.drain = [&](int x, int y) -> std::optional<std::int64_t> {
        // Only a canyon: a slow stream's own sunk bed (r10) lies under its
        // pool's level by design and drains nothing.
        const NearPiece rp = m.nearest(m.vertex_mm(x, y), false, true);
        if (rp.piece < 0 || rp.hit.r > rp.half || m.canyon_floor_mm(static_cast<std::uint32_t>(rp.piece), rp.hit) == NO_LEVEL) {
            return std::nullopt;
        }
        const std::optional<std::int64_t> r = ribbon_at(x, y);
        const std::int64_t g = pg.drawn(x, y);
        if (r && g <= *r && g < b.field(x, y) - POOL_DRAIN_TOL_MM) {
            return *r + POOL_OVER_STREAM_MM;  // the pool still covers the stream through it
        }
        return std::nullopt;
    };
    const PoolRelevel rv = pools_on_ground(pool_v, v, pg);
    m.pools_rimmed = rv.rimmed;
    m.pools_dried = rv.dried;
    m.pool_shore_added = rv.shore;
    m.pool_rim_drop_mm = rv.drop_mm;
    m.pool_relevel = rv;
    // r20: the status line's deepest pool is the deepest as drawn: the most
    // water over the drawn ground at a pool vertex (not an outlet) after
    // the re-levelling (the flood's depth before carving stays in deepest_flood_mm).
    m.deepest_pool_mm = 0;
    m.deepest_pool.reset();
    for (const PoolVertex& pv : pool_v) {
        if (pv.outlet) {
            continue;
        }
        const int x = static_cast<int>(pv.vertex % static_cast<std::uint32_t>(v));
        const int y = static_cast<int>(pv.vertex / static_cast<std::uint32_t>(v));
        const std::int64_t d = static_cast<std::int64_t>(pv.level) - pg.drawn(x, y);
        if (d > m.deepest_pool_mm) {
            m.deepest_pool_mm = d;
            m.deepest_pool = m.vertex_mm(x, y);
        }
    }
}

// r14 (headset feedback 10, item 2): the joints of white and clear water.
void find_white_joints(WaterModel& m) {
    const RiverNet& net = m.net;
    const std::size_t np = net.pieces.size();
    m.white_joints.clear();
    if (m.rl_first.size() != np + 1 || m.rl_pool.size() != m.rl_level.size()) {
        return;
    }
    auto point_at = [&](const Piece& p, float u) {
        const int j = std::clamp(static_cast<int>(std::floor(u)), 0, 3);
        const float f = std::clamp(u - static_cast<float>(j), 0.0f, 1.0f);
        const PointMm& A = p.p[static_cast<std::size_t>(j)];
        const PointMm& B = p.p[static_cast<std::size_t>(j + 1)];
        return std::array<float, 2>{static_cast<float>((static_cast<double>(A.x) + static_cast<double>(f) * static_cast<double>(B.x - A.x)) / 1000.0),
                                    static_cast<float>((static_cast<double>(A.z) + static_cast<double>(f) * static_cast<double>(B.z - A.z)) / 1000.0)};
    };
    auto add = [&](const Piece& p, std::size_t i, float q) {
        const std::array<float, 2> c = point_at(p, m.rl_u[i]);
        for (const WaterModel::WhiteJoint& w : m.white_joints) {
            if (std::hypot(w.x - c[0], w.z - c[1]) < JOINT_MERGE_M) {
                return;
            }
        }
        const PieceHit h = hit_on(p, std::clamp(static_cast<int>(std::floor(m.rl_u[i])), 0, 3),
                                  PointMm{static_cast<std::int64_t>(std::lround(c[0] * 1000.0f)), static_cast<std::int64_t>(std::lround(c[1] * 1000.0f))});
        m.white_joints.push_back({c[0], c[1], q, static_cast<float>(width_at(p, h) / 2) / 1000.0f});
    };
    for (std::size_t pi = 0; pi < np; ++pi) {
        const Piece& p = net.pieces[pi];
        const std::size_t a = m.rl_first[pi];
        const std::size_t e = m.rl_first[pi + 1];
        if (p.kind != PieceKind::ribbon || e - a < 2 || ribbon_band(p) < 1) {
            continue;
        }
        const std::int32_t sp = successor(net, p);
        const bool into_clear = sp < 0 || net.pieces[static_cast<std::size_t>(sp)].kind != PieceKind::ribbon;
        for (std::size_t i = a; i < e; ++i) {
            const float q = m.rl_white[i];
            if (q < DRAPE_FULL_Q || m.rl_pool[i] != 0) {
                continue;
            }
            const bool pool_next = i + 1 < e && m.rl_pool[i + 1] != 0;
            const bool pool_prev = i > a && m.rl_pool[i - 1] != 0;
            const bool end_clear = i + 1 == e && into_clear;
            // White next to clear running water (q under 0.3), within the
            // piece or across its first node from the main stream above.
            bool clear_prev = i > a && m.rl_white[i - 1] < 0.3f;
            const bool clear_next = i + 1 < e && m.rl_white[i + 1] < 0.3f;
            if (i == a && p.in == InKind::river && p.from >= 0) {
                const std::int32_t up = main_piece(net, static_cast<std::size_t>(p.from));
                if (up >= 0 && m.rl_first[static_cast<std::size_t>(up) + 1] > m.rl_first[static_cast<std::size_t>(up)]) {
                    clear_prev = m.rl_white[m.rl_first[static_cast<std::size_t>(up) + 1] - 1] < 0.3f;
                }
            }
            if (pool_next || pool_prev || end_clear || clear_prev || clear_next) {
                add(p, i, std::min(q, 1.0f));
            }
        }
    }
    // Per coarse cell (16 m), the joints whose foam reaches it.
    const int n = m.n;
    const std::size_t cells = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    m.joint_first.assign(cells + 1, 0);
    const double off = 8.0 * static_cast<double>(n);
    auto range = [&](const WaterModel::WhiteJoint& w, int& x0, int& x1, int& y0, int& y1) {
        const double r = static_cast<double>(w.half + JOINT_FOAM_M) + 1.0;
        x0 = std::clamp(static_cast<int>(std::floor((static_cast<double>(w.x) - r + off) / 16.0)), 0, n - 1);
        x1 = std::clamp(static_cast<int>(std::floor((static_cast<double>(w.x) + r + off) / 16.0)), 0, n - 1);
        y0 = std::clamp(static_cast<int>(std::floor((static_cast<double>(w.z) - r + off) / 16.0)), 0, n - 1);
        y1 = std::clamp(static_cast<int>(std::floor((static_cast<double>(w.z) + r + off) / 16.0)), 0, n - 1);
    };
    for (const WaterModel::WhiteJoint& w : m.white_joints) {
        int x0, x1, y0, y1;
        range(w, x0, x1, y0, y1);
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                ++m.joint_first[at(n, x, y) + 1];
            }
        }
    }
    for (std::size_t c = 0; c < cells; ++c) {
        m.joint_first[c + 1] += m.joint_first[c];
    }
    m.joint_ids.assign(m.joint_first[cells], 0);
    std::vector<std::uint32_t> fill(m.joint_first.begin(), m.joint_first.end() - 1);
    for (std::size_t k = 0; k < m.white_joints.size(); ++k) {
        int x0, x1, y0, y1;
        range(m.white_joints[k], x0, x1, y0, y1);
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                m.joint_ids[fill[at(n, x, y)]++] = static_cast<std::uint32_t>(k);
            }
        }
    }
}

}  // namespace

void valley_floors(WaterModel& m, const WaterBuild& b);

namespace {

// r21 (the model's load time): the uncarved field read through a lazy cache
// of 16 x 16 vertex tiles. field_mm computes a vertex from the detail plan
// on every call (about half a microsecond); r20's valley search reads 49
// points of a profile at every section, so the same vertices were computed
// again and again (24 s of 32 s at 2048). The values are the field's own:
// the model's bytes do not change.
struct FieldCache {
    static constexpr int T = 16;
    FieldMm src;
    int v = 0;
    int tiles = 0;
    std::vector<std::unique_ptr<std::int32_t[]>> tile;
    std::int64_t get(int x, int y) {
        if (x < 0 || y < 0 || x >= v || y >= v) {
            return src(x, y);
        }
        const auto k = static_cast<std::size_t>(y / T) * static_cast<std::size_t>(tiles) + static_cast<std::size_t>(x / T);
        std::unique_ptr<std::int32_t[]>& t = tile[k];
        if (!t) {
            t = std::make_unique<std::int32_t[]>(static_cast<std::size_t>(T * T));
            const int x0 = (x / T) * T;
            const int y0 = (y / T) * T;
            for (int j = 0; j < T; ++j) {
                for (int i = 0; i < T; ++i) {
                    const int xi = std::min(x0 + i, v - 1);
                    const int yj = std::min(y0 + j, v - 1);
                    t[static_cast<std::size_t>(j * T + i)] = static_cast<std::int32_t>(src(xi, yj));
                }
            }
        }
        return t[static_cast<std::size_t>((y % T) * T + (x % T))];
    }
};

}  // namespace

WaterModel build_water_model(const WaterBuild& b_in) {
    WaterBuild b_own = b_in;
    if (b_in.field && b_in.grid.v > 0 && b_in.grid.s_mm < 16000) {
        auto cache = std::make_shared<FieldCache>();
        cache->src = b_in.field;
        cache->v = b_in.grid.v;
        cache->tiles = (b_in.grid.v + FieldCache::T - 1) / FieldCache::T;
        cache->tile.resize(static_cast<std::size_t>(cache->tiles) * static_cast<std::size_t>(cache->tiles));
        b_own.field = [cache](int x, int y) { return cache->get(x, y); };
    }
    const WaterBuild& b = b_own;
    const WaterInputs& in = *b.in;
    WaterModel m;
    auto t_last = std::chrono::steady_clock::now();
    auto phase = [&](const char* name) {
        const auto t = std::chrono::steady_clock::now();
        m.phase_us.emplace_back(name, std::chrono::duration_cast<std::chrono::microseconds>(t - t_last).count());
        t_last = t;
    };
    m.n = in.n;
    m.grid = b.grid;
    m.relief = b.relief;
    m.lakes = build_lakes(in);
    m.carve = b.detail;
    m.seed = b.seed;
    m.bed_r21 = b.bed_r21;
    {
        // r6.4: rock, scree (alpine), snow and the rock bands.
        const std::size_t c = static_cast<std::size_t>(in.n) * static_cast<std::size_t>(in.n);
        if (in.ground_type.size() == c) {
            m.rocky.assign(c, 0);
            for (std::size_t k = 0; k < c; ++k) {
                const std::uint8_t t = in.ground_type[k];
                m.rocky[k] = (t == 9 || t == 11 || t == 12 || t == 15 || t == 16) ? 1 : 0;
            }
        }
    }
    if (in.wind_toward && *in.wind_toward >= 0 && *in.wind_toward <= 7) {
        m.wind = static_cast<std::uint32_t>(*in.wind_toward);
        m.wind_assumed = false;
    }
    phase("lakes");
    m.net = water_net_only(in, m.lakes, b.grid.s_mm, b.detail);
    phase("net");
    if (b.detail && b.valley_r20 && b.field && b.grid.s_mm < 16000) {
        m.valley_moved = valley_centres(m.net, in, b.grid, b.field);  // r20: streams on the drawn valley's low line
    }
    phase("valley_centres");
    const std::size_t cells = static_cast<std::size_t>(in.n) * static_cast<std::size_t>(in.n);
    if (!m.net.pieces.empty()) {
        if (b.measured != nullptr) {
            compute_levels(m.net, m.lakes, *b.measured);
        } else {
            compute_levels(m.net, m.lakes, b.grid, b.field);
        }
    }
    // Piece index (CSR) per coarse cell. r14: built again once the canyons
    // are known (a piece with a canyon reaches past its floor by
    // CANYON_REACH_MM).
    const int n = in.n;
    const std::int64_t off = 8000 * static_cast<std::int64_t>(n) + 8000;
    auto range = [&](std::size_t pi, int& x0, int& x1, int& y0, int& y1) {
        const Piece& p = m.net.pieces[pi];
        std::int64_t reach = std::max(p.w_in, p.w_out) / 2 + CARVE_REACH_MM;
        if (pi < m.piece_canyon.size() && m.piece_canyon[pi] != 0) {
            reach = std::max(reach, std::max(p.w_in, p.w_out) / 2 + std::max(CANYON_FLOOR_MM, 3 * m.grid.s_mm / 2) + CANYON_REACH_MM + 1000);
        }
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
    auto build_index = [&]() {
        m.index_first.assign(cells + 1, 0);
        for (std::size_t i = 0; i < m.net.pieces.size(); ++i) {
            int x0, x1, y0, y1;
            range(i, x0, x1, y0, y1);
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
        std::vector<std::uint32_t> fill(m.index_first.begin(), m.index_first.end() - 1);
        for (std::size_t i = 0; i < m.net.pieces.size(); ++i) {
            int x0, x1, y0, y1;
            range(i, x0, x1, y0, y1);
            for (int y = y0; y <= y1; ++y) {
                for (int x = x0; x <= x1; ++x) {
                    m.index_ids[fill[at(n, x, y)]++] = static_cast<std::uint32_t>(i);
                }
            }
        }
    };
    build_index();
    phase("levels+index");
    // r3 C, D: ribbon levels, pools and cuts, the distance to the mouth.
    PoolVertices pool_v;
    if (b.detail) {
        if (b.valley_r20) {
            valley_floors(m, b);  // r20: the strip's ground no higher than its valley's low
        }
        phase("valley_floors");
        stream_levels(m, b, pool_v);
        phase("stream_levels");
        stream_surfaces(m, b, pool_v);
        phase("stream_surfaces");
        if (std::any_of(m.piece_canyon.begin(), m.piece_canyon.end(), [](std::uint8_t c) { return c != 0; })) {
            build_index();
        }
        drop_tributaries(m, b);  // r15 (headset feedback 11, item 1)
        phase("drop_tributaries");
        surfaces_settle(m, b);      // r15: no rise left by the pools kept up or the backwater
        phase("surfaces_settle");
        if (m.settle_canyons > 0) {
            build_index();  // r15: the canyons cut by the settling reach past their floors
        }
        if (b.shore_r19) {
            canyon_ends(m, b);                  // r19: each canyon's floor narrows to its stream at its ends
            phase("canyon_ends");
            pools_on_drawn_ground(m, b, pool_v);  // r19: no pool stands over the drawn ground at its edge
            phase("pools_on_drawn_ground");
        }
        find_white_joints(m);
    }
    phase("white_joints");
    // r6 (6.1): a channel's white share from the fall of its level along
    // the piece, smoothed 1, 2, 1 twice with the pieces above and below;
    // at a node the mean of the two pieces.
    {
        const std::size_t np = m.net.pieces.size();
        m.piece_white_in.assign(np, 0.0f);
        m.piece_white_out.assign(np, 0.0f);
        m.piece_stain_in.assign(np, 0.0f);
        m.piece_stain_out.assign(np, 0.0f);
        std::vector<float> raw(np, 0.0f);
        std::vector<std::int32_t> up(np, -1);
        std::vector<std::int32_t> dn(np, -1);
        for (std::size_t i = 0; i < np; ++i) {
            const Piece& p = m.net.pieces[i];
            if (!p.is_channel()) {
                continue;
            }
            double len = 0.0;
            for (std::size_t j = 0; j < 4; ++j) {
                len += std::sqrt(static_cast<double>(sq(p.p[j + 1].x - p.p[j].x) + sq(p.p[j + 1].z - p.p[j].z))) / 1000.0;
            }
            const float fall = m.relief.map(static_cast<float>(p.s_in) / 1000.0f) - m.relief.map(static_cast<float>(p.s_out) / 1000.0f);
            raw[i] = white_share_channel(len > 0.01 ? std::max(0.0f, fall / static_cast<float>(len)) : 0.0f);
            const std::int32_t sp = successor(m.net, p);
            if (sp >= 0 && m.net.pieces[static_cast<std::size_t>(sp)].is_channel()) {
                dn[i] = sp;
            }
            if (p.in == InKind::river && p.from >= 0) {
                const std::int32_t mp = main_piece(m.net, static_cast<std::size_t>(p.from));
                if (mp >= 0 && m.net.pieces[static_cast<std::size_t>(mp)].is_channel()) {
                    up[i] = mp;
                }
            }
        }
        // V3D-12 r22: the stained share (5.2) the same way, so a stream whose
        // pieces alternate between stained and clear (along a fen's edge)
        // changes colour smoothly along its length instead of in straight
        // lines between the grid's vertices at each piece's end.
        std::vector<float> stain(np, 0.0f);
        for (std::size_t i = 0; i < np; ++i) {
            stain[i] = m.net.pieces[i].stained ? 1.0f : 0.0f;
        }
        auto smooth_ends = [&](std::vector<float>& v, std::vector<float>& v_in, std::vector<float>& v_out) {
            for (int pass = 0; pass < 2; ++pass) {
                std::vector<float> sm(v);
                for (std::size_t i = 0; i < np; ++i) {
                    if (!m.net.pieces[i].is_channel()) {
                        continue;
                    }
                    const float a = up[i] >= 0 ? v[static_cast<std::size_t>(up[i])] : v[i];
                    const float c = dn[i] >= 0 ? v[static_cast<std::size_t>(dn[i])] : v[i];
                    sm[i] = 0.25f * a + 0.5f * v[i] + 0.25f * c;
                }
                v.swap(sm);
            }
            for (std::size_t i = 0; i < np; ++i) {
                if (!m.net.pieces[i].is_channel()) {
                    continue;
                }
                v_in[i] = up[i] >= 0 ? 0.5f * (v[i] + v[static_cast<std::size_t>(up[i])]) : v[i];
                v_out[i] = dn[i] >= 0 ? 0.5f * (v[i] + v[static_cast<std::size_t>(dn[i])]) : v[i];
            }
        };
        smooth_ends(raw, m.piece_white_in, m.piece_white_out);
        for (std::size_t i = 0; i < np; ++i) {
            if (m.net.pieces[i].is_channel() && dn[i] >= 0 && m.net.pieces[static_cast<std::size_t>(dn[i])].stained != m.net.pieces[i].stained) {
                ++m.stain_switches;
            }
        }
        smooth_ends(stain, m.piece_stain_in, m.piece_stain_out);
        for (std::size_t i = 0; i < np; ++i) {
            if (m.net.pieces[i].is_channel() && dn[i] >= 0 && up[static_cast<std::size_t>(dn[i])] == static_cast<std::int32_t>(i)) {  // main-stem joints
                m.stain_joint_step = std::max(m.stain_joint_step, std::fabs(m.piece_stain_out[i] - m.piece_stain_in[static_cast<std::size_t>(dn[i])]));
            }
        }
    }
    // r4 (finding 1): the flow coordinate along the net, downstream first.
    {
        const std::size_t np = m.net.pieces.size();
        m.piece_s0.assign(np, 0.0f);
        m.piece_seg.assign(np, {0.0f, 0.0f, 0.0f, 0.0f});
        auto height_m = [&](PointMm q) -> double {
            const int xi = static_cast<int>(std::clamp<std::int64_t>(fdiv(q.x - b.grid.origin_mm + b.grid.s_mm / 2, b.grid.s_mm), 0, b.grid.v - 1));
            const int yi = static_cast<int>(std::clamp<std::int64_t>(fdiv(q.z - b.grid.origin_mm + b.grid.s_mm / 2, b.grid.s_mm), 0, b.grid.v - 1));
            const std::int64_t up = b.field ? b.field(xi, yi) : 0;
            return static_cast<double>(m.relief.map(static_cast<float>(m.carve_mm(q, up)) / 1000.0f));
        };
        for (std::size_t i = 0; i < np; ++i) {
            const Piece& p = m.net.pieces[i];
            double hp = height_m(p.p[0]);
            for (std::size_t j = 0; j < 4; ++j) {
                const double hn = height_m(p.p[j + 1]);
                const double dl = std::sqrt(static_cast<double>(sq(p.p[j + 1].x - p.p[j].x) + sq(p.p[j + 1].z - p.p[j].z))) / 1000.0;
                m.piece_seg[i][j] = static_cast<float>(std::sqrt(dl * dl + (hn - hp) * (hn - hp)));
                hp = hn;
            }
        }
        for (auto it = m.net.order.rbegin(); it != m.net.order.rend(); ++it) {
            const std::size_t k = *it;
            for (std::uint32_t pi = m.net.first[k]; pi < m.net.first[k + 1]; ++pi) {
                const Piece& p = m.net.pieces[pi];
                const std::int32_t sp = successor(m.net, p);
                // s at P_4 of this piece is s at P_0 of its successor.
                const float total = m.piece_seg[pi][0] + m.piece_seg[pi][1] + m.piece_seg[pi][2] + m.piece_seg[pi][3];
                m.piece_s0[pi] = (sp >= 0 ? m.piece_s0[static_cast<std::size_t>(sp)] : 0.0f) - total;
            }
        }
    }
    phase("channel_white+flow_s");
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
    for (std::size_t pi = 0; pi < m.net.pieces.size(); ++pi) {
        if (m.net.pieces[pi].is_channel()) {
            int x0, x1, y0, y1;
            range(pi, x0, x1, y0, y1);
            mark_cells(x0, y0, x1, y1);
        }
    }
    for (const PoolVertex& pv : pool_v) {
        const int x = static_cast<int>(pv.vertex % static_cast<std::uint32_t>(b.grid.v));
        const int y = static_cast<int>(pv.vertex / static_cast<std::uint32_t>(b.grid.v));
        want[at(lt.tiles, std::min(lt.tiles - 1, x / lt.per), std::min(lt.tiles - 1, y / lt.per))] = 1;
    }
    const std::size_t per2 = static_cast<std::size_t>(lt.per) * static_cast<std::size_t>(lt.per);
    std::vector<std::int32_t> tile(per2);
    std::vector<std::uint8_t> tflag(per2);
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
                    std::uint8_t fl = 0;
                    if (w == NO_LEVEL && !pool_v.empty()) {
                        const auto key = static_cast<std::uint32_t>(yf * b.grid.v + xf);
                        const auto itp = std::lower_bound(pool_v.begin(), pool_v.end(), key,
                                                          [](const PoolVertex& a, std::uint32_t k) { return a.vertex < k; });
                        // r5: an outlet (ground under the pool's level outside
                        // it) is not drawn: the surface would hang over it.
                        if (itp != pool_v.end() && itp->vertex == key && !itp->outlet) {
                            w = itp->level;
                            fl = 1;
                        }
                    }
                    tile[static_cast<std::size_t>(ly * lt.per + lx)] = w;
                    tflag[static_cast<std::size_t>(ly * lt.per + lx)] = fl;
                    any = any || w != NO_LEVEL;
                }
            }
            if (any) {
                lt.slot[at(lt.tiles, tx, ty)] = static_cast<std::int32_t>(lt.pool.size() / per2);
                lt.pool.insert(lt.pool.end(), tile.begin(), tile.end());
                lt.flag.insert(lt.flag.end(), tflag.begin(), tflag.end());
            }
        }
    }
    for (const PoolVertex& pv : pool_v) {
        if (pv.outlet) {
            m.pool_outlets.push_back(pv.vertex);  // r19 (ascending, as pool_v)
        }
    }
    // r5 (finding 4): a pool vertex whose ground lies under its level and
    // that has a neighbour without that level (an outlet, another pool, a
    // channel) is drawn with alpha 0: the pool fades out over its last
    // triangle where its water leaves instead of ending at a hard edge.
    if (!lt.flag.empty()) {
        std::vector<std::size_t> fade;
        for (const PoolVertex& pv : pool_v) {
            if (pv.outlet) {
                continue;
            }
            const int x = static_cast<int>(pv.vertex % static_cast<std::uint32_t>(b.grid.v));
            const int y = static_cast<int>(pv.vertex / static_cast<std::uint32_t>(b.grid.v));
            const std::int32_t W = m.level_at_vertex(x, y);
            if (W == NO_LEVEL || !m.pool_at_vertex(x, y) || !b.field || m.carve_mm(m.vertex_mm(x, y), b.field(x, y)) >= W) {
                continue;
            }
            bool edge = false;
            for (int dy = -1; dy <= 1 && !edge; ++dy) {
                for (int dx = -1; dx <= 1 && !edge; ++dx) {
                    edge = m.level_at_vertex(x + dx, y + dy) != W;
                }
            }
            if (edge) {
                const int tx = x / lt.per;
                const int ty = y / lt.per;
                fade.push_back(static_cast<std::size_t>(lt.slot[at(lt.tiles, tx, ty)]) * per2 +
                               static_cast<std::size_t>((y - ty * lt.per) * lt.per + (x - tx * lt.per)));
            }
        }
        for (const std::size_t i : fade) {
            lt.flag[i] |= 2u;
        }
    }
    phase("level_tiles");
    return m;
}

// --- Bed paint and wet band -------------------------------------------------------------

namespace {

// r10 (item 3): how far from a ribbon's centre line its water reaches: its
// half width, or for a sunk stream (by its sink weight) the floor and the
// bank up to the surface.
std::int64_t ribbon_wet_half(const WaterModel& m, const NearPiece& r) noexcept {
    const WaterModel::SunkBed sb = m.sunk_bed(static_cast<std::uint32_t>(r.piece), r.hit);
    if (!(sb.sigma > 0.0f)) {
        return r.half;
    }
    const std::int64_t wet = sb.floor_mm + static_cast<std::int64_t>(std::lround(sb.run * static_cast<float>(sb.surf_mm - sb.bed_mm)));
    return r.half + static_cast<std::int64_t>(std::lround(sb.sigma * static_cast<float>(std::max<std::int64_t>(0, wet - r.half))));
}

}  // namespace

BedPaint bed_paint(const WaterModel& m, PointMm v, std::optional<std::int64_t> h_carved) noexcept {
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
    NearPiece r = m.nearest(v, false, true);
    if (r.piece >= 0) {
        // r14 (item 2): past P_2 a tributary is not drawn (it ends on its
        // main strip), so it paints no bed there: a lone painted vertex on
        // a hillside drew a grey triangle.
        const Piece& tp = m.net.pieces[static_cast<std::size_t>(r.piece)];
        if (tp.kind == PieceKind::ribbon && main_piece(m.net, tp.cell) != r.piece && (r.hit.j > 2 || (r.hit.j == 2 && r.hit.a > 0))) {
            r.piece = -1;
        }
    }
    if (r.piece >= 0) {
        const Piece& p = m.net.pieces[static_cast<std::size_t>(r.piece)];
        const std::int64_t s = m.grid.s_mm;
        // r10 (item 3): a sunk stream's floor is silt, its banks half silt.
        const WaterModel::SunkBed sb = m.sunk_bed(static_cast<std::uint32_t>(r.piece), r.hit);
        if (sb.sigma >= 0.5f) {
            const std::uint32_t rgb = p.stained ? SILT_STAINED_RGB : SILT_RGB;
            // r14 (item 2): the floor's silt too only where the ground lies
            // near the water (a vertex up a steep bank within the floor's
            // reach of a reach's end painted a grey triangle on the hill).
            if (r.hit.r <= sb.floor_mm && (!h_carved || *h_carved <= sb.surf_mm + SINK_PAINT_OVER_MM)) {
                return BedPaint{BedPaint::Kind::base, 0, rgb};
            }
            if (r.hit.r <= ribbon_wet_half(m, r) + 1000 && (!h_carved || *h_carved <= sb.surf_mm + SINK_PAINT_OVER_MM)) {
                return BedPaint{BedPaint::Kind::overlay, 160, rgb};
            }
        }
        if (r.hit.r <= std::max(r.half, s / 2)) {
            const std::int64_t w = width_at(p, r.hit);
            // r14 (round 10b): white water covers its own bed, so its gravel
            // fades out from q DRAPE_FROM_Q to DRAPE_FULL_Q. A painted vertex
            // on a white reach's centre at a joint with a pool (Paul's shot 3)
            // stood 0.2 m over the pool, its fan up the far bank a grey
            // triangle on the hillside.
            const float q = m.ribbon_white(static_cast<std::uint32_t>(r.piece), r.hit);
            const float keep = std::clamp((DRAPE_FULL_Q - q) / (DRAPE_FULL_Q - DRAPE_FROM_Q), 0.0f, 1.0f);
            const auto blend = static_cast<std::uint32_t>(std::lround(keep * static_cast<float>(fdiv(128 * std::min(w, s), s))));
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
        if (r.piece >= 0 && r.hit.r <= ribbon_wet_half(m, r) + 1000 && r.hit.r > r.half + m.grid.s_mm / 2) {
            // r10: a sunk stream's banks; r13: by the bank's height over the
            // water (4.2's grading), not out to a fixed distance, so the
            // dark band stays at the waterline.
            const WaterModel::SunkBed sb = m.sunk_bed(static_cast<std::uint32_t>(r.piece), r.hit);
            band(sb.surf_mm, m.carve_mm(v, h));
        }
        if (r.piece >= 0 && r.hit.r <= r.half + m.grid.s_mm / 2) {
            const std::int64_t w = width_at(m.net.pieces[static_cast<std::size_t>(r.piece)], r.hit);
            best = std::min(best, static_cast<std::uint32_t>(255 - fdiv(64 * std::min(w, m.grid.s_mm), m.grid.s_mm)));
        }
        // r4 (finding 4): a small wet patch round a spring.
        for (const std::uint32_t i : m.pieces_near(v)) {
            const Piece& p = m.net.pieces[i];
            if (p.kind != PieceKind::ribbon || p.in != InKind::source) {
                continue;
            }
            const std::int64_t d = isqrt64(sq(v.x - p.p[0].x) + sq(v.z - p.p[0].z));
            if (d < SPRING_WET_MM) {
                best = std::min(best, static_cast<std::uint32_t>(191 + fdiv(64 * d, SPRING_WET_MM)));
            }
        }
    }
    return best;
}

void apply_water_ground(const WaterModel& m, int xf, int yf, std::int64_t h_uncarved, std::uint32_t* control,
                        std::uint8_t* rgba) noexcept {
    const BedPaint bp = bed_paint(m, m.vertex_mm(xf, yf), m.carve_mm(m.vertex_mm(xf, yf), h_uncarved));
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

InlandVertex inland_vertex(const WaterModel& m, const FieldMm& uncarved, int xf, int zf) {
    InlandVertex out;
    std::int32_t w = m.level_at_vertex(xf, zf);
    if (w == NO_LEVEL && m.carve) {
        // V3D-12 r22 (3.7 amended, drawing only): the inland mesh draws a
        // channel's level out to hc + channel_level_reach_mm (1.5 s, more
        // than a diagonal step), so every vertex of its bed has all eight
        // neighbours drawn and the alpha-0 edge vertices lie past the bed,
        // under the bank; with hc + s an edge vertex could stand in the bed
        // and the surface faded out across open water along the grid's
        // lines. The level grid (water_level, water_cover, the ribbons'
        // meeting with other water) keeps hc + s.
        const NearPiece rp = m.nearest(m.vertex_mm(xf, zf), true, false);
        if (rp.piece >= 0 && rp.hit.r <= rp.half + channel_level_reach_mm(m.grid.s_mm) && m.lake_of_vertex(xf, zf) < 0 && !m.pool_at_vertex(xf, zf)) {
            w = static_cast<std::int32_t>(level_at(m.net.pieces[static_cast<std::size_t>(rp.piece)], rp.hit));
        }
    }
    if (w == NO_LEVEL) {
        return out;
    }
    const PointMm v = m.vertex_mm(xf, zf);
    const std::int64_t up = uncarved ? uncarved(xf, zf) : std::int64_t{0};
    out.level = m.relief.map(static_cast<float>(w) / 1000.0f);
    // r4: signed (negative where the ground stands above the level), so the
    // thickness interpolated on a triangle is the true one on the drawn
    // triangulation and the shore fades to nothing where the ground meets it.
    out.thickness = out.level - m.relief.map(static_cast<float>(m.carve_mm(v, up)) / 1000.0f);
    const std::int32_t li = m.lake_of_vertex(xf, zf);
    const auto wind = unit(W_D8_DX[m.wind], W_D8_DY[m.wind]);
    if (li >= 0 || m.pool_at_vertex(xf, zf)) {
        if (uncarved && up < 0) {
            return out;  // sea (3.7)
        }
        out.pool = li < 0;
        out.outlet = out.pool && m.pool_outlet_at_vertex(xf, zf);
        out.alpha = out.outlet ? 0.0f : 1.0f;
        const bool st = li >= 0 && m.lakes.lakes[static_cast<std::size_t>(li)].stained;
        out.custom0 = {wind[0], wind[1], 0.05f, static_cast<float>(st ? SurfaceKind::stained_lake : SurfaceKind::lake)};
        out.drawn = true;
        // r6 (6.1): the foam of a rapid runs out into a pool or lake: q of the
        // stream that runs in (decayed along it), falling off over 2 m across.
        if (m.carve) {
            const NearPiece rp = m.nearest(v, false, true);
            if (rp.piece >= 0) {
                const float across = static_cast<float>(std::max<std::int64_t>(0, rp.hit.r - rp.half)) / 1000.0f;
                out.white = m.ribbon_white(static_cast<std::uint32_t>(rp.piece), rp.hit) * std::clamp(1.0f - across / 2.0f, 0.0f, 1.0f);
            }
            // r14 (item 2): where white water meets the pool, its foam runs
            // out over the clear surface over JOINT_FOAM_M, thinning (the
            // shader's foam noise breaks the front up), so no line forms.
            out.white = std::max(out.white, m.joint_foam(static_cast<float>(v.x) / 1000.0f, static_cast<float>(v.z) / 1000.0f));
        }
        out.sea_w = 0.0f;
        return out;
    }
    const NearPiece np = m.nearest(v, true, false);
    if (np.piece < 0) {
        return out;
    }
    const Piece& p = m.net.pieces[static_cast<std::size_t>(np.piece)];
    // D: the distance along the river to its mouth.
    float dm = 1e9f;
    if (static_cast<std::size_t>(p.cell) < m.to_mouth_mm.size() && m.to_mouth_mm[p.cell] >= 0) {
        double len = 0.0;
        for (int j = 0; j < 4; ++j) {
            len += std::sqrt(static_cast<double>(sq(p.p[static_cast<std::size_t>(j + 1)].x - p.p[static_cast<std::size_t>(j)].x) +
                                                 sq(p.p[static_cast<std::size_t>(j + 1)].z - p.p[static_cast<std::size_t>(j)].z)));
        }
        const double q = static_cast<double>(np.hit.j * np.hit.b + np.hit.a) / static_cast<double>(4 * np.hit.b);
        dm = static_cast<float>((static_cast<double>(m.to_mouth_mm[p.cell]) + (1.0 - q) * len) / 1000.0);
    }
    if (uncarved && up < 0 && dm >= MOUTH_CROSS_M) {
        return out;  // sea (3.7), away from a mouth's cross-fade
    }
    const PointMm& A = p.p[static_cast<std::size_t>(np.hit.j)];
    const PointMm& B = p.p[static_cast<std::size_t>(np.hit.j + 1)];
    const auto t = unit(B.x - A.x, B.z - A.z);
    // r22 (water): every channel vertex is of kind river; its stained share is the
    // smooth weight `stain` (UV2.y), not the piece's kind, which switched in
    // a straight line where two pieces met (and passed through the stained
    // lake kind on a triangle that mixed them).
    out.custom0 = {t[0], t[1], static_cast<float>(river_speed_mms(p.cls)) / 1000.0f, static_cast<float>(SurfaceKind::river)};
    out.stain = m.channel_stain(static_cast<std::uint32_t>(np.piece), np.hit);
    out.drawn = true;
    out.past_bed = static_cast<float>(np.hit.r - np.half) / 1000.0f;
    out.white = m.channel_white(static_cast<std::uint32_t>(np.piece), np.hit);  // r6: riffles
    out.white = std::max(out.white, m.joint_foam(static_cast<float>(v.x) / 1000.0f, static_cast<float>(v.z) / 1000.0f));  // r14: a white stream in
    const float q = static_cast<float>(static_cast<double>(np.hit.j * np.hit.b + np.hit.a) / static_cast<double>(4 * np.hit.b));
    float alpha = 1.0f;
    if (p.fade_in) {
        alpha *= std::min(1.0f, 2.0f * q);
    }
    const bool to_sea = p.fade_out && m.net.down_water.size() > p.cell && m.net.down_water[p.cell] == 3;
    if (p.fade_out && !to_sea) {
        alpha *= std::clamp(2.0f * (1.0f - q), 0.0f, 1.0f);
    }
    if (p.kind == PieceKind::entry) {
        // E: the channel fades in over P_0 to P_2 as the entry's ribbon fades out.
        alpha *= std::clamp(2.0f * q, 0.0f, 1.0f);
    }
    // D: the cross-fade into the sea over MOUTH_CROSS_M, the sea's look from there up MOUTH_BLEND_M.
    if (dm < 1e8f) {
        out.sea_w = 1.0f - std::clamp(dm / MOUTH_CROSS_M, 0.0f, 1.0f);
        out.sea = std::clamp(1.0f - (dm - MOUTH_CROSS_M) / MOUTH_BLEND_M, 0.0f, 1.0f);
        alpha *= 1.0f - out.sea_w;
    } else {
        out.sea_w = 0.0f;
    }
    out.alpha = alpha;
    return out;
}

// r10 (headset feedback 6): every edge vertex of a channel or lake has alpha
// 0 (one under its bank had 1, so the boundary edge to the next, above the
// ground, showed as a faint line); the bank hides the fade where it rises.
float inland_edge_alpha(float level, float ground, bool edge) noexcept {
    (void)level;
    (void)ground;
    return edge ? 0.0f : 1.0f;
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
    // r4: the vertices with a one-vertex margin (outside the grid: none), so
    // an edge vertex is known the same way on both sides of a tile's border.
    const int mc = cols + 2;
    const int mr = rows + 2;
    std::vector<InlandVertex> iv(static_cast<std::size_t>(mc) * static_cast<std::size_t>(mr));
    for (int r = 0; r < mr; ++r) {
        for (int c = 0; c < mc; ++c) {
            const int xf = x0 + (c - 1) * step;
            const int zf = z0 + (r - 1) * step;
            if (xf < 0 || zf < 0 || xf >= m.grid.v || zf >= m.grid.v) {
                continue;
            }
            iv[static_cast<std::size_t>(r) * static_cast<std::size_t>(mc) + static_cast<std::size_t>(c)] = inland_vertex(m, uncarved, xf, zf);
        }
    }
    auto at_iv = [&](int c, int r) -> const InlandVertex& {
        return iv[static_cast<std::size_t>(r + 1) * static_cast<std::size_t>(mc) + static_cast<std::size_t>(c + 1)];
    };
    std::vector<std::int32_t> vid(static_cast<std::size_t>(cols) * static_cast<std::size_t>(rows), -2);
    auto vertex = [&](int c, int r) -> std::int32_t {
        std::int32_t& id = vid[static_cast<std::size_t>(r) * static_cast<std::size_t>(cols) + static_cast<std::size_t>(c)];
        if (id != -2) {
            return id;
        }
        const InlandVertex& w = at_iv(c, r);
        if (!w.drawn) {
            id = -1;
            return id;
        }
        bool edge = false;
        for (int dr = -1; dr <= 1 && !edge; ++dr) {
            for (int dc = -1; dc <= 1 && !edge; ++dc) {
                edge = !at_iv(c + dc, r + dr).drawn;
            }
        }
        const float ground = w.level - w.thickness;
        // r5 (finding 4): a pool's surface is one flat level, never lowered
        // at its edge (its outlet fades out instead).
        const float level = w.level;
        id = static_cast<std::int32_t>(out.alpha.size());
        const PointMm v = m.vertex_mm(x0 + c * step, z0 + r * step);
        out.positions.push_back(static_cast<float>(v.x) / 1000.0f);
        out.positions.push_back(level);
        out.positions.push_back(static_cast<float>(v.z) / 1000.0f);
        out.custom0.insert(out.custom0.end(), w.custom0.begin(), w.custom0.end());
        out.alpha.push_back(w.pool ? w.alpha : w.alpha * inland_edge_alpha(level, ground, edge));
        if (lod == 0 && !w.pool && edge && w.alpha > EDGE_ALPHA_ZERO && level - ground > OPEN_EDGE_M &&
            (c + 1 < cols || x1 == m.grid.v - 1) && (r + 1 < rows || z1 == m.grid.v - 1)) {
            if (out.open_edges == 0) {
                const PointMm q = m.vertex_mm(x0 + c * step, z0 + r * step);
                out.open_edge_x = static_cast<float>(q.x) / 1000.0f;
                out.open_edge_z = static_cast<float>(q.z) / 1000.0f;
            }
            ++out.open_edges;
            out.open_edges_bed += w.past_bed <= 0.0f ? 1 : 0;
        }
        // r3 A and D: UV = (thickness, the sea's look); r4: signed.
        out.uv.insert(out.uv.end(), {level - ground, w.sea});
        out.uv2.insert(out.uv2.end(), {0.0f, w.stain});  // r22 (water): UV2.y the channel's stained share
        out.white.push_back(w.white);
        out.edge.push_back(0.0f);
        // r10 (item 1): COLOR.b 1 at a pool's outlet: the shader holds the
        // depth there at a lip's, so the surface over the falling ground
        // fades out as a thin sheen over the white water, not as a deep box.
        out.rim.push_back(w.outlet ? 1.0f : 0.0f);
        return id;
    };
    for (int r = 0; r + 1 < rows; ++r) {
        for (int c = 0; c + 1 < cols; ++c) {
            const std::int32_t a = vertex(c, r);
            const std::int32_t b = vertex(c + 1, r);
            const std::int32_t d = vertex(c + 1, r + 1);
            const std::int32_t e = vertex(c, r + 1);
            // r5 (finding 4): no triangle mixes a pool's level with another
            // level (two pools, or a pool and a channel): it stood as a
            // sheet up a rock face or bulged the pool's surface.
            auto flat_ok = [&](int c1, int r1, int c2, int r2, int c3, int r3) {
                const InlandVertex& v1 = at_iv(c1, r1);
                const InlandVertex& v2 = at_iv(c2, r2);
                const InlandVertex& v3 = at_iv(c3, r3);
                return !(v1.pool || v2.pool || v3.pool) || (v1.level == v2.level && v2.level == v3.level);
            };
            if (a >= 0 && b >= 0 && d >= 0 && flat_ok(c, r, c + 1, r, c + 1, r + 1)) {
                tri(out.indices, out.positions, static_cast<std::uint32_t>(a), static_cast<std::uint32_t>(b), static_cast<std::uint32_t>(d));
            }
            if (a >= 0 && d >= 0 && e >= 0 && flat_ok(c, r, c + 1, r + 1, c, r + 1)) {
                tri(out.indices, out.positions, static_cast<std::uint32_t>(a), static_cast<std::uint32_t>(d), static_cast<std::uint32_t>(e));
            }
        }
    }
    return out;
}

GroundAtlas ground_atlas(const WaterModel& m, const GroundField& drawn) {
    GroundAtlas a;
    const int v = drawn.layout.n;
    if (v < 2 || m.grid.v != v || drawn.heights.size() != static_cast<std::size_t>(v) * static_cast<std::size_t>(v)) {
        return a;
    }
    a.per = std::max(1, static_cast<int>(LEVEL_TILE_M * 1000 / m.grid.s_mm));
    a.tiles = (v - 1 + a.per - 1) / a.per;
    std::vector<std::uint8_t> want(static_cast<std::size_t>(a.tiles) * static_cast<std::size_t>(a.tiles), 0);
    auto mark_mm = [&](std::int64_t lx, std::int64_t lz, std::int64_t hx, std::int64_t hz) {
        const std::int64_t span = static_cast<std::int64_t>(a.per) * m.grid.s_mm;
        const int tx0 = static_cast<int>(std::clamp<std::int64_t>(fdiv(lx - m.grid.origin_mm, span), 0, a.tiles - 1));
        const int tx1 = static_cast<int>(std::clamp<std::int64_t>(fdiv(hx - m.grid.origin_mm, span), 0, a.tiles - 1));
        const int tz0 = static_cast<int>(std::clamp<std::int64_t>(fdiv(lz - m.grid.origin_mm, span), 0, a.tiles - 1));
        const int tz1 = static_cast<int>(std::clamp<std::int64_t>(fdiv(hz - m.grid.origin_mm, span), 0, a.tiles - 1));
        for (int tz = tz0; tz <= tz1; ++tz) {
            for (int tx = tx0; tx <= tx1; ++tx) {
                want[static_cast<std::size_t>(tz) * static_cast<std::size_t>(a.tiles) + static_cast<std::size_t>(tx)] = 1;
            }
        }
    };
    // Tiles with a level (the level grid's tiles are of the same size) and with a ribbon.
    for (int ty = 0; ty < m.levels.tiles; ++ty) {
        for (int tx = 0; tx < m.levels.tiles; ++tx) {
            if (m.levels.slot[static_cast<std::size_t>(ty) * static_cast<std::size_t>(m.levels.tiles) + static_cast<std::size_t>(tx)] >= 0) {
                const std::int64_t span = static_cast<std::int64_t>(m.levels.per) * m.grid.s_mm;
                mark_mm(m.grid.origin_mm + tx * span - m.grid.s_mm, m.grid.origin_mm + ty * span - m.grid.s_mm,
                        m.grid.origin_mm + (tx + 1) * span + m.grid.s_mm, m.grid.origin_mm + (ty + 1) * span + m.grid.s_mm);
            }
        }
    }
    for (const Piece& p : m.net.pieces) {
        if (p.kind == PieceKind::channel) {
            continue;
        }
        const std::int64_t reach = std::max(p.w_in, p.w_out) / 2 + RIBBON_REACH_MM + m.grid.s_mm;
        std::int64_t lx = p.p[0].x, hx = p.p[0].x, lz = p.p[0].z, hz = p.p[0].z;
        for (const PointMm& q : p.p) {
            lx = std::min(lx, q.x);
            hx = std::max(hx, q.x);
            lz = std::min(lz, q.z);
            hz = std::max(hz, q.z);
        }
        mark_mm(lx - reach, lz - reach, hx + reach, hz + reach);
    }
    int count = 0;
    a.index.assign(want.size(), 0.0f);
    for (std::size_t t = 0; t < want.size(); ++t) {
        if (want[t] != 0) {
            a.index[t] = static_cast<float>(++count);
        }
    }
    a.cols = 64;
    while ((count + a.cols - 1) / a.cols * (a.per + 1) > 16384) {
        a.cols *= 2;
    }
    a.rows = std::max(1, (count + a.cols - 1) / a.cols);
    const int w = a.width();
    a.atlas.assign(static_cast<std::size_t>(w) * static_cast<std::size_t>(a.height()), 0.0f);
    for (std::size_t t = 0; t < want.size(); ++t) {
        if (want[t] == 0) {
            continue;
        }
        const int slot = static_cast<int>(a.index[t]) - 1;
        const int tx = static_cast<int>(t % static_cast<std::size_t>(a.tiles));
        const int tz = static_cast<int>(t / static_cast<std::size_t>(a.tiles));
        const int bx = (slot % a.cols) * (a.per + 1);
        const int bz = (slot / a.cols) * (a.per + 1);
        for (int j = 0; j <= a.per; ++j) {
            for (int i = 0; i <= a.per; ++i) {
                const int xf = std::min(v - 1, tx * a.per + i);
                const int zf = std::min(v - 1, tz * a.per + j);
                a.atlas[static_cast<std::size_t>(bz + j) * static_cast<std::size_t>(w) + static_cast<std::size_t>(bx + i)] =
                    drawn.heights[static_cast<std::size_t>(zf) * static_cast<std::size_t>(v) + static_cast<std::size_t>(xf)];
            }
        }
    }
    return a;
}

std::optional<float> atlas_ground(const GroundAtlas& a, const GroundField& drawn, float X, float Z) {
    if (a.tiles == 0) {
        return std::nullopt;
    }
    const float fx = (X - drawn.layout.origin) / drawn.layout.spacing;
    const float fz = (Z - drawn.layout.origin) / drawn.layout.spacing;
    const float per = static_cast<float>(a.per);
    const float tx = std::floor(fx / per);
    const float tz = std::floor(fz / per);
    if (tx < 0.0f || tz < 0.0f || tx >= static_cast<float>(a.tiles) || tz >= static_cast<float>(a.tiles)) {
        return std::nullopt;
    }
    const float slot = a.index[static_cast<std::size_t>(tz) * static_cast<std::size_t>(a.tiles) + static_cast<std::size_t>(tx)] - 1.0f;
    if (slot < 0.0f) {
        return std::nullopt;
    }
    const float lx = fx - tx * per;
    const float lz = fz - tz * per;
    const float ix = std::clamp(std::floor(lx), 0.0f, per - 1.0f);
    const float iz = std::clamp(std::floor(lz), 0.0f, per - 1.0f);
    const float u = lx - ix;
    const float w = lz - iz;
    const int s = static_cast<int>(slot);
    const int bx = (s % a.cols) * (a.per + 1) + static_cast<int>(ix);
    const int bz = (s / a.cols) * (a.per + 1) + static_cast<int>(iz);
    auto h = [&](int dx, int dz) {
        return a.atlas[static_cast<std::size_t>(bz + dz) * static_cast<std::size_t>(a.width()) + static_cast<std::size_t>(bx + dx)];
    };
    const float h00 = h(0, 0);
    const float h11 = h(1, 1);
    return u >= w ? h00 + u * (h(1, 0) - h00) + w * (h11 - h(1, 0)) : h00 + w * (h(0, 1) - h00) + u * (h11 - h(0, 1));
}

SeaGrid sea_grid(float map_side_m, float outer_half_m) {
    SeaGrid g;
    const float cell = std::max(128.0f, map_side_m / 128.0f);
    const float inner = std::ceil((0.5f * map_side_m + 2048.0f) / cell) * cell;
    std::vector<float> half;  // 0 .. outer
    for (float x = 0.0f; x < inner; x += cell) {
        half.push_back(x);
    }
    float x = inner;
    float st = cell;
    half.push_back(x);
    while (x < outer_half_m) {
        st *= 1.5f;
        x = std::min(outer_half_m, x + st);
        half.push_back(x);
    }
    for (std::size_t i = half.size(); i-- > 1;) {
        g.xs.push_back(-half[i]);
    }
    g.xs.insert(g.xs.end(), half.begin(), half.end());
    const std::size_t n = g.xs.size();
    g.positions.reserve(3 * n * n);
    for (std::size_t j = 0; j < n; ++j) {
        for (std::size_t i = 0; i < n; ++i) {
            g.positions.insert(g.positions.end(), {g.xs[i], 0.0f, g.xs[j]});
        }
    }
    for (std::size_t j = 0; j + 1 < n; ++j) {
        for (std::size_t i = 0; i + 1 < n; ++i) {
            const auto a = static_cast<std::uint32_t>(j * n + i);
            const auto b = static_cast<std::uint32_t>(j * n + i + 1);
            const auto c = static_cast<std::uint32_t>((j + 1) * n + i + 1);
            const auto d = static_cast<std::uint32_t>((j + 1) * n + i);
            tri(g.indices, g.positions, a, b, c);
            tri(g.indices, g.positions, a, c, d);
        }
    }
    return g;
}

SeaTexture sea_texture(const WaterModel& m, const FieldMm& uncarved, const GroundField& drawn) {
    SeaTexture out;
    const int v = drawn.layout.n;
    if (v < 2 || drawn.heights.size() != static_cast<std::size_t>(v) * static_cast<std::size_t>(v)) {
        return out;
    }
    out.step = 1;
    while (v / out.step > 4096) {
        out.step *= 2;
    }
    out.size = v / out.step;
    out.rg.assign(static_cast<std::size_t>(out.size) * static_cast<std::size_t>(out.size) * 2, 0);
    const bool water = m.grid.v == v && m.levels.tiles > 0;
    for (int y = 0; y < out.size; ++y) {
        for (int x = 0; x < out.size; ++x) {
            double depth = 0.0;
            float w = 1.0f;
            for (int by = 0; by < out.step; ++by) {
                for (int bx = 0; bx < out.step; ++bx) {
                    const int xf = x * out.step + bx;
                    const int yf = y * out.step + by;
                    depth += std::max(0.0, -static_cast<double>(drawn.heights[static_cast<std::size_t>(yf) * static_cast<std::size_t>(v) +
                                                                              static_cast<std::size_t>(xf)]));
                    if (water && m.level_at_vertex(xf, yf) != NO_LEVEL) {
                        const InlandVertex iv = inland_vertex(m, uncarved, xf, yf);
                        if (iv.drawn) {
                            w = std::min(w, iv.sea_w);
                        }
                    }
                }
            }
            depth /= static_cast<double>(out.step * out.step);
            const double e = std::sqrt(std::min(1.0, depth / static_cast<double>(SEA_DEPTH_MAX_M)));
            const std::size_t k = 2 * (static_cast<std::size_t>(y) * static_cast<std::size_t>(out.size) + static_cast<std::size_t>(x));
            out.rg[k] = static_cast<std::uint8_t>(std::lround(e * 255.0));
            out.rg[k + 1] = static_cast<std::uint8_t>(std::lround(static_cast<double>(w) * 255.0));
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

float ribbon_depth_m(std::int64_t w_mm) noexcept {
    return std::clamp(0.06f + 0.03f * static_cast<float>(w_mm) / 1000.0f, 0.06f, 0.25f);
}

float trickle_wobble_m(float s) noexcept {
    return RIBBON_WOBBLE_M * (0.65f * std::sin(0.61f * s) + 0.35f * std::sin(1.73f * s + 1.1f));
}

float trickle_width_factor(float s) noexcept {
    return RIBBON_TRICKLE_WIDTH * (1.0f + RIBBON_TRICKLE_VARY * (0.6f * std::sin(0.43f * s + 0.7f) + 0.4f * std::sin(1.31f * s + 2.3f)));
}

RibbonSection ribbon_across(PointMm c, std::array<float, 2> normal, std::int64_t hw, float opacity, const GroundFn& ground,
                            int lod, std::optional<float> level, bool narrow, float depth_factor, float reach_min_m,
                            std::optional<float> top_m, bool cap_low_bank) {
    RibbonSection s;
    const float cx = static_cast<float>(c.x) / 1000.0f;
    const float cz = static_cast<float>(c.z) / 1000.0f;
    std::array<std::int64_t, 5> offs{};
    std::array<float, 5> a{};
    std::array<float, 5> taper{};
    if (lod == 0 && narrow) {
        offs = {-(hw + RIBBON_EDGE_MM), -hw, hw, hw + RIBBON_EDGE_MM, 0};
        a = {0.0f, 1.0f, 1.0f, 0.0f, 0.0f};
        taper = {-0.3f, 1.0f, 1.0f, -0.3f, 0.0f};
        s.count = 4;
    } else if (lod == 0) {
        offs = {-(hw + RIBBON_EDGE_MM), -hw, 0, hw, hw + RIBBON_EDGE_MM};
        a = {0.0f, 1.0f, 1.0f, 1.0f, 0.0f};
        // r5 (finding 3): level across the stream to +-hw (0.5 there before:
        // the surface stood as a crown across a wide stream).
        taper = {-0.3f, 1.0f, 1.0f, 1.0f, -0.3f};
        s.count = 5;
    } else {
        offs = {-(hw + RIBBON_EDGE_MM), 0, hw + RIBBON_EDGE_MM, 0, 0};
        a = {0.0f, 1.0f, 0.0f, 0.0f, 0.0f};
        taper = {-0.3f, 1.0f, -0.3f, 0.0f, 0.0f};
        s.count = 3;
    }
    const float gc = ground(cx, cz);
    float depth = lod == 0 ? ribbon_depth_m(2 * hw) : std::max(ribbon_depth_m(2 * hw), RIBBON_LIFT_LOD1_M);
    depth = RIBBON_MEET_M + (depth - RIBBON_MEET_M) * std::clamp(depth_factor, 0.0f, 1.0f);  // r5: over other water
    float L = (level ? std::max(*level, gc) : gc) + depth;  // the water at the centre (r3 C, r4)
    if (top_m && L > *top_m) {
        // r14 (round 10b): the never-rising surface is a ceiling: where the
        // drawn ground at the centre stands over the held surface less the
        // depth (a canyon floor between grid vertices, a bed's rounding),
        // the water is shallower there, not higher (T129).
        L = std::max(*top_m, gc + RIBBON_TOP_MIN_M);
    }
    // r6 (headset feedback 4, A): the soft edges. Level across to +-hw, then
    // on to where a bank reaches the surface and one step under it; where no
    // bank rises within the reach the surface thins to the ground there.
    // r10: a sunk stream's edge reaches its banks (reach_min_m).
    const float reach = std::max(reach_min_m, std::clamp(RIBBON_EDGE_RUN * depth, static_cast<float>(RIBBON_EDGE_MM) / 1000.0f,
                                                         static_cast<float>(RIBBON_REACH_MM) / 1000.0f));
    const float hwm = static_cast<float>(hw) / 1000.0f;
    // r21: on a side whose soft edge finds no bank within the reach (a low
    // bank), the +-hw vertex stands no more than the stream's depth over its
    // own ground: the side falls to the ground from +-hw instead of running
    // level out over the bank (r18 B's level side).
    std::array<bool, 2> low_bank{false, false};
    if (cap_low_bank && lod == 0 && reach_min_m <= 0.0f) {
        for (int sd = 0; sd < 2; ++sd) {
            const float sg = sd == 0 ? -1.0f : 1.0f;
            bool found = false;
            const float step = reach / static_cast<float>(RIBBON_EDGE_STEPS);
            for (int k = 1; k <= RIBBON_EDGE_STEPS && !found; ++k) {
                const float ok = hwm + step * static_cast<float>(k);
                found = ground(cx + normal[0] * sg * ok, cz + normal[1] * sg * ok) >= L;
            }
            low_bank[static_cast<std::size_t>(sd)] = !found;
        }
    }
    for (int i = 0; i < s.count; ++i) {
        float o = static_cast<float>(offs[static_cast<std::size_t>(i)]) / 1000.0f;
        float y = L;
        if (o != 0.0f && taper[static_cast<std::size_t>(i)] > 0.0f && low_bank[o < 0.0f ? 0 : 1]) {
            y = std::min(L, ground(cx + normal[0] * o, cz + normal[1] * o) + depth);
        }
        float al = a[static_cast<std::size_t>(i)];
        if (taper[static_cast<std::size_t>(i)] < 0.0f) {
            const float sg = o < 0.0f ? -1.0f : 1.0f;
            const float step = reach / static_cast<float>(RIBBON_EDGE_STEPS);
            float edge = hwm + reach;
            bool bank = false;
            for (int k = 1; k <= RIBBON_EDGE_STEPS; ++k) {
                const float ok = hwm + step * static_cast<float>(k);
                if (ground(cx + normal[0] * sg * ok, cz + normal[1] * sg * ok) >= L) {
                    edge = std::min(hwm + reach, ok + step);
                    bank = true;
                    break;
                }
            }
            o = sg * edge;
            const float ge = ground(cx + normal[0] * o, cz + normal[1] * o);
            y = std::min(L, ge - RIBBON_EDGE_UNDER_M);
            al = bank ? 1.0f : 0.0f;
        }
        const float x = cx + normal[0] * o;
        const float z = cz + normal[1] * o;
        const float gs = o == 0.0f ? gc : ground(x, z);
        s.pos[static_cast<std::size_t>(i)] = {x, y, z};
        s.alpha[static_cast<std::size_t>(i)] = al * opacity;
        s.off[static_cast<std::size_t>(i)] = o;
        s.thick[static_cast<std::size_t>(i)] = y - gs;
        s.edge[static_cast<std::size_t>(i)] = taper[static_cast<std::size_t>(i)] < 0.0f ? 1.0f : (o == 0.0f ? 0.0f : 0.5f);
    }
    s.surface = L;
    s.depth = depth;
    return s;
}

float drape_width_factor(float s_along, int side) noexcept {
    const float ph = side < 0 ? 0.0f : 1.7f;
    return 1.0f + DRAPE_WIDTH_VARY * (0.6f * std::sin(0.83f * s_along + ph) + 0.4f * std::sin(2.17f * s_along + 2.0f * ph + 0.5f));
}

RibbonSection ribbon_drape(const RibbonSection& lv, PointMm c, std::array<float, 2> normal, std::int64_t hw, float opacity,
                           const GroundFn& ground, int lod, bool narrow, float q, float wd, float surface, float s_along, float sunk) {
    RibbonSection s = lv;
    s.q = q;
    s.drape = std::clamp(wd, 0.0f, 1.0f);
    if (s.drape <= 0.0f) {
        return s;
    }
    const float cx = static_cast<float>(c.x) / 1000.0f;
    const float cz = static_cast<float>(c.z) / 1000.0f;
    const float lift = lod == 0 ? DRAPE_LIFT_M : RIBBON_LIFT_LOD1_M;
    const float gc = ground(cx, cz);
    const float fill = std::max(0.0f, surface - (gc + lift));
    const float w = s.drape;
    const std::int64_t extra = RIBBON_EDGE_MM + static_cast<std::int64_t>(std::lround(static_cast<double>(WHITE_EDGE_MM) * static_cast<double>(std::clamp(q, 0.0f, 1.0f))));
    // r8: each side's half width varies along the stream.
    auto vary = [&](int side) {
        const float f = 1.0f + w * (drape_width_factor(s_along, side) - 1.0f);
        return static_cast<std::int64_t>(std::lround(static_cast<double>(hw) * static_cast<double>(f)));
    };
    const std::int64_t hl = vary(-1);
    const std::int64_t hr = vary(1);
    std::array<std::int64_t, 5> offs{};
    std::array<float, 5> a{};
    if (lod == 0 && narrow) {
        offs = {-(hl + extra), -hl, hr, hr + extra, 0};
        a = {0.0f, 1.0f, 1.0f, 0.0f, 0.0f};
    } else if (lod == 0) {
        offs = {-(hl + extra), -hl, 0, hr, hr + extra};
        a = {0.0f, 1.0f, 1.0f, 1.0f, 0.0f};
    } else {
        offs = {-(hl + extra), 0, hr + extra, 0, 0};
        a = {0.0f, 1.0f, 0.0f, 0.0f, 0.0f};
    }
    const float sk = std::clamp(sunk, 0.0f, 1.0f);
    for (int i = 0; i < s.count; ++i) {
        const auto k = static_cast<std::size_t>(i);
        float od = static_cast<float>(offs[k]) / 1000.0f;
        if (sk > 0.0f && a[k] == 0.0f && std::fabs(lv.off[k]) > std::fabs(od)) {
            // r21: a sunk section's soft edge moves out to the bed's banks.
            od += sk * (lv.off[k] - od);
        }
        // 3.8 rule 3: on its own ground, at most 1:2 above the centre.
        float yd = od == 0.0f ? surface : drape_side_y(ground, cx, cz, normal, od, surface, lift, fill);
        if (sk > 0.0f && od != 0.0f) {
            if (a[k] == 0.0f) {
                // r21: the soft edge at the surface where it meets the bank
                // (the level form's), under the ground.
                const float ge = ground(cx + normal[0] * od, cz + normal[1] * od) - RIBBON_EDGE_UNDER_M;
                yd += sk * (std::min(surface, ge) - yd);
            } else {
                yd += sk * std::max(0.0f, surface - yd);  // r21: level on the sunk surface
            }
        }
        const float o = lv.off[k] + w * (od - lv.off[k]);
        const float x = cx + normal[0] * o;
        const float z = cz + normal[1] * o;
        float y = lv.pos[k][1] + w * (yd - lv.pos[k][1]);
        if (od == 0.0f && lv.off[k] == 0.0f) {
            y = surface;  // the centre: the never-rising surface itself (T129)
        }
        if (a[k] == 0.0f && lod == 0) {
            // r10 (headset feedback 6): a soft edge always ends under the
            // ground (blended, it stood up to 0.1 m over it with some alpha).
            y = std::min(y, ground(x, z) - RIBBON_EDGE_UNDER_M);
        }
        s.pos[k] = {x, y, z};
        s.off[k] = o;
        s.alpha[k] = lv.alpha[k] + w * (a[k] * opacity - lv.alpha[k]);
        s.thick[k] = y - (o == 0.0f ? gc : ground(x, z));
    }
    s.surface = surface;
    return s;
}

bool ribbon_narrow(const Piece& p) noexcept { return p.kind == PieceKind::ribbon && ribbon_band(p) == 0; }

float lod_surface(const GroundField& field, float X, float Z, int k) {
    if (k <= 0) {
        return ground_drawn(field, X, Z);
    }
    const Layout& fl = field.layout;
    const float sp = fl.spacing;
    const float half = static_cast<float>(fl.n / 2);
    const float st = static_cast<float>(1 << k);
    const float u = (X / sp + half) / st;
    const float v = (Z / sp + half) / st;
    const int i = static_cast<int>(std::floor(u));
    const int j = static_cast<int>(std::floor(v));
    const float fu = u - static_cast<float>(i);
    const float fv = v - static_cast<float>(j);
    auto h = [&](int a, int b) {
        const int x = std::clamp(static_cast<int>(static_cast<float>(a) * st), 0, fl.n - 1);
        const int y = std::clamp(static_cast<int>(static_cast<float>(b) * st), 0, fl.n - 1);
        return field.heights[static_cast<std::size_t>(y) * static_cast<std::size_t>(fl.n) + static_cast<std::size_t>(x)];
    };
    const float h00 = h(i, j), h10 = h(i + 1, j), h01 = h(i, j + 1), h11 = h(i + 1, j + 1);
    return (h00 + (h10 - h00) * fu) * (1.0f - fv) + (h01 + (h11 - h01) * fu) * fv;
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

std::int32_t ribbon_successor(const RiverNet& net, const Piece& p) { return successor(net, p); }

std::int32_t ribbon_main_piece(const RiverNet& net, std::uint32_t k) { return main_piece(net, k); }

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
    // One piece's sections across, not yet simplified or emitted.
    struct PieceSecs {
        std::vector<std::pair<PointMm, PieceHit>> secs;
        std::vector<char> dropped;
        std::vector<float> dist;
        std::vector<float> s_at;
        std::vector<float> cover;
        std::vector<float> wlev;
        std::vector<RibbonSection> rs;
        std::vector<WaterStone> stones;  // r6.4 (LOD 0)
        std::vector<float> sink;         // r10: the sink weight per section
        std::vector<char> sheet;         // r9: drawn by the white sheet, not the strip (LOD 0)
        std::vector<WhiteSec> white;     // r9: the sections handed to the sheet (LOD 0)
    };
    auto build = [&](const std::uint32_t pi) -> PieceSecs {
        const Piece& p = m.net.pieces[pi];
        const bool entry = p.kind == PieceKind::entry;
        const bool narrow = ribbon_narrow(p);
        // r4: a tributary's piece (not its cell's main piece) ends at the
        // cell's centre P_2, where it meets the main strip, at its own width;
        // before, it ran on beside the main strip to P_4 widening to the main
        // stream's width (a second sheet beside the stream).
        const bool tributary = p.kind == PieceKind::ribbon && main_piece(m.net, p.cell) != static_cast<std::int32_t>(pi);
        const bool source = p.kind == PieceKind::ribbon && p.in == InKind::source;
        auto secs = sections_with_hits(p, m.grid, lod);
        if (entry || tributary) {
            std::erase_if(secs, [](const auto& s) { return s.second.j >= 2; });
            secs.emplace_back(p.p[2], hit_on(p, 2, p.p[2]));
        }
        const std::size_t ns = secs.size();
        std::vector<char> dropped(ns, 0);
        std::vector<float> dist(ns, 0.0f);  // along the path from the first section, m
        // r5 (finding 2): how much of other water covers each section's
        // centre (0 to 1): the water under it deepening from 0 to
        // RIBBON_XFADE_M, times how much of that water is drawn there (a
        // pool's outlet fades out). The ribbon fades out over it and its depth
        // shrinks to meet that surface; it is dropped only where fully
        // covered. Before, it faded over 4 m before the water's edge and back
        // in over 2 m after a pool, while the other water was still thin and
        // clear there: a gap at every join and pool outlet.
        std::vector<float> cover(ns, 0.0f);
        std::vector<float> wlev(ns, 0.0f);
        for (std::size_t i = 0; i < ns; ++i) {
            const PointMm q = secs[i].first;
            const float X = static_cast<float>(q.x) / 1000.0f;
            const float Z = static_cast<float>(q.z) / 1000.0f;
            if (!entry) {
                const WaterModel::Cover wc = m.water_cover(field, X, Z);
                if (wc.level) {
                    const float under = *wc.level - (ground(X, Z) + lift - RIBBON_LIFT_M);
                    cover[i] = wc.vis * std::clamp(under / RIBBON_XFADE_M, 0.0f, 1.0f);
                    wlev[i] = *wc.level;
                }
                if (cover[i] >= 0.999f) {
                    dropped[i] = 1;
                }
                // r4: where the cut stopped at CUT_MAX_MM the stream's level
                // lies under the ground: not drawn (it would climb the hump).
                // r6 (headset feedback 4, D): not with the drawn surface
                // (rl_surf), which is never under the ground.
                const std::int64_t rl = m.ribbon_level_mm(pi, secs[i].second);
                if (cover[i] <= 0.0f && rl != NO_LEVEL && !m.ribbon_surface_m(pi, secs[i].second) &&
                    ground(X, Z) > m.relief.map(static_cast<float>(rl) / 1000.0f) + 0.10f) {
                    dropped[i] = 1;
                }
                if (dropped[i] != 0) {
                    // r3 E: not where an entry's channel is still fading in
                    // (before its P_1): the strip runs on into the entry's own.
                    const NearPiece np = m.nearest(q, true, false);
                    if (np.piece >= 0 && m.net.pieces[static_cast<std::size_t>(np.piece)].kind == PieceKind::entry &&
                        np.hit.j * np.hit.b + np.hit.a < np.hit.b) {
                        dropped[i] = 0;
                    }
                }
            }
            if (i > 0) {
                const PointMm r = secs[i - 1].first;
                dist[i] = dist[i - 1] + static_cast<float>(std::sqrt(static_cast<double>(sq(q.x - r.x) + sq(q.z - r.z)))) / 1000.0f;
            }
        }
        // r10 (headset feedback 6, item 1): the strip ends on the first
        // fully covered section, drawn at alpha 0 on the other water's
        // level, never on a cut edge at the last partly covered one.
        if (!entry) {
            std::vector<char> keep_edge(ns, 0);
            for (std::size_t i = 0; i < ns; ++i) {
                if (dropped[i] != 0 && cover[i] >= 0.999f &&
                    ((i > 0 && dropped[i - 1] == 0) || (i + 1 < ns && dropped[i + 1] == 0))) {
                    keep_edge[i] = 1;
                }
            }
            for (std::size_t i = 0; i < ns; ++i) {
                if (keep_edge[i] != 0) {
                    dropped[i] = 0;
                }
            }
        }
        // r5 (finding 6): a narrow stream's centre seeks the lowest ground
        // within RIBBON_SEEK_M across (a small cost per metre off the line),
        // smoothed along, 0 within 2 m of the piece's ends so pieces still
        // join; plus a wobble continuous along the net (s).
        std::vector<float> shift(ns, 0.0f);
        std::vector<float> s_at(ns, 0.0f);
        for (std::size_t i = 0; i < ns; ++i) {
            float sa = pi < m.piece_s0.size() ? m.piece_s0[pi] : 0.0f;
            const PieceHit& h = secs[i].second;
            for (int j = 0; j < h.j && pi < m.piece_seg.size(); ++j) {
                sa += m.piece_seg[pi][static_cast<std::size_t>(j)];
            }
            if (pi < m.piece_seg.size()) {
                sa += m.piece_seg[pi][static_cast<std::size_t>(h.j)] * static_cast<float>(static_cast<double>(h.a) / static_cast<double>(h.b));
            }
            s_at[i] = sa;
        }
        if (narrow && lod == 0 && ns > 2) {
            std::vector<float> best(ns, 0.0f);
            for (std::size_t i = 0; i < ns; ++i) {
                const auto t = section_dir(m.net, p, secs[i].second);
                const float X = static_cast<float>(secs[i].first.x) / 1000.0f;
                const float Z = static_cast<float>(secs[i].first.z) / 1000.0f;
                float bo = 0.0f;
                float bh = ground(X, Z);
                for (int k = -6; k <= 6; ++k) {
                    const float o = RIBBON_SEEK_M * static_cast<float>(k) / 6.0f;
                    const float hgt = ground(X + t[1] * o, Z - t[0] * o) + 0.05f * std::fabs(o);
                    if (hgt < bh) {
                        bh = hgt;
                        bo = o;
                    }
                }
                best[i] = bo;
            }
            for (int pass = 0; pass < 3; ++pass) {
                std::vector<float> sm(best);
                for (std::size_t i = 1; i + 1 < ns; ++i) {
                    sm[i] = 0.25f * best[i - 1] + 0.5f * best[i] + 0.25f * best[i + 1];
                }
                best.swap(sm);
            }
            const float total = dist.back();
            for (std::size_t i = 0; i < ns; ++i) {
                const float end = std::clamp(std::min(dist[i], total - dist[i]) / 2.0f, 0.0f, 1.0f);
                // Not over other water: there the strip keeps to its line and meets it.
                shift[i] = (best[i] * end + trickle_wobble_m(s_at[i])) * (1.0f - std::min(1.0f, 4.0f * cover[i]));
            }
        }
        // Every section across (not yet emitted).
        std::vector<RibbonSection> rs(ns);
        std::vector<float> ops(ns, 0.0f);  // r9: each section's opacity
        std::vector<std::array<float, 2>> tang(ns);
        std::vector<std::array<float, 5>> centre(ns);  // r6.4: x, z, left x, left z, half width (m)
        std::vector<float> sinkv(ns, 0.0f);            // r10: each section's sink weight
        std::vector<float> wetv(ns, 0.0f);             // r21: a sunk section's wet half width (m)
        std::vector<float> scalev(ns, 1.0f);           // r21: the share of its bed carved
        // r10 (item 1): a section under other water keeps its centre and q
        // for the white sheet, which runs on under that surface.
        std::vector<char> under(ns, 0);
        for (std::size_t i = 0; i < ns; ++i) {
            if (dropped[i] != 0) {
                if (lod == 0 && !entry && cover[i] >= 0.999f) {
                    const PieceHit& h = secs[i].second;
                    tang[i] = section_dir(m.net, p, h);
                    const std::int64_t hwu = (tributary ? p.w_in : width_at(p, h)) / 2;
                    centre[i] = {static_cast<float>(secs[i].first.x) / 1000.0f, static_cast<float>(secs[i].first.z) / 1000.0f, tang[i][1], -tang[i][0],
                                 static_cast<float>(hwu) / 1000.0f};
                    rs[i].q = m.ribbon_white(pi, h);
                    under[i] = 1;
                }
                continue;
            }
            const PieceHit& h = secs[i].second;
            float op = piece_opacity(p, h);
            float depth_factor = 1.0f;
            if (entry) {
                const float q = static_cast<float>(static_cast<double>(h.j * h.b + h.a) / static_cast<double>(4 * h.b));
                op = std::clamp(1.0f - 2.0f * q, 0.0f, 1.0f);
                depth_factor = op;  // r5 (finding 3): meets the channel's level as it fades
            } else {
                // r6 (headset feedback 4, D): a stream into (or out of) a lake
                // or the sea no longer fades over half its piece before the
                // water is there (a dry gap at shallow mouths); it fades with
                // the water's cover, and only its end section, where that
                // water does not cover it, is clear.
                op = 1.0f;
                if (cover[i] < 0.5f && ((p.fade_out && i + 1 == ns) || (p.fade_in && i == 0))) {
                    op = 0.0f;
                }
                op *= cover[i] >= 0.999f ? 0.0f : 1.0f - cover[i];
                depth_factor = 1.0f - cover[i];
                if (tributary && !dist.empty()) {
                    op *= std::clamp((dist.back() - dist[i]) / RIBBON_FADE_M, 0.0f, 1.0f);
                }
            }
            float grow = 1.0f;
            if (source) {
                grow = std::clamp(dist[i] / SPRING_M, 0.0f, 1.0f);  // r4: the spring
                op *= grow;
            }
            if (narrow) {
                op *= RIBBON_TRICKLE_ALPHA;  // r5 (finding 6): a trickle
                grow *= trickle_width_factor(s_at[i]);
            }
            tang[i] = section_dir(m.net, p, h);
            const std::array<float, 2> left = {tang[i][1], -tang[i][0]};
            const std::int64_t hw = static_cast<std::int64_t>(static_cast<float>((tributary ? p.w_in : width_at(p, h)) / 2) * grow);
            const std::int64_t lv = m.ribbon_level_mm(pi, h);
            std::optional<float> level = lv == NO_LEVEL ? std::nullopt : std::optional<float>(m.relief.map(static_cast<float>(lv) / 1000.0f));
            // r6 (headset feedback 4, B and D): the drawn surface less the
            // depth ribbon_across adds back: never rising, never under the ground.
            if (const std::optional<float> sf = m.ribbon_surface_m(pi, h)) {
                level = *sf - ribbon_depth_m(tributary ? p.w_in : width_at(p, h));
            }
            PointMm c = secs[i].first;
            if (shift[i] != 0.0f) {
                // The water's thickness over the ground is kept where the line moves.
                const float X = static_cast<float>(c.x) / 1000.0f;
                const float Z = static_cast<float>(c.z) / 1000.0f;
                const float g0 = ground(X, Z);
                c.x += static_cast<std::int64_t>(std::lround(left[0] * shift[i] * 1000.0f));
                c.z += static_cast<std::int64_t>(std::lround(left[1] * shift[i] * 1000.0f));
                const float g1 = ground(static_cast<float>(c.x) / 1000.0f, static_cast<float>(c.z) / 1000.0f);
                if (level) {
                    level = std::max(*level, g0) - g0 + g1;
                }
            }
            if (cover[i] > 0.0f && (!level || wlev[i] <= *level)) {
                // r5: over other water the strip's level meets that surface.
                // r15: only down to it. A strip lifted toward a higher water
                // that is only partly drawn (a pool's outlet fading, cover
                // about 0.5) stood up to 1 m over its own bed in the air (T122,
                // the check world's pieces 244, 361, 368, 388); under a higher
                // water the strip keeps its own level and fades with the cover.
                level = level ? *level + (wlev[i] - *level) * cover[i] : wlev[i];
            } else if (cover[i] > 0.0f) {
                depth_factor = 1.0f;  // r15: and its full depth, so its centre stays on its surface
            }
            ops[i] = op;
            // r10 (item 3): a sunk stream's strip runs level to its banks.
            float reach_min = 0.0f;
            const WaterModel::SunkBed sb = m.sunk_bed(pi, h);
            if (sb.sigma > 0.0f && !narrow) {
                sinkv[i] = sb.sigma;
                scalev[i] = sb.scale;
                // r21: a bed carved in part (sb.scale) is wet only that share of its depth up its walls.
                wetv[i] = (static_cast<float>(sb.floor_mm) + sb.run * sb.scale * static_cast<float>(sb.surf_mm - sb.bed_mm)) / 1000.0f;
                const float kr = m.relief.identity() ? 1.0f : m.relief.k;
                const float up_mm = static_cast<float>(sb.surf_mm - sb.bed_mm) + SINK_FREEBOARD_M / kr * 1000.0f;
                reach_min = (static_cast<float>(sb.floor_mm - hw) + sb.run * up_mm) / 1000.0f + 0.5f;
            }
            if (!narrow && m.canyon_floor_mm(pi, h) != NO_LEVEL) {
                // r14 (round 10b): a held stream's canyon floor lies the
                // strip's depth under its surface out to the floor's width
                // (hw + max(CANYON_FLOOR_MM, 1.5 s)), so the water fills the
                // floor to its walls (1:1, drawn): the soft edge reaches the
                // wall, not thinning down to the floor half way (T134).
                // r19: the floor's own half width there (narrowing at the ends).
                const std::int64_t f = m.canyon_half_mm(pi, h);
                reach_min = std::max(reach_min, static_cast<float>(f - hw) / 1000.0f + 2.0f * ribbon_depth_m(2 * hw) + 0.5f);
            }
            std::optional<float> top;
            if (cover[i] <= 0.0f && shift[i] == 0.0f && lod == 0) {
                top = m.ribbon_surface_m(pi, h);
            }
            rs[i] = ribbon_across(c, left, hw, op, ground, lod, level, narrow, depth_factor, reach_min, top, m.bed_r21);
            // r6 (6.1, 6.2): the white share and, from q 0.2 to 0.5, the
            // draped form: on the ground, not level (none over other water).
            const float q = m.ribbon_white(pi, h);
            const float wd = drape_weight(q) * (1.0f - cover[i]);
            rs[i].q = q;
            if (wd > 0.0f) {
                const float gc = ground(static_cast<float>(c.x) / 1000.0f, static_cast<float>(c.z) / 1000.0f);
                const float lift_d = lod == 0 ? DRAPE_LIFT_M : RIBBON_LIFT_LOD1_M;
                float yc = gc + rs[i].depth + wd * (lift_d - rs[i].depth);
                if (level) {
                    yc = std::max(yc, *level + rs[i].depth);
                }
                if (top) {
                    // r15 (round 2): the never-rising surface is the draped
                    // form's ceiling too: where the ground under a held run
                    // stands within the lift of its surface (a perched pool's
                    // rim, the check world's piece 110), the sheet thins
                    // rather than standing over the surface (T129).
                    yc = std::min(yc, std::max(*top, gc + RIBBON_TOP_MIN_M));
                }
                rs[i] = ribbon_drape(rs[i], c, left, hw, op, ground, lod, narrow, q, wd, yc, s_at[i], m.bed_r21 ? sinkv[i] : 0.0f);
            }

            // r14 (headset feedback 10, item 2): the foam the strip shows
            // runs up into the clear water above a rapid (q carried upstream,
            // rl_white_up), so clear and white water meet over several metres
            // with the foam's own noisy front, not at a line where the rapid's
            // q starts (at a piece's first section).
            rs[i].white.fill(std::max(q, m.ribbon_white_up(pi, h)));
            // r14 (round 10b): and the joint's foam per vertex, as on pools
            // and channels: where a clear strip (a sunk slow reach) runs into
            // a rapid, the rapid's sheet comes out from under the strip's
            // level along the ground's triangles (a stepped line, Paul's
            // shot 3); white on both sides of that line hides it.
            if (lod == 0 && !m.white_joints.empty()) {
                for (int v = 0; v < rs[i].count; ++v) {
                    const auto& ps = rs[i].pos[static_cast<std::size_t>(v)];
                    float& wv = rs[i].white[static_cast<std::size_t>(v)];
                    wv = std::max(wv, m.joint_foam(ps[0], ps[2]));
                }
            }
            centre[i] = {static_cast<float>(c.x) / 1000.0f, static_cast<float>(c.z) / 1000.0f, left[0], left[1],
                         static_cast<float>(hw) / 1000.0f};
        }
        // r6.4: the stones along the strip (LOD 0): both banks at the drawn
        // half width and, where white, in the stream; their foam marks the
        // sections behind them white across the stone's part of the strip.
        std::vector<WaterStone> stones;
        if (lod == 0) {
            const std::uint64_t key = mix64(m.seed ^ 0x52494242ull ^ (static_cast<std::uint64_t>(pi) * 0x9E3779B97F4A7C15ull));
            std::vector<StonePoint> line;
            std::uint64_t run = 0;
            auto flush = [&]() {
                if (line.size() >= 2) {
                    std::vector<StoneFoam> foam;
                    stones_along(line, mix64(key + run), true, ground, [&m](float X, float Z) { return m.rocky_at(X, Z); }, stones, &foam);
                    // V3D-14 r10 (6.15): a soft wake per vertex (stone_wake),
                    // no longer q = 1 on the vertices behind the stone.
                    for (const StoneFoam& f : foam) {
                        const float tail = 2.0f * f.r + STONE_WAKE_TAIL_M;
                        const float head = f.r + STONE_WAKE_HEAD_M;
                        for (std::size_t i = 0; i < ns; ++i) {
                            if (dropped[i] != 0 || dist[i] < f.s0 - head) {
                                continue;
                            }
                            if (dist[i] > f.s0 + tail) {
                                break;
                            }
                            for (int v = 0; v < rs[i].count; ++v) {
                                float& sv = rs[i].stone[static_cast<std::size_t>(v)];
                                sv = std::max(sv, stone_wake(dist[i] - f.s0, rs[i].off[static_cast<std::size_t>(v)] - f.off, f.r, centre[i][4]));
                            }
                        }
                    }
                }
                line.clear();
                ++run;
            };
            for (std::size_t i = 0; i < ns; ++i) {
                if (dropped[i] != 0) {
                    flush();
                    continue;
                }
                StonePoint sp;
                sp.x = centre[i][0];
                sp.z = centre[i][1];
                sp.left = {centre[i][2], centre[i][3]};
                sp.half = centre[i][4];
                if (m.bed_r21 && sinkv[i] > 0.0f && rs[i].q >= DRAPE_FROM_Q) {
                    // r21: a white stream's bank stones at its bed's wet edge.
                    sp.half += sinkv[i] * std::max(0.0f, wetv[i] - sp.half);
                }
                sp.q = rs[i].q;
                sp.s = dist[i];
                line.push_back(sp);
            }
            flush();
        }
        // r9: at LOD 0 a white strip 1 m or wider is drawn by the sheet: the
        // strip fades out as the sheet fades in, and draws no section where
        // the sheet is full. The sections around the white part go to the sheet.
        std::vector<char> sheet(ns, 0);
        std::vector<WhiteSec> white;
        if (lod == 0 && !narrow && m.white_sheet) {
            std::vector<float> wf(ns, 0.0f);
            // r10 (item 1): the sheet's weight: the strip's white part, and
            // under other water (by its cover) the foam carried in from
            // above or out toward an outlet below, fading with q.
            std::vector<float> ws(ns, 0.0f);
            std::vector<float> qs(ns, 0.0f);
            for (std::size_t i = 0; i < ns; ++i) {
                if (dropped[i] == 0) {
                    wf[i] = sheet_weight(rs[i].drape);
                }
                if (dropped[i] == 0 || under[i] != 0) {
                    const float cv = under[i] != 0 ? 1.0f : cover[i];
                    const float qu = std::max(rs[i].q, cv * m.ribbon_white_up(pi, secs[i].second));
                    qs[i] = cv > 0.0f ? qu : rs[i].q;
                    ws[i] = std::max(dropped[i] == 0 ? wf[i] * ops[i] : 0.0f, cv * smoothstep01(SHEET_UNDER_Q0, SHEET_UNDER_Q1, qu));
                }
            }
            // r15 (headset feedback 11, item 4): white water into a lake, the
            // sea or a pool fades to that water within a few metres. Over
            // other water the sheet's whiteness and weight fall with the
            // distance run over it (JOINT_FADE_M) and with its depth there
            // (SHEET_FADE_DEPTH0_M to _1_M); the shader's foam noise breaks
            // the front up. The sheet never stands over that water's surface
            // (top, sheet_vertex). Before, it ran on at full white under the
            // water or over a bar's level: a white block with a hard outline.
            std::vector<float> top(ns, 1.0e30f);
            {
                float into = ns > 0 && (cover[0] >= 0.5f || under[0] != 0) ? JOINT_FADE_M : 0.0f;
                float q_in = 0.0f;  // the white arriving at the other water
                for (std::size_t i = 0; i < ns; ++i) {
                    const bool over = cover[i] > 0.0f || under[i] != 0;
                    if (!over) {
                        q_in = qs[i];
                        into = 0.0f;
                        continue;
                    }
                    if (i > 0) {
                        into += std::fabs(dist[i] - dist[i - 1]);
                    }
                    const float X = static_cast<float>(secs[i].first.x) / 1000.0f;
                    const float Z = static_cast<float>(secs[i].first.z) / 1000.0f;
                    const float depth = wlev[i] - ground(X, Z);
                    const float f = (1.0f - smoothstep01(0.0f, JOINT_FADE_M, into)) * (1.0f - smoothstep01(SHEET_FADE_DEPTH0_M, SHEET_FADE_DEPTH1_M, depth));
                    // The foam arriving runs on over the water as it fades
                    // (the accepted "rapid into the pool"), never a block.
                    const float base = std::max(qs[i], q_in);
                    const float cvv = under[i] != 0 ? 1.0f : cover[i];
                    qs[i] = base * f;
                    ws[i] = std::max(ws[i], cvv * smoothstep01(SHEET_UNDER_Q0, SHEET_UNDER_Q1, base)) * f;
                    top[i] = wlev[i];
                }
            }
            auto has = [&](std::size_t i) { return dropped[i] == 0 || under[i] != 0; };
            // r12 (headset feedback 8): a short clear stretch between two
            // white ones (a flatter step of a steep gully) is drawn by the
            // sheet too, so the white water is one sheet along the path, not
            // two with a strip at its own level, showing the bed, between them.
            for (std::size_t i = 0, a = ns; i < ns; ++i) {
                if (!has(i)) {
                    a = ns;
                    continue;
                }
                if (ws[i] < 0.5f) {
                    continue;
                }
                if (a != ns && i > a + 1 && dist[i] - dist[a] <= SHEET_BRIDGE_M) {
                    const float bw = std::min(ws[a], ws[i]);
                    const float bq = SHEET_BRIDGE_Q * std::min(qs[a], qs[i]);
                    for (std::size_t k = a + 1; k < i; ++k) {
                        ws[k] = std::max(ws[k], bw);
                        qs[k] = std::max(qs[k], bq);
                        if (dropped[k] == 0) {
                            wf[k] = std::max(wf[k], bw);
                        }
                    }
                }
                a = i;
            }
            const float anchor_x = static_cast<float>(p.p[2].x) / 1000.0f;
            const float anchor_z = static_cast<float>(p.p[2].z) / 1000.0f;
            const float base_speed = static_cast<float>(river_speed_mms(p.cls)) / 1000.0f;
            const float kind = static_cast<float>(ribbon_surface_kind(p));
            std::size_t last = ns;
            for (std::size_t i = 0; i < ns; ++i) {
                if (!has(i)) {
                    continue;
                }
                const bool near_white = ws[i] > 0.0f || (i > 0 && has(i - 1) && ws[i - 1] > 0.0f) || (i + 1 < ns && has(i + 1) && ws[i + 1] > 0.0f);
                if (!near_white) {
                    continue;
                }
                WhiteSec w;
                w.x = centre[i][0];
                w.z = centre[i][1];
                w.lx = centre[i][2];
                w.lz = centre[i][3];
                const float hwm = centre[i][4];
                const float wd = under[i] != 0 ? 0.0f : rs[i].drape;
                w.hl = hwm * (1.0f + wd * (drape_width_factor(s_at[i], -1) - 1.0f));
                w.hr = hwm * (1.0f + wd * (drape_width_factor(s_at[i], 1) - 1.0f));
                if (m.bed_r21 && under[i] == 0 && sinkv[i] > 0.0f) {
                    // r21: in its carved bed the white water fills it to its
                    // banks, level on the sunk surface.
                    w.sunk = sinkv[i] * scalev[i];  // a bed carved in part holds the sheet that much lower
                    w.surf = rs[i].surface;
                    w.hl += sinkv[i] * std::max(0.0f, wetv[i] - w.hl);
                    w.hr += sinkv[i] * std::max(0.0f, wetv[i] - w.hr);
                }
                w.clip = m.bed_r21;
                w.extra = (static_cast<float>(RIBBON_EDGE_MM) + static_cast<float>(WHITE_EDGE_MM) * std::clamp(qs[i], 0.0f, 1.0f)) / 1000.0f;
                w.q = qs[i];
                w.w = ws[i];
                w.top = top[i];
                w.s = s_at[i];
                std::size_t o = i + 1 < ns && has(i + 1) ? i + 1 : (i > 0 && has(i - 1) ? i - 1 : i);
                w.speed = ribbon_speed(p.cls, ground(centre[o][0], centre[o][1]) - ground(w.x, w.z), std::fabs(dist[o] - dist[i]));
                w.ax = anchor_x;
                w.az = anchor_z;
                w.base_speed = base_speed;
                w.kind = kind;
                w.piece = pi;
                w.brk = last == ns || last + 1 != i;
                white.push_back(w);
                last = i;
                if (dropped[i] != 0) {
                    continue;  // under other water: no strip
                }
                // r10 (item 1): the strip ends on a section it draws at alpha
                // 0 (the first and last full ones), never at a cut edge.
                auto full = [&](std::size_t k) { return dropped[k] != 0 || wf[k] >= 0.999f; };
                if (wf[i] >= 0.999f && (i == 0 || full(i - 1)) && (i + 1 == ns || full(i + 1))) {
                    sheet[i] = 1;
                }
                for (int v = 0; v < rs[i].count; ++v) {
                    rs[i].alpha[static_cast<std::size_t>(v)] *= 1.0f - wf[i];
                }
            }
        }
        return PieceSecs{std::move(secs), std::move(dropped), std::move(dist), std::move(s_at), std::move(cover), std::move(wlev), std::move(rs),
                         std::move(stones), std::move(sinkv), std::move(sheet), std::move(white)};
    };
    for (const std::uint32_t pi : pieces) {
        PieceSecs built = build(pi);
        const Piece& p = m.net.pieces[pi];
        const float anchor_x = static_cast<float>(p.p[2].x) / 1000.0f;
        const float anchor_z = static_cast<float>(p.p[2].z) / 1000.0f;
        const float base_speed = static_cast<float>(river_speed_mms(p.cls)) / 1000.0f;
        const bool entry = p.kind == PieceKind::entry;
        const bool tributary = p.kind == PieceKind::ribbon && main_piece(m.net, p.cell) != static_cast<std::int32_t>(pi);
        auto& secs = built.secs;
        auto& dropped = built.dropped;
        auto& dist = built.dist;
        auto& s_at = built.s_at;
        auto& rs = built.rs;
        const std::size_t ns = secs.size();
        out.stones.insert(out.stones.end(), built.stones.begin(), built.stones.end());
        out.white_secs.insert(out.white_secs.end(), built.white.begin(), built.white.end());
        // r9: sections the sheet draws break the strip like dropped ones.
        for (std::size_t i = 0; i < ns; ++i) {
            if (built.sheet[i] != 0) {
                dropped[i] = 1;
            }
        }
        const float kind = static_cast<float>(ribbon_surface_kind(p));
        // r6 (headset feedback 4, C): the last section (at P_4) is the
        // successor's first, computed once from the successor: the two were
        // computed apart and could differ (the cover, the entry's depth, the
        // level carried down, float rounding), so a hairline of ground showed
        // dead straight across the stream where two strips met.
        if (ns > 0 && !entry && !tributary && dropped[ns - 1] == 0 && secs[ns - 1].first == p.p[4]) {
            const std::int32_t sp = successor(m.net, p);
            if (sp >= 0 && m.net.pieces[static_cast<std::size_t>(sp)].kind != PieceKind::channel) {
                const PieceSecs nx = build(static_cast<std::uint32_t>(sp));
                if (!nx.secs.empty() && nx.dropped[0] == 0 && nx.secs[0].first == p.p[4]) {
                    RibbonSection& a = rs[ns - 1];
                    const RibbonSection& b = nx.rs[0];
                    if (a.count == b.count) {
                        a = b;
                    } else if (a.count == 4 && b.count == 5) {
                        for (const auto [ia, ib] : {std::pair<int, int>{0, 0}, {1, 1}, {2, 3}, {3, 4}}) {
                            a.pos[static_cast<std::size_t>(ia)] = b.pos[static_cast<std::size_t>(ib)];
                            a.alpha[static_cast<std::size_t>(ia)] = b.alpha[static_cast<std::size_t>(ib)];
                            a.off[static_cast<std::size_t>(ia)] = b.off[static_cast<std::size_t>(ib)];
                            a.thick[static_cast<std::size_t>(ia)] = b.thick[static_cast<std::size_t>(ib)];
                        }
                    }
                }
            }
        }
        // r3 F: keep a section only where a straight strip from the last kept
        // one would miss it by more than RIBBON_SIMPLIFY_M (heights; 5 cm
        // across, 0.03 of alpha), so length follows curvature and slope.
        std::vector<char> keep(ns, 1);
        if (lod == 0) {
            std::size_t a = 0;
            while (a < ns) {
                if (dropped[a] != 0) {
                    ++a;
                    continue;
                }
                std::size_t e = a + 1;
                std::size_t best = a + 1;
                for (; e < ns && dropped[e] == 0; ++e) {
                    bool ok = true;
                    for (std::size_t i = a + 1; i < e && ok; ++i) {
                        const float f = dist[e] > dist[a] ? (dist[i] - dist[a]) / (dist[e] - dist[a]) : 0.0f;
                        for (int v = 0; v < rs[i].count && ok; ++v) {
                            const auto& P = rs[i].pos[static_cast<std::size_t>(v)];
                            const auto& A = rs[a].pos[static_cast<std::size_t>(v)];
                            const auto& E = rs[e].pos[static_cast<std::size_t>(v)];
                            ok = std::fabs(A[1] + f * (E[1] - A[1]) - P[1]) <= RIBBON_SIMPLIFY_M &&
                                 std::fabs(A[0] + f * (E[0] - A[0]) - P[0]) <= 0.05f && std::fabs(A[2] + f * (E[2] - A[2]) - P[2]) <= 0.05f &&
                                 std::fabs(rs[a].alpha[static_cast<std::size_t>(v)] +
                                           f * (rs[e].alpha[static_cast<std::size_t>(v)] - rs[a].alpha[static_cast<std::size_t>(v)]) -
                                           rs[i].alpha[static_cast<std::size_t>(v)]) <= 0.03f &&
                                 // r6: and the foam (q per vertex) within 0.05
                                 std::fabs(rs[a].white[static_cast<std::size_t>(v)] +
                                           f * (rs[e].white[static_cast<std::size_t>(v)] - rs[a].white[static_cast<std::size_t>(v)]) -
                                           rs[i].white[static_cast<std::size_t>(v)]) <= 0.05f &&
                                 // V3D-14 r10: and a stone's wake
                                 std::fabs(rs[a].stone[static_cast<std::size_t>(v)] +
                                           f * (rs[e].stone[static_cast<std::size_t>(v)] - rs[a].stone[static_cast<std::size_t>(v)]) -
                                           rs[i].stone[static_cast<std::size_t>(v)]) <= 0.05f;
                        }
                    }
                    if (!ok) {
                        break;
                    }
                    best = e;
                }
                for (std::size_t i = a + 1; i < best && i < ns; ++i) {
                    keep[i] = 0;
                }
                a = best;
            }
        }
        std::vector<std::int32_t> base(ns, -1);
        const std::size_t first_vertex = out.alpha.size();
        std::size_t prev = ns;
        for (std::size_t i = 0; i < ns; ++i) {
            if (dropped[i] != 0 || keep[i] == 0) {
                continue;
            }
            // Speed from the slope to the next (or previous) kept section.
            std::size_t o = i;
            for (std::size_t k2 = i + 1; k2 < ns; ++k2) {
                if (dropped[k2] == 0 && keep[k2] != 0) {
                    o = k2;
                    break;
                }
            }
            if (o == i && prev < ns) {
                o = prev;
            }
            const float X0 = static_cast<float>(secs[i].first.x) / 1000.0f, Z0 = static_cast<float>(secs[i].first.z) / 1000.0f;
            const float X1 = static_cast<float>(secs[o].first.x) / 1000.0f, Z1 = static_cast<float>(secs[o].first.z) / 1000.0f;
            const float speed = ribbon_speed(p.cls, ground(X1, Z1) - ground(X0, Z0), std::fabs(dist[o] - dist[i]));
            base[i] = static_cast<std::int32_t>(out.alpha.size());
            out.section_first.push_back(static_cast<std::uint32_t>(out.alpha.size()));
            out.section_piece.push_back(pi);
            out.section_u.push_back(static_cast<float>(secs[i].second.j) +
                                    static_cast<float>(static_cast<double>(secs[i].second.a) / static_cast<double>(secs[i].second.b)));
            out.section_count.push_back(static_cast<std::uint8_t>(rs[i].count));
            out.section_white.push_back(rs[i].q);
            out.section_drape.push_back(rs[i].drape);
            // r4 (finding 1): CUSTOM0.xy = the flow coordinates (offset across,
            // s along the slope) in metres, s unbroken from piece to piece.
            const float s_along = s_at[i];
            // r14 (item 3): the mud weight, smoothed along the stream.
            const float mud_i = std::clamp(m.ribbon_mud(pi, secs[i].second), 0.0f, 1.0f);
            for (int v = 0; v < rs[i].count; ++v) {
                const auto& ps = rs[i].pos[static_cast<std::size_t>(v)];
                out.positions.insert(out.positions.end(), {ps[0], ps[1], ps[2]});
                out.custom0.insert(out.custom0.end(), {rs[i].off[static_cast<std::size_t>(v)], s_along, speed, kind + SINK_KIND_SPAN * built.sink[i]});
                out.alpha.push_back(rs[i].alpha[static_cast<std::size_t>(v)]);
                out.white.push_back(rs[i].white[static_cast<std::size_t>(v)]);
                out.edge.push_back(rs[i].edge[static_cast<std::size_t>(v)]);
                out.rim.push_back(rs[i].stone[static_cast<std::size_t>(v)]);  // V3D-14 r10
                out.uv.insert(out.uv.end(), {anchor_x, anchor_z});
                out.uv2.insert(out.uv2.end(), {static_cast<float>(lod) + MUD_UV_SPAN * mud_i, base_speed});
            }
            if (prev < ns) {
                const auto a0 = static_cast<std::uint32_t>(base[prev]);
                const auto a1 = static_cast<std::uint32_t>(base[i]);
                for (std::uint32_t v = 0; v + 1 < static_cast<std::uint32_t>(rs[i].count); ++v) {
                    tri(out.indices, out.positions, a0 + v, a0 + v + 1, a1 + v + 1);
                    tri(out.indices, out.positions, a0 + v, a1 + v + 1, a1 + v);
                }
            }
            prev = i;
            // A dropped section breaks the strip.
            if (i + 1 < ns && dropped[i + 1] != 0) {
                prev = ns;
            }
        }
        // r3 B: how far each vertex lies under Terrain3D's coarser LODs.
        for (std::size_t k = first_vertex; k < out.alpha.size(); ++k) {
            const float X = out.positions[3 * k];
            const float Y = out.positions[3 * k + 1];
            const float Z = out.positions[3 * k + 2];
            // r4: a vertex under the LOD 0 ground (a bank side) keeps its
            // depth under the coarser surface too.
            const float g0 = ground(X, Z);
            for (int l = 1; l <= 4; ++l) {
                const float margin = 0.03f * static_cast<float>(1 << l);
                out.custom1.push_back(std::max(0.0f, lod_surface(field, X, Z, l) + margin - std::max(Y, g0)));
            }
        }
    }
}

namespace {

float key_u(std::uint64_t h, int sh) { return static_cast<float>((h >> sh) & 0xFFFFu) / 65535.0f; }

WaterStone make_stone(std::uint64_t h, float x, float z, float d, float sink, StoneKind kind, const GroundFn& ground) {
    WaterStone st;
    st.x = x;
    st.z = z;
    st.d = d;
    const StoneRest rest = stone_rest(ground, x, z, d, sink);
    st.y = rest.y;
    st.gx = rest.gx;
    st.gz = rest.gz;
    st.shape = static_cast<std::uint8_t>((h >> 60) % 3u);
    st.yaw = 6.2831853f * key_u(h, 44);
    st.kind = kind;
    st.keep = static_cast<float>(mix64(h ^ 0x4B454550ull) & 0xFFFFFFu) / 16777216.0f;
    return st;
}

}  // namespace

std::vector<SpringStone> spring_stones(const WaterModel& m, const GroundField& field, std::uint64_t seed) {
    // r4 (finding 4): stones round each source, on the uphill side and a
    // little to each side, bedded in the ground. r6.4: six to nine of 0.2 to
    // 0.6 m, two of them in the line of the trickle just below the source.
    std::vector<SpringStone> out;
    if (field.heights.empty()) {
        return out;
    }
    const GroundFn ground = [&field](float X, float Z) { return ground_drawn(field, X, Z); };
    for (const Piece& p : m.net.pieces) {
        if (p.kind != PieceKind::ribbon || p.in != InKind::source) {
            continue;
        }
        const std::uint64_t h = mix64(seed ^ 0x5350524E47ull ^ (static_cast<std::uint64_t>(p.cell) * 0x9E3779B97F4A7C15ull));
        const std::array<float, 2> dir = seg_dir(p, 0);
        const float back = std::atan2(-dir[1], -dir[0]);
        const int count = 6 + static_cast<int>(h % 4u);
        const int around = count - 2;
        const float x0 = static_cast<float>(p.p[0].x) / 1000.0f;
        const float z0 = static_cast<float>(p.p[0].z) / 1000.0f;
        for (int i = 0; i < count; ++i) {
            const std::uint64_t k = mix64(h + static_cast<std::uint64_t>(i) + 1u);
            auto u = [k](int sh) { return static_cast<float>((k >> sh) & 0xFFFFu) / 65535.0f; };
            SpringStone st;
            st.d = 0.3f + 0.6f * u(16);  // r9: 1.5 times r6.4's footprint
            if (i < around) {
                const float spread = 1.9f;  // radians either side of uphill
                const float ang = back - spread + 2.0f * spread * (static_cast<float>(i) + 0.2f + 0.6f * u(0)) / static_cast<float>(around);
                const float r = 0.2f + 0.5f * st.d + 0.3f * u(32);
                st.x = x0 + r * std::cos(ang);
                st.z = z0 + r * std::sin(ang);
            } else {
                // In the line of the trickle: 0.5 to 0.9 m and 1.3 to 1.9 m down.
                const float r = (i == around ? 0.5f : 1.3f) + (i == around ? 0.4f : 0.6f) * u(32);
                const float side = (u(0) - 0.5f) * 0.3f;
                st.x = x0 + dir[0] * r - dir[1] * side;
                st.z = z0 + dir[1] * r + dir[0] * side;
                st.d = std::min(st.d, 0.65f);
            }
            const StoneRest rest = stone_rest(ground, st.x, st.z, st.d, 0.4f * STONE_HEIGHT * st.d);
            st.y = rest.y;
            st.gx = rest.gx;
            st.gz = rest.gz;
            st.shape = static_cast<std::uint8_t>((k >> 48) % 3u);
            st.yaw = 6.2831853f * u(52 - 4);
            st.kind = StoneKind::spring;
            st.keep = static_cast<float>(mix64(k ^ 0x4B454550ull) & 0xFFFFFFu) / 16777216.0f;
            out.push_back(st);
        }
        // r9 (headset feedback 5, item 5): on rocky ground the stones go on
        // up and round the spring, thinning out over SCATTER_M.
        if (m.rocky_at(x0, z0)) {
            const int more = 10 + static_cast<int>((h >> 8) % 6u);
            for (int i = 0; i < more; ++i) {
                const std::uint64_t k = mix64(h ^ 0x5343415454ull ^ (static_cast<std::uint64_t>(i) + 1u));
                const float ang = 6.2831853f * key_u(k, 0);
                const float r = 2.0f + (SCATTER_M - 2.0f) * (1.0f - std::cbrt(1.0f - 0.999f * key_u(k, 16)));
                const float X = x0 + r * std::cos(ang);
                const float Z = z0 + r * std::sin(ang);
                if (!m.rocky_at(X, Z)) {
                    continue;
                }
                const float u = key_u(k, 32);
                const float d = u > 0.95f ? 1.6f + 20.0f * (u - 0.95f) : stone_size(0.4f, 1.6f, u / 0.95f);
                out.push_back(make_stone(k, X, Z, d, STONE_HEIGHT * d / 3.0f, StoneKind::scatter, ground));
            }
        }
    }
    return out;
}

// --- r6: rapids and rocks -------------------------------------------------------------------

float white_share_ribbon(float g) noexcept { return smoothstep01(0.05f, 0.22f, g); }

float white_share_channel(float g) noexcept { return 0.5f * smoothstep01(0.03f, 0.12f, g); }

void white_smooth(std::vector<float>& q) {
    const std::size_t n = q.size();
    if (n < 3) {
        return;
    }
    for (int pass = 0; pass < 2; ++pass) {
        std::vector<float> sm(q);
        for (std::size_t i = 1; i + 1 < n; ++i) {
            sm[i] = 0.25f * q[i - 1] + 0.5f * q[i] + 0.25f * q[i + 1];
        }
        sm[0] = (2.0f * q[0] + q[1]) / 3.0f;
        sm[n - 1] = (2.0f * q[n - 1] + q[n - 2]) / 3.0f;
        q.swap(sm);
    }
}

float white_decay(std::span<float> q, std::span<const float> dist, float carry) {
    for (std::size_t i = 0; i < q.size(); ++i) {
        if (i > 0 && carry >= 0.0f) {
            carry -= WHITE_DECAY_PER_M * std::max(0.0f, dist[i] - dist[i - 1]);
        }
        q[i] = std::max(q[i], carry);
        if (q[i] >= DRAPE_FULL_Q) {
            carry = std::max(carry, q[i]);
        }
    }
    return carry;
}

float drape_weight(float q) noexcept { return smoothstep01(DRAPE_FROM_Q, DRAPE_FULL_Q, q); }

float wide_bed_weight(std::int64_t w_mm, float fall) noexcept {
    const float ww = std::clamp(static_cast<float>(w_mm - WIDE_BED_FROM_MM) / static_cast<float>(WIDE_BED_MM - WIDE_BED_FROM_MM), 0.0f, 1.0f);
    return ww * (1.0f - smoothstep01(BED_FALL_FROM, BED_FALL_TO, fall));
}

float drape_form(float q, float sigma) noexcept { return drape_weight(q) * (1.0f - std::clamp(sigma, 0.0f, 1.0f)); }

float foam_amount(float q, float f) noexcept {
    q = std::clamp(q, 0.0f, 1.0f);
    if (q <= 0.0f) {
        return 0.0f;
    }
    return smoothstep01(1.0f - 1.15f * q, 1.0f - q + std::max(0.5f * q, 0.3f), f);  // as the shader's coarse band (r9)
}

std::vector<std::uint8_t> water_foam_texture() {
    // Integer hash value noise on a lattice 4 times coarser along v (the
    // flow) than across, two octaves, periodic over 256; stretched to the
    // full range and thresholded softly into streaks.
    constexpr int N = WATER_FOAM_SIZE;
    auto lattice = [](int x, int y, int px, int py, std::uint64_t salt) {
        x = ((x % px) + px) % px;
        y = ((y % py) + py) % py;
        return static_cast<float>(mix64(salt ^ (static_cast<std::uint64_t>(y) << 20) ^ static_cast<std::uint64_t>(x)) & 0xFFFFu) / 65535.0f;
    };
    auto octave = [&](int x, int y, int cu, int cv, std::uint64_t salt) {
        const int px = N / cu;
        const int py = N / cv;
        const int i = x / cu;
        const int j = y / cv;
        float fu = static_cast<float>(x - i * cu) / static_cast<float>(cu);
        float fv = static_cast<float>(y - j * cv) / static_cast<float>(cv);
        fu = fu * fu * (3.0f - 2.0f * fu);
        fv = fv * fv * (3.0f - 2.0f * fv);
        const float a = lattice(i, j, px, py, salt), b = lattice(i + 1, j, px, py, salt);
        const float c = lattice(i, j + 1, px, py, salt), d = lattice(i + 1, j + 1, px, py, salt);
        return (a + (b - a) * fu) * (1.0f - fv) + (c + (d - c) * fu) * fv;
    };
    std::vector<float> v(static_cast<std::size_t>(N) * N);
    float lo = 1e9f, hi = -1e9f;
    for (int y = 0; y < N; ++y) {
        for (int x = 0; x < N; ++x) {
            const float n = 0.55f * octave(x, y, 8, 32, 0xF0A3ull) + 0.30f * octave(x, y, 4, 16, 0xF0A4ull) + 0.15f * octave(x, y, 2, 8, 0xF0A5ull);
            v[static_cast<std::size_t>(y) * N + static_cast<std::size_t>(x)] = n;
            lo = std::min(lo, n);
            hi = std::max(hi, n);
        }
    }
    std::vector<std::uint8_t> out(v.size());
    for (std::size_t i = 0; i < v.size(); ++i) {
        const float t = (v[i] - lo) / std::max(hi - lo, 1e-6f);
        // r9 (headset feedback 5, item 4): no threshold into streaks (hard
        // white flecks up close): the noise itself, soft-edged.
        out[i] = static_cast<std::uint8_t>(std::lround(255.0f * t));
    }
    return out;
}

float bank_stone_rate(bool rocky, float q) noexcept {
    q = std::clamp(q, 0.0f, 1.0f);
    return rocky ? 0.15f + 0.90f * q : 0.03f + 0.50f * q;
}

float stone_wake(float da, float dc, float r, float hw) noexcept {
    const float rr = std::max(0.0f, r);
    const float along = da >= 0.0f ? 2.0f * rr + STONE_WAKE_TAIL_M : rr + STONE_WAKE_HEAD_M;
    const float across = rr + STONE_WAKE_ACROSS_HW * std::max(0.0f, hw) + STONE_WAKE_PAD_M;
    const float t = std::hypot(da / along, dc / across);
    return 1.0f - smoothstep01(STONE_WAKE_FULL, 1.0f, t);
}

float stream_stone_rate(float q, float width_m) noexcept { return q >= 0.3f && width_m >= 1.0f ? 0.45f * std::min(q, 1.0f) : 0.0f; }

float scatter_stone_rate(float q) noexcept { return 0.8f + 0.8f * std::clamp(q, 0.0f, 1.0f); }

float stone_size(float lo, float hi, float u) noexcept {
    const float c = std::clamp(u, 0.0f, 1.0f);
    return lo + (hi - lo) * c * c;  // r9 look round 4: u^2 (u^2.5 left too few large ones)
}

StoneRest stone_rest(const GroundFn& ground, float x, float z, float d, float sink) {
    StoneRest out;
    const float gc = ground(x, z);
    const float r = std::max(0.05f, 0.4f * d);
    std::array<float, 8> dx{}, dz{}, g{};
    float sxx = 0.0f, szz = 0.0f, sxg = 0.0f, szg = 0.0f;
    for (int k = 0; k < 8; ++k) {
        const float a = 0.7853982f * static_cast<float>(k);
        const auto i = static_cast<std::size_t>(k);
        dx[i] = r * std::cos(a);
        dz[i] = r * std::sin(a);
        g[i] = ground(x + dx[i], z + dz[i]);
        sxx += dx[i] * dx[i];
        szz += dz[i] * dz[i];
        sxg += dx[i] * (g[i] - gc);
        szg += dz[i] * (g[i] - gc);
    }
    // The ring is symmetric: the least-squares plane through the centre.
    out.gx = sxx > 0.0f ? sxg / sxx : 0.0f;
    out.gz = szz > 0.0f ? szg / szz : 0.0f;
    const float sl = std::hypot(out.gx, out.gz);
    if (sl > STONE_TILT_MAX) {
        out.gx *= STONE_TILT_MAX / sl;
        out.gz *= STONE_TILT_MAX / sl;
    }
    out.y = gc - sink;
    for (std::size_t i = 0; i < 8; ++i) {
        out.y = std::min(out.y, g[i] - out.gx * dx[i] - out.gz * dz[i]);
    }
    return out;
}

float stone_base(const GroundFn& ground, float x, float z, float d, float sink) { return stone_rest(ground, x, z, d, sink).y; }

float drape_side_y(const GroundFn& ground, float cx, float cz, std::array<float, 2> normal, float o, float surface, float lift, float fill) {
    // r9 (headset feedback 5, item 1): on its own ground + lift, at most 1:2
    // above the centre. Before, the side took the highest ground of three
    // points along the path, the fill of a surface standing above the
    // ground and a lift so the line from the centre cleared the ground half
    // way: on a bank falling away it stood in the air as a flap.
    (void)fill;
    const float y = ground(cx + normal[0] * o, cz + normal[1] * o) + lift;
    return std::min(y, surface + 0.5f * std::fabs(o));
}


void stones_along(std::span<const StonePoint> line, std::uint64_t key, bool in_stream, const GroundFn& ground, const RockyFn& rocky,
                  std::vector<WaterStone>& out, std::vector<StoneFoam>* foam) {
    if (line.size() < 2) {
        return;
    }
    std::array<float, 2> acc = {key_u(mix64(key ^ 0xB1ull), 0), key_u(mix64(key ^ 0xB2ull), 0)};
    float acc_s = key_u(mix64(key ^ 0xB3ull), 0);
    std::array<float, 2> acc_r = {key_u(mix64(key ^ 0xB4ull), 0), key_u(mix64(key ^ 0xB5ull), 0)};
    std::uint64_t idx = 0;
    for (std::size_t i = 0; i + 1 < line.size(); ++i) {
        const StonePoint& A = line[i];
        const StonePoint& B = line[i + 1];
        const float ds = B.s - A.s;
        if (!(ds > 0.0f)) {
            continue;
        }
        const int steps = std::max(1, static_cast<int>(std::ceil(ds / 0.5f)));
        for (int k = 0; k < steps; ++k) {
            const float f0 = static_cast<float>(k) / static_cast<float>(steps);
            const float f1 = static_cast<float>(k + 1) / static_cast<float>(steps);
            auto at = [&](float f) {
                StonePoint p;
                p.x = A.x + f * (B.x - A.x);
                p.z = A.z + f * (B.z - A.z);
                float lx = A.left[0] + f * (B.left[0] - A.left[0]);
                float lz = A.left[1] + f * (B.left[1] - A.left[1]);
                const float ll = std::hypot(lx, lz);
                p.left = ll > 1e-6f ? std::array<float, 2>{lx / ll, lz / ll} : A.left;
                p.half = A.half + f * (B.half - A.half);
                p.q = A.q + f * (B.q - A.q);
                p.s = A.s + f * ds;
                return p;
            };
            const StonePoint mid = at(0.5f * (f0 + f1));
            const bool rk = rocky ? rocky(mid.x, mid.z) : false;
            const float dl = ds / static_cast<float>(steps);
            for (int b = 0; b < 2; ++b) {
                acc[static_cast<std::size_t>(b)] += bank_stone_rate(rk, mid.q) * dl;
                while (acc[static_cast<std::size_t>(b)] >= 1.0f) {
                    acc[static_cast<std::size_t>(b)] -= 1.0f;
                    const std::uint64_t h = mix64(key + (++idx) * 0x9E3779B97F4A7C15ull);
                    const StonePoint P = at(f0 + (f1 - f0) * key_u(h, 0));
                    // r9: 1.6 times the footprint of r6.4, a few large ones where white.
                    const float d = rk ? stone_size(0.5f, 2.0f + 1.0f * std::clamp(P.q, 0.0f, 1.0f), key_u(h, 16)) : stone_size(0.3f, 1.3f, key_u(h, 16));
                    const float side = b == 0 ? -1.0f : 1.0f;
                    const float off = side * (P.half + (2.0f * key_u(h, 32) - 1.0f) * STONE_EDGE_M);
                    out.push_back(make_stone(h, P.x + P.left[0] * off, P.z + P.left[1] * off, d, STONE_HEIGHT * d / 3.0f, StoneKind::bank, ground));
                }
            }
            if (in_stream) {
                acc_s += stream_stone_rate(mid.q, 2.0f * mid.half) * dl;
                while (acc_s >= 1.0f) {
                    acc_s -= 1.0f;
                    const std::uint64_t h = mix64(key + (++idx) * 0x9E3779B97F4A7C15ull);
                    const StonePoint P = at(f0 + (f1 - f0) * key_u(h, 0));
                    const float top = std::clamp(0.4f * 2.0f * P.half, 0.5f, 3.0f);
                    const float d = stone_size(0.4f, top, key_u(h, 16));
                    const float off = (key_u(h, 32) - 0.5f) * P.half;  // the middle half
                    out.push_back(make_stone(h, P.x + P.left[0] * off, P.z + P.left[1] * off, d, 0.4f * STONE_HEIGHT * d, StoneKind::stream, ground));
                    if (foam != nullptr) {
                        foam->push_back(StoneFoam{P.s, P.s + d, off, 0.5f * d});
                    }
                }
            }
            // r9 (headset feedback 5, item 5): the scatter on rocky ground,
            // thinning out over SCATTER_M from the water's edge, so stones
            // are not a line along the water.
            for (int b = 0; b < 2; ++b) {
                acc_r[static_cast<std::size_t>(b)] += (rk ? scatter_stone_rate(mid.q) : 0.0f) * dl;
                while (acc_r[static_cast<std::size_t>(b)] >= 1.0f) {
                    acc_r[static_cast<std::size_t>(b)] -= 1.0f;
                    const std::uint64_t h = mix64(key + (++idx) * 0x9E3779B97F4A7C15ull);
                    const StonePoint P = at(f0 + (f1 - f0) * key_u(h, 0));
                    // Density (1 - x / SCATTER_M)^2: x = SCATTER_M (1 - (1 - u)^(1/3)).
                    const float x = SCATTER_M * (1.0f - std::cbrt(1.0f - 0.999f * key_u(h, 32)));
                    const float side = b == 0 ? -1.0f : 1.0f;
                    const float off = side * (P.half + STONE_EDGE_M + x);
                    const float X = P.x + P.left[0] * off;
                    const float Z = P.z + P.left[1] * off;
                    if (rocky && !rocky(X, Z)) {
                        continue;
                    }
                    const float u = key_u(h, 48);
                    const float d = u > 0.95f ? 1.6f + 20.0f * (u - 0.95f) : stone_size(0.4f, 1.6f, u / 0.95f);
                    out.push_back(make_stone(h, X, Z, d, STONE_HEIGHT * d / 3.0f, StoneKind::scatter, ground));
                }
            }
        }
    }
}

std::vector<StonePoint> channel_stone_line(const WaterModel& m, std::uint32_t piece) {
    std::vector<StonePoint> line;
    const Piece& p = m.net.pieces[piece];
    if (!p.is_channel()) {
        return line;
    }
    // An entry's first half is drawn as a ribbon (whose stones it has).
    const int j0 = p.kind == PieceKind::entry ? 2 : 0;
    float s = 0.0f;
    for (int j = j0; j < 4; ++j) {
        const PointMm& A = p.p[static_cast<std::size_t>(j)];
        const PointMm& B = p.p[static_cast<std::size_t>(j + 1)];
        const double len = std::sqrt(static_cast<double>(sq(B.x - A.x) + sq(B.z - A.z))) / 1000.0;
        if (len <= 0.0) {
            continue;
        }
        const std::array<float, 2> t = seg_dir(p, j);
        const int steps = std::max(1, static_cast<int>(std::ceil(len)));
        for (int k = (line.empty() ? 0 : 1); k <= steps; ++k) {
            const double f = static_cast<double>(k) / static_cast<double>(steps);
            const PointMm q{A.x + static_cast<std::int64_t>(std::llround(f * static_cast<double>(B.x - A.x))),
                            A.z + static_cast<std::int64_t>(std::llround(f * static_cast<double>(B.z - A.z)))};
            const PieceHit h = hit_on(p, j, q);
            StonePoint sp;
            sp.x = static_cast<float>(q.x) / 1000.0f;
            sp.z = static_cast<float>(q.z) / 1000.0f;
            sp.left = {t[1], -t[0]};
            sp.half = static_cast<float>(width_at(p, h)) / 2000.0f;
            sp.q = m.channel_white(piece, h);
            sp.s = s + static_cast<float>(f * len);
            line.push_back(sp);
        }
        s += static_cast<float>(len);
    }
    return line;
}

void channel_stones(const WaterModel& m, const GroundField& field, std::span<const std::uint32_t> pieces, std::vector<WaterStone>& out) {
    if (field.heights.empty()) {
        return;
    }
    const GroundFn ground = [&field](float X, float Z) { return ground_drawn(field, X, Z); };
    const RockyFn rocky = [&m](float X, float Z) { return m.rocky_at(X, Z); };
    for (const std::uint32_t pi : pieces) {
        const std::vector<StonePoint> line = channel_stone_line(m, pi);
        const std::size_t before = out.size();
        stones_along(line, mix64(m.seed ^ 0x43484E4Cull ^ (static_cast<std::uint64_t>(pi) * 0x9E3779B97F4A7C15ull)), true, ground, rocky, out);
        // Not in the sea.
        out.erase(std::remove_if(out.begin() + static_cast<std::ptrdiff_t>(before), out.end(),
                                 [&ground](const WaterStone& st) { return ground(st.x, st.z) < 0.0f; }),
                  out.end());
    }
}

std::vector<std::vector<std::uint32_t>> channel_buckets(const WaterModel& m) {
    const int tiles = surface_tiles(m);
    std::vector<std::vector<std::uint32_t>> lists(static_cast<std::size_t>(tiles) * static_cast<std::size_t>(tiles));
    const std::int64_t tile_mm = SURFACE_TILE_M * 1000;
    for (std::size_t pi = 0; pi < m.net.pieces.size(); ++pi) {
        const Piece& p = m.net.pieces[pi];
        if (!p.is_channel()) {
            continue;
        }
        const int k = static_cast<int>(p.cell);
        const PointMm C = cell_centre_mm(m.n, k % m.n, k / m.n);
        const std::int64_t tx = fdiv(C.x - m.grid.origin_mm, tile_mm);
        const std::int64_t tz = fdiv(C.z - m.grid.origin_mm, tile_mm);
        if (tx < 0 || tz < 0 || tx >= tiles || tz >= tiles) {
            continue;
        }
        lists[static_cast<std::size_t>(tz * tiles + tx)].push_back(static_cast<std::uint32_t>(pi));
    }
    return lists;
}

PoolShore pool_shore(const WaterModel& m, const GroundField& field) {
    PoolShore out;
    const LevelTiles& lt = m.levels;
    const int v = m.grid.v;
    if (lt.tiles == 0 || lt.flag.empty() || field.layout.n != v || field.heights.empty()) {
        return out;
    }
    // The cells (lower-left vertex) next to a pool vertex, with the pool's level.
    std::map<std::uint64_t, float> cell_w;
    const int per = lt.per;
    for (int ty = 0; ty < lt.tiles; ++ty) {
        for (int tx = 0; tx < lt.tiles; ++tx) {
            const std::int32_t slot = lt.slot[at(lt.tiles, tx, ty)];
            if (slot < 0) {
                continue;
            }
            for (int ly = 0; ly < per; ++ly) {
                for (int lx = 0; lx < per; ++lx) {
                    const std::size_t i = static_cast<std::size_t>(slot) * static_cast<std::size_t>(per * per) + static_cast<std::size_t>(ly * per + lx);
                    if ((lt.flag[i] & 1u) == 0 || lt.pool[i] == NO_LEVEL) {
                        continue;
                    }
                    const float W = m.relief.map(static_cast<float>(lt.pool[i]) / 1000.0f);
                    const int x = tx * per + lx;
                    const int y = ty * per + ly;
                    for (int cy = y - 1; cy <= y; ++cy) {
                        for (int cx = x - 1; cx <= x; ++cx) {
                            if (cx < 0 || cy < 0 || cx > v - 2 || cy > v - 2) {
                                continue;
                            }
                            const std::uint64_t id = static_cast<std::uint64_t>(cy) * static_cast<std::uint64_t>(v) + static_cast<std::uint64_t>(cx);
                            auto [it, fresh] = cell_w.emplace(id, W);
                            if (!fresh) {
                                it->second = std::max(it->second, W);
                            }
                        }
                    }
                }
            }
        }
    }
    const float sp = field.layout.spacing;
    const float org = field.layout.origin;
    auto hv = [&](std::uint64_t id) { return field.heights[static_cast<std::size_t>(id)]; };
    auto pos = [&](std::uint64_t id) {
        return std::array<float, 2>{org + sp * static_cast<float>(id % static_cast<std::uint64_t>(v)), org + sp * static_cast<float>(id / static_cast<std::uint64_t>(v))};
    };
    struct Cross {
        float x = 0.0f, z = 0.0f;
        int nb = 0;
        std::array<std::array<float, 2>, 2> n{};
        bool stream = false;
    };
    std::map<std::uint64_t, Cross> cross;  // by edge (low vertex * v^2 + high vertex)
    const std::uint64_t vv = static_cast<std::uint64_t>(v) * static_cast<std::uint64_t>(v);
    auto edge = [&](std::uint64_t a, std::uint64_t b, float W) -> std::optional<std::uint64_t> {
        const float ha = hv(a), hb = hv(b);
        if ((ha >= W) == (hb >= W)) {
            return std::nullopt;
        }
        const std::uint64_t key = std::min(a, b) * vv + std::max(a, b);
        if (!cross.contains(key)) {
            const float t = std::clamp((W - ha) / (hb - ha), 0.0f, 1.0f);
            const auto pa = pos(a), pb = pos(b);
            Cross c;
            c.x = pa[0] + t * (pb[0] - pa[0]);
            c.z = pa[1] + t * (pb[1] - pa[1]);
            const int xa = static_cast<int>(a % static_cast<std::uint64_t>(v)), ya = static_cast<int>(a / static_cast<std::uint64_t>(v));
            const int xb = static_cast<int>(b % static_cast<std::uint64_t>(v)), yb = static_cast<int>(b / static_cast<std::uint64_t>(v));
            // At a stream (its outlet or a stream running in): no stone.
            c.stream = m.pool_outlet_at_vertex(xa, ya) || m.pool_outlet_at_vertex(xb, yb);
            if (!c.stream && m.carve) {
                const PointMm q{std::llround(static_cast<double>(c.x) * 1000.0), std::llround(static_cast<double>(c.z) * 1000.0)};
                const NearPiece np = m.nearest(q, true, true);
                c.stream = np.piece >= 0 && np.hit.r <= np.half + 1000;
            }
            cross.emplace(key, c);
        }
        return key;
    };
    for (const auto& [id, W] : cell_w) {
        const std::uint64_t v00 = id, v10 = id + 1, v01 = id + static_cast<std::uint64_t>(v), v11 = v01 + 1;
        for (const auto& tr : {std::array<std::uint64_t, 3>{v00, v10, v11}, std::array<std::uint64_t, 3>{v00, v11, v01}}) {
            std::vector<std::uint64_t> ks;
            for (int e = 0; e < 3; ++e) {
                if (const auto k = edge(tr[static_cast<std::size_t>(e)], tr[static_cast<std::size_t>((e + 1) % 3)], W)) {
                    ks.push_back(*k);
                }
            }
            if (ks.size() != 2) {
                continue;
            }
            Cross& a = cross[ks[0]];
            Cross& b = cross[ks[1]];
            if (a.nb < 2) {
                a.n[static_cast<std::size_t>(a.nb++)] = {b.x, b.z};
            }
            if (b.nb < 2) {
                b.n[static_cast<std::size_t>(b.nb++)] = {a.x, a.z};
            }
            out.segments.push_back({a.x, a.z, b.x, b.z});
            out.segment_stream.push_back(a.stream || b.stream ? 1 : 0);
        }
    }
    for (const auto& [k, c] : cross) {
        if (c.nb < 2) {
            continue;
        }
        const float ax = c.x - c.n[0][0], az = c.z - c.n[0][1];
        const float bx = c.n[1][0] - c.x, bz = c.n[1][1] - c.z;
        const float la = std::hypot(ax, az), lb = std::hypot(bx, bz);
        float turn = 0.0f;
        if (la > 1e-4f && lb > 1e-4f) {
            turn = std::acos(std::clamp((ax * bx + az * bz) / (la * lb), -1.0f, 1.0f)) * 57.29578f;
        }
        out.points.push_back(ShoreCorner{c.x, c.z, turn, c.stream});
    }
    return out;
}

void pool_stones(const WaterModel& m, const PoolShore& shore, const GroundField& field, std::vector<WaterStone>& out) {
    if (field.heights.empty()) {
        return;
    }
    const GroundFn ground = [&field](float X, float Z) { return ground_drawn(field, X, Z); };
    const std::uint64_t key = mix64(m.seed ^ 0x504F4F4Cull);
    std::uint64_t idx = 0;
    // One at every corner of the shore line.
    for (const ShoreCorner& c : shore.points) {
        ++idx;
        if (c.stream || c.turn_deg <= POOL_CORNER_DEG) {
            continue;
        }
        const std::uint64_t h = mix64(key + idx * 0x9E3779B97F4A7C15ull);
        const float d = stone_size(0.8f, 2.8f, key_u(h, 16));
        out.push_back(make_stone(h, c.x, c.z, d, 0.4f * STONE_HEIGHT * d, StoneKind::pool, ground));
    }
    // And one more each POOL_ROCK_STEP_M on rock, scree or alpine ground
    // (the segments' own phase, keyed).
    for (std::size_t i = 0; i < shore.segments.size(); ++i) {
        const auto& sg = shore.segments[i];
        if (shore.segment_stream[i] != 0 || !m.rocky_at(0.5f * (sg[0] + sg[2]), 0.5f * (sg[1] + sg[3]))) {
            continue;
        }
        const float len = std::hypot(sg[2] - sg[0], sg[3] - sg[1]);
        const std::uint64_t hs = mix64(key ^ (static_cast<std::uint64_t>(i + 1) * 0xC2B2AE3D27D4EB4Full));
        for (float t = POOL_ROCK_STEP_M * key_u(hs, 0); t < len; t += POOL_ROCK_STEP_M) {
            const std::uint64_t h = mix64(hs + (++idx));
            const float f = len > 0.0f ? t / len : 0.0f;
            const float d = stone_size(0.8f, 2.8f, key_u(h, 16));
            out.push_back(make_stone(h, sg[0] + f * (sg[2] - sg[0]), sg[1] + f * (sg[3] - sg[1]), d, 0.4f * STONE_HEIGHT * d, StoneKind::pool, ground));
        }
    }
}

void joint_stones(const WaterModel& m, const GroundField& field, std::vector<WaterStone>& out) {
    if (field.heights.empty()) {
        return;
    }
    const GroundFn ground = [&field](float X, float Z) { return ground_drawn(field, X, Z); };
    const std::uint64_t key = mix64(m.seed ^ 0x4A4F494Eull);
    for (std::size_t k = 0; k < m.white_joints.size(); ++k) {
        const WaterModel::WhiteJoint& w = m.white_joints[k];
        for (int s = 0; s < JOINT_STONES; ++s) {
            const std::uint64_t h = mix64(key + (k * 16 + static_cast<std::size_t>(s) + 1) * 0x9E3779B97F4A7C15ull);
            const float ang = 6.2831853f * key_u(h, 0);
            // From the water's edge out to 2.5 m past it, some in the stream.
            const float r = std::max(0.0f, w.half * (0.5f + 0.7f * key_u(h, 32)) + 2.0f * key_u(h, 48) - 0.5f);
            const float d = stone_size(0.4f, 1.6f, key_u(h, 16));
            out.push_back(make_stone(h, w.x + r * std::cos(ang), w.z + r * std::sin(ang), d, STONE_HEIGHT * d / 3.0f, StoneKind::pool, ground));
        }
    }
}

std::size_t stone_cap_for(int map_n) noexcept {
    if (map_n <= 0) {
        return STONE_CAP;
    }
    const auto n = static_cast<std::uint64_t>(map_n);
    const auto r = static_cast<std::uint64_t>(STONE_CAP_REF_MAP);
    return static_cast<std::size_t>((static_cast<std::uint64_t>(STONE_CAP) * n * n + r * r / 2) / (r * r));
}

float stone_cap_scale(std::size_t wanted, std::size_t cap) noexcept {
    return wanted <= cap || wanted == 0 ? 1.0f : static_cast<float>(static_cast<double>(cap) / static_cast<double>(wanted));
}

void StoneIndex::build(std::span<const WaterStone> stones) {
    xs_.clear();
    zs_.clear();
    rs_.clear();
    first_.clear();
    ids_.clear();
    w_ = h_ = 0;
    if (stones.empty()) {
        return;
    }
    float x0 = stones[0].x, x1 = x0, z0 = stones[0].z, z1 = z0;
    for (const WaterStone& s : stones) {
        xs_.push_back(s.x);
        zs_.push_back(s.z);
        rs_.push_back(0.5f * s.d);
        x0 = std::min(x0, s.x);
        x1 = std::max(x1, s.x);
        z0 = std::min(z0, s.z);
        z1 = std::max(z1, s.z);
    }
    constexpr float PAD = 2.0f;  // radius (at most 1 m) and margin (at most 0.5 m)
    ox_ = x0 - PAD;
    oz_ = z0 - PAD;
    w_ = static_cast<int>((x1 - ox_ + PAD) / CELL_M) + 1;
    h_ = static_cast<int>((z1 - oz_ + PAD) / CELL_M) + 1;
    std::vector<std::vector<std::uint32_t>> cells(static_cast<std::size_t>(w_) * static_cast<std::size_t>(h_));
    for (std::size_t i = 0; i < xs_.size(); ++i) {
        const float r = rs_[i] + 0.5f;
        const int cx0 = static_cast<int>((xs_[i] - r - ox_) / CELL_M), cx1 = static_cast<int>((xs_[i] + r - ox_) / CELL_M);
        const int cz0 = static_cast<int>((zs_[i] - r - oz_) / CELL_M), cz1 = static_cast<int>((zs_[i] + r - oz_) / CELL_M);
        for (int cz = std::max(0, cz0); cz <= std::min(h_ - 1, cz1); ++cz) {
            for (int cx = std::max(0, cx0); cx <= std::min(w_ - 1, cx1); ++cx) {
                cells[static_cast<std::size_t>(cz) * static_cast<std::size_t>(w_) + static_cast<std::size_t>(cx)].push_back(static_cast<std::uint32_t>(i));
            }
        }
    }
    first_.assign(cells.size() + 1, 0);
    for (std::size_t c = 0; c < cells.size(); ++c) {
        first_[c + 1] = first_[c] + static_cast<std::uint32_t>(cells[c].size());
        ids_.insert(ids_.end(), cells[c].begin(), cells[c].end());
    }
}

bool StoneIndex::covers(float X, float Z, float margin) const {
    if (xs_.empty()) {
        return false;
    }
    const int cx = static_cast<int>(std::floor((X - ox_) / CELL_M));
    const int cz = static_cast<int>(std::floor((Z - oz_) / CELL_M));
    if (cx < 0 || cz < 0 || cx >= w_ || cz >= h_) {
        return false;
    }
    const std::size_t c = static_cast<std::size_t>(cz) * static_cast<std::size_t>(w_) + static_cast<std::size_t>(cx);
    for (std::uint32_t k = first_[c]; k < first_[c + 1]; ++k) {
        const std::uint32_t i = ids_[k];
        const float r = rs_[i] + margin;
        if ((X - xs_[i]) * (X - xs_[i]) + (Z - zs_[i]) * (Z - zs_[i]) <= r * r) {
            return true;
        }
    }
    return false;
}

// --- r9: the white sheet ----------------------------------------------------------------

float sheet_weight(float drape) noexcept { return smoothstep01(SHEET_FROM_WD, SHEET_FULL_WD, drape); }

float sheet_offset(float a, float h, float e) noexcept {
    // One straight fall from the lift at h - SHEET_FALL_IN_M to the ground at
    // h + SHEET_MEET e and on down to -SHEET_DIVE_M: linear across the sub-
    // cells where the sheet meets the ground, so the line where it passes
    // under is straight, not toothed by the grid.
    const float a0 = h - SHEET_FALL_IN_M;
    const float a1 = h + SHEET_MEET * e;
    if (a <= a0) {
        return SHEET_LIFT_M;
    }
    return std::max(-SHEET_DIVE_M, SHEET_LIFT_M * (1.0f - (a - a0) / std::max(a1 - a0, 0.05f)));
}

SheetSample sheet_sample(std::span<const WhiteSec> secs, std::uint32_t k, float X, float Z) {
    SheetSample o;
    if (static_cast<std::size_t>(k) + 1 >= secs.size()) {
        return o;
    }
    const WhiteSec& A = secs[k];
    const WhiteSec& B = secs[k + 1];
    // The point's place in the quad the strip would draw between the two
    // cross lines (centre + offset along the interpolated left normal):
    // the t where P lies on the cross line at t, found by bisection. A
    // point between no two cross lines of the segment is not its.
    const float dx = B.x - A.x;
    const float dz = B.z - A.z;
    auto side = [&](float t) {
        const float cx0 = A.x + t * dx;
        const float cz0 = A.z + t * dz;
        const float lx0 = A.lx + t * (B.lx - A.lx);
        const float lz0 = A.lz + t * (B.lz - A.lz);
        return (X - cx0) * lz0 - (Z - cz0) * lx0;
    };
    const float f0 = side(0.0f);
    const float f1 = side(1.0f);
    float t = 0.0f;
    if ((f0 > 0.0f && f1 > 0.0f) || (f0 < 0.0f && f1 < 0.0f)) {
        // Past an end, or where the cross lines of a bend cross: measured
        // from the nearer end, so the vertex still has a height (the cell
        // beside a covered vertex keeps its four corners), never a cell of its own.
        o.cap = true;
        t = std::fabs(f0) <= std::fabs(f1) ? 0.0f : 1.0f;
    } else {
        float t0 = 0.0f;
        float t1 = 1.0f;
        float fa = f0;
        for (int it = 0; it < 24; ++it) {
            const float tm = 0.5f * (t0 + t1);
            const float fm = side(tm);
            if ((fm <= 0.0f) == (fa <= 0.0f)) {
                t0 = tm;
                fa = fm;
            } else {
                t1 = tm;
            }
        }
        t = 0.5f * (t0 + t1);
    }
    const float cx = A.x + t * dx;
    const float cz = A.z + t * dz;
    float lx = A.lx + t * (B.lx - A.lx);
    float lz = A.lz + t * (B.lz - A.lz);
    const float ll = std::hypot(lx, lz);
    if (ll > 1e-6f) {
        lx /= ll;
        lz /= ll;
    }
    const float px = X - cx;
    const float pz = Z - cz;
    o.a = std::hypot(px, pz);
    o.off = px * lx + pz * lz >= 0.0f ? o.a : -o.a;
    o.h = std::max(0.05f, o.off < 0.0f ? A.hl + t * (B.hl - A.hl) : A.hr + t * (B.hr - A.hr));
    o.e = std::max(0.05f, A.extra + t * (B.extra - A.extra));
    o.cov = o.a <= o.h ? 1.0f : std::clamp(1.0f - (o.a - o.h) / o.e, 0.0f, 1.0f);
    o.edge = o.a <= o.h ? 0.5f * o.a / o.h : 0.5f + 0.5f * std::min(1.0f, (o.a - o.h) / o.e);
    o.q = A.q + t * (B.q - A.q);
    o.w = A.w + t * (B.w - A.w);
    o.s = A.s + t * (B.s - A.s);
    o.top = std::min(A.top, B.top);  // r15
    o.clip = A.clip || B.clip;       // r21
    o.sunk = A.sunk + t * (B.sunk - A.sunk);
    o.speed = A.speed + t * (B.speed - A.speed);
    o.sec = k;
    o.cx = cx;
    o.cz = cz;
    o.nx = lx;
    o.nz = lz;
    o.hl = std::max(0.05f, A.hl + t * (B.hl - A.hl));
    o.hr = std::max(0.05f, A.hr + t * (B.hr - A.hr));
    o.hit = o.a <= o.h + o.e + SHEET_REACH_M;
    // r12: the level and the hang on this side.
    if (A.lv > -1.0e29f && B.lv > -1.0e29f) {
        o.lv = A.lv + t * (B.lv - A.lv);
        o.hang = o.off < 0.0f ? A.hgl + t * (B.hgl - A.hgl) : A.hgr + t * (B.hgr - A.hgr);
    }
    if (o.cap) {
        // r10 (headset feedback 6, item 1): past an end (or inside a bend)
        // the flow coordinates run on in the end's own frame, across and
        // along it (look round 4: the end's s for every such vertex drew
        // streaked fans), and the vertex keeps the end's weight, so the
        // cells there are drawn: a run's end has weight 0, and a bend's
        // inside is no longer a notch with a stepped, visible edge.
        const float tx = -lz;
        const float tz = lx;
        const float along = px * tx + pz * tz;
        const float across = px * lx + pz * lz;
        o.off = across;
        o.s = (t < 0.5f ? A.s : B.s) + along;
        // r12: past a run's end (not inside a bend) the sheet comes down to
        // its ground along the path as it does across.
        const bool run_start = t < 0.5f && A.brk && along < 0.0f;
        const bool run_end = t >= 0.5f && (static_cast<std::size_t>(k) + 2 >= secs.size() || secs[k + 2].brk) && along > 0.0f;
        if (run_start || run_end) {
            o.past = std::fabs(along);
        }
    }
    return o;
}

void white_sheet_levels(const GroundField& field, std::span<WhiteSec> secs) {
    const std::size_t n = secs.size();
    std::vector<float> gmin(n, 0.0f), lraw(n, 0.0f), bank(n, 0.0f), gl(n, 0.0f), gr(n, 0.0f);
    for (std::size_t k = 0; k < n; ++k) {
        const WhiteSec& S = secs[k];
        const float hl = std::max(S.hl, 0.05f);
        const float hr = std::max(S.hr, 0.05f);
        const float W = hl + hr;
        // The left side is the one of negative offset (sheet_sample: hl there).
        gl[k] = ground_drawn(field, S.x - S.lx * hl, S.z - S.lz * hl);
        gr[k] = ground_drawn(field, S.x + S.lx * hr, S.z + S.lz * hr);
        float lo = std::min(gl[k], gr[k]);
        float mid = -1.0e30f;
        const int m = std::max(2, static_cast<int>(std::ceil(W / SHEET_FILL_STEP_M)));
        for (int i = 0; i <= m; ++i) {
            const float o = -hl + W * static_cast<float>(i) / static_cast<float>(m);
            const float g = ground_drawn(field, S.x + S.lx * o, S.z + S.lz * o);
            lo = std::min(lo, g);
            if (o >= -0.5f * hl && o <= 0.5f * hr) {
                mid = std::max(mid, g);
            }
        }
        mid = std::max(mid, ground_drawn(field, S.x, S.z));
        const float bk = std::min(gl[k], gr[k]);
        const float d11 = std::clamp(bk - lo, 0.0f, std::min(SHEET_FILL_SHARE * W, SHEET_FILL_MAX_M));
        float L = lo + d11;
        L = std::max(L, std::min(mid + SHEET_COVER_M, bk + SHEET_HANG_MAX_M));
        L = std::min(L, lo + std::min(SHEET_DEPTH_MAX_SHARE * W, SHEET_DEPTH_MAX_M));
        gmin[k] = lo;
        lraw[k] = L;
        bank[k] = bk;
    }
    // Neighbours along each run; a run that ends where another piece's run
    // starts (the same cross line) runs on into it.
    constexpr std::size_t NONE = static_cast<std::size_t>(-1);
    std::vector<std::size_t> prev(n, NONE), next(n, NONE), twin(n, NONE);
    auto key = [&](std::size_t k) { return std::make_pair(std::llround(static_cast<double>(secs[k].x) * 50.0), std::llround(static_cast<double>(secs[k].z) * 50.0)); };
    std::vector<std::pair<std::pair<long long, long long>, std::size_t>> starts;
    for (std::size_t k = 0; k < n; ++k) {
        if (k > 0 && !secs[k].brk) {
            prev[k] = k - 1;
            next[k - 1] = k;
        }
        if (secs[k].brk) {
            starts.emplace_back(key(k), k);
        }
    }
    std::sort(starts.begin(), starts.end());
    for (std::size_t k = 0; k < n; ++k) {
        if (k + 1 < n && !secs[k + 1].brk) {
            continue;  // not a run's end
        }
        const auto kk = key(k);
        const auto it = std::lower_bound(starts.begin(), starts.end(), std::make_pair(kk, std::size_t{0}));
        if (it == starts.end() || it->first != kk || it->second == k) {
            continue;
        }
        const std::size_t j = it->second;
        twin[k] = j;
        if (twin[j] == NONE) {
            twin[j] = k;
        }
        if (k > 0 && prev[k] != NONE && prev[j] == NONE) {
            prev[j] = prev[k];
        }
        if (next[j] != NONE && next[k] == NONE) {
            next[k] = next[j];
        }
    }
    std::vector<float> D(n), M(n);
    for (std::size_t k = 0; k < n; ++k) {
        D[k] = lraw[k] - gmin[k];
    }
    // Smoothed along the run: the extreme over five sections, then 1-2-1
    // twice, so the result is never on the wrong side of the section's own.
    auto smooth = [&](const std::vector<float>& in, bool up) {
        std::vector<float> out(n);
        for (std::size_t k = 0; k < n; ++k) {
            float v = in[k];
            for (std::size_t j = prev[k], c = 0; j != NONE && c < 2; j = prev[j], ++c) {
                v = up ? std::max(v, in[j]) : std::min(v, in[j]);
            }
            for (std::size_t j = next[k], c = 0; j != NONE && c < 2; j = next[j], ++c) {
                v = up ? std::max(v, in[j]) : std::min(v, in[j]);
            }
            out[k] = v;
        }
        for (int pass = 0; pass < 2; ++pass) {
            std::vector<float> S(n);
            for (std::size_t k = 0; k < n; ++k) {
                const float mp = prev[k] != NONE ? out[prev[k]] : out[k];
                const float mn = next[k] != NONE ? out[next[k]] : out[k];
                S[k] = 0.25f * (mp + 2.0f * out[k] + mn);
            }
            out.swap(S);
        }
        return out;
    };
    // The depth over the low point, smoothed up; the ceiling (the lower
    // bank + the hang, or the section's own level where that is higher) as
    // a level, smoothed down.
    std::vector<float> C(n);
    for (std::size_t k = 0; k < n; ++k) {
        C[k] = std::max(lraw[k], bank[k] + SHEET_HANG_MAX_M);
    }
    M = smooth(D, true);
    C = smooth(C, false);
    std::vector<float> lv(n);
    for (std::size_t k = 0; k < n; ++k) {
        lv[k] = std::max(std::min(gmin[k] + M[k], C[k]), lraw[k]);
    }
    // No hump: a level more than SHEET_HUMP_M over the mean of its two
    // neighbours comes down to it (the middle's floor still covers the bed).
    for (int pass = 0; pass < 2; ++pass) {
        std::vector<float> o = lv;
        for (std::size_t k = 0; k < n; ++k) {
            if (prev[k] != NONE && next[k] != NONE) {
                o[k] = std::min(lv[k], 0.5f * (lv[prev[k]] + lv[next[k]]) + SHEET_HUMP_M);
            }
        }
        lv.swap(o);
    }
    for (std::size_t k = 0; k < n; ++k) {
        if (twin[k] != NONE) {
            const float L = std::max(lv[k], lv[twin[k]]);
            lv[k] = L;
            lv[twin[k]] = L;
        }
    }
    for (std::size_t k = 0; k < n; ++k) {
        if (secs[k].sunk > 0.0f) {
            // r21: a section in its carved bed lies on its sunk surface.
            lv[k] += std::clamp(secs[k].sunk, 0.0f, 1.0f) * (secs[k].surf - lv[k]);
        }
        secs[k].lv = lv[k];
        secs[k].hgl = std::max(0.0f, lv[k] - gl[k]);
        secs[k].hgr = std::max(0.0f, lv[k] - gr[k]);
    }
}

SheetVertex sheet_vertex(const GroundField& field, const SheetSample& sm, float X, float Z) {
    SheetVertex v;
    const float g = ground_drawn(field, X, Z);
    v.edge = sm.edge;
    if (!(sm.lv > -1.0e29f)) {
        v.y = g + sheet_offset(sm.a, sm.h, sm.e);
        return v;
    }
    // The level over this vertex's ground; under its ground at 1:2.
    const float u = sm.lv - g;
    float t = u >= 0.0f ? u + SHEET_LIFT_M : std::max(-SHEET_DIVE_M, SHEET_LIFT_M + 2.0f * u);
    // The middle half of the width is never bare.
    const float m0 = 0.5f * sm.h + SHEET_FLOOR_OUT_M;
    const float m1 = m0 + 0.5f;
    const float floor_t = sm.a <= m0 ? SHEET_LIFT_M : SHEET_LIFT_M - (SHEET_LIFT_M + SHEET_DIVE_M) * (sm.a - m0) / std::max(m1 - m0, 0.05f);
    t = std::max(t, floor_t);
    // Down to the ground past the width, further where the level hangs over the bank.
    const float hang = std::clamp(sm.hang, 0.0f, SHEET_HANG_MAX_M + 0.15f);
    // r21: in a carved bed the half width is the wet half, where the level
    // meets the bank: the fall to the ground starts there, not inside it.
    const float a0 = sm.h - (1.0f - std::clamp(sm.sunk, 0.0f, 1.0f)) * SHEET_FALL_IN_M;
    const float base = SHEET_FALL_IN_M + SHEET_MEET * sm.e;
    const float span = std::max(base, SHEET_FALL_SLOPE * hang);
    if (sm.a > a0) {
        t = std::min(t, std::max(-SHEET_DIVE_M, (SHEET_LIFT_M + hang) * (1.0f - (sm.a - a0) / span)));
    }
    if (sm.past > 0.0f) {
        // Past a run's end, along the path the same way.
        const float he = std::clamp(sm.lv - ground_drawn(field, sm.cx, sm.cz), 0.0f, SHEET_HANG_MAX_M + 0.15f);
        const float span_e = std::max(base, SHEET_FALL_SLOPE * he);
        t = std::min(t, std::max(-SHEET_DIVE_M, (SHEET_LIFT_M + he) * (1.0f - sm.past / span_e)));
    }
    if (sm.clip && (sm.a > sm.h + sm.e || sm.past > sm.e)) {
        // r21: clipped at the soft edge: past it (or past a run's end by
        // more than it) the sheet stands over no ground, so no ring cell
        // beyond the strip is drawn as a square of water.
        t = std::min(t, -SHEET_DIVE_M);
    }
    v.y = g + t;
    if (sm.top < 1.0e29f && g < sm.top - SHEET_UNDER_TOP_M) {
        // r15 (headset feedback 11, item 4): where the other water covers
        // this vertex the sheet never stands above that water's surface (on
        // a bar or bank over it the sheet keeps its own height).
        v.y = std::min(v.y, std::max(sm.top - SHEET_UNDER_TOP_M, g + 0.01f));
        t = v.y - g;
    }
    v.fill = std::max(0.0f, t - SHEET_LIFT_M);
    if (sm.a > sm.h) {
        // The edge value reaches 0.75 only past where the sheet meets the ground.
        const float e_eff = std::max(sm.e, 2.0f * (a0 + span - sm.h) + 0.05f);
        v.edge = 0.5f + 0.5f * std::min(1.0f, (sm.a - sm.h) / e_eff);
    } else {
        // Where the water meets a bank or runs thin over a rock: ragged and
        // foamy (below 0.75, the edge of the strip proper).
        v.edge = std::max(v.edge, 0.72f * (1.0f - smoothstep01(0.0f, 0.25f, u)));
        if (u < 0.0f) {
            // r17 (headset feedback 13): above the waterline it grows on
            // with the height over the level (0.745 at 0.5 m, still below
            // 0.75), so the shader's fringe can thin to flecks and stop
            // within a few decimetres instead of lying on the wall as a slab.
            v.edge = std::max(v.edge, 0.72f + 0.025f * smoothstep01(0.0f, 0.5f, -u));
        }
    }
    return v;
}

namespace {

// Strictly better: nearer (a / h), then stronger (cov w), then the smaller
// segment. Nearest first: a segment's end cap that won by a little more
// weight gave its flow coordinates (s fixed, the offset radial) to the
// vertices round it, which drew the foam as rings.
bool sheet_better(const SheetSample& x, const SheetSample& y) {
    if (x.cap != y.cap) {
        return !x.cap;
    }
    const float nx = x.a / x.h;
    const float ny = y.a / y.h;
    if (std::fabs(nx - ny) > 1e-4f) {
        return nx < ny;
    }
    const float sx = x.cov * x.w;
    const float sy = y.cov * y.w;
    if (std::fabs(sx - sy) > 1e-6f) {
        return sx > sy;
    }
    return x.sec < y.sec;
}

}  // namespace

SheetSample sheet_best(std::span<const WhiteSec> secs, std::span<const std::uint32_t> segs, float X, float Z) {
    SheetSample best;
    for (const std::uint32_t k : segs) {
        const SheetSample sm = sheet_sample(secs, k, X, Z);
        if (sm.hit && (!best.hit || sheet_better(sm, best))) {
            best = sm;
        }
    }
    return best;
}

std::vector<std::vector<std::uint32_t>> white_sheet_buckets(std::span<const WhiteSec> secs, float origin, int tiles) {
    std::vector<std::vector<std::uint32_t>> out(static_cast<std::size_t>(std::max(tiles, 0)) * static_cast<std::size_t>(std::max(tiles, 0)));
    const float T = static_cast<float>(SURFACE_TILE_M);
    for (std::size_t k = 0; k + 1 < secs.size(); ++k) {
        const WhiteSec& A = secs[k];
        const WhiteSec& B = secs[k + 1];
        if (B.brk || (A.w <= 0.0f && B.w <= 0.0f)) {
            continue;
        }
        const float R = std::max({A.hl, A.hr, B.hl, B.hr}) + std::max(A.extra, B.extra) + SHEET_REACH_M;
        const int x0 = std::clamp(static_cast<int>(std::floor((std::min(A.x, B.x) - R - origin) / T)), 0, tiles - 1);
        const int x1 = std::clamp(static_cast<int>(std::floor((std::max(A.x, B.x) + R - origin) / T)), 0, tiles - 1);
        const int z0 = std::clamp(static_cast<int>(std::floor((std::min(A.z, B.z) - R - origin) / T)), 0, tiles - 1);
        const int z1 = std::clamp(static_cast<int>(std::floor((std::max(A.z, B.z) + R - origin) / T)), 0, tiles - 1);
        for (int tz = z0; tz <= z1; ++tz) {
            for (int tx = x0; tx <= x1; ++tx) {
                out[static_cast<std::size_t>(tz) * static_cast<std::size_t>(tiles) + static_cast<std::size_t>(tx)].push_back(static_cast<std::uint32_t>(k));
            }
        }
    }
    return out;
}

WaterMeshData white_sheet_tile(const GroundField& field, std::span<const WhiteSec> secs, std::span<const std::uint32_t> segs,
                               std::span<const WaterStone> stones, int tx, int tz, float origin) {
    WaterMeshData out;
    const Layout& L = field.layout;
    if (segs.empty() || field.heights.empty() || L.n < 2 || !(L.spacing > 0.0f)) {
        return out;
    }
    const int n = std::max(1, static_cast<int>(std::lround(L.spacing / WHITE_SUB_M)));
    const float sub = L.spacing / static_cast<float>(n);
    const std::int64_t cells = static_cast<std::int64_t>(L.n - 1) * n;  // sub-cells per side
    const std::int64_t kw = cells + 2;
    const float T = static_cast<float>(SURFACE_TILE_M);
    const float x0 = origin + static_cast<float>(tx) * T;
    const float z0 = origin + static_cast<float>(tz) * T;
    // The tile's sub-cells (by their lower-left vertex).
    const std::int64_t ci0 = std::max<std::int64_t>(0, static_cast<std::int64_t>(std::ceil((x0 - L.origin) / sub - 1e-4f)));
    const std::int64_t ci1 = std::min<std::int64_t>(cells - 1, static_cast<std::int64_t>(std::ceil((x0 + T - L.origin) / sub - 1e-4f)) - 1);
    const std::int64_t cj0 = std::max<std::int64_t>(0, static_cast<std::int64_t>(std::ceil((z0 - L.origin) / sub - 1e-4f)));
    const std::int64_t cj1 = std::min<std::int64_t>(cells - 1, static_cast<std::int64_t>(std::ceil((z0 + T - L.origin) / sub - 1e-4f)) - 1);
    if (ci0 > ci1 || cj0 > cj1) {
        return out;
    }
    // Every sub-vertex a segment reaches, with its sample.
    std::vector<std::pair<std::uint64_t, SheetSample>> found;
    for (const std::uint32_t k : segs) {
        const WhiteSec& A = secs[k];
        const WhiteSec& B = secs[k + 1];
        const float R = std::max({A.hl, A.hr, B.hl, B.hr}) + std::max(A.extra, B.extra) + SHEET_REACH_M;
        const std::int64_t i0 = std::max(ci0, static_cast<std::int64_t>(std::floor((std::min(A.x, B.x) - R - L.origin) / sub)));
        const std::int64_t i1 = std::min(ci1 + 1, static_cast<std::int64_t>(std::ceil((std::max(A.x, B.x) + R - L.origin) / sub)));
        const std::int64_t j0 = std::max(cj0, static_cast<std::int64_t>(std::floor((std::min(A.z, B.z) - R - L.origin) / sub)));
        const std::int64_t j1 = std::min(cj1 + 1, static_cast<std::int64_t>(std::ceil((std::max(A.z, B.z) + R - L.origin) / sub)));
        for (std::int64_t j = j0; j <= j1; ++j) {
            for (std::int64_t i = i0; i <= i1; ++i) {
                const float X = L.origin + static_cast<float>(i) * sub;
                const float Z = L.origin + static_cast<float>(j) * sub;
                const SheetSample sm = sheet_sample(secs, k, X, Z);
                if (sm.hit) {
                    found.emplace_back(static_cast<std::uint64_t>(j * kw + i), sm);
                }
            }
        }
    }
    if (found.empty()) {
        return out;
    }
    std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) {
        if (a.first != b.first) {
            return a.first < b.first;
        }
        return sheet_better(a.second, b.second);
    });
    std::vector<std::uint64_t> keys;
    std::vector<SheetSample> best;
    for (const auto& [key, sm] : found) {
        if (keys.empty() || keys.back() != key) {
            keys.push_back(key);
            best.push_back(sm);
        }
    }
    // The cells touching a covered vertex.
    std::vector<std::uint64_t> cellv;
    for (std::size_t v = 0; v < keys.size(); ++v) {
        if (!(best[v].cov > 0.0f && best[v].w > 0.0f)) {
            continue;
        }
        const auto i = static_cast<std::int64_t>(keys[v] % static_cast<std::uint64_t>(kw));
        const auto j = static_cast<std::int64_t>(keys[v] / static_cast<std::uint64_t>(kw));
        for (std::int64_t cj = j - 1; cj <= j; ++cj) {
            for (std::int64_t ci = i - 1; ci <= i; ++ci) {
                if (ci >= ci0 && ci <= ci1 && cj >= cj0 && cj <= cj1) {
                    cellv.push_back(static_cast<std::uint64_t>(cj * kw + ci));
                }
            }
        }
    }
    std::sort(cellv.begin(), cellv.end());
    cellv.erase(std::unique(cellv.begin(), cellv.end()), cellv.end());
    // r12 (headset feedback 8): the outline never stands in the open: a
    // cell is also drawn beside a corner that stands over its ground (a run's
    // end at weight 0, a level hanging over a bank), up to three rings out.
    {
        std::vector<float> above(keys.size(), std::numeric_limits<float>::quiet_NaN());
        auto stands = [&](std::uint64_t key) {
            const auto it = std::lower_bound(keys.begin(), keys.end(), key);
            if (it == keys.end() || *it != key) {
                return false;
            }
            const auto v = static_cast<std::size_t>(it - keys.begin());
            if (std::isnan(above[v])) {
                const auto i = static_cast<std::int64_t>(key % static_cast<std::uint64_t>(kw));
                const auto j = static_cast<std::int64_t>(key / static_cast<std::uint64_t>(kw));
                const float X = L.origin + static_cast<float>(i) * sub;
                const float Z = L.origin + static_cast<float>(j) * sub;
                above[v] = sheet_vertex(field, best[v], X, Z).y - ground_drawn(field, X, Z);
            }
            return above[v] > 0.0f;
        };
        auto has_all = [&](std::uint64_t c) {
            for (const std::uint64_t k : {c, c + 1, c + static_cast<std::uint64_t>(kw), c + static_cast<std::uint64_t>(kw) + 1}) {
                if (!std::binary_search(keys.begin(), keys.end(), k)) {
                    return false;
                }
            }
            return true;
        };
        std::vector<std::uint64_t> ring = cellv;
        for (int pass = 0; pass < 3 && !ring.empty(); ++pass) {
            std::vector<std::uint64_t> add;
            for (const std::uint64_t c : ring) {
                for (const std::uint64_t k : {c, c + 1, c + static_cast<std::uint64_t>(kw), c + static_cast<std::uint64_t>(kw) + 1}) {
                    if (!stands(k)) {
                        continue;
                    }
                    const auto i = static_cast<std::int64_t>(k % static_cast<std::uint64_t>(kw));
                    const auto j = static_cast<std::int64_t>(k / static_cast<std::uint64_t>(kw));
                    for (std::int64_t cj = j - 1; cj <= j; ++cj) {
                        for (std::int64_t ci = i - 1; ci <= i; ++ci) {
                            const auto nc = static_cast<std::uint64_t>(cj * kw + ci);
                            if (ci >= ci0 && ci <= ci1 && cj >= cj0 && cj <= cj1 && !std::binary_search(cellv.begin(), cellv.end(), nc) && has_all(nc)) {
                                add.push_back(nc);
                            }
                        }
                    }
                }
            }
            std::sort(add.begin(), add.end());
            add.erase(std::unique(add.begin(), add.end()), add.end());
            std::vector<std::uint64_t> merged;
            std::merge(cellv.begin(), cellv.end(), add.begin(), add.end(), std::back_inserter(merged));
            cellv.swap(merged);
            ring.swap(add);
        }
    }
    // Stones in the stream: foam round them (a grid of 8 m cells over the tile).
    constexpr float SC = 8.0f;
    constexpr int SG = SURFACE_TILE_M / 8 + 2;
    std::vector<std::vector<std::uint32_t>> sgrid(static_cast<std::size_t>(SG) * SG);
    for (std::size_t i = 0; i < stones.size(); ++i) {
        const WaterStone& st = stones[i];
        const float r = 0.5f * st.d + SHEET_STONE_RIM_M;
        const int a0 = static_cast<int>(std::floor((st.x - r - x0) / SC)) + 1, a1 = static_cast<int>(std::floor((st.x + r - x0) / SC)) + 1;
        const int b0 = static_cast<int>(std::floor((st.z - r - z0) / SC)) + 1, b1 = static_cast<int>(std::floor((st.z + r - z0) / SC)) + 1;
        for (int b = std::max(b0, 0); b <= std::min(b1, SG - 1); ++b) {
            for (int a = std::max(a0, 0); a <= std::min(a1, SG - 1); ++a) {
                sgrid[static_cast<std::size_t>(b) * SG + static_cast<std::size_t>(a)].push_back(static_cast<std::uint32_t>(i));
            }
        }
    }
    auto stone_rim = [&](float X, float Z) {
        const int a = static_cast<int>(std::floor((X - x0) / SC)) + 1;
        const int b = static_cast<int>(std::floor((Z - z0) / SC)) + 1;
        if (a < 0 || b < 0 || a >= SG || b >= SG) {
            return 0.0f;
        }
        float r = 0.0f;
        for (const std::uint32_t i : sgrid[static_cast<std::size_t>(b) * SG + static_cast<std::size_t>(a)]) {
            const WaterStone& st = stones[i];
            const float dd = std::hypot(X - st.x, Z - st.z);
            r = std::max(r, 1.0f - smoothstep01(0.4f * st.d, 0.5f * st.d + SHEET_STONE_RIM_M, dd));
        }
        return r;
    };
    std::vector<std::int32_t> vid(keys.size(), -1);
    auto vertex = [&](std::uint64_t key) -> std::int32_t {
        const auto it = std::lower_bound(keys.begin(), keys.end(), key);
        if (it == keys.end() || *it != key) {
            return -1;
        }
        const auto v = static_cast<std::size_t>(it - keys.begin());
        if (vid[v] >= 0) {
            return vid[v];
        }
        const SheetSample& sm = best[v];
        const WhiteSec& S = secs[sm.sec];
        const auto i = static_cast<std::int64_t>(key % static_cast<std::uint64_t>(kw));
        const auto j = static_cast<std::int64_t>(key / static_cast<std::uint64_t>(kw));
        const float X = L.origin + static_cast<float>(i) * sub;
        const float Z = L.origin + static_cast<float>(j) * sub;
        const float g = ground_drawn(field, X, Z);
        const SheetVertex sv = sheet_vertex(field, sm, X, Z);  // r11: the V filled
        const float Y = sv.y;
        vid[v] = static_cast<std::int32_t>(out.alpha.size());
        out.positions.insert(out.positions.end(), {X, Y, Z});
        out.custom0.insert(out.custom0.end(), {sm.off, sm.s, sm.speed, S.kind});
        out.alpha.push_back(std::clamp(sm.w, 0.0f, 1.0f));
        out.white.push_back(sm.q);
        out.edge.push_back(sv.edge);
        out.fill.push_back(sv.fill);
        out.rim.push_back(sm.cov > 0.0f ? stone_rim(X, Z) : 0.0f);
        out.uv.insert(out.uv.end(), {S.ax, S.az});
        out.uv2.insert(out.uv2.end(), {2.0f, S.base_speed});
        for (int l = 1; l <= 4; ++l) {
            const float margin = 0.03f * static_cast<float>(1 << l);
            out.custom1.push_back(std::max(0.0f, lod_surface(field, X, Z, l) + margin - std::max(Y, g)));
        }
        return vid[v];
    };
    for (const std::uint64_t c : cellv) {
        const std::int32_t v00 = vertex(c);
        const std::int32_t v10 = vertex(c + 1);
        const std::int32_t v01 = vertex(c + static_cast<std::uint64_t>(kw));
        const std::int32_t v11 = vertex(c + static_cast<std::uint64_t>(kw) + 1);
        if (v00 < 0 || v10 < 0 || v01 < 0 || v11 < 0) {
            continue;
        }
        // The ground's own diagonal, (i, j) to (i + 1, j + 1).
        tri(out.indices, out.positions, static_cast<std::uint32_t>(v00), static_cast<std::uint32_t>(v10), static_cast<std::uint32_t>(v11));
        tri(out.indices, out.positions, static_cast<std::uint32_t>(v00), static_cast<std::uint32_t>(v11), static_cast<std::uint32_t>(v01));
    }
    return out;
}

SheetJoinReport sheet_join_report(const GroundField& field, std::span<const WhiteSec> secs, std::span<const WaterMeshData> sheets) {
    SheetJoinReport r;
    const Layout& L = field.layout;
    if (field.heights.empty() || L.n < 2 || !(L.spacing > 0.0f)) {
        return r;
    }
    const int n = std::max(1, static_cast<int>(std::lround(L.spacing / WHITE_SUB_M)));
    const float sub = L.spacing / static_cast<float>(n);
    auto ij = [&](float X, float Z) {
        return std::make_pair(static_cast<std::int64_t>(std::lround((X - L.origin) / sub)), static_cast<std::int64_t>(std::lround((Z - L.origin) / sub)));
    };
    auto pack = [](std::int64_t i, std::int64_t j) { return (static_cast<std::uint64_t>(j) << 32) | static_cast<std::uint64_t>(i); };
    // Every sheet vertex (the highest where tiles share one) and every cell drawn.
    std::vector<std::pair<std::uint64_t, float>> verts;
    std::vector<std::uint64_t> cells;
    for (const WaterMeshData& sh : sheets) {
        for (std::size_t v = 0; v < sh.vertex_count(); ++v) {
            const auto [i, j] = ij(sh.positions[3 * v], sh.positions[3 * v + 2]);
            verts.emplace_back(pack(i, j), sh.positions[3 * v + 1]);
        }
        for (std::size_t t = 0; t + 2 < sh.indices.size(); t += 3) {
            std::int64_t i0 = INT64_MAX, j0 = INT64_MAX;
            for (int e = 0; e < 3; ++e) {
                const std::uint32_t v = sh.indices[t + static_cast<std::size_t>(e)];
                const auto [i, j] = ij(sh.positions[3 * v], sh.positions[3 * v + 2]);
                i0 = std::min(i0, i);
                j0 = std::min(j0, j);
            }
            cells.push_back(pack(i0, j0));
        }
    }
    std::sort(verts.begin(), verts.end());
    std::sort(cells.begin(), cells.end());
    cells.erase(std::unique(cells.begin(), cells.end()), cells.end());
    auto vy = [&](std::int64_t i, std::int64_t j) -> std::optional<float> {
        const std::uint64_t k = pack(i, j);
        auto it = std::lower_bound(verts.begin(), verts.end(), std::make_pair(k, -1.0e30f));
        if (it == verts.end() || it->first != k) {
            return std::nullopt;
        }
        return it->second;
    };
    // The surface at (X, Z) on the drawn triangle (diagonal (i, j) to (i + 1, j + 1)).
    auto surface = [&](float X, float Z) -> std::optional<float> {
        const float fx = (X - L.origin) / sub;
        const float fz = (Z - L.origin) / sub;
        const auto i = static_cast<std::int64_t>(std::floor(fx));
        const auto j = static_cast<std::int64_t>(std::floor(fz));
        if (!std::binary_search(cells.begin(), cells.end(), pack(i, j))) {
            return std::nullopt;
        }
        const auto y00 = vy(i, j), y10 = vy(i + 1, j), y01 = vy(i, j + 1), y11 = vy(i + 1, j + 1);
        if (!y00 || !y10 || !y01 || !y11) {
            return std::nullopt;
        }
        const float a = fx - static_cast<float>(i);
        const float b = fz - static_cast<float>(j);
        return a >= b ? *y00 + a * (*y10 - *y00) + b * (*y11 - *y10) : *y00 + b * (*y01 - *y00) + a * (*y11 - *y01);
    };
    for (std::size_t k = 0; k + 1 < secs.size(); ++k) {
        const WhiteSec& A = secs[k];
        const WhiteSec& B = secs[k + 1];
        if (B.brk) {
            continue;
        }
        const float len = std::hypot(B.x - A.x, B.z - A.z);
        const int steps = std::max(1, static_cast<int>(std::ceil(len / 0.5f)));
        bool have = false;
        float py = 0.0f, pg = 0.0f;
        for (int s = 0; s <= steps; ++s) {
            const float t = static_cast<float>(s) / static_cast<float>(steps);
            const float w = A.w + t * (B.w - A.w);
            if (w < 0.5f) {
                have = false;
                continue;
            }
            const float cx = A.x + t * (B.x - A.x);
            const float cz = A.z + t * (B.z - A.z);
            float lx = A.lx + t * (B.lx - A.lx);
            float lz = A.lz + t * (B.lz - A.lz);
            const float ll = std::hypot(lx, lz);
            if (ll > 1e-6f) {
                lx /= ll;
                lz /= ll;
            }
            ++r.points;
            const std::optional<float> y = surface(cx, cz);
            const float g = ground_drawn(field, cx, cz);
            if (!y) {
                if (r.holes++ == 0) {
                    r.hole_x = cx;
                    r.hole_z = cz;
                }
                have = false;
                continue;
            }
            if (have) {
                const float st = std::fabs(*y - py) - std::fabs(g - pg);
                if (st > SHEET_STEP_TOL_M) {
                    ++r.steps;
                }
                if (st > r.worst_step) {
                    r.worst_step = st;
                    r.step_x = cx;
                    r.step_z = cz;
                }
            }
            have = true;
            py = *y;
            pg = g;
            // The middle half of the width.
            const float hl = A.hl + t * (B.hl - A.hl);
            const float hr = A.hr + t * (B.hr - A.hr);
            const int m = std::max(1, static_cast<int>(std::ceil(0.5f * (hl + hr) / 0.25f)));
            for (int i = 0; i <= m; ++i) {
                const float o = -0.5f * hl + 0.5f * (hl + hr) * static_cast<float>(i) / static_cast<float>(m);
                if ((o < 0.0f ? hl : hr) < 1.0f) {
                    continue;  // narrower than the mesh resolves
                }
                const float X = cx + lx * o;
                const float Z = cz + lz * o;
                ++r.mid_points;
                const std::optional<float> ys = surface(X, Z);
                const float gm = ground_drawn(field, X, Z);
                const float under = ys ? gm - *ys : 1.0f;
                if (under > 0.0f) {
                    if (r.bare++ == 0 || under > r.worst_bare) {
                        r.worst_bare = under;
                        r.bare_x = X;
                        r.bare_z = Z;
                    }
                }
            }
        }
    }
    return r;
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
        if (p.ribbon && p.ribbon_rise && *p.ribbon_rise > -0.5f && (*p.ribbon)[0] < (*p.ribbon)[1] + RIBBON_REACH_MM + RIBBON_REACH_CLEAR_MM) {
            return false;  // r18: on a low bank the strip's level surface reaches it
        }
        return true;
    case FilterKind::cover:
        if (p.depth && *p.depth > 0.0f) {
            return false;
        }
        if (p.ribbon && p.ribbon_rise && *p.ribbon_rise > 0.0f && (*p.ribbon)[0] < (*p.ribbon)[1] + RIBBON_REACH_MM) {
            return false;  // r18
        }
        return !(p.ribbon && (*p.ribbon)[0] < (*p.ribbon)[1] + COVER_RIBBON_CLEAR_MM);
    case FilterKind::reed:
        if ((p.depth && *p.depth > 0.6f) || p.on_sea) {
            return false;
        }
        // r9 (headset feedback 5, item 6): reeds on the bank, none in a stream.
        return !(p.ribbon && (*p.ribbon)[0] < (*p.ribbon)[1] + REED_RIBBON_CLEAR_MM);
    case FilterKind::boulder:
        return true;
    }
    return true;
}

bool WaterFilter::keep(FilterKind kind, float X, float Z) const {
    if (!on() || kind == FilterKind::boulder) {
        return true;
    }
    // r6.4: plants give way to the stones along water (the footprint rule
    // of V3D-11 feedback 3: a trunk's radius, a cover instance's margin).
    if (stones != nullptr && stones->covers(X, Z, kind == FilterKind::tree ? 0.40f : 0.10f)) {
        return false;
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
            std::int64_t wet = ribbon_wet_half(*model, r);  // r10: a sunk stream's water
            if (model->canyon_floor_mm(static_cast<std::uint32_t>(r.piece), r.hit) != NO_LEVEL) {
                // r15 (headset feedback 11, item 1): a held stream fills its
                // canyon's floor to the walls; no grass stands in that water.
                wet = std::max(wet, model->canyon_half_mm(static_cast<std::uint32_t>(r.piece), r.hit));  // r19: tapered at the ends
            }
            fp.ribbon = std::array<std::int64_t, 2>{r.hit.r, wet};
            if (kind != FilterKind::reed && r.hit.r < wet + RIBBON_REACH_MM + RIBBON_REACH_CLEAR_MM) {
                if (std::optional<float> surf = model->ribbon_surface_m(static_cast<std::uint32_t>(r.piece), r.hit)) {
                    // A sunk stream's water lies at its bed's surface (r10).
                    const WaterModel::SunkBed sb = model->sunk_bed(static_cast<std::uint32_t>(r.piece), r.hit);
                    if (sb.sigma > 0.0f) {
                        *surf = std::min(*surf, model->relief.map(static_cast<float>(sb.surf_mm) / 1000.0f));
                    }
                    fp.ribbon_rise = *surf - ground_drawn(*field, X, Z);
                }
            }
        }
    }
    return filter_keeps(kind, fp);
}

float WaterFilter::bank_band(float X, float Z) const {
    if (!on() || !model->carve || model->rocky_at(X, Z)) {
        return 0.0f;
    }
    const PointMm v{std::llround(static_cast<double>(X) * 1000.0), std::llround(static_cast<double>(Z) * 1000.0)};
    const NearPiece r = model->nearest(v, false, true);
    if (r.piece < 0) {
        return 0.0f;
    }
    const Piece& p = model->net.pieces[static_cast<std::size_t>(r.piece)];
    if (p.kind != PieceKind::ribbon || 2 * r.half > 6000 || model->ribbon_white(static_cast<std::uint32_t>(r.piece), r.hit) >= 0.15f) {
        return 0.0f;
    }
    if (ground_drawn_slope(*field, X, Z) > 0.20f) {
        return 0.0f;
    }
    const float past = static_cast<float>(r.hit.r - ribbon_wet_half(*model, r)) / 1000.0f;
    return 1.0f - smoothstep01(BANK_BAND_FULL_M, BANK_BAND_END_M, past);
}

std::optional<std::array<float, 3>> WaterFilter::piece_edge(float X, float Z, bool channels) const {
    if (!on()) {
        return std::nullopt;
    }
    const PointMm v{std::llround(static_cast<double>(X) * 1000.0), std::llround(static_cast<double>(Z) * 1000.0)};
    const NearPiece r = model->nearest(v, channels, !channels);
    if (r.piece < 0) {
        return std::nullopt;
    }
    const auto k = static_cast<std::uint32_t>(r.piece);
    const Piece& p = model->net.pieces[static_cast<std::size_t>(r.piece)];
    const bool channel = p.kind == PieceKind::channel;
    const std::int64_t wet = channel ? r.half : ribbon_wet_half(*model, r);
    const float q = channel ? model->channel_white(k, r.hit) : model->ribbon_white(k, r.hit);
    return std::array<float, 3>{static_cast<float>(r.hit.r - wet) / 1000.0f, q, static_cast<float>(wet) / 1000.0f};
}

// --- Cameras ---------------------------------------------------------------------------------

float fly_floor_ground(float ground, std::optional<float> level, float margin) noexcept {
    return level ? std::max(ground, *level + EYE_ABOVE_WATER_M - margin) : ground;
}

float wade_support(float ground, std::optional<float> level) noexcept {
    return level ? std::max(ground, *level - WADE_DEPTH_M) : ground;
}

float swim_support(float ground, std::optional<float> level, float eye) noexcept {
    return level ? std::max({ground, *level - WADE_DEPTH_M, *level + SWIM_EYE_M - eye}) : ground;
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
    // r6: the floor of 0.30 from 0.10 m (the shader's).
    return std::clamp(std::max(water_absorb(k, t), 0.30f * smoothstep01(0.0f, 0.10f, t)) + 0.6f * fresnel * smoothstep01(0.0f, 0.4f, t), 0.0f, 1.0f) *
           colour_a;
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
    // 5.1: one lit shader, blend_mix, depth_draw_never, cull_back. r3
    // (headset feedback 1): no depth texture; the thickness t comes from data
    // (A: the sea's texture, the inland vertices), the same from every angle
    // and in both eyes.
    return R"(shader_type spatial;
render_mode blend_mix, depth_draw_never, cull_back, specular_schlick_ggx;

uniform sampler2D sea_tex : filter_linear_mipmap, repeat_disable;
uniform vec4 sea_rect = vec4(0.0, 0.0, 0.0, 0.0);
uniform float sea_depth_max = 16.0;
uniform sampler2D normal_tex : filter_linear_mipmap_anisotropic, repeat_enable;
// r6 (6.3): the foam texture, streaks stretched 1:4 along v (the flow).
uniform sampler2D foam_tex : filter_linear_mipmap_anisotropic, repeat_enable;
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
uniform float ground_spacing = 4.0;
// r4 (finding 2): the drawn ground under the inland water, per pixel.
uniform sampler2D gnd_index : filter_nearest;
uniform sampler2D gnd_atlas : filter_nearest;
uniform vec4 gnd_grid = vec4(0.0, 4.0, 16.0, 64.0);  // origin, spacing, per, cols
uniform float gnd_tiles = 0.0;
// V3D-14 r7 (6.11): water under corruption, murky and dull.
uniform bool murk_on = false;
uniform sampler2D murk_tex : filter_linear, repeat_disable;
uniform vec4 murk_rect = vec4(0.0, 0.0, 0.0, 0.0);
uniform vec3 murk_shallow = vec3(0.330, 0.325, 0.220);
uniform vec3 murk_deep = vec3(0.150, 0.150, 0.095);
global uniform vec3 unmapped_camera;

varying vec3 w_pos;
varying vec4 c0;
varying float v_alpha;
varying float v_base;
varying float v_t;
varying float v_sea;
varying float v_lift;
varying float v_white;
varying float v_edge;
varying float v_rim;
varying float v_stone;
varying float v_mud;
varying float v_stain;
varying float v_far;

// r4: the ground on the drawn triangulation at world XZ; ok false outside the atlas.
float ground_px(vec2 xz, out bool ok) {
    ok = false;
    if (gnd_tiles < 0.5) {
        return 0.0;
    }
    vec2 f = (xz - vec2(gnd_grid.x)) / gnd_grid.y;
    float per = gnd_grid.z;
    vec2 tf = floor(f / per);
    if (tf.x < 0.0 || tf.y < 0.0 || tf.x >= gnd_tiles || tf.y >= gnd_tiles) {
        return 0.0;
    }
    float slot = texelFetch(gnd_index, ivec2(tf), 0).r - 1.0;
    if (slot < -0.5) {
        return 0.0;
    }
    ok = true;
    vec2 l = f - tf * per;
    vec2 i = clamp(floor(l), vec2(0.0), vec2(per - 1.0));
    vec2 fr = l - i;
    slot = floor(slot + 0.5);
    ivec2 b = ivec2(vec2(mod(slot, gnd_grid.w), floor(slot / gnd_grid.w)) * (per + 1.0) + i);
    float h00 = texelFetch(gnd_atlas, b, 0).r;
    float h11 = texelFetch(gnd_atlas, b + ivec2(1, 1), 0).r;
    if (fr.x >= fr.y) {
        float h10 = texelFetch(gnd_atlas, b + ivec2(1, 0), 0).r;
        return h00 + fr.x * (h10 - h00) + fr.y * (h11 - h10);
    }
    float h01 = texelFetch(gnd_atlas, b + ivec2(0, 1), 0).r;
    return h00 + fr.y * (h01 - h00) + fr.x * (h11 - h01);
}

// r6 (6.3): one foam sample, two phases half a period apart as the flow
// map, along v of the texture.
float foam_layer(vec2 bp, float sc, float sp, float time, vec2 bx, vec2 by) {
    const float T = 1.5;
    float p0 = fract(time / T);
    float p1 = fract(time / T + 0.5);
    float w = abs(2.0 * p0 - 1.0);
    vec2 base = fract(bp / sc);
    vec2 uv0 = base - vec2(0.0, sp * (p0 - 0.5) * T / sc);
    vec2 uv1 = base - vec2(0.0, sp * (p1 - 0.5) * T / sc) + vec2(0.43, 0.29);
    float f0 = textureGrad(foam_tex, uv0, bx / sc, by / sc).r;
    float f1 = textureGrad(foam_tex, uv1, bx / sc, by / sc).r;
    return mix(f0, f1, w);
}

// r15 (headset feedback 11, item 3): the foam texture repeats every 1.2
// and 3.1 m, which read as a tiled pattern down a long rapid. Value noise
// (hashed lattice, not periodic) drives a warp of the coordinates and the
// blend of two samples of each layer, the second at 1.37 times the scale,
// turned by 14 degrees (the streaks still run with the flow) and shifted;
// the blend keeps the contrast (divided by the weights' norm), so no repeat
// reads from 1 to 30 m.
float foam_hash(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}
float foam_noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(foam_hash(i), foam_hash(i + vec2(1.0, 0.0)), u.x), mix(foam_hash(i + vec2(0.0, 1.0)), foam_hash(i + vec2(1.0, 1.0)), u.x), u.y);
}
// r16 (headset feedback 12): the two samples still repeated their tile
// (1.2 m, the fine layer that shades the white) down a long rapid, seen 5
// to 25 m away along the stream: the warp and the blend vary over 2 to 4
// periods, so neighbouring tiles looked alike. Each sample is now shifted
// by a hashed offset chosen per index of a value noise over 2 periods (7
// indices), the second sample taking the next index's offset, and the two
// are blended by the index's fraction: neighbouring tiles never show the
// same part of the texture, and the change between offsets is a blend.
vec2 foam_offset(float i, float seed) {
    return vec2(foam_hash(vec2(i + 0.37, seed + 3.1)), foam_hash(vec2(seed + 7.7, i + 0.61)));
}
float foam_mixed(vec2 bp, float sc, float sp, float time, vec2 bx, vec2 by, float seed) {
    vec2 q = bp / (2.3 * sc) + vec2(seed, 2.0 * seed);
    vec2 warp = vec2(foam_noise(q), foam_noise(q + vec2(17.3, 5.1))) - 0.5;
    vec2 a = bp + warp * (0.8 * sc);
    float k = 7.0 * foam_noise(bp / (2.0 * sc) + vec2(3.1 + seed, 8.3));
    float i = floor(k);
    float fa = foam_layer(a + foam_offset(i, seed) * sc, sc, sp, time, bx, by);
    const mat2 R = mat2(vec2(0.9703, 0.2419), vec2(-0.2419, 0.9703));
    float fb = foam_layer(R * a + foam_offset(i + 1.0, seed) * (1.37 * sc), 1.37 * sc, sp, time, R * bx, R * by);
    float w = smoothstep(0.2, 0.8, k - i);
    float n = sqrt(w * w + (1.0 - w) * (1.0 - w));
    return clamp((mix(fa, fb, w) - 0.5) / n + 0.5, 0.0, 1.0);
}

// r17 (headset feedback 13): the edge fringe of white water. Its mask was
// the foam texture at a fixed 0.7 m tile in the ribbon's flow coordinates,
// so the same clumps of holes recurred every 0.7 m down the stream, and it
// only reached nothing at an edge value of 1, which the white sheet never
// has where it lies on a bank or wall (0.72 to 0.75): a flat white slab with
// holes, cut off by the mesh's straight line. Now value noise on world XZ
// at three unrelated scales (0.29, 0.83 and 2.7 m, each turned), on an
// integer lattice hash (exact at any world coordinate), thresholded by the
// edge value: whole from 0.5 (the half width), scattered flecks past 0.62,
// nothing from 0.69 (before the waterline on a bank, 0.72, and the ground
// meet past the width, 0.75).
float edge_hash(vec2 c) {
    uvec2 u = uvec2(ivec2(c) + ivec2(1048576));
    uint h = (u.x * 1597334677u) ^ (u.y * 3812015801u);
    h = (h ^ (h >> 16u)) * 2246822519u;
    h = (h ^ (h >> 13u)) * 3266489917u;
    h ^= h >> 16u;
    return float(h >> 8u) / 16777216.0;
}
float edge_noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = p - i;
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(edge_hash(i), edge_hash(i + vec2(1.0, 0.0)), u.x), mix(edge_hash(i + vec2(0.0, 1.0)), edge_hash(i + vec2(1.0, 1.0)), u.x), u.y);
}
float edge_mask(vec2 p, float pix, float e) {
    const mat2 R1 = mat2(vec2(0.7986, 0.6018), vec2(-0.6018, 0.7986));
    const mat2 R2 = mat2(vec2(0.4848, -0.8746), vec2(0.8746, 0.4848));
    const mat2 R3 = mat2(vec2(-0.2588, 0.9659), vec2(-0.9659, -0.2588));
    float coarse = 0.55 * edge_noise(p / 0.83) + 0.45 * edge_noise(R2 * p / 2.7 + vec2(-7.1, 53.9));
    float w4 = 0.4 * (1.0 - smoothstep(0.11 / 4.0, 0.11 / 1.5, pix));  // flecks, faded before they alias
    float fine = (0.6 * edge_noise(R1 * p / 0.29 + vec2(31.7, 11.3)) + w4 * edge_noise(R3 * p / 0.11 + vec2(13.9, -27.4))) / (0.6 + w4);
    return clamp(0.5 + 2.4 * (mix(coarse, fine, e) - 0.5), 0.0, 1.0);
}

// r4 (finding 1): one layer of a flow map with two phases half a period
// apart, so the offsets stay within a period and never shear the pattern.
vec2 flow_layer(vec2 bp, vec2 fd, float sc, float sp, float time, vec2 bx, vec2 by) {
    const float T = 1.5;
    float p0 = fract(time / T);
    float p1 = fract(time / T + 0.5);
    float w = abs(2.0 * p0 - 1.0);
    vec2 base = fract(bp / sc);
    vec2 uv0 = base - fd * (sp * (p0 - 0.5) * T / sc);
    vec2 uv1 = base - fd * (sp * (p1 - 0.5) * T / sc) + vec2(0.37, 0.61);
    vec3 n0 = textureGrad(normal_tex, uv0, bx / sc, by / sc).rgb * 2.0 - 1.0;
    vec3 n1 = textureGrad(normal_tex, uv1, bx / sc, by / sc).rgb * 2.0 - 1.0;
    return mix(n0.xy / max(n0.z, 0.1), n1.xy / max(n1.z, 0.1), w);
}

vec3 lin3(vec3 c) {
    return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c));
}

vec2 turn30(vec2 d) {
    return vec2(0.8660254 * d.x - 0.5 * d.y, 0.5 * d.x + 0.8660254 * d.y);
}

float pick_lod(float k, vec4 b) {
    return k < 0.5 ? 0.0 : (k < 1.5 ? b.x : (k < 2.5 ? b.y : (k < 3.5 ? b.z : b.w)));
}

void vertex() {
    w_pos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
    v_t = 0.0;
    v_sea = 0.0;
    v_base = 0.0;
    v_lift = 0.0;
    v_white = 0.0;
    v_edge = 0.0;
    v_rim = 0.0;
    v_stone = 0.0;
    v_mud = 0.0;
    v_stain = 0.0;
    v_far = 1.0;
    if (sea) {
        c0 = vec4(wind, 0.0, -1.0);
        v_alpha = 1.0;
    } else {
        c0 = CUSTOM0;
        v_alpha = COLOR.a;
        // r6: COLOR.r the white share q, COLOR.g a ribbon's soft edge.
        v_white = COLOR.r;
        v_edge = COLOR.g;
        v_rim = COLOR.b;
        if (CUSTOM0.w > 0.5 && CUSTOM0.w < 3.5) {
            v_stain = clamp(UV2.y, 0.0, 1.0);  // r22 (water): a channel's stained share
        }
        if (CUSTOM0.w > 3.5) {
            v_base = UV2.y;
            v_mud = clamp(fract(UV2.x) / 0.4, 0.0, 1.0);  // r14: MUD_UV_SPAN
            // 3.8 rule 6, per piece: LOD 0 while the piece's anchor is within
            // ribbon_lod0 of the head (the same for both eyes), LOD 1 beyond;
            // the other LOD's triangles collapse to a point. r9: the white
            // sheet (UV2.x 2) is LOD 0 only and fades out by its own distance
            // over the last 20 m (its triangles may join several pieces).
            bool sheet = UV2.x > 1.5;
            if (!sheet) {
                // V3D-14 r10: a ribbon's COLOR.b is its stones' wake.
                v_stone = v_rim;
                v_rim = 0.0;
            }
            bool near_head = distance(UV, unmapped_camera.xz) <= ribbon_lod0;
            if (sheet) {
                v_far = 1.0 - smoothstep(ribbon_lod0 - 20.0, ribbon_lod0, distance(w_pos.xz, unmapped_camera.xz));
            }
            if (!sheet && ((UV2.x < 0.5) != near_head)) {
                VERTEX = vec3(0.0);
            } else {
                // r3 B: Terrain3D's clipmap round the head: ring k to 96 2^k
                // vertices (Chebyshev), morphing to k + 1 from 52 2^k; lift by
                // how far the vertex lies under that LOD's surface (CUSTOM1).
                vec2 dv = abs(w_pos.xz - unmapped_camera.xz) / ground_spacing;
                float cheb = max(dv.x, dv.y);
                float k = 0.0;
                float sc = 1.0;
                for (int i = 0; i < 6; i++) {
                    if (cheb > 96.0 * sc) {
                        k += 1.0;
                        sc *= 2.0;
                    }
                }
                float tm = clamp((cheb / sc - 52.0) / 44.0, 0.0, 1.0);
                tm = tm * tm * (3.0 - 2.0 * tm);
                v_lift = mix(pick_lod(k, CUSTOM1), pick_lod(k + 1.0, CUSTOM1), tm);
                VERTEX.y += v_lift;
            }
            w_pos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
        } else {
            v_t = UV.x;
            v_sea = UV.y;
        }
    }
}

void fragment() {
    float kind = c0.w;
    bool ribbon = kind > 3.5;
    float dist = length(VERTEX);
    float t = 100000.0;
    float sea_w = 1.0;
    if (sea) {
        // r3 A: the depth of the drawn ground under 0 m, from the sea texture.
        vec2 suv = (w_pos.xz - sea_rect.xy) * sea_rect.zw;
        if (sea_rect.z > 0.0 && suv.x >= 0.0 && suv.y >= 0.0 && suv.x <= 1.0 && suv.y <= 1.0) {
            vec2 s = texture(sea_tex, suv).rg;
            t = sea_depth_max * s.r * s.r;
            sea_w = s.g;
        }
    } else {
        // r4: the thickness over the drawn ground per pixel (signed); the
        // vertices' value where the atlas has no tile.
        bool ok;
        float g = ground_px(w_pos.xz, ok);
        t = ok ? (w_pos.y - v_lift) - g : (ribbon ? 0.1 : v_t);
        if (!ribbon) {
            // r10: over a pool's outlet the depth is a lip's, not the fall's.
            t = mix(t, min(t, 0.3), clamp(v_rim, 0.0, 1.0));
        }
    }
    // r10 (headset feedback 6, item 3): a sunk stream's weight, in the
    // fraction of its kind (4 + 0.4 sink, stained 5 + 0.4 sink).
    // r13: muddy ribbons (soft lowland ground) are 6 + 0.4 sink.
    float kbase = kind > 5.7 ? 6.0 : (kind > 4.7 ? 5.0 : 4.0);
    float sink = ribbon ? clamp((kind - kbase) / 0.4, 0.0, 1.0) : 0.0;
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
    float mud = 0.0;
    if (kind < -0.5) {
        sh = sea_shallow; dp = sea_deep; len = 3.0;
        dir = wind; sc1 = 7.0; sp1 = 0.35; sc2 = 19.0; sp2 = 0.20; strength = 0.30; rough = 0.06;
    } else if (kind < 0.5 || (kind > 1.5 && kind < 2.5)) {
        bool st = kind > 1.5;
        sh = st ? stained_shallow : lake_shallow; dp = st ? stained_deep : lake_deep; len = st ? 1.0 : 2.0;
        dir = wind; sc1 = 7.0; sp1 = 0.05; sc2 = 19.0; sp2 = 0.03; strength = 0.15; rough = 0.04;
    } else if (!ribbon) {
        // V3D-12 r22: the stained share a smooth weight along the stream
        // (v_stain), not the kind (a stained river's 3 is no longer drawn).
        float st = max(v_stain, kind > 2.5 ? 1.0 : 0.0);
        sh = mix(river_shallow, stained_shallow, st); dp = mix(river_deep, stained_deep, st); len = mix(1.5, 1.0, st);
        dir = c0.xy; sc1 = 5.0; sp1 = c0.z; sc2 = 13.0; sp2 = 0.6 * c0.z; strength = 0.25; rough = 0.10;
    } else {
        bool st = kbase > 4.5 && kbase < 5.5;
        sh = st ? stained_shallow : river_shallow; dp = mix(sh, st ? stained_deep : river_deep, sink); len = mix(1.0, st ? 1.0 : 1.5, sink);
        // r11 (headset feedback 7, item 4): slow water sunk in its silt bed
        // is muddy: the stained colours, darker, and more opaque (len).
        // r13 (headset feedback 9): only over soft lowland ground or marsh
        // and fen (kinds 5 and 6); an upland stream on heath, moor, forest
        // floor or rock stays clear (it read as a dark trench).
        // r14 (headset feedback 10, item 3): the muddy share is a smooth
        // weight along the stream (UV2.x's fraction), not the piece's kind:
        // the kind switched at a piece's end in a dead-straight line.
        // The white share's fade is in the weight (smoothed with it): q
        // could jump at a piece's end and cut the mud off in a line.
        mud = v_mud;
        sh = mix(sh, stained_shallow * 0.8, mud);
        dp = mix(dp, stained_deep, mud);
        len = mix(len, 0.6, mud);
        dir = c0.xy; sc1 = 1.5; sp1 = c0.z; sc2 = 4.0; sp2 = 0.6 * c0.z; strength = mix(0.35, 0.6, clamp(v_white, 0.0, 1.0));
        rough = 0.10 + 0.12 * clamp((c0.z - v_base) / max(3.0 - v_base, 0.001), 0.0, 1.0);
    }
    // r3 D: a river near its mouth takes the sea's look.
    float ms = ribbon ? 0.0 : clamp(v_sea, 0.0, 1.0);
    sh = mix(sh, sea_shallow, ms);
    dp = mix(dp, sea_deep, ms);
    len = mix(len, 3.0, ms);
    // V3D-14 r7 (6.11): under corruption (the grid's c: none below 0.2, all
    // from 0.6) the water is murky: dark, olive, opaque, dull.
    float murk = 0.0;
    if (murk_on && kind > -0.5) {
        vec2 muv = (w_pos.xz - murk_rect.xy) * murk_rect.zw;
        murk = smoothstep(0.2, 0.6, texture(murk_tex, muv).r) * (1.0 - ms);
        if (murk > 0.0) {
            sh = mix(sh, murk_shallow, murk);
            dp = mix(dp, murk_deep, murk);
            len = mix(len, 0.25, murk);
        }
    }
    // r3 A: t is vertical; SLANT (the path at about 50 degrees from the
    // vertical) keeps part 2's depth of colour, the same from every angle.
    float a = 1.0 - exp(-1.6 * max(t, 0.0) / len);
    float shore = smoothstep(0.0, 0.4, t);
    vec3 colour = mix(sh, dp, a);
    // 5.3: two scrolling samples of the normal texture in world XZ. r3 A: the
    // scroll is wrapped to one period of the (periodic) texture, so the
    // offsets stay small whatever TIME is; the gradients come from world XZ.
    float time = time_fixed >= 0.0 ? time_fixed : TIME;
    float dl = length(dir);
    dir = dl > 0.0001 ? dir / dl : vec2(0.0, -1.0);
    vec2 p = w_pos.xz;
    vec2 gx = dFdx(p);
    vec2 gy = dFdy(p);
    float k = mix(strength, 0.30, ms) * clamp((fade_end - dist) / max(fade_end - 300.0, 1.0), 0.0, 1.0);
    if (!ribbon) {
        k *= shore;
    }
    vec2 slope = vec2(0.0);
    // r5 (finding 8): a layer of waves fades out as a pixel grows past a
    // small share of its period (the pixel's footprint on the water, from
    // the derivatives, so it grows with distance and at grazing angles), and
    // the roughness takes over what it hid: minified waves under-sampled in
    // the middle distance sparkled as noise.
    float pix = sqrt(length(gx) * length(gy));
    float wf1 = 1.0 - smoothstep(sc1 / 120.0, sc1 / 30.0, pix);
    float wf2 = 1.0 - smoothstep(sc2 / 120.0, sc2 / 30.0, pix);
    float lost = 0.0;
    if (k > 0.0) {
        // Past the fade end the surface is flat: no samples (most of the sea).
        if (ms < 1.0 && (kind > 0.5 && (kind < 1.5 || kind > 2.5))) {
            // r4 (finding 1): rivers and ribbons: a flow map in metres. A
            // ribbon's coordinates are (offset across, s along the slope),
            // the flow along s; a channel's are world XZ along its tangent.
            vec2 bp = ribbon ? c0.xy : p;
            vec2 fd = ribbon ? vec2(0.0, 1.0) : dir;
            vec2 bx = ribbon ? dFdx(bp) : gx;
            vec2 by = ribbon ? dFdy(bp) : gy;
            slope = (flow_layer(bp, fd, sc1, sp1, time, bx, by) + flow_layer(bp + vec2(5.3, 2.9), fd, sc2, sp2, time, bx, by)) * (1.0 - ms);
        } else if (ms < 1.0) {
            vec2 uv1 = fract(p / sc1) - fract(dir * (sp1 * time / sc1));
            vec2 uv2 = fract(p / sc2) - fract(turn30(dir) * (sp2 * time / sc2));
            vec3 n1 = textureGrad(normal_tex, uv1, gx / sc1, gy / sc1).rgb * 2.0 - 1.0;
            vec3 n2 = textureGrad(normal_tex, uv2, gx / sc2, gy / sc2).rgb * 2.0 - 1.0;
            slope = (wf1 * n1.xy / max(n1.z, 0.1) + wf2 * n2.xy / max(n2.z, 0.1)) * (1.0 - ms);
            lost = (2.0 - wf1 - wf2) * 0.5 * (1.0 - ms);
        }
        if (ms > 0.0) {
            vec2 wd = length(wind) > 0.0001 ? normalize(wind) : vec2(0.0, -1.0);
            float w7 = 1.0 - smoothstep(7.0 / 120.0, 7.0 / 30.0, pix);
            float w19 = 1.0 - smoothstep(19.0 / 120.0, 19.0 / 30.0, pix);
            vec2 uv1 = fract(p / 7.0) - fract(wd * (0.35 * time / 7.0));
            vec2 uv2 = fract(p / 19.0) - fract(turn30(wd) * (0.20 * time / 19.0));
            vec3 n1 = textureGrad(normal_tex, uv1, gx / 7.0, gy / 7.0).rgb * 2.0 - 1.0;
            vec3 n2 = textureGrad(normal_tex, uv2, gx / 19.0, gy / 19.0).rgb * 2.0 - 1.0;
            slope += (w7 * n1.xy / max(n1.z, 0.1) + w19 * n2.xy / max(n2.z, 0.1)) * ms;
            lost += (2.0 - w7 - w19) * 0.5 * ms;
        }
        slope *= k;
    }
    vec3 nw = normalize(vec3(slope.x, 1.0, slope.y));
    NORMAL = normalize((VIEW_MATRIX * vec4(nw, 0.0)).xyz);
    float f = 0.02 + 0.98 * pow(1.0 - clamp(dot(NORMAL, VIEW), 0.0, 1.0), 5.0);
    // r4: a ribbon fades out where its water thins to nothing on the ground.
    // r6 (headset feedback 4, D): shallow inland water keeps the ribbons'
    // floor of 0.30 once 0.10 m thick (it read as bare ground from above:
    // 0.3 m of clear river was about 0.27 opaque).
    float alpha_in = clamp(max(a, 0.30 * smoothstep(0.0, 0.10, t)) + 0.6 * f * shore, 0.0, 1.0);
    float alpha = ribbon ? mix(clamp(0.30 + 0.6 * f, 0.0, 1.0) * smoothstep(0.0, 0.04, t), alpha_in, sink) : alpha_in;
    alpha = max(alpha, mud * 0.55 * smoothstep(0.0, 0.08, t));  // r11: muddy water is not clear
    if (murk > 0.0) {
        alpha = max(alpha, murk * 0.75 * smoothstep(0.0, 0.06, t));  // V3D-14 r7: murky water hides its bed
    }
    // r6 (6.3): white water. Two foam samples along the flow (1.2 m at the
    // speed, 3.1 m at 0.6 of it); foam = smoothstep(1 - q, 1 - 0.6 q, f);
    // colour toward 0xE6ECE8, opacity at least 0.92 foam, rougher; a
    // ribbon's soft edge is cut by a third sample, so it is ragged.
    float q = sea ? 0.0 : clamp(v_white, 0.0, 1.0);
    float foam = 0.0;
    float ragged = 1.0;
    if (q > 0.002 && dist < fade_end) {
        vec2 fp;
        vec2 fx;
        vec2 fy;
        float fs = c0.z;
        if (ribbon) {
            fp = c0.xy;
        } else {
            // A channel or a pool: world XZ, v along the nearer axis of the flow.
            vec2 fd = length(c0.xy) > 0.0001 ? c0.xy : vec2(0.0, 1.0);
            fp = abs(fd.x) > abs(fd.y) ? vec2(p.y, p.x * sign(fd.x)) : vec2(p.x, p.y * sign(fd.y));
        }
        fx = dFdx(fp);
        fy = dFdy(fp);
        float f1 = foam_mixed(fp, 1.2, fs, time, fx, fy, 0.0);
        float f2 = foam_mixed(fp + vec2(3.7, 1.9), 3.1, 0.6 * fs, time, fx, fy, 41.0);
        // The far detail fades into an even share (no sparkle of streaks).
        float far = smoothstep(1.2 / 60.0, 1.2 / 12.0, pix);
        // r16: a third, much larger scale (value noise over 9 m across and
        // 23 m along the flow) varies the fine layer's contrast and the even
        // share it fades to, so far white water is patchy, never a grid.
        float big = smoothstep(0.15, 0.85, foam_noise(fp / vec2(9.0, 23.0) + vec2(5.3, 2.9)));
        float coarse = mix(f2, 0.5, far);
        float fine = mix(clamp(0.5 + (f1 - 0.5) * mix(0.75, 1.15, big), 0.0, 1.0), 0.38 + 0.24 * big, far);
        // r9 (headset feedback 5, items 2 and 4): the rim (1 from near a
        // strip's or sheet's half width out, and round a stone in the stream)
        // holds dense, opaque foam; toward the middle the foam thins. The
        // foam is soft, layered patches: the coarse sample says where foam
        // gathers (a wide band, no hard edge), the fine one shades it.
        float rim = ribbon ? max(smoothstep(0.30, 0.50, v_edge), clamp(v_rim, 0.0, 1.0)) : 0.0;
        float qe = q * mix(0.80, 1.0, rim);
        foam = smoothstep(1.0 - 1.15 * qe, 1.0 - qe + max(0.5 * qe, 0.3), coarse) * mix(0.6, 1.0, smoothstep(0.2, 0.8, fine));
        foam = max(foam, rim * smoothstep(0.2, 0.5, q) * (0.85 + 0.15 * fine));
        if (v_stone > 0.002) {
            // V3D-14 r10 (6.15): an in-stream stone's wake on a ribbon (before:
            // q = 1 on the vertices behind it, hard-edged white rectangles).
            // The per-vertex oval is cut by world-anchored noise at 0.37 and
            // 1.1 m, so its outline is ragged and never a triangle's edge;
            // never full white, and thinner on a mere riffle.
            const mat2 RS = mat2(vec2(0.8829, 0.4695), vec2(-0.4695, 0.8829));
            float sn = 0.6 * edge_noise(w_pos.xz / 0.37 + vec2(4.3, -9.1)) + 0.4 * edge_noise(RS * w_pos.xz / 1.1 + vec2(-21.7, 3.3));
            float sf = smoothstep(0.35, 0.75, v_stone + 0.9 * (sn - 0.5)) * mix(0.55, 0.9, smoothstep(0.3, 0.7, q));
            foam = max(foam, sf * (0.8 + 0.2 * fine));
        }
        if (ribbon && v_edge > 0.5) {
            // The water's own soft edge is cut by a world-anchored noise
            // (r17, edge_mask), so the edge of white water is ragged, thins
            // to flecks and ends before the waterline.
            float e = v_edge < 0.72 ? 0.8 * smoothstep(0.44, 0.72, v_edge) : 0.8 + 0.2 * clamp((v_edge - 0.72) / 0.015, 0.0, 1.0);
            float lo = 1.2 * e - 0.12;
            float keep = smoothstep(lo, lo + 0.08, edge_mask(w_pos.xz, pix, e));
            ragged = mix(1.0, keep, smoothstep(0.0, 0.3, q));
        }
        // r8: not one flat white: the troughs of the foam a little grey-green.
        vec3 white = mix(vec3(0.70, 0.76, 0.75), vec3(0.902, 0.925, 0.910), max(smoothstep(0.15, 0.85, fine), 0.6 * rim));
        colour = mix(colour, white, foam);
        alpha = max(alpha, mix(0.92, 1.0, rim) * foam);
        rough = mix(rough, 0.65, foam);
    }
    ALBEDO = lin3(colour);
    // r3 A: specular anti-aliasing: the roughness grows with the slope's
    // change across a pixel, so a minified wave does not sparkle.
    vec2 sw = fwidth(slope);
    rough = mix(rough, 0.06, ms);
    rough = mix(rough, 0.16, lost * clamp(k / 0.3, 0.0, 1.0));  // r5: the hidden waves as roughness
    ROUGHNESS = clamp(sqrt(rough * rough + min(2.0 * dot(sw, sw), 0.12)), max(rough, rough_floor), max(0.5, rough));
    SPECULAR = 0.25;
    METALLIC = 0.0;
    if (murk > 0.0) {
        // V3D-14 r7: dull, a scummed surface
        ROUGHNESS = mix(ROUGHNESS, 0.20, murk);
        SPECULAR = mix(0.25, 0.18, murk);
    }
    if (kind < -0.5) {
        // Far sea: 4 to 8 km to V3D-04's unlit deep colour.
        float w = clamp((dist - 4000.0) / 4000.0, 0.0, 1.0);
        ALBEDO *= 1.0 - w;
        SPECULAR *= 1.0 - w;
        EMISSION = lin3(dp) * w;
        alpha = mix(alpha, 1.0, w);
        // r3 D: under drawn inland water the sea is not drawn; at a mouth it
        // fades in under the river (drawn first) so the two compose to one
        // surface: alpha_sea = a w / (1 - a + a w).
        alpha = alpha * sea_w / max(1.0 - alpha + alpha * sea_w, 0.0001);
    }
    // r5 (finding 4): a pool fades out at its outlet over the last triangle;
    // the square keeps the flat surface from hanging over the falling ground.
    float va = (!ribbon && kind > -0.5 && (kind < 0.5 || (kind > 1.5 && kind < 2.5))) ? v_alpha * v_alpha : v_alpha;
    ALPHA = alpha * va * ragged * v_far;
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

void valley_floors(WaterModel& m, const WaterBuild& b) {
    const RiverNet& net = m.net;
    const std::size_t np = net.pieces.size();
    m.vf_first.assign(np + 1, 0);
    m.vf_u.clear();
    m.vf_mm.clear();
    m.floor_sections = 0;
    m.floor_capped = 0;
    if (!b.field || b.grid.s_mm >= 16000) {
        m.vf_first.clear();
        return;
    }
    const double s = static_cast<double>(b.grid.s_mm);
    const double lim = static_cast<double>(b.grid.v - 1);
    auto h = [&](double X, double Z) {
        const double u = std::clamp((X - static_cast<double>(b.grid.origin_mm)) / s, 0.0, lim - 1e-6);
        const double w = std::clamp((Z - static_cast<double>(b.grid.origin_mm)) / s, 0.0, lim - 1e-6);
        const int i = static_cast<int>(u);
        const int j = static_cast<int>(w);
        const double fu = u - i;
        const double fw = w - j;
        const auto f = [&](int a2, int b2) { return static_cast<double>(b.field(a2, b2)); };
        if (fu >= fw) {
            return f(i, j) + (f(i + 1, j) - f(i, j)) * fu + (f(i + 1, j + 1) - f(i + 1, j)) * fw;
        }
        return f(i, j) + (f(i + 1, j + 1) - f(i, j + 1)) * fu + (f(i, j + 1) - f(i, j)) * fw;
    };
    for (std::size_t pi = 0; pi < np; ++pi) {
        m.vf_first[pi] = static_cast<std::uint32_t>(m.vf_u.size());
        const Piece& p = net.pieces[pi];
        if (p.kind != PieceKind::ribbon) {
            continue;
        }
        const std::vector<std::pair<PointMm, PieceHit>> pts = rl_section_points(p, b.grid);
        std::vector<std::int32_t> fl(pts.size(), NO_LEVEL);
        bool any = false;
        for (std::size_t i = 0; i < pts.size(); ++i) {
            const PieceHit& hit = pts[i].second;
            const std::int64_t o = valley_low_offset_mm(b.grid, b.field, pts[i].first, section_dir(net, p, hit));
            if (o == 0) {
                continue;
            }
            const std::array<float, 2> t = section_dir(net, p, hit);
            const double X = static_cast<double>(pts[i].first.x);
            const double Z = static_cast<double>(pts[i].first.z);
            const double low = h(X + static_cast<double>(t[1]) * static_cast<double>(o), Z - static_cast<double>(t[0]) * static_cast<double>(o));
            const double here = h(X, Z);
            const double hw = static_cast<double>(width_at(p, hit)) / 2.0;
            if (std::abs(static_cast<double>(o)) <= hw || here - low <= static_cast<double>(VALLEY_FLOOR_TOL_MM)) {
                continue;  // the low lies inside the strip, or the strip is low enough
            }
            double F = low - static_cast<double>(RIBBON_CUT_BED_MM);
            if (here - F > static_cast<double>(VALLEY_FLOOR_MAX_MM)) {
                F = here - static_cast<double>(VALLEY_FLOOR_MAX_MM);
                ++m.floor_capped;
            }
            fl[i] = static_cast<std::int32_t>(std::llround(F));
            ++m.floor_sections;
            any = true;
        }
        if (!any) {
            continue;
        }
        for (std::size_t i = 0; i < pts.size(); ++i) {
            const PieceHit& hit = pts[i].second;
            m.vf_u.push_back(static_cast<float>(hit.j) + static_cast<float>(static_cast<double>(hit.a) / static_cast<double>(hit.b)));
            m.vf_mm.push_back(fl[i]);
        }
    }
    m.vf_first[np] = static_cast<std::uint32_t>(m.vf_u.size());
}

StreamLowStats stream_low_stats(const WaterModel& m, const GroundField& field) {
    StreamLowStats st;
    const RiverNet& net = m.net;
    const int steps = static_cast<int>(VALLEY_SEEK_MM / VALLEY_STEP_MM);
    const int edge = static_cast<int>(VALLEY_RISE_MM / VALLEY_STEP_MM);
    std::vector<float> prof(static_cast<std::size_t>(2 * steps + 1));
    for (std::size_t pi = 0; pi < net.pieces.size(); ++pi) {
        const Piece& p = net.pieces[pi];
        if (p.kind != PieceKind::ribbon) {
            continue;
        }
        for (const auto& [q, h] : rl_section_points(p, m.grid)) {
            const float X = static_cast<float>(q.x) / 1000.0f;
            const float Z = static_cast<float>(q.z) / 1000.0f;
            const WaterModel::Cover wc = m.water_cover(field, X, Z);
            if (wc.level && wc.vis > 0.0f && *wc.level >= ground_drawn(field, X, Z)) {
                continue;  // under a pool, a lake or a channel
            }
            const std::array<float, 2> t = section_dir(net, p, h);
            for (int k = -steps; k <= steps; ++k) {
                const float o = static_cast<float>(k * VALLEY_STEP_MM) / 1000.0f;
                prof[static_cast<std::size_t>(k + steps)] = ground_drawn(field, X + t[1] * o, Z - t[0] * o);
            }
            int best = steps;
            for (int k = 0; k <= 2 * steps; ++k) {
                if (prof[static_cast<std::size_t>(k)] < prof[static_cast<std::size_t>(best)]) {
                    best = k;
                }
            }
            ++st.sections;
            if (best < edge || best > 2 * steps - edge) {
                continue;  // no valley here (a side slope)
            }
            float far = prof[static_cast<std::size_t>(best)];
            for (int k = best; k >= 0 && k <= 2 * steps; k += best < steps ? -1 : 1) {
                far = std::max(far, prof[static_cast<std::size_t>(k)]);
            }
            if (far - prof[static_cast<std::size_t>(best)] < STREAM_LOW_TOL_M) {
                continue;  // no wall past the low: a slope crossed at a slant
            }
            const float over = prof[static_cast<std::size_t>(steps)] - prof[static_cast<std::size_t>(best)];
            const float hw = static_cast<float>(width_at(p, h)) / 2000.0f;
            const float off = std::fabs(static_cast<float>(best - steps) * static_cast<float>(VALLEY_STEP_MM) / 1000.0f);
            if (over > STREAM_LOW_TOL_M && off > hw) {
                ++st.off_low;  // the low line lies outside the strip, the strip's centre over it by more than the tolerance
                st.off.push_back({X, Z, over, static_cast<float>(best - steps) * static_cast<float>(VALLEY_STEP_MM) / 1000.0f, static_cast<float>(pi)});
                st.off_low_wide += hw >= 0.5f ? 1 : 0;
            }
            st.over_50 += over > 0.5f && off > hw ? 1 : 0;
            if (over > st.worst_m && off > hw) {
                st.worst_m = over;
                st.worst_x = X;
                st.worst_z = Z;
            }
        }
    }
    return st;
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

void ribbon_side_stats(const WaterMeshData& d, const GroundField& field, RibbonSideStats& out) {
    for (std::size_t k = 0; k < d.section_first.size(); ++k) {
        if (k >= d.section_count.size() || d.section_count[k] != 5) {
            continue;
        }
        const std::size_t v0 = d.section_first[k];
        if (3 * (v0 + 5) > d.positions.size() || v0 + 5 > d.custom0.size() / 4) {
            continue;
        }
        for (const auto [edge, side] : {std::pair<std::size_t, std::size_t>{0, 1}, {4, 3}}) {
            if (std::fabs(d.custom0[4 * (v0 + edge)]) < 2.0f) {
                continue;
            }
            const float X = d.positions[3 * (v0 + side)];
            const float Y = d.positions[3 * (v0 + side) + 1];
            const float Z = d.positions[3 * (v0 + side) + 2];
            const float over = Y - ground_drawn(field, X, Z);
            ++out.sides;
            out.over20 += over > 0.2f ? 1 : 0;
            out.over40 += over > 0.4f ? 1 : 0;
            const float EX = d.positions[3 * (v0 + edge)];
            const float EZ = d.positions[3 * (v0 + edge) + 2];
            const float dl = std::hypot(EX - X, EZ - Z);
            if (dl > 1e-3f) {
                const float beyond = Y - ground_drawn(field, EX + 0.5f * (EX - X) / dl, EZ + 0.5f * (EZ - Z) / dl);
                out.stand20 += beyond > 0.2f ? 1 : 0;
                out.stand40 += beyond > 0.4f ? 1 : 0;
            }
        }
    }
}

RibbonSideStats sheet_stand_stats(const GroundField& field, std::span<const WhiteSec> secs) {
    RibbonSideStats out;
    for (const WhiteSec& S : secs) {
        if (!(S.lv > -1.0e29f) || !(S.w > 0.5f) || S.top < 1.0e29f) {
            continue;
        }
        for (const float sg : {-1.0f, 1.0f}) {
            const float o = sg * ((sg < 0.0f ? S.hl : S.hr) + S.extra + 0.5f);
            const float beyond = S.lv - ground_drawn(field, S.x + S.lx * o, S.z + S.lz * o);
            ++out.sides;
            out.stand20 += beyond > 0.2f ? 1 : 0;
            out.stand40 += beyond > 0.4f ? 1 : 0;
        }
    }
    return out;
}

}  // namespace unmapped::terrain
