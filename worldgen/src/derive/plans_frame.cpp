// P6-08 7 to 9 (spec docs/specs/p6-08-settlement-plans.md): the centre, the
// entries and the axis, the rays and the footprint, the build ring, walls,
// gates, main, ring and grid streets, the open-water split and the bridges.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "worldgen/core/error.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/core/streams.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/history/draw.hpp"
#include "plans_internal.hpp"

namespace worldgen::derive::plans_detail {

namespace {

const PlanKit& kit_of(std::span<const PlanKit> kits, std::int64_t race) {
    const auto it =
        std::lower_bound(kits.begin(), kits.end(), race, [](const PlanKit& k, std::int64_t v) { return k.race < v; });
    if (it == kits.end() || it->race != race) {
        throw FatalError("plans: no kit for race " + db::format_i64(race));
    }
    return *it;
}

PlanVec centre_of_cell(std::int64_t cell, std::int64_t n) noexcept {
    return PlanVec{16 * (cell % n) + 8, 16 * (cell / n) + 8};
}

bool in_force(std::int64_t origin, const std::optional<std::int64_t>& ended, std::int64_t y) noexcept {
    return origin <= y && (!ended || y < *ended);
}

// 2: the cyclic distance of two directions, 0 to 8.
std::int64_t dist16(std::int64_t a, std::int64_t b) noexcept {
    const std::int64_t d = plan_mod(a - b, 16);
    return std::min(d, 16 - d);
}

std::int64_t abs64(std::int64_t a) noexcept {
    return a < 0 ? -a : a;
}

}  // namespace

Sampled sample_polyline(std::span<const PlanVec> points) {
    Sampled s;
    s.vertex_index.resize(points.size(), 0);
    if (points.empty()) {
        return s;
    }
    for (std::size_t i = 0; i + 1 < points.size(); ++i) {
        s.vertex_index[i] = s.samples.size();
        const PlanVec d = points[i + 1] - points[i];
        const std::int64_t ni = std::max(d.x < 0 ? -d.x : d.x, d.y < 0 ? -d.y : d.y);
        if (ni < 1) {
            continue;  // a zero-length segment is skipped
        }
        for (std::int64_t t = 0; t < ni; ++t) {
            s.samples.push_back(points[i] + PlanVec{plan_rnd(d.x * t, ni), plan_rnd(d.y * t, ni)});
        }
    }
    s.vertex_index.back() = s.samples.size();
    s.samples.push_back(points.back());
    return s;
}

namespace {

// 8 and 9.3: the runs of samples that are not `bad`, each with at least two
// samples, as (first sample, the vertices strictly inside, last sample).
// closed: points end with their first point and the runs wrap around,
// starting after the first bad sample. No bad sample: the points unchanged.
template <class Bad>
std::vector<std::vector<PlanVec>> split_runs(const std::vector<PlanVec>& points, bool closed, const Bad& bad) {
    std::vector<std::vector<PlanVec>> out;
    const Sampled s = sample_polyline(points);
    const std::size_t total = s.samples.size();
    if (closed && total < 2) {
        out.push_back(points);  // P6-08b 9 (A2): a closed line of under two samples is returned unchanged
        return out;
    }
    std::vector<std::uint8_t> is_bad(total, 0);
    bool any = false;
    for (std::size_t i = 0; i < total; ++i) {
        is_bad[i] = bad(s.samples[i]) ? 1U : 0U;
        any = any || is_bad[i] != 0U;
    }
    if (!any) {
        out.push_back(points);
        return out;
    }
    // Vertices that share a sample (zero-length segments) are all kept (R-6).
    std::vector<std::uint8_t> is_vertex(total, 0);
    // The order of positions: linear, or cyclic over all but the closing sample.
    const std::size_t len = closed ? total - 1 : total;
    // A closed ring's vertices that sit at the closing sample's position (zero-length segments at the end) are the
    // first sample's position again (the reference counts positions modulo the ring); the closing point itself is not.
    for (std::size_t i = 0; i < s.vertex_index.size(); ++i) {
        if (closed && i + 1 == s.vertex_index.size()) {
            continue;
        }
        const std::size_t v = closed ? s.vertex_index[i] % len : s.vertex_index[i];
        if (v < total) {
            ++is_vertex[v];
        }
    }
    std::vector<std::size_t> order;
    order.reserve(len);
    if (closed) {
        std::size_t first_bad = 0;
        while (first_bad < len && is_bad[first_bad] == 0U) {
            ++first_bad;
        }
        for (std::size_t p = 1; p <= len; ++p) {
            order.push_back((first_bad + p) % len);
        }
    } else {
        for (std::size_t p = 0; p < len; ++p) {
            order.push_back(p);
        }
    }
    std::size_t p = 0;
    while (p < order.size()) {
        if (is_bad[order[p]] != 0U) {
            ++p;
            continue;
        }
        std::size_t q = p;
        while (q + 1 < order.size() && is_bad[order[q + 1]] == 0U) {
            ++q;
        }
        if (q > p) {
            std::vector<PlanVec> run{s.samples[order[p]]};
            for (std::size_t m = p + 1; m < q; ++m) {
                for (std::uint8_t c = 0; c < is_vertex[order[m]]; ++c) {
                    run.push_back(s.samples[order[m]]);
                }
            }
            run.push_back(s.samples[order[q]]);
            out.push_back(std::move(run));
        }
        p = q + 1;
    }
    return out;
}

}  // namespace

Builder::Builder(const PlanInputs& in, const PlanPrepass& pre, std::size_t k)
    : in_(in),
      pre_(pre),
      ps_(pre.plans.at(k)),
      f_(kit_of(in.kits, ps_.founder_race)),
      w_kit_(kit_of(in.kits, ps_.owner_race)),
      o_{16 * ps_.x + 8, 16 * ps_.y + 8} {
    const std::int64_t gap = in_.tuning.gap_m;
    // P6-08b 4.1: the filter covers every recentring candidate; P6-08c r5 10.16.2 every ladder candidate.
    const std::int64_t move = in_.tuning.sliver_move_max_m;
    const std::int64_t reach = std::max({std::int64_t{48}, in_.tuning.centre_max_m, move});
    for (const PlanSettlement& t : pre_.plans) {
        if (t.id == ps_.id) {
            continue;
        }
        const PlanVec ot{16 * t.x + 8, 16 * t.y + 8};
        const std::int64_t d = plan_isqrt(plan_len2(ot - o_));
        // 10.16.2: t fell before s was founded, so s may be built over its ruins
        const bool old = t.ruined_year && *t.ruined_year <= ps_.founded_year;
        if (d < 2 * (ps_.rcap + reach) + gap) {
            neighbours_.emplace_back(ot, d);
            nb_old_.push_back(old ? 1U : 0U);
        }
        // test 4: |O_s + P - O_t| < R_t needs D_st < R_t + |P| + 1 and |P| <= move + 1 (an exact bound)
        if (move > 0 && d <= t.r + move + 2) {
            discs_.push_back(DiscNb{ot, t.r, old});
        }
    }
    const auto it = std::lower_bound(in_.burial_first.begin(), in_.burial_first.end(),
                                     std::make_pair(ps_.id, std::int64_t{0}));
    if (it != in_.burial_first.end() && it->first == ps_.id) {
        burial_tomb_ = it->second;
        const auto d = std::lower_bound(in_.derived_sites.begin(), in_.derived_sites.end(), burial_tomb_,
                                        [](const db::DerivedSiteRow& r, std::int64_t v) { return r.id < v; });
        if (d != in_.derived_sites.end() && d->id == burial_tomb_ && d->x >= 0 && d->y >= 0 && d->x < in_.n &&
            d->y < in_.n) {
            burial_cell_ = d->y * in_.n + d->x;
        } else {
            burial_tomb_ = 0;
        }
    }
}

// --- 6 at plan units -----------------------------------------------------------------------------

std::int64_t Builder::h(PlanVec p) const noexcept {
    return plan_height_mm(in_.ground, o_.x + p.x, o_.y + p.y);
}

bool Builder::open_water(PlanVec p) const noexcept {
    return plan_open_water(in_.ground, o_.x + p.x, o_.y + p.y);
}

bool Builder::river(PlanVec p) const noexcept {
    return plan_river(in_.ground, o_.x + p.x, o_.y + p.y);
}

bool Builder::in_map(PlanVec p) const noexcept {
    const std::int64_t x = o_.x + p.x, y = o_.y + p.y, side = 16 * in_.n;
    return x >= 0 && y >= 0 && x <= side - 1 && y <= side - 1;
}

bool Builder::allowed(PlanVec p) const noexcept {
    const PlanVec m = o_ + p;
    const std::int64_t own = plan_len2(m - o_);
    for (std::size_t i = 0; i < neighbours_.size(); ++i) {
        if (skip_old_ && nb_old_[i] != 0U) {
            continue;  // P6-08c r5 10.16.2: a ruin-relaxed mode leaves out the old ruins for s
        }
        const auto& [ot, d] = neighbours_[i];
        if (plan_len2(m - ot) - own < in_.tuning.gap_m * d) {
            return false;
        }
    }
    return true;
}

// --- 7 -----------------------------------------------------------------------------------------------

bool Builder::find_centre() {
    const auto ok = [this](PlanVec p) { return in_map(p) && !wet(p) && allowed(p); };
    if (ok(PlanVec{})) {
        c_ = PlanVec{};
        return true;
    }
    for (std::int64_t r = 4; r <= 48; r += 4) {
        for (int k = 0; k < 16; ++k) {
            const PlanVec p = plan_off(r, k);
            if (ok(p)) {
                c_ = p;
                return true;
            }
        }
    }
    return false;
}

void Builder::entries() {
    struct Entry {
        int ray = 0, cls = 0;
        std::int64_t road = 0, site = 0;
        PlanVec quay{};
    };
    std::vector<Entry> list;
    const PlanVec centre = o_ + c_;
    const std::int64_t reach = (ps_.rcap + 16) * (ps_.rcap + 16);
    for (const PlanRoad& r : in_.roads) {  // ascending id
        if ((r.from_settlement != ps_.id && r.to_settlement != ps_.id) || r.kind < 1 || r.kind > 3 ||
            !in_force(r.built_year, r.ended_year, ps_.year) || r.cells.empty()) {
            continue;
        }
        std::vector<std::int32_t> chain = r.cells;
        if (r.from_settlement != ps_.id) {
            std::reverse(chain.begin(), chain.end());
        }
        PlanVec xe = centre_of_cell(chain.back(), in_.n);
        for (std::size_t j = 1; j < chain.size(); ++j) {
            const PlanVec c = centre_of_cell(chain[j], in_.n);
            if (plan_len2(c - centre) >= reach) {
                xe = c;
                break;
            }
        }
        list.push_back(Entry{plan_bearing(xe - centre), r.width, r.id, 0, {}});
    }
    for (const db::SiteRow& s : in_.sites) {  // ascending id
        if (s.kind != 10 || s.settlement != ps_.id || !in_force(s.origin_year, s.ended_year, ps_.year)) {
            continue;
        }
        const PlanVec q{16 * s.x + 8, 16 * s.y + 8};
        list.push_back(Entry{plan_bearing(q - centre), 2, 0, s.id, q - o_});
    }
    // gates by ray
    for (const Entry& e : list) {
        auto it = std::find_if(gates_.begin(), gates_.end(), [&e](const Gate& g) { return g.ray == e.ray; });
        if (it == gates_.end()) {
            gates_.push_back(Gate{e.ray, 0, false, 0, {}});
            it = std::prev(gates_.end());
        }
        it->cls = std::max(it->cls, e.cls);
        if (e.site != 0) {
            it->harbours.emplace_back(e.site, e.quay);
        }
    }
    for (Gate& g : gates_) {
        std::int64_t road = 0, site = 0;
        for (const Entry& e : list) {
            if (e.ray != g.ray) continue;
            if (e.road != 0 && (road == 0 || e.road < road)) road = e.road;
            if (e.site != 0 && (site == 0 || e.site < site)) site = e.site;
        }
        g.ref = road != 0 ? road : site;
        std::stable_sort(g.harbours.begin(), g.harbours.end(),
                  [](const auto& a, const auto& b) { return a.first < b.first; });
    }
    std::stable_sort(gates_.begin(), gates_.end(), [](const Gate& a, const Gate& b) { return a.ray < b.ray; });
    // axis: largest class, then smallest road id, then smallest site id
    const Entry* best = nullptr;
    static constexpr std::int64_t NONE = std::numeric_limits<std::int64_t>::max();
    for (const Entry& e : list) {
        if (best == nullptr) {
            best = &e;
            continue;
        }
        const auto key = [](const Entry& x) {
            return std::array<std::int64_t, 3>{-x.cls, x.road != 0 ? x.road : NONE, x.site != 0 ? x.site : NONE};
        };
        if (key(e) < key(*best)) {
            best = &e;
        }
    }
    k0_ = best != nullptr ? best->ray : 0;
}

void Builder::rays() {
    const std::uint64_t key = stream_key(in_.seed, streams::derive_plans_shape);
    const std::int64_t span = 2 * f_.jitter + 1;
    const std::int64_t grade = 2 * f_.max_grade * grade_m_ / 1000;  // P6-08c r5 10.16.3: mode G(m)
    std::array<std::int64_t, 16> nominal{};
    for (int k = 0; k < 16; ++k) {
        const std::uint64_t u = history::draw(key, encode_i64(ps_.id), static_cast<std::uint64_t>(k), 0, 0);
        const std::int64_t j = static_cast<std::int64_t>(u % static_cast<std::uint64_t>(span)) - f_.jitter;
        const std::int64_t f =
            std::clamp(f_.ray[plan_dir(k - k0_)] + j, std::int64_t{100}, in_.tuning.ray_cap);
        const std::int64_t rk = ps_.r * f / 1000 / 2 * 2;
        std::int64_t best = 0;
        std::int64_t prev_h = h(c_);
        for (std::int64_t r = 2; r <= rk; r += 2) {
            const PlanVec p = c_ + plan_off(r, k);
            if (!in_map(p) || open_water(p) || !allowed(p)) {
                break;
            }
            const std::int64_t hp = h(p);
            const std::int64_t dh = hp - prev_h;
            if ((dh < 0 ? -dh : dh) > grade) {
                break;
            }
            prev_h = hp;
            best = r;
        }
        wk_[static_cast<std::size_t>(k)] = best;
        nominal[static_cast<std::size_t>(k)] = rk;
    }
    // 7.3 spikes (L-P9): one pass over the walked values, all rays at once.
    const std::int64_t spike = in_.tuning.spike;
    std::array<std::int64_t, 16> trimmed = wk_;
    if (spike > 0) {
        for (std::size_t k = 0; k < 16; ++k) {
            const std::int64_t side = wk_[(k + 15) % 16] + wk_[(k + 1) % 16];
            trimmed[k] = std::min(wk_[k], side * spike / 2000 / 2 * 2);
        }
        // Guard (L-P16): a trim that cuts the across-extent to under 3/5 is dropped.
        std::int64_t across_w = 0, across_t = 0;
        for (std::size_t k = 0; k < 8; ++k) {
            across_w = std::max(across_w, wk_[k] + wk_[k + 8]);
            across_t = std::max(across_t, trimmed[k] + trimmed[k + 8]);
        }
        if (5 * across_t < 3 * across_w) {
            trimmed = wk_;
        }
    }
    for (std::size_t k = 0; k < 16; ++k) {
        const std::int64_t r = trimmed[k];
        r_[k] = r;
        out_.rays_cut += r < nominal[k] ? 1 : 0;
        v_[k] = c_ + plan_off(r, static_cast<std::int64_t>(k));
    }
    nominal_ = nominal;
}

bool Builder::inside_star(PlanVec c, const std::array<PlanVec, 16>& v, PlanVec p) noexcept {
    // The result is an OR over the sixteen triangles, so the order in which
    // they are tried does not change it: start at the triangle whose ray is
    // nearest p's bearing, and skip a triangle whose bounding box misses p.
    const auto sgn = [](std::int64_t a) { return a > 0 ? 1 : (a < 0 ? -1 : 0); };
    const std::int64_t first = plan_bearing(p - c);
    for (std::int64_t step = 0; step < 16; ++step) {
        // first, first - 1, first + 1, first - 2, ... (cyclic)
        const std::int64_t off = (step % 2 == 0) ? step / 2 : -(step + 1) / 2;
        const auto k = static_cast<std::size_t>(plan_mod(first + off, 16));
        const PlanVec a = v[k], b = v[(k + 1) % 16];
        if (p.x < std::min({c.x, a.x, b.x}) || p.x > std::max({c.x, a.x, b.x}) || p.y < std::min({c.y, a.y, b.y}) ||
            p.y > std::max({c.y, a.y, b.y})) {
            continue;
        }
        const std::int64_t a2 = plan_cross(a - c, b - c);
        if (a2 == 0) {
            continue;
        }
        const int s = sgn(a2);
        const int s1 = sgn(plan_cross(a - c, p - c));
        const int s2 = sgn(plan_cross(b - a, p - a));
        const int s3 = sgn(plan_cross(c - b, p - b));
        if ((s1 == 0 || s1 == s) && (s2 == 0 || s2 == s) && (s3 == 0 || s3 == s)) {
            return true;
        }
    }
    return false;
}

// --- P6-08b 4.1: recentring ------------------------------------------------------------------------

std::int64_t Builder::fill_now() const noexcept {
    return plan_fill(c_, v_, ps_.r);
}

void Builder::recentre() {
    const std::int64_t f0 = fill_now();
    const PlansTuning& t = in_.tuning;
    if (t.sliver_permille == 0 || f0 >= t.sliver_permille) {
        return;
    }
    struct State {
        PlanVec c;
        std::vector<Gate> gates;
        int k0 = 0;
        std::array<std::int64_t, 16> wk{}, r{};
        std::array<PlanVec, 16> v{};
        std::int64_t rays_cut = 0;
        std::array<std::int64_t, 16> nominal{};
    };
    const auto save = [this]() { return State{c_, gates_, k0_, wk_, r_, v_, out_.rays_cut, nominal_}; };
    const State first = save();
    State best = first;
    std::int64_t best_fill = f0;
    bool moved = false;
    for (std::int64_t r = t.centre_step_m; r <= t.centre_max_m; r += t.centre_step_m) {
        for (int k = 0; k < 16; ++k) {
            const PlanVec p = plan_off(r, k);
            if (p == first.c || !in_map(p) || wet(p) || !allowed(p)) {
                continue;
            }
            c_ = p;
            gates_.clear();
            out_.rays_cut = 0;
            entries();
            rays();
            // the anchor cell's centre stays in its own town
            const bool holds = inside(PlanVec{}) || plan_within_polygon(PlanVec{}, v_, 3);
            if (!holds) {
                continue;
            }
            const std::int64_t f = fill_now();
            if (f > best_fill) {
                best_fill = f;
                best = save();
                moved = true;
            }
        }
    }
    c_ = best.c;
    gates_ = best.gates;
    k0_ = best.k0;
    wk_ = best.wk;
    r_ = best.r;
    v_ = best.v;
    out_.rays_cut = best.rays_cut;
    nominal_ = best.nominal;
    out_.recentred = moved ? 1 : 0;
}

// --- P6-08c 10.9: the needle cap ------------------------------------------------------------------

void Builder::cap_rays() {
    const PlansTuning& t = in_.tuning;
    if (t.needle_permille <= 0 || t.sliver_permille <= 0 || fill_now() >= t.sliver_permille) {
        return;
    }
    std::array<std::int64_t, 16> sorted = r_;
    std::stable_sort(sorted.begin(), sorted.end());
    const std::int64_t m = sorted[7];
    const std::int64_t cap = std::max(m * t.needle_permille / 1000, t.needle_floor_m) / 2 * 2;
    for (std::size_t k = 0; k < 16; ++k) {
        if (r_[k] > cap) {
            const bool was_cut = r_[k] < nominal_[k];
            r_[k] = cap;
            out_.rays_cut += !was_cut && r_[k] < nominal_[k] ? 1 : 0;
            v_[k] = c_ + plan_off(r_[k], static_cast<std::int64_t>(k));
        }
    }
}

void Builder::needle_cap() {
    const auto anchor_holds = [this]() { return inside(PlanVec{}) || plan_within_polygon(PlanVec{}, v_, 3); };
    const std::array<std::int64_t, 16> r_before = r_;
    const std::array<PlanVec, 16> v_before = v_;
    const std::int64_t cut_before = out_.rays_cut;
    cap_rays();
    const bool changed = r_ != r_before;
    out_.needle_capped = changed ? 1 : 0;
    // Lead ruling L-C9: the cap may never put the anchor outside its footprint (invariant 15 has no exemption).
    // When the capped footprint does not hold the anchor, the cap is undone and counted (integration reading R-1).
    // P6-08c r5: this is step 0 of 10.16; inside the ladder the cap is never undone (cap_rays alone).
    if (changed && !anchor_holds()) {
        r_ = r_before;
        v_ = v_before;
        out_.rays_cut = cut_before;
        out_.needle_capped = 0;
        out_.needle_undone = 1;
    }
}

// --- P6-08c r5 10.16: no sliver plans -------------------------------------------------------------

bool Builder::sliver_passes() const noexcept {
    const std::size_t kind = static_cast<std::size_t>(std::clamp<std::int64_t>(ps_.kind, 1, PLAN_KINDS) - 1);
    return plan_sliver_test(std::span<const PlanVec, 16>(v_), c_, ps_.r, in_.tuning.sliver_across[kind],
                            in_.tuning.sliver_fill_permille)
        .passes;
}

// 10.16.2: a candidate of index >= 1 (tests 1 to 4; test 3, the separation, is applied by the caller's walk too).
bool Builder::placeable(PlanVec p, bool relaxed) const noexcept {
    if (!in_map(p) || wet(p)) {
        return false;
    }
    const PlanVec m = o_ + p;
    if (!in_.region_layer.empty()) {
        const auto cell = [this](PlanVec q) { return static_cast<std::size_t>((q.y / 16) * in_.n + q.x / 16); };
        if (in_.region_layer[cell(m)] != in_.region_layer[cell(o_)]) {
            return false;
        }
    }
    if (!allowed(p)) {  // skip_old_ is set by the caller for the mode
        return false;
    }
    for (const DiscNb& t : discs_) {
        if (relaxed && t.old) {
            continue;
        }
        if (plan_len2(m - t.o) <= t.r * t.r) {
            return false;
        }
    }
    return true;
}

// 10.16.3 mode F: r = 2, 4, ..., R_f; stops outside the map, on open water or where not allowed; no grade test,
// no jitter, spikes, guard or cap.
void Builder::rays_floor(std::int64_t rf) {
    for (std::size_t k = 0; k < 16; ++k) {
        std::int64_t best = 0;
        for (std::int64_t r = 2; r <= rf; r += 2) {
            const PlanVec p = c_ + plan_off(r, static_cast<std::int64_t>(k));
            if (!in_map(p) || open_water(p) || !allowed(p)) {
                break;
            }
            best = r;
        }
        wk_[k] = best;
        r_[k] = best;
        nominal_[k] = rf;
        out_.rays_cut += best < rf ? 1 : 0;
        v_[k] = c_ + plan_off(best, static_cast<std::int64_t>(k));
    }
}

bool Builder::needs_link() const noexcept {
    return !(inside(PlanVec{}) || plan_within_polygon(PlanVec{}, v_, 3));
}

// 10.16.4: the valid gate (no open-water sample on (G_g, (0, 0)), no built sample farther than 3 m from G_g) of the
// smallest |G_g|^2, then the smaller ray; needs the build ring and the gates of 8 and 8.1.
int Builder::link_gate() const {
    int best = -1;
    std::int64_t best_d = 0;
    for (const Gate& g : gates_) {
        const PlanVec gk = w_[static_cast<std::size_t>(g.ray)];
        const std::int64_t d = plan_len2(gk);
        if (best >= 0 && (d > best_d || (d == best_d && g.ray > best))) {
            continue;
        }
        const std::vector<PlanVec> seg{gk, PlanVec{}};
        const Sampled sm = sample_polyline(seg);
        const bool ok = std::none_of(sm.samples.begin(), sm.samples.end(), [this, gk](PlanVec q) {
            return open_water(q) || (4 * plan_len2(q - gk) > 36 && built(q));
        });
        if (ok) {
            best = g.ray;
            best_d = d;
        }
    }
    return best;
}

void Builder::sliver_ladder() {
    if (sliver_passes()) {
        return;  // sliver 0
    }
    const PlansTuning& t = in_.tuning;
    struct State {
        PlanVec c;
        std::vector<Gate> gates;
        int k0 = 0;
        std::array<std::int64_t, 16> wk{}, r{}, nominal{};
        std::array<PlanVec, 16> v{};
        std::int64_t rays_cut = 0;
    };
    const auto save = [this]() { return State{c_, gates_, k0_, wk_, r_, nominal_, v_, out_.rays_cut}; };
    const auto restore = [this](const State& s) {
        c_ = s.c;
        gates_ = s.gates;
        k0_ = s.k0;
        wk_ = s.wk;
        r_ = s.r;
        nominal_ = s.nominal;
        v_ = s.v;
        out_.rays_cut = s.rays_cut;
    };
    const State step0 = save();
    // 10.16.2: the candidate list
    std::vector<PlanVec> list{step0.c};
    if (t.sliver_move_max_m > 0) {
        for (std::int64_t r = t.centre_step_m; r <= t.sliver_move_max_m; r += t.centre_step_m) {
            for (int k = 0; k < 16; ++k) {
                const PlanVec p = plan_off(r, k);
                if (std::find(list.begin(), list.end(), p) == list.end()) {
                    list.push_back(p);
                }
            }
        }
    }
    enum class Mode { normal, steep, ruin, floor };
    // 10.16.3: evaluate candidate i in a mode; true when accepted (its state is then current, gates of 7.2 only)
    const auto evaluate = [&](std::size_t i, Mode mode, std::int64_t m) {
        const bool relaxed = mode == Mode::ruin || (mode == Mode::floor && t.sliver_old_ruins == 1);
        skip_old_ = relaxed;
        const PlanVec p = list[i];
        if (i > 0 && !placeable(p, relaxed)) {
            skip_old_ = false;
            return false;
        }
        c_ = p;
        gates_.clear();
        out_.rays_cut = 0;
        entries();
        if (mode == Mode::floor) {
            rays_floor(ps_.r * t.sliver_floor_permille / 1000 / 2 * 2);
        } else {
            grade_m_ = mode == Mode::steep ? m : (mode == Mode::ruin ? (t.sliver_grade_max > 0 ? t.sliver_grade_max
                                                                                               : 1000)
                                                                     : 1000);
            rays();
            grade_m_ = 1000;
            cap_rays();
        }
        skip_old_ = false;
        if (!sliver_passes()) {
            return false;
        }
        if (!needs_link()) {
            return true;
        }
        // the frame up to the gate points (8 with 10.2 (a) and (b), 8.1 with 4.2, 8.2), nothing stored
        const std::vector<Gate> entry_gates = gates_;
        build_ring();
        field_gates();
        const bool ok = link_gate() >= 0;
        gates_ = entry_gates;
        form_ = FORM_NONE;
        gate_only_ = false;
        out_.gate_only = 0;
        return ok;
    };
    struct Step {
        Mode mode;
        std::int64_t m;
        std::size_t first;
        std::int64_t value;
    };
    std::vector<Step> steps;
    if (t.sliver_move_max_m > 0) {
        steps.push_back(Step{Mode::normal, 1000, 1, SLIVER_MOVED});
    }
    if (t.sliver_grade_max > 0) {
        for (std::int64_t m = 2000; m <= t.sliver_grade_max; m += 1000) {
            steps.push_back(Step{Mode::steep, m, 0, SLIVER_STEEP});
        }
    }
    if (t.sliver_old_ruins == 1) {
        steps.push_back(Step{Mode::ruin, 0, 0, SLIVER_RUIN});
    }
    if (t.sliver_floor_permille > 0) {
        steps.push_back(Step{Mode::floor, 0, 0, SLIVER_FORCED});
    }
    for (const Step& s : steps) {
        bool found = false;
        State best;
        std::array<std::int64_t, 3> best_key{};
        for (std::size_t i = s.first; i < list.size(); ++i) {
            if (!evaluate(i, s.mode, s.m)) {
                continue;
            }
            const std::array<std::int64_t, 3> key{-fill_now(), plan_len2(list[i]), static_cast<std::int64_t>(i)};
            if (!found || key < best_key) {
                found = true;
                best_key = key;
                best = save();
            }
        }
        if (found) {
            restore(best);
            out_.sliver = s.value;
            return;
        }
    }
    restore(step0);
    out_.sliver = SLIVER_FAILED;
}

// --- 8 ---------------------------------------------------------------------------------------------

void Builder::build_ring() {
    // P6-08c 10.2 (a): the court by population.
    above_ = f_.above;
    if (f_.above < 1000 && f_.court_m2k > 0) {
        const std::int64_t rc = plan_isqrt(ps_.population * f_.court_m2k / 3142);
        above_ = std::clamp(rc * 1000 / std::max<std::int64_t>(ps_.r, 1), f_.above, f_.court_max);
    }
    for (std::size_t k = 0; k < 16; ++k) {
        std::int64_t b = above_ == 1000 ? r_[k] : r_[k] * above_ / 1000 / 2 * 2;
        if (ps_.walled) {
            b = std::max<std::int64_t>(0, b - w_kit_.wall_inset);
        }
        b_[k] = b;
        w_[k] = c_ + plan_off(b, static_cast<std::int64_t>(k));
        k_[k] = c_ + plan_off(r_[k] * f_.core / 1000, static_cast<std::int64_t>(k));
    }
    court_and_gate_only();
}

// P6-08c 10.2 (b): a hold on steep ground is only its gate.
void Builder::court_and_gate_only() {
    if (f_.gate_only_mm <= 0 || f_.above >= 1000) {
        return;
    }
    // r4 (D1): the relief over C and the 16 footprint points V_k (after the needle cap); 10.2 (d) the form.
    std::int64_t lo = h(c_), hi = lo;
    for (std::size_t k = 0; k < 16; ++k) {
        const std::int64_t hk = h(v_[k]);
        lo = std::min(lo, hk);
        hi = std::max(hi, hk);
    }
    form_ = FORM_HILL;
    if (hi - lo < f_.gate_only_mm) {
        return;
    }
    form_ = FORM_MOUNTAIN;
    gate_only_ = true;
    out_.gate_only = 1;
    for (std::size_t k = 0; k < 16; ++k) {
        b_[k] = std::min(b_[k], f_.gate_only_m);
        w_[k] = c_ + plan_off(b_[k], static_cast<std::int64_t>(k));
    }
}

// 8.1 (L-P19): dry land 16 m beyond the build ring, so a field gate never opens onto a shore.
// P6-08b 4.2: the point at b_k + gate_shore_m is dry of open water, and with
// gate_shore_m above 16 so is every sample of the segment from W_k to it
// (integration R-8: absent reads 16, the 0.54.0 point test alone).
bool Builder::shore_clear(int k) const noexcept {
    const std::int64_t gs = in_.tuning.gate_shore_m;
    const auto ku = static_cast<std::size_t>(k);
    const PlanVec q = c_ + plan_off(b_[ku] + gs, k);
    if (!in_map(q) || open_water(q)) {
        return false;
    }
    if (gs <= 16) {
        return true;
    }
    const std::vector<PlanVec> seg{w_[ku], q};
    const Sampled sm = sample_polyline(seg);
    return std::none_of(sm.samples.begin(), sm.samples.end(), [this](PlanVec p) { return open_water(p); });
}

// 8.1 (L-P5): field gates up to gates_min_<kind> on free rays.
void Builder::field_gates() {
    const std::int64_t want = in_.tuning.gates_min[static_cast<std::size_t>(ps_.kind - 1)];
    while (static_cast<std::int64_t>(gates_.size()) < want) {
        int best = -1;
        std::array<std::int64_t, 3> best_key{};
        for (int k = 0; k < 16; ++k) {
            const auto ku = static_cast<std::size_t>(k);
            if (b_[ku] <= 0 || wet(w_[ku]) || !shore_clear(k) ||
                std::any_of(gates_.begin(), gates_.end(), [k](const Gate& g) { return g.ray == k; })) {
                continue;
            }
            std::int64_t first = 0;
            if (gates_.empty()) {
                first = dist16(k, k0_);
            } else {
                std::int64_t m = 8;
                for (const Gate& g : gates_) {
                    m = std::min(m, dist16(k, g.ray));
                }
                first = -m;
            }
            const std::array<std::int64_t, 3> key{first, -r_[ku], k};
            if (best < 0 || key < best_key) {
                best = k;
                best_key = key;
            }
        }
        if (best < 0) {
            break;  // the free rays ran out
        }
        gates_.push_back(Gate{best, GATE_TRAIL, true, 0, {}});
    }
    std::stable_sort(gates_.begin(), gates_.end(), [](const Gate& a, const Gate& b) { return a.ray < b.ray; });
}

bool Builder::entry_gate_on(int ray) const noexcept {
    return std::any_of(gates_.begin(), gates_.end(), [ray](const Gate& g) { return !g.field && g.ray == ray; });
}

void Builder::walls() {
    if (!ps_.walled || gate_only_) {  // P6-08c 10.2 (b): the gate is cut in rock
        return;
    }
    if (std::all_of(w_.begin(), w_.end(), [this](PlanVec p) { return p == c_; })) {
        return;
    }
    std::vector<PlanVec> ring(w_.begin(), w_.end());
    ring.push_back(w_[0]);
    for (std::vector<PlanVec>& run : split_runs(ring, true, [this](PlanVec p) { return wet(p); })) {
        walls_.push_back(Line{std::move(run), static_cast<int>(w_kit_.wall_kind), in_.tuning.wall_m, 0,
                              ps_.owner_race});
    }
}

std::int64_t Builder::main_width(int cls) const noexcept {
    return cls >= 2 ? f_.street : std::max<std::int64_t>(2, f_.street - 2);
}

void Builder::gates() {
    for (const Gate& g : gates_) {
        const std::int64_t width = main_width(g.cls);
        const std::int64_t half = width / 2 + 1;
        const PlanVec gk = w_[static_cast<std::size_t>(g.ray)];
        const std::vector<PlanVec> pts{gk - plan_off(half, g.ray + 4), gk + plan_off(half, g.ray + 4)};
        add_part(PART_GATE, g.field ? GATE_FIELD : g.cls, ps_.owner_race, width, g.ref, pts);
    }
}

// --- 9 ---------------------------------------------------------------------------------------------

std::vector<PlanVec> Builder::walk_main(PlanVec g, int ray) const {
    const PlansTuning& t = in_.tuning;
    const std::int64_t step = t.step_m;
    const std::int64_t stop = std::max(step, sq_ / 2 + 2);
    std::vector<PlanVec> pts{g};
    PlanVec p = g;
    std::int64_t d = ray + 8;  // the inward direction
    for (std::int64_t i = 0;; ++i) {
        // 1. the stop radius or the step cap
        if (plan_len2(c_ - p) <= stop * stop || i >= ps_.rcap / 4 + 8) {
            break;
        }
        // 2. straight finish (L-P8)
        if (t.straight_m > 0 && plan_len2(c_ - p) <= t.straight_m * t.straight_m) {
            const std::vector<PlanVec> seg{p, c_};
            const Sampled sm = sample_polyline(seg);
            if (std::none_of(sm.samples.begin(), sm.samples.end(), [this](PlanVec q) { return open_water(q); })) {
                break;
            }
        }
        // 3, 4. candidates and their keys
        const int ks = plan_bearing(c_ - p);
        const std::array<int, 3> cand{ks, ks - 1, ks + 1};
        const int count = f_.weave == 1 ? 3 : 1;
        const std::int64_t limit = plan_len2(c_ - p) - step * step / 4;
        const std::int64_t hp = h(p);
        bool found = false;
        PlanVec best{};
        std::int64_t best_key = 0, best_dir = 0;
        for (int c = 0; c < count; ++c) {
            const int kc = cand[static_cast<std::size_t>(c)];
            const PlanVec q = p + plan_off(step, kc);
            if (!built(q) || open_water(q) || plan_len2(c_ - q) > limit) {
                continue;
            }
            const std::int64_t key =
                abs64(h(q) - hp) + t.turn_mm * dist16(kc, d) + (t.river_step_mm > 0 && river(q) ? t.river_step_mm : 0);
            if (!found || key < best_key) {
                found = true;
                best = q;
                best_key = key;
                best_dir = kc;
            }
        }
        if (!found) {
            break;
        }
        p = best;
        d = best_dir;
        pts.push_back(p);
    }
    if (pts.back() != c_) {
        pts.push_back(c_);
    }
    return pts;
}

// P6-08c 10.6: G, the corner Q on the grid direction a1 through C, then C.
std::optional<std::vector<PlanVec>> Builder::l_street(PlanVec g) const {
    const PlanVec to_c = c_ - g;
    int a1 = k0_;
    std::int64_t best = 0;
    for (int i = 0; i < 4; ++i) {
        const int a = static_cast<int>(plan_mod(k0_ + 4 * i, 16));
        const std::size_t d = plan_dir(a);
        const std::int64_t dot = to_c.x * D16_DX[d] + to_c.y * D16_DY[d];
        if (i == 0 || dot > best) {
            a1 = a;
            best = dot;
        }
    }
    const PlanVec q = g + plan_off(plan_rnd(best, 1024), a1);
    std::vector<PlanVec> pts{g};
    if (q != g && q != c_) {
        pts.push_back(q);
    }
    if (c_ != g) {
        pts.push_back(c_);
    }
    if (pts.size() < 2U) {
        return std::nullopt;
    }
    const Sampled sm = sample_polyline(pts);
    if (!std::all_of(sm.samples.begin(), sm.samples.end(), [this](PlanVec p) { return built(p) && !open_water(p); })) {
        return std::nullopt;
    }
    return pts;
}

void Builder::store_street(const std::vector<PlanVec>& pts, bool closed, int use, std::int64_t width,
                           std::int64_t ref) {
    if (pts.size() < 2) {
        return;
    }
    for (std::vector<PlanVec>& run : split_runs(pts, closed, [this](PlanVec p) { return open_water(p); })) {
        if (run.size() < 2 ||
            std::all_of(run.begin(), run.end(), [&run](PlanVec p) { return p == run.front(); })) {
            continue;  // 9.3 (R-14): a piece whose points are all equal is dropped
        }
        streets_.push_back(Line{std::move(run), use, width, ref, ps_.founder_race});
    }
}

void Builder::streets() {
    // 11.1's nominal square side (the main streets stop at its edge).
    const std::int64_t sq = in_.tuning.square[static_cast<std::size_t>(ps_.kind - 1)] * f_.square / 1000 / 2 * 2;
    sq_ = sq >= 6 ? sq : 0;
    // P6-08c r5 10.16.4: a plan moved by the ladder whose anchor is outside its footprint gets its link
    link_ray_ = out_.sliver >= SLIVER_MOVED && out_.sliver <= SLIVER_FORCED && needs_link() ? link_gate() : -1;
    for (const Gate& g : gates_) {
        const PlanVec gk = w_[static_cast<std::size_t>(g.ray)];
        // P6-08c 10.6: an L-street along the grid when it is laid on built dry ground
        std::optional<std::vector<PlanVec>> l;
        if (f_.grid_main == 1 && f_.grid > 0) {
            l = l_street(gk);
        }
        store_street(l ? *l : walk_main(gk, g.ray), false, STREET_MAIN, main_width(g.cls), g.ref);
        for (const auto& [site, q] : g.harbours) {
            if (!inside(q)) {
                store_street({q, gk}, false, STREET_QUAY, main_width(2), site);
            }
        }
        if (g.ray == link_ray_) {
            store_street({gk, PlanVec{}}, false, STREET_LINK, main_width(g.cls), g.ref);
        }
    }
    const std::int64_t side_w = std::max<std::int64_t>(2, f_.street - 2);
    if (f_.ring > 0 && ps_.r >= in_.tuning.ring_min_m) {
        std::vector<PlanVec> ring;
        for (std::size_t k = 0; k <= 16; ++k) {
            const PlanVec p = c_ + plan_off(b_[k % 16] * f_.ring / 1000 / 2 * 2, static_cast<std::int64_t>(k % 16));
            if (ring.empty() || ring.back() != p) {
                ring.push_back(p);
            }
        }
        if (ring.size() >= 3) {
            store_street(ring, true, STREET_RING, side_w, 0);
        }
    }
}

// 9.2 grid (laid after 11.2, L-P15): usable samples are built, not open water,
// not river off the centre lines (L-P7), in no placed plot and on no reserved
// cell.
void Builder::grid() {
    grid_first_ = streets_.size();
    if (f_.grid <= 0) {
        return;
    }
    const std::int64_t side_w = std::max<std::int64_t>(2, f_.street - 2);
    const std::int64_t g = f_.grid;
    const std::int64_t m = *std::max_element(b_.begin(), b_.end());
    const std::int64_t j_max = m / g;
    const std::int64_t me = m / 2 * 2;
    const bool river_stop = in_.tuning.grid_river_stop == 1;
    for (const int a : {k0_, k0_ + 4}) {
        for (std::int64_t j = -j_max; j <= j_max; ++j) {
            const PlanVec base = c_ + plan_off(j * g, a + 4);
            std::int64_t run_len = 0;
            PlanVec first{}, last{};
            const auto flush = [&]() {
                if (run_len >= in_.tuning.grid_min_run) {
                    store_street({first, last}, false, STREET_GRID, side_w, 0);
                }
                run_len = 0;
            };
            for (std::int64_t t = -me; t <= me; t += 2) {
                const PlanVec q = base + plan_off(t, a);
                const bool base_ok = built(q) && !open_water(q);
                const bool river_hit = base_ok && river_stop && j != 0 && river(q);
                const bool usable = base_ok && !river_hit && !in_any_plot(q) && !reserved_cell_at(q);
                out_.grid_river_stops += river_hit && run_len > 0 ? 1 : 0;
                if (usable) {
                    if (run_len == 0) {
                        first = q;
                    }
                    last = q;
                    ++run_len;
                } else {
                    flush();
                }
            }
            flush();
        }
    }
}

void Builder::bridges_from(std::size_t first_street) {
    for (std::size_t si = first_street; si < streets_.size(); ++si) {
        const Line& st = streets_[si];
        const Sampled s = sample_polyline(st.points);
        const std::size_t n = s.samples.size();
        std::size_t i = 0;
        while (i < n) {
            if (!river(s.samples[i])) {
                ++i;
                continue;
            }
            std::size_t j = i;
            while (j + 1 < n && river(s.samples[j + 1])) {
                ++j;
            }
            const PlanVec a = i > 0 ? s.samples[i - 1] : s.samples[0];
            const PlanVec b = j + 1 < n ? s.samples[j + 1] : s.samples[n - 1];
            // ref: the street's index here; made the street's seq at assembly
            bridges_.push_back(Line{{a, b}, st.use, st.width, static_cast<std::int64_t>(si), st.race});
            i = j + 1;
        }
    }
}

}  // namespace worldgen::derive::plans_detail

namespace worldgen::derive {

std::vector<std::vector<PlanVec>> plan_split_runs(const std::vector<PlanVec>& points, bool closed, bool all_bad) {
    return plans_detail::split_runs(points, closed, [all_bad](PlanVec) { return all_bad; });
}

}  // namespace worldgen::derive
