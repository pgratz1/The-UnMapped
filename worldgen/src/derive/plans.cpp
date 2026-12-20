// Stage P6-08 plans (spec docs/specs/p6-08-settlement-plans.md 3, 4, 5, 14
// to 16): the kit and tuning fields, the meta keys, the point blobs, D16, the
// pre-pass, the run over every plan in id order and the stage.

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
#include "worldgen/core/math.hpp"
#include "worldgen/core/parallel.hpp"
#include "worldgen/data/schema.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/plans.hpp"
#include "worldgen/derive/routes.hpp"
#include "worldgen/derive/sites.hpp"
#include "worldgen/inspect/route_index.hpp"
#include "worldgen/stages/plans.hpp"
#include "worldgen/stages/sites.hpp"

namespace worldgen::derive {

namespace {

constexpr std::array<std::string_view, PLAN_KINDS> KIND_NAMES = {"hamlet", "village", "town", "city", "fortress"};

std::array<PlanFieldSpec, PLAN_KIT_FIELD_COUNT> make_kit_fields() {
    std::array<PlanFieldSpec, PLAN_KIT_FIELD_COUNT> f;
    std::size_t k = 0;
    const auto add = [&f, &k](std::string name, std::int64_t lo, std::int64_t hi) {
        f[k++] = PlanFieldSpec{std::move(name), lo, hi};
    };
    add("size", 100, 1500);
    for (int i = 0; i < 16; ++i) {
        add("ray_" + db::format_i64(i), 100, 2000);
    }
    add("jitter", 0, 500);
    add("max_grade", 50, 3000);
    add("above", 50, 1000);
    add("weave", 0, 1);
    add("ring", 0, 900);
    add("grid", 0, 64);
    add("street", 2, 12);
    add("wall_kind", 0, 4);
    add("walled", 0, 31);
    add("wall_inset", 0, 16);
    add("core", 100, 900);
    add("home_use", 2, 8);
    add("clear", 0, 1000);
    add("thin", 0, 96);
    add("square", 0, 2000);
    add("lanes", 0, 8);
    // P6-08b 12: optional, absent values give the 0.54.0 rule.
    const auto opt = [&f, &k](std::string name, std::int64_t lo, std::int64_t hi, std::int64_t absent) {
        f[k++] = PlanFieldSpec{std::move(name), lo, hi, true, absent, false};
    };
    opt("lot_w", 0, 24, 0);
    opt("lot_d", 4, 32, 12);
    for (int i = 1; i <= 6; ++i) {
        opt("civic_" + db::format_i64(i), 0, 23, 0);
    }
    opt("tunnel", 0, 8, 0);
    // P6-08c 12: optional, absent values give the 0.55.0 rule. A range with a
    // gap ("0, 1000 to 20000") is the loader's 0..max; plan_kit_values refuses
    // the gap.
    opt("terrace_mm", 0, 20000, 0);
    opt("gate_only_mm", 0, 100000, 0);
    opt("gate_only_m", 4, 32, 8);
    opt("court_m2k", 0, 2000, 0);
    opt("court_max", 100, 950, 950);
    opt("galleries", 0, 16, 0);
    opt("arc", 0, 900, 0);
    opt("arc_2", 0, 900, 0);
    opt("tunnel_loops", 0, 1, 0);
    opt("trunk_gap_m", 0, 32, 0);
    opt("trunk_m", 1, 8, 2);
    opt("tower_every", 0, 8, 0);
    opt("tower_m", 4, 12, 6);
    opt("grid_main", 0, 1, 0);
    opt("veil_m", 0, 200, 0);
    opt("veil_welcome_m", 0, 1000, 0);
    opt("lot_vary", 0, 8, 0);
    opt("great", 0, 6, 0);
    opt("great_m", 6, 48, 16);
    // P6-08c r4 12
    opt("gov_m", 6, 48, 12);
    opt("guild_halls", 0, 1, 0);
    opt("shops", 0, 1, 0);
    if (k != PLAN_KIT_FIELD_COUNT) {
        fatal("plans: the kit field table does not hold 64 fields");
    }
    return f;
}

std::int64_t* kit_ptr(PlanKit& t, std::size_t k) noexcept {
    if (k == 0) return &t.size;
    if (k <= 16) return &t.ray[k - 1];
    std::int64_t* const rest[16] = {&t.jitter, &t.max_grade, &t.above,     &t.weave,  &t.ring,
                                    &t.grid,   &t.street,    &t.wall_kind, &t.walled, &t.wall_inset,
                                    &t.core,   &t.home_use,  &t.clear,     &t.thin,   &t.square,
                                    &t.lanes};
    if (k - 17 < 16) return rest[k - 17];
    k -= 33;
    if (k == 0) return &t.lot_w;
    if (k == 1) return &t.lot_d;
    if (k < 8) return &t.civic[k - 2];
    if (k == 8) return &t.tunnel;
    k -= 9;
    std::int64_t* const c19[19] = {&t.terrace_mm, &t.gate_only_mm, &t.gate_only_m, &t.court_m2k,   &t.court_max,
                                   &t.galleries,  &t.arc,          &t.arc_2,       &t.tunnel_loops, &t.trunk_gap_m,
                                   &t.trunk_m,    &t.tower_every,  &t.tower_m,     &t.grid_main,   &t.veil_m,
                                   &t.veil_welcome_m, &t.lot_vary, &t.great,       &t.great_m};
    if (k < 19) return c19[k];
    k -= 19;
    std::int64_t* const r4[3] = {&t.gov_m, &t.guild_halls, &t.shops};  // P6-08c r4
    return k < 3 ? r4[k] : nullptr;
}

std::array<PlanFieldSpec, PLANS_FIELD_COUNT> make_plans_fields() {
    std::array<PlanFieldSpec, PLANS_FIELD_COUNT> f;
    std::size_t k = 0;
    const auto add = [&f, &k](std::string name, std::int64_t lo, std::int64_t hi) {
        f[k++] = PlanFieldSpec{std::move(name), lo, hi};
    };
    for (const std::string_view n : KIND_NAMES) {
        add("r_min_" + std::string(n), 4, 200);
        add("r_max_" + std::string(n), 4, 200);
    }
    add("area_m2", 1, 100);
    add("ray_cap", 1000, 1500);
    add("gap_m", 2, 32);
    add("step_m", 4, 16);
    for (const std::string_view n : KIND_NAMES) {
        add("sectors_" + std::string(n), 0, 8);
    }
    for (const std::string_view n : KIND_NAMES) {
        add("square_" + std::string(n), 0, 60);
    }
    for (const std::string_view n : KIND_NAMES) {
        add("seat_" + std::string(n), 0, 60);
    }
    add("temple_m", 6, 48);
    add("guild_m", 6, 48);
    add("order_m", 6, 48);
    add("library_m", 6, 48);
    add("slot_1", 100, 900);
    add("slot_2", 100, 900);
    add("slot_3", 100, 900);
    add("wall_m", 1, 8);
    add("ring_min_m", 0, 200);
    add("grid_min_run", 2, 40);
    add("reach_m", 0, 200);
    for (int i = 1; i <= 11; ++i) {
        add("river_hw_" + db::format_i64(i), 0, 32000);
    }
    for (int i = 1; i <= 3; ++i) {
        add("decay_years_" + db::format_i64(i), 0, 100000);
    }
    for (int i = 1; i <= 4; ++i) {
        add("decay_inner_" + db::format_i64(i), 0, 1000);
    }
    for (int i = 1; i <= 4; ++i) {
        add("decay_outer_" + db::format_i64(i), 0, 1000);
    }
    add("floor_walled", 0, 1);
    for (const std::string_view n : KIND_NAMES) {
        add("gates_min_" + std::string(n), 0, 8);
    }
    add("river_step_mm", 0, 100000);
    add("turn_mm", 0, 10000);
    add("straight_m", 0, 64);
    add("spike", 0, 2000);
    add("grid_river_stop", 0, 1);
    add("landmark_search", 0, 1);
    // P6-08b 13: optional, absent values give the 0.54.0 rule.
    const auto opt = [&f, &k](std::string name, std::int64_t lo, std::int64_t hi, std::int64_t absent,
                              bool off = false) { f[k++] = PlanFieldSpec{std::move(name), lo, hi, true, absent, off}; };
    opt("frontage", 0, 1, 0);
    opt("front_m", 1, 8, 3);
    opt("front_step_m", 2, 16, 4);
    opt("access_max_m", 0, 64, 0);
    for (const std::string_view n : KIND_NAMES) {
        opt("square_floor_" + std::string(n), 0, 60, 0);
    }
    for (const std::string_view n : KIND_NAMES) {
        opt("civic_" + std::string(n), 0, 6, 0);
    }
    for (const std::string_view n : {"market_m", "hall_m", "inn_m", "well_m", "smithy_m", "granary_m", "wayshrine_m"}) {
        opt(std::string(n), 6, 48, 6);
    }
    opt("sliver_permille", 0, 1000, 0);
    opt("centre_step_m", 4, 32, 16);
    opt("centre_max_m", 48, 128, 48);
    opt("gate_shore_m", 16, 64, 16);  // absent 16 (4.2; integration R-8: 16 is the 0.54.0 point test)
    opt("lot_run_max", 1, 32, 8);
    // P6-08c 13: optional, absent values give the 0.55.0 rule.
    opt("terrace_max", 0, 16, 0);
    opt("trunk_keep", 0, 1000, 0);
    for (const std::string_view n : {"shrine_m", "sanctum_m", "harbour_m", "mine_m", "chapter_m"}) {
        opt(std::string(n), 6, 48, 6);
    }
    opt("chapter_max", 0, 8, 0);
    for (const std::string_view n : KIND_NAMES) {
        opt("great_" + std::string(n), 0, 1, 0);
    }
    opt("seat_near_permille", 0, 1000, 0);
    opt("needle_permille", 0, 10000, 0);  // 0 or 1000 to 10000: plans_values refuses the gap
    opt("needle_floor_m", 4, 64, 16);
    opt("dwelling_floor", 0, 1, 0);
    // P6-08c r4 13
    for (const std::string_view n : KIND_NAMES) {
        opt("gov_" + std::string(n), 0, 1, 0);
    }
    for (const std::string_view n : KIND_NAMES) {
        opt("guild_halls_" + std::string(n), 0, 4, 0);
    }
    for (const std::string_view n : KIND_NAMES) {
        opt("guild_halls_max_" + std::string(n), 0, 8, 0);
    }
    opt("guild_hall_pop", 500, 20000, 3000);
    opt("guild_hall_m", 6, 48, 6);
    opt("shop_m", 0, 200, 0);
    for (const std::string_view n : KIND_NAMES) {
        opt("shops_" + std::string(n), 0, 8, 0);
    }
    // P6-08c r5 13 (10.16); the two-part ranges "0, lo..hi" are the loader's 0..hi, plans_values refuses the gap.
    opt("sliver_fill_permille", 0, 1000, 0);
    for (const std::string_view n : KIND_NAMES) {
        opt("sliver_across_" + std::string(n), 0, 200, 0);
    }
    opt("sliver_move_max_m", 0, 400, 0);
    opt("sliver_grade_max", 0, 10000, 0);
    opt("sliver_old_ruins", 0, 1, 0);
    opt("sliver_floor_permille", 0, 1000, 0);
    if (k != PLANS_FIELD_COUNT) {
        fatal("plans: the tuning field table does not hold 150 fields");
    }
    return f;
}

std::int64_t* plans_ptr(PlansTuning& t, std::size_t k) noexcept {
    if (k < 10) return k % 2 == 0 ? &t.r_min[k / 2] : &t.r_max[k / 2];
    k -= 10;
    std::int64_t* const four[4] = {&t.area_m2, &t.ray_cap, &t.gap_m, &t.step_m};
    if (k < 4) return four[k];
    k -= 4;
    if (k < 5) return &t.sectors[k];
    k -= 5;
    if (k < 5) return &t.square[k];
    k -= 5;
    if (k < 5) return &t.seat[k];
    k -= 5;
    std::int64_t* const lm[4] = {&t.temple_m, &t.guild_m, &t.order_m, &t.library_m};
    if (k < 4) return lm[k];
    k -= 4;
    if (k < 3) return &t.slot[k];
    k -= 3;
    std::int64_t* const more[4] = {&t.wall_m, &t.ring_min_m, &t.grid_min_run, &t.reach_m};
    if (k < 4) return more[k];
    k -= 4;
    if (k < 11) return &t.river_hw[k];
    k -= 11;
    if (k < 3) return &t.decay_years[k];
    k -= 3;
    if (k < 4) return &t.decay_inner[k];
    k -= 4;
    if (k < 4) return &t.decay_outer[k];
    k -= 4;
    if (k == 0) return &t.floor_walled;
    k -= 1;
    if (k < 5) return &t.gates_min[k];
    k -= 5;
    std::int64_t* const r3[6] = {&t.river_step_mm, &t.turn_mm, &t.straight_m, &t.spike, &t.grid_river_stop,
                                 &t.landmark_search};
    if (k < 6) return r3[k];
    k -= 6;
    std::int64_t* const b4[4] = {&t.frontage, &t.front_m, &t.front_step_m, &t.access_max_m};
    if (k < 4) return b4[k];
    k -= 4;
    if (k < 5) return &t.square_floor[k];
    k -= 5;
    if (k < 5) return &t.civic[k];
    k -= 5;
    if (k < 7) return &t.civic_m[k];
    k -= 7;
    std::int64_t* const b5[5] = {&t.sliver_permille, &t.centre_step_m, &t.centre_max_m, &t.gate_shore_m,
                                 &t.lot_run_max};
    if (k < 5) return b5[k];
    k -= 5;
    if (k < 2) return k == 0 ? &t.terrace_max : &t.trunk_keep;
    k -= 2;
    if (k < 5) return &t.more_m[k];
    k -= 5;
    if (k == 0) return &t.chapter_max;
    k -= 1;
    if (k < 5) return &t.great[k];
    k -= 5;
    std::int64_t* const c4[4] = {&t.seat_near_permille, &t.needle_permille, &t.needle_floor_m, &t.dwelling_floor};
    if (k < 4) return c4[k];
    k -= 4;
    // P6-08c r4 13
    if (k < 5) return &t.gov[k];
    k -= 5;
    if (k < 5) return &t.guild_halls[k];
    k -= 5;
    if (k < 5) return &t.guild_halls_max[k];
    k -= 5;
    std::int64_t* const r4[3] = {&t.guild_hall_pop, &t.guild_hall_m, &t.shop_m};
    if (k < 3) return r4[k];
    k -= 3;
    if (k < 5) return &t.shops[k];
    k -= 5;
    // P6-08c r5 13
    if (k == 0) return &t.sliver_fill_permille;
    k -= 1;
    if (k < 5) return &t.sliver_across[k];
    k -= 5;
    std::int64_t* const r5[4] = {&t.sliver_move_max_m, &t.sliver_grade_max, &t.sliver_old_ruins,
                                 &t.sliver_floor_permille};
    return k < 4 ? r5[k] : nullptr;
}

void put_varint(std::vector<std::uint8_t>& out, std::uint64_t v) {
    while (v >= 0x80U) {
        out.push_back(static_cast<std::uint8_t>((v & 0x7FU) | 0x80U));
        v >>= 7U;
    }
    out.push_back(static_cast<std::uint8_t>(v));
}

std::uint64_t zigzag(std::int64_t a) noexcept {
    return a >= 0 ? static_cast<std::uint64_t>(a) * 2U : static_cast<std::uint64_t>(-(a + 1)) * 2U + 1U;
}

std::int64_t unzigzag(std::uint64_t z) noexcept {
    return (z & 1U) == 0U ? static_cast<std::int64_t>(z >> 1U) : -static_cast<std::int64_t>(z >> 1U) - 1;
}

// Minimal LEB128; nullopt when truncated, over 10 bytes or not minimal.
std::optional<std::uint64_t> get_varint(std::span<const std::uint8_t> blob, std::size_t& at) {
    std::uint64_t v = 0;
    for (unsigned shift = 0; shift < 64U; shift += 7U) {
        if (at >= blob.size()) {
            return std::nullopt;
        }
        const std::uint8_t b = blob[at++];
        v |= std::uint64_t{b & 0x7FU} << shift;
        if ((b & 0x80U) == 0U) {
            if (b == 0U && shift > 0U) {
                return std::nullopt;  // not minimal
            }
            return v;
        }
    }
    return std::nullopt;
}

}  // namespace

namespace plans_detail {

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

}  // namespace plans_detail

std::int64_t plan_isqrt(std::int64_t v) noexcept {
    return v <= 0 ? 0 : static_cast<std::int64_t>(isqrt_u64(static_cast<std::uint64_t>(v)));
}

PlanVec plan_off(std::int64_t r, std::int64_t k) noexcept {
    const std::size_t d = plan_dir(k);
    return PlanVec{plan_rnd(r * D16_DX[d], 1024), plan_rnd(r * D16_DY[d], 1024)};
}

int plan_bearing(PlanVec v) noexcept {
    int best = 0;
    std::int64_t best_dot = 0;
    for (int k = 0; k < 16; ++k) {
        const std::int64_t dot = v.x * D16_DX[static_cast<std::size_t>(k)] + v.y * D16_DY[static_cast<std::size_t>(k)];
        if (k == 0 || dot > best_dot) {
            best = k;
            best_dot = dot;
        }
    }
    return best;
}

// --- 14 ------------------------------------------------------------------------------------

const std::array<PlanFieldSpec, PLAN_KIT_FIELD_COUNT>& plan_kit_fields() {
    static const std::array<PlanFieldSpec, PLAN_KIT_FIELD_COUNT> fields = make_kit_fields();
    return fields;
}

std::int64_t plan_kit_field(const PlanKit& k, std::size_t i) noexcept {
    PlanKit copy = k;
    const std::int64_t* p = kit_ptr(copy, i);
    return p != nullptr ? *p : 0;
}

void set_plan_kit_field(PlanKit& k, std::size_t i, std::int64_t v) noexcept {
    if (std::int64_t* p = kit_ptr(k, i)) {
        *p = v;
    }
}

std::optional<std::string> plan_kit_values_problem(const PlanKit& k) {
    std::string out;
    const auto add = [&out](const std::string& m) { out += (out.empty() ? "" : "; ") + m; };
    if (k.grid != 0 && (k.grid < 12 || k.grid > 64)) {
        add("plan_kit: grid is not 0 or 12 to 64");
    }
    if (k.home_use != 2 && k.home_use != 6 && k.home_use != 7 && k.home_use != 8) {
        add("plan_kit: home_use is not 2, 6, 7 or 8");
    }
    // P6-08b 12
    if (k.lot_w != 0 && (k.lot_w < 4 || k.lot_w > 24)) {
        add("plan_kit: lot_w is not 0 or 4 to 24");
    }
    for (std::size_t i = 0; i < k.civic.size(); ++i) {
        const std::int64_t u = k.civic[i];
        if (u != 0 && (u < PLOT_MARKET || u > PLOT_WAYSHRINE)) {
            add("plan_kit: civic_" + db::format_i64(static_cast<std::int64_t>(i) + 1) + " is not 0 or 17 to 23");
        }
    }
    for (std::size_t i = 0; i < k.civic.size(); ++i) {
        bool twice = false;
        for (std::size_t j = 0; j < i; ++j) {
            twice = twice || (k.civic[i] != 0 && k.civic[j] == k.civic[i]);
        }
        if (twice) {
            add("plan_kit: civic uses are not distinct");
            break;
        }
    }
    if (k.tunnel != 0 && (k.tunnel < 2 || k.tunnel > 8)) {
        add("plan_kit: tunnel is not 0 or 2 to 8");
    }
    // P6-08c 12
    const auto gap = [&add](std::int64_t v, std::int64_t lo, std::int64_t hi, const std::string& name) {
        if (v != 0 && (v < lo || v > hi)) {
            add("plan_kit: " + name + " is not 0 or " + db::format_i64(lo) + " to " + db::format_i64(hi));
        }
    };
    gap(k.terrace_mm, 1000, 20000, "terrace_mm");
    gap(k.gate_only_mm, 500, 100000, "gate_only_mm");  // r4: 500 (was 2000)
    gap(k.arc, 200, 900, "arc");
    gap(k.arc_2, 200, 900, "arc_2");
    if (k.arc_2 > 0 && (k.arc == 0 || k.arc_2 == k.arc)) {
        add("plan_kit: arc_2 is not 0 with arc 0 or equal to arc");
    }
    gap(k.trunk_gap_m, 4, 32, "trunk_gap_m");
    gap(k.court_m2k, 10, 2000, "court_m2k");
    if (k.court_m2k > 0 && (k.above >= 1000 || k.court_max < k.above)) {
        add("plan_kit: court_m2k is not 0 with above 1000 or court_max below above");
    }
    if (k.galleries != 0 && k.galleries != 1 && k.galleries != 2 && k.galleries != 4 && k.galleries != 8 &&
        k.galleries != 16) {
        add("plan_kit: galleries is not 0, 1, 2, 4, 8 or 16");
    }
    if (k.galleries > 0 && !(k.above < 1000 && k.tunnel > 0 && k.lot_w > 0)) {
        add("plan_kit: galleries is not 0 for a kit without halls below and lots");
    }
    if (k.veil_m > 0 && k.veil_welcome_m < k.veil_m) {
        add("plan_kit: veil_welcome_m is not at least veil_m");
    }
    if (k.gov_m > k.great_m) {  // P6-08c r4 12
        add("plan_kit: gov_m is above great_m");
    }
    if (out.empty()) {
        return std::nullopt;
    }
    return out;
}

std::vector<PlanKit> plan_kits_from(const data::ContentSet& content) {
    std::vector<PlanKit> out;
    const data::KindContent* kind = content.find_kind(PLAN_KIT_KIND);
    if (kind == nullptr) {
        return out;
    }
    for (const data::Definition& d : kind->definitions) {  // ascending id
        PlanKit k;
        k.key = d.id;
        for (std::size_t i = 0; i < PLAN_KIT_FIELD_COUNT; ++i) {
            set_plan_kit_field(k, i, d.record.get_int(plan_kit_fields()[i].name));
        }
        out.push_back(std::move(k));
    }
    return out;
}

std::vector<std::string> plan_kits_races_problems(const data::ContentSet& content) {
    std::vector<std::string> out;
    const data::KindContent* races = content.find_kind(data::RACE_KIND);
    if (races == nullptr) {
        return out;
    }
    for (const data::Definition& d : races->definitions) {
        if (content.find(PLAN_KIT_KIND, d.id) == nullptr) {
            out.push_back("plan_kit: no kit for race '" + d.id + "'");
        }
    }
    return out;
}

// --- 15 ------------------------------------------------------------------------------------

const std::array<PlanFieldSpec, PLANS_FIELD_COUNT>& plans_fields() {
    static const std::array<PlanFieldSpec, PLANS_FIELD_COUNT> fields = make_plans_fields();
    return fields;
}

std::int64_t plans_field(const PlansTuning& t, std::size_t k) noexcept {
    PlansTuning copy = t;
    const std::int64_t* p = plans_ptr(copy, k);
    return p != nullptr ? *p : 0;
}

void set_plans_field(PlansTuning& t, std::size_t k, std::int64_t v) noexcept {
    if (std::int64_t* p = plans_ptr(t, k)) {
        *p = v;
    }
}

std::string plans_meta_key(std::size_t k) {
    return std::string(PLANS_META_PREFIX) + plans_fields().at(k).name;
}

std::optional<std::string> plans_order_problem(const PlansTuning& t) {
    std::string out;
    const auto add = [&out](const std::string& m) { out += (out.empty() ? "" : "; ") + m; };
    for (std::size_t i = 0; i < KIND_NAMES.size(); ++i) {
        if (t.r_min[i] > t.r_max[i]) {
            add("plans: r_min_" + std::string(KIND_NAMES[i]) + " is above r_max_" + std::string(KIND_NAMES[i]));
        }
    }
    if (!(t.slot[0] < t.slot[1] && t.slot[1] < t.slot[2])) {
        add("plans: slots are not ascending");
    }
    if (!(t.decay_years[0] < t.decay_years[1] && t.decay_years[1] < t.decay_years[2])) {
        add("plans: decay years are not ascending");
    }
    for (std::size_t i = 1; i < t.river_hw.size(); ++i) {
        if (t.river_hw[i] < t.river_hw[i - 1]) {
            add("plans: river half widths descend");
            break;
        }
    }
    if (t.centre_step_m > t.centre_max_m) {
        add("plans: centre_step_m is above centre_max_m");
    }
    for (std::size_t i = 0; i < KIND_NAMES.size(); ++i) {  // P6-08c r4 10.14
        if (t.guild_halls[i] > t.guild_halls_max[i]) {
            add("plans: guild_halls_" + std::string(KIND_NAMES[i]) + " is above guild_halls_max_" +
                std::string(KIND_NAMES[i]));
        }
    }
    if (t.sliver_move_max_m > 0 && t.sliver_move_max_m < t.centre_max_m) {  // P6-08c r5 13
        add("plans: sliver_move_max_m is below centre_max_m");
    }
    if (out.empty()) {
        return std::nullopt;
    }
    return out;
}

std::optional<std::string> plans_values_problem(const PlansTuning& t) {
    for (std::size_t i = 0; i < KIND_NAMES.size(); ++i) {
        if (t.sectors[i] != 0 && t.sectors[i] != 4 && t.sectors[i] != 8) {
            return "plans: sectors_" + std::string(KIND_NAMES[i]) + " is not 0, 4 or 8";
        }
    }
    if (t.spike != 0 && t.spike < 1000) {
        return "plans: spike is not 0 or 1000 to 2000";
    }
    if (t.needle_permille != 0 && t.needle_permille < 1000) {  // P6-08c 13 (impl note 2)
        return "plans: needle_permille is not 0 or 1000 to 10000";
    }
    // P6-08c r5 13: the two-part ranges
    if (t.sliver_move_max_m != 0 && t.sliver_move_max_m < 48) {
        return "plans: sliver_move_max_m is not 0 or 48..400";
    }
    if (t.sliver_grade_max != 0 && t.sliver_grade_max < 2000) {
        return "plans: sliver_grade_max is not 0 or 2000..10000";
    }
    if (t.sliver_floor_permille != 0 && t.sliver_floor_permille < 300) {
        return "plans: sliver_floor_permille is not 0 or 300..1000";
    }
    return std::nullopt;
}

PlansTuning plans_tuning_from(const data::ContentSet& content) {
    const data::Definition* d = content.find(data::DERIVE_KIND, data::DERIVE_PLANS_ID);
    if (d == nullptr) {
        fatal("plans: tuning: the content has no definition derive.plans");
    }
    PlansTuning t;
    for (std::size_t k = 0; k < PLANS_FIELD_COUNT; ++k) {
        set_plans_field(t, k, d->record.get_int(plans_fields()[k].name));
    }
    return t;
}

bool plan_use_valid(int kind, int use) noexcept {
    switch (kind) {
        case PART_FOOTPRINT:
        case PART_SURFACE:
        case PART_QUAY:
        case PART_LANDING: return use == 0;
        case PART_WALL: return use >= 1 && use <= 4;
        case PART_GATE: return use >= GATE_TRAIL && use <= GATE_FIELD;
        case PART_STREET: return use >= STREET_MAIN && use <= STREET_LINK;  // r5: 8 link
        case PART_BRIDGE: return (use >= STREET_MAIN && use <= STREET_QUAY) || use == STREET_LINK;
        case PART_PLOT: return use >= 10 && use <= PLOT_GUILD_HALL;  // P6-08c r4: 31, 32
        case PART_TUNNEL: return use >= TUNNEL_HALL && use <= TUNNEL_GALLERY;
        case PART_LOT_ROW: return use >= 1;
        case PART_TERRACE: return use == 1;
        case PART_TRUNK: return use >= 1;
        case PART_TOWER: return use == TOWER_WALL || use == TOWER_GATE;
        case PART_DISTRICT: return use == 1 || use == 2 || use == 3 || (use >= 5 && use <= 8);
        default: return false;
    }
}

// --- 4 ---------------------------------------------------------------------------------------

std::vector<std::uint8_t> encode_plan_points(std::span<const PlanVec> points) {
    std::vector<std::uint8_t> out;
    put_varint(out, points.size());
    for (std::size_t i = 0; i < points.size(); ++i) {
        const PlanVec d = i == 0 ? points[0] : points[i] - points[i - 1];
        put_varint(out, zigzag(d.x));
        put_varint(out, zigzag(d.y));
    }
    return out;
}

std::optional<std::vector<PlanVec>> decode_plan_points(std::span<const std::uint8_t> blob) {
    std::size_t at = 0;
    const std::optional<std::uint64_t> n = get_varint(blob, at);
    if (!n || *n > blob.size()) {   // n = 0 decodes to an empty list (the test notes' reading; PL3 refuses an empty part)
        return std::nullopt;
    }
    std::vector<PlanVec> out;
    out.reserve(static_cast<std::size_t>(*n));
    PlanVec p;
    constexpr std::int64_t LIM = 2147483647;
    for (std::uint64_t i = 0; i < *n; ++i) {
        const std::optional<std::uint64_t> zx = get_varint(blob, at);
        const std::optional<std::uint64_t> zy = zx ? get_varint(blob, at) : std::nullopt;
        if (!zx || !zy || *zx > 0xFFFFFFFFULL || *zy > 0xFFFFFFFFULL) {
            return std::nullopt;
        }
        p = p + PlanVec{unzigzag(*zx), unzigzag(*zy)};
        if (p.x > LIM || p.x < -LIM - 1 || p.y > LIM || p.y < -LIM - 1) {
            return std::nullopt;
        }
        out.push_back(p);
    }
    if (at != blob.size()) {
        return std::nullopt;
    }
    return out;
}

// --- 5: the pre-pass -----------------------------------------------------------------------------

namespace {

const db::CivilizationRow* find_civ(std::span<const db::CivilizationRow> civs, std::int64_t id) {
    const auto it = std::lower_bound(civs.begin(), civs.end(), id,
                                     [](const db::CivilizationRow& r, std::int64_t v) { return r.id < v; });
    return it != civs.end() && it->id == id ? &*it : nullptr;
}

const PlanKit* find_kit(std::span<const PlanKit> kits, std::int64_t race) {
    const auto it =
        std::lower_bound(kits.begin(), kits.end(), race, [](const PlanKit& k, std::int64_t v) { return k.race < v; });
    return it != kits.end() && it->race == race ? &*it : nullptr;
}

[[noreturn]] void fail(const std::string& what) {
    throw FatalError("plans: " + what);
}

}  // namespace

PlanPrepass plans_prepass(const PlanInputs& in) {
    PlanPrepass pre;
    const PlansTuning& t = in.tuning;
    const std::int64_t e = in.end_year;
    for (const db::SettlementRow& s : in.settlements) {
        const bool ever = s.founded_year <= e && (!s.ruined_year || s.founded_year < *s.ruined_year);
        if (!ever) {
            continue;
        }
        PlanSettlement p;
        p.id = s.id;
        p.plan = static_cast<std::int64_t>(pre.plans.size()) + 1;
        p.x = s.x;
        p.y = s.y;
        p.standing = !s.ruined_year;
        p.year = p.standing ? e : *s.ruined_year - 1;
        p.founded_year = s.founded_year;  // P6-08c r5 10.16.2
        p.ruined_year = s.ruined_year;
        p.kind = s.kind;
        p.population = s.population;
        p.owner = s.owner_civ;
        if (!p.standing) {
            // the census row with the largest year < ruined_year
            const auto lo = std::lower_bound(in.census.begin(), in.census.end(), std::make_pair(s.id, *s.ruined_year),
                                             [](const db::SettlementCensusRow& r, std::pair<std::int64_t, std::int64_t> k) {
                                                 return std::make_pair(r.settlement, r.year) < k;
                                             });
            if (lo != in.census.begin() && std::prev(lo)->settlement == s.id) {
                const db::SettlementCensusRow& c = *std::prev(lo);
                p.kind = c.kind;
                p.population = c.population;
                p.owner = c.owner_civ;
            }
        }
        if (p.kind < 1 || p.kind > PLAN_KINDS) {
            fail("settlement " + db::format_i64(s.id) + " has kind " + db::format_i64(p.kind));
        }
        const db::CivilizationRow* founder = s.founder_civ != 0 ? find_civ(in.civilizations, s.founder_civ) : nullptr;
        const db::CivilizationRow* owner = p.owner != 0 ? find_civ(in.civilizations, p.owner) : nullptr;
        // shares: per race the row with the largest year <= Y_s
        {
            auto it = std::lower_bound(in.settlement_races.begin(), in.settlement_races.end(), s.id,
                                       [](const db::SettlementRaceRow& r, std::int64_t v) { return r.settlement < v; });
            std::vector<std::pair<std::int64_t, std::int64_t>> last;  // (race, share), ascending race
            for (; it != in.settlement_races.end() && it->settlement == s.id; ++it) {
                if (it->year > p.year) {
                    continue;
                }
                if (!last.empty() && last.back().first == it->race) {
                    last.back().second = it->share;  // a later year of the same race (key order)
                } else {
                    auto pos = std::lower_bound(last.begin(), last.end(), std::make_pair(it->race, std::int64_t{-1}));
                    if (pos != last.end() && pos->first == it->race) {
                        pos->second = it->share;
                    } else {
                        last.insert(pos, {it->race, it->share});
                    }
                }
            }
            for (const auto& [race, share] : last) {
                if (share > 0) {
                    if (find_kit(in.kits, race) == nullptr) {
                        fail("no kit for race " + db::format_i64(race));
                    }
                    p.shares.emplace_back(race, share);
                }
            }
            std::stable_sort(p.shares.begin(), p.shares.end(), [](const auto& a, const auto& b) {
                return a.second != b.second ? a.second > b.second : a.first < b.first;
            });
        }
        // 2 (R-12): F_s and W_s, each standing in for the other when 0; both
        // 0: the first race of the shares, else the smallest race with a kit.
        if (founder != nullptr || owner != nullptr) {
            p.founder_race = founder != nullptr ? founder->race : owner->race;
            p.owner_race = owner != nullptr ? owner->race : p.founder_race;
        } else if (!p.shares.empty()) {
            p.founder_race = p.owner_race = p.shares.front().first;
        } else if (!in.kits.empty()) {
            p.founder_race = p.owner_race = in.kits.front().race;
        } else {
            fail("settlement " + db::format_i64(s.id) + " has no race with a kit");
        }
        for (const std::int64_t race : {p.founder_race, p.owner_race}) {
            if (find_kit(in.kits, race) == nullptr) {
                fail("no kit for race " + db::format_i64(race));
            }
        }
        if (p.shares.empty()) {
            p.shares.emplace_back(p.owner_race, 1000);
        }
        const auto ki = static_cast<std::size_t>(p.kind - 1);
        // min(max(.)) rather than std::clamp: a hand-made grid tuning may set
        // r_max below r_min (the data check refuses it for a data root), where
        // std::clamp is undefined and differs between standard libraries. This
        // form gives r_max there, as libstdc++ and the Python reference did.
        const std::int64_t r0 =
            std::min(std::max(plan_isqrt(p.population * t.area_m2 * 1000 / 3142), t.r_min[ki]), t.r_max[ki]);
        p.r = r0 * find_kit(in.kits, p.founder_race)->size / 1000;
        p.rcap = p.r * t.ray_cap / 1000;
        const PlanKit& w = *find_kit(in.kits, p.owner_race);
        p.walled = w.wall_kind > 0 && ((w.walled >> (p.kind - 1)) & 1) != 0;
        pre.plans.push_back(std::move(p));
    }
    // F1
    if (t.floor_walled == 1 && std::none_of(pre.plans.begin(), pre.plans.end(), [](const PlanSettlement& p) {
            return p.walled;
        })) {
        PlanSettlement* best = nullptr;
        for (PlanSettlement& p : pre.plans) {
            if (p.standing && find_kit(in.kits, p.owner_race)->wall_kind > 0 && (best == nullptr || p.r > best->r)) {
                best = &p;
            }
        }
        if (best != nullptr) {
            best->walled = true;
            pre.floor_applied = 1;
        }
    }
    // 5.4: reserved cells (the burial ground's first tomb is added per plan).
    const std::int64_t n = in.n;
    for (const db::SiteRow& r : in.sites) {
        if (r.x >= 0 && r.y >= 0 && r.x < n && r.y < n) {
            pre.reserved.emplace_back(r.y * n + r.x, r.settlement);
        }
    }
    for (const db::DerivedSiteRow& r : in.derived_sites) {
        if (r.kind != 11 && r.x >= 0 && r.y >= 0 && r.x < n && r.y < n) {
            pre.reserved.emplace_back(r.y * n + r.x, r.settlement);
        }
    }
    std::stable_sort(pre.reserved.begin(), pre.reserved.end());
    pre.reserved.erase(std::unique(pre.reserved.begin(), pre.reserved.end()), pre.reserved.end());
    return pre;
}

// --- kits and rows -----------------------------------------------------------------------------

std::vector<PlanKit> plan_kits_for_races(std::span<const PlanKit> kits, std::span<const db::RaceRow> races) {
    std::vector<PlanKit> out;
    for (const db::RaceRow& r : races) {  // ascending id
        for (const PlanKit& k : kits) {
            if (k.key == r.key) {
                PlanKit m = k;
                m.race = r.id;
                out.push_back(std::move(m));
                break;
            }
        }
    }
    return out;
}

std::vector<db::PlanKitRow> plan_kit_rows(std::span<const PlanKit> kits, std::span<const db::RaceRow> races) {
    std::vector<db::PlanKitRow> out;
    for (const PlanKit& k : plan_kits_for_races(kits, races)) {
        db::PlanKitRow r;
        r.race = k.race;
        r.key = k.key;
        r.size = k.size;
        for (const std::int64_t v : k.ray) {
            r.rays.push_back(static_cast<std::uint8_t>(static_cast<std::uint64_t>(v) & 0xFFU));
            r.rays.push_back(static_cast<std::uint8_t>((static_cast<std::uint64_t>(v) >> 8U) & 0xFFU));
        }
        r.jitter = k.jitter;
        r.max_grade = k.max_grade;
        r.above = k.above;
        r.weave = k.weave;
        r.ring = k.ring;
        r.grid = k.grid;
        r.street = k.street;
        r.wall_kind = k.wall_kind;
        r.walled = k.walled;
        r.wall_inset = k.wall_inset;
        r.core = k.core;
        r.home_use = k.home_use;
        r.clear = k.clear;
        r.thin = k.thin;
        r.square = k.square;
        r.lanes = k.lanes;
        r.lot_w = k.lot_w;
        r.lot_d = k.lot_d;
        for (const std::int64_t v : k.civic) {
            r.civic.push_back(static_cast<std::uint8_t>(static_cast<std::uint64_t>(v) & 0xFFU));
            r.civic.push_back(static_cast<std::uint8_t>((static_cast<std::uint64_t>(v) >> 8U) & 0xFFU));
        }
        r.tunnel = k.tunnel;
        r.terrace_mm = k.terrace_mm;
        r.gate_only_mm = k.gate_only_mm;
        r.gate_only_m = k.gate_only_m;
        r.court_m2k = k.court_m2k;
        r.court_max = k.court_max;
        r.galleries = k.galleries;
        r.arc = k.arc;
        r.arc_2 = k.arc_2;
        r.tunnel_loops = k.tunnel_loops;
        r.trunk_gap_m = k.trunk_gap_m;
        r.trunk_m = k.trunk_m;
        r.tower_every = k.tower_every;
        r.tower_m = k.tower_m;
        r.grid_main = k.grid_main;
        r.veil_m = k.veil_m;
        r.veil_welcome_m = k.veil_welcome_m;
        r.lot_vary = k.lot_vary;
        r.great = k.great;
        r.great_m = k.great_m;
        r.gov_m = k.gov_m;  // P6-08c r4
        r.guild_halls = k.guild_halls;
        r.shops = k.shops;
        out.push_back(std::move(r));
    }
    return out;
}

std::optional<std::vector<PlanKit>> plan_kits_from_rows(std::span<const db::PlanKitRow> rows) {
    std::vector<PlanKit> out;
    for (const db::PlanKitRow& r : rows) {
        if (r.rays.size() != 32U || r.civic.size() != 12U) {
            return std::nullopt;
        }
        PlanKit k;
        k.race = r.race;
        k.key = r.key;
        k.size = r.size;
        for (std::size_t i = 0; i < 16; ++i) {
            k.ray[i] = std::int64_t{r.rays[2 * i]} | (std::int64_t{r.rays[2 * i + 1]} << 8);
        }
        k.jitter = r.jitter;
        k.max_grade = r.max_grade;
        k.above = r.above;
        k.weave = r.weave;
        k.ring = r.ring;
        k.grid = r.grid;
        k.street = r.street;
        k.wall_kind = r.wall_kind;
        k.walled = r.walled;
        k.wall_inset = r.wall_inset;
        k.core = r.core;
        k.home_use = r.home_use;
        k.clear = r.clear;
        k.thin = r.thin;
        k.square = r.square;
        k.lanes = r.lanes;
        k.lot_w = r.lot_w;
        k.lot_d = r.lot_d;
        for (std::size_t i = 0; i < 6; ++i) {
            k.civic[i] = std::int64_t{r.civic[2 * i]} | (std::int64_t{r.civic[2 * i + 1]} << 8);
        }
        k.tunnel = r.tunnel;
        k.terrace_mm = r.terrace_mm;
        k.gate_only_mm = r.gate_only_mm;
        k.gate_only_m = r.gate_only_m;
        k.court_m2k = r.court_m2k;
        k.court_max = r.court_max;
        k.galleries = r.galleries;
        k.arc = r.arc;
        k.arc_2 = r.arc_2;
        k.tunnel_loops = r.tunnel_loops;
        k.trunk_gap_m = r.trunk_gap_m;
        k.trunk_m = r.trunk_m;
        k.tower_every = r.tower_every;
        k.tower_m = r.tower_m;
        k.grid_main = r.grid_main;
        k.veil_m = r.veil_m;
        k.veil_welcome_m = r.veil_welcome_m;
        k.lot_vary = r.lot_vary;
        k.great = r.great;
        k.great_m = r.great_m;
        k.gov_m = r.gov_m;  // P6-08c r4
        k.guild_halls = r.guild_halls;
        k.shops = r.shops;
        out.push_back(std::move(k));
    }
    std::stable_sort(out.begin(), out.end(), [](const PlanKit& a, const PlanKit& b) { return a.race < b.race; });
    return out;
}

PlansOutput derive_plans(const PlanInputs& in, std::uint32_t threads) {
    PlansOutput out;
    const PlanPrepass pre = plans_prepass(in);
    out.plans.resize(pre.plans.size());
    constexpr std::size_t BLOCK = 16;
    const auto blocks = static_cast<std::uint32_t>((pre.plans.size() + BLOCK - 1) / BLOCK);
    run_blocks(blocks, std::max<std::uint32_t>(1U, threads), [&](std::uint32_t b) {
        const std::size_t lo = std::size_t{b} * BLOCK, hi = std::min(pre.plans.size(), lo + BLOCK);
        for (std::size_t k = lo; k < hi; ++k) {
            out.plans[k] = plan_for(in, pre, k);
        }
    });
    out.counters.floor_applied = pre.floor_applied;
    for (const PlanKit& k : in.kits) {
        out.stats.kit_race.push_back(k.race);
    }
    out.stats.lanes_kept.assign(in.kits.size(), 0);
    out.stats.lanes_short.assign(in.kits.size(), 0);
    out.stats.lanes_blind.assign(in.kits.size(), 0);
    for (const PlanResult& p : out.plans) {
        for (std::size_t i = 0; i < in.kits.size(); ++i) {
            if (in.kits[i].race == p.row.kit) {
                out.stats.lanes_kept[i] += p.lanes_kept;
                out.stats.lanes_short[i] += p.lanes_short;
                out.stats.lanes_blind[i] += p.lanes_blind;
            }
        }
        out.stats.grid_river_stops += p.grid_river_stops;
        out.stats.spike_emptied += p.spike_emptied ? 1 : 0;
        out.stats.plans_with_cut += p.rays_cut > 0 ? 1 : 0;
        out.counters.empty += p.empty ? 1 : 0;
        out.counters.landmarks_unplaced += p.unplaced;
        out.counters.rays_cut += p.rays_cut;
        out.counters.recentred += p.recentred;
        out.counters.landmarks_by_access += p.by_access;
        out.counters.landmarks_unreached += p.unreached;
        out.counters.civic_unplaced += p.civic_unplaced;
        out.counters.floor_missed += p.floor_missed;
        out.counters.gate_only += p.gate_only;
        out.counters.needle_capped += p.needle_capped;
        out.counters.great_missed += p.great_missed;
        out.counters.dwelling_missed += p.dwelling_missed;
        out.counters.gov_missed += p.gov_missed;
        out.counters.guild_hall_unplaced += p.guild_hall_unplaced;
        out.counters.shop_missed += p.shop_missed;
        out.counters.needle_undone += p.needle_undone;
        if (p.sliver >= SLIVER_MOVED && p.sliver <= SLIVER_FAILED) {  // r5 10.16.6
            ++out.counters.sliver[static_cast<std::size_t>(p.sliver - 1)];
        }
    }
    return out;
}

PlanGridResult derive_plan_on_grid(const PlanGrid& g) {
    PlanInputs in;
    in.seed = g.seed;
    in.n = g.n;
    in.end_year = g.end_year;
    in.tuning = g.tuning;
    in.ground.n = g.n;
    in.ground.elevation = g.elevation;
    in.ground.water = g.water;
    in.ground.river = g.river;
    in.ground.flow_dir = g.flow_dir;
    in.ground.river_hw = g.tuning.river_hw;
    in.kits = g.kits;
    in.races = g.races;
    in.settlements = g.settlements;
    in.census = g.census;
    in.settlement_races = g.settlement_races;
    in.civilizations = g.civilizations;
    in.sites = g.sites;
    in.derived_sites = g.derived_sites;
    in.roads = g.roads;
    in.rock_layer = g.rock_layer;
    in.rock_type = g.rock_type;
    in.burial_first = g.burial_first;
    in.relations = g.relations;
    in.factions = g.factions;
    in.region_layer = g.region_layer;
    PlanGridResult out;
    const PlanPrepass pre = plans_prepass(in);
    for (std::size_t k = 0; k < pre.plans.size(); ++k) {
        if (pre.plans[k].id != g.settlement) {
            continue;
        }
        const PlanResult p = plan_for(in, pre, k);
        out.found = true;
        out.row = p.row;
        out.parts = p.parts;
        out.counters.empty = p.empty ? 1 : 0;
        out.counters.landmarks_unplaced = p.unplaced;
        out.counters.floor_applied = pre.floor_applied;
        out.counters.rays_cut = p.rays_cut;
        out.counters.recentred = p.recentred;
        out.counters.landmarks_by_access = p.by_access;
        out.counters.landmarks_unreached = p.unreached;
        out.counters.civic_unplaced = p.civic_unplaced;
        out.counters.floor_missed = p.floor_missed;
        out.counters.gate_only = p.gate_only;
        out.counters.needle_capped = p.needle_capped;
        out.counters.great_missed = p.great_missed;
        out.counters.dwelling_missed = p.dwelling_missed;
        out.counters.gov_missed = p.gov_missed;
        out.counters.guild_hall_unplaced = p.guild_hall_unplaced;
        out.counters.shop_missed = p.shop_missed;
        out.counters.needle_undone = p.needle_undone;
        if (p.sliver >= SLIVER_MOVED && p.sliver <= SLIVER_FAILED) {
            out.counters.sliver[static_cast<std::size_t>(p.sliver - 1)] = 1;
        }
        break;
    }
    return out;
}

}  // namespace worldgen::derive

// --- the stage ------------------------------------------------------------------------------------

namespace worldgen::derive {

std::vector<PlanRoad> plan_roads_from(std::span<const db::RoadTableRow> rows_in, std::int64_t n,
                                      std::span<const std::uint8_t> water_in) {
    std::vector<PlanRoad> out;
        std::vector<inspect::RoadRow> rows;
        for (const db::RoadTableRow& r : rows_in) {
            inspect::RoadRow row;
            row.id = r.id;
            row.kind = static_cast<int>(r.kind);
            row.width = static_cast<int>(r.width);
            row.from_settlement = r.from_settlement;
            row.to_settlement = r.to_settlement;
            row.from_site = r.from_site;
            row.to_site = r.to_site;
            row.builder = r.builder;
            row.partner = r.partner;
            row.built_year = r.built_year;
            row.built_event = r.built_event;
            row.ended_year = r.ended_year;
            row.ending_event = r.ending_event;
            row.trace = static_cast<int>(r.trace);
            db::Result<std::vector<std::int32_t>> cells = derive::decode_points(r.points, static_cast<std::int32_t>(n));
            if (!cells.ok()) {
                throw FatalError("plans: input precondition: road " + db::format_i64(r.id) + " has bad points");
            }
            row.cells = std::move(cells).value();
            rows.push_back(std::move(row));
        }
        std::vector<std::int64_t> water(water_in.begin(), water_in.end());
        const inspect::RoadIndex ix = inspect::RoadIndex::from_rows(rows, static_cast<std::int32_t>(n), water);
        for (const inspect::RoadRow& r : ix.rows()) {
            derive::PlanRoad p;
            p.id = r.id;
            p.kind = r.kind;
            p.width = r.width;
            p.trace = r.trace;
            p.from_settlement = r.from_settlement;
            p.to_settlement = r.to_settlement;
            p.built_year = r.built_year;
            p.ended_year = r.ended_year;
            p.cells = r.cells;
            if (const std::optional<inspect::FerryCrossing> f = ix.ferry(r.id)) {
                p.ferry = std::array<std::int32_t, 4>{f->landing_a, f->first_water, f->last_water, f->landing_b};
            }
            out.push_back(std::move(p));
        }
        return out;
}

}  // namespace worldgen::derive

namespace worldgen::stages {

namespace {

template <class T>
std::span<const T> layer_span(const StageContext& context, std::string_view name, std::int64_t n) {
    const db::LayerGrid& g = context.layer(name);
    const std::vector<T>* v = g.get_if<T>();
    if (v == nullptr || static_cast<std::int64_t>(v->size()) != n * n) {
        throw FatalError("plans: input precondition: layer " + std::string(name) + " has the wrong type or size");
    }
    return *v;
}

}  // namespace

derive::PlanInputs plan_inputs_from(StageContext& context) {
    derive::PlanInputs in;
    const std::int64_t n = context.map_size();
    in.seed = context.seed();
    in.n = n;
    // E (P6-08b 9, A4): through plans_end_year, the one reader of the key
    // history_end_year, which the writer sets from param.history_span (P3-04 9.4).
    {
        const std::string span = db::format_i64(context.history_params().span);
        const std::optional<std::int64_t> e = derive::plans_end_year([&span](const std::string& key) {
            return key == db::META_HISTORY_END_YEAR ? std::optional<std::string>(span) : std::nullopt;
        });
        if (!e) {
            throw FatalError("plans: input precondition: no history end year");
        }
        in.end_year = *e;
    }
    in.tuning = derive::plans_tuning_from(context.content());
    in.ground.n = n;
    in.ground.elevation = layer_span<std::int16_t>(context, "elevation", n);
    in.ground.water = layer_span<std::uint8_t>(context, "water", n);
    in.ground.river = layer_span<std::uint8_t>(context, "river", n);
    in.ground.flow_dir = layer_span<std::uint8_t>(context, "flow_dir", n);
    in.ground.river_hw = in.tuning.river_hw;
    in.races = context.races();
    in.kits = derive::plan_kits_for_races(derive::plan_kits_from(context.content()), context.races());
    in.settlements = context.settlements();
    in.census = context.settlement_census();
    in.settlement_races = context.settlement_races();
    in.civilizations = context.civilizations();
    in.sites = context.sites();
    in.derived_sites = context.derived_sites();
    in.relations = context.relations();
    in.factions = context.factions();
    in.rock_layer = layer_span<std::uint16_t>(context, "rock_district", n);
    in.region_layer = layer_span<std::uint16_t>(context, "region", n);  // P6-08c r5 10.16.2
    for (const db::RockDistrictTableRow& r : context.rock_districts()) {
        in.rock_type.push_back(r.rock_type);
    }
    // Roads through the one reader of their chains and ferries (P6-03 14, P6-06a 2.7).
    in.roads = derive::plan_roads_from(context.roads(), n, in.ground.water);
    // P6-04 6.5: the burial grounds (ruler tombs by their figure's role).
    {
        const derive::SitesInput sin = sites_input_from(context);
        const std::vector<std::int64_t> keys = derive::derived_site_keys(sin, context.derived_sites());
        const std::span<const db::FigureRow> figures = context.figures();
        for (std::size_t k = 0; k < context.derived_sites().size(); ++k) {
            const db::DerivedSiteRow& d = context.derived_sites()[k];
            if (d.kind != derive::SITE_KIND_TOMB || d.settlement == 0) {
                continue;
            }
            const auto f = std::lower_bound(figures.begin(), figures.end(), keys[k],
                                            [](const db::FigureRow& r, std::int64_t id) { return r.id < id; });
            if (f == figures.end() || f->id != keys[k] || f->role != 1) {
                continue;
            }
            in.burial_first.emplace_back(d.settlement, d.id);
        }
        std::stable_sort(in.burial_first.begin(), in.burial_first.end());
        // keep the smallest tomb per settlement
        std::vector<std::pair<std::int64_t, std::int64_t>> first;
        for (const auto& p : in.burial_first) {
            if (first.empty() || first.back().first != p.first) {
                first.push_back(p);
            }
        }
        in.burial_first = std::move(first);
    }
    return in;
}

void run_plans(StageContext& context) {
    if (context.settlements().empty() && context.civilizations().empty() && context.races().empty()) {
        throw FatalError("plans: input precondition: no history rows");
    }
    if (const std::vector<std::string> missing = derive::plan_kits_races_problems(context.content());
        !missing.empty()) {
        throw FatalError("plans: " + missing.front());
    }
    const derive::PlanInputs in = plan_inputs_from(context);
    const derive::PlansOutput out = derive::derive_plans(in, context.threads());
    for (const db::PlanKitRow& r : derive::plan_kit_rows(derive::plan_kits_from(context.content()), context.races())) {
        context.write_plan_kit(r);
    }
    for (const derive::PlanResult& p : out.plans) {
        context.write_site_plan(p.row);
    }
    for (const derive::PlanResult& p : out.plans) {
        for (const db::PlanPartRow& part : p.parts) {
            context.write_plan_part(part);
        }
    }
    for (std::size_t k = 0; k < derive::PLANS_FIELD_COUNT; ++k) {
        context.set_meta_integer(derive::plans_meta_key(k), derive::plans_field(in.tuning, k));
    }
    context.set_meta_integer(derive::PLANS_META_EMPTY, out.counters.empty);
    context.set_meta_integer(derive::PLANS_META_UNPLACED, out.counters.landmarks_unplaced);
    context.set_meta_integer(derive::PLANS_META_FLOOR, out.counters.floor_applied);
    context.set_meta_integer(derive::PLANS_META_RAYS_CUT, out.counters.rays_cut);
    context.set_meta_integer(derive::PLANS_META_RECENTRED, out.counters.recentred);
    context.set_meta_integer(derive::PLANS_META_BY_ACCESS, out.counters.landmarks_by_access);
    context.set_meta_integer(derive::PLANS_META_UNREACHED, out.counters.landmarks_unreached);
    context.set_meta_integer(derive::PLANS_META_CIVIC_UNPLACED, out.counters.civic_unplaced);
    context.set_meta_integer(derive::PLANS_META_FLOOR_MISSED, out.counters.floor_missed);
    context.set_meta_integer(derive::PLANS_META_GATE_ONLY, out.counters.gate_only);
    context.set_meta_integer(derive::PLANS_META_NEEDLE_CAPPED, out.counters.needle_capped);
    context.set_meta_integer(derive::PLANS_META_GREAT_MISSED, out.counters.great_missed);
    context.set_meta_integer(derive::PLANS_META_DWELLING_MISSED, out.counters.dwelling_missed);
    context.set_meta_integer(derive::PLANS_META_GOV_MISSED, out.counters.gov_missed);
    context.set_meta_integer(derive::PLANS_META_GUILD_HALL_UNPLACED, out.counters.guild_hall_unplaced);
    context.set_meta_integer(derive::PLANS_META_SHOP_MISSED, out.counters.shop_missed);
    context.set_meta_integer(derive::PLANS_META_NEEDLE_UNDONE, out.counters.needle_undone);
    context.set_meta_integer(derive::PLANS_META_SLIVER_MOVED, out.counters.sliver[0]);
    context.set_meta_integer(derive::PLANS_META_SLIVER_STEEP, out.counters.sliver[1]);
    context.set_meta_integer(derive::PLANS_META_SLIVER_RUIN, out.counters.sliver[2]);
    context.set_meta_integer(derive::PLANS_META_SLIVER_FORCED, out.counters.sliver[3]);
    context.set_meta_integer(derive::PLANS_META_SLIVER_FAILED, out.counters.sliver[4]);
}

}  // namespace worldgen::stages
