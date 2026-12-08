#pragma once

// V3D-11a the prop room (spec docs/specs/v3d-11a-prop-room.md): a room in
// which the props of the asset generation test stand at their real size, to
// be picked up, turned, dropped and thrown in the headset (--vr) or looked
// at flat. The scene game/terrain/prop_room.tscn holds the environment, the
// sun, the flat camera and the help label; this node builds the room, loads
// the props at run time (GLTFDocument), and runs the hands.
//
// The model of the screen (layout, grab choice, LOD cycle, mass, release
// velocity, options, summary) is plain C++ in prop_room_core.hpp; this class
// reads the engine and applies it. The VR start-up is the shared VrSession.

#include <array>
#include <atomic>
#include <string>
#include <vector>

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/label3d.hpp>
#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/rigid_body3d.hpp>
#include <godot_cpp/classes/xr_controller3d.hpp>
#include <godot_cpp/variant/aabb.hpp>
#include <godot_cpp/variant/transform3d.hpp>

#include "props/prop_room_core.hpp"
#include "terrain/vr_move.hpp"
#include "terrain/vr_session.hpp"

namespace unmapped {

class PropRoom : public godot::Node3D {
    GDCLASS(PropRoom, godot::Node3D)

public:
    PropRoom() = default;
    ~PropRoom() override = default;

    void _ready() override;
    void _process(double delta) override;
    void _physics_process(double delta) override;
    void _unhandled_input(const godot::Ref<godot::InputEvent>& event) override;
    void _exit_tree() override;

    // One prop as loaded (public for the check).
    struct Prop {
        std::string name;
        bool reference = false;
        bool held = false;              // the JSON's held: snaps to the grip pose
        props::PropClass cls = props::PropClass::small;
        godot::RigidBody3D* body = nullptr;
        std::vector<godot::Node3D*> levels;      // LOD0, LOD1, LOD2 (one when the file has no LOD names)
        std::vector<long> triangles;             // per level (the JSON's, else counted)
        int lod = 0;
        godot::Label3D* label = nullptr;
        godot::AABB box;                         // LOD0's box in the prop's own space
        godot::Transform3D home;                 // the body's transform at its place
        int shapes = 0;                          // collision shapes from hull nodes (0: the fallback)
        int held_by = -1;                        // hand index, -1 free
        godot::Transform3D rel;                  // the body relative to the holding pose
        bool rel_aim = false;                    // held relative to the aim pose (taken along the ray)
    };
    [[nodiscard]] const std::vector<Prop>& props() const noexcept { return props_; }

    // A hand's input for one frame, in world space.
    struct HandInput {
        godot::Transform3D grip;
        godot::Transform3D aim;
        double grip_value = 0.0;
        bool ax = false;
        bool by = false;
        bool near = true;   // false: the flat mouse, which grabs along its ray only
    };

protected:
    static void _bind_methods() {}

private:
    // --- prop_room.cpp ---
    void refuse(const std::string& line);
    void build_room(const props::Layout& layout);
    void apply_light();
    void place_props(const props::Layout& layout);
    void build_hand_markers();
    void hands_frame(double dt);
    void hand_step(int h, const HandInput& in, double dt);
    void grab(int h, int index, bool far, const HandInput& in);
    void release(int h);
    void cycle_lod(int index);
    void set_lod(Prop& p, int lod);
    void reset_all();
    void set_highlight(int index, bool on);
    [[nodiscard]] std::vector<props::Box> prop_boxes() const;
    [[nodiscard]] godot::AABB world_box(const Prop& p) const;
    void vr_frame(double dt);
    void flat_frame(double dt);
    [[nodiscard]] HandInput mouse_input() const;
    void screenshot_frame();
    void on_shot_drawn();
    void quit(int code);
    void print_summary();
    void on_session_stopping();
    void on_session_lost();
    void on_focussed();
    void on_visible();
    // --- prop_room_load.cpp ---
    // Every prop of the folder (refs: the reference folders), in name order;
    // failures counted and printed. Returns the number found.
    int load_folder(const std::string& folder, bool reference);
    bool load_prop(const std::string& name, const std::string& path, bool reference);
    // --- prop_room_check.cpp ---
    bool write_check_props(const std::string& folder);
    void check_frame_pre(double dt);    // the scripted hands of this frame
    void check_frame_post();
    void check_fail(const std::string& what);

    props::PropRoomOptions opt_;
    VrSession session_{"PropRoom"};
    bool vr_active_ = false;
    bool focused_ = false;
    bool was_focused_ = false;
    bool quitting_ = false;
    bool summary_printed_ = false;
    terrain::VrState vr_state_;
    terrain::VrStart vr_start_;
    std::array<godot::XRController3D*, 2> grip_nodes_{};
    std::array<godot::MeshInstance3D*, 2> markers_{};

    godot::Camera3D* camera_ = nullptr;
    godot::Label* help_ = nullptr;
    godot::Node3D* props_root_ = nullptr;
    godot::Node3D* labels_root_ = nullptr;
    godot::Ref<godot::Material> highlight_;
    std::vector<Prop> props_;
    int loaded_props_ = 0;
    int loaded_refs_ = 0;
    int failed_ = 0;
    int grabs_ = 0;

    // Hands: 0 left, 1 right, 2 the flat mouse.
    struct Hand {
        bool grip_was = false;
        bool ax_was = false;
        double by_held = 0.0;
        bool by_done = false;
        int holding = -1;
        int highlight = -1;
        props::VelocityWindow velocity;
        godot::Transform3D last;
        bool has_last = false;
        HandInput in;
    };
    std::array<Hand, 3> hands_{};
    std::vector<int> highlighted_;   // per prop: how many hands highlight it

    // Flat camera.
    double yaw_deg_ = 0.0;
    double pitch_deg_ = -10.0;
    bool mouse_captured_ = false;
    bool mouse_down_ = false;
    bool lod_key_ = false;
    bool reset_key_ = false;

    // Frames and physics time.
    std::vector<double> frame_s_;
    std::atomic<std::size_t> frame_count_{0};
    double physics_time_ = 0.0;
    int frames_ = 0;

    // --screenshot.
    bool shot_requested_ = false;
    bool shot_done_ = false;

    // --check.
    bool scripted_ = false;
    int check_step_ = 0;
    int check_frames_ = 0;
    double check_t0_ = 0.0;
    bool check_failed_ = false;
    godot::Vector3 check_v0_;
    godot::Transform3D check_x0_;
    double check_d0_ = 0.0;
};

}  // namespace unmapped
