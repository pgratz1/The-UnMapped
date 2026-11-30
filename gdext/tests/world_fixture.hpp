#pragma once

// A generated world read for the by-hand suites of V3D-09 (U117 variety,
// the corruption dump of gate 3): the layers the preview reads, through
// worldgen's public reader, as TerrainPreview::open_world does (no ground
// detail: heights at 16 m, which only the instances' y uses).

#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

#include "terrain/ground.hpp"
#include "terrain/species.hpp"
#include "terrain/terrain_data.hpp"
#include "terrain/vegetation.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/inspect/geography.hpp"

namespace unmapped::terrain::testing {

struct LoadedWorld {
    Layout layout;
    std::vector<std::int16_t> elevation;
    std::vector<std::uint16_t> water_depth;
    std::vector<std::uint8_t> biome, water, river, flow_dir, timber;
    std::vector<std::int16_t> temperature;
    std::vector<std::uint16_t> region;
    std::vector<float> heights;
    std::vector<worldgen::inspect::BiomeRecord> records;
    GroundCells cells;
    std::vector<std::uint16_t> coast;
    std::uint64_t seed = 0;
};

template <class T>
inline void read_layer_into(const worldgen::db::WorldReader& r, const char* name, std::vector<T>& out) {
    auto layer = r.read_layer(name);
    if (!layer.ok()) {
        return;
    }
    if (const std::vector<T>* v = layer.value().grid.template get_if<T>()) {
        out = *v;
    }
}

// The world at `path`, or nullopt (why in *error).
inline std::optional<LoadedWorld> load_world(const std::string& path, std::string* error) {
    auto opened = worldgen::db::WorldReader::open(path);
    if (!opened.ok()) {
        *error = opened.error().message;
        return std::nullopt;
    }
    const worldgen::db::WorldReader& r = opened.value();
    LoadedWorld w;
    read_layer_into(r, "elevation", w.elevation);
    std::string problem;
    std::size_t side = 0;
    while (side * side < w.elevation.size()) {
        ++side;
    }
    const auto layout = layout_for(static_cast<int>(side), static_cast<int>(side), problem);
    if (!layout) {
        *error = problem;
        return std::nullopt;
    }
    w.layout = *layout;
    read_layer_into(r, "water_depth", w.water_depth);
    read_layer_into(r, "biome", w.biome);
    read_layer_into(r, "water", w.water);
    read_layer_into(r, "river", w.river);
    read_layer_into(r, "flow_dir", w.flow_dir);
    read_layer_into(r, "timber", w.timber);
    read_layer_into(r, "temperature", w.temperature);
    read_layer_into(r, "region", w.region);
    auto rows = r.table_rows(worldgen::db::BIOME_TABLE);
    if (rows.ok()) {
        w.records = worldgen::inspect::read_biome_rows(rows.value()).records;
    }
    w.seed = r.seed();
    w.heights = build_heights(w.layout, w.elevation, w.water_depth);
    GroundInputs gi;
    gi.layout = &w.layout;
    gi.elevation = w.elevation;
    gi.biome = w.biome;
    gi.water = w.water;
    gi.river = w.river;
    gi.flow_dir = w.flow_dir;
    gi.temperature = w.temperature;
    gi.records = w.records;
    w.cells = build_ground_cells(gi);
    w.coast = coast_distance(w.layout.n, w.biome, w.records);
    return w;
}

// The vegetation inputs over a loaded world (pointers into it: keep it in place).
inline VegetationInputs veg_inputs(const LoadedWorld& w) {
    VegetationInputs in;
    in.layout = &w.layout;
    in.heights = w.heights;
    in.elevation = w.elevation;
    in.timber = w.timber;
    in.water = w.water;
    in.cells = &w.cells;
    in.seed = w.seed;
    return in;
}

// An environment variable or the fallback, portably (MSVC deprecates std::getenv, C4996).
inline std::string env_or(const char* name, const std::string& fallback) {
#if defined(_MSC_VER)
    char* value = nullptr;
    std::size_t len = 0;
    if (_dupenv_s(&value, &len, name) != 0 || value == nullptr) {
        return fallback;
    }
    std::string out(value);
    std::free(value);
    return out.empty() ? fallback : out;
#else
    const char* v = std::getenv(name);
    return v != nullptr && *v != '\0' ? std::string(v) : fallback;
#endif
}

// The user's home folder (HOME, or USERPROFILE on Windows), or empty.
inline std::string home_dir() {
    std::string h = env_or("HOME", "");
    return h.empty() ? env_or("USERPROFILE", "") : h;
}

}  // namespace unmapped::terrain::testing
