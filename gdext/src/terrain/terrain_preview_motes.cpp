// Spec V3D-14 6.14 (r9): fairy motes, the scene side (motes.hpp holds the
// rules), and the stage clock of R4 (the global shader parameter
// unmapped_wind_time). One MultiMeshInstance3D "FairyMotes", a child of the
// preview (never of the camera or head, R6), made only when a fairy place
// has motes within reach; hidden everywhere else, so outside fairy places
// nothing is drawn.

#include <algorithm>
#include <cmath>
#include <limits>

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/multi_mesh.hpp>
#include <godot_cpp/classes/multi_mesh_instance3d.hpp>
#include <godot_cpp/classes/quad_mesh.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "terrain/ground.hpp"
#include "terrain/motes.hpp"
#include "terrain/terrain_preview.hpp"

namespace unmapped {

void TerrainPreview::stage_clock_frame(double delta) {
    // R4: --wind-time fixes the clock; screenshots, benches and checks are
    // frozen at 0; --perf and --replay run frame / 90; else seconds since open.
    terrain::ClockRun run = terrain::ClockRun::interactive;
    if (perf_ || !replay_path_.empty()) {
        run = terrain::ClockRun::frames;
    } else if (scripted_) {
        run = terrain::ClockRun::frozen;
    }
    clock_since_open_ += delta;
    const double t = terrain::stage_clock(run, wind_time_opt_, clock_since_open_, godot::Engine::get_singleton()->get_process_frames());
    const auto tf = static_cast<float>(t);
    if (!clock_set_ || tf != clock_value_) {
        clock_set_ = true;
        clock_value_ = tf;
        godot::RenderingServer::get_singleton()->global_shader_parameter_set(WIND_TIME_GLOBAL, tf);
    }
}

void TerrainPreview::cloud_drift_frame() {
    // 5.11 (r19): the offset summed over the clock's steps at the wind's
    // present speed (no jump when the strength changes); still with the
    // wind off (--wind off, Alt+Z, --look-v3d13 wind) and when the clock
    // stands (--wind-time, scripted pictures, checks).
    const double v = terrain::cloud_speed_mps(wind_strength_now_, wind_on());
    terrain::cloud_drift_step(cloud_drift_, static_cast<double>(clock_value_), {static_cast<double>(wind_dir_.x), static_cast<double>(wind_dir_.z)}, v);
    const std::array<float, 2> off = {static_cast<float>(cloud_drift_.off[0]), static_cast<float>(cloud_drift_.off[1])};
    if (!cloud_off_sent_ || off != cloud_off_set_) {
        cloud_off_sent_ = true;
        cloud_off_set_ = off;
        godot::RenderingServer::get_singleton()->global_shader_parameter_set(CLOUD_OFF_GLOBAL, godot::Vector2(off[0], off[1]));
    }
}

void TerrainPreview::motes_frame() {
    if (godot::Node3D* view = view_node(); view != nullptr && view->is_inside_tree()) {
        motes_update(view->get_global_position(), false);
    }
}

void TerrainPreview::set_fairy_motes(bool on) {
    fairy_motes_on_ = on;
    if (godot::Node3D* view = view_node(); view != nullptr && view->is_inside_tree()) {
        motes_update(view->get_global_position(), true);
    }
}

bool TerrainPreview::motes_visible() const { return motes_ != nullptr && motes_->is_visible(); }

void TerrainPreview::motes_hide() {
    motes_cell_ = terrain::AnchorCell{-1, -1};
    if (mote_counts_[0] != 0 || mote_counts_[1] != 0) {
        godot::UtilityFunctions::print("TerrainPreview: fairy motes: none");
    }
    mote_counts_ = {0, 0};
    if (motes_ != nullptr && motes_->is_visible()) {
        motes_->set_visible(false);
    }
}

void TerrainPreview::motes_update(const godot::Vector3& head, bool force) {
    const unsigned off = moods_off_mask();
    const bool fairy_on = (off & (1u << terrain::mi(terrain::Mood::fairy_standin))) == 0;
    if (!fairy_motes_on_ || !fairy_.faeries || !fairy_on || !scene_.layout || !mood_field_.faeries) {
        motes_hide();
        return;
    }
    const float g = terrain::ground_top(scene_.field, head.x, head.z);
    if (static_cast<double>(head.y - g) > terrain::MOTE_HIDE_ABOVE_M) {
        motes_hide();
        return;
    }
    const int n = scene_.layout->n;
    const auto x_mm = static_cast<std::int64_t>(std::llround(static_cast<double>(head.x) * 1000.0));
    const auto z_mm = static_cast<std::int64_t>(std::llround(static_cast<double>(head.z) * 1000.0));
    const terrain::AnchorCell cell = terrain::anchor_head_cell(x_mm, z_mm, n);
    const terrain::MoteCaps caps = terrain::mote_caps(sky_state_now().sun.elevation_deg);
    if (force || !(cell == motes_cell_) || !(caps == motes_caps_) || mood_radius_ != motes_radius_) {
        motes_rebuild(cell, caps);
    }
    if (motes_mat_.is_valid() && motes_ != nullptr && motes_->is_visible()) {
        // The low-fog layer (6.11) over the motes, as the pass draws it
        // (the motes are drawn after the pass).
        const float density = low_fog_visible() ? static_cast<float>(mood_look_now().low_fog) : 0.0f;
        const auto top = static_cast<float>(low_fog_top_);
        if (density != motes_fog_[0] || top != motes_fog_[1]) {
            motes_fog_ = {density, top};
            motes_mat_->set_shader_parameter("fog_density", density);
            motes_mat_->set_shader_parameter("fog_top", top);
        }
    }
}

void TerrainPreview::motes_rebuild(terrain::AnchorCell cell, const terrain::MoteCaps& caps) {
    motes_cell_ = cell;
    motes_caps_ = caps;
    motes_radius_ = mood_radius_;
    const int n = scene_.layout->n;
    const std::vector<terrain::Mote> motes = terrain::motes_near(cell, n, caps, [this](std::int64_t x, std::int64_t z) {
        return terrain::fairy_weight_at(mood_field_, mote_kernels_, x, z, mood_radius_);
    });
    std::array<int, 2> counts{0, 0};
    for (const terrain::Mote& m : motes) {
        ++counts[static_cast<std::size_t>(m.kind)];
    }
    if (counts != mote_counts_) {
        if ((counts[0] > 0) != (mote_counts_[0] > 0) || (counts[1] > 0) != (mote_counts_[1] > 0)) {
            godot::UtilityFunctions::print("TerrainPreview: fairy motes: ", counts[0], " fireflies, ", counts[1], " sparkles in the 5 x 5 cells round the head");
        }
        mote_counts_ = counts;
    }
    if (motes.empty()) {
        if (motes_ != nullptr && motes_->is_visible()) {
            motes_->set_visible(false);
        }
        return;
    }
    if (motes_ == nullptr) {
        godot::Ref<godot::Shader> shader;
        shader.instantiate();
        shader->set_code(terrain::motes_shader_code());
        motes_mat_.instantiate();
        motes_mat_->set_shader(shader);
        motes_mat_->set_render_priority(127);  // after the low-fog pass (126), which fogs them itself
        motes_mat_->set_shader_parameter("radius", terrain::MOTE_RADIUS_M);
        motes_mat_->set_shader_parameter("fade", terrain::MOTE_FADE_M);
        motes_mat_->set_shader_parameter("near_cut", terrain::MOTE_NEAR_M);
        motes_mat_->set_shader_parameter("near_full", terrain::MOTE_NEAR_FULL_M);
        const auto colour = [](const std::array<double, 3>& c) {
            return godot::Color(static_cast<float>(c[0]), static_cast<float>(c[1]), static_cast<float>(c[2]));
        };
        motes_mat_->set_shader_parameter("firefly_colour", colour(terrain::FIREFLY_COLOUR));
        motes_mat_->set_shader_parameter("sparkle_colour", colour(terrain::SPARKLE_COLOUR));
        motes_mat_->set_shader_parameter("firefly_gain", terrain::FIREFLY_GAIN);
        motes_mat_->set_shader_parameter("sparkle_gain", terrain::SPARKLE_GAIN);
        motes_mat_->set_shader_parameter("firefly_size", terrain::FIREFLY_SIZE_M);
        motes_mat_->set_shader_parameter("sparkle_size", terrain::SPARKLE_SIZE_M);
        motes_mat_->set_shader_parameter("fog_falloff", terrain::LOW_FOG_FALLOFF_M);
        motes_mat_->set_shader_parameter("fog_clear", terrain::LOW_FOG_CLEAR_M);
        motes_mat_->set_shader_parameter("fog_ramp", terrain::LOW_FOG_RAMP_M);
        motes_mat_->set_shader_parameter("fog_max", terrain::LOW_FOG_MAX_ALPHA);
        motes_fog_ = {-1.0f, 0.0f};
        godot::Ref<godot::QuadMesh> quad;
        quad.instantiate();
        quad->set_size(godot::Vector2(1.0f, 1.0f));
        motes_mm_.instantiate();
        motes_mm_->set_transform_format(godot::MultiMesh::TRANSFORM_3D);
        motes_mm_->set_use_custom_data(true);
        motes_mm_->set_mesh(quad);
        motes_ = memnew(godot::MultiMeshInstance3D);
        motes_->set_name("FairyMotes");
        motes_->set_multimesh(motes_mm_);
        motes_->set_material_override(motes_mat_);
        motes_->set_cast_shadows_setting(godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
        add_child(motes_);
    }
    // The smallest angle drawn: 2.5 pixels of the Quest 3 eye; in a flat
    // window whose pixel is larger, 2.5 of its pixels (as the stars, 5.4).
    double min_angle = terrain::MOTE_MIN_ANGLE_VR;
    if (!vr_active_ && camera_ != nullptr && get_viewport() != nullptr) {
        const double h = static_cast<double>(get_viewport()->get_visible_rect().size.y);
        if (h > 0.0) {
            min_angle = std::max(min_angle, terrain::MOTE_MIN_PIXELS * static_cast<double>(camera_->get_fov()) * 3.14159265358979323846 / 180.0 / h);
        }
    }
    motes_mat_->set_shader_parameter("min_angle", min_angle);
    godot::PackedFloat32Array buf;
    buf.resize(static_cast<int64_t>(motes.size()) * 16);
    float* w = buf.ptrw();
    float lo[3] = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    float hi[3] = {-std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(), -std::numeric_limits<float>::max()};
    const float reach = static_cast<float>(terrain::MOTE_SUPPORT_REACH_M);
    for (std::size_t i = 0; i < motes.size(); ++i) {
        const terrain::Mote& m = motes[i];
        const auto X = static_cast<float>(static_cast<double>(m.x_mm) / 1000.0);
        const auto Z = static_cast<float>(static_cast<double>(m.z_mm) / 1000.0);
        // The support: the highest of the drawn ground, a water surface and
        // the sea within 1 m, so a mote and its wander stay above them.
        float sup = terrain::SEA_LEVEL_M;
        for (const auto& [dx, dz] : {std::array<float, 2>{0.0f, 0.0f}, {reach, 0.0f}, {-reach, 0.0f}, {0.0f, reach}, {0.0f, -reach}}) {
            sup = std::max(sup, terrain::ground_top(scene_.field, X + dx, Z + dz));
            if (const std::optional<float> wl = water_level_at(X + dx, Z + dz)) {
                sup = std::max(sup, *wl);
            }
        }
        const float Y = sup + static_cast<float>(m.height_mm) / 1000.0f;
        float* p = w + i * 16;
        p[0] = 1.0f; p[1] = 0.0f; p[2] = 0.0f; p[3] = X;
        p[4] = 0.0f; p[5] = 1.0f; p[6] = 0.0f; p[7] = Y;
        p[8] = 0.0f; p[9] = 0.0f; p[10] = 1.0f; p[11] = Z;
        p[12] = m.kind == terrain::MoteKind::firefly ? 0.0f : 1.0f;
        p[13] = m.phase[0];
        p[14] = m.phase[1];
        p[15] = m.phase[2];
        const float v[3] = {X, Y, Z};
        for (int k = 0; k < 3; ++k) {
            lo[k] = std::min(lo[k], v[k]);
            hi[k] = std::max(hi[k], v[k]);
        }
    }
    motes_mm_->set_instance_count(static_cast<int32_t>(motes.size()));
    motes_mm_->set_buffer(buf);
    // The wander reaches 0.8 m from the place: the box with 2 m round it.
    motes_->set_custom_aabb(godot::AABB(godot::Vector3(lo[0] - 2.0f, lo[1] - 2.0f, lo[2] - 2.0f),
                                        godot::Vector3(hi[0] - lo[0] + 4.0f, hi[1] - lo[1] + 4.0f, hi[2] - lo[2] + 4.0f)));
    if (!motes_->is_visible()) {
        motes_->set_visible(true);
    }
}

}  // namespace unmapped
