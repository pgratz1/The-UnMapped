// The preview's mouse and pointing (Paul, 2026-11-29): mouse look by
// default, Escape frees the cursor, holding the right button frees it for
// pointing, and a left click then names what is under the pointer in the
// HUD (it stays until the next pick). The ray meets, in order of distance,
// markers (an upright cylinder of 10 m around each), model instances (from
// the deterministic placement: the far tier, and the near tier's instances
// and boulders of the 3 x 3 near cells around the ray's ground hit; no
// physics bodies) and the ground (the height data). Plain geometry in
// pick.hpp.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/display_server.hpp>
#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include "terrain/boulders.hpp"
#include "terrain/detail.hpp"
#include "terrain/ground.hpp"
#include "terrain/markers3d.hpp"
#include "terrain/near_cells.hpp"
#include "terrain/pick.hpp"
#include "terrain/species.hpp"
#include "terrain/terrain_data.hpp"
#include "terrain/terrain_preview.hpp"
#include "terrain/vegetation.hpp"

namespace unmapped {

namespace {

constexpr double PICK_MAX_M = 30000.0;
constexpr double MARKER_RADIUS_M = 10.0;

std::string metres(double v) { return terrain::one_decimal(v) + " m"; }

// What a candidate is.
struct Item {
    int kind = 0;       // vegetation kind 0 to 4, or terrain::ROCK_KIND
    int slot = -1;      // species slot, -1 placeholder
    bool far = false;   // from Terrain3D's far tier
    std::size_t marker = SIZE_MAX;
    // V3D-09: the pick as both tiers draw it.
    int variant = 0;
    bool corrupted = false;
    bool natural = false;
    float X = 0.0f;
    float Z = 0.0f;
    std::uint32_t stand = 0;
};

}  // namespace

bool TerrainPreview::interactive() const {
    return !scripted_ && !vr_active_ && godot::DisplayServer::get_singleton()->get_name() != "headless";
}

void TerrainPreview::set_mouse(terrain::MouseState state) {
    mouse_ = state;
    if (interactive()) {
        godot::Input::get_singleton()->set_mouse_mode(state.captured ? godot::Input::MOUSE_MODE_CAPTURED
                                                                     : godot::Input::MOUSE_MODE_VISIBLE);
    }
}

void TerrainPreview::pick_at_screen(const godot::Vector2& position) {
    if (camera_ == nullptr || !scene_.layout) {
        return;
    }
    const godot::Vector3 o = camera_->project_ray_origin(position);
    const godot::Vector3 d = camera_->project_ray_normal(position);
    terrain::PickRay ray;
    ray.origin = {static_cast<double>(o.x), static_cast<double>(o.y), static_cast<double>(o.z)};
    ray.dir = {static_cast<double>(d.x), static_cast<double>(d.y), static_cast<double>(d.z)};
    pick_line_ = pick_text(ray);
    update_hud();
}

std::string TerrainPreview::pick_text(const terrain::PickRay& ray, unsigned what) const {
    if (!scene_.layout) {
        return "pick: no world";
    }
    const terrain::Layout& layout = *scene_.layout;
    const int n = layout.n;
    const auto ground = [this](double X, double Z) {
        return static_cast<double>(terrain::ground_top(scene_.field, static_cast<float>(X), static_cast<float>(Z)));
    };
    const std::optional<double> tg = terrain::pick_ground(ray, ground, PICK_MAX_M);
    const double limit = tg ? *tg : PICK_MAX_M;
    std::vector<terrain::PickCylinder> cyl;
    std::vector<Item> items;

    if ((what & PICK_MARKERS) != 0 && markers_root_ != nullptr && markers_root_->is_visible()) {
        for (std::size_t i = 0; i < markers_.size(); ++i) {
            const terrain::Marker3D& m = markers_[i];
            cyl.push_back({double(m.X), double(m.Z), double(m.Y) - 1.0, double(std::max(m.top, m.Y + 5.0f)), MARKER_RADIUS_M});
            Item it;
            it.marker = i;
            items.push_back(it);
        }
    }
    if ((what & PICK_MODELS) != 0 && scene_.vegetation && trees_visible_) {
        auto add = [&](const terrain::Instance& in, int kind, bool far) {
            terrain::SpeciesPick pk;
            if (scene_.v9 && kind != 3) {
                terrain::Candidate cand;
                cand.instance = in;
                cand.kind = static_cast<std::uint8_t>(kind);
                pk = v9_pick(cand);
                if (!pk.drawn) {
                    return;
                }
            } else {
                pk.slot = scene_.models_real ? terrain::species_draw_at(kind, in, species_mask()) : -1;
            }
            const int d = pk.slot;
            const float scale = static_cast<float>(in.scale_pm) / 1000.0f;
            double h = 1.0;
            double r = 0.5;
            if (d >= 0) {
                const terrain::SpeciesInfo& sp = terrain::SPECIES[static_cast<std::size_t>(d)];
                h = static_cast<double>(sp.height_m * scale);
                r = sp.kind == 4 ? 0.5 * h : sp.kind == 2 ? 0.5 * h : 0.22 * h;
                if (sp.kind == 4) {
                    h = 1.0;  // snags are fallen trunks
                }
            } else {
                h = double(scale) * (kind == 0 || kind == 1 ? 12.0 : kind == 4 ? 6.0 : 1.5);
                r = kind == 0 || kind == 1 ? 0.22 * h : 0.5 * h;
            }
            cyl.push_back({double(in.x), double(in.z), double(in.y) - 0.5, double(in.y) + h, r});
            Item it;
            it.kind = kind;
            it.slot = d;
            it.far = far;
            it.variant = pk.variant;
            it.corrupted = pk.corrupted;
            it.natural = pk.natural_dead;
            it.X = in.x;
            it.Z = in.z;
            it.stand = in.stand;
            items.push_back(it);
        };
        // A cheap first cut: only instances near the ray's horizontal path.
        const double reach = std::min(limit, PICK_MAX_M);
        const double x0 = ray.origin[0];
        const double z0 = ray.origin[2];
        const double x1 = x0 + ray.dir[0] * reach;
        const double z1 = z0 + ray.dir[2] * reach;
        const double lx = x1 - x0;
        const double lz = z1 - z0;
        const double len2 = std::max(lx * lx + lz * lz, 1e-9);
        auto near_path = [&](double x, double z) {
            const double t = std::clamp(((x - x0) * lx + (z - z0) * lz) / len2, 0.0, 1.0);
            const double dx = x - (x0 + lx * t);
            const double dz = z - (z0 + lz * t);
            return dx * dx + dz * dz <= 30.0 * 30.0;
        };
        for (int kind = 0; kind < terrain::VEGETATION_KINDS; ++kind) {
            for (const terrain::Instance& in : scene_.placement.kinds[static_cast<std::size_t>(kind)]) {
                if (near_path(static_cast<double>(in.x), static_cast<double>(in.z))) {
                    add(in, kind, scene_.tiers);
                }
            }
        }
        if (scene_.tiers && near_ && tg) {
            // The near tier's instances and boulders of the cells around the ground hit.
            const double hx = ray.origin[0] + ray.dir[0] * *tg;
            const double hz = ray.origin[2] + ray.dir[2] * *tg;
            const int m = near_->grid().m;
            const double cell = near_->grid().boxes.empty() ? 256.0 : near_->grid().boxes[0].x1 - near_->grid().boxes[0].x0;
            const int ci = static_cast<int>(std::floor((hx + 8.0 * n) / cell));
            const int cj = static_cast<int>(std::floor((hz + 8.0 * n) / cell));
            for (int j = std::max(cj - 1, 0); j <= std::min(cj + 1, m - 1); ++j) {
                for (int i = std::max(ci - 1, 0); i <= std::min(ci + 1, m - 1); ++i) {
                    const auto near = terrain::near_instances(veg_inputs_, i, j, scene_.far_threshold);
                    for (std::size_t kind = 0; kind < near.size(); ++kind) {
                        for (const terrain::Instance& in : near[kind]) {
                            add(in, static_cast<int>(kind), false);
                        }
                    }
                    if (boulders_on_) {
                        const auto rocks = terrain::near_boulders(boulder_inputs_, i, j);
                        for (const auto& shape : rocks) {
                            for (const terrain::Boulder& b : shape) {
                                cyl.push_back({double(b.x), double(b.z), double(b.y) - 0.5 * double(b.d), double(b.y) + 0.6 * double(b.d), 0.5 * double(b.d)});
                                Item it;
                                it.kind = terrain::ROCK_KIND;
                                it.slot = scene_.models_real ? terrain::species_draw(terrain::ROCK_KIND, b.ground, b.hash, species_mask()) : -1;
                                items.push_back(it);
                            }
                        }
                    }
                }
            }
        }
    }
    const std::optional<terrain::PickHit> hit = terrain::pick_first(ray, cyl, limit);
    const auto cam = std::array<double, 3>{ray.origin[0], ray.origin[1], ray.origin[2]};
    if (hit) {
        const Item& it = items[hit->index];
        const terrain::PickCylinder& c = cyl[hit->index];
        const double dist = std::hypot(c.x - cam[0], c.y0 - cam[1], c.z - cam[2]);
        if (it.marker != SIZE_MAX) {
            return "pick: marker, " + markers_[it.marker].rec.text;
        }
        std::string text = "pick: ";
        if (it.kind == terrain::ROCK_KIND) {
            text += "rock";
        } else {
            text += terrain::VEGETATION_KINDS_INFO[static_cast<std::size_t>(it.kind)].name;
        }
        if (it.slot >= 0 && scene_.v9 && it.kind != terrain::ROCK_KIND) {
            // V3D-09 9: species, variant, asset, author, licence, corruption.
            const terrain::SpeciesInfo& sp = terrain::SPECIES[static_cast<std::size_t>(it.slot)];
            terrain::ModelInfo info;
            info.slot = it.slot;
            info.variant = it.variant;
            const VariantModel* vm = models_.variant(it.slot, it.variant);
            info.asset = vm != nullptr ? &models_.manifest.assets[vm->asset] : nullptr;
            info.X = it.X;
            info.Z = it.Z;
            info.corrupted = it.corrupted;
            if (scene_.corruption) {
                terrain::Instance probe;
                probe.x = it.X;
                probe.z = it.Z;
                const std::array<int, 2> cell = terrain::instance_cell(layout, probe);
                const std::size_t ci = static_cast<std::size_t>(cell[1]) * static_cast<std::size_t>(n) + static_cast<std::size_t>(cell[0]);
                info.c_eff = terrain::corruption_c_eff(scene_.corruption_grid.c[ci], it.stand);
                const std::int32_t src = scene_.corruption_grid.nearest[ci];
                info.source = src >= 0 ? &scene_.corruption_load.sources[static_cast<std::size_t>(src)] : nullptr;
            }
            text += ", " + terrain::model_info_text(info, layout) + "; slot " + std::to_string(it.slot);
            if (it.far) {
                text += dist < static_cast<double>(sp.near[1].end) ? ", model (near tier)" : ", far tier: impostor";
            } else {
                int lod = sp.lods - 1;
                for (int l = 0; l < sp.lods; ++l) {
                    if (dist < static_cast<double>(terrain::lod_switch(it.slot, l)[1])) {
                        lod = l;
                        break;
                    }
                }
                text += ", near tier: LOD " + std::to_string(lod);
            }
        } else if (it.slot >= 0) {
            const terrain::SpeciesInfo& sp = terrain::SPECIES[static_cast<std::size_t>(it.slot)];
            text += ", " + std::string(sp.name) + " (slot " + std::to_string(it.slot) + ")";
            if (const terrain::ModelAsset* a = models_.manifest.slot_asset(it.slot); a != nullptr) {
                text += ", asset " + a->name + " (" + a->source + ")";
            }
            // The LOD by nominal distance (each instance's own switch is
            // within +-20 % of it).
            if (it.far) {
                text += dist < static_cast<double>(sp.near[1].end) ? ", far tier: model (LOD 1)" : ", far tier: impostor";
            } else {
                int lod = sp.lods - 1;
                for (int l = 0; l < sp.lods; ++l) {
                    if (dist < static_cast<double>(terrain::lod_switch(it.slot, l)[1])) {
                        lod = l;
                        break;
                    }
                }
                text += ", near tier: LOD " + std::to_string(lod);
            }
        } else {
            text += ", placeholder model";
        }
        return text + ", " + metres(dist) + " away";
    }
    if ((what & PICK_GROUND) == 0 || !tg) {
        return "pick: nothing (sky)";
    }
    // The ground.
    const double X = ray.origin[0] + ray.dir[0] * *tg;
    const double Z = ray.origin[2] + ray.dir[2] * *tg;
    const terrain::CellHit cellhit = terrain::world_to_cell(layout, static_cast<float>(X), static_cast<float>(Z));
    if (!cellhit.inside) {
        return "pick: ground outside the map";
    }
    const std::size_t c = static_cast<std::size_t>(cellhit.y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(cellhit.x);
    std::string text = "pick: ground, cell (" + std::to_string(cellhit.x) + ", " + std::to_string(cellhit.y) + ")";
    if (!scene_.ground.type.empty()) {
        text += ", " + std::string(terrain::ground_type_word(scene_.ground.type[c]));
    }
    const WorldFile* world = world_.ptr();
    if (world != nullptr && !scene_.biome.empty()) {
        const worldgen::inspect::BiomeRecord* record = world->find_biome(scene_.biome[c]);
        if (record != nullptr) {
            text += ", " + record->name;
        }
    }
    if (world != nullptr && !scene_.region.empty()) {
        const godot::String region = world->get_region_name(scene_.region[c]);
        if (!region.is_empty()) {
            text += ", " + std::string(region.utf8().get_data());
        }
    }
    const double h = ground(X, Z);
    const double e = static_cast<double>(scene_.field.layout.spacing);
    const double gx = (ground(X + e, Z) - ground(X - e, Z)) / (2.0 * e);
    const double gz = (ground(X, Z + e) - ground(X, Z - e)) / (2.0 * e);
    text += ", height " + metres(h) + ", slope " + std::to_string(static_cast<int>(std::lround(100.0 * std::hypot(gx, gz)))) + " %";
    if (scene_.plan) {
        const terrain::DetailPlan& p = *scene_.plan;
        if (!p.factors.rough.empty()) {
            text += ", roughness " + std::to_string(p.factors.rough[c]) + " per mille";
        }
        const auto xm = static_cast<std::int64_t>(std::floor(X - static_cast<double>(layout.origin)));
        const auto zm = static_cast<std::int64_t>(std::floor(Z - static_cast<double>(layout.origin)));
        const std::int32_t calm = 1000 - terrain::pad_noise_factor(p, std::max<std::int64_t>(0, xm), std::max<std::int64_t>(0, zm));
        text += calm > 0 ? ", on a pad (calm " + std::to_string(calm) + " per mille)" : ", not on a pad";
    }
    return text;
}

}  // namespace unmapped
