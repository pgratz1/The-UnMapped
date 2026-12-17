// P6-07a 11 (spec docs/specs/p6-07a-rock-character.md): the reader checks
// RK0 to RK6 of the layer and table rock_district, first failure returned,
// prefix "rock_district: ". RK5 and RK6 recompute everything.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "worldgen/db/layer_blob.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/rock.hpp"

namespace worldgen::derive {

namespace {

std::string problem(const std::string& what) {
    return "rock_district: " + what;
}

std::string rid(std::int64_t id) {
    return "r" + db::format_i64(id);
}

std::string cell(std::int64_t n, std::size_t at) {
    const auto a = static_cast<std::int64_t>(at);
    return "(" + db::format_i64(a % n) + ", " + db::format_i64(a / n) + ")";
}

}  // namespace

std::optional<std::string> rock_tables_problem(std::span<const db::RockDistrictTableRow> rows,
                                               const RockCheckWorld& w) {
    // RK0
    if (!w.rock_ran) {
        if (!rows.empty() || w.layer != nullptr) {
            return problem("rows or layer in a world without rock");
        }
        return std::nullopt;
    }
    if (rows.empty() || w.layer == nullptr) {
        return problem("the world ran rock but has no rows or no layer");
    }
    const std::int64_t n = w.n;
    const std::int64_t lattice = rock_lattice(n);
    const auto count = static_cast<std::size_t>(lattice * lattice);
    // RK1: ids 1 to L^2 ascending, no gap, and rock.lattice = L. A wrong
    // rock.lattice names the first row (impl notes).
    if (w.meta.lattice != lattice) {
        return problem(rid(rows.front().id) + " is out of place");
    }
    for (std::size_t k = 0; k < rows.size(); ++k) {
        if (k >= count || rows[k].id != static_cast<std::int64_t>(k) + 1) {
            return problem(rid(rows[k].id) + " is out of place");
        }
    }
    if (rows.size() < count) {
        return problem(rid(static_cast<std::int64_t>(rows.size()) + 1) + " is out of place");
    }
    // RK2
    const RockTuning& t = w.meta.tuning;
    for (const db::RockDistrictTableRow& r : rows) {
        const std::int64_t i = (r.id - 1) % lattice, j = (r.id - 1) / lattice;
        const std::int64_t bx = ROCK_SQUARE_M * i + ROCK_JITTER_MIN_M, by = ROCK_SQUARE_M * j + ROCK_JITTER_MIN_M;
        const bool ok = r.character >= 0 && r.character < ROCK_CHARACTER_COUNT && r.rock_type >= 0 &&
                        r.rock_type < ROCK_TYPE_COUNT && r.density >= t.dens_low_min && r.density < t.dens_high_max &&
                        r.joint >= 0 && r.joint < 360 && r.site_x >= bx && r.site_x < bx + ROCK_JITTER_SPAN_M &&
                        r.site_y >= by && r.site_y < by + ROCK_JITTER_SPAN_M && r.rock_cells >= 0 &&
                        r.rock_cells <= r.land_cells && r.land_cells <= r.cells;
        if (!ok) {
            return problem(rid(r.id) + " has a bad value");
        }
    }
    // RK3
    const std::vector<std::uint16_t>* layer = w.layer->get_if<std::uint16_t>();
    if (layer == nullptr || std::int64_t{w.layer->width} != n || std::int64_t{w.layer->height} != n ||
        static_cast<std::int64_t>(layer->size()) != n * n) {
        return problem("layer has a bad value at (0, 0)");
    }
    for (std::size_t at = 0; at < layer->size(); ++at) {
        if ((*layer)[at] < 1U || (*layer)[at] > count) {
            return problem("layer has a bad value at " + cell(n, at));
        }
    }
    // RK4 (needs the inputs of 2)
    const std::vector<std::int16_t>* elevation = w.elevation != nullptr ? w.elevation->get_if<std::int16_t>() : nullptr;
    const std::vector<std::uint8_t>* water = w.water != nullptr ? w.water->get_if<std::uint8_t>() : nullptr;
    const std::vector<std::uint8_t>* ore = w.ore != nullptr ? w.ore->get_if<std::uint8_t>() : nullptr;
    const auto size = static_cast<std::size_t>(n * n);
    if (elevation == nullptr || water == nullptr || ore == nullptr || elevation->size() != size ||
        water->size() != size || ore->size() != size) {
        return problem("the world has no usable layers elevation, water and ore");
    }
    {
        const std::vector<std::uint8_t> rock = rock_cells_mask(*elevation, *water, n, t);
        std::vector<std::int64_t> cells(count, 0), land(count, 0), rk(count, 0);
        for (std::size_t at = 0; at < size; ++at) {
            const std::size_t d = std::size_t{(*layer)[at]} - 1U;
            ++cells[d];
            if ((*water)[at] <= 1U) {
                ++land[d];
                rk[d] += rock[at];
            }
        }
        for (std::size_t k = 0; k < count; ++k) {
            if (rows[k].cells != cells[k] || rows[k].land_cells != land[k] || rows[k].rock_cells != rk[k]) {
                return problem(rid(rows[k].id) + " has bad counts");
            }
        }
    }
    // RK5
    const RockLayer field = rock_layer(w.seed, n, 1);
    for (std::size_t at = 0; at < size; ++at) {
        if (field.values[at] != (*layer)[at]) {
            return problem("layer differs from the field at " + cell(n, at));
        }
    }
    if (field.speckle_cells != w.meta.speckle_cells) {
        return problem("rock.speckle_cells is " + db::format_i64(w.meta.speckle_cells) + ", the field gives " +
                       db::format_i64(field.speckle_cells));
    }
    // RK6
    RockInput in;
    in.seed = w.seed;
    in.n = n;
    in.layer = *layer;
    in.elevation = *elevation;
    in.water = *water;
    in.ore = *ore;
    const RockRows expect = rock_districts(in, t);
    for (std::size_t k = 0; k < count; ++k) {
        if (!(expect.rows[k] == rows[k])) {
            return problem(rid(rows[k].id) + " has bad values");
        }
    }
    if (expect.floor_applied != w.meta.floor_applied) {
        return problem("rock.floor_applied is " + db::format_i64(w.meta.floor_applied) + ", the rules give " +
                       db::format_i64(expect.floor_applied));
    }
    return std::nullopt;
}

}  // namespace worldgen::derive
