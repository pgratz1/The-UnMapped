#include "terrain/vr_walk.hpp"

#include <algorithm>
#include <cmath>

namespace unmapped::terrain {

namespace {

bool has_shapes(const CollideWorld* w) noexcept { return w != nullptr && static_cast<bool>(w->shapes_at); }

// The feet on the ground at (x, z) or on a top at most `limit` (the ground
// alone without a world).
double feet_at(const CollideWorld* w, const VrGround& ground, double x, double z, double limit) {
    const double g = ground(x, z);
    return has_shapes(w) ? std::max(g, feet_support_below(*w, x, z, limit)) : g;
}

}  // namespace

WalkVec2 vr_outward(const CollideWorld& w, WalkVec2 p, const Body& b) {
    // The sum of the unit pushes out of every solid holding p.
    double x = 0.0, z = 0.0;
    if (w.shapes_at) {
        if (const std::vector<Shape>* list = w.shapes_at(p.x, p.z); list != nullptr) {
            for (const Shape& s : *list) {
                if (!inside(s, p, b)) {
                    continue;
                }
                const WalkVec2 o = push_out(s, p, b);
                const double l = std::hypot(o.x - p.x, o.z - p.z);
                if (l > 1e-12) {
                    x += (o.x - p.x) / l;
                    z += (o.z - p.z) / l;
                }
            }
        }
    }
    const double l = std::hypot(x, z);
    return l > 1e-12 ? WalkVec2{x / l, z / l} : WalkVec2{0.0, 0.0};
}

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

double vr_surface_near(const CollideWorld& w, const VrGround& ground, double x, double z, double limit) {
    double s = feet_at(&w, ground, x, z, limit);
    constexpr double S = 0.70710678118654752440;
    constexpr double DIRS[8][2] = {{1.0, 0.0}, {S, S}, {0.0, 1.0}, {-S, S}, {-1.0, 0.0}, {-S, -S}, {0.0, -1.0}, {S, -S}};
    for (const double r : {0.5 * VR_EYE_CLEAR_R_M, VR_EYE_CLEAR_R_M}) {
        for (const auto& d : DIRS) {
            s = std::max(s, feet_at(&w, ground, x + d[0] * r, z + d[1] * r, limit));
        }
    }
    return s;
}

void vr_walk_place(VrWalk& walk, VrState& state, const VrPose& head, const VrGround& ground, const VrConfig& /*cfg*/, const CollideWorld* world) {
    state.origin.y -= walk.lift;
    walk.lift = 0.0;
    walk.ease = 0.0;
    walk.air = false;
    walk.vy = 0.0;
    walk.prev_local = head.position;
    walk.prev_known = true;
    const VrVec3 h = origin_point(state.origin, head.position);
    const double g = ground(h.x, h.z);
    walk.feet = g;
    walk.ground_f = g;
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
    // r9 (16.8): nearest_free judged the body free standing on the free
    // place's feet support (a rock top up to a step above the start's
    // ground, which on a slope can be far above the ground there), so the
    // feet stand on it; with a limit of a step over the ground there they
    // took the ground under that rock and stood metres inside it.
    const double limit = fr.found && fr.moved > 0.0 ? std::max(gx, feet_support(*world, x, z)) + 1e-6 : gx + STEP_UP_M;
    walk.feet = feet_at(world, ground, x, z, limit);
    walk.ground_f = walk.feet;
    walk.lift = walk.feet - gx;
    state.origin.y += walk.lift;
}

VrWalkEvents vr_walk_step(VrWalk& walk, VrState& state, const VrInput& in, double dt, const VrGround& ground, const VrConfig& cfg,
                          const VrStart& start, const CollideWorld* world, bool hold) {
    VrWalkEvents out;
    const double dtc = std::clamp(dt, 0.0, VR_DT_MAX);
    const bool collide = has_shapes(world);
    const VrOrigin before = state.origin;  // the lift included
    // The head after the room's movement, before the sticks (last frame's
    // origin), and (r6) where it was after last frame.
    const VrVec3 hp = origin_point(before, in.head.position);
    const VrVec3 pw = walk.prev_known ? origin_point(before, walk.prev_local) : hp;
    walk.prev_local = in.head.position;
    walk.prev_known = true;
    // r6 (16.5): the jump on the right stick pushed up, y dominant, with
    // hysteresis; on foot only. Pulled down: nothing (kept for sneaking).
    bool jump_press = false;
    if (in.focused) {
        const double ry = in.right.y;
        if (walk.jump_armed && ry > VR_JUMP_ON && ry > std::abs(in.right.x)) {
            walk.jump_armed = false;
            jump_press = !state.fly && !walk.air;
        } else if (!walk.jump_armed && ry < VR_JUMP_OFF) {
            walk.jump_armed = true;
        }
    }
    state.origin.y -= walk.lift;
    out.ev = vr_step(state, in, dt, ground, cfg, start);
    if (!collide && !walk.air && !jump_press && walk.lift == 0.0) {
        walk.feet_known = false;
        return out;  // --no-collide: V3D-11's step
    }
    out.collided = collide;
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
        walk.ease = 0.0;
        walk.air = false;
        walk.vy = 0.0;
        walk.feet = state.origin.y - off;
        walk.feet_known = true;
        return out;
    }
    VrVec3 h = origin_point(state.origin, in.head.position);
    if (out.ev.fly_left) {
        // Landing: on the highest top at most a step above the feet in flight (a cut, as before).
        const double flight_feet = before.y - off;
        const double g = ground(h.x, h.z);
        walk.feet = feet_at(world, ground, h.x, h.z, std::max(flight_feet, g) + STEP_UP_M);
        walk.ground_f = walk.feet;
        walk.feet_known = true;
        walk.ease = 0.0;
        if (collide) {
            // r11 (16.11; Paul's run of 2026-12-19: flying low through a crag
            // piece and landing there left him standing on the ground inside
            // it, the eye 2.5 m under its top, until he walked out): a landing
            // inside a solid is a placement (the nearest free place, as the
            // start's), not a cut into the rock.
            Body b;
            b.f = walk.feet;
            b.climb = STEP_UP_M;
            b.head = walk.feet + off + in.head.position.y + BODY_TOP_M;
            b.r = world->radius;
            if (!free_at(*world, WalkVec2{h.x, h.z}, b) && penetration(*world, WalkVec2{h.x, h.z}, b) > VR_TOUCH_M) {
                vr_walk_place(walk, state, in.head, ground, cfg, world);
                out.placed = true;
                return out;
            }
        }
        walk.lift = walk.feet - g;
        state.origin.y += walk.lift;
        return out;
    }
    if (!walk.feet_known) {
        walk.feet = feet_at(world, ground, pw.x, pw.z, ground(pw.x, pw.z) + STEP_UP_M);
        walk.ground_f = walk.feet;
        walk.feet_known = true;
    }
    // r6 (16.5): the head's whole movement since last frame, the room's (a
    // lean, a step in the room) and the sticks', resolved from where the head
    // was: a lean into a solid is stopped there and slides along it, the rig
    // moved back by what was cut (never more than the head moved).
    const double dx = h.x - pw.x, dz = h.z - pw.z;
    const double room = std::hypot(hp.x - pw.x, hp.z - pw.z);
    out.wanted = std::hypot(dx, dz);
    WalkVec2 p{pw.x, pw.z};
    const double climb = walk.air ? std::max(AIR_CLIMB_M, walk.ground_f + STEP_UP_M - walk.feet) : STEP_UP_M;
    const double body_top = before.y + in.head.position.y + BODY_TOP_M;
    if (!collide) {
        p = WalkVec2{h.x, h.z};
    } else if (hold) {
        // Cells not built yet: the room's movement only, the sticks wait.
        p = WalkVec2{hp.x, hp.z};
        out.held = std::hypot(h.x - hp.x, h.z - hp.z) > 0.0;
    } else if (out.wanted > 0.0) {
        Body b;
        b.f = walk.feet;
        b.climb = climb;
        b.head = body_top;
        b.r = world->radius;
        const int n = std::max(1, static_cast<int>(std::ceil(out.wanted / SUBSTEP_M)));
        const WalkVec2 d{dx / n, dz / n};
        // Within VR_TOUCH_M of a solid's edge counts as touching it (resolve's
        // own slop of a few mm).
        out.inside = !free_at(*world, p, b) && penetration(*world, p, b) > VR_TOUCH_M;
        for (int i = 0; i < n; ++i) {
            const WalkVec2 q{p.x + d.x, p.z + d.z};
            if (!free_at(*world, p, b)) {
                // r7 (16.5; Paul's run of 2026-12-18: pulling back out of a
                // trunk stuck): the head touches or is in a solid (a lean
                // last frame, the body's height changed since, a late cell).
                // Only the part of the move into the solid is cut: a move
                // away from it or along it is taken whole, so pulling the
                // head back never moves the rig. (Before, a touching start
                // went through resolve, which pushed the end point out, and
                // a deeper one took a substep only when the penetration did
                // not grow.)
                const WalkVec2 nrm = vr_outward(*world, p, b);
                const double dn = d.x * nrm.x + d.z * nrm.z;
                if (dn >= 0.0) {
                    p = q;
                    continue;
                }
                const WalkVec2 t{p.x + d.x - dn * nrm.x, p.z + d.z - dn * nrm.z};
                if (penetration(*world, t, b) <= penetration(*world, p, b) + 1e-4) {
                    p = t;
                }
                continue;
            }
            const ResolveResult r = resolve(*world, p, q, b);
            p = r.p;
        }
    }
    const double g0 = collide ? ground(pw.x, pw.z) : 0.0;  // r11: the plain ground under the head where the move began
    out.moved = std::hypot(p.x - pw.x, p.z - pw.z);
    out.blocked = collide && !hold && out.moved < out.wanted - 1e-6;
    out.push = std::hypot(p.x - h.x, p.z - h.z);
    out.pushed = out.blocked && room > 1e-6;
    state.origin.x += p.x - h.x;
    state.origin.z += p.z - h.z;
    h.x = p.x;
    h.z = p.z;
    const double g = ground(h.x, h.z);
    const double f0 = walk.feet;
    if (jump_press) {
        walk.air = true;
        walk.vy = JUMP_MPS;
        walk.ground_f = walk.feet;
        out.jumped = true;
    }
    if (walk.air) {
        // The flat walk's jump (5): exact for constant gravity; a rise into a
        // branch or a rock above stops there; it lands on the ground or a top
        // at most AIR_CLIMB_M above where the frame's fall began, or (16.1's
        // rim) on the lowest free height when the body comes down into a solid.
        const double vy1 = std::max(walk.vy - GRAVITY * dtc, -FALL_MAX_MPS);
        double f1 = walk.feet + 0.5 * (walk.vy + vy1) * dtc;
        walk.vy = vy1;
        const auto body_at_f = [&](double f) {
            Body b;
            b.f = f;
            b.climb = AIR_CLIMB_M;
            b.head = body_top + (f - f0);
            b.r = world->radius;
            return b;
        };
        if (collide && f1 > walk.feet && !free_at(*world, p, body_at_f(f1))) {
            f1 = walk.feet;
            walk.vy = 0.0;
            out.bumped = true;
        }
        const double sup = feet_at(world, ground, h.x, h.z, walk.feet + AIR_CLIMB_M);
        double land = -1.0e30;
        if (f1 <= sup) {
            land = sup;
        } else if (collide && f1 < walk.feet && !free_at(*world, p, body_at_f(f1)) && free_at(*world, p, body_at_f(walk.feet))) {
            double lo = f1, hi = walk.feet;
            while (hi - lo > 0.01) {
                const double mid = 0.5 * (lo + hi);
                (free_at(*world, p, body_at_f(mid)) ? hi : lo) = mid;
            }
            land = hi;
        }
        if (land > -1.0e29) {
            walk.feet = land;
            walk.air = false;
            walk.vy = 0.0;
            walk.ground_f = land;
            out.landed = true;
        } else {
            walk.feet = f1;
        }
    } else if (collide && hold) {
        // r9 (16.8): cells are missing round the head, so the world here is
        // not known: the feet keep their height (never below the ground).
        // Before, the support was read from the missing cells as plain
        // ground, and feet standing on a rock dropped into it.
        walk.feet = std::max(walk.feet, g);
        walk.ground_f = walk.feet;
    } else {
        // The feet: the ground, or a top at most a step above them.
        double nf = feet_at(world, ground, h.x, h.z, walk.feet + STEP_UP_M);
        if (collide && nf < walk.feet - 1e-6) {
            // r11 (16.11): stepping down, the feet go no lower than the body
            // fits: down a rock's side steeper than a step over the body's
            // radius, or past the edge of a top into a gap narrower than the
            // body, the support under the head point lay lower than where
            // the body is free, and the next move started inside the rock
            // above the new feet (T294: 6 to 8 per cent of the frames). The
            // jump's landing has the same rim rule (16.1).
            const auto body_at_f = [&](double f) {
                Body b;
                b.f = f;
                b.climb = STEP_UP_M;
                b.head = body_top + (f - f0);
                b.r = world->radius;
                return b;
            };
            if (!free_at(*world, p, body_at_f(nf)) && free_at(*world, p, body_at_f(walk.feet))) {
                double lo = nf, hi = walk.feet;
                while (hi - lo > 0.005) {
                    const double mid = 0.5 * (lo + hi);
                    (free_at(*world, p, body_at_f(mid)) ? hi : lo) = mid;
                }
                nf = hi;
                out.rim = true;
            }
        }
        walk.feet = nf;
        walk.ground_f = walk.feet;
        out.rise = std::max(0.0, walk.feet - f0);
    }
    if (walk.air || out.landed) {
        // In the air the view follows the feet as they are; r7 (16.5a): so
        // does the landing frame (the arc ends where the feet land, not
        // eased in by the step lift's rate limit).
        walk.ease = 0.0;
        walk.lift = walk.feet - (state.origin.y - off);
    } else if (!collide) {
        // --no-collide after a jump: the lift eases back to the ground.
        walk.ease = 0.0;
        walk.lift = vr_lift_toward(walk.lift, walk.feet - g, dtc);
    } else {
        // r11 (16.11): the view's feet are the feet less the ease of steps.
        // (r10 smoothed the lift over the plain ground, so feet held level on
        // a rock top over falling ground counted as a rise and the view sank
        // up to VR_LIFT_LAG_M; with a seated player's eye 1.15 m over the
        // feet that is half his height.)
        double e = walk.ease;
        const bool plain = f0 <= g0 + 1e-3 && walk.feet <= g + 1e-3;  // on the ground before and after
        if (!plain && !hold) {
            const double allow = ROCK_SLOPE_MAX * out.moved + 0.01;
            const double rise = walk.feet - f0;
            e += rise > allow ? rise - allow : rise < -allow ? rise + allow : 0.0;
        }
        e = -vr_lift_toward(-e, 0.0, dtc);  // toward 0 (up to VR_STEP_UP_MPS, down VR_STEP_DOWN_MPS)
        e = std::min(e, VR_LIFT_LAG_M);
        if (e > 0.0) {
            // The eye at least VR_EYE_CLEAR_M over what the feet could stand
            // on round the head; never above the feet for it.
            const double eye_over_feet = off + in.head.position.y;  // the eye over the view's feet
            const double floor_feet = vr_surface_near(*world, ground, h.x, h.z, walk.feet + STEP_UP_M) + VR_EYE_CLEAR_M - eye_over_feet;
            e = std::min(e, std::max(0.0, walk.feet - floor_feet));
        }
        walk.ease = e;
        walk.lift = (walk.feet - e) - (state.origin.y - off);
    }
    state.origin.y += walk.lift;
    return out;
}

}  // namespace unmapped::terrain
