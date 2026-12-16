// P6-03 14: RoadIndex.

#include "worldgen/inspect/route_index.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <new>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "worldgen/db/schema.hpp"
#include "worldgen/derive/routes.hpp"
#include "worldgen/history/timeline.hpp"

namespace worldgen::inspect {

db::Result<std::vector<std::int64_t>> read_layer_values(const db::WorldReader& world, std::string_view name) {
    db::Result<db::Layer> layer = world.read_layer(name);
    if (!layer.ok()) {
        return layer.error();
    }
    const db::LayerGrid& g = layer.value().grid;
    if (g.width != world.map_size() || g.height != world.map_size()) {
        return db::Error{db::ErrorCode::corrupt_layer, "layer '" + std::string(name) + "' is not map_size square"};
    }
    std::vector<std::int64_t> out;
    std::visit(
        [&out](const auto& v) {
            out.reserve(v.size());
            for (const auto x : v) {
                out.push_back(static_cast<std::int64_t>(x));
            }
        },
        g.values);
    return out;
}

db::Result<RoadIndex> RoadIndex::load(const db::WorldReader& world, const history::LoadedHistory* history) {
    try {
        db::Result<std::vector<db::RoadTableRow>> raw = db::read_road_rows(world);
        if (!raw.ok()) {
            return raw.error();
        }
        RoadIndex ix;
        const std::vector<db::RoadTableRow>& rows = raw.value();
        if (rows.empty()) {
            return ix;
        }
        if (history == nullptr) {
            return db::Error{db::ErrorCode::corrupt_layer, "road: the table has rows but the world has no history"};
        }
        const std::int32_t n = static_cast<std::int32_t>(world.map_size());
        db::Result<std::vector<std::int64_t>> water = read_layer_values(world, "water");
        if (!water.ok()) {
            return water.error();
        }
        db::Result<std::vector<std::int64_t>> river = read_layer_values(world, "river");
        if (!river.ok()) {
            return river.error();
        }
        db::Result<std::vector<std::int64_t>> region = read_layer_values(world, "region");
        if (!region.ok()) {
            return region.error();
        }
        // L-N5, L-N8: the bridge limit the stage recorded (absent: 0).
        std::int64_t bridge_cells = 0;
        if (const std::optional<std::string> text = world.meta(derive::META_BRIDGE_CELLS)) {
            const std::optional<std::uint64_t> v = db::parse_canonical_u64(*text);
            if (!v || *v > static_cast<std::uint64_t>(derive::BRIDGE_CELLS_MAX)) {
                return db::Error{db::ErrorCode::meta_value_invalid,
                                 "world file has no valid meta key '" + std::string(derive::META_BRIDGE_CELLS) +
                                     "' (stage routes)"};
            }
            bridge_cells = static_cast<std::int64_t>(*v);
        }
        // L-N9: whether earlier roads' cells are allowed ground (absent: 0).
        std::int64_t shared_ground = 0;
        if (const std::optional<std::string> text = world.meta(derive::META_SHARED_GROUND)) {
            const std::optional<std::uint64_t> v = db::parse_canonical_u64(*text);
            if (!v || *v > 1U) {
                return db::Error{db::ErrorCode::meta_value_invalid,
                                 "world file has no valid meta key '" + std::string(derive::META_SHARED_GROUND) +
                                     "' (stage routes)"};
            }
            shared_ground = static_cast<std::int64_t>(*v);
        }
        // P6-06a 2.7: the ferry weight the stage recorded (absent: 0, off).
        std::int64_t ferry_permille = 0;
        if (const std::optional<std::string> text = world.meta(derive::META_FERRY_PERMILLE)) {
            const std::optional<std::uint64_t> v = db::parse_canonical_u64(*text);
            const bool ok = v && (*v == 0U || (*v >= static_cast<std::uint64_t>(derive::FERRY_PERMILLE_MIN) &&
                                               *v <= static_cast<std::uint64_t>(derive::FERRY_PERMILLE_MAX)));
            if (!ok) {
                return db::Error{db::ErrorCode::meta_value_invalid,
                                 "world file has no valid meta key '" + std::string(derive::META_FERRY_PERMILLE) +
                                     "' (stage routes)"};
            }
            ferry_permille = static_cast<std::int64_t>(*v);
        }
        const derive::RoadCheckLayers layers{n, water.value(), region.value(), bridge_cells, shared_ground,
                                             ferry_permille};
        if (const std::optional<std::string> bad = derive::road_table_problem(rows, layers, history)) {
            return db::Error{db::ErrorCode::corrupt_layer, *bad};
        }
        std::vector<RoadRow> decoded;
        decoded.reserve(rows.size());
        for (const db::RoadTableRow& r : rows) {
            RoadRow out;
            out.id = r.id;
            out.kind = static_cast<int>(r.kind);
            out.width = static_cast<int>(r.width);
            out.from_settlement = r.from_settlement;
            out.to_settlement = r.to_settlement;
            out.from_site = r.from_site;
            out.to_site = r.to_site;
            out.builder = r.builder;
            out.partner = r.partner;
            out.built_year = r.built_year;
            out.built_event = r.built_event;
            out.ended_year = r.ended_year;
            out.ending_event = r.ending_event;
            out.trace = static_cast<int>(r.trace);
            out.cells = derive::decode_points(r.points, n).value();  // checked by W2
            decoded.push_back(std::move(out));
        }
        RoadIndex built = from_rows(std::move(decoded), n, water.value());
        for (std::size_t i = 0; i < built.river_.size(); ++i) {
            built.river_[i] = static_cast<std::uint8_t>(river.value()[i]);
        }
        return built;
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while reading table 'road'"};
    }
}

RoadIndex RoadIndex::from_rows(std::vector<RoadRow> rows, std::int32_t n, std::span<const std::int64_t> water) {
    RoadIndex ix;
    ix.n_ = n;
    for (const RoadRow& r : rows) {
        for (const std::int32_t c : r.cells) {
            ix.by_cell_.emplace_back(c, r.id);
        }
    }
    std::stable_sort(ix.by_cell_.begin(), ix.by_cell_.end());
    const std::size_t cells = static_cast<std::size_t>(n > 0 ? n : 0) * static_cast<std::size_t>(n > 0 ? n : 0);
    if (!water.empty() && water.size() == cells) {
        ix.water_.resize(cells);
        ix.river_.assign(cells, 0U);  // the test seam has no river layer: water 1 reads as a ford
        for (std::size_t i = 0; i < cells; ++i) {
            ix.water_[i] = static_cast<std::uint8_t>(water[i]);
        }
        // P6-06a 2.7: the crossing of each trace-4 row (its one run of water
        // cells, W7) and its landings.
        for (const RoadRow& r : rows) {
            if (r.trace != static_cast<int>(derive::TRACE_FERRY) || (r.kind != 1 && r.kind != 2)) {
                continue;
            }
            std::size_t i0 = r.cells.size(), i1 = 0;
            for (std::size_t k = 0; k < r.cells.size(); ++k) {
                const std::int32_t c = r.cells[k];
                if (c >= 0 && static_cast<std::size_t>(c) < cells && ix.water_[static_cast<std::size_t>(c)] >= 2U) {
                    i0 = std::min(i0, k);
                    i1 = k;
                    ix.crossing_cells_.emplace_back(c, r.id);
                }
            }
            if (i0 >= 1U && i0 < r.cells.size() && i1 + 1U < r.cells.size()) {
                ix.ferries_.emplace_back(r.id, FerryCrossing{r.cells[i0 - 1U], r.cells[i0], r.cells[i1],
                                                             r.cells[i1 + 1U]});
            }
        }
        std::stable_sort(ix.crossing_cells_.begin(), ix.crossing_cells_.end());
    }
    ix.rows_ = std::move(rows);
    return ix;
}

const RoadRow* RoadIndex::row(std::int64_t id) const noexcept {
    if (id < 1 || static_cast<std::size_t>(id) > rows_.size()) {
        return nullptr;
    }
    return &rows_[static_cast<std::size_t>(id - 1)];
}

std::vector<std::int64_t> RoadIndex::in_force(std::int64_t year) const {
    std::vector<std::int64_t> out;
    for (const RoadRow& r : rows_) {
        if (r.built_year <= year && (!r.ended_year || year < *r.ended_year)) {
            out.push_back(r.id);
        }
    }
    return out;
}

std::vector<std::int64_t> RoadIndex::old_roads(std::int64_t year) const {
    std::vector<std::int64_t> out;
    for (const RoadRow& r : rows_) {
        if ((r.kind == 1 || r.kind == 2) && r.ended_year && *r.ended_year <= year) {
            out.push_back(r.id);
        }
    }
    return out;
}

std::vector<std::int64_t> RoadIndex::at_cell(std::int32_t cell) const {
    std::vector<std::int64_t> out;
    auto it = std::lower_bound(by_cell_.begin(), by_cell_.end(), std::make_pair(cell, std::int64_t{0}));
    for (; it != by_cell_.end() && it->first == cell; ++it) {
        out.push_back(it->second);
    }
    return out;
}

std::vector<std::int64_t> RoadIndex::of_settlement(std::int64_t s) const {
    std::vector<std::int64_t> out;
    for (const RoadRow& r : rows_) {
        if (r.from_settlement == s || r.to_settlement == s) {
            out.push_back(r.id);
        }
    }
    return out;
}

bool RoadIndex::on_crossing(std::int32_t cell, std::int64_t id) const {
    return std::binary_search(crossing_cells_.begin(), crossing_cells_.end(), std::make_pair(cell, id));
}

int RoadIndex::width_at(std::int32_t cell) const {
    int w = 0;
    for (const std::int64_t id : at_cell(cell)) {
        if (on_crossing(cell, id)) {
            continue;  // P6-06a 2.7: a ferry's crossing is not road ground
        }
        w = std::max(w, rows_[static_cast<std::size_t>(id - 1)].width);
    }
    return w;
}

Crossing RoadIndex::crossing(std::int32_t cell) const {
    bool land_row = false, ferry = false;
    for (const std::int64_t id : at_cell(cell)) {
        if (on_crossing(cell, id)) {
            ferry = true;
            continue;
        }
        land_row = land_row || rows_[static_cast<std::size_t>(id - 1)].kind <= 3;
    }
    if (cell < 0 || static_cast<std::size_t>(cell) >= water_.size()) {
        return Crossing::none;
    }
    if (!land_row) {
        return ferry ? Crossing::ferry : Crossing::none;
    }
    // L-N5, L-N8: a lake or sea cell of a land row of trace 1 to 3 is a
    // bridge (W7 allows it on roads only; a sea route's cells are not a land
    // row's); P6-06a: a bridge wins over a ferry's crossing on the same cell.
    if (water_[static_cast<std::size_t>(cell)] >= 2U) {
        return Crossing::bridge;
    }
    if (water_[static_cast<std::size_t>(cell)] != 1U) {
        return Crossing::none;
    }
    return std::int64_t{river_[static_cast<std::size_t>(cell)]} >= derive::BRIDGE_CLASS ? Crossing::bridge
                                                                                         : Crossing::ford;
}

std::optional<FerryCrossing> RoadIndex::ferry(std::int64_t id) const {
    const auto it = std::lower_bound(ferries_.begin(), ferries_.end(), id,
                                     [](const std::pair<std::int64_t, FerryCrossing>& f, std::int64_t key) {
                                         return f.first < key;
                                     });
    if (it == ferries_.end() || it->first != id) {
        return std::nullopt;
    }
    return it->second;
}

}  // namespace worldgen::inspect
