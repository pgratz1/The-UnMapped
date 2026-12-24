// V3D-16 part 9 (spec docs/specs/v3d-16-frame-cost.md 6.9): the LOD study,
// an engineer's measuring aid. With UNMAPPED_LOD_STUDY=<out.tsv> a
// --screenshot run takes no screenshot: once the view has settled, each
// tree, dead tree and shrub model with an impostor cell stands alone in
// front of the camera, at the camera's height less 1.7 m, at each of its
// four switch distances (lod_study.hpp, study_stops) and from four sides
// (the camera turns, so the sun's side changes as it does on a walk round
// the tree). Per view: the view without the model, then LOD 0, LOD 1 and,
// at the impostor's switch, the card, each forced by the two global scales
// (study_scales) and drawn by the near tier's own meshes and materials with
// the near tier's shadow casting (LOD 0 casts; LOD 1 only where the near
// tier's LOD 1 would; the card as the class impostors; with --veg-shadows on
// LOD 1 stands in its class card's shadow, as in the near tier). The measure
// and the table are plain C++ (study_measure, study_line).
//   UNMAPPED_LOD_STUDY_MODELS=<prefix>[,<prefix>...]  only these assets
//   UNMAPPED_LOD_STUDY_EYE=<m>  the camera's height above the model's foot
//       (default 1.7; 22 is a view from a hill or from the air)
//   UNMAPPED_LOD_STUDY_SHOTS=<dir>  saves the first side's pictures, cut to
//       LOD 0's box, of the assets of UNMAPPED_LOD_STUDY_SHOT_MODELS
// Run it high above the ground with everything but the sky hidden (README).

#include <algorithm>
#include <cmath>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/multi_mesh.hpp>
#include <godot_cpp/classes/multi_mesh_instance3d.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/viewport_texture.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "terrain/lod_study.hpp"
#include "terrain/terrain_preview.hpp"

namespace unmapped {

namespace {

constexpr int STUDY_HEADINGS = 4;
constexpr int STUDY_FIRST_HEADING_DEG = 30;  // off the cards' axes, as most instances stand
constexpr int STUDY_WAIT_FRAMES = 4;
constexpr float STUDY_EYE_M = 1.7f;

godot::String to_godot(const std::string& text) { return godot::String::utf8(text.c_str(), static_cast<int64_t>(text.size())); }

std::string to_utf8(const godot::String& text) {
    const godot::CharString utf8 = text.utf8();
    return {utf8.get_data(), static_cast<std::size_t>(utf8.length())};
}

bool has_prefix(const godot::PackedStringArray& list, const std::string& name) {
    for (int64_t i = 0; i < list.size(); ++i) {
        if (name.rfind(to_utf8(list[i]), 0) == 0) {
            return true;
        }
    }
    return false;
}

}  // namespace

struct TerrainPreview::LodStudyState {
    std::string out_path;
    godot::String shot_dir;
    godot::PackedStringArray shot_models;
    std::vector<std::size_t> variants;  // indices into models_.variants
    std::array<godot::MultiMeshInstance3D*, terrain::STUDY_STATES> nodes{};
    std::array<godot::Ref<godot::MultiMesh>, terrain::STUDY_STATES> meshes;
    godot::MultiMeshInstance3D* shadow_node = nullptr;  // LOD 1's class shadow card (--veg-shadows on)
    godot::Ref<godot::MultiMesh> shadow_mesh;
    terrain::FlyState base;
    float eye_m = STUDY_EYE_M;
    std::size_t vi = 0;
    int heading = 0;
    int stop = 0;
    int state = -1;  // -1: the view without the model
    int wait = 0;
    int w = 0, h = 0;
    std::vector<std::uint8_t> reference;
    terrain::StudyRect rect, box0;
    std::string table;
    std::uint64_t rows = 0;
};

bool TerrainPreview::lod_study_begin() {
    const godot::String out = godot::OS::get_singleton()->get_environment("UNMAPPED_LOD_STUDY");
    if (out.is_empty()) {
        return false;
    }
    auto s = std::make_shared<LodStudyState>();
    s->out_path = to_utf8(out);
    s->shot_dir = godot::OS::get_singleton()->get_environment("UNMAPPED_LOD_STUDY_SHOTS");
    s->shot_models = godot::OS::get_singleton()->get_environment("UNMAPPED_LOD_STUDY_SHOT_MODELS").split(",", false);
    const godot::PackedStringArray only = godot::OS::get_singleton()->get_environment("UNMAPPED_LOD_STUDY_MODELS").split(",", false);
    for (std::size_t i = 0; i < models_.variants.size(); ++i) {
        const VariantModel& vm = models_.variants[i];
        if (vm.lods.size() < 2 || vm.cls < 0 || vm.cell < 0 || vm.slot < 0 || models_.classes[static_cast<std::size_t>(vm.cls)].near_mesh.is_null()) {
            continue;
        }
        const int kind = terrain::SPECIES[static_cast<std::size_t>(vm.slot)].kind;
        if (kind != 0 && kind != 1 && kind != 2 && kind != terrain::DEAD_KIND) {
            continue;
        }
        if (!only.is_empty() && !has_prefix(only, models_.manifest.assets[vm.asset].name)) {
            continue;
        }
        s->variants.push_back(i);
    }
    if (s->variants.empty()) {
        godot::UtilityFunctions::printerr("TerrainPreview: lod study: no model to measure");
        get_tree()->quit(1);
        return true;
    }
    for (int k = 0; k < terrain::STUDY_STATES; ++k) {
        const auto i = static_cast<std::size_t>(k);
        s->meshes[i].instantiate();
        s->meshes[i]->set_transform_format(godot::MultiMesh::TRANSFORM_3D);
        s->meshes[i]->set_use_colors(true);
        s->nodes[i] = memnew(godot::MultiMeshInstance3D);
        s->nodes[i]->set_name(godot::String("lod_study_") + godot::String::num_int64(k));
        s->nodes[i]->set_visible(false);
        add_child(s->nodes[i]);
    }
    s->shadow_mesh.instantiate();
    s->shadow_mesh->set_transform_format(godot::MultiMesh::TRANSFORM_3D);
    s->shadow_mesh->set_use_colors(true);
    s->shadow_node = memnew(godot::MultiMeshInstance3D);
    s->shadow_node->set_name("lod_study_shadow");
    s->shadow_node->set_visible(false);
    s->shadow_node->set_cast_shadows_setting(godot::GeometryInstance3D::SHADOW_CASTING_SETTING_SHADOWS_ONLY);
    add_child(s->shadow_node);
    s->base = fly_;
    const godot::String eye = godot::OS::get_singleton()->get_environment("UNMAPPED_LOD_STUDY_EYE");
    if (eye.is_valid_float()) {
        s->eye_m = std::clamp(static_cast<float>(eye.to_float()), -100.0f, 500.0f);
    }
    s->table = terrain::study_header();
    lod_study_ = s;
    godot::UtilityFunctions::print("TerrainPreview: lod study: ", static_cast<int64_t>(s->variants.size()), " models, ", STUDY_HEADINGS,
                                   " sides, 4 distances");
    lod_study_pose();
    godot::RenderingServer::get_singleton()->connect("frame_post_draw", callable_mp(this, &TerrainPreview::lod_study_frame));
    return true;
}

// Sets the view, the model's place and the state for the study's position.
void TerrainPreview::lod_study_pose() {
    LodStudyState& s = *lod_study_;
    const VariantModel& vm = models_.variants[s.variants[s.vi]];
    const ImpostorClass& ic = models_.classes[static_cast<std::size_t>(vm.cls)];
    const terrain::StudyStop stop = terrain::study_stops(vm.slot)[static_cast<std::size_t>(s.stop)];
    const float height = vm.lods[0]->get_aabb().get_end().y;
    const float hd = static_cast<float>(STUDY_FIRST_HEADING_DEG + 90 * s.heading);
    const float hr = hd * 0.0174532925f;
    fly_ = s.base;
    fly_.heading_deg = hd;
    fly_.pitch_deg = std::clamp(std::atan2(0.6f * height - s.eye_m, stop.distance_m) * 57.29578f, -60.0f, 60.0f);
    apply_camera();
    const float x = s.base.x + std::sin(hr) * stop.distance_m;
    const float y = s.base.y - s.eye_m;
    const float z = s.base.z - std::cos(hr) * stop.distance_m;
    const bool shadows = veg_shadows_on();
    for (int k = 0; k < terrain::STUDY_STATES; ++k) {
        const auto i = static_cast<std::size_t>(k);
        const bool show = k == s.state;
        s.nodes[i]->set_visible(show);
        if (!show) {
            continue;
        }
        godot::PackedFloat32Array b;
        b.resize(16);
        const float f[16] = {1.0f, 0.0f, 0.0f, x, 0.0f, 1.0f, 0.0f, y, 0.0f, 0.0f, 1.0f, z, vm.tint[0], vm.tint[1], vm.tint[2],
                             k == 2 ? static_cast<float>(vm.cell) / 31.0f : 1.0f};
        std::copy(f, f + 16, b.ptrw());
        s.meshes[i]->set_instance_count(0);
        s.meshes[i]->set_mesh(k == 2 ? ic.near_mesh : vm.lods[i]);
        s.meshes[i]->set_instance_count(1);
        s.meshes[i]->set_custom_aabb(godot::AABB(godot::Vector3(x - 60.0f, y - 10.0f, z - 60.0f), godot::Vector3(120.0f, 120.0f, 120.0f)));
        s.meshes[i]->set_buffer(b);
        s.nodes[i]->set_multimesh(s.meshes[i]);
        // The near tier's casting: LOD 0 of every model; LOD 1 never (its
        // shadow is the class card's with --veg-shadows on, not drawn here);
        // the class cards of trees, dead trees and snags.
        const bool cast = shadows && (k == 0 || (k == 2 && vm.cls < 4));
        s.nodes[i]->set_cast_shadows_setting(cast ? godot::GeometryInstance3D::SHADOW_CASTING_SETTING_ON
                                                  : godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
    }
    // --veg-shadows on: LOD 1's shadow is its class card's (the near tier's n<q>h<class>).
    const bool card_shadow = s.state == 1 && shadows && veg_cards_ && vm.cls < 4 && ic.shadow_mesh.is_valid();
    s.shadow_node->set_visible(card_shadow);
    if (card_shadow) {
        godot::PackedFloat32Array b;
        b.resize(16);
        const float f[16] = {1.0f, 0.0f, 0.0f, x, 0.0f, 1.0f, 0.0f, y, 0.0f, 0.0f, 1.0f, z, vm.tint[0], vm.tint[1], vm.tint[2],
                             static_cast<float>(vm.cell) / 31.0f};
        std::copy(f, f + 16, b.ptrw());
        s.shadow_mesh->set_instance_count(0);
        s.shadow_mesh->set_mesh(ic.shadow_mesh);
        s.shadow_mesh->set_instance_count(1);
        s.shadow_mesh->set_custom_aabb(godot::AABB(godot::Vector3(x - 60.0f, y - 10.0f, z - 60.0f), godot::Vector3(120.0f, 120.0f, 120.0f)));
        s.shadow_mesh->set_buffer(b);
        s.shadow_node->set_multimesh(s.shadow_mesh);
    }
    const terrain::StudyScales sc = terrain::study_scales(std::max(s.state, 0), stop.distance_m, ic.near_switch[0]);
    godot::RenderingServer::get_singleton()->global_shader_parameter_set(LOD_SCALE_GLOBAL, sc.lod);
    godot::RenderingServer::get_singleton()->global_shader_parameter_set(IMPOSTOR_SCALE_GLOBAL, sc.impostor);
    s.wait = STUDY_WAIT_FRAMES;
}

void TerrainPreview::lod_study_frame() {
    LodStudyState& s = *lod_study_;
    if (--s.wait > 0) {
        return;
    }
    // The left eye of the stereo proxy, or the flat picture.
    godot::Ref<godot::Image> image;
    if (stereo_.is_valid()) {
        godot::RenderingServer* rs = godot::RenderingServer::get_singleton();
        image = rs->texture_2d_layer_get(rs->viewport_get_texture(get_viewport()->get_viewport_rid()), 0);
    } else {
        image = get_viewport()->get_texture()->get_image();
    }
    const auto fail = [this](const godot::String& why) {
        godot::UtilityFunctions::printerr("TerrainPreview: lod study: ", why);
        godot::RenderingServer::get_singleton()->disconnect("frame_post_draw", callable_mp(this, &TerrainPreview::lod_study_frame));
        get_tree()->quit(1);
    };
    if (image.is_null()) {
        fail("no picture");
        return;
    }
    image->convert(godot::Image::FORMAT_RGBA8);
    const godot::PackedByteArray bytes = image->get_data();
    const std::span<const std::uint8_t> px(bytes.ptr(), static_cast<std::size_t>(bytes.size()));
    const VariantModel& vm = models_.variants[s.variants[s.vi]];
    const std::string& name = models_.manifest.assets[vm.asset].name;
    const terrain::StudyStop stop = terrain::study_stops(vm.slot)[static_cast<std::size_t>(s.stop)];
    if (s.state < 0) {
        s.w = image->get_width();
        s.h = image->get_height();
        s.reference.assign(px.begin(), px.end());
    } else {
        if (s.state == 0) {
            s.box0 = terrain::study_measure(s.reference, px, s.w, s.h, nullptr).box;
            s.rect = terrain::study_crown_rect(s.box0, terrain::STUDY_CROWN_PER_MILLE);
        }
        terrain::StudyRow row;
        row.asset = name;
        row.slot = vm.slot;
        row.variant = vm.variant;
        row.heading_deg = STUDY_FIRST_HEADING_DEG + 90 * s.heading;
        row.stop = stop;
        row.state = s.state;
        row.rect = s.rect;
        row.m = terrain::study_measure(s.reference, px, s.w, s.h, &s.rect);
        s.table += terrain::study_line(row);
        ++s.rows;
        if (s.heading == 0 && !s.shot_dir.is_empty() && has_prefix(s.shot_models, name) && !s.box0.empty()) {
            const int padx = (s.box0.x1 - s.box0.x0) / 8 + 8;
            const int pady = (s.box0.y1 - s.box0.y0) / 8 + 8;
            const int x0 = std::max(0, s.box0.x0 - padx);
            const int y0 = std::max(0, s.box0.y0 - pady);
            const int x1 = std::min(s.w - 1, s.box0.x1 + padx);
            const int y1 = std::min(s.h - 1, s.box0.y1 + pady);
            const godot::Ref<godot::Image> cut = image->get_region(godot::Rect2i(x0, y0, x1 - x0 + 1, y1 - y0 + 1));
            const godot::String path = s.shot_dir.path_join(to_godot(name) + "-" + (stop.far ? "far" : "near") + "-" + (stop.lean ? "lean" : "vr") +
                                                           "-" + godot::String::num_int64(s.state) + ".png");
            if (cut.is_null() || cut->save_png(path) != godot::OK) {
                fail(godot::String("cannot save ") + path);
                return;
            }
        }
    }
    // Next: the states of this view, then the distances, the sides, the models.
    const int last_state = stop.far ? 2 : 1;
    if (++s.state > last_state) {
        s.state = -1;
        if (++s.stop >= 4) {
            s.stop = 0;
            if (++s.heading >= STUDY_HEADINGS) {
                s.heading = 0;
                ++s.vi;
            }
        }
    }
    if (s.vi >= s.variants.size()) {
        godot::RenderingServer::get_singleton()->disconnect("frame_post_draw", callable_mp(this, &TerrainPreview::lod_study_frame));
        std::ofstream file(s.out_path, std::ios::binary | std::ios::trunc);
        file << s.table;
        file.close();
        if (!file) {
            godot::UtilityFunctions::printerr("TerrainPreview: lod study: cannot write ", to_godot(s.out_path));
            get_tree()->quit(1);
            return;
        }
        godot::UtilityFunctions::print("TerrainPreview: lod study: ", static_cast<int64_t>(s.rows), " rows written to ", to_godot(s.out_path));
        get_tree()->quit(0);
        return;
    }
    lod_study_pose();
}

}  // namespace unmapped
