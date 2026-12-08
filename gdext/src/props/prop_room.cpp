// V3D-11a the prop room (prop_room.hpp): the room, the light, the hands,
// the VR and flat frames, the screenshot and the quit.

#include "props/prop_room.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>

#include <godot_cpp/classes/base_material3d.hpp>
#include <godot_cpp/classes/box_mesh.hpp>
#include <godot_cpp/classes/box_shape3d.hpp>
#include <godot_cpp/classes/collision_shape3d.hpp>
#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/directional_light3d.hpp>
#include <godot_cpp/classes/display_server.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/environment.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/immediate_mesh.hpp>
#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/input_event_mouse_motion.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/plane_mesh.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/sphere_mesh.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/static_body3d.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/viewport_texture.hpp>
#include <godot_cpp/classes/world_environment.hpp>
#include <godot_cpp/variant/quaternion.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "terrain/look.hpp"
#include "terrain/perf.hpp"

namespace unmapped {

namespace {

godot::String g(const std::string& text) { return godot::String::utf8(text.c_str(), static_cast<int64_t>(text.size())); }

float f(double v) { return static_cast<float>(v); }

terrain::VrVec3 vec(const godot::Vector3& v) { return {static_cast<double>(v.x), static_cast<double>(v.y), static_cast<double>(v.z)}; }

godot::Vector3 gv(const terrain::VrVec3& v) { return {f(v.x), f(v.y), f(v.z)}; }

terrain::VrPose pose_of(const godot::Transform3D& t) {
    terrain::VrPose p;
    p.position = vec(t.origin);
    p.forward = vec(-t.basis.get_column(2));
    p.up = vec(t.basis.get_column(1));
    return p;
}

godot::Ref<godot::StandardMaterial3D> plain(const godot::Color& c, bool unshaded = false) {
    godot::Ref<godot::StandardMaterial3D> m;
    m.instantiate();
    m->set_albedo(c);
    m->set_roughness(0.85f);
    if (unshaded) {
        m->set_shading_mode(godot::BaseMaterial3D::SHADING_MODE_UNSHADED);
    }
    return m;
}

godot::MeshInstance3D* box_mesh(const godot::Vector3& size, const godot::Ref<godot::Material>& m) {
    godot::Ref<godot::BoxMesh> b;
    b.instantiate();
    b->set_size(size);
    b->set_material(m);
    auto* mi = memnew(godot::MeshInstance3D);
    mi->set_mesh(b);
    return mi;
}

godot::Label3D* label3d(const godot::String& text, int font_size) {
    auto* l = memnew(godot::Label3D);
    l->set_text(text);
    l->set_billboard_mode(godot::BaseMaterial3D::BILLBOARD_ENABLED);
    l->set_font_size(font_size);
    l->set_pixel_size(0.0012f);  // 48 px: about 4 cm capitals, readable from 2 m
    l->set_outline_size(10);
    l->set_vertical_alignment(godot::VERTICAL_ALIGNMENT_BOTTOM);
    return l;
}

constexpr double FLAT_SPEED = 2.0;       // m/s
constexpr double FLAT_FAST = 6.0;        // Ctrl
constexpr double MOUSE_DEG = 0.15;       // per pixel
constexpr double SHOT_SETTLE_S = 2.0;    // physics before a --screenshot (props settle on their hulls)
constexpr float CAMERA_FAR = 200.0f;

}  // namespace

// --- Set-up ------------------------------------------------------------------------------

void PropRoom::refuse(const std::string& line) {
    godot::UtilityFunctions::printerr("PropRoom: ", g(line));
    quitting_ = true;
    get_tree()->quit(2);
}

void PropRoom::_ready() {
    if (godot::Engine::get_singleton()->is_editor_hint()) {
        set_process(false);
        set_physics_process(false);
        set_process_unhandled_input(false);
        return;
    }
    camera_ = godot::Object::cast_to<godot::Camera3D>(get_node_or_null("Camera"));
    help_ = godot::Object::cast_to<godot::Label>(get_node_or_null("Ui/Help"));
    if (camera_ == nullptr) {
        refuse("the scene has no Camera");
        return;
    }
    std::vector<std::string> args;
    const godot::PackedStringArray user = godot::OS::get_singleton()->get_cmdline_user_args();
    for (int64_t i = 0; i < user.size(); ++i) {
        const godot::CharString u = user[i].utf8();
        args.emplace_back(u.get_data(), static_cast<std::size_t>(u.length()));
    }
    opt_ = props::parse_prop_room_options(args);
    if (!opt_.errors.empty()) {
        for (std::size_t i = 0; i + 1 < opt_.errors.size(); ++i) {
            godot::UtilityFunctions::printerr("PropRoom: ", g(opt_.errors[i]));
        }
        refuse(opt_.errors.back());
        return;
    }
    if (!opt_.screenshot.empty() && godot::DisplayServer::get_singleton()->get_name() == "headless") {
        refuse("--screenshot needs a display (run under xvfb-run)");
        return;
    }
    props_root_ = memnew(godot::Node3D);
    props_root_->set_name("Props");
    add_child(props_root_);
    labels_root_ = memnew(godot::Node3D);
    labels_root_->set_name("Labels");
    add_child(labels_root_);

    if (opt_.check) {
        scripted_ = true;
        if (!write_check_props(opt_.folder)) {
            check_fail("could not write the check's props into " + opt_.folder);
            return;
        }
    }
    // 2.6: the prop folder must exist and hold a prop.
    if (!godot::DirAccess::dir_exists_absolute(g(opt_.folder))) {
        refuse(opt_.folder + ": no such prop folder");
        return;
    }
    if (load_folder(opt_.folder, false) == 0) {
        refuse(opt_.folder + ": no props in the folder (no <name>/<name>.glb)");
        return;
    }
    for (const std::string& r : opt_.refs) {
        if (!godot::DirAccess::dir_exists_absolute(g(r))) {
            godot::UtilityFunctions::printerr("PropRoom: --refs ", g(r), ": no such folder; skipped");
            continue;
        }
        load_folder(r, true);
    }
    godot::UtilityFunctions::print("PropRoom: ", loaded_props_, " props, ", loaded_refs_, " references, ", failed_, " failed");

    // 3.2: the places.
    std::vector<props::PropSpec> specs;
    specs.reserve(props_.size());
    for (const Prop& p : props_) {
        props::PropSpec s;
        s.name = p.name;
        s.width = static_cast<double>(p.box.size.x);
        s.depth = static_cast<double>(p.box.size.z);
        s.cls = p.cls;
        s.held = p.held;
        s.reference = p.reference;
        specs.push_back(s);
    }
    const props::Layout layout = props::layout_room(specs);
    apply_light();
    build_room(layout);
    place_props(layout);
    highlighted_.assign(props_.size(), 0);
    {
        godot::Ref<godot::StandardMaterial3D> h;
        h.instantiate();
        h->set_shading_mode(godot::BaseMaterial3D::SHADING_MODE_UNSHADED);
        h->set_transparency(godot::BaseMaterial3D::TRANSPARENCY_ALPHA);
        h->set_albedo(godot::Color(1.0f, 0.78f, 0.2f, 0.35f));
        highlight_ = h;
    }

    // 3.4: the player at the room's centre facing the tables (-Z).
    camera_->set_near(0.05f);
    camera_->set_far(CAMERA_FAR);
    camera_->set_position(godot::Vector3(0.0f, 1.7f, 0.0f));
    camera_->set_rotation(godot::Vector3(f(pitch_deg_ * std::numbers::pi / 180.0), 0.0f, 0.0f));
    if (!opt_.screenshot.empty()) {
        const auto at = opt_.at.value_or(std::array<double, 3>{0.0, 1.7, 0.0});
        const auto look = opt_.look_at.value_or(std::array<double, 3>{0.0, 1.0, -5.0});
        camera_->look_at_from_position(godot::Vector3(f(at[0]), f(at[1]), f(at[2])), godot::Vector3(f(look[0]), f(look[1]), f(look[2])));
    }
    if (help_ != nullptr) {
        help_->set_visible(!opt_.vr && opt_.screenshot.empty() && !scripted_);
        help_->set_text(
            "Prop room: WASD walk, Q/E down/up, Ctrl fast; right click: mouse look on/off; left button held: take the prop under the "
            "view; L: next LOD; R held 1 s: every prop back; Esc: quit");
    }

    if (opt_.vr) {
        if (const char* why = session_.start(this)) {
            godot::UtilityFunctions::print("PropRoom: vr: ", why, "; falling back to the flat window");
        } else {
            vr_active_ = true;
            session_.build_rig(this, CAMERA_FAR, 0.05f, camera_);
            // 4.1: the grip poses beside the shared rig's aim poses.
            const char* names[2] = {"VrLeftGrip", "VrRightGrip"};
            const char* trackers[2] = {"left_hand", "right_hand"};
            for (int h = 0; h < 2; ++h) {
                auto* c = memnew(godot::XRController3D);
                c->set_name(names[h]);
                c->set_tracker(trackers[h]);
                c->set_pose_name("grip");
                session_.origin()->add_child(c);
                grip_nodes_[static_cast<std::size_t>(h)] = c;
            }
            build_hand_markers();
            session_.start_watchdog(nullptr, [this]() { return frame_count_.load(); });
            vr_start_ = terrain::VrStart{};
            const auto flat = [](double, double) { return 0.0; };
            vr_state_ = terrain::vr_start_state(vr_start_, pose_of(session_.head()->get_transform()), flat, terrain::VrConfig{});
            session_.origin()->set_position(gv({vr_state_.origin.x, vr_state_.origin.y, vr_state_.origin.z}));
            session_.origin()->set_rotation(godot::Vector3(0.0f, f(vr_state_.origin.yaw), 0.0f));
            if (session_.proxy()) {
                focused_ = true;
                was_focused_ = true;
            } else {
                session_.connect_signals(callable_mp(this, &PropRoom::on_session_stopping), callable_mp(this, &PropRoom::on_session_lost),
                                         callable_mp(this, &PropRoom::on_session_lost), callable_mp(this, &PropRoom::on_focussed),
                                         callable_mp(this, &PropRoom::on_visible));
            }
        }
    }
    // Idle hands: far below the floor, aiming level, so nothing is in reach.
    for (Hand& h : hands_) {
        h.in.grip = godot::Transform3D(godot::Basis(), godot::Vector3(0.0f, -50.0f, 0.0f));
        h.in.aim = h.in.grip;
    }
    hands_[2].in.near = false;
    set_process(true);
    set_physics_process(true);
}

void PropRoom::apply_light() {
    // 3.1: the 3D preview's sun and environment at quality vr (the look's
    // defaults: V3D-07's sun, ambient, SSAO, the V3D-08 grade), no fog. The
    // sun's shadow distance is the vr level's, cut to 30 m for the room.
    const terrain::QualitySettings q = terrain::quality_settings(terrain::Quality::vr);
    if (auto* sun = godot::Object::cast_to<godot::DirectionalLight3D>(get_node_or_null("Sun"))) {
        const auto d = terrain::sun_direction(terrain::SUN_AZIMUTH_DEG, terrain::SUN7_ELEVATION_DEG);
        sun->set_basis(godot::Basis::looking_at(godot::Vector3(d[0], d[1], d[2]), godot::Vector3(0.0f, 1.0f, 0.0f)));
        sun->set_param(godot::Light3D::PARAM_ENERGY, terrain::SUN7_ENERGY);
        sun->set_shadow(true);
        sun->set_shadow_mode(q.shadow_splits == 1   ? godot::DirectionalLight3D::SHADOW_ORTHOGONAL
                             : q.shadow_splits == 2 ? godot::DirectionalLight3D::SHADOW_PARALLEL_2_SPLITS
                                                    : godot::DirectionalLight3D::SHADOW_PARALLEL_4_SPLITS);
        sun->set_param(godot::Light3D::PARAM_SHADOW_MAX_DISTANCE, std::min(30.0f, static_cast<float>(q.shadow_distance)));
        sun->set_param(godot::Light3D::PARAM_SHADOW_SPLIT_1_OFFSET, terrain::SHADOW_SPLITS[0]);
        sun->set_param(godot::Light3D::PARAM_SHADOW_SPLIT_2_OFFSET, terrain::SHADOW_SPLITS[1]);
        sun->set_param(godot::Light3D::PARAM_SHADOW_SPLIT_3_OFFSET, terrain::SHADOW_SPLITS[2]);
        sun->set_blend_splits(true);
        sun->set_param(godot::Light3D::PARAM_SHADOW_OPACITY, terrain::SHADOW_OPACITY9);
    }
    auto* env_node = godot::Object::cast_to<godot::WorldEnvironment>(get_node_or_null("WorldEnvironment"));
    const godot::Ref<godot::Environment> env = env_node != nullptr ? env_node->get_environment() : godot::Ref<godot::Environment>();
    if (env.is_valid()) {
        env->set_fog_enabled(false);
        env->set_ambient_source(godot::Environment::AMBIENT_SOURCE_SKY);
        env->set_ambient_light_sky_contribution(terrain::AMBIENT_SKY_CONTRIBUTION);
        env->set_ambient_light_color(godot::Color(terrain::AMBIENT_RGB[0], terrain::AMBIENT_RGB[1], terrain::AMBIENT_RGB[2]));
        env->set_ambient_light_energy(terrain::AMBIENT_ENERGY);
        env->set_ssao_enabled(q.ssao);
        if (q.ssao) {
            env->set_ssao_radius(terrain::SSAO_RADIUS);
            env->set_ssao_intensity(terrain::SSAO_INTENSITY);
            env->set_ssao_power(terrain::SSAO_POWER);
            env->set_ssao_detail(terrain::SSAO_DETAIL);
            env->set_ssao_horizon(terrain::SSAO_HORIZON);
            env->set_ssao_sharpness(terrain::SSAO_SHARPNESS);
            env->set_ssao_direct_light_affect(terrain::SSAO_LIGHT_AFFECT);
        }
        env->set_adjustment_enabled(true);
        env->set_adjustment_saturation(terrain::GRADE_SATURATION);
        env->set_adjustment_contrast(terrain::GRADE_CONTRAST);
        env->set_adjustment_brightness(terrain::GRADE_BRIGHTNESS);
    }
}

void PropRoom::build_room(const props::Layout& layout) {
    auto* room = memnew(godot::Node3D);
    room->set_name("Room");
    add_child(room);
    // The floor: drawn 16 m x 12 m inside a darker 40 m surround; it
    // collides over 60 m so a prop thrown out of the room is not lost.
    {
        auto* floor = memnew(godot::StaticBody3D);
        floor->set_name("Floor");
        room->add_child(floor);
        auto* cs = memnew(godot::CollisionShape3D);
        godot::Ref<godot::BoxShape3D> shape;
        shape.instantiate();
        shape->set_size(godot::Vector3(60.0f, 0.2f, 60.0f));
        cs->set_shape(shape);
        cs->set_position(godot::Vector3(0.0f, -0.1f, 0.0f));
        floor->add_child(cs);
        auto plane = [&](float w, float d, const godot::Color& c, float y) {
            godot::Ref<godot::PlaneMesh> pm;
            pm.instantiate();
            pm->set_size(godot::Vector2(w, d));
            pm->set_material(plain(c));
            auto* mi = memnew(godot::MeshInstance3D);
            mi->set_mesh(pm);
            mi->set_position(godot::Vector3(0.0f, y, 0.0f));
            floor->add_child(mi);
        };
        plane(40.0f, 40.0f, godot::Color(0.22f, 0.21f, 0.2f), -0.002f);
        plane(f(props::ROOM_X), f(props::ROOM_Z), godot::Color(0.55f, 0.53f, 0.5f), 0.0f);
        // The 1 m grid, every fifth line (from the centre) stronger.
        godot::Ref<godot::ImmediateMesh> grid;
        grid.instantiate();
        for (int strong = 0; strong < 2; ++strong) {
            grid->surface_begin(godot::Mesh::PRIMITIVE_LINES,
                                plain(strong ? godot::Color(0.08f, 0.08f, 0.08f) : godot::Color(0.32f, 0.31f, 0.3f), true));
            const int hx = static_cast<int>(props::ROOM_X / 2.0);
            const int hz = static_cast<int>(props::ROOM_Z / 2.0);
            for (int x = -hx; x <= hx; ++x) {
                if ((x % 5 == 0) == (strong == 1)) {
                    grid->surface_add_vertex(godot::Vector3(static_cast<float>(x), 0.003f, static_cast<float>(-hz)));
                    grid->surface_add_vertex(godot::Vector3(static_cast<float>(x), 0.003f, static_cast<float>(hz)));
                }
            }
            for (int z = -hz; z <= hz; ++z) {
                if ((z % 5 == 0) == (strong == 1)) {
                    grid->surface_add_vertex(godot::Vector3(static_cast<float>(-hx), 0.003f, static_cast<float>(z)));
                    grid->surface_add_vertex(godot::Vector3(static_cast<float>(hx), 0.003f, static_cast<float>(z)));
                }
            }
            grid->surface_end();
        }
        auto* gi = memnew(godot::MeshInstance3D);
        gi->set_name("Grid");
        gi->set_mesh(grid);
        gi->set_cast_shadows_setting(godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
        floor->add_child(gi);
    }
    // 3.2: the tables.
    const godot::Ref<godot::Material> wood = plain(godot::Color(0.42f, 0.31f, 0.21f));
    const godot::Ref<godot::Material> ref_wood = plain(godot::Color(0.33f, 0.34f, 0.38f));
    for (std::size_t i = 0; i < layout.tables.size(); ++i) {
        const props::Table& t = layout.tables[i];
        const godot::Vector3 size(f(t.x1 - t.x0), f(props::TABLE_HEIGHT), f(props::TABLE_DEPTH));
        const godot::Vector3 centre(f((t.x0 + t.x1) / 2.0), f(props::TABLE_HEIGHT / 2.0), f(t.z));
        auto* body = memnew(godot::StaticBody3D);
        body->set_name(godot::String("Table") + godot::String::num_int64(static_cast<int64_t>(i)));
        body->set_position(centre);
        room->add_child(body);
        auto* cs = memnew(godot::CollisionShape3D);
        godot::Ref<godot::BoxShape3D> shape;
        shape.instantiate();
        shape->set_size(size);
        cs->set_shape(shape);
        body->add_child(cs);
        body->add_child(box_mesh(size, t.reference ? ref_wood : wood));
    }
    // 3.1: the scale references at the +X end: a 1.8 m figure and a 1 m rule.
    {
        auto* fig = box_mesh(godot::Vector3(0.45f, 1.8f, 0.25f), plain(godot::Color(0.3f, 0.36f, 0.5f)));
        fig->set_name("Figure");
        fig->set_position(godot::Vector3(7.3f, 0.9f, 0.0f));
        room->add_child(fig);
        auto* l = label3d("1.8 m", 48);
        l->set_position(godot::Vector3(7.3f, 1.85f, 0.0f));
        room->add_child(l);
        const godot::Ref<godot::Material> dark = plain(godot::Color(0.05f, 0.05f, 0.05f));
        const godot::Ref<godot::Material> light = plain(godot::Color(0.92f, 0.9f, 0.85f));
        auto* rule = memnew(godot::Node3D);
        rule->set_name("Rule");
        rule->set_position(godot::Vector3(6.0f, 0.0f, 0.8f));
        room->add_child(rule);
        for (int k = 0; k < 10; ++k) {
            auto* seg = box_mesh(godot::Vector3(0.1f, 0.01f, 0.05f), k % 2 == 0 ? dark : light);
            seg->set_position(godot::Vector3(0.05f + 0.1f * static_cast<float>(k), 0.005f, 0.0f));
            rule->add_child(seg);
        }
        auto* rl = label3d("1 m", 48);
        rl->set_position(godot::Vector3(0.5f, 0.06f, 0.0f));
        rule->add_child(rl);
    }
}

void PropRoom::place_props(const props::Layout& layout) {
    for (std::size_t i = 0; i < props_.size(); ++i) {
        Prop& p = props_[i];
        const props::Place& pl = layout.places[i];
        const godot::Vector3 c = p.box.get_center();
        p.home = godot::Transform3D(godot::Basis(), godot::Vector3(f(pl.x) - c.x, f(pl.surface) - p.box.position.y + 0.002f, f(pl.z) - c.z));
        p.body->set_transform(p.home);
        p.label = label3d(g(props::label_text(p.name, p.triangles[0], 0, p.reference)), 40);
        p.label->set_name(g(p.name));
        p.label->set_position(godot::Vector3(f(pl.x), f(pl.surface) + p.box.size.y + 0.08f, f(pl.z)));
        labels_root_->add_child(p.label);
        char line[256];
        std::snprintf(line, sizeof line, "PropRoom: %s at %.2f %.2f %s, %s%s, box %.2f x %.2f x %.2f m, %.1f kg, %s", p.name.c_str(), pl.x, pl.z,
                      pl.table >= 0 ? "on a table" : "on the floor", props::class_name(p.cls), p.held ? " held" : "",
                      static_cast<double>(p.box.size.x), static_cast<double>(p.box.size.y), static_cast<double>(p.box.size.z),
                      static_cast<double>(p.body->get_mass()),
                      p.shapes > 0 ? (std::to_string(p.shapes) + (p.shapes == 1 ? " hull" : " hulls")).c_str() : "the fallback hull");
        godot::UtilityFunctions::print(line);
    }
}

void PropRoom::build_hand_markers() {
    const godot::Color colours[2] = {godot::Color(0.3f, 0.6f, 1.0f), godot::Color(1.0f, 0.55f, 0.2f)};
    godot::XRController3D* aims[2] = {session_.left(), session_.right()};
    for (int h = 0; h < 2; ++h) {
        const godot::Ref<godot::Material> m = plain(colours[h], true);
        godot::Ref<godot::SphereMesh> s;
        s.instantiate();
        s->set_radius(0.02f);
        s->set_height(0.04f);
        s->set_material(m);
        auto* ball = memnew(godot::MeshInstance3D);
        ball->set_name("Marker");
        ball->set_mesh(s);
        grip_nodes_[static_cast<std::size_t>(h)]->add_child(ball);
        markers_[static_cast<std::size_t>(h)] = ball;
        auto* line = box_mesh(godot::Vector3(0.004f, 0.004f, 0.15f), m);
        line->set_name("AimLine");
        line->set_position(godot::Vector3(0.0f, 0.0f, -0.075f));
        aims[h]->add_child(line);
    }
}

// --- Frames ------------------------------------------------------------------------------

void PropRoom::_physics_process(double delta) { physics_time_ += delta; }

void PropRoom::_process(double delta) {
    if (quitting_) {
        return;
    }
    ++frames_;
    if (opt_.vr) {
        frame_s_.push_back(delta);
        frame_count_.store(frame_s_.size());
    }
    if (vr_active_) {
        session_.arm();
    }
    if (scripted_) {
        check_frame_pre(delta);
    }
    if (quitting_) {
        return;
    }
    if (vr_active_) {
        vr_frame(delta);
    } else {
        flat_frame(delta);
    }
    hands_frame(delta);
    if (scripted_) {
        check_frame_post();
    }
    if (!opt_.screenshot.empty()) {
        screenshot_frame();
    }
}

void PropRoom::vr_frame(double dt) {
    // 3.4: V3D-11's movement on the flat floor, flying off (A and B are the
    // room's buttons), and the left grip no fast walk (4.7).
    terrain::VrInput in;
    in.focused = focused_;
    in.head = pose_of(session_.head()->get_transform());
    in.hand = pose_of(session_.left()->get_transform());
    if (focused_) {
        const godot::Vector2 l = session_.left()->get_vector2("primary");
        const godot::Vector2 r = session_.right()->get_vector2("primary");
        in.left = {static_cast<double>(l.x), static_cast<double>(l.y)};
        in.right = {static_cast<double>(r.x), static_cast<double>(r.y)};
    }
    terrain::VrConfig cfg;
    cfg.bound = 12.0;
    const auto flat = [](double, double) { return 0.0; };
    (void)terrain::vr_step(vr_state_, in, dt, flat, cfg, vr_start_);
    const terrain::VrOrigin& o = vr_state_.origin;
    session_.origin()->set_position(gv({o.x, o.y, o.z}));
    session_.origin()->set_rotation(godot::Vector3(0.0f, f(o.yaw), 0.0f));
    if (scripted_) {
        return;  // the check sets the hands
    }
    godot::XRController3D* aims[2] = {session_.left(), session_.right()};
    for (std::size_t h = 0; h < 2; ++h) {
        HandInput& hi = hands_[h].in;
        hi.aim = aims[h]->get_global_transform();
        hi.grip = grip_nodes_[h]->get_global_transform();
        hi.grip_value = focused_ ? static_cast<double>(aims[h]->get_float("grip")) : 0.0;
        hi.ax = focused_ && aims[h]->is_button_pressed("ax_button");
        hi.by = focused_ && aims[h]->is_button_pressed("by_button");
        hi.near = true;
    }
}

void PropRoom::flat_frame(double dt) {
    if (scripted_ || camera_ == nullptr) {
        return;
    }
    if (opt_.screenshot.empty() && godot::DisplayServer::get_singleton()->get_name() != "headless") {
        godot::Input* input = godot::Input::get_singleton();
        auto key = [input](godot::Key k) { return input->is_physical_key_pressed(k) ? 1.0 : 0.0; };
        const double fwd = key(godot::KEY_W) - key(godot::KEY_S);
        const double right = key(godot::KEY_D) - key(godot::KEY_A);
        const double up = key(godot::KEY_E) - key(godot::KEY_Q);
        const double speed = input->is_physical_key_pressed(godot::KEY_CTRL) ? FLAT_FAST : FLAT_SPEED;
        const double yaw = yaw_deg_ * std::numbers::pi / 180.0;
        const godot::Vector3 f_dir(f(std::sin(yaw)), 0.0f, f(-std::cos(yaw)));
        const godot::Vector3 r_dir(f(std::cos(yaw)), 0.0f, f(std::sin(yaw)));
        godot::Vector3 pos = camera_->get_position();
        pos += (f_dir * f(fwd) + r_dir * f(right) + godot::Vector3(0.0f, f(up), 0.0f)) * f(speed * dt);
        pos.y = std::max(pos.y, 0.2f);
        camera_->set_position(pos);
        camera_->set_rotation(godot::Vector3(f(pitch_deg_ * std::numbers::pi / 180.0), f(-yaw), 0.0f));
    }
    HandInput in = mouse_input();
    in.grip_value = mouse_down_ ? 1.0 : 0.0;
    in.ax = lod_key_;
    lod_key_ = false;
    in.by = reset_key_ && godot::Input::get_singleton()->is_physical_key_pressed(godot::KEY_R);
    hands_[2].in = in;
}

PropRoom::HandInput PropRoom::mouse_input() const {
    HandInput in;
    in.near = false;
    godot::Transform3D t = camera_->get_global_transform();
    if (!mouse_captured_ && godot::DisplayServer::get_singleton()->get_name() != "headless") {
        // 3.3: along the ray under the cursor.
        const godot::Vector2 m = get_viewport()->get_mouse_position();
        const godot::Vector3 d = camera_->project_ray_normal(m);
        t.basis = godot::Basis::looking_at(d, std::abs(d.y) > 0.99f ? godot::Vector3(0.0f, 0.0f, -1.0f) : godot::Vector3(0.0f, 1.0f, 0.0f));
    }
    in.grip = t;
    in.aim = t;
    return in;
}

void PropRoom::hands_frame(double dt) {
    for (int h = 0; h < 3; ++h) {
        const bool vr_hand = h < 2;
        if (vr_hand && !vr_active_) {
            continue;
        }
        if (!vr_hand && vr_active_) {
            continue;
        }
        hand_step(h, hands_[static_cast<std::size_t>(h)].in, dt);
    }
    // The highlight: the prop each free hand's grip would take.
    std::vector<int> want(props_.size(), 0);
    for (const Hand& hd : hands_) {
        if (hd.holding < 0 && hd.highlight >= 0) {
            ++want[static_cast<std::size_t>(hd.highlight)];
        }
    }
    for (std::size_t i = 0; i < props_.size(); ++i) {
        if ((want[i] > 0) != (highlighted_[i] > 0)) {
            set_highlight(static_cast<int>(i), want[i] > 0);
        }
        highlighted_[i] = want[i];
    }
}

void PropRoom::hand_step(int h, const HandInput& in, double dt) {
    Hand& hd = hands_[static_cast<std::size_t>(h)];
    // 4.5: the hand's velocities, frame by frame.
    if (hd.has_last && dt > 0.0) {
        const godot::Vector3 lin = (in.grip.origin - hd.last.origin) / f(dt);
        const godot::Quaternion q1 = in.grip.basis.orthonormalized().get_rotation_quaternion();
        const godot::Quaternion q0 = hd.last.basis.orthonormalized().get_rotation_quaternion();
        godot::Quaternion dq = (q1 * q0.inverse()).normalized();
        if (dq.w < 0.0f) {
            dq = -dq;
        }
        const float angle = dq.get_angle();
        const godot::Vector3 ang = angle > 1e-6f ? dq.get_axis().normalized() * (angle / f(dt)) : godot::Vector3();
        hd.velocity.push(vec(lin), vec(ang));
    }
    hd.last = in.grip;
    hd.has_last = true;
    // 4.3: what a grip would take.
    hd.highlight = -1;
    bool far = false;
    if (hd.holding < 0) {
        const godot::Vector3 dir = (-in.aim.basis.get_column(2)).normalized();
        const props::GrabChoice c =
            props::choose_grab(prop_boxes(), vec(in.grip.origin), vec(in.aim.origin), vec(dir), in.near ? props::GRAB_REACH : -1.0);
        hd.highlight = c.index;
        far = c.far;
    }
    const bool pressed = in.grip_value > terrain::VR_GRIP_HELD;
    if (pressed && !hd.grip_was && hd.holding < 0 && hd.highlight >= 0) {
        grab(h, hd.highlight, far, in);
    } else if (!pressed && hd.grip_was && hd.holding >= 0) {
        release(h);
    }
    hd.grip_was = pressed;
    // 4.6: A or X cycles the LOD; B or Y held one second puts every prop back.
    if (in.ax && !hd.ax_was) {
        const int target = hd.holding >= 0 ? hd.holding : hd.highlight;
        if (target >= 0) {
            cycle_lod(target);
        }
    }
    hd.ax_was = in.ax;
    if (in.by) {
        hd.by_held += dt;
        if (hd.by_held >= props::RESET_HOLD_S && !hd.by_done) {
            hd.by_done = true;
            reset_all();
        }
    } else {
        hd.by_held = 0.0;
        hd.by_done = false;
    }
    // 4.4: the held prop follows.
    if (hd.holding >= 0) {
        Prop& p = props_[static_cast<std::size_t>(hd.holding)];
        p.body->set_global_transform((p.rel_aim ? in.aim : in.grip) * p.rel);
    }
}

void PropRoom::grab(int h, int index, bool far, const HandInput& in) {
    Prop& p = props_[static_cast<std::size_t>(index)];
    if (p.held_by >= 0 && p.held_by != h) {
        hands_[static_cast<std::size_t>(p.held_by)].holding = -1;  // 4.4: passed over
    }
    p.held_by = h;
    hands_[static_cast<std::size_t>(h)].holding = index;
    p.body->set_freeze_enabled(true);
    if (p.held && !far && in.near) {
        // 4.4: the game's hold: the origin at the grip pose, +Y along the hand's up.
        p.rel_aim = false;
        p.rel = godot::Transform3D();
    } else {
        p.rel_aim = far;
        p.rel = (far ? in.aim : in.grip).affine_inverse() * p.body->get_global_transform();
    }
    ++grabs_;
}

void PropRoom::release(int h) {
    Hand& hd = hands_[static_cast<std::size_t>(h)];
    Prop& p = props_[static_cast<std::size_t>(hd.holding)];
    hd.holding = -1;
    p.held_by = -1;
    p.body->set_freeze_enabled(false);
    p.body->set_linear_velocity(gv(hd.velocity.linear()));
    p.body->set_angular_velocity(gv(hd.velocity.angular()));
    p.body->set_sleeping(false);
}

void PropRoom::set_lod(Prop& p, int lod) {
    p.lod = lod;
    for (std::size_t k = 0; k < p.levels.size(); ++k) {
        p.levels[k]->set_visible(static_cast<int>(k) == lod);
    }
    if (p.label != nullptr) {
        p.label->set_text(g(props::label_text(p.name, p.triangles[static_cast<std::size_t>(lod)], lod, p.reference)));
    }
}

void PropRoom::cycle_lod(int index) {
    Prop& p = props_[static_cast<std::size_t>(index)];
    set_lod(p, props::next_lod(p.lod, static_cast<int>(p.levels.size())));
}

void PropRoom::reset_all() {
    for (Hand& hd : hands_) {
        hd.holding = -1;
    }
    for (Prop& p : props_) {
        p.held_by = -1;
        p.body->set_freeze_enabled(false);
        p.body->set_global_transform(p.home);
        p.body->set_linear_velocity(godot::Vector3());
        p.body->set_angular_velocity(godot::Vector3());
        p.body->set_sleeping(false);
        set_lod(p, 0);
    }
    godot::UtilityFunctions::print("PropRoom: every prop back to its place");
}

void PropRoom::set_highlight(int index, bool on) {
    Prop& p = props_[static_cast<std::size_t>(index)];
    for (godot::Node3D* level : p.levels) {
        for (int32_t c = 0; c < static_cast<int32_t>(level->get_child_count()); ++c) {
            if (auto* mi = godot::Object::cast_to<godot::MeshInstance3D>(level->get_child(c))) {
                mi->set_material_overlay(on ? highlight_ : godot::Ref<godot::Material>());
            }
        }
    }
}

godot::AABB PropRoom::world_box(const Prop& p) const { return p.body->get_global_transform().xform(p.box); }

std::vector<props::Box> PropRoom::prop_boxes() const {
    std::vector<props::Box> out;
    out.reserve(props_.size());
    for (const Prop& p : props_) {
        const godot::AABB b = world_box(p);
        out.push_back(props::Box{vec(b.position), vec(b.position + b.size)});
    }
    return out;
}

// --- Input, screenshot, quit ---------------------------------------------------------------

void PropRoom::_unhandled_input(const godot::Ref<godot::InputEvent>& event) {
    if (event.is_null() || quitting_) {
        return;
    }
    if (const auto* key = godot::Object::cast_to<godot::InputEventKey>(event.ptr())) {
        if (!key->is_pressed() || key->is_echo()) {
            if (key->get_physical_keycode() == godot::KEY_R && !key->is_pressed()) {
                reset_key_ = false;
            }
            return;
        }
        switch (key->get_physical_keycode()) {
            case godot::KEY_ESCAPE:
                if (mouse_captured_) {
                    mouse_captured_ = false;
                    godot::Input::get_singleton()->set_mouse_mode(godot::Input::MOUSE_MODE_VISIBLE);
                } else {
                    quit(0);
                }
                break;
            case godot::KEY_L:
                lod_key_ = true;
                break;
            case godot::KEY_R:
                reset_key_ = true;
                break;
            default:
                return;
        }
        get_viewport()->set_input_as_handled();
        return;
    }
    if (vr_active_ || scripted_) {
        return;
    }
    if (const auto* button = godot::Object::cast_to<godot::InputEventMouseButton>(event.ptr())) {
        if (button->get_button_index() == godot::MOUSE_BUTTON_RIGHT && button->is_pressed()) {
            mouse_captured_ = !mouse_captured_;
            godot::Input::get_singleton()->set_mouse_mode(mouse_captured_ ? godot::Input::MOUSE_MODE_CAPTURED : godot::Input::MOUSE_MODE_VISIBLE);
        } else if (button->get_button_index() == godot::MOUSE_BUTTON_LEFT) {
            mouse_down_ = button->is_pressed();
        }
        get_viewport()->set_input_as_handled();
        return;
    }
    if (const auto* motion = godot::Object::cast_to<godot::InputEventMouseMotion>(event.ptr())) {
        if (mouse_captured_) {
            const godot::Vector2 rel = motion->get_relative();
            yaw_deg_ += static_cast<double>(rel.x) * MOUSE_DEG;
            pitch_deg_ = std::clamp(pitch_deg_ - static_cast<double>(rel.y) * MOUSE_DEG, -89.0, 89.0);
            get_viewport()->set_input_as_handled();
        }
    }
}

void PropRoom::screenshot_frame() {
    if (shot_requested_ || physics_time_ < SHOT_SETTLE_S || frames_ < 10) {
        return;
    }
    shot_requested_ = true;
    godot::RenderingServer::get_singleton()->connect("frame_post_draw", callable_mp(this, &PropRoom::on_shot_drawn),
                                                     godot::Object::CONNECT_ONE_SHOT);
}

void PropRoom::on_shot_drawn() {
    if (shot_done_) {
        return;
    }
    shot_done_ = true;
    const godot::Ref<godot::Image> image = get_viewport()->get_texture()->get_image();
    const godot::Error err = image.is_valid() ? image->save_png(g(opt_.screenshot)) : godot::ERR_CANT_CREATE;
    if (err != godot::OK) {
        godot::UtilityFunctions::printerr("PropRoom: --screenshot ", g(opt_.screenshot), ": ", godot::UtilityFunctions::error_string(err));
        quit(1);
        return;
    }
    godot::UtilityFunctions::print("PropRoom: screenshot ", g(opt_.screenshot));
    quit(0);
}

void PropRoom::print_summary() {
    if (summary_printed_ || !opt_.vr) {
        return;
    }
    summary_printed_ = true;
    props::PropsSummary s;
    s.props = loaded_props_;
    s.refs = loaded_refs_;
    s.failed = failed_;
    s.grabs = grabs_;
    s.frame_s = frame_s_;
    s.runtime = session_.runtime();
    godot::UtilityFunctions::print(g(props::props_summary_line(s)));
}

void PropRoom::quit(int code) {
    if (quitting_) {
        return;
    }
    quitting_ = true;
    print_summary();
    session_.end(get_viewport());
    get_tree()->quit(code);
}

void PropRoom::on_session_stopping() {
    godot::UtilityFunctions::print("PropRoom: vr: session stopping");
    quit(0);
}

void PropRoom::on_session_lost() {
    godot::UtilityFunctions::print("PropRoom: vr: the OpenXR session was lost");
    quit(terrain::VR_LOST_EXIT);
}

void PropRoom::on_focussed() {
    if (!was_focused_) {
        // The first focus: the start under the tracked head (V3D-11 5.3 step 7).
        const auto flat = [](double, double) { return 0.0; };
        vr_state_ = terrain::vr_start_state(vr_start_, pose_of(session_.head()->get_transform()), flat, terrain::VrConfig{});
    }
    focused_ = true;
    was_focused_ = true;
}

void PropRoom::on_visible() { focused_ = !was_focused_; }

void PropRoom::_exit_tree() {
    print_summary();
    session_.drop();
}

}  // namespace unmapped
