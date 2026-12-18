#pragma once

// P6-08: the state of one plan while it is built (plans_frame.cpp: 7 to 9;
// plans_parts.cpp: 10 to 13 and the assembly). Internal to the stage.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "worldgen/derive/plans.hpp"

namespace worldgen::derive::plans_detail {

// Samples of a polyline (8) and the sample index of each vertex.
struct Sampled {
    std::vector<PlanVec> samples;
    std::vector<std::size_t> vertex_index;  // one per input point
};
[[nodiscard]] Sampled sample_polyline(std::span<const PlanVec> points);

// One stored line: a street (kind 5) or a bridge (kind 6) or a wall run (3).
struct Line {
    std::vector<PlanVec> points;
    int use = 0;
    std::int64_t width = 0, ref = 0, race = 0;
};

struct Gate {
    int ray = 0;
    int cls = 0;
    std::int64_t ref = 0;
    std::vector<std::pair<std::int64_t, PlanVec>> harbours;  // (site id, quay centre in plan units), ascending id
};

struct Plot {
    std::array<PlanVec, 4> c{};
    int use = 0;
    std::int64_t ref = 0, race = 0;
    int owner = 0;  // raster mark id
};

class Builder {
public:
    Builder(const PlanInputs& in, const PlanPrepass& pre, std::size_t k);
    [[nodiscard]] PlanResult build();

private:
    // 6, at plan units
    [[nodiscard]] std::int64_t h(PlanVec p) const noexcept;
    [[nodiscard]] bool open_water(PlanVec p) const noexcept;
    [[nodiscard]] bool river(PlanVec p) const noexcept;
    [[nodiscard]] bool wet(PlanVec p) const noexcept { return open_water(p) || river(p); }
    [[nodiscard]] bool in_map(PlanVec p) const noexcept;
    [[nodiscard]] bool allowed(PlanVec p) const noexcept;
    // 7
    bool find_centre();
    void entries();
    void rays();
    [[nodiscard]] static bool inside_star(PlanVec c, const std::array<PlanVec, 16>& v, PlanVec p) noexcept;
    [[nodiscard]] bool inside(PlanVec p) const noexcept { return inside_star(c_, v_, p); }
    [[nodiscard]] bool built(PlanVec p) const noexcept { return inside_star(c_, w_, p); }
    // 8, 9
    void build_ring();
    void walls();
    void gates();
    void streets();
    void bridges();
    [[nodiscard]] std::int64_t main_width(int cls) const noexcept;
    void store_street(const std::vector<PlanVec>& pts, bool closed, int use, std::int64_t width, std::int64_t ref);
    [[nodiscard]] std::vector<PlanVec> walk_main(PlanVec g) const;
    // 10, 11
    void raster();
    [[nodiscard]] std::size_t ri(std::int64_t i, std::int64_t j) const noexcept;
    void mark_disc(PlanVec q, std::int64_t w);
    [[nodiscard]] bool free_at(std::size_t r) const noexcept;
    template <class Pred>
    [[nodiscard]] bool plot_points_all(const Plot& p, const Pred& pred) const;
    void mark_plot(const Plot& p, int owner);
    void unmark_plot(int owner);
    [[nodiscard]] static Plot square_plot(PlanVec centre, std::int64_t side, int axis);
    [[nodiscard]] bool square_fits(const Plot& p) const;
    void square();
    void landmarks();
    bool place_slot(int use, std::int64_t side, std::int64_t ref, std::int64_t race);
    // 12, 13
    void districts();
    void quays_and_landings();
    void row_values();
    void add_part(int kind, int use, std::int64_t race, std::int64_t width, std::int64_t ref,
                  std::span<const PlanVec> pts);

    const PlanInputs& in_;
    const PlanPrepass& pre_;
    const PlanSettlement& ps_;
    const PlanKit& f_;  // founder kit
    const PlanKit& w_kit_;  // owner kit
    PlanVec o_;  // O_s, map metres
    std::vector<std::pair<PlanVec, std::int64_t>> neighbours_;  // (O_t, D_st)
    std::int64_t burial_tomb_ = 0;
    std::int64_t burial_cell_ = -1;

    PlanResult out_;
    PlanVec c_;
    bool has_centre_ = false;
    int k0_ = 0;
    std::vector<Gate> gates_;
    std::array<std::int64_t, 16> r_{}, b_{};
    std::array<PlanVec, 16> v_{}, w_{};
    std::int64_t sq_ = 0;  // nominal square side (0 none)
    std::vector<Line> walls_, streets_, bridges_;
    std::vector<std::int64_t> street_seq_;  // seq of each stored street
    // raster
    std::int64_t m2_ = 0, side_ = 0;
    std::vector<std::uint8_t> r_inside_, r_dry_, r_reserved_, r_mark_;
    std::vector<int> r_plot_;
    std::vector<Plot> plots_;  // placement order (the square removed when the seat takes its place)
    int next_owner_ = 1;
    int square_owner_ = 0;
};

}  // namespace worldgen::derive::plans_detail
