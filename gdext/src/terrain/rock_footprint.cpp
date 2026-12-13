#include "terrain/rock_footprint.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace unmapped::terrain {

namespace {

constexpr float TWO_PI = 6.28318530717958647692f;

int direction_of(float dx, float dz) noexcept {
    const float a = std::atan2(dz, dx);  // -pi to pi
    int b = static_cast<int>(std::floor((a + 0.5f * TWO_PI) / (TWO_PI / static_cast<float>(FOOTPRINT_DIRS))));
    return std::clamp(b, 0, FOOTPRINT_DIRS - 1);
}

// The largest horizontal reach of a set's samples at unit size under any
// tilt of place_boulders (up to 20 degrees about each horizontal axis, so
// at most about 28 degrees in all: sin 0.47).
float unit_reach(std::span<const RockPoint> samples) noexcept {
    float r = 0.0f;
    for (const RockPoint& p : samples) {
        r = std::max(r, std::hypot(p[0], p[2]) + 0.47f * std::abs(p[1]));
    }
    return r;
}

int cell_of(float v, int n) noexcept { return static_cast<int>(std::lround(v / 16.0f)) + n / 2; }

}  // namespace

std::vector<RockPoint> rock_samples(std::span<const RockPoint> vertices) {
    std::vector<RockPoint> out;
    if (vertices.empty()) {
        return out;
    }
    float lo = std::numeric_limits<float>::max();
    float hi = std::numeric_limits<float>::lowest();
    for (const RockPoint& p : vertices) {
        lo = std::min(lo, p[1]);
        hi = std::max(hi, p[1]);
    }
    const float band = std::max(hi - lo, 1e-6f) / static_cast<float>(FOOTPRINT_LAYERS);
    std::array<int, static_cast<std::size_t>(FOOTPRINT_DIRS * FOOTPRINT_LAYERS)> best{};
    best.fill(-1);
    for (std::size_t i = 0; i < vertices.size(); ++i) {
        const RockPoint& p = vertices[i];
        const int layer = std::clamp(static_cast<int>((p[1] - lo) / band), 0, FOOTPRINT_LAYERS - 1);
        const int d = direction_of(p[0], p[2]);
        int& k = best[static_cast<std::size_t>(layer * FOOTPRINT_DIRS + d)];
        if (k < 0 || std::hypot(p[0], p[2]) > std::hypot(vertices[static_cast<std::size_t>(k)][0], vertices[static_cast<std::size_t>(k)][2])) {
            k = static_cast<int>(i);
        }
    }
    for (const int k : best) {
        if (k >= 0) {
            out.push_back(vertices[static_cast<std::size_t>(k)]);
        }
    }
    return out;
}

int boulder_set(const Boulder& b, const RockShapes& shapes) {
    if (shapes.real) {
        const int d = species_draw(ROCK_KIND, b.ground, b.hash, shapes.mask);
        if (d >= 10 && d < 10 + BOULDER_SETS - BOULDER_SHAPES) {
            return BOULDER_SHAPES + d - 10;
        }
    }
    return std::clamp(static_cast<int>(b.shape), 0, BOULDER_SHAPES - 1);
}

BoulderFootprint boulder_footprint(const Boulder& b, std::span<const RockPoint> samples, const GroundField& field) {
    BoulderFootprint f;
    f.x = b.x;
    f.z = b.z;
    const std::vector<float> m = boulder_buffer(std::span<const Boulder>(&b, 1));  // rows: basis x d, origin
    std::array<float, FOOTPRINT_DIRS> r{};
    std::array<bool, FOOTPRINT_DIRS> seen{};
    for (const RockPoint& q : samples) {
        const float px = m[0] * q[0] + m[1] * q[1] + m[2] * q[2] + m[3];
        const float py = m[4] * q[0] + m[5] * q[1] + m[6] * q[2] + m[7];
        const float pz = m[8] * q[0] + m[9] * q[1] + m[10] * q[2] + m[11];
        if (py < ground_drawn(field, px, pz) - FOOTPRINT_BURIED_M) {
            continue;
        }
        const float dx = px - b.x;
        const float dz = pz - b.z;
        const auto d = static_cast<std::size_t>(direction_of(dx, dz));
        r[d] = std::max(r[d], std::hypot(dx, dz));
        seen[d] = true;
    }
    for (int d = 0; d < FOOTPRINT_DIRS; ++d) {
        const auto k = static_cast<std::size_t>(d);
        if (seen[k]) {
            f.r[k] = r[k];
        } else {
            const auto a = static_cast<std::size_t>((d + FOOTPRINT_DIRS - 1) % FOOTPRINT_DIRS);
            const auto c = static_cast<std::size_t>((d + 1) % FOOTPRINT_DIRS);
            f.r[k] = seen[a] && seen[c] ? std::min(r[a], r[c]) : 0.0f;
        }
        f.reach = std::max(f.reach, f.r[k]);
    }
    return f;
}

bool footprint_covers(const BoulderFootprint& f, float X, float Z, float margin) noexcept {
    const float dx = X - f.x;
    const float dz = Z - f.z;
    const float d = std::hypot(dx, dz);
    if (d > f.reach + margin) {
        return false;
    }
    if (f.reach <= 0.0f) {
        return false;
    }
    // Direction centres at -pi + (k + 0.5) step; interpolate between the two
    // centres around the point's angle.
    const float step = TWO_PI / static_cast<float>(FOOTPRINT_DIRS);
    const float t = (std::atan2(dz, dx) + 0.5f * TWO_PI) / step - 0.5f;
    const float fl = std::floor(t);
    const float w = t - fl;
    const int k0 = (static_cast<int>(fl) % FOOTPRINT_DIRS + FOOTPRINT_DIRS) % FOOTPRINT_DIRS;
    const int k1 = (k0 + 1) % FOOTPRINT_DIRS;
    const float r = (1.0f - w) * f.r[static_cast<std::size_t>(k0)] + w * f.r[static_cast<std::size_t>(k1)];
    return r > 0.0f && d <= r + margin;
}

RockIndex::RockIndex(const RockExclusion& ex, int x0, int y0, int x1, int y1) : ex_(&ex) {
    if (ex.crags != nullptr) {
        crag_ = CragIndex(*ex.crags, ex.crag_small, x0, y0, x1, y1);
    }
    if (!ex.boulders_on()) {
        return;
    }
    std::array<float, BOULDER_SETS> reach{};
    for (std::size_t s = 0; s < reach.size(); ++s) {
        reach[s] = unit_reach(ex.shapes->samples[s]);
    }
    n_ = ex.boulders->layout->n;
    x0_ = std::clamp(x0, 0, n_);
    y0_ = std::clamp(y0, 0, n_);
    w_ = std::max(0, std::clamp(x1, 0, n_) - x0_);
    h_ = std::max(0, std::clamp(y1, 0, n_) - y0_);
    first_.assign(static_cast<std::size_t>(w_) * static_cast<std::size_t>(h_) + 1, 0u);
    std::vector<std::uint32_t> count(first_.size(), 0u);
    for (const Boulder& b : place_boulders(*ex.boulders, x0_, y0_, x0_ + w_, y0_ + h_)) {
        Entry e;
        e.b = b;
        e.set = boulder_set(b, *ex.shapes);
        e.reach = reach[static_cast<std::size_t>(e.set)] * b.d;
        const int cx = std::clamp(cell_of(b.x, n_) - x0_, 0, w_ - 1);
        const int cy = std::clamp(cell_of(b.z, n_) - y0_, 0, h_ - 1);
        ++count[static_cast<std::size_t>(cy * w_ + cx)];
        entries_.push_back(e);
    }
    std::uint32_t at = 0;
    for (std::size_t c = 0; c + 1 < first_.size(); ++c) {
        first_[c] = at;
        at += count[c];
    }
    first_.back() = at;
}

bool RockIndex::covers(float X, float Z, float margin) const {
    if (crag_.covers(X, Z, margin)) {
        return true;
    }
    if (entries_.empty()) {
        return false;
    }
    const int xc = cell_of(X, n_) - x0_;
    const int yc = cell_of(Z, n_) - y0_;
    for (int cy = std::max(yc - 1, 0); cy <= std::min(yc + 1, h_ - 1); ++cy) {
        const int cxa = std::max(xc - 1, 0);
        const int cxb = std::min(xc + 1, w_ - 1);
        if (cxa > cxb) {
            continue;
        }
        const std::uint32_t a = first_[static_cast<std::size_t>(cy * w_ + cxa)];
        const std::uint32_t b = first_[static_cast<std::size_t>(cy * w_ + cxb + 1)];
        if (cover_range(a, b, X, Z, margin)) {
            return true;
        }
    }
    return false;
}

bool RockIndex::cover_range(std::uint32_t a, std::uint32_t b, float X, float Z, float margin) const {
    for (std::uint32_t i = a; i < b; ++i) {
        const Entry& e = entries_[i];
        const float dx = X - e.b.x;
        const float dz = Z - e.b.z;
        const float lim = e.reach + margin;
        if (dx * dx + dz * dz > lim * lim) {
            continue;
        }
        if (!e.done) {
            e.f = boulder_footprint(e.b, ex_->shapes->samples[static_cast<std::size_t>(e.set)], *ex_->boulders->field);
            e.done = true;
        }
        if (footprint_covers(e.f, X, Z, margin)) {
            return true;
        }
    }
    return false;
}

}  // namespace unmapped::terrain
