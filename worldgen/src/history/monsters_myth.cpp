// The named monsters of spec P6-09a (docs/specs/p6-09a-named-monsters.md
// sections 6.2 to 6.8), part of the monsters subsystem: the shore habitat,
// the lair ground, the shore prey, roaming, the wasting and the floor.
//
// Each rule is switched by the data of a monster kind or of history.monsters
// (spec 3); with every such field absent nothing here changes a world.
// Integers only; keyed draws only (one: hist.monsters.roam); members hold
// ids and integers.

#include "worldgen/history/monsters.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "worldgen/core/checked.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/core/streams.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/history/draw.hpp"

namespace worldgen::history {

namespace {

constexpr std::uint8_t WATER_LAND = 0;  // layer water (P1-02)
constexpr std::uint8_t WATER_LAKE = 2;

}  // namespace

// --- 6.2: the shore habitat -------------------------------------------------------------------------

// The water layer kept and shore(r) counted, one row-major scan (5, 6.2).
void MonstersSubsystem::prepare_shore(const StepContext& ctx) {
    const HistoryInputs& in = ctx.inputs();
    const std::vector<std::uint16_t>& region = *in.region_layer.get_if<std::uint16_t>();  // checked by prepare
    water_ = *in.water_layer.get_if<std::uint8_t>();
    shore_.assign(static_cast<std::size_t>(region_count_), 0);
    for (std::size_t i = 0; i < water_.size(); ++i) {
        const std::int64_t r = region[i];
        if (water_[i] == WATER_LAND && r >= 1 && r <= region_count_ && shore_cell(i)) {
            ++shore_[static_cast<std::size_t>(r - 1)];
        }
    }
    label_lakes();
}

// Critic round (L-A54): the lake bodies, only when some kind has own_water.
// A body is a set of lake cells joined through their 8 neighbours inside the
// map; bodies are numbered from 1 in the row-major order of their first cell.
void MonstersSubsystem::label_lakes() {
    lake_body_.clear();
    if (std::none_of(kinds_.begin(), kinds_.end(), [](const MonsterKindDef& k) { return k.own_water; })) {
        return;
    }
    const std::int64_t n = map_size_;
    lake_body_.assign(water_.size(), 0);
    std::uint32_t bodies = 0;
    std::vector<std::size_t> stack;
    for (std::size_t first = 0; first < water_.size(); ++first) {
        if (water_[first] != WATER_LAKE || lake_body_[first] != 0) {
            continue;
        }
        ++bodies;
        lake_body_[first] = bodies;
        stack.assign(1, first);
        while (!stack.empty()) {
            const std::size_t c = stack.back();
            stack.pop_back();
            const auto x = static_cast<std::int64_t>(c) % n;
            const auto y = static_cast<std::int64_t>(c) / n;
            for (std::int64_t yy = std::max<std::int64_t>(0, y - 1); yy <= std::min(n - 1, y + 1); ++yy) {
                for (std::int64_t xx = std::max<std::int64_t>(0, x - 1); xx <= std::min(n - 1, x + 1); ++xx) {
                    const auto d = static_cast<std::size_t>(yy * n + xx);
                    if (water_[d] == WATER_LAKE && lake_body_[d] == 0) {
                        lake_body_[d] = bodies;
                        stack.push_back(d);
                    }
                }
            }
        }
    }
}

// Critic round (L-A54): the settlement cell (x, y) lies on the monster's own
// water: some lake cell within prey_shore_cells (Chebyshev, inside the map)
// of it belongs to a body that holds a 4-neighbour of the lair's cell.
bool MonstersSubsystem::on_own_water(std::int64_t monster_id, std::int64_t x, std::int64_t y) const {
    const std::int64_t n = map_size_;
    const Site& lair = sites_[static_cast<std::size_t>(monster(monster_id).lair - 1)];
    std::uint32_t own[4] = {0, 0, 0, 0};
    const auto body_at = [&](std::int64_t cx, std::int64_t cy) -> std::uint32_t {
        return cx < 0 || cy < 0 || cx >= n || cy >= n ? 0U : lake_body_[static_cast<std::size_t>(cy * n + cx)];
    };
    own[0] = body_at(lair.x, lair.y - 1);
    own[1] = body_at(lair.x - 1, lair.y);
    own[2] = body_at(lair.x + 1, lair.y);
    own[3] = body_at(lair.x, lair.y + 1);
    if (own[0] == 0 && own[1] == 0 && own[2] == 0 && own[3] == 0) {
        return false;  // the lair touches no lake: no prey
    }
    const std::int64_t c = tuning_.prey_shore_cells;
    for (std::int64_t yy = std::max<std::int64_t>(0, y - c); yy <= std::min(n - 1, y + c); ++yy) {
        for (std::int64_t xx = std::max<std::int64_t>(0, x - c); xx <= std::min(n - 1, x + c); ++xx) {
            const std::uint32_t b = lake_body_[static_cast<std::size_t>(yy * n + xx)];
            if (b != 0 && (b == own[0] || b == own[1] || b == own[2] || b == own[3])) {
                return true;
            }
        }
    }
    return false;
}

// --- Critic round (L-A53): near people ---------------------------------------------------------------

// peopled(r) for this step: the region holds a settlement that a raid could
// strike (6.4.1's candidates before range and prey: standing, visible, owned).
// Computed only when some kind has near_people.
void MonstersSubsystem::mark_peopled(const StepContext& ctx) {
    peopled_.clear();
    if (std::none_of(kinds_.begin(), kinds_.end(), [](const MonsterKindDef& k) { return k.near_people; })) {
        return;
    }
    peopled_.assign(static_cast<std::size_t>(region_count_), 0);
    const State& state = ctx.state();
    for (const Settlement& s : state.settlements()) {  // ascending id; the order does not matter
        const bool standing = s.status == SettlementStatus::thriving || s.status == SettlementStatus::declining;
        if (standing && ctx.visible(s) && s.owner_civ >= 1 && s.region >= 1 && s.region <= region_count_) {
            peopled_[static_cast<std::size_t>(s.region - 1)] = 1;
        }
    }
}

// A near_people kind may appear in region r only when a peopled region lies
// within range_hops borders of r (r itself at 0), the hops of hops_from(r).
bool MonstersSubsystem::people_allow(std::size_t kind, std::int64_t region) const {
    const MonsterKindDef& def = kinds_[kind];
    if (!def.near_people) {
        return true;
    }
    if (peopled_.empty()) {
        return false;  // mark_peopled runs first; a kind added later would never appear
    }
    std::vector<std::int64_t> seen{region};
    std::size_t level_begin = 0;
    for (std::int64_t h = 0;; ++h) {
        const std::size_t level_end = seen.size();
        for (std::size_t i = level_begin; i < level_end; ++i) {
            if (peopled_[static_cast<std::size_t>(seen[i] - 1)] != 0) {
                return true;
            }
        }
        if (h >= def.range_hops || level_begin == level_end) {
            return false;
        }
        for (std::size_t i = level_begin; i < level_end; ++i) {
            for (const GeoView::Neighbour& nb : neighbours_[static_cast<std::size_t>(seen[i] - 1)]) {
                if (std::find(seen.begin(), seen.end(), nb.region) == seen.end()) {
                    seen.push_back(nb.region);
                }
            }
        }
        level_begin = level_end;
    }
}

// A land cell with a 4-neighbour inside the map that is lake (spec 0).
bool MonstersSubsystem::shore_cell(std::size_t c) const {
    const auto n = static_cast<std::size_t>(map_size_);
    const std::size_t x = c % n;
    const std::size_t y = c / n;
    return (y > 0 && water_[c - n] == WATER_LAKE) || (x > 0 && water_[c - 1] == WATER_LAKE) ||
           (x + 1 < n && water_[c + 1] == WATER_LAKE) || (y + 1 < n && water_[c + n] == WATER_LAKE);
}

// 6.2: H_k(r) >= max(1, habitat_min_k).
bool MonstersSubsystem::habitat_allows(std::size_t kind, std::int64_t region) const {
    const std::int64_t h = habitat_kind_[static_cast<std::size_t>(region - 1) * kinds_.size() + kind];
    return h >= std::max<std::int64_t>(1, kinds_[kind].habitat_min);
}

// --- 6.3: the lair ground ---------------------------------------------------------------------------

// The biome layer and, per kind, the biome codes of lair_biomes; read only
// when some kind has lair_ground `biome` (2).
void MonstersSubsystem::prepare_ground(const StepContext& ctx) {
    const HistoryInputs& in = ctx.inputs();
    lair_biome_.assign(kinds_.size(), {});
    bool any = false;
    for (std::size_t k = 0; k < kinds_.size(); ++k) {
        if (kinds_[k].lair_ground != 2) {
            continue;
        }
        any = true;
        lair_biome_[k].assign(256, 0);
        // Audit A1 (L-A35): a key that names no biome row is fatal here too, for a caller that skipped
        // check_history_data (its check monster_lair_biomes); else the lair would quietly fall back.
        for (const std::string& key : kinds_[k].lair_biomes) {
            if (std::none_of(in.biomes.begin(), in.biomes.end(),
                             [&key](const db::BiomeRow& b) { return b.key == key; })) {
                throw FatalError("history: monsters: monsters/" + kinds_[k].key + ".toml: lair_biomes '" + key +
                                 "' is not a biome");
            }
        }
        for (const db::BiomeRow& b : in.biomes) {
            const bool named = std::find(kinds_[k].lair_biomes.begin(), kinds_[k].lair_biomes.end(), b.key) !=
                               kinds_[k].lair_biomes.end();
            if (named && b.id >= 0 && b.id < 256) {
                lair_biome_[k][static_cast<std::size_t>(b.id)] = 1;
            }
        }
    }
    if (!any) {
        return;
    }
    const std::vector<std::uint8_t>* biome = in.biome_layer.get_if<std::uint8_t>();
    if (biome == nullptr || biome->size() != water_.size()) {
        throw FatalError("history: monsters: the layer biome is not " + db::format_i64(map_size_) + " x " +
                         db::format_i64(map_size_) + " u8");
    }
    biome_ = *biome;
}

// P5-02 6.6.1's "taken": the cells of the region's settlements and open sites, sorted.
std::vector<std::uint32_t> MonstersSubsystem::taken_cells(const StepContext& ctx, std::int64_t region) const {
    const State& state = ctx.state();
    const std::int64_t n = map_size_;
    std::vector<std::uint32_t> taken;
    for (const Settlement& s : state.settlements()) {
        if (s.region == region) {
            taken.push_back(static_cast<std::uint32_t>(s.y * n + s.x));
        }
    }
    for (const Site& t : sites_) {
        if (!t.ended_year && t.region == region) {
            taken.push_back(static_cast<std::uint32_t>(t.y * n + t.x));
        }
    }
    std::stable_sort(taken.begin(), taken.end());
    return taken;
}

// 6.3: the lair cell of a kind in a region: the first cell of its candidate
// set under its ranking, else the wild cell of P5-02 6.6.1.
MonstersSubsystem::Cell MonstersSubsystem::lair_cell(const StepContext& ctx, std::size_t kind,
                                                     std::int64_t region) const {
    const std::int64_t ground = kinds_[kind].lair_ground;
    if (ground != 0) {
        const std::vector<std::uint32_t> taken = taken_cells(ctx, region);
        std::optional<std::uint32_t> best;
        for (const std::uint32_t c : land_cells_[static_cast<std::size_t>(region - 1)]) {  // row-major: y, then x
            if (std::binary_search(taken.begin(), taken.end(), c)) {
                continue;
            }
            if (ground == 2 && lair_biome_[kind][biome_[c]] == 0) {
                continue;
            }
            if (ground == 3 && !shore_cell(c)) {
                continue;
            }
            if (!best) {
                best = c;
                continue;
            }
            const std::int64_t he = elevation_[c];
            const std::int64_t hb = elevation_[*best];
            if (ground == 1) {
                if (he > hb) {
                    best = c;  // ties keep the earlier cell (smaller y, then x)
                }
            } else {
                const std::int64_t ae = habitability_[c];
                const std::int64_t ab = habitability_[*best];
                if (ae < ab || (ae == ab && he < hb)) {
                    best = c;
                }
            }
        }
        if (best) {
            return Cell{static_cast<std::int64_t>(*best) % map_size_, static_cast<std::int64_t>(*best) / map_size_};
        }
    }
    return *wild_cell(ctx, region, false);  // never empty: it falls back to the region's seed cell
}

// --- 6.4: the shore prey ----------------------------------------------------------------------------

// near_lake(u): a lake cell within prey_shore_cells (Chebyshev) of the
// settlement's cell, inside the map. Kept per settlement (cells do not move).
bool MonstersSubsystem::near_lake(std::int64_t settlement, std::int64_t x, std::int64_t y) const {
    const auto i = static_cast<std::size_t>(settlement - 1);
    if (near_lake_.size() <= i) {
        near_lake_.resize(i + 1, -1);
    }
    if (near_lake_[i] < 0) {
        const std::int64_t c = tuning_.prey_shore_cells;
        const std::int64_t n = map_size_;
        bool found = false;
        for (std::int64_t yy = std::max<std::int64_t>(0, y - c); yy <= std::min(n - 1, y + c) && !found; ++yy) {
            for (std::int64_t xx = std::max<std::int64_t>(0, x - c); xx <= std::min(n - 1, x + c) && !found; ++xx) {
                found = water_[static_cast<std::size_t>(yy * n + xx)] == WATER_LAKE;
            }
        }
        near_lake_[i] = found ? 1 : 0;
    }
    return near_lake_[i] != 0;
}

// --- 6.6: roaming -----------------------------------------------------------------------------------

// Directly after the monster_driven_off `driven` of monster `id`: a kind
// with roams > 0 that holds no settlement takes a new lair in a region
// within roams borders, drawn by habitat; the old lair ends with code 10.
// 6.6 step 1: the targets of a roaming, ascending id, with their weights;
// empty for a kind that does not roam or a monster that holds a settlement.
// It reads nothing that the driving-off event or the sleep after it changes,
// so the hunt asks it before that event to store the value moved (L-A55).
MonstersSubsystem::RoamTargets MonstersSubsystem::roam_targets(std::int64_t id) const {
    RoamTargets out;
    const std::size_t k = monster(id).kind;
    const std::int64_t reach = kinds_[k].roams;
    if (reach <= 0 || monster(id).holds_settlement) {
        return out;
    }
    std::vector<std::int64_t>& targets = out.regions;
    std::vector<std::int64_t>& weights = out.weights;
    const std::size_t nk = kinds_.size();
    for (std::int64_t r = 1; r <= region_count_; ++r) {
        const auto ri = static_cast<std::size_t>(r - 1);
        const std::int64_t d = monster(id).hops[ri];
        if (d < 1 || d > reach || islet_[ri] != 0 || has_lair(r) || !habitat_allows(k, r)) {
            continue;
        }
        targets.push_back(r);
        weights.push_back(std::min<std::int64_t>(habitat_kind_[ri * nk + k], 1000000));
    }
    return out;
}

void MonstersSubsystem::roam(StepContext& ctx, std::int64_t id, std::int64_t driven) {
    const std::size_t k = monster(id).kind;
    // 1. The targets, collected before anything changes (6.9).
    const RoamTargets found = roam_targets(id);
    const std::vector<std::int64_t>& targets = found.regions;
    const std::vector<std::int64_t>& weights = found.weights;
    if (targets.empty()) {
        return;  // it sleeps where it is; nothing is drawn
    }
    // 2. The region.
    const std::int64_t region = targets[weighted(ctx.draw(roam_key_, static_cast<std::uint64_t>(id), 0, 0), weights)];
    // 3. The new lair.
    const auto s = static_cast<std::int64_t>(sites_.size()) + 1;
    if (s > MAX_SITES) {
        throw FatalError("history: bound: sites exceed 1000000");
    }
    const Cell cell = lair_cell(ctx, k, region);
    const std::string root = monster(id).root;
    std::string name = lair_name(ctx, s, k, root);
    const std::int64_t old = monster(id).lair;
    // 4. The event.
    EventSpec e;
    e.kind = "monster_moved";
    e.year = ctx.year();
    e.end_year = ctx.year();
    e.region = region;
    e.settlement = 0;
    e.participants = {Participant{"monster", EntityType::monster, id}, Participant{"lair", EntityType::site, s},
                      Participant{"former", EntityType::site, old}};
    e.causes = {driven};
    const std::int64_t ev = ctx.append(e);
    Site x;
    x.id = s;
    x.kind = 1;
    x.name = std::move(name);
    x.region = region;
    x.x = cell.x;
    x.y = cell.y;
    x.monster = id;
    x.origin_year = ctx.year();
    x.origin_event = ev;
    sites_.push_back(std::move(x));
    ++lair_count_[static_cast<std::size_t>(region - 1)];
    // 5. The old lair ends; its sleep, hoard and memories stay.
    end_site(old, ctx.year(), ev, 10);
    Monster& w = monster(id);
    w.lair = s;
    w.hops = hops_from(region);
}

// --- 6.7: the wasting -------------------------------------------------------------------------------

// Critic round (L-A55): the monster's wasting still lies on the region in
// year y (an entry with until > y; expired entries drop only in apply_wastings).
bool MonstersSubsystem::wasting_lies(std::int64_t region, std::int64_t monster_id, std::int64_t year) const {
    return std::any_of(wastings_.begin(), wastings_.end(), [=](const Wasting& w) {
        return w.region == region && w.monster == monster_id && w.until > year;
    });
}

// The entry (region, monster) set or replaced in place.
void MonstersSubsystem::lay_wasting(std::int64_t region, std::int64_t monster_id, std::int64_t until,
                                    std::int64_t permille, std::int64_t event) {
    for (Wasting& w : wastings_) {
        if (w.region == region && w.monster == monster_id) {
            w.until = until;
            w.permille = permille;
            w.event = event;
            return;
        }
    }
    wastings_.push_back(Wasting{region, monster_id, until, permille, event});
}

// Where 6.2.2 has computed g(r): entries with until <= year drop, and a
// region under a wasting loses W(r) = min(curse_max_permille, sum), g >= 500.
void MonstersSubsystem::apply_wastings(std::int64_t year) {
    if (wastings_.empty()) {
        return;
    }
    wastings_.erase(std::remove_if(wastings_.begin(), wastings_.end(),
                                   [year](const Wasting& w) { return w.until <= year; }),
                    wastings_.end());
    std::vector<std::int64_t> sum(static_cast<std::size_t>(region_count_), 0);
    for (const Wasting& w : wastings_) {  // the order laid
        std::int64_t& s = sum[static_cast<std::size_t>(w.region - 1)];
        s = checked_add(s, w.permille);
    }
    for (std::size_t r = 0; r < sum.size(); ++r) {
        const std::int64_t lost = std::min(tuning_.curse_max_permille, sum[r]);
        if (lost > 0) {
            growth_[r] = std::max<std::int64_t>(500, growth_[r] - lost);
        }
    }
}

// --- 6.8: the floor ---------------------------------------------------------------------------------

// After the step's ordinary creation attempts made none: late in history, in
// a world that never had a monster of a floor kind, the first floor kind (by
// floor_rank, then id) with a candidate region appears in the region of its
// largest habitat (then the smaller id). No draw. True when it created.
bool MonstersSubsystem::floor_appearance(StepContext& ctx) {
    const std::int64_t f = tuning_.floor_after_permille;
    if (f <= 0) {
        return false;
    }
    std::vector<std::size_t> order;
    for (std::size_t k = 0; k < kinds_.size(); ++k) {  // ascending id
        if (kinds_[k].floor_rank > 0) {
            order.push_back(k);
        }
    }
    if (order.empty()) {
        return false;
    }
    if (ctx.step() == Step::q4 && ctx.quiet_events_left(0) <= 0) {
        return false;
    }
    if (ctx.year() < floor_div(checked_mul(ctx.inputs().params.span, f), 1000)) {
        return false;
    }
    for (const Monster& m : monsters_) {
        if (kinds_[m.kind].floor_rank > 0) {
            return false;  // a floor kind was created once (any status)
        }
    }
    std::stable_sort(order.begin(), order.end(),
                     [this](std::size_t a, std::size_t b) { return kinds_[a].floor_rank < kinds_[b].floor_rank; });
    mark_peopled(ctx);
    const std::size_t nk = kinds_.size();
    for (const std::size_t k : order) {
        std::int64_t best = 0;
        std::int64_t best_h = 0;
        for (std::int64_t r = 1; r <= region_count_; ++r) {
            const auto ri = static_cast<std::size_t>(r - 1);
            if (islet_[ri] != 0 || !caps_allow(k, r) || !habitat_allows(k, r) || !people_allow(k, r)) {
                continue;  // people_allow: critic round (L-A53)
            }
            const std::int64_t h = habitat_kind_[ri * nk + k];
            if (best == 0 || h > best_h) {
                best = r;
                best_h = h;
            }
        }
        if (best != 0) {
            create(ctx, k, best, false, true);
            return true;
        }
    }
    return false;
}

}  // namespace worldgen::history
