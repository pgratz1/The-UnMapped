// P6-07a 13: the section [rock] of the world report v12.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <new>
#include <string>
#include <vector>

#include "worldgen/db/schema.hpp"
#include "worldgen/derive/rock.hpp"
#include "worldgen/inspect/rock_index.hpp"

namespace worldgen::inspect {

namespace {

std::string num(std::int64_t v) {
    return db::format_i64(v);
}

std::int64_t permille(std::int64_t a, std::int64_t b) {
    return b == 0 ? 0 : a * 1000 / b;
}

template <std::size_t K>
std::string slashed(const std::array<std::int64_t, K>& v) {
    std::string out;
    for (std::size_t k = 0; k < K; ++k) {
        out += (k == 0 ? "" : "/") + num(v[k]);
    }
    return out;
}

// 4-connected components of the layer (equal values), by flood fill.
std::int64_t components(std::span<const std::uint16_t> layer, std::int64_t n) {
    std::vector<std::uint8_t> seen(layer.size(), 0);
    std::vector<std::size_t> stack;
    std::int64_t count = 0;
    for (std::size_t start = 0; start < layer.size(); ++start) {
        if (seen[start] != 0U) {
            continue;
        }
        ++count;
        seen[start] = 1U;
        stack.push_back(start);
        while (!stack.empty()) {
            const std::size_t at = stack.back();
            stack.pop_back();
            const auto x = static_cast<std::int64_t>(at) % n, y = static_cast<std::int64_t>(at) / n;
            const auto visit = [&](std::int64_t xx, std::int64_t yy) {
                if (xx < 0 || yy < 0 || xx >= n || yy >= n) {
                    return;
                }
                const auto b = static_cast<std::size_t>(yy * n + xx);
                if (seen[b] == 0U && layer[b] == layer[at]) {
                    seen[b] = 1U;
                    stack.push_back(b);
                }
            };
            visit(x + 1, y);
            visit(x - 1, y);
            visit(x, y + 1);
            visit(x, y - 1);
        }
    }
    return count;
}

}  // namespace

db::Result<std::string> rock_section(const db::WorldReader& world) {
    try {
        db::Result<RockIndex> loaded = RockIndex::load(world);
        if (!loaded.ok()) {
            return loaded.error();
        }
        const RockIndex& ix = loaded.value();
        const std::vector<RockDistrict>& rows = ix.rows();
        const std::int64_t lattice = ix.lattice();
        std::int64_t land_districts = 0, rock_districts = 0, land = 0, rock = 0;
        std::array<std::int64_t, derive::ROCK_CHARACTER_COUNT> by_c{}, area_c{};
        std::array<std::int64_t, derive::ROCK_TYPE_COUNT> by_t{}, area_t{};
        std::vector<std::int64_t> densities;
        std::int64_t with_cells = 0;
        for (const RockDistrict& d : rows) {
            land_districts += d.land_cells >= 1 ? 1 : 0;
            with_cells += d.cells >= 1 ? 1 : 0;
            land += d.land_cells;
            rock += d.rock_cells;
            area_c[static_cast<std::size_t>(d.character)] += d.rock_cells;
            area_t[static_cast<std::size_t>(d.rock_type)] += d.rock_cells;
            if (d.rock_cells >= 1) {
                ++rock_districts;
                ++by_c[static_cast<std::size_t>(d.character)];
                ++by_t[static_cast<std::size_t>(d.rock_type)];
                densities.push_back(d.density);
            }
        }
        std::array<std::int64_t, derive::ROCK_CHARACTER_COUNT> pc{};
        std::array<std::int64_t, derive::ROCK_TYPE_COUNT> pt{};
        for (std::size_t k = 0; k < pc.size(); ++k) {
            pc[k] = permille(area_c[k], rock);
        }
        for (std::size_t k = 0; k < pt.size(); ++k) {
            pt[k] = permille(area_t[k], rock);
        }
        std::int64_t pairs = 0, same_c = 0, same_t = 0;
        const auto pair = [&](const RockDistrict& a, const RockDistrict& b) {
            if (a.rock_cells >= 1 && b.rock_cells >= 1) {
                ++pairs;
                same_c += a.character == b.character ? 1 : 0;
                same_t += a.rock_type == b.rock_type ? 1 : 0;
            }
        };
        for (std::int64_t j = 0; j < lattice; ++j) {
            for (std::int64_t i = 0; i < lattice; ++i) {
                const auto k = static_cast<std::size_t>(j * lattice + i);
                if (i + 1 < lattice) {
                    pair(rows[k], rows[k + 1]);
                }
                if (j + 1 < lattice) {
                    pair(rows[k], rows[k + static_cast<std::size_t>(lattice)]);
                }
            }
        }
        std::stable_sort(densities.begin(), densities.end());
        const std::int64_t p50 = densities.empty() ? 0 : densities[(densities.size() - 1U) / 2U];
        const std::int64_t pieces = components(ix.layer(), ix.map_size()) - with_cells;
        std::string out = "[rock]\n";
        out += "districts = " + num(lattice * lattice) + "\n";
        out += "lattice = " + num(lattice) + "\n";
        out += "land_districts = " + num(land_districts) + "\n";
        out += "rock_districts = " + num(rock_districts) + "\n";
        out += "rock_cells_permille = " + num(permille(rock, land)) + "\n";
        out += "by_character = " + slashed(by_c) + "\n";
        out += "character_area_permille = " + slashed(pc) + "\n";
        out += "by_type = " + slashed(by_t) + "\n";
        out += "type_area_permille = " + slashed(pt) + "\n";
        out += "same_character_pairs_permille = " + num(permille(same_c, pairs)) + "\n";
        out += "same_type_pairs_permille = " + num(permille(same_t, pairs)) + "\n";
        out += "density_p50 = " + num(p50) + "\n";
        out += "speckle_cells = " + num(ix.speckle_cells()) + "\n";
        out += "pieces_extra = " + num(pieces) + "\n";
        out += "floor_applied = " + num(ix.floor_applied()) + "\n";
        return out;
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while building the rock section"};
    }
}

}  // namespace worldgen::inspect
