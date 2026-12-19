#pragma once

// P6-07a rock character (spec docs/specs/p6-07a-rock-character.md): the pure
// rules of the derivation stage `rock`. The district shape (5: a jittered
// 640 m lattice with warped borders, the raw field and the speckle pass), the
// per-district counts (6.1), the steering ranks (6.2), the weights and the
// keyed draws (6.3, 6.4) and the floor (7). Nothing here reads history.
//
// Determinism (12): integers only; floor division and non-negative modulo
// written out; draws are hash_at3 of the three keys K_site, K_warp, K_draw
// (streams 166 to 168) with lattice or node coordinates; no Rng; the cell
// pass is a pure function of the cell, so row blocks give the same bytes at
// any thread count; mid-ranks from counts; draws in ascending id.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "worldgen/data/content.hpp"
#include "worldgen/db/writer.hpp"

namespace worldgen::derive {

// --- 5: constants of the shape (not tuning) ---------------------------------------------
inline constexpr std::int64_t ROCK_SQUARE_M = 640;
inline constexpr std::int64_t ROCK_JITTER_MIN_M = 128;
inline constexpr std::int64_t ROCK_JITTER_SPAN_M = 384;
inline constexpr std::int64_t ROCK_WARP_M = 120;
inline constexpr std::int64_t ROCK_WARP_WAVE_M = 400;
inline constexpr std::int64_t ROCK_CELL_M = 16;

// --- 2: codes ------------------------------------------------------------------------------
inline constexpr int ROCK_BARE = 0;
inline constexpr int ROCK_BOULDER = 1;
inline constexpr int ROCK_BUTTRESS = 2;
inline constexpr int ROCK_PAVEMENT = 3;
inline constexpr int ROCK_JOINTED = 4;
inline constexpr int ROCK_SCREE = 5;
inline constexpr int ROCK_CHARACTER_COUNT = 6;
inline constexpr int ROCK_GRANITE = 0;
inline constexpr int ROCK_BASALT = 1;
inline constexpr int ROCK_BANDED = 2;
inline constexpr int ROCK_LIMESTONE = 3;
inline constexpr int ROCK_TYPE_COUNT = 4;

[[nodiscard]] const std::array<std::string_view, ROCK_CHARACTER_COUNT>& rock_character_names() noexcept;
[[nodiscard]] const std::array<std::string_view, ROCK_TYPE_COUNT>& rock_type_names() noexcept;

// --- 8: tuning derive.rock; RockTuning{} equals the shipped file ---------------------------
struct RockTuning {
    std::int64_t steer = 1, reroll = 1, floor = 1;
    std::array<std::int64_t, ROCK_CHARACTER_COUNT> share{180, 180, 220, 120, 130, 170};
    // base[c][t]: <ch>_granite, _basalt, _banded, _limestone.
    std::array<std::array<std::int64_t, ROCK_TYPE_COUNT>, ROCK_CHARACTER_COUNT> base{{
        {400, 300, 300, 0},
        {500, 150, 150, 200},
        {250, 350, 300, 100},
        {200, 0, 300, 500},
        {250, 300, 350, 100},
        {300, 300, 250, 150},
    }};
    std::array<std::int64_t, ROCK_CHARACTER_COUNT> steep{-200, -400, 500, -800, 300, 600};
    std::array<std::int64_t, ROCK_TYPE_COUNT> height{100, 0, 200, -600};
    std::array<std::int64_t, ROCK_TYPE_COUNT> ore{-200, 600, 0, -300};
    std::int64_t steer_min = 250, steer_max = 2000;
    std::int64_t dens_low_share = 250;
    std::int64_t dens_low_min = 100, dens_low_max = 350, dens_high_min = 700, dens_high_max = 1600;
    std::int64_t rock_rise_mm = 6000;
    std::int64_t rock_height_mm = 500000;
    std::int64_t floor_min_cells = 64;
    std::int64_t floor_characters = 6, floor_types = 4;

    friend bool operator==(const RockTuning&, const RockTuning&) = default;
};

// 8: the 59 fields in the table's order, with the loader's ranges.
inline constexpr std::size_t ROCK_FIELD_COUNT = 59;
struct RockFieldSpec {
    std::string name;
    std::int64_t min = 0, max = 0;
};
[[nodiscard]] const std::array<RockFieldSpec, ROCK_FIELD_COUNT>& rock_fields();
[[nodiscard]] std::int64_t rock_field(const RockTuning& t, std::size_t k) noexcept;
void set_rock_field(RockTuning& t, std::size_t k, std::int64_t v) noexcept;
// 9.3: "rock.<field>" and the three stage keys.
inline constexpr std::string_view ROCK_META_PREFIX = "rock.";
inline constexpr std::string_view ROCK_META_LATTICE = "rock.lattice";
inline constexpr std::string_view ROCK_META_SPECKLE = "rock.speckle_cells";
inline constexpr std::string_view ROCK_META_FLOOR = "rock.floor_applied";
[[nodiscard]] std::string rock_meta_key(std::size_t k);
// 8: the data check rock_shares; nullopt when it passes.
[[nodiscard]] std::optional<std::string> rock_shares_problem(const RockTuning& t);

// The definition derive.rock of the content; FatalError when absent.
[[nodiscard]] RockTuning rock_tuning_from(const data::ContentSet& content);

// 9.3: the tuning and the three stage keys echoed in meta (meta(key) gives the
// text, nullopt when absent). bad_key names the first missing or invalid key
// (not canonical decimal, or outside the field's range) in key-list order.
struct RockMeta {
    RockTuning tuning;
    std::int64_t lattice = 0, speckle_cells = 0, floor_applied = 0;
    std::optional<std::string> bad_key;
};
template <class MetaFn>
[[nodiscard]] RockMeta rock_tuning_from_meta(const MetaFn& meta);

// --- 2: floor division and its non-negative remainder ---------------------------------------
[[nodiscard]] constexpr std::int64_t rock_div(std::int64_t a, std::int64_t b) noexcept {
    const std::int64_t q = a / b;
    return (a % b != 0 && ((a < 0) != (b < 0))) ? q - 1 : q;
}
[[nodiscard]] constexpr std::int64_t rock_mod(std::int64_t a, std::int64_t b) noexcept {
    return a - rock_div(a, b) * b;
}

// --- 5: the shape ------------------------------------------------------------------------------
// L = (16N + 639) div 640.
[[nodiscard]] std::int64_t rock_lattice(std::int64_t n) noexcept;
// 5.1: s(t) for t in 0..399.
[[nodiscard]] std::int64_t rock_smooth(std::int64_t t) noexcept;
// 5.1: a node value v_f(a, b) in -120..120 (f 0 for X, 1 for Y).
[[nodiscard]] std::int64_t rock_warp_node(std::uint64_t seed, int f, std::int64_t a, std::int64_t b);
// 5.1: W of the four node values v(a,b), v(a+1,b), v(a,b+1), v(a+1,b+1) and
// the weights sx, sy, rounded: (W + 2^23) div 2^24.
[[nodiscard]] std::int64_t rock_blend(std::int64_t v00, std::int64_t v10, std::int64_t v01, std::int64_t v11,
                                      std::int64_t sx, std::int64_t sy) noexcept;
// 5.1: w_f(X, Y) in metres, for 0 <= X, Y.
[[nodiscard]] std::int64_t rock_warp(std::uint64_t seed, int f, std::int64_t x, std::int64_t y);
// 5.2: the site of lattice square (i, j) in map metres.
struct RockSite {
    std::int64_t x = 0, y = 0;
    friend bool operator==(const RockSite&, const RockSite&) = default;
};
[[nodiscard]] RockSite rock_site(std::uint64_t seed, std::int64_t i, std::int64_t j);
// 5.2: the nearest site among candidates, from an already warped and clamped
// point P; ties to the smaller id. sites[j * L + i].
[[nodiscard]] std::int64_t rock_nearest(std::span<const RockSite> sites, std::int64_t lattice, std::int64_t px,
                                        std::int64_t py);
// 5.2: the raw field (district id) at map metre point (X, Y), 0 <= X, Y <= 16N - 1.
[[nodiscard]] std::int64_t rock_field_district(std::uint64_t seed, std::int64_t n, std::int64_t x, std::int64_t y);

// The precomputed sites and warp nodes of one world (L-R1: no hashing per
// cell); field() equals rock_field_district.
class RockGeometry {
public:
    RockGeometry(std::uint64_t seed, std::int64_t n);
    [[nodiscard]] std::int64_t lattice() const noexcept { return lattice_; }
    [[nodiscard]] std::int64_t map_size() const noexcept { return n_; }
    [[nodiscard]] std::span<const RockSite> sites() const noexcept { return sites_; }
    [[nodiscard]] std::int64_t warp(int f, std::int64_t x, std::int64_t y) const noexcept;
    [[nodiscard]] std::int64_t field(std::int64_t x, std::int64_t y) const noexcept;

private:
    std::int64_t n_ = 0, lattice_ = 0, nodes_ = 0;  // nodes_ per axis
    std::vector<RockSite> sites_;
    std::vector<std::int64_t> node_[2];
    std::array<std::int64_t, 400> s_{};
};

// 5.3: the stored layer F and the number of cells the speckle pass changed.
struct RockLayer {
    std::vector<std::uint16_t> values;  // n * n
    std::int64_t speckle_cells = 0;
};
[[nodiscard]] RockLayer rock_layer(std::uint64_t seed, std::int64_t n, std::uint32_t threads = 1);
[[nodiscard]] RockLayer rock_layer(const RockGeometry& g, std::uint32_t threads = 1);
// 5.3 on a given raw field R (n * n), for tests.
[[nodiscard]] RockLayer rock_speckle(std::span<const std::uint16_t> raw, std::int64_t n);

// --- 6 and 7: rows ------------------------------------------------------------------------------
// 2: the rock cell mask (1 rock, 0 not) from the layers elevation (i16) and
// water (u8), n * n.
[[nodiscard]] std::vector<std::uint8_t> rock_cells_mask(std::span<const std::int16_t> elevation,
                                                        std::span<const std::uint8_t> water, std::int64_t n,
                                                        const RockTuning& t);
// 6.2: the mid-rank of v among the members, which must be ascending.
[[nodiscard]] std::int64_t rock_mid_rank(std::span<const std::int64_t> sorted_members, std::int64_t v);
// 6.3: the weighted pick; FatalError when the total is not positive.
[[nodiscard]] int rock_pick(std::span<const std::int64_t> weights, std::uint64_t h);
// 6.4 step 3.
[[nodiscard]] std::int64_t rock_density(std::int64_t u, const RockTuning& t) noexcept;

struct RockInput {
    std::uint64_t seed = 0;
    std::int64_t n = 0;
    std::span<const std::uint16_t> layer;      // F
    std::span<const std::int16_t> elevation;  // n * n
    std::span<const std::uint8_t> water;
    std::span<const std::uint8_t> ore;
};
struct RockRows {
    std::vector<db::RockDistrictTableRow> rows;  // ids 1 .. L^2
    std::int64_t floor_applied = 0;
};
// 6.1 to 7: every row.
[[nodiscard]] RockRows rock_districts(const RockInput& in, const RockTuning& t);

// --- 11: reader checks RK0 to RK6 -----------------------------------------------------------------
struct RockCheckWorld {
    std::uint64_t seed = 0;
    std::int64_t n = 0;
    bool rock_ran = false;
    RockMeta meta;                   // when rock_ran
    const db::LayerGrid* layer = nullptr;  // rock_district, nullptr when absent
    const db::LayerGrid* elevation = nullptr;
    const db::LayerGrid* water = nullptr;
    const db::LayerGrid* ore = nullptr;
};
[[nodiscard]] std::optional<std::string> rock_tables_problem(std::span<const db::RockDistrictTableRow> rows,
                                                             const RockCheckWorld& world);

// --- template definition ----------------------------------------------------------------------
namespace rock_detail {
[[nodiscard]] std::optional<std::int64_t> parse_canonical_i64(const std::optional<std::string>& text);
}

template <class MetaFn>
RockMeta rock_tuning_from_meta(const MetaFn& meta) {
    RockMeta r;
    for (std::size_t k = 0; k < ROCK_FIELD_COUNT; ++k) {
        const std::string key = rock_meta_key(k);
        const std::optional<std::int64_t> v = rock_detail::parse_canonical_i64(meta(key));
        if (!v || *v < rock_fields()[k].min || *v > rock_fields()[k].max) {
            r.bad_key = key;
            return r;
        }
        set_rock_field(r.tuning, k, *v);
    }
    const std::string keys[3] = {std::string(ROCK_META_LATTICE), std::string(ROCK_META_SPECKLE),
                                 std::string(ROCK_META_FLOOR)};
    std::int64_t* out[3] = {&r.lattice, &r.speckle_cells, &r.floor_applied};
    for (int i = 0; i < 3; ++i) {
        const std::optional<std::int64_t> v = rock_detail::parse_canonical_i64(meta(keys[i]));
        if (!v || *v < 0) {
            r.bad_key = keys[i];
            return r;
        }
        *out[i] = *v;
    }
    return r;
}

}  // namespace worldgen::derive
