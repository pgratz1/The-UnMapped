// P6-07a 10: RockIndex.

#include "worldgen/inspect/rock_index.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <new>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "worldgen/core/error.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/rock.hpp"

namespace worldgen::inspect {

namespace {

// A layer of the world, or nullopt when absent; another error is returned
// through err.
std::optional<db::LayerGrid> optional_layer(const db::WorldReader& world, std::string_view name,
                                            std::optional<db::Error>& err) {
    db::Result<db::Layer> l = world.read_layer(name);
    if (!l.ok()) {
        if (l.code() != db::ErrorCode::layer_not_found) {
            err = l.error();
        }
        return std::nullopt;
    }
    return std::move(l.value().grid);
}

}  // namespace

db::Result<RockIndex> RockIndex::load(const db::WorldReader& world) {
    try {
        db::Result<std::vector<db::RockDistrictTableRow>> table = db::read_rock_district_rows(world);
        if (!table.ok()) {
            return table.error();
        }
        const std::vector<db::RockDistrictTableRow>& rows = table.value();
        const std::vector<std::string> stages = world.stages();
        derive::RockCheckWorld w;
        w.seed = world.seed();
        w.n = static_cast<std::int64_t>(world.map_size());
        w.rock_ran = std::find(stages.begin(), stages.end(), "rock") != stages.end();
        if (w.rock_ran) {
            w.meta = derive::rock_tuning_from_meta([&world](const std::string& key) { return world.meta(key); });
            if (w.meta.bad_key) {
                return db::Error{db::ErrorCode::meta_value_invalid,
                                 "world file has no valid meta key '" + *w.meta.bad_key + "' (stage rock)"};
            }
            if (const std::optional<std::string> bad = derive::rock_shares_problem(w.meta.tuning)) {
                return db::Error{db::ErrorCode::meta_value_invalid,
                                 "world file's rock tuning fails rock_shares: " + *bad};
            }
        }
        std::optional<db::Error> err;
        const std::optional<db::LayerGrid> layer = optional_layer(world, "rock_district", err);
        std::optional<db::LayerGrid> elevation, water, ore;
        if (!err && w.rock_ran) {
            elevation = optional_layer(world, "elevation", err);
        }
        if (!err && w.rock_ran) {
            water = optional_layer(world, "water", err);
        }
        if (!err && w.rock_ran) {
            ore = optional_layer(world, "ore", err);
        }
        if (err) {
            return *err;
        }
        w.layer = layer ? &*layer : nullptr;
        w.elevation = elevation ? &*elevation : nullptr;
        w.water = water ? &*water : nullptr;
        w.ore = ore ? &*ore : nullptr;
        if (const std::optional<std::string> bad = derive::rock_tables_problem(rows, w)) {
            return db::Error{db::ErrorCode::corrupt_layer, *bad};
        }
        RockIndex ix;
        ix.has_rock_ = w.rock_ran;
        ix.n_ = static_cast<std::int32_t>(w.n);
        if (!w.rock_ran) {
            return ix;
        }
        ix.lattice_ = static_cast<std::int32_t>(w.meta.lattice);
        ix.tuning_ = w.meta.tuning;
        ix.speckle_cells_ = w.meta.speckle_cells;
        ix.floor_applied_ = w.meta.floor_applied;
        ix.rows_.reserve(rows.size());
        for (const db::RockDistrictTableRow& r : rows) {
            ix.rows_.push_back(RockDistrict{r.id, static_cast<std::int32_t>(r.site_x), static_cast<std::int32_t>(r.site_y),
                                            r.cells, r.land_cells, r.rock_cells, static_cast<int>(r.character),
                                            static_cast<int>(r.rock_type), static_cast<int>(r.density),
                                            static_cast<int>(r.joint)});
        }
        ix.layer_ = *layer->get_if<std::uint16_t>();
        return ix;
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while reading the rock districts"};
    }
}

RockIndex RockIndex::from_rows(std::vector<RockDistrict> rows, std::vector<std::uint16_t> layer, std::int32_t n) {
    RockIndex ix;
    std::stable_sort(rows.begin(), rows.end(), [](const RockDistrict& a, const RockDistrict& b) { return a.id < b.id; });
    ix.rows_ = std::move(rows);
    ix.layer_ = std::move(layer);
    ix.n_ = n;
    ix.lattice_ = static_cast<std::int32_t>(derive::rock_lattice(n));
    ix.has_rock_ = true;
    return ix;
}

const RockDistrict* RockIndex::row(std::int64_t id) const noexcept {
    // Rows are 1 .. L^2 in a checked world; a seam index may have gaps.
    const auto it = std::lower_bound(rows_.begin(), rows_.end(), id,
                                     [](const RockDistrict& r, std::int64_t v) { return r.id < v; });
    return it != rows_.end() && it->id == id ? &*it : nullptr;
}

const RockDistrict* RockIndex::at_cell(std::int32_t x, std::int32_t y) const noexcept {
    if (!has_rock_ || x < 0 || y < 0 || x >= n_ || y >= n_) {
        return nullptr;
    }
    const std::size_t at = static_cast<std::size_t>(y) * static_cast<std::size_t>(n_) + static_cast<std::size_t>(x);
    return at < layer_.size() ? row(layer_[at]) : nullptr;
}

std::string_view rock_character_word(int character) noexcept {
    return character >= 0 && character < derive::ROCK_CHARACTER_COUNT
               ? derive::rock_character_names()[static_cast<std::size_t>(character)]
               : std::string_view{};
}

std::string_view rock_type_word(int rock_type) noexcept {
    return rock_type >= 0 && rock_type < derive::ROCK_TYPE_COUNT
               ? derive::rock_type_names()[static_cast<std::size_t>(rock_type)]
               : std::string_view{};
}

std::string rock_district_text(const RockDistrict& d) {
    return "district " + db::format_i64(d.id) + ": " + std::string(rock_character_word(d.character)) + ", " +
           std::string(rock_type_word(d.rock_type)) + ", density " + db::format_i64(d.density) + ", joints " +
           db::format_i64(d.joint) + " deg";
}

// --- 14.2: the composites rock and rock_type -----------------------------------------

namespace {

constexpr std::array<Rgb, derive::ROCK_CHARACTER_COUNT> CHARACTER_COLOURS = {{
    {200, 190, 170}, {150, 120, 90}, {170, 60, 50}, {220, 210, 110}, {70, 90, 170}, {125, 125, 125}}};
constexpr std::array<Rgb, derive::ROCK_TYPE_COUNT> TYPE_COLOURS = {{
    {210, 140, 150}, {50, 50, 60}, {180, 150, 60}, {235, 235, 215}}};

std::uint8_t tint(std::uint8_t c, std::uint8_t t, std::uint32_t a) noexcept {
    return static_cast<std::uint8_t>((std::uint32_t{c} * (16U - a) + std::uint32_t{t} * a + 8U) / 16U);
}

}  // namespace

Rgb rock_character_colour(int character) noexcept {
    return character >= 0 && character < derive::ROCK_CHARACTER_COUNT
               ? CHARACTER_COLOURS[static_cast<std::size_t>(character)]
               : Rgb{};
}

Rgb rock_type_colour(int rock_type) noexcept {
    return rock_type >= 0 && rock_type < derive::ROCK_TYPE_COUNT ? TYPE_COLOURS[static_cast<std::size_t>(rock_type)]
                                                                 : Rgb{};
}

std::optional<std::string> rock_composite_problem(const db::LayerGrid& elevation, const db::LayerGrid* water,
                                                  const db::LayerGrid* river, const db::LayerGrid* flow_dir,
                                                  const RockIndex& rock) {
    if (std::optional<std::string> p = composite_map_problem(elevation, water, river, flow_dir)) {
        return p;
    }
    if (water == nullptr || water->get_if<std::uint8_t>() == nullptr) {
        return std::string("the rock composites need the u8 layer water");
    }
    if (!rock.has_rock() || rock.map_size() < 1 || std::uint32_t(rock.map_size()) != elevation.width ||
        std::uint32_t(rock.map_size()) != elevation.height ||
        rock.layer().size() != std::size_t{elevation.width} * std::size_t{elevation.height}) {
        return std::string("the world has no rock districts of this map size");
    }
    return std::nullopt;
}

std::vector<std::uint8_t> render_rock_composite(const db::LayerGrid& elevation, const db::LayerGrid* water,
                                                const db::LayerGrid* river, const db::LayerGrid* flow_dir,
                                                const RockIndex& rock, Composite composite, std::uint32_t scale) {
    if (rock_composite_problem(elevation, water, river, flow_dir, rock)) {
        fatal("render_rock_composite: unsuitable layers");
    }
    if (composite != Composite::rock && composite != Composite::rock_type) {
        fatal("render_rock_composite: not a rock composite");
    }
    if (scale < MIN_RENDER_SCALE || scale > MAX_RENDER_SCALE) {
        fatal("render_rock_composite: scale must be 1 to 16");
    }
    const std::vector<std::uint8_t> base = render_composite_map(elevation, water, river, flow_dir, 1U);
    const std::size_t n = elevation.width;
    const std::vector<std::uint8_t>& w = *water->get_if<std::uint8_t>();
    const std::vector<std::int16_t>& e = *elevation.get_if<std::int16_t>();
    const std::vector<std::uint8_t> mask =
        derive::rock_cells_mask(e, w, static_cast<std::int64_t>(n), rock.tuning());
    const std::span<const std::uint16_t> layer = rock.layer();
    std::vector<std::uint8_t> cells(base);
    for (std::size_t at = 0; at < n * n; ++at) {
        if (w[at] > 1U) {
            continue;
        }
        const RockDistrict* d = rock.row(layer[at]);
        const Rgb t = d == nullptr ? Rgb{}
                      : composite == Composite::rock ? rock_character_colour(d->character)
                                                     : rock_type_colour(d->rock_type);
        const std::uint32_t a = mask[at] != 0U ? 11U : 5U;
        cells[3 * at] = tint(base[3 * at], t.r, a);
        cells[3 * at + 1] = tint(base[3 * at + 1], t.g, a);
        cells[3 * at + 2] = tint(base[3 * at + 2], t.b, a);
    }
    for (std::size_t y = 0; y < n; ++y) {
        for (std::size_t x = 0; x < n; ++x) {
            const std::size_t at = y * n + x;
            if (w[at] > 1U) {
                continue;
            }
            const auto other = [&](std::size_t b) { return w[b] <= 1U && layer[b] != layer[at]; };
            if ((x + 1 < n && other(at + 1)) || (y + 1 < n && other(at + n))) {
                for (std::size_t k = 0; k < 3; ++k) {
                    cells[3 * at + k] = static_cast<std::uint8_t>(std::uint32_t{cells[3 * at + k]} * 9U / 16U);
                }
            }
        }
    }
    if (scale == 1U) {
        return cells;
    }
    const std::size_t side = n * scale;
    std::vector<std::uint8_t> out(side * side * 3U);
    for (std::size_t py = 0; py < side; ++py) {
        for (std::size_t px = 0; px < side; ++px) {
            const std::size_t src = 3 * ((py / scale) * n + px / scale), dst = 3 * (py * side + px);
            out[dst] = cells[src];
            out[dst + 1] = cells[src + 1];
            out[dst + 2] = cells[src + 2];
        }
    }
    return out;
}

}  // namespace worldgen::inspect
