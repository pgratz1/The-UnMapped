// V3D-11a 6.2: --check (CTest gdext-prop-room-check). The check writes three
// small props into the given scratch folder itself (boxes written with
// GLTFDocument: box_a with three LOD nodes, a hull node and a JSON with held
// true; box_b with neither; broken, a file that is no glTF), opens the room
// on it and drives the hands through a script on the stereo proxy path
// (UNMAPPED_VR_PROXY_TEST=1 with --vr). Run with --fixed-fps 60. Ends with
// "UNMAPPED-PROP-ROOM-CHECK: PASS" (exit 0) or a FAIL line (exit 1).

#include <algorithm>
#include <cmath>
#include <string>

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/box_mesh.hpp>
#include <godot_cpp/classes/collision_shape3d.hpp>
#include <godot_cpp/classes/convex_polygon_shape3d.hpp>
#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/gltf_document.hpp>
#include <godot_cpp/classes/gltf_state.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "props/prop_room.hpp"

namespace unmapped {

namespace {

godot::String g(const std::string& text) { return godot::String::utf8(text.c_str(), static_cast<int64_t>(text.size())); }

std::string u8(const godot::String& text) {
    const godot::CharString c = text.utf8();
    return {c.get_data(), static_cast<std::size_t>(c.length())};
}

godot::MeshInstance3D* box_node(const char* name, const godot::Vector3& size) {
    godot::Ref<godot::BoxMesh> b;
    b.instantiate();
    b->set_size(size);
    godot::Ref<godot::ArrayMesh> m;
    m.instantiate();
    m->add_surface_from_arrays(godot::Mesh::PRIMITIVE_TRIANGLES, b->get_mesh_arrays());
    auto* mi = memnew(godot::MeshInstance3D);
    mi->set_name(name);
    mi->set_mesh(m);
    return mi;
}

bool write_glb(godot::Node3D* root, const std::string& path) {
    godot::Ref<godot::GLTFDocument> doc;
    doc.instantiate();
    godot::Ref<godot::GLTFState> state;
    state.instantiate();
    godot::Error err = doc->append_from_scene(root, state);
    if (err == godot::OK) {
        err = doc->write_to_filesystem(state, g(path));
    }
    memdelete(root);
    return err == godot::OK;
}

bool write_text(const std::string& path, const std::string& text) {
    const godot::Ref<godot::FileAccess> f = godot::FileAccess::open(g(path), godot::FileAccess::WRITE);
    if (f.is_null()) {
        return false;
    }
    f->store_string(g(text));
    return true;
}

constexpr float A_SIZE = 0.2f;    // box_a: 0.2 m cube, its hull 0.16 m
constexpr float A_HULL = 0.16f;
const godot::Vector3 B_SIZE(0.3f, 0.2f, 0.25f);
constexpr double REST_S = 3.0;    // 6.2: at rest within 3 s of physics

godot::Transform3D at(const godot::Vector3& p, const godot::Basis& b = godot::Basis()) { return godot::Transform3D(b, p); }

}  // namespace

bool PropRoom::write_check_props(const std::string& folder) {
    for (const char* d : {"box_a", "box_b", "broken", "empty_dir"}) {
        if (godot::DirAccess::make_dir_recursive_absolute(g(folder + "/" + d)) != godot::OK) {
            return false;
        }
    }
    auto* a = memnew(godot::Node3D);
    a->set_name("box_a");
    for (const char* n : {"box_a_LOD0", "box_a_LOD1", "box_a_LOD2"}) {
        a->add_child(box_node(n, godot::Vector3(A_SIZE, A_SIZE, A_SIZE)));
    }
    a->add_child(box_node("box_a_col0-convcolonly", godot::Vector3(A_HULL, A_HULL, A_HULL)));
    auto* b = memnew(godot::Node3D);
    b->set_name("box_b");
    b->add_child(box_node("body", B_SIZE));
    return write_glb(a, folder + "/box_a/box_a.glb") && write_glb(b, folder + "/box_b/box_b.glb") &&
           write_text(folder + "/box_a/box_a.json", R"({"class": "small", "held": true, "triangles": {"LOD0": 300, "LOD1": 150, "LOD2": 60}})") &&
           write_text(folder + "/broken/broken.glb", "this is not a glTF file\n") && write_text(folder + "/notes.txt", "ignored\n");
}

void PropRoom::check_fail(const std::string& what) {
    if (check_failed_) {
        return;
    }
    check_failed_ = true;
    godot::UtilityFunctions::print("UNMAPPED-PROP-ROOM-CHECK: FAIL ", g(what));
    quit(1);
}

namespace {

int index_of(const std::vector<PropRoom::Prop>& props, const char* name) {
    for (std::size_t i = 0; i < props.size(); ++i) {
        if (props[i].name == name) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

godot::AABB shape_box(const godot::RigidBody3D* body) {
    godot::AABB box;
    bool first = true;
    for (int32_t c = 0; c < static_cast<int32_t>(body->get_child_count()); ++c) {
        const auto* cs = godot::Object::cast_to<godot::CollisionShape3D>(body->get_child(c));
        if (cs == nullptr) {
            continue;
        }
        const godot::Ref<godot::ConvexPolygonShape3D> s = cs->get_shape();
        if (s.is_null()) {
            continue;
        }
        const godot::PackedVector3Array pts = s->get_points();
        for (int64_t i = 0; i < pts.size(); ++i) {
            if (first) {
                box = godot::AABB(pts[i], godot::Vector3());
                first = false;
            } else {
                box.expand_to(pts[i]);
            }
        }
    }
    return box;
}

int shape_count(const godot::RigidBody3D* body) {
    int n = 0;
    for (int32_t c = 0; c < static_cast<int32_t>(body->get_child_count()); ++c) {
        n += godot::Object::cast_to<godot::CollisionShape3D>(body->get_child(c)) != nullptr ? 1 : 0;
    }
    return n;
}

// The lowest point of the body's collision shapes in the world (what rests on the surface).
float shape_bottom(const godot::RigidBody3D* body) {
    const godot::Transform3D xf = body->get_global_transform();
    float bottom = 1e9f;
    for (int32_t c = 0; c < static_cast<int32_t>(body->get_child_count()); ++c) {
        const auto* cs = godot::Object::cast_to<godot::CollisionShape3D>(body->get_child(c));
        if (cs == nullptr) {
            continue;
        }
        const godot::Ref<godot::ConvexPolygonShape3D> s = cs->get_shape();
        if (s.is_null()) {
            continue;
        }
        const godot::PackedVector3Array pts = s->get_points();
        for (int64_t i = 0; i < pts.size(); ++i) {
            bottom = std::min(bottom, (xf * cs->get_transform()).xform(pts[i]).y);
        }
    }
    return bottom;
}

bool near_v(const godot::Vector3& a, const godot::Vector3& b, float eps) { return (a - b).length() <= eps; }

}  // namespace

// The script: each step sets the hands of this frame (pre), and checks and
// moves on after the frame's hand step (post).
void PropRoom::check_frame_pre(double dt) {
    if (frames_ > 4000) {
        check_fail("timed out at step " + std::to_string(check_step_));
        return;
    }
    if (props_.size() != 2) {
        return;  // step 0 fails on it
    }
    const int ia = index_of(props_, "box_a");
    const int ib = index_of(props_, "box_b");
    if (ia < 0 || ib < 0) {
        return;
    }
    Prop& a = props_[static_cast<std::size_t>(ia)];
    Prop& b = props_[static_cast<std::size_t>(ib)];
    HandInput& left = hands_[0].in;
    HandInput& right = hands_[1].in;
    const godot::Vector3 per_frame(0.01f, 0.0f, 0.0f);
    (void)dt;
    switch (check_step_) {
        case 2: {  // right hand 5 cm above box_b: the highlight
            const godot::AABB wb = world_box(b);
            right.grip = at(wb.get_center() + godot::Vector3(0.0f, wb.size.y / 2.0f + 0.05f, 0.0f));
            right.aim = right.grip;
            right.grip_value = 0.0;
            break;
        }
        case 3:
            right.grip_value = 1.0;
            break;
        case 4:  // 10 frames: the hand moves 0.3 m up and 0.1 m along -X
            right.grip.origin += godot::Vector3(-0.01f, 0.03f, 0.0f);
            right.aim = right.grip;
            break;
        case 5: {  // the left hand, turned, takes box_a: held, so it snaps
            const godot::AABB wa = world_box(a);
            const godot::Basis turn = godot::Basis(godot::Vector3(0.0f, 0.0f, 1.0f), 0.5236f) * godot::Basis(godot::Vector3(1.0f, 0.0f, 0.0f), 0.35f);
            left.grip = at(wa.get_center() + godot::Vector3(0.0f, wa.size.y / 2.0f + 0.05f, 0.0f), turn);
            left.aim = left.grip;
            left.grip_value = 1.0;
            break;
        }
        case 6:  // X pressed on frames 0, 2, 4
            left.ax = check_frames_ % 2 == 0;
            break;
        case 7:  // the right hand throws box_b along +X at 0.6 m/s: 6 frames, then let go
            left.ax = false;
            right.grip.origin += per_frame;
            right.aim = right.grip;
            right.grip_value = check_frames_ < 6 ? 1.0 : 0.0;
            break;
        case 9:  // the right hand takes box_a from the left
            right.grip = left.grip;
            right.aim = right.grip;
            right.grip_value = 1.0;
            break;
        case 10:  // held still for 7 frames (the velocity window empties of the jump), then let go
            right.grip_value = check_frames_ < 7 ? 1.0 : 0.0;
            break;
        case 12: {  // 2 m in front of box_a, aiming at it: taken along the ray
            const godot::Vector3 c = world_box(a).get_center();
            const godot::Vector3 hand = c + godot::Vector3(0.0f, 0.6f, 2.0f);
            right.grip = at(hand, godot::Basis::looking_at(c - hand, godot::Vector3(0.0f, 1.0f, 0.0f)));
            right.aim = right.grip;
            right.grip_value = 0.0;
            break;
        }
        case 13:
            right.grip_value = 1.0;
            break;
        case 14:  // 5 frames: up 2 cm a frame, turning 1 degree a frame
            right.grip.origin += godot::Vector3(0.0f, 0.02f, 0.0f);
            right.grip.basis = godot::Basis(godot::Vector3(0.0f, 1.0f, 0.0f), 0.01745f) * right.grip.basis;
            right.aim = right.grip;
            break;
        case 15:
            right.grip_value = 0.0;
            break;
        case 16:  // B held: nothing before one second, everything back after it
            if (check_frames_ == 0) {
                cycle_lod(ia);
                cycle_lod(ib);
            }
            right.by = true;
            break;
        default:
            break;
    }
}

void PropRoom::check_frame_post() {
    if (quitting_) {
        return;
    }
    const int ia = index_of(props_, "box_a");
    const int ib = index_of(props_, "box_b");
    auto fail = [this](const std::string& s) { check_fail("step " + std::to_string(check_step_) + ": " + s); };
    auto next = [this]() {
        ++check_step_;
        check_frames_ = 0;
        check_t0_ = physics_time_;
    };
    if (check_step_ == 0) {
        // Two props and one failure; nodes, labels, hulls, masses.
        if (!vr_active_ || !session_.proxy()) {
            return fail("the VR session did not start on the stereo proxy (UNMAPPED_VR_PROXY_TEST=1 and --vr)");
        }
        if (loaded_props_ != 2 || loaded_refs_ != 0 || failed_ != 1 || ia < 0 || ib < 0) {
            return fail("props " + std::to_string(loaded_props_) + ", failed " + std::to_string(failed_) + " (want 2 and 1)");
        }
        const Prop& a = props_[static_cast<std::size_t>(ia)];
        const Prop& b = props_[static_cast<std::size_t>(ib)];
        if (a.levels.size() != 3 || b.levels.size() != 1) {
            return fail("levels " + std::to_string(a.levels.size()) + " and " + std::to_string(b.levels.size()) + " (want 3 and 1)");
        }
        if (labels_root_->get_child_count() != 2 || props_root_->get_child_count() != 2) {
            return fail("label or body count");
        }
        if (u8(a.label->get_text()) != "box_a\n300 triangles LOD0" || u8(b.label->get_text()) != "box_b\n12 triangles LOD0") {
            return fail("labels '" + u8(a.label->get_text()) + "', '" + u8(b.label->get_text()) + "'");
        }
        if (!a.held || b.held || a.cls != props::PropClass::small || b.cls != props::PropClass::small) {
            return fail("held or class from the JSON and the size");
        }
        if (a.shapes != 1 || shape_count(a.body) != 1 || b.shapes != 0 || shape_count(b.body) != 1) {
            return fail("collision shapes");
        }
        if (!near_v(shape_box(a.body).size, godot::Vector3(A_HULL, A_HULL, A_HULL), 1e-3f)) {
            return fail("box_a's shape is not the hull node's");
        }
        if (!near_v(shape_box(b.body).size, B_SIZE, 1e-3f)) {
            return fail("box_b's fallback hull is not its mesh's");
        }
        if (std::abs(a.body->get_mass() - 3.2f) > 1e-3f || std::abs(b.body->get_mass() - 6.0f) > 1e-3f) {
            return fail("masses");
        }
        godot::UtilityFunctions::print("PropRoom check: C1 props, failure, levels, labels, hulls and masses");
        return next();
    }
    if (ia < 0 || ib < 0) {
        return fail("lost the props");
    }
    Prop& a = props_[static_cast<std::size_t>(ia)];
    Prop& b = props_[static_cast<std::size_t>(ib)];
    auto at_rest = [&](const Prop& p) {
        const float bottom = shape_bottom(p.body);
        const bool on = std::abs(bottom - static_cast<float>(props::TABLE_HEIGHT)) < 0.03f || std::abs(bottom) < 0.03f;
        return on && p.body->get_linear_velocity().length() < 0.05f && p.body->get_angular_velocity().length() < 0.1f;
    };
    auto state = [&](const Prop& p) {
        const godot::Vector3 o = p.body->get_global_transform().origin;
        const godot::Vector3 v = p.body->get_linear_velocity();
        const godot::Vector3 w = p.body->get_angular_velocity();
        return " (at " + std::to_string(o.x) + " " + std::to_string(o.y) + " " + std::to_string(o.z) + ", hull bottom " +
               std::to_string(shape_bottom(p.body)) + ", speed " + std::to_string(v.length()) + ", spin " + std::to_string(w.length()) +
               (p.body->is_sleeping() ? ", sleeping" : "") + (p.body->is_freeze_enabled() ? ", frozen" : "") + ")";
    };
    ++check_frames_;
    const double since = physics_time_ - check_t0_;
    switch (check_step_) {
        case 1:
            if (since < 1.0) {
                return;
            }
            if (!at_rest(a) || !at_rest(b) || !near_v(a.body->get_global_transform().origin, a.home.origin, 0.03f) ||
                !near_v(b.body->get_global_transform().origin, b.home.origin, 0.03f)) {
                return fail("the props did not stay at rest on their table");
            }
            godot::UtilityFunctions::print("PropRoom check: C2 at rest on the table after 1 s");
            return next();
        case 2:
            if (hands_[1].highlight != ib) {
                return fail("the right hand does not highlight box_b");
            }
            return next();
        case 3:
            if (hands_[1].holding != ib || b.held_by != 1 || !b.body->is_freeze_enabled()) {
                return fail("the right hand did not take box_b");
            }
            check_x0_ = b.body->get_global_transform();
            check_v0_ = hands_[1].in.grip.origin;
            return next();
        case 4: {
            if (check_frames_ < 10) {
                return;
            }
            const godot::Vector3 moved = b.body->get_global_transform().origin - check_x0_.origin;
            const godot::Vector3 hand = hands_[1].in.grip.origin - check_v0_;
            if (!near_v(moved, hand, 1e-3f) || !b.body->get_global_transform().basis.is_equal_approx(check_x0_.basis)) {
                return fail("box_b did not follow the hand");
            }
            godot::UtilityFunctions::print("PropRoom check: C3 grab and hold: box_b follows the hand");
            return next();
        }
        case 5: {
            const godot::Transform3D t = a.body->get_global_transform();
            const godot::Transform3D grip = hands_[0].in.grip;
            if (hands_[0].holding != ia || !near_v(t.origin, grip.origin, 1e-4f) ||
                t.basis.get_column(1).normalized().dot(grip.basis.get_column(1).normalized()) < 0.9999f) {
                return fail("box_a (held) did not snap to the grip pose");
            }
            godot::UtilityFunctions::print("PropRoom check: C4 a held prop snaps to the grip pose");
            return next();
        }
        case 6: {
            const int want = check_frames_ == 1 ? 1 : check_frames_ == 3 ? 2 : check_frames_ == 5 ? 0 : -1;
            if (want >= 0) {
                const char* text[3] = {"box_a\n300 triangles LOD0", "box_a\n150 triangles LOD1", "box_a\n60 triangles LOD2"};
                if (a.lod != want || !a.levels[static_cast<std::size_t>(want)]->is_visible() ||
                    a.levels[static_cast<std::size_t>((want + 1) % 3)]->is_visible() || u8(a.label->get_text()) != text[want]) {
                    return fail("LOD cycle at LOD" + std::to_string(want));
                }
            }
            if (check_frames_ >= 6) {
                godot::UtilityFunctions::print("PropRoom check: C5 the LOD cycle LOD1, LOD2, LOD0 and the label");
                return next();
            }
            return;
        }
        case 7: {
            if (check_frames_ < 7) {
                return;
            }
            const godot::Vector3 v = b.body->get_linear_velocity();
            if (hands_[1].holding >= 0 || b.body->is_freeze_enabled() || !near_v(v, godot::Vector3(0.6f, 0.0f, 0.0f), 0.05f)) {
                return fail("box_b released with velocity (" + std::to_string(v.x) + ", " + std::to_string(v.y) + ", " + std::to_string(v.z) +
                            "), want (0.6, 0, 0)");
            }
            godot::UtilityFunctions::print("PropRoom check: C6 release with the hand's mean velocity");
            return next();
        }
        case 8:
            if (since < REST_S) {
                if (since > 0.5 && at_rest(b)) {
                    godot::UtilityFunctions::print("PropRoom check: C7 box_b at rest after ", since, " s of physics");
                    return next();
                }
                return;
            }
            return fail("box_b not at rest on its table or the floor within 3 s" + state(b));
        case 9:
            if (hands_[1].holding != ia || hands_[0].holding != -1 || a.held_by != 1) {
                return fail("box_a was not passed over to the right hand");
            }
            godot::UtilityFunctions::print("PropRoom check: C8 passed from hand to hand");
            return next();
        case 10:
            if (check_frames_ < 8) {
                return;
            }
            if (hands_[1].holding >= 0 || a.body->is_freeze_enabled()) {
                return fail("box_a not released");
            }
            return next();
        case 11:
            if (since < REST_S) {
                if (since > 0.5 && at_rest(a)) {
                    godot::UtilityFunctions::print("PropRoom check: C9 box_a at rest after ", since, " s of physics");
                    return next();
                }
                return;
            }
            return fail("box_a not at rest on its table or the floor within 3 s" + state(a));
        case 12:
            if (hands_[1].highlight != ia) {
                return fail("the aim ray does not highlight box_a from 2 m");
            }
            return next();
        case 13:
            if (hands_[1].holding != ia || !a.rel_aim) {
                return fail("box_a not taken along the ray");
            }
            check_d0_ = static_cast<double>((a.body->get_global_transform().origin - hands_[1].in.aim.origin).length());
            return next();
        case 14: {
            if (check_frames_ < 5) {
                return;
            }
            const double d = static_cast<double>((a.body->get_global_transform().origin - hands_[1].in.aim.origin).length());
            if (std::abs(d - check_d0_) > 1e-3) {
                return fail("box_a did not keep its distance along the ray");
            }
            godot::UtilityFunctions::print("PropRoom check: C10 taken at a distance, the distance kept");
            return next();
        }
        case 15:
            return next();
        case 16: {
            if (!hands_[1].by_done) {
                if (since > 0.5 && near_v(a.body->get_global_transform().origin, a.home.origin, 1e-4f) && a.lod == 0) {
                    return fail("reset before one second");
                }
                return;
            }
            for (const Prop& p : props_) {
                if (!near_v(p.body->get_global_transform().origin, p.home.origin, 1e-4f) || p.lod != 0 || p.held_by >= 0 ||
                    u8(p.label->get_text()).find("LOD0") == std::string::npos) {
                    return fail(p.name + " not back at its place and LOD0");
                }
            }
            godot::UtilityFunctions::print("PropRoom check: C11 B held one second puts every prop back");
            godot::UtilityFunctions::print("UNMAPPED-PROP-ROOM-CHECK: PASS");
            hands_[1].in.by = false;
            quit(0);
            return;
        }
        default:
            return;
    }
}

}  // namespace unmapped
