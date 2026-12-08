// V3D-10 13.2: T99 to T102 of the terrain check (T103 and T105 are processes
// of their own in gdext/cmake/terrain_check.cmake; T104 is run by hand).

#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <string>
#include <tuple>

#include <godot_cpp/classes/directional_light3d.hpp>
#include <godot_cpp/classes/environment.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/world_environment.hpp>
#include <godot_cpp/classes/xr_server.hpp>
#include <godot_cpp/variant/projection.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include "terrain/cover.hpp"
#include "terrain/perf.hpp"
#include "terrain/stereo_proxy.hpp"
#include "terrain/terrain_check_internal.hpp"
#include "terrain/terrain_preview.hpp"

namespace unmapped {

namespace {

godot::String num(std::uint64_t v) { return godot::String::num_int64(static_cast<int64_t>(v)); }

godot::Environment* environment(TerrainPreview& preview) {
    auto* node = godot::Object::cast_to<godot::WorldEnvironment>(preview.get_node_or_null("WorldEnvironment"));
    return node != nullptr && node->get_environment().is_valid() ? node->get_environment().ptr() : nullptr;
}

// The global shader parameter as set (headless, the dummy renderer reads
// back nothing: then the preview's own value, which it sets).
float lod_global(const TerrainPreview& preview) {
    const godot::Variant v = godot::RenderingServer::get_singleton()->global_shader_parameter_get(TerrainPreview::LOD_SCALE_GLOBAL);
    return v.get_type() == godot::Variant::FLOAT ? static_cast<float>(static_cast<double>(v)) : preview.lod_scale();
}

godot::String settings_text(const terrain::QualitySettings& q) {
    return "in force: shadow " + num(static_cast<std::uint64_t>(q.shadow_distance)) + "/" + num(static_cast<std::uint64_t>(q.shadow_splits)) +
           ", veg-shadows " + num(static_cast<std::uint64_t>(q.veg_shadows)) + ", ssao " + num(q.ssao ? 1u : 0u) + ", cover " +
           num(static_cast<std::uint64_t>(q.cover_radius)) + "/" + num(static_cast<std::uint64_t>(q.cover_density)) + ", near " +
           num(static_cast<std::uint64_t>(q.veg_radius)) + ", cap " + num(q.instance_cap) + ", far end " + num(static_cast<std::uint64_t>(q.far_end)) +
           ", lod " + num(static_cast<std::uint64_t>(q.lod_scale)) + ", fog " + num(q.fog ? 1u : 0u) + ", render " +
           num(static_cast<std::uint64_t>(q.render_scale)) + "; ";
}

// The sun, environment and global items of 8.2 against q.
bool light_matches(TerrainPreview& preview, const terrain::QualitySettings& q, godot::String& got) {
    godot::DirectionalLight3D* sun = preview.sun();
    godot::Environment* env = environment(preview);
    if (sun == nullptr || env == nullptr) {
        got = "no sun or environment";
        return false;
    }
    const auto mode = sun->get_shadow_mode();
    const int splits = mode == godot::DirectionalLight3D::SHADOW_ORTHOGONAL ? 1 : mode == godot::DirectionalLight3D::SHADOW_PARALLEL_2_SPLITS ? 2 : 4;
    const float distance = sun->get_param(godot::Light3D::PARAM_SHADOW_MAX_DISTANCE);
    const bool ssao = env->is_ssao_enabled();
    const bool ao_item = preview.look7().ao;
    const float scale3d = preview.get_viewport()->get_scaling_3d_scale();
    got = settings_text(preview.quality_in_force()) + "shadow " + num(static_cast<std::uint64_t>(distance)) + " m in " + num(static_cast<std::uint64_t>(splits)) + ", ssao " +
          (ssao ? "on" : "off") + ", lod scale " + godot::String::num(static_cast<double>(lod_global(preview)), 3) + ", render scale " + godot::String::num(static_cast<double>(scale3d), 3);
    const bool shadows_ok = !sun->has_shadow() || (distance == static_cast<float>(q.shadow_distance) && splits == q.shadow_splits);
    return shadows_ok && ssao == (ao_item && q.ssao) && lod_global(preview) == static_cast<float>(q.lod_scale) / 1000.0f &&
           scale3d == static_cast<float>(q.render_scale) / 1000.0f;
}

// T102: route A's interface, its two views, render target, eye offsets and
// projections, and unmapped_camera at the head centre.
void check_stereo(TerrainPreview& preview, TerrainChecker& c) {
    const godot::Ref<StereoProxyInterface> iface =
        TerrainPreview::make_stereo_interface(terrain::STEREO_DEFAULT_WIDTH, terrain::STEREO_DEFAULT_HEIGHT);
    if (iface.is_null()) {
        c.check(false, "T102 the stereo proxy's XR interface could not be added");
        return;
    }
    const bool present = godot::XRServer::get_singleton()->find_interface(StereoProxyInterface::NAME).is_valid();
    const godot::Transform3D head = preview.camera()->get_global_transform();
    iface->set_head(head);
    const godot::Vector2 size = iface->get_render_target_size();
    const godot::Transform3D l = iface->get_transform_for_view(0, godot::Transform3D());
    const godot::Transform3D r = iface->get_transform_for_view(1, godot::Transform3D());
    const godot::Vector3 right = head.basis.xform(godot::Vector3(1.0f, 0.0f, 0.0f));
    const godot::Vector3 dl = l.origin - head.origin;
    const godot::Vector3 dr = r.origin - head.origin;
    const bool eyes_ok = std::abs(dl.dot(right) + 0.0315f) < 1e-3f && std::abs(dr.dot(right) - 0.0315f) < 1e-3f &&
                         (dl + dr).length() < 1e-3f && l.basis.is_equal_approx(head.basis) && r.basis.is_equal_approx(head.basis);
    bool proj_ok = true;
    const double zn = static_cast<double>(preview.camera()->get_near());
    const double zf = static_cast<double>(preview.camera()->get_far());
    for (int eye = 0; eye < 2; ++eye) {
        const godot::Projection p = iface->get_projection_for_view(static_cast<uint32_t>(eye), 1.0, zn, zf);
        const std::array<double, 16> m = terrain::eye_projection(eye, zn, zf);
        for (int i = 0; i < 16; ++i) {
            const double got = static_cast<double>(p.columns[i / 4][i % 4]);
            const double want = m[static_cast<std::size_t>(i)];
            proj_ok = proj_ok && std::abs(got - want) <= 1e-5 * std::max(1.0, std::abs(want));
        }
    }
    // unmapped_camera is the camera's position (publish_camera); headless the
    // dummy renderer reads back nothing, so the head centre is checked as
    // the camera's position, the mid-point of the two eyes.
    const godot::Variant cam = godot::RenderingServer::get_singleton()->global_shader_parameter_get(CAMERA_GLOBAL);
    const godot::Vector3 published = cam.get_type() == godot::Variant::VECTOR3 ? static_cast<godot::Vector3>(cam) : preview.camera()->get_global_position();
    const bool centre_ok = (published - head.origin).length() < 1e-2f && ((l.origin + r.origin) * 0.5f - published).length() < 1e-3f;
    c.check(present && iface->get_view_count() == 2 && size == godot::Vector2(static_cast<float>(terrain::STEREO_DEFAULT_WIDTH), static_cast<float>(terrain::STEREO_DEFAULT_HEIGHT)) && eyes_ok && proj_ok && centre_ok,
            godot::String("T102 stereo proxy route A: interface ") + (present ? "present" : "missing") + ", views " +
                num(iface->get_view_count()) + ", target " + num(static_cast<std::uint64_t>(size.x)) + "x" +
                num(static_cast<std::uint64_t>(size.y)) + ", eyes +-31.5 mm " + (eyes_ok ? "ok" : "wrong") + ", projections " +
                (proj_ok ? "ok" : "wrong") + ", unmapped_camera at the head centre " + (centre_ok ? "ok" : "wrong"));
    TerrainPreview::drop_stereo_interface(iface);
}

// The cover cell under the camera and its neighbours: every instance at
// density 500 is one of density 1000's, the same on two runs (T101, U132).
bool cover_subset(TerrainPreview& preview, std::uint64_t& kept, std::uint64_t& full) {
    const terrain::CoverInputs& in = preview.cover_inputs();
    if (in.layout == nullptr) {
        return true;
    }
    const int m = in.layout->n / 2;
    const terrain::FlyState f = preview.fly_state();
    const int ci = std::clamp(static_cast<int>(std::floor((f.x + 8.0f * static_cast<float>(in.layout->n)) / 32.0f)), 1, m - 2);
    const int cj = std::clamp(static_cast<int>(std::floor((f.z + 8.0f * static_cast<float>(in.layout->n)) / 32.0f)), 1, m - 2);
    bool ok = true;
    for (int j = cj - 1; j <= cj + 1; ++j) {
        for (int i = ci - 1; i <= ci + 1; ++i) {
            terrain::CoverInputs a = in;
            a.density_pm = 1000;
            terrain::CoverInputs b = in;
            b.density_pm = 500;
            const auto all = terrain::cover_candidates_v9(a, i, j, preview.cover9());
            const auto half = terrain::cover_candidates_v9(b, i, j, preview.cover9());
            const auto again = terrain::cover_candidates_v9(b, i, j, preview.cover9());
            for (std::size_t k = 0; k < all.size(); ++k) {
                std::set<std::tuple<float, float, float, int>> at;
                for (const terrain::CoverInstance& x : all[k]) {
                    at.insert({x.x, x.y, x.z, x.yaw1024});
                }
                full += all[k].size();
                kept += half[k].size();
                ok = ok && half[k].size() == again[k].size() && half[k].size() <= all[k].size();
                for (std::size_t n = 0; n < half[k].size(); ++n) {
                    const terrain::CoverInstance& x = half[k][n];
                    ok = ok && at.count({x.x, x.y, x.z, x.yaw1024}) == 1 && x.x == again[k][n].x && x.z == again[k][n].z;
                }
            }
        }
    }
    return ok;
}

}  // namespace

void run_perf_checks(TerrainPreview& preview, TerrainChecker& c) {
    const terrain::QualitySettings flat = terrain::quality_settings(terrain::Quality::flat);
    const godot::String status = preview.status_text();
    if (preview.look_v3d09_option()) {
        // T100: V3D-09's values of 8.2 on the Sun, Environment and nodes, and
        // only V3D-09's node names (no merged node).
        godot::String got;
        const bool lm = light_matches(preview, flat, got);
        const bool values = preview.quality_in_force() == flat && lm;
        std::uint64_t near_nodes = 0;
        std::uint64_t cover_nodes = 0;
        bool names_ok = true;
        if (godot::Node3D* root = preview.near_root(); root != nullptr) {
            for (int64_t i = 0; i < root->get_child_count(); ++i) {
                const godot::String name = root->get_child(static_cast<int32_t>(i))->get_name();
                names_ok = names_ok && name.begins_with("n") && name.substr(1, 1).is_valid_int();
                ++near_nodes;
            }
        }
        if (godot::Node3D* root = preview.cover_root(); root != nullptr) {
            for (int64_t i = 0; i < root->get_child_count(); ++i) {
                const godot::String name = root->get_child(static_cast<int32_t>(i))->get_name();
                names_ok = names_ok && name.begins_with("c") && name.contains("k") && name.contains("l");
                ++cover_nodes;
            }
        }
        // Round 2: --look-v3d09 all builds V3D-09's whole node set (no lazy
        // tiles); --quality flat draws the same pixels (T104, by hand).
        c.check(values && names_ok && !preview.lazy_tiles_on() && status.contains("quality: V3D-09 (--look-v3d09 all)"),
                "T100 --look-v3d09 all: 8.2's flat column (" + got + "), V3D-09's node set (every tile node made): near " + num(near_nodes) +
                    ", cover " + num(cover_nodes));
        return;
    }
    if (!preview.v9_on()) {
        return;
    }
    // T99: the flat level is the default and in force; V3D-09's T86 to T89 of
    // this run hold the far tier, near and cover buffers.
    godot::String got;
    const bool lm = light_matches(preview, flat, got);
    c.check(preview.quality_level() == terrain::Quality::flat && preview.quality_in_force() == flat && lm &&
                status.contains("quality: flat") && preview.veg_shadow_cards() && preview.lazy_tiles_on(),
            "T99 --quality flat by default: 8.2's flat column in force (" + got + "), tile nodes made near their cells; T86 to T89 above are its buffers");
    check_stereo(preview, c);
}

void run_quality_key_check(TerrainPreview& preview, TerrainChecker& c) {
    // T101: key P to vr, every value of 8.2's vr column, cover and near a
    // subset of flat's, the status; then key P back to flat.
    const terrain::QualitySettings vr = terrain::quality_settings(terrain::Quality::vr);
    const bool pressed = preview.cycle_quality();
    godot::String got;
    const bool lm = light_matches(preview, vr, got);
    const bool values = pressed && preview.quality_in_force() == vr && lm && !preview.veg_shadow_cards();
    const bool tiers = preview.near_cells() != nullptr && preview.near_cells()->params().radius == 1536.0 &&
                       preview.cover_radius() == static_cast<double>(vr.cover_radius) && preview.cover_inputs().density_pm == 500;
    std::uint64_t kept = 0;
    std::uint64_t full = 0;
    const bool subset = cover_subset(preview, kept, full);
    const bool status = preview.status_text().contains("quality: vr from the next open");
    c.check(values && tiers && subset && status && kept > 0 && kept < full,
            "T101 key P: vr column in force (" + got + "), near radius 1536, cover " + num(static_cast<std::uint64_t>(vr.cover_radius)) + " m at 500 per mille, cover " + num(kept) + " of " +
                num(full) + " kept, a keyed subset; status 'quality: vr from the next open'");
    preview.cycle_quality();
    godot::String back;
    const bool lm_back = light_matches(preview, terrain::quality_settings(terrain::Quality::flat), back);
    c.check(preview.quality_level() == terrain::Quality::flat &&
                preview.quality_in_force() == terrain::quality_settings(terrain::Quality::flat) && lm_back &&
                preview.status_text().contains("quality: flat"),
            "T101 key P again: flat (" + back + ")");
}

}  // namespace unmapped
