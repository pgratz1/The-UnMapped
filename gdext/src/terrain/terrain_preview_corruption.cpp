// Corrupted woods in the preview (spec V3D-09 7, 9): the sources at the
// shown year read through worldgen's history API (corruption.hpp, plain
// C++), the grid, the ground colour map's multiply, key X and the status
// line. Trees, shrubs and cover read the grid through SpeciesWorld and
// CoverV9.

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "terrain/corruption.hpp"
#include "terrain/terrain_preview.hpp"

namespace unmapped {

namespace {

std::uint64_t now_usec() { return godot::Time::get_singleton()->get_ticks_usec(); }

}  // namespace

void TerrainPreview::corruption_open() {
    // After markers_load: no history (or --no-markers) means no corruption.
    scene_.corruption = false;
    scene_.corruption_load = terrain::CorruptionLoad{};
    scene_.corruption_grid = terrain::CorruptionGrid{};
    scene_.grid_usec = 0;
    fairy_ = terrain::FairyFacts{};
    // V3D-14 6.1: the fairy stand-in's facts come from the same load.
    const bool want_fairy = moods_wanted() && (moods_off_opt_ & (1u << terrain::mi(terrain::Mood::fairy_standin))) == 0;
    if (no_markers_ || !scene_.layout) {
        return;
    }
    const worldgen::db::WorldReader* reader = world_.is_valid() ? world_->reader() : nullptr;
    if (!look9_.corruption || !corruption_opt_) {
        if (want_fairy && reader != nullptr) {
            fairy_ = terrain::load_fairy_facts(*reader, opt_year_);
        }
        return;
    }
    if (reader == nullptr) {
        return;
    }
    scene_.corruption_load = terrain::load_corruption(*reader, opt_year_, false, want_fairy ? &fairy_ : nullptr);
    if (scene_.corruption_load.status != terrain::MarkerStatus::loaded) {
        return;
    }
    const std::uint64_t t0 = now_usec();
    scene_.corruption_grid = terrain::corruption_grid(scene_.layout->n, scene_.corruption_load.sources, scene_.region);
    scene_.grid_usec = now_usec() - t0;
    scene_.corruption = true;
}

void TerrainPreview::corruption_colours() {
    // 7.4 row 7 on the colour image Terrain3D imports: each land pixel
    // (coarse cell not water and not painted by a river) multiplied by its
    // coarse cell's factor; with ground detail every fine pixel takes the
    // factor of the coarse cell it lies in.
    if (!scene_.corruption || colour_image_.is_null() || scene_.ground.type.empty()) {
        return;
    }
    const terrain::Layout& layout = *scene_.layout;
    const int n = layout.n;
    const int v = colour_image_->get_width();
    if (colour_image_->get_format() != godot::Image::FORMAT_RGBA8 || colour_image_->get_height() != v || v < n) {
        return;
    }
    const int f = v / n;  // fine vertices per coarse cell (fine_layout: v = n f, same origin)
    godot::PackedByteArray data = colour_image_->get_data();
    std::uint8_t* p = data.ptrw();
    const auto& c = scene_.corruption_grid.c;
    for (int y = 0; y < v; ++y) {
        const int cy = std::clamp((y + f / 2) / f, 0, n - 1);
        for (int x = 0; x < v; ++x) {
            const int cx = std::clamp((x + f / 2) / f, 0, n - 1);
            const std::size_t ci = static_cast<std::size_t>(cy) * static_cast<std::size_t>(n) + static_cast<std::size_t>(cx);
            const int cc = c[ci];
            if (cc == 0) {
                continue;
            }
            const std::uint8_t type = scene_.ground.type[ci];
            if (type == static_cast<std::uint8_t>(terrain::GroundType::water) ||
                (!scene_.ground.painted.empty() && scene_.ground.painted[ci] != 0)) {
                continue;
            }
            const std::array<int, 3> k = terrain::corruption_colour_factor(cc);
            std::uint8_t* px = p + 4 * (static_cast<std::size_t>(y) * static_cast<std::size_t>(v) + static_cast<std::size_t>(x));
            for (std::size_t ch = 0; ch < 3; ++ch) {
                px[ch] = static_cast<std::uint8_t>((static_cast<int>(px[ch]) * k[ch] + 500) / 1000);
            }
        }
    }
    colour_corrupted_ = godot::Image::create_from_data(v, v, false, godot::Image::FORMAT_RGBA8, data);
}

std::string TerrainPreview::corruption_status() const {
    if (!look9_.corruption || !corruption_opt_) {
        return terrain::CORRUPTION_OFF_STATUS;
    }
    if (!scene_.corruption) {
        return terrain::CORRUPTION_NONE_STATUS;
    }
    return terrain::corruption_status_line(scene_.corruption_load.sources, scene_.corruption_load.year, scene_.corruption_grid);
}

bool TerrainPreview::toggle_corruption() {
    // Key X: the near sets, the far tier, the cover and the colour map are
    // rebuilt by reopening the world; the camera is kept.
    if (!scene_.layout || current_path_.is_empty() || !look9_.corruption) {
        return false;
    }
    const terrain::FlyState keep = fly_;
    const terrain::FlyState keep_start = start_;
    corruption_opt_ = !corruption_opt_;
    const godot::String path = current_path_;
    if (!open_world(path)) {
        return false;
    }
    fly_ = keep;
    start_ = keep_start;
    apply_camera();
    return true;
}

}  // namespace unmapped
