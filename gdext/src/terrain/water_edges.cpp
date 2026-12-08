#include "terrain/water_edges.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <tuple>

namespace unmapped::terrain {

namespace {

using QV = std::array<std::int32_t, 3>;

QV quant(const EdgeMesh& m, std::uint32_t v) {
    return {static_cast<std::int32_t>(std::lround(m.positions[3 * v] * 1000.0f)), static_cast<std::int32_t>(std::lround(m.positions[3 * v + 1] * 1000.0f)),
            static_cast<std::int32_t>(std::lround(m.positions[3 * v + 2] * 1000.0f))};
}

struct EdgeRec {
    QV a;
    QV b;
    std::uint32_t mesh;
    std::uint32_t tri;   // the first index of the triangle in its mesh
    std::uint8_t which;  // 0: (0, 1), 1: (1, 2), 2: (2, 0)
};

struct TriRef {
    std::int64_t cell;
    std::uint32_t mesh;
    std::uint32_t tri;
};

constexpr float BIN_M = 4.0f;

std::int64_t cell_key(std::int64_t i, std::int64_t j) { return (i + (1LL << 30)) * (1LL << 31) + (j + (1LL << 30)); }

}  // namespace

const char* edge_mesh_kind_word(EdgeMeshKind k) noexcept {
    switch (k) {
    case EdgeMeshKind::inland:
        return "channel";
    case EdgeMeshKind::pool:
        return "pool/lake";
    case EdgeMeshKind::ribbon:
        return "ribbon";
    case EdgeMeshKind::sheet:
        return "sheet";
    }
    return "?";
}

EdgeReport water_edge_report(std::span<const EdgeMesh> meshes, const EdgeGroundFn& ground) {
    EdgeReport rep;
    std::vector<EdgeRec> edges;
    std::vector<TriRef> bins;
    for (std::uint32_t mi = 0; mi < meshes.size(); ++mi) {
        const EdgeMesh& m = meshes[mi];
        for (std::uint32_t t = 0; t + 2 < m.indices.size(); t += 3) {
            ++rep.triangles;
            for (std::uint32_t e = 0; e < 3; ++e) {
                const std::uint32_t va = m.indices[t + e];
                const std::uint32_t vb = m.indices[t + (e + 1) % 3];
                QV a = quant(m, va);
                QV b = quant(m, vb);
                if (b < a) {
                    std::swap(a, b);
                }
                edges.push_back(EdgeRec{a, b, mi, t, static_cast<std::uint8_t>(e)});
            }
            float x0 = 1e30f, x1 = -1e30f, z0 = 1e30f, z1 = -1e30f;
            for (int k = 0; k < 3; ++k) {
                const std::uint32_t v = m.indices[t + static_cast<std::uint32_t>(k)];
                x0 = std::min(x0, m.positions[3 * v]);
                x1 = std::max(x1, m.positions[3 * v]);
                z0 = std::min(z0, m.positions[3 * v + 2]);
                z1 = std::max(z1, m.positions[3 * v + 2]);
            }
            const auto i0 = static_cast<std::int64_t>(std::floor((x0 - EDGE_OUT_M) / BIN_M));
            const auto i1 = static_cast<std::int64_t>(std::floor((x1 + EDGE_OUT_M) / BIN_M));
            const auto j0 = static_cast<std::int64_t>(std::floor((z0 - EDGE_OUT_M) / BIN_M));
            const auto j1 = static_cast<std::int64_t>(std::floor((z1 + EDGE_OUT_M) / BIN_M));
            for (std::int64_t j = j0; j <= j1; ++j) {
                for (std::int64_t i = i0; i <= i1; ++i) {
                    bins.push_back(TriRef{cell_key(i, j), mi, t});
                }
            }
        }
    }
    std::sort(edges.begin(), edges.end(), [](const EdgeRec& x, const EdgeRec& y) {
        return std::tie(x.a, x.b, x.mesh, x.tri, x.which) < std::tie(y.a, y.b, y.mesh, y.tri, y.which);
    });
    std::sort(bins.begin(), bins.end(), [](const TriRef& x, const TriRef& y) { return std::tie(x.cell, x.mesh, x.tri) < std::tie(y.cell, y.mesh, y.tri); });
    // Another surface at (X, Z) within EDGE_MEET_M of y, with some alpha.
    auto covered = [&](float X, float Z, float y, std::uint32_t own_mesh, std::uint32_t own_tri) {
        const std::int64_t key = cell_key(static_cast<std::int64_t>(std::floor(X / BIN_M)), static_cast<std::int64_t>(std::floor(Z / BIN_M)));
        auto it = std::lower_bound(bins.begin(), bins.end(), key, [](const TriRef& r, std::int64_t k) { return r.cell < k; });
        for (; it != bins.end() && it->cell == key; ++it) {
            if (it->mesh == own_mesh && it->tri == own_tri) {
                continue;
            }
            const EdgeMesh& m = meshes[it->mesh];
            const std::uint32_t a = m.indices[it->tri], b = m.indices[it->tri + 1], c = m.indices[it->tri + 2];
            const float ax = m.positions[3 * a], az = m.positions[3 * a + 2];
            const float bx = m.positions[3 * b], bz = m.positions[3 * b + 2];
            const float cx = m.positions[3 * c], cz = m.positions[3 * c + 2];
            const float det = (bz - cz) * (ax - cx) + (cx - bx) * (az - cz);
            if (std::fabs(det) < 1e-9f) {
                continue;
            }
            const float l1 = ((bz - cz) * (X - cx) + (cx - bx) * (Z - cz)) / det;
            const float l2 = ((cz - az) * (X - cx) + (ax - cx) * (Z - cz)) / det;
            const float l3 = 1.0f - l1 - l2;
            constexpr float eps = -1e-4f;
            if (l1 < eps || l2 < eps || l3 < eps) {
                continue;
            }
            const float yt = l1 * m.positions[3 * a + 1] + l2 * m.positions[3 * b + 1] + l3 * m.positions[3 * c + 1];
            const float at = l1 * m.alpha[a] + l2 * m.alpha[b] + l3 * m.alpha[c];
            if (std::fabs(yt - y) <= EDGE_MEET_M && at > EDGE_ALPHA_ZERO) {
                return true;
            }
        }
        return false;
    };
    for (std::size_t i = 0; i < edges.size();) {
        std::size_t j = i + 1;
        while (j < edges.size() && edges[j].a == edges[i].a && edges[j].b == edges[i].b) {
            ++j;
        }
        if (j - i == 1) {
            ++rep.boundary;
            const EdgeRec& r = edges[i];
            const EdgeMesh& m = meshes[r.mesh];
            const std::uint32_t va = m.indices[r.tri + r.which];
            const std::uint32_t vb = m.indices[r.tri + (r.which + 1u) % 3u];
            const std::uint32_t vc = m.indices[r.tri + (r.which + 2u) % 3u];
            const float ax = m.positions[3 * va], ay = m.positions[3 * va + 1], az = m.positions[3 * va + 2];
            const float bx = m.positions[3 * vb], by = m.positions[3 * vb + 1], bz = m.positions[3 * vb + 2];
            const float cx = m.positions[3 * vc], cz = m.positions[3 * vc + 2];
            // Outward: the side of the edge away from the triangle's third vertex.
            float nx = bz - az;
            float nz = -(bx - ax);
            const float nl = std::hypot(nx, nz);
            if (nl > 1e-6f) {
                nx /= nl;
                nz /= nl;
            }
            if ((cx - ax) * nx + (cz - az) * nz > 0.0f) {
                nx = -nx;
                nz = -nz;
            }
            EdgeViolation worst;
            bool bad = false;
            for (const float t : {0.1f, 0.5f, 0.9f}) {
                const float X = ax + t * (bx - ax);
                const float Z = az + t * (bz - az);
                const float Y = ay + t * (by - ay);
                const float A = m.alpha[va] + t * (m.alpha[vb] - m.alpha[va]);
                if (A <= EDGE_ALPHA_ZERO) {
                    continue;
                }
                const float g = ground(X, Z);
                if (Y <= g + EDGE_UNDER_M) {
                    continue;
                }
                if (covered(X + EDGE_OUT_M * nx, Z + EDGE_OUT_M * nz, Y, r.mesh, r.tri)) {
                    continue;
                }
                if (!bad || A * (Y - g) > worst.alpha * worst.above) {
                    worst = EdgeViolation{m.kind, X, Z, Y, A, Y - g, nl};
                }
                bad = true;
            }
            if (bad) {
                worst.end_alpha = {m.alpha[va], m.alpha[vb]};
                worst.end_above = {ay - ground(ax, az), by - ground(bx, bz)};
                rep.bad.push_back(worst);
            }
        }
        i = j;
    }
    return rep;
}

}  // namespace unmapped::terrain
