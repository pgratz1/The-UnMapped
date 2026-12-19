// Stage P6-07a rock (spec docs/specs/p6-07a-rock-character.md 3, 5, 8, 9):
// the tuning and its meta keys, the district shape (5.1 to 5.3) and the
// stage, which writes the layer rock_district, the table rock_district and
// the meta keys of 9.3.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/core/error.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/core/streams.hpp"
#include "worldgen/data/schema.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/rock.hpp"
#include "worldgen/geo/blocks.hpp"
#include "worldgen/stages/rock.hpp"

namespace worldgen::derive {

namespace {

constexpr std::array<std::string_view, ROCK_CHARACTER_COUNT> CHARACTER_NAMES = {"bare",     "boulder", "buttress",
                                                                                "pavement", "jointed", "scree"};
constexpr std::array<std::string_view, ROCK_TYPE_COUNT> TYPE_NAMES = {"granite", "basalt", "banded", "limestone"};

std::array<RockFieldSpec, ROCK_FIELD_COUNT> make_fields() {
    std::array<RockFieldSpec, ROCK_FIELD_COUNT> f;
    std::size_t k = 0;
    const auto add = [&f, &k](std::string name, std::int64_t lo, std::int64_t hi) {
        f[k++] = RockFieldSpec{std::move(name), lo, hi};
    };
    add("steer", 0, 1);
    add("reroll", 0, 1);
    add("floor", 0, 1);
    for (const std::string_view c : CHARACTER_NAMES) {
        add(std::string(c) + "_share", 0, 1000);
    }
    for (const std::string_view c : CHARACTER_NAMES) {
        for (const std::string_view t : TYPE_NAMES) {
            add(std::string(c) + "_" + std::string(t), 0, 1000);
        }
    }
    for (const std::string_view c : CHARACTER_NAMES) {
        add(std::string(c) + "_steep", -2000, 2000);
    }
    for (const std::string_view t : TYPE_NAMES) {
        add(std::string(t) + "_height", -2000, 2000);
    }
    for (const std::string_view t : TYPE_NAMES) {
        add(std::string(t) + "_ore", -2000, 2000);
    }
    add("steer_min", 1, 1000);
    add("steer_max", 1000, 10000);
    add("dens_low_share", 1, 999);
    add("dens_low_min", 0, 4000);
    add("dens_low_max", 0, 4000);
    add("dens_high_min", 0, 4000);
    add("dens_high_max", 0, 4000);
    add("rock_rise_mm", 1, 1000000);
    add("rock_height_mm", 0, 2000000);
    add("floor_min_cells", 1, 1600);
    add("floor_characters", 0, 6);
    add("floor_types", 0, 4);
    if (k != ROCK_FIELD_COUNT) {
        fatal("rock: the field table does not hold 59 fields");
    }
    return f;
}

// The member of field k (order of rock_fields()).
std::int64_t* field_ptr(RockTuning& t, std::size_t k) noexcept {
    constexpr std::size_t C = ROCK_CHARACTER_COUNT, T = ROCK_TYPE_COUNT;
    if (k == 0) return &t.steer;
    if (k == 1) return &t.reroll;
    if (k == 2) return &t.floor;
    k -= 3;
    if (k < C) return &t.share[k];
    k -= C;
    if (k < C * T) return &t.base[k / T][k % T];
    k -= C * T;
    if (k < C) return &t.steep[k];
    k -= C;
    if (k < T) return &t.height[k];
    k -= T;
    if (k < T) return &t.ore[k];
    k -= T;
    std::int64_t* const rest[12] = {&t.steer_min,     &t.steer_max,     &t.dens_low_share, &t.dens_low_min,
                                    &t.dens_low_max,  &t.dens_high_min, &t.dens_high_max,  &t.rock_rise_mm,
                                    &t.rock_height_mm, &t.floor_min_cells, &t.floor_characters, &t.floor_types};
    return k < 12 ? rest[k] : nullptr;
}

std::string num(std::int64_t v) {
    return db::format_i64(v);
}

}  // namespace

namespace rock_detail {

std::optional<std::int64_t> parse_canonical_i64(const std::optional<std::string>& text) {
    if (!text) {
        return std::nullopt;
    }
    std::string_view s = *text;
    const bool negative = !s.empty() && s.front() == '-';
    if (negative) {
        s.remove_prefix(1);
    }
    const std::optional<std::uint64_t> v = db::parse_canonical_u64(s);
    if (!v || *v > 9000000000000000000ULL || (negative && *v == 0U)) {
        return std::nullopt;
    }
    const auto x = static_cast<std::int64_t>(*v);
    return negative ? -x : x;
}

}  // namespace rock_detail

const std::array<std::string_view, ROCK_CHARACTER_COUNT>& rock_character_names() noexcept {
    return CHARACTER_NAMES;
}

const std::array<std::string_view, ROCK_TYPE_COUNT>& rock_type_names() noexcept {
    return TYPE_NAMES;
}

const std::array<RockFieldSpec, ROCK_FIELD_COUNT>& rock_fields() {
    static const std::array<RockFieldSpec, ROCK_FIELD_COUNT> fields = make_fields();
    return fields;
}

std::int64_t rock_field(const RockTuning& t, std::size_t k) noexcept {
    RockTuning copy = t;
    const std::int64_t* p = field_ptr(copy, k);
    return p != nullptr ? *p : 0;
}

void set_rock_field(RockTuning& t, std::size_t k, std::int64_t v) noexcept {
    if (std::int64_t* p = field_ptr(t, k)) {
        *p = v;
    }
}

std::string rock_meta_key(std::size_t k) {
    return std::string(ROCK_META_PREFIX) + rock_fields().at(k).name;
}

std::optional<std::string> rock_shares_problem(const RockTuning& t) {
    std::string out;
    const auto add = [&out](const std::string& m) { out += (out.empty() ? "" : "; ") + m; };
    std::int64_t s = 0;
    for (const std::int64_t v : t.share) {
        s += v;
    }
    if (s != 1000) {
        add("rock: character shares sum to " + num(s) + ", expected 1000");
    }
    for (std::size_t c = 0; c < t.base.size(); ++c) {
        std::int64_t r = 0;
        for (const std::int64_t v : t.base[c]) {
            r += v;
        }
        if (r != 1000) {
            add("rock: " + std::string(CHARACTER_NAMES[c]) + " types sum to " + num(r) + ", expected 1000");
        }
    }
    if (!(t.dens_low_min < t.dens_low_max && t.dens_low_max <= t.dens_high_min && t.dens_high_min < t.dens_high_max)) {
        add("rock: density bounds out of order");
    }
    if (out.empty()) {
        return std::nullopt;
    }
    return out;
}

RockTuning rock_tuning_from(const data::ContentSet& content) {
    const data::Definition* d = content.find(data::DERIVE_KIND, data::DERIVE_ROCK_ID);
    if (d == nullptr) {
        fatal("rock: tuning: the content has no definition derive.rock");
    }
    RockTuning t;
    for (std::size_t k = 0; k < ROCK_FIELD_COUNT; ++k) {
        set_rock_field(t, k, d->record.get_int(rock_fields()[k].name));
    }
    return t;
}

// --- 5: the shape ---------------------------------------------------------------------------

std::int64_t rock_lattice(std::int64_t n) noexcept {
    return rock_div(ROCK_CELL_M * n + ROCK_SQUARE_M - 1, ROCK_SQUARE_M);
}

std::int64_t rock_smooth(std::int64_t t) noexcept {
    return (t * t * (1200 - 2 * t) * 4096) / 64000000;  // t in 0..399: non-negative
}

namespace {

std::uint64_t warp_key(std::uint64_t seed) {
    return stream_key(seed, streams::derive_rock_warp);
}
std::uint64_t site_key(std::uint64_t seed) {
    return stream_key(seed, streams::derive_rock_site);
}

std::int64_t node_value(std::uint64_t key, int f, std::int64_t a, std::int64_t b) {
    return static_cast<std::int64_t>(hash_at3(key, a, b, f) % 241U) - ROCK_WARP_M;
}

RockSite site_of(std::uint64_t key, std::int64_t i, std::int64_t j) {
    const auto ox = ROCK_JITTER_MIN_M + static_cast<std::int64_t>(hash_at3(key, i, j, 0) % 384U);
    const auto oy = ROCK_JITTER_MIN_M + static_cast<std::int64_t>(hash_at3(key, i, j, 1) % 384U);
    return RockSite{ROCK_SQUARE_M * i + ox, ROCK_SQUARE_M * j + oy};
}

// 5.1 from the four node values and the two weights.
std::int64_t blend_impl(std::int64_t v00, std::int64_t v10, std::int64_t v01, std::int64_t v11, std::int64_t sx,
                        std::int64_t sy) noexcept {
    const std::int64_t a = v00 * (4096 - sx) + v10 * sx;
    const std::int64_t b = v01 * (4096 - sx) + v11 * sx;
    const std::int64_t w = a * (4096 - sy) + b * sy;
    return rock_div(w + (std::int64_t{1} << 23), std::int64_t{1} << 24);
}

std::int64_t clamp_metres(std::int64_t v, std::int64_t n) noexcept {
    return std::clamp<std::int64_t>(v, 0, ROCK_CELL_M * n - 1);
}

}  // namespace

std::int64_t rock_blend(std::int64_t v00, std::int64_t v10, std::int64_t v01, std::int64_t v11, std::int64_t sx,
                        std::int64_t sy) noexcept {
    return blend_impl(v00, v10, v01, v11, sx, sy);
}

std::int64_t rock_warp_node(std::uint64_t seed, int f, std::int64_t a, std::int64_t b) {
    return node_value(warp_key(seed), f, a, b);
}

std::int64_t rock_warp(std::uint64_t seed, int f, std::int64_t x, std::int64_t y) {
    const std::uint64_t key = warp_key(seed);
    const std::int64_t a = rock_div(x, ROCK_WARP_WAVE_M), b = rock_div(y, ROCK_WARP_WAVE_M);
    const std::int64_t sx = rock_smooth(rock_mod(x, ROCK_WARP_WAVE_M));
    const std::int64_t sy = rock_smooth(rock_mod(y, ROCK_WARP_WAVE_M));
    return blend_impl(node_value(key, f, a, b), node_value(key, f, a + 1, b), node_value(key, f, a, b + 1),
                 node_value(key, f, a + 1, b + 1), sx, sy);
}

RockSite rock_site(std::uint64_t seed, std::int64_t i, std::int64_t j) {
    return site_of(site_key(seed), i, j);
}

std::int64_t rock_nearest(std::span<const RockSite> sites, std::int64_t lattice, std::int64_t px, std::int64_t py) {
    const std::int64_t i0 = rock_div(px, ROCK_SQUARE_M), j0 = rock_div(py, ROCK_SQUARE_M);
    std::int64_t best = 0, best_d = 0;
    for (std::int64_t j = j0 - 1; j <= j0 + 1; ++j) {  // ascending id: j outer, i inner
        if (j < 0 || j >= lattice) {
            continue;
        }
        for (std::int64_t i = i0 - 1; i <= i0 + 1; ++i) {
            if (i < 0 || i >= lattice) {
                continue;
            }
            const RockSite& s = sites[static_cast<std::size_t>(j * lattice + i)];
            const std::int64_t dx = px - s.x, dy = py - s.y;
            const std::int64_t d = dx * dx + dy * dy;
            if (best == 0 || d < best_d) {
                best = j * lattice + i + 1;
                best_d = d;
            }
        }
    }
    return best;
}

std::int64_t rock_field_district(std::uint64_t seed, std::int64_t n, std::int64_t x, std::int64_t y) {
    const std::int64_t lattice = rock_lattice(n);
    const std::int64_t px = clamp_metres(x + rock_warp(seed, 0, x, y), n);
    const std::int64_t py = clamp_metres(y + rock_warp(seed, 1, x, y), n);
    const std::uint64_t key = site_key(seed);
    const std::int64_t i0 = rock_div(px, ROCK_SQUARE_M), j0 = rock_div(py, ROCK_SQUARE_M);
    std::int64_t best = 0, best_d = 0;
    for (std::int64_t j = std::max<std::int64_t>(0, j0 - 1); j <= std::min(lattice - 1, j0 + 1); ++j) {
        for (std::int64_t i = std::max<std::int64_t>(0, i0 - 1); i <= std::min(lattice - 1, i0 + 1); ++i) {
            const RockSite s = site_of(key, i, j);
            const std::int64_t dx = px - s.x, dy = py - s.y;
            const std::int64_t d = dx * dx + dy * dy;
            if (best == 0 || d < best_d) {
                best = j * lattice + i + 1;
                best_d = d;
            }
        }
    }
    return best;
}

RockGeometry::RockGeometry(std::uint64_t seed, std::int64_t n) : n_(n), lattice_(rock_lattice(n)) {
    if (n < 1) {
        fatal("rock: map size below 1");
    }
    if (lattice_ * lattice_ > 65535) {
        fatal("rock: the lattice has more than 65535 squares");
    }
    const std::uint64_t sk = site_key(seed);
    sites_.reserve(static_cast<std::size_t>(lattice_ * lattice_));
    for (std::int64_t j = 0; j < lattice_; ++j) {
        for (std::int64_t i = 0; i < lattice_; ++i) {
            sites_.push_back(site_of(sk, i, j));
        }
    }
    const std::uint64_t wk = warp_key(seed);
    nodes_ = rock_div(ROCK_CELL_M * n - 1, ROCK_WARP_WAVE_M) + 2;
    for (int f = 0; f < 2; ++f) {
        node_[f].resize(static_cast<std::size_t>(nodes_ * nodes_));
        for (std::int64_t b = 0; b < nodes_; ++b) {
            for (std::int64_t a = 0; a < nodes_; ++a) {
                node_[f][static_cast<std::size_t>(b * nodes_ + a)] = node_value(wk, f, a, b);
            }
        }
    }
    for (std::int64_t t = 0; t < 400; ++t) {
        s_[static_cast<std::size_t>(t)] = rock_smooth(t);
    }
}

std::int64_t RockGeometry::warp(int f, std::int64_t x, std::int64_t y) const noexcept {
    const std::int64_t a = rock_div(x, ROCK_WARP_WAVE_M), b = rock_div(y, ROCK_WARP_WAVE_M);
    if (a < 0 || b < 0 || a + 1 >= nodes_ || b + 1 >= nodes_) {
        return 0;  // outside the map's nodes: field() never asks there
    }
    const std::vector<std::int64_t>& v = node_[f];
    const auto at = [&](std::int64_t aa, std::int64_t bb) { return v[static_cast<std::size_t>(bb * nodes_ + aa)]; };
    const std::int64_t sx = s_[static_cast<std::size_t>(rock_mod(x, ROCK_WARP_WAVE_M))];
    const std::int64_t sy = s_[static_cast<std::size_t>(rock_mod(y, ROCK_WARP_WAVE_M))];
    return blend_impl(at(a, b), at(a + 1, b), at(a, b + 1), at(a + 1, b + 1), sx, sy);
}

std::int64_t RockGeometry::field(std::int64_t x, std::int64_t y) const noexcept {
    const std::int64_t px = clamp_metres(x + warp(0, x, y), n_);
    const std::int64_t py = clamp_metres(y + warp(1, x, y), n_);
    return rock_nearest(sites_, lattice_, px, py);
}

RockLayer rock_speckle(std::span<const std::uint16_t> raw, std::int64_t n) {
    // 5.3 (L-R2): a cell none of whose 4-neighbours inside the map holds its raw value takes the value most frequent
    // among those neighbours, ties to the smallest id. Reads the raw field only; one pass.
    RockLayer out;
    out.values.assign(raw.begin(), raw.end());
    for (std::int64_t y = 0; y < n; ++y) {
        for (std::int64_t x = 0; x < n; ++x) {
            std::uint16_t nb[4];
            int count = 0;
            if (x > 0) nb[count++] = raw[static_cast<std::size_t>(y * n + x - 1)];
            if (x + 1 < n) nb[count++] = raw[static_cast<std::size_t>(y * n + x + 1)];
            if (y > 0) nb[count++] = raw[static_cast<std::size_t>((y - 1) * n + x)];
            if (y + 1 < n) nb[count++] = raw[static_cast<std::size_t>((y + 1) * n + x)];
            if (count == 0) continue;
            const std::uint16_t r = raw[static_cast<std::size_t>(y * n + x)];
            bool own = false;
            for (int i = 0; i < count; ++i) own = own || nb[i] == r;
            if (own) continue;
            std::uint16_t best = nb[0];
            int best_count = 0;
            for (int i = 0; i < count; ++i) {
                int c = 0;
                for (int j = 0; j < count; ++j) c += nb[j] == nb[i] ? 1 : 0;
                if (c > best_count || (c == best_count && nb[i] < best)) {
                    best = nb[i];
                    best_count = c;
                }
            }
            out.values[static_cast<std::size_t>(y * n + x)] = best;
            ++out.speckle_cells;
        }
    }
    return out;
}

RockLayer rock_layer(const RockGeometry& g, std::uint32_t threads) {
    const std::int64_t n = g.map_size();
    std::vector<std::uint16_t> raw(static_cast<std::size_t>(n * n));
    geo::for_each_row_block(static_cast<std::int32_t>(n), threads, [&](const geo::RowBlock& block) {
        for (std::int64_t y = block.y_begin; y < block.y_end; ++y) {
            for (std::int64_t x = 0; x < n; ++x) {
                raw[static_cast<std::size_t>(y * n + x)] =
                    static_cast<std::uint16_t>(g.field(ROCK_CELL_M * x + 8, ROCK_CELL_M * y + 8));
            }
        }
    });
    return rock_speckle(raw, n);
}

RockLayer rock_layer(std::uint64_t seed, std::int64_t n, std::uint32_t threads) {
    return rock_layer(RockGeometry(seed, n), threads);
}

}  // namespace worldgen::derive

namespace worldgen::stages {

namespace {

template <class T>
std::span<const T> layer_span(const StageContext& context, std::string_view name, std::int64_t n) {
    const db::LayerGrid& g = context.layer(name);
    const std::vector<T>* v = g.get_if<T>();
    if (v == nullptr || static_cast<std::int64_t>(v->size()) != n * n) {
        throw FatalError("rock: input precondition: layer " + std::string(name) + " has the wrong type or size");
    }
    return *v;
}

}  // namespace

void run_rock(StageContext& context) {
    const derive::RockTuning t = derive::rock_tuning_from(context.content());
    const std::int64_t n = context.map_size();
    const derive::RockGeometry geometry(context.seed(), n);
    derive::RockLayer layer = derive::rock_layer(geometry, context.threads());
    derive::RockInput in;
    in.seed = context.seed();
    in.n = n;
    in.layer = layer.values;
    in.elevation = layer_span<std::int16_t>(context, "elevation", n);
    in.water = layer_span<std::uint8_t>(context, "water", n);
    in.ore = layer_span<std::uint8_t>(context, "ore", n);
    const derive::RockRows rows = derive::rock_districts(in, t);
    db::LayerGrid grid;
    grid.width = static_cast<std::uint32_t>(n);
    grid.height = static_cast<std::uint32_t>(n);
    grid.values = std::move(layer.values);
    context.write_layer(ROCK_DISTRICT_LAYER, std::move(grid));
    for (const db::RockDistrictTableRow& r : rows.rows) {
        context.write_rock_district(r);
    }
    for (std::size_t k = 0; k < derive::ROCK_FIELD_COUNT; ++k) {
        context.set_meta_integer(derive::rock_meta_key(k), derive::rock_field(t, k));
    }
    context.set_meta_integer(derive::ROCK_META_LATTICE, geometry.lattice());
    context.set_meta_integer(derive::ROCK_META_SPECKLE, layer.speckle_cells);
    context.set_meta_integer(derive::ROCK_META_FLOOR, rows.floor_applied);
}

}  // namespace worldgen::stages
