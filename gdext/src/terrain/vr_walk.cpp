#include "terrain/vr_walk.hpp"

#include <algorithm>
#include <cmath>

namespace unmapped::terrain {

namespace {

bool has_shapes(const CollideWorld* w) noexcept { return w != nullptr && static_cast<bool>(w->shapes_at); }

// The feet on the ground at (x, z) or on a top at most `limit`.
double feet_at(const CollideWorld& w, const VrGround& ground, double x, double z, double limit) {
    return std::max(ground(x, z), feet_support_below(w, x, z, limit));
}

}  // namespace

double vr_lift_toward(double lift, double target, double dt) noexcept {
    const double d = target - lift;
    double step = d * (1.0 - std::exp(-std::max(dt, 0.0) / VR_STEP_TAU));
    const double rate = (d > 0.0 ? VR_STEP_UP_MPS : VR_STEP_DOWN_MPS) * std::max(dt, 0.0);
    step = std::clamp(step, -rate, rate);
    lift += step;
    if (std::abs(target - lift) < 1e-4) {
        lift = target;
    }
    return lift;
}

void vr_walk_place(VrWalk& walk, VrState& state, const VrPose& head, const VrGround& ground, const VrConfig& /*cfg*/, const CollideWorld* world) {
    state.origin.y -= walk.lift;
    walk.lift = 0.0;
    const VrVec3 h = origin_point(state.origin, head.position);
    const double g = ground(h.x, h.z);
    walk.feet = g;
    walk.feet_known = true;
    if (!has_shapes(world) || state.fly) {
        return;
    }
    // A placement (start, tour, back to start) puts the head at the nearest
    // free place, as the flat walk's placement does (16.3); the room's
    // movement afterwards is never corrected.
    const FreeResult fr = nearest_free(*world, WalkVec2{h.x, h.z});
    double x = h.x, z = h.z;
    if (fr.found && fr.moved > 0.0) {
        state.origin.x += fr.p.x - h.x;
        state.origin.z += fr.p.z - h.z;
        x = fr.p.x;
        z = fr.p.z;
        walk.placed_moved = fr.moved;
    }
    const double gx = ground(x, z);
    state.origin.y += gx - g;  // the plain ground at the free place
    walk.feet = feet_at(*world, ground, x, z, gx + STEP_UP_M);
    walk.lift = walk.feet - gx;
    state.origin.y += walk.lift;
}

VrWalkEvents vr_walk_step(VrWalk& walk, VrState& state, const VrInput& in, double dt, const VrGround& ground, const VrConfig& cfg,
                          const VrStart& start, const CollideWorld* world, bool hold) {
    VrWalkEvents out;
    const double dtc = std::clamp(dt, 0.0, VR_DT_MAX);
    const VrOrigin before = state.origin;  // the lift included
    // The head after the room's movement, before the sticks: last frame's origin.
    const VrVec3 hp = origin_point(before, in.head.position);
    state.origin.y -= walk.lift;
    out.ev = vr_step(state, in, dt, ground, cfg, start);
    if (!has_shapes(world)) {
        walk.lift = 0.0;
        walk.feet_known = false;
        return out;
    }
    out.collided = true;
    const double off = foot_height(cfg, 0.0, in.head.position.y);  // the origin's height over the feet
    if (out.ev.back_to_start) {
        state.origin.y += walk.lift;  // vr_walk_place takes it off again
        vr_walk_place(walk, state, in.head, ground, cfg, world);
        return out;
    }
    if (state.fly) {
        if (out.ev.fly_entered) {
            state.origin.y += walk.lift;  // the view keeps its height
        }
        walk.lift = 0.0;
        walk.feet = state.origin.y - off;
        walk.feet_known = true;
        return out;
    }
    VrVec3 h = origin_point(state.origin, in.head.position);
    if (out.ev.fly_left) {
        // Landing: on the highest top at most a step above the feet in flight (a cut, as before).
        const double flight_feet = before.y - off;
        const double g = ground(h.x, h.z);
        walk.feet = feet_at(*world, ground, h.x, h.z, std::max(flight_feet, g) + STEP_UP_M);
        walk.feet_known = true;
        walk.lift = walk.feet - g;
        state.origin.y += walk.lift;
        return out;
    }
    if (!walk.feet_known) {
        walk.feet = feet_at(*world, ground, hp.x, hp.z, ground(hp.x, hp.z) + STEP_UP_M);
        walk.feet_known = true;
    }
    // The stick's movement, resolved from hp.
    const double dx = h.x - hp.x, dz = h.z - hp.z;
    out.wanted = std::hypot(dx, dz);
    WalkVec2 p{hp.x, hp.z};
    if (hold) {
        out.held = out.wanted > 0.0;
    } else if (out.wanted > 0.0) {
        Body b;
        b.f = walk.feet;
        b.climb = STEP_UP_M;
        b.head = before.y + in.head.position.y + BODY_TOP_M;
        b.r = world->radius;
        const int n = std::max(1, static_cast<int>(std::ceil(out.wanted / SUBSTEP_M)));
        const WalkVec2 d{dx / n, dz / n};
        // Within VR_TOUCH_M of a solid's edge counts as touching it (resolve's
        // own slop of a few mm), which resolve moves out of as in the flat walk.
        const auto deep_inside = [&](WalkVec2 at) { return !free_at(*world, at, b) && penetration(*world, at, b) > VR_TOUCH_M; };
        out.inside = deep_inside(p);
        for (int i = 0; i < n; ++i) {
            const WalkVec2 q{p.x + d.x, p.z + d.z};
            if (deep_inside(p)) {
                // The head is inside a solid (the room's movement, or a late
                // cell): a substep is taken only when it leads no deeper.
                if (penetration(*world, q, b) <= penetration(*world, p, b) + 1e-4) {
                    p = q;
                    continue;
                }
                break;
            }
            const ResolveResult r = resolve(*world, p, q, b);
            p = r.p;
        }
    }
    out.moved = std::hypot(p.x - hp.x, p.z - hp.z);
    out.blocked = out.moved < out.wanted - 1e-6;
    state.origin.x += p.x - h.x;
    state.origin.z += p.z - h.z;
    h.x = p.x;
    h.z = p.z;
    // The feet: the ground, or a top at most a step above them; the view's lift smoothed.
    const double g = ground(h.x, h.z);
    walk.feet = feet_at(*world, ground, h.x, h.z, walk.feet + STEP_UP_M);
    walk.lift = vr_lift_toward(walk.lift, walk.feet - g, dtc);
    state.origin.y += walk.lift;
    return out;
}

}  // namespace unmapped::terrain
