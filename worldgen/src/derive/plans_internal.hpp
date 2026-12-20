#pragma once

// P6-08: the state of one plan while it is built (plans_frame.cpp: 7 to 9;
// plans_parts.cpp: 10 to 13 and the assembly). Internal to the stage.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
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
    bool field = false;  // 8.1: a field gate (class 1, ref 0)
    std::int64_t ref = 0;
    std::vector<std::pair<std::int64_t, PlanVec>> harbours;  // (site id, quay centre in plan units), ascending id
};

struct Plot {
    std::array<PlanVec, 4> c{};
    int use = 0;
    std::int64_t ref = 0, race = 0;
    int owner = 0;  // raster mark id
    bool below = false;  // P6-08b 2: corners not all built (a hall below)
    PlanVec centre;      // square_plot's centre, axis and side
    int axis = 0;
    std::int64_t side = 0;
};

// P6-08b 7: a lot row (kind 12) before assembly.
struct LotRow {
    std::array<PlanVec, 4> c{};
    std::int64_t n = 0;       // lots in the row
    std::size_t street = 0;   // index into streets_ (or galleries_ when below)
    std::int64_t race = 0;
    bool below = false;       // P6-08c 10.10.2: a below lot row along galleries_[street]
    bool shop = false;        // P6-08c r4 10.15: a shop row (stored with width 1)
};

// P6-08c 10.4: a trunk ring before assembly.
struct TrunkRing {
    std::int64_t j = 0;
    std::vector<PlanVec> points;
};

// P6-08c 10.5: a tower before assembly; ref is an index into gates_ (use 2)
// or walls_ (use 1), made a seq at assembly.
struct Tower {
    Plot plot;
    int use = 0;
    std::size_t ref = 0;
};

// P6-08c 10.7.2: one landmark of the extended list, with its key context.
struct ExtraLandmark {
    int use = 0;
    std::int64_t side = 0, ref = 0, race = 0;
    int kg = 0;    // 26: the gate's ray
    PlanVec g{};   // 26: the gate's point G_g
    int km = 0;    // 28: the mine's bearing
};

// P6-08b: a candidate slot of 5.2 (frontage or ray) with its sort key.
struct Slot {
    Plot plot;
    std::array<std::int64_t, 4> key{};
    std::int64_t index = 0;     // generation index (the last tie-break)
    bool square_front = false;  // made from the square (5.2.1)
    std::size_t piece = 0;      // street-front: index into streets_
};

// P6-08b: one street sample in the buckets of the street-clear and fronting tests.
struct StreetSample {
    PlanVec p;
    int use = 0;
    std::int64_t width = 0;
};

// P6-08b 3: the samples of every street and tunnel part, and the fronting
// test of one plot over them (plans_access.cpp).
[[nodiscard]] std::vector<std::vector<PlanVec>> reach_samples(std::span<const PlanShape> parts);
[[nodiscard]] PlanReach plot_reach(std::span<const PlanShape> parts, const std::vector<std::vector<PlanVec>>& samples,
                                   std::size_t plot, PlanVec c, std::int64_t front_m);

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
    // P6-08b 4.1
    void recentre();
    [[nodiscard]] std::int64_t fill_now() const noexcept;
    [[nodiscard]] static bool inside_star(PlanVec c, const std::array<PlanVec, 16>& v, PlanVec p) noexcept;
    [[nodiscard]] bool inside(PlanVec p) const noexcept { return inside_star(c_, v_, p); }
    [[nodiscard]] bool built(PlanVec p) const noexcept { return inside_star(c_, w_, p); }
    // 8, 9
    void build_ring();
    [[nodiscard]] bool shore_clear(int k) const noexcept;
    void field_gates();
    void walls();
    void gates();
    void streets();
    void grid();
    void bridges_from(std::size_t first_street);
    [[nodiscard]] std::int64_t main_width(int cls) const noexcept;
    void store_street(const std::vector<PlanVec>& pts, bool closed, int use, std::int64_t width, std::int64_t ref);
    [[nodiscard]] std::vector<PlanVec> walk_main(PlanVec g, int ray) const;
    [[nodiscard]] bool entry_gate_on(int ray) const noexcept;
    // 9.4
    void lanes();
    [[nodiscard]] bool plot_clear(PlanVec q, std::int64_t w) const noexcept;
    [[nodiscard]] bool in_core(PlanVec p) const noexcept { return inside_star(c_, k_, p); }
    // 10, 11
    [[nodiscard]] bool reserved_cell_at(PlanVec p) const noexcept;
    [[nodiscard]] bool in_any_plot(PlanVec p) const noexcept;
    void mark_lines(std::size_t first_street, std::size_t first_bridge);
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
    bool place_slot(int use, std::int64_t side, std::int64_t ref, std::int64_t race,
                    std::span<const std::int64_t> rhos);
    bool place_at_square(std::int64_t side, std::int64_t ref, std::int64_t race);
    // P6-08b 5 to 7 (plans_access.cpp)
    void index_streets();
    void index_line(const Line& l);
    [[nodiscard]] bool street_clear(const std::array<PlanVec, 4>& q) const;
    // Integration reading R-3 (lead ruling L-B6): no integer point of the closed
    // quadrilateral is wet (plan_wet, the 3D track's rule).
    [[nodiscard]] bool dry_1m(const std::array<PlanVec, 4>& q) const;
    [[nodiscard]] bool fronts_uses(const std::array<PlanVec, 4>& q, unsigned mask) const;
    [[nodiscard]] const Plot* square_now() const noexcept;
    [[nodiscard]] bool fronts_square_now(const std::array<PlanVec, 4>& q) const;
    [[nodiscard]] bool fronts_piece(const Slot& s) const;
    [[nodiscard]] bool fronts_class(const std::array<PlanVec, 4>& q, int use) const;
    [[nodiscard]] bool slot_fits(Plot& p, bool below_ok) const;
    [[nodiscard]] std::int64_t gate_dist(std::int64_t beta) const noexcept;
    [[nodiscard]] std::array<std::int64_t, 4> frontage_key(int use, PlanVec s, bool square_front,
                                                           std::int64_t index) const;
    [[nodiscard]] std::array<std::int64_t, 4> ray_key(int use, PlanVec s, std::int64_t rho, int k) const;
    [[nodiscard]] std::vector<Slot> frontage_slots(int use, std::int64_t a, unsigned mask, bool square_front) const;
    [[nodiscard]] std::optional<Line> find_access(const Plot& p, unsigned mask, bool square_target) const;
    [[nodiscard]] std::optional<Line> find_tunnel(const Plot& p) const;
    void commit_plot(Plot p, int use, std::int64_t ref, std::int64_t race, std::optional<Line> lane,
                     std::optional<Line> tunnel);
    bool place_frontage(int use, std::int64_t a, std::int64_t ref, std::int64_t race);
    bool place_rays(int use, std::int64_t a, std::int64_t ref, std::int64_t race, std::span<const std::int64_t> rhos,
                    unsigned lane_mask);
    void floor_square(bool after_cut);
    bool floor_steps(std::span<const std::int64_t> sizes, bool at_centre);
    bool try_floor_slot(Slot& s);
    void cut_main_streets(const Plot& seat);
    void landmarks_b();
    void civic();
    void lots();
    [[nodiscard]] std::int64_t district_race(PlanVec p) const;
    void sector_races();
    void reach_counts();
    // P6-08c 10
    void needle_cap();
    // P6-08c r5 10.16: the sliver test and its ladder (plans_frame.cpp)
    void cap_rays();  // 10.9's cap on the current rays when its condition holds; never undone, not counted
    [[nodiscard]] bool sliver_passes() const noexcept;
    [[nodiscard]] bool placeable(PlanVec p, bool relaxed) const noexcept;
    void rays_floor(std::int64_t rf);
    [[nodiscard]] int link_gate() const;  // the link gate's ray, -1 when no gate is valid
    [[nodiscard]] bool needs_link() const noexcept;
    void sliver_ladder();
    void court_and_gate_only();
    [[nodiscard]] std::optional<std::vector<PlanVec>> l_street(PlanVec g) const;
    void towers();
    [[nodiscard]] bool try_tower(Plot p, int use, std::size_t ref, int own_gate);
    [[nodiscard]] std::int64_t band(PlanVec s, bool square_front) const noexcept;
    [[nodiscard]] std::vector<ExtraLandmark> extra_landmarks(std::int64_t seat_civ) const;
    // P6-08c r4 10.7.4 to 10.7.6, 10.14, 10.15
    [[nodiscard]] bool has_governing() const noexcept;
    bool governing_search(int use, std::int64_t a, std::int64_t ref, std::int64_t race);
    bool governing_last_resort(int use, std::int64_t ref, std::int64_t race);
    void great_and_gov();
    void guild_halls();
    void shop_rows();
    void arcs();
    void galleries();
    void lay_rows(const std::vector<PlanVec>& points, std::int64_t width, std::int64_t line_key, bool below,
                  std::size_t line);
    [[nodiscard]] bool lot_fits(const Plot& lot, int cur, bool below, const std::vector<PlanVec>& line_samples,
                                std::int64_t width) const;
    [[nodiscard]] bool trunk_free(PlanVec p) const;
    void trunk_mark(PlanVec p);
    void trunk_rings();
    [[nodiscard]] bool dwelling_floor_once();
    // P6-08c lead ruling L-C16: room for a missing floor (the governing building, a dwelling)
    void floors_with_room();
    [[nodiscard]] bool room_victim(bool full);
    [[nodiscard]] bool removable(const Plot& v) const;
    void remove_plot(std::size_t at);
    bool governing_room_resort(int use, std::int64_t ref, std::int64_t race);
    [[nodiscard]] bool gallery_clear(const Plot& p) const;
    void loops();
    void terraces();
    [[nodiscard]] std::int64_t dwellings_now() const noexcept;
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
    std::vector<std::uint8_t> nb_old_;  // r5 10.16.2: neighbours_[i] is an old ruin for s
    struct DiscNb {
        PlanVec o;
        std::int64_t r = 0;
        bool old = false;
    };
    std::vector<DiscNb> discs_;  // r5 10.16.2 test 4: plans whose nominal disc a candidate can reach
    std::int64_t burial_tomb_ = 0;
    std::int64_t burial_cell_ = -1;

    PlanResult out_;
    PlanVec c_;
    bool has_centre_ = false;
    int k0_ = 0;
    std::vector<Gate> gates_;
    std::array<std::int64_t, 16> wk_{}, r_{}, b_{};  // walked, after spikes, build ring
    std::array<PlanVec, 16> v_{}, w_{}, k_{};         // footprint, build ring, core
    std::size_t grid_first_ = 0;                       // index of the first grid street in streets_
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
    // P6-08b
    bool frontage_ = false;   // tuning frontage = 1
    bool below_kit_ = false;  // founder kit above < 1000 and tunnel > 0 (2)
    std::vector<Line> access_;   // access lanes (use 6), ref = the served plot's owner id
    std::vector<Line> tunnels_;  // hall tunnels (kind 11), ref = the served plot's owner id
    std::vector<LotRow> lots_;
    std::vector<std::int64_t> sector_race_;  // race of sector j (12), empty with no sectors
    std::int64_t sectors_ = 0;
    std::int64_t sb_half_ = 0, sb_side_ = 0;  // street sample buckets of 16 m about C
    std::vector<std::vector<StreetSample>> sbuckets_;
    // P6-08c
    std::array<std::int64_t, 16> nominal_{};  // R_k of 7.3 (a capped ray counts as cut, 10.9)
    std::int64_t above_ = 1000;               // a_s of 10.2 (a), the kit's above otherwise
    bool gate_only_ = false;                  // 10.2 (b)
    std::int64_t form_ = FORM_NONE;           // r4 10.2 (d)
    std::vector<int> lane_rays_;              // rays of the kept lanes (10.3 spokes)
    std::vector<Line> loops_, galleries_;     // tunnels of uses 2 (ref = P's owner) and 3
    std::vector<TrunkRing> trunks_;
    std::vector<Tower> towers_;
    std::vector<std::pair<std::int64_t, std::vector<PlanVec>>> terraces_;  // (j, points)
    int key_kg_ = 0, key_km_ = 0;  // the key context of uses 26 and 28
    int gov_pending_ = 0;          // L-C16: use 30 or 31 that 10.7.4 or 10.7.5 did not place (frontage 1), 0 none
    // r5 10.16
    bool skip_old_ = false;         // the allowed test leaves out the old ruins for s (modes R and F)
    std::int64_t grade_m_ = 1000;   // mode G(m): the grade test's multiplier per mille
    int link_ray_ = -1;             // the stored link's gate ray, -1 none
    PlanVec key_g_{};
};

template <class Pred>
bool Builder::plot_points_all(const Plot& p, const Pred& pred) const {
    std::int64_t lx = p.c[0].x, hx = lx, ly = p.c[0].y, hy = ly;
    for (const PlanVec v : p.c) {
        lx = std::min(lx, v.x);
        hx = std::max(hx, v.x);
        ly = std::min(ly, v.y);
        hy = std::max(hy, v.y);
    }
    const std::int64_t lo_i = std::max(-m2_, plan_div(lx - c_.x + 1, 2)), hi_i = std::min(m2_, plan_div(hx - c_.x, 2));
    const std::int64_t lo_j = std::max(-m2_, plan_div(ly - c_.y + 1, 2)), hi_j = std::min(m2_, plan_div(hy - c_.y, 2));
    for (std::int64_t j = lo_j; j <= hi_j; ++j) {
        for (std::int64_t i = lo_i; i <= hi_i; ++i) {
            const PlanVec q = c_ + PlanVec{2 * i, 2 * j};
            if (plan_in_quad(p.c, q) && !pred(ri(i, j), q)) {
                return false;
            }
        }
    }
    return true;
}

}  // namespace worldgen::derive::plans_detail
