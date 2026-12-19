// P6-07a 6 and 7 (spec docs/specs/p6-07a-rock-character.md): the rock cell
// mask, the per-district counts, the steering mid-ranks, the weighted draws
// in ascending id, the reroll against the west and north districts, and the
// floor.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "worldgen/core/error.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/core/streams.hpp"
#include "worldgen/derive/rock.hpp"
#include "worldgen/stages/elevation.hpp"

namespace worldgen::derive {

namespace {

constexpr std::size_t NC = ROCK_CHARACTER_COUNT;
constexpr std::size_t NT = ROCK_TYPE_COUNT;

std::int64_t clamp_fac(std::int64_t v, const RockTuning& t) noexcept {
    return std::clamp(v, t.steer_min, t.steer_max);
}

// 6.1 and 6.2 of one district.
struct Facts {
    std::int64_t cells = 0, land = 0, rock = 0, height_sum = 0, ore_sum = 0;
    std::int64_t f_steep = 500, f_height = 500, f_ore = 500;
};

std::array<std::int64_t, NC> character_weights(const Facts& f, const RockTuning& t) {
    std::array<std::int64_t, NC> w{};
    for (std::size_t c = 0; c < NC; ++c) {
        const std::int64_t fac =
            t.steer == 1 ? clamp_fac(1000 + rock_div(t.steep[c] * (f.f_steep - 500), 1000), t) : 1000;
        w[c] = t.share[c] * fac;
    }
    return w;
}

std::array<std::int64_t, NT> type_weights(const Facts& f, std::size_t character, const RockTuning& t) {
    std::array<std::int64_t, NT> w{};
    for (std::size_t k = 0; k < NT; ++k) {
        const std::int64_t fac =
            t.steer == 1
                ? clamp_fac(1000 + rock_div(t.height[k] * (f.f_height - 500) + t.ore[k] * (f.f_ore - 500), 1000), t)
                : 1000;
        w[k] = t.base[character][k] * fac;
    }
    return w;
}

// 6.2: the mid-ranks of one feature over S_land.
void rank_feature(std::vector<Facts>& facts, std::int64_t Facts::*out,
                  std::int64_t (*value)(const Facts&)) {
    std::vector<std::int64_t> members;
    for (const Facts& f : facts) {
        if (f.land >= 1) {
            members.push_back(value(f));
        }
    }
    std::stable_sort(members.begin(), members.end());
    for (Facts& f : facts) {
        f.*out = f.land >= 1 ? rock_mid_rank(members, value(f)) : 500;
    }
}

}  // namespace

std::vector<std::uint8_t> rock_cells_mask(std::span<const std::int16_t> elevation, std::span<const std::uint8_t> water,
                                          std::int64_t n, const RockTuning& t) {
    const auto size = static_cast<std::size_t>(n * n);
    if (elevation.size() != size || water.size() != size) {
        fatal("rock: the layers elevation and water are not n * n");
    }
    std::vector<std::uint8_t> out(size, 0);
    const auto h = [&](std::int64_t x, std::int64_t y) {
        return height_mm(std::int32_t{elevation[static_cast<std::size_t>(y * n + x)]});
    };
    for (std::int64_t y = 0; y < n; ++y) {
        for (std::int64_t x = 0; x < n; ++x) {
            const std::size_t at = static_cast<std::size_t>(y * n + x);
            if (water[at] > 1U) {
                continue;
            }
            const std::int64_t here = h(x, y);
            std::int64_t rise = 0;
            const auto look = [&](std::int64_t xx, std::int64_t yy) {
                if (xx >= 0 && yy >= 0 && xx < n && yy < n) {
                    const std::int64_t d = h(xx, yy) - here;
                    rise = std::max(rise, d < 0 ? -d : d);
                }
            };
            look(x + 1, y);
            look(x - 1, y);
            look(x, y + 1);
            look(x, y - 1);
            if (rise >= t.rock_rise_mm || here >= t.rock_height_mm) {
                out[at] = 1U;
            }
        }
    }
    return out;
}

std::int64_t rock_mid_rank(std::span<const std::int64_t> sorted_members, std::int64_t v) {
    const auto lo = std::lower_bound(sorted_members.begin(), sorted_members.end(), v);
    const auto hi = std::upper_bound(lo, sorted_members.end(), v);
    const auto less = static_cast<std::int64_t>(lo - sorted_members.begin());
    const auto equal = static_cast<std::int64_t>(hi - lo);
    const auto n = static_cast<std::int64_t>(sorted_members.size());
    if (n == 0) {
        return 500;
    }
    return (2 * less + equal) * 1000 / (2 * n);
}

int rock_pick(std::span<const std::int64_t> weights, std::uint64_t h) {
    std::int64_t total = 0;
    for (const std::int64_t w : weights) {
        if (w < 0) {
            fatal("rock_pick: negative weight");
        }
        total += w;
    }
    if (total <= 0) {
        fatal("rock_pick: the weights sum to 0");
    }
    const auto r = static_cast<std::int64_t>(h % static_cast<std::uint64_t>(total));
    std::int64_t run = 0;
    for (std::size_t k = 0; k < weights.size(); ++k) {
        run += weights[k];
        if (run > r) {
            return static_cast<int>(k);
        }
    }
    return static_cast<int>(weights.size()) - 1;  // unreachable
}

std::int64_t rock_density(std::int64_t u, const RockTuning& t) noexcept {
    if (u < t.dens_low_share) {
        return t.dens_low_min + (u * (t.dens_low_max - t.dens_low_min)) / t.dens_low_share;
    }
    return t.dens_high_min + ((u - t.dens_low_share) * (t.dens_high_max - t.dens_high_min)) / (1000 - t.dens_low_share);
}

RockRows rock_districts(const RockInput& in, const RockTuning& t) {
    const std::int64_t n = in.n;
    const std::int64_t lattice = rock_lattice(n);
    const auto count = static_cast<std::size_t>(lattice * lattice);
    const auto size = static_cast<std::size_t>(n * n);
    if (in.layer.size() != size || in.ore.size() != size) {
        fatal("rock: the layers rock_district and ore are not n * n");
    }
    const std::vector<std::uint8_t> rock = rock_cells_mask(in.elevation, in.water, n, t);
    // 6.1
    std::vector<Facts> facts(count);
    for (std::size_t at = 0; at < size; ++at) {
        const std::uint16_t d = in.layer[at];
        if (d < 1U || d > count) {
            fatal("rock: a cell of the layer is outside 1 to L^2");
        }
        Facts& f = facts[std::size_t{d} - 1U];
        ++f.cells;
        if (in.water[at] <= 1U) {
            ++f.land;
            f.rock += rock[at];
            f.height_sum += std::max<std::int64_t>(0, height_mm(std::int32_t{in.elevation[at]}));
            f.ore_sum += std::int64_t{in.ore[at]} * 1000;
        }
    }
    // 6.2
    rank_feature(facts, &Facts::f_steep, [](const Facts& f) { return f.land > 0 ? f.rock * 1000 / f.land : 0; });
    rank_feature(facts, &Facts::f_height, [](const Facts& f) { return f.land > 0 ? f.height_sum / f.land : 0; });
    rank_feature(facts, &Facts::f_ore, [](const Facts& f) { return f.land > 0 ? f.ore_sum / f.land : 0; });
    // 6.4
    const std::uint64_t key = stream_key(in.seed, streams::derive_rock_draw);
    const std::uint64_t site_key = stream_key(in.seed, streams::derive_rock_site);
    RockRows out;
    out.rows.resize(count);
    for (std::size_t k = 0; k < count; ++k) {
        const auto id = static_cast<std::int64_t>(k) + 1;
        const std::int64_t i = static_cast<std::int64_t>(k) % lattice, j = static_cast<std::int64_t>(k) / lattice;
        const Facts& f = facts[k];
        db::RockDistrictTableRow& r = out.rows[k];
        r.id = id;
        const std::uint64_t ox = hash_at3(site_key, i, j, 0) % 384U, oy = hash_at3(site_key, i, j, 1) % 384U;
        r.site_x = ROCK_SQUARE_M * i + ROCK_JITTER_MIN_M + static_cast<std::int64_t>(ox);
        r.site_y = ROCK_SQUARE_M * j + ROCK_JITTER_MIN_M + static_cast<std::int64_t>(oy);
        r.cells = f.cells;
        r.land_cells = f.land;
        r.rock_cells = f.rock;
        const db::RockDistrictTableRow* west = i >= 1 ? &out.rows[k - 1] : nullptr;
        const db::RockDistrictTableRow* north = j >= 1 ? &out.rows[k - static_cast<std::size_t>(lattice)] : nullptr;
        const auto repeats = [&](std::int64_t v, std::int64_t db::RockDistrictTableRow::*m) {
            return (west != nullptr && west->*m == v) || (north != nullptr && north->*m == v);
        };
        const std::array<std::int64_t, NC> wc = character_weights(f, t);
        std::int64_t c = rock_pick(wc, hash_at3(key, i, j, 0));
        if (t.reroll == 1 && repeats(c, &db::RockDistrictTableRow::character)) {
            c = rock_pick(wc, hash_at3(key, i, j, 4));
        }
        r.character = c;
        const std::array<std::int64_t, NT> wt = type_weights(f, static_cast<std::size_t>(c), t);
        std::int64_t ty = rock_pick(wt, hash_at3(key, i, j, 1));
        if (t.reroll == 1 && repeats(ty, &db::RockDistrictTableRow::rock_type)) {
            ty = rock_pick(wt, hash_at3(key, i, j, 5));
        }
        r.rock_type = ty;
        r.density = rock_density(static_cast<std::int64_t>(hash_at3(key, i, j, 2) % 1000U), t);
        r.joint = static_cast<std::int64_t>(hash_at3(key, i, j, 3) % 360U);
    }
    // 7
    if (t.floor != 1) {
        return out;
    }
    std::vector<std::size_t> e;
    for (std::size_t k = 0; k < count; ++k) {
        if (out.rows[k].rock_cells >= t.floor_min_cells) {
            e.push_back(k);
        }
    }
    const auto counts_of = [&](std::int64_t db::RockDistrictTableRow::*m, std::size_t kinds) {
        std::vector<std::int64_t> c(kinds, 0);
        for (const std::size_t k : e) {
            ++c[static_cast<std::size_t>(out.rows[k].*m)];
        }
        return c;
    };
    // The donor: count of its value >= 2, first by (larger count, larger
    // rock_cells, smaller id), with an extra admission test.
    const auto donor = [&](std::int64_t db::RockDistrictTableRow::*m, const std::vector<std::int64_t>& c,
                           const auto& admit) -> std::ptrdiff_t {
        std::ptrdiff_t best = -1;
        for (const std::size_t k : e) {  // ascending id
            const db::RockDistrictTableRow& r = out.rows[k];
            const std::int64_t cnt = c[static_cast<std::size_t>(r.*m)];
            if (cnt < 2 || !admit(r)) {
                continue;
            }
            if (best < 0) {
                best = static_cast<std::ptrdiff_t>(k);
                continue;
            }
            const db::RockDistrictTableRow& b = out.rows[static_cast<std::size_t>(best)];
            const std::int64_t bc = c[static_cast<std::size_t>(b.*m)];
            if (cnt > bc || (cnt == bc && r.rock_cells > b.rock_cells)) {
                best = static_cast<std::ptrdiff_t>(k);
            }
        }
        return best;
    };
    {
        std::vector<std::int64_t> c = counts_of(&db::RockDistrictTableRow::character, NC);
        std::int64_t present = 0;
        for (const std::int64_t v : c) {
            present += v > 0 ? 1 : 0;
        }
        std::int64_t need = t.floor_characters - present;
        for (std::size_t miss = 0; miss < NC && need > 0; ++miss) {
            if (c[miss] > 0) {
                continue;
            }
            const std::ptrdiff_t d =
                donor(&db::RockDistrictTableRow::character, c, [](const db::RockDistrictTableRow&) { return true; });
            if (d < 0) {
                break;
            }
            db::RockDistrictTableRow& r = out.rows[static_cast<std::size_t>(d)];
            --c[static_cast<std::size_t>(r.character)];
            r.character = static_cast<std::int64_t>(miss);
            ++c[miss];
            const std::int64_t i = static_cast<std::int64_t>(d) % lattice, j = static_cast<std::int64_t>(d) / lattice;
            const std::array<std::int64_t, NT> wt = type_weights(facts[static_cast<std::size_t>(d)], miss, t);
            r.rock_type = rock_pick(wt, hash_at3(key, i, j, 6));
            --need;
            ++out.floor_applied;
        }
    }
    {
        std::vector<std::int64_t> c = counts_of(&db::RockDistrictTableRow::rock_type, NT);
        std::int64_t present = 0;
        for (const std::int64_t v : c) {
            present += v > 0 ? 1 : 0;
        }
        std::int64_t need = t.floor_types - present;
        for (std::size_t miss = 0; miss < NT && need > 0; ++miss) {
            if (c[miss] > 0) {
                continue;
            }
            const std::ptrdiff_t d = donor(&db::RockDistrictTableRow::rock_type, c, [&](const db::RockDistrictTableRow& r) {
                return t.base[static_cast<std::size_t>(r.character)][miss] > 0;
            });
            if (d < 0) {
                break;
            }
            db::RockDistrictTableRow& r = out.rows[static_cast<std::size_t>(d)];
            --c[static_cast<std::size_t>(r.rock_type)];
            r.rock_type = static_cast<std::int64_t>(miss);
            ++c[miss];
            --need;
            ++out.floor_applied;
        }
    }
    return out;
}

}  // namespace worldgen::derive
