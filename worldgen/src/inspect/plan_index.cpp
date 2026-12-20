// P6-08 17: PlanIndex, the words of the plan codes and plan_text.

#include "worldgen/inspect/plan_index.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <new>
#include <optional>
#include <string>
#include <array>
#include <charconv>
#include <span>
#include <utility>
#include <vector>

#include "worldgen/core/error.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/plans.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/route_index.hpp"
#include "worldgen/inspect/site_index.hpp"

namespace worldgen::inspect {

namespace {

template <class T>
std::optional<std::vector<T>> typed(const db::Result<std::vector<std::int64_t>>& values, db::Error& err) {
    if (!values.ok()) {
        err = values.error();
        return std::nullopt;
    }
    std::vector<T> out;
    out.reserve(values.value().size());
    for (const std::int64_t v : values.value()) {
        out.push_back(static_cast<T>(v));
    }
    return out;
}

PlanRow row_of(const db::SitePlanRow& r) {
    PlanRow p;
    p.id = r.id;
    p.owner_type = static_cast<int>(r.owner_type);
    p.owner_id = r.owner_id;
    p.kit = r.kit;
    p.owner_kit = r.owner_kit;
    p.year = r.year;
    p.anchor_x = static_cast<std::int32_t>(r.anchor_x);
    p.anchor_y = static_cast<std::int32_t>(r.anchor_y);
    p.unit = static_cast<std::int32_t>(r.unit);
    p.cx = static_cast<std::int32_t>(r.cx);
    p.cy = static_cast<std::int32_t>(r.cy);
    p.radius = static_cast<std::int32_t>(r.radius);
    p.axis = static_cast<std::int32_t>(r.axis);
    p.walled = static_cast<int>(r.walled);
    p.decay = static_cast<int>(r.decay);
    p.ruin = static_cast<int>(r.ruin);
    p.stone = static_cast<int>(r.stone);
    p.clear_inner = static_cast<int>(r.clear_inner);
    p.clear_outer = static_cast<int>(r.clear_outer);
    p.layout_seed = r.layout_seed;
    p.veil = r.veil;
    p.veil_welcome = r.veil_welcome;
    p.form = r.form;
    p.sliver = r.sliver;
    return p;
}

PlanPart part_of(const db::PlanPartRow& r) {
    PlanPart p;
    p.plan = r.plan;
    p.seq = static_cast<int>(r.seq);
    p.kind = static_cast<int>(r.kind);
    p.use = static_cast<int>(r.use);
    p.race = r.race;
    p.width = static_cast<int>(r.width);
    p.ref = r.ref;
    if (const std::optional<std::vector<derive::PlanVec>> pts = derive::decode_plan_points(r.points)) {
        for (const derive::PlanVec v : *pts) {
            p.points.push_back(PlanPoint{static_cast<std::int32_t>(v.x), static_cast<std::int32_t>(v.y)});
        }
    }
    return p;
}

std::array<derive::PlanVec, 16> footprint_of(std::span<const PlanPart> parts) {
    std::array<derive::PlanVec, 16> v{};
    for (const PlanPart& p : parts) {
        if (p.kind == derive::PART_FOOTPRINT && p.points.size() == 16U) {
            for (std::size_t k = 0; k < 16; ++k) {
                v[k] = derive::PlanVec{p.points[k].u, p.points[k].v};
            }
            break;
        }
    }
    return v;
}

int sgn(std::int64_t a) noexcept {
    return a > 0 ? 1 : (a < 0 ? -1 : 0);
}

bool star_inside(derive::PlanVec c, const std::array<derive::PlanVec, 16>& v, derive::PlanVec p) noexcept {
    using derive::plan_cross;
    for (std::size_t k = 0; k < 16; ++k) {
        const derive::PlanVec a = v[k], b = v[(k + 1) % 16];
        const std::int64_t a2 = plan_cross(a - c, b - c);
        if (a2 == 0) {
            continue;
        }
        const int s = sgn(a2);
        const int s1 = sgn(plan_cross(a - c, p - c));
        const int s2 = sgn(plan_cross(b - a, p - a));
        const int s3 = sgn(plan_cross(c - b, p - b));
        if ((s1 == 0 || s1 == s) && (s2 == 0 || s2 == s) && (s3 == 0 || s3 == s)) {
            return true;
        }
    }
    return false;
}

}  // namespace

db::Result<PlanIndex> PlanIndex::load(const db::WorldReader& world, const history::LoadedHistory* history) {
    return load_checked(world, history, false);
}

db::Status PlanIndex::verify(const db::WorldReader& world, const history::LoadedHistory* history) {
    db::Result<PlanIndex> again = load_checked(world, history, true);
    if (!again.ok()) {
        return again.error();
    }
    stats_ = std::move(again).value().stats_;
    return db::Ok{};
}

db::Result<PlanIndex> PlanIndex::load_checked(const db::WorldReader& world, const history::LoadedHistory* history,
                                              bool recompute) {
    try {
        db::Result<std::vector<db::PlanKitRow>> kits = db::read_plan_kit_rows(world);
        if (!kits.ok()) {
            return kits.error();
        }
        db::Result<std::vector<db::SitePlanRow>> plans = db::read_site_plan_rows(world);
        if (!plans.ok()) {
            return plans.error();
        }
        db::Result<std::vector<db::PlanPartRow>> parts = db::read_plan_part_rows(world);
        if (!parts.ok()) {
            return parts.error();
        }
        const std::vector<std::string> stages = world.stages();
        derive::PlanCheckWorld w;
        w.recompute = recompute;
        w.plans_ran = std::find(stages.begin(), stages.end(), "plans") != stages.end();
        const std::int64_t n = static_cast<std::int64_t>(world.map_size());
        // Storage behind the spans of the inputs.
        std::vector<std::int16_t> elevation;
        std::vector<std::uint8_t> water, river, flow_dir;
        std::vector<std::uint16_t> rock_layer, region_layer;
        std::vector<db::DerivedSiteRow> derived;
        derive::PlanInputs in;
        if (w.plans_ran) {
            w.meta = derive::plans_tuning_from_meta([&world](const std::string& key) { return world.meta(key); });
            // P6-08c 17 (integration): a plans key missing or not valid is PL0's or PL6's "meta differs"
            // (PlansMeta::tuning_bad, counters_bad), found in its place in the checks.
            if (history == nullptr) {
                return db::Error{db::ErrorCode::corrupt_layer, "site_plan: the world has no history for the plans"};
            }
            db::Error err{db::ErrorCode::corrupt_layer, ""};
            std::optional<std::vector<std::int16_t>> e = typed<std::int16_t>(read_layer_values(world, "elevation"), err);
            std::optional<std::vector<std::uint8_t>> wa =
                e ? typed<std::uint8_t>(read_layer_values(world, "water"), err) : std::nullopt;
            std::optional<std::vector<std::uint8_t>> ri =
                wa ? typed<std::uint8_t>(read_layer_values(world, "river"), err) : std::nullopt;
            std::optional<std::vector<std::uint8_t>> fd =
                ri ? typed<std::uint8_t>(read_layer_values(world, "flow_dir"), err) : std::nullopt;
            std::optional<std::vector<std::uint16_t>> rl =
                fd ? typed<std::uint16_t>(read_layer_values(world, "rock_district"), err) : std::nullopt;
            if (!rl) {
                return err;
            }
            if (recompute) {  // P6-08c r5 (PL2, PL7): only the recomputation reads the region layer
                std::optional<std::vector<std::uint16_t>> rg = typed<std::uint16_t>(read_layer_values(world, "region"), err);
                if (!rg) {
                    return err;
                }
                region_layer = std::move(*rg);
            }
            elevation = std::move(*e);
            water = std::move(*wa);
            river = std::move(*ri);
            flow_dir = std::move(*fd);
            rock_layer = std::move(*rl);
            db::Result<std::vector<db::RockDistrictTableRow>> rock = db::read_rock_district_rows(world);
            if (!rock.ok()) {
                return rock.error();
            }
            db::Result<std::vector<db::RoadTableRow>> roads = db::read_road_rows(world);
            if (!roads.ok()) {
                return roads.error();
            }
            db::Result<std::vector<db::DerivedSiteRow>> ds = db::read_derived_site_rows(world);
            if (!ds.ok()) {
                return ds.error();
            }
            derived = std::move(ds).value();
            db::Result<SiteIndex> sites = SiteIndex::load(world, history);
            if (!sites.ok()) {
                return sites.error();
            }
            const history::HistoryTables& t = history->tables;
            in.seed = world.seed();
            in.n = n;
            // P6-08b 9 (A4): E through plans_end_year; PL0 compares it with the tables'.
            const std::optional<std::int64_t> end_e =
                derive::plans_end_year([&world](const std::string& key) { return world.meta(key); });
            if (!end_e) {
                return db::Error{db::ErrorCode::meta_value_invalid,
                                 "world file has no valid meta key 'history_end_year' (stage plans)"};
            }
            in.end_year = *end_e;
            w.history_end_year = t.end_year;
            in.tuning = w.meta.tuning;
            in.ground.n = n;
            in.ground.elevation = elevation;
            in.ground.water = water;
            in.ground.river = river;
            in.ground.flow_dir = flow_dir;
            in.ground.river_hw = in.tuning.river_hw;
            in.races = t.races;
            std::optional<std::vector<derive::PlanKit>> k = derive::plan_kits_from_rows(kits.value());
            if (!k) {
                std::int64_t bad = 0;   // PL6: a row that cannot be read is not canonical
                for (const db::PlanKitRow& row : kits.value()) {
                    if (!derive::plan_kits_from_rows(std::span<const db::PlanKitRow>(&row, 1))) {
                        bad = row.race;
                        break;
                    }
                }
                std::array<char, 24> digits{};
                const auto conv = std::to_chars(digits.data(), digits.data() + digits.size(), bad);
                return db::Error{db::ErrorCode::corrupt_layer,
                                 "site_plan: kit " + std::string(digits.data(), conv.ptr) + " differs"};
            }
            in.kits = std::move(*k);
            in.settlements = t.settlements;
            in.census = t.census;
            in.settlement_races = t.settlement_races;
            in.civilizations = t.civilizations;
            in.sites = t.sites;
            in.relations = t.relations;  // P6-08c 10.7.2
            in.factions = t.factions;
            in.derived_sites = derived;
            in.rock_layer = rock_layer;
            in.region_layer = region_layer;
            for (const db::RockDistrictTableRow& r : rock.value()) {
                in.rock_type.push_back(r.rock_type);
            }
            try {
                in.roads = derive::plan_roads_from(roads.value(), n, water);
            } catch (const FatalError& f) {
                return db::Error{db::ErrorCode::corrupt_layer, std::string("site_plan: ") + f.what()};
            }
            for (const db::DerivedSiteRow& d : derived) {
                if (d.kind != 13) {
                    continue;
                }
                const std::int64_t s = sites.value().burial_settlement(d.id);
                if (s != 0) {
                    in.burial_first.emplace_back(s, d.id);
                }
            }
            std::stable_sort(in.burial_first.begin(), in.burial_first.end());
            in.burial_first.erase(std::unique(in.burial_first.begin(), in.burial_first.end(),
                                              [](const auto& a, const auto& b) { return a.first == b.first; }),
                                  in.burial_first.end());
            w.inputs = &in;
        }
        derive::PlansStats stats;
        if (const std::optional<std::string> bad =
                derive::plan_tables_problem(kits.value(), plans.value(), parts.value(), w, &stats)) {
            return db::Error{db::ErrorCode::corrupt_layer, *bad};
        }
        std::vector<PlanRow> rows;
        rows.reserve(plans.value().size());
        for (const db::SitePlanRow& r : plans.value()) {
            rows.push_back(row_of(r));
        }
        std::vector<PlanPart> ps;
        ps.reserve(parts.value().size());
        for (const db::PlanPartRow& r : parts.value()) {
            ps.push_back(part_of(r));
        }
        PlanIndex ix = from_rows(std::move(rows), std::move(ps), static_cast<std::int32_t>(n));
        ix.has_plans_ = w.plans_ran;
        ix.kits_ = std::move(kits).value();
        ix.counters_ = w.meta.counters;
        ix.front_m_ = w.plans_ran ? w.meta.tuning.front_m : 3;
        ix.stats_ = std::move(stats);
        if (history != nullptr) {
            for (const db::RaceRow& r : history->tables.races) {
                ix.race_keys_.emplace_back(r.id, r.key);
            }
            // the settlement kind at the plan year (census row at or before the year)
            const std::vector<db::SettlementCensusRow>& census = history->tables.census;
            for (std::size_t k = 0; k < ix.rows_.size(); ++k) {
                const PlanRow& p = ix.rows_[k];
                int kind = 0;
                auto it = std::lower_bound(census.begin(), census.end(), std::make_pair(p.owner_id, p.year + 1),
                                           [](const db::SettlementCensusRow& c, const std::pair<std::int64_t, std::int64_t>& v) {
                                               return std::make_pair(c.settlement, c.year) < v;
                                           });
                if (it != census.begin()) {
                    --it;
                    if (it->settlement == p.owner_id) {
                        kind = static_cast<int>(it->kind);
                    }
                }
                ix.kinds_[k] = kind;
            }
        }
        return ix;
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while reading the settlement plans"};
    }
}

PlanIndex PlanIndex::from_rows(std::vector<PlanRow> rows, std::vector<PlanPart> parts, std::int32_t n) {
    PlanIndex ix;
    std::stable_sort(rows.begin(), rows.end(), [](const PlanRow& a, const PlanRow& b) { return a.id < b.id; });
    std::stable_sort(parts.begin(), parts.end(), [](const PlanPart& a, const PlanPart& b) {
        return a.plan != b.plan ? a.plan < b.plan : a.seq < b.seq;
    });
    ix.rows_ = std::move(rows);
    ix.parts_ = std::move(parts);
    ix.n_ = n;
    ix.has_plans_ = true;
    ix.kinds_.assign(ix.rows_.size(), 0);
    ix.span_.assign(ix.rows_.size(), {0, 0});
    std::size_t at = 0;
    for (std::size_t k = 0; k < ix.rows_.size(); ++k) {
        while (at < ix.parts_.size() && ix.parts_[at].plan < ix.rows_[k].id) {
            ++at;
        }
        const std::size_t first = at;
        while (at < ix.parts_.size() && ix.parts_[at].plan == ix.rows_[k].id) {
            ++at;
        }
        ix.span_[k] = {first, at};
        ix.by_settlement_.emplace_back(ix.rows_[k].owner_id, ix.rows_[k].id);
    }
    std::stable_sort(ix.by_settlement_.begin(), ix.by_settlement_.end());
    return ix;
}

const PlanRow* PlanIndex::row(std::int64_t id) const noexcept {
    const auto it = std::lower_bound(rows_.begin(), rows_.end(), id,
                                     [](const PlanRow& r, std::int64_t v) { return r.id < v; });
    return it != rows_.end() && it->id == id ? &*it : nullptr;
}

const PlanRow* PlanIndex::of_settlement(std::int64_t s) const noexcept {
    const auto it = std::lower_bound(by_settlement_.begin(), by_settlement_.end(), std::make_pair(s, std::int64_t{0}));
    return it != by_settlement_.end() && it->first == s ? row(it->second) : nullptr;
}

std::span<const PlanPart> PlanIndex::parts(std::int64_t plan) const noexcept {
    const PlanRow* r = row(plan);
    if (r == nullptr) {
        return {};
    }
    const auto& [a, b] = span_[static_cast<std::size_t>(r - rows_.data())];
    return std::span<const PlanPart>(parts_.data() + a, b - a);
}

bool PlanIndex::inside(std::int64_t plan, std::int32_t x, std::int32_t y) const {
    const PlanRow* r = row(plan);
    if (r == nullptr) {
        return false;
    }
    const std::span<const PlanPart> ps = parts(plan);
    if (ps.empty()) {
        return false;
    }
    const derive::PlanVec o{16 * std::int64_t{r->anchor_x} + 8, 16 * std::int64_t{r->anchor_y} + 8};
    return star_inside(derive::PlanVec{r->cx, r->cy}, footprint_of(ps), derive::PlanVec{x, y} - o);
}

std::vector<std::int64_t> PlanIndex::at_cell(std::int32_t x, std::int32_t y) const {
    std::vector<std::int64_t> out;
    const std::int64_t mx = 16 * std::int64_t{x} + 8, my = 16 * std::int64_t{y} + 8;
    for (const PlanRow& r : rows_) {
        const std::int64_t reach = std::int64_t{r.radius} * 2 + 64;
        // Around C, not the anchor: a moved plan (P6-08c r5) lies up to 240 m
        // from its anchor, beyond this reach.
        const std::int64_t dx = mx - (16 * std::int64_t{r.anchor_x} + 8 + r.cx);
        const std::int64_t dy = my - (16 * std::int64_t{r.anchor_y} + 8 + r.cy);
        if (dx > reach || dx < -reach || dy > reach || dy < -reach) {
            continue;
        }
        if (inside(r.id, static_cast<std::int32_t>(mx), static_cast<std::int32_t>(my))) {
            out.push_back(r.id);
        }
    }
    return out;
}

bool PlanIndex::below(const PlanPart& plot) const {
    if (plot.kind != derive::PART_PLOT) {
        return false;
    }
    const PlanRow* r = row(plot.plan);
    if (r == nullptr) {
        return false;
    }
    const auto kit = std::find_if(kits_.begin(), kits_.end(), [r](const db::PlanKitRow& k) { return k.race == r->kit; });
    if (kit == kits_.end() || kit->above >= 1000) {
        return false;
    }
    // P6-08c 10.2: the build ring from the stored surface part s_k (the court a_s
    // or the gate-only ring); minus the wall inset when the plan is walled.
    // r4 (lead ruling L-C4): by the stored walled flag, as the stage does, so a
    // walled plan whose wall runs were all wet still subtracts it; a gate-only
    // plan (form 2) stores its build ring as the surface, so it subtracts none.
    const std::span<const PlanPart> ps = parts(plot.plan);
    const derive::PlanVec c{r->cx, r->cy};
    const auto surface = std::find_if(ps.begin(), ps.end(), [](const PlanPart& p) { return p.kind == derive::PART_SURFACE; });
    if (surface == ps.end() || surface->points.size() != 16U) {
        return true;  // no surface: everything is below
    }
    const bool walled = r->walled == 1 && r->form != derive::FORM_MOUNTAIN;
    const auto ok = std::find_if(kits_.begin(), kits_.end(), [r](const db::PlanKitRow& q) { return q.race == r->owner_kit; });
    const std::int64_t inset = walled && ok != kits_.end() ? ok->wall_inset : 0;
    std::array<derive::PlanVec, 16> w{};
    for (std::size_t k = 0; k < 16; ++k) {
        const derive::PlanVec sv{surface->points[k].u, surface->points[k].v};
        const std::int64_t sk = derive::plan_isqrt(derive::plan_len2(sv - c));
        // s_k is even along a D16 direction; recover it from the stored point
        std::int64_t best = 0;
        for (std::int64_t q = sk + 2; q >= 0 && q >= sk - 4; --q) {
            if (c + derive::plan_off(q, static_cast<std::int64_t>(k)) == sv) {
                best = q;
                break;
            }
        }
        w[k] = c + derive::plan_off(std::max<std::int64_t>(0, best - inset), static_cast<std::int64_t>(k));
    }
    for (const PlanPoint& p : plot.points) {
        if (!star_inside(c, w, derive::PlanVec{p.u, p.v})) {
            return true;
        }
    }
    return false;
}

int PlanIndex::kind(std::int64_t plan) const noexcept {
    const PlanRow* r = row(plan);
    return r == nullptr ? 0 : kinds_[static_cast<std::size_t>(r - rows_.data())];
}

std::int64_t PlanIndex::across(std::int64_t plan) const {
    const std::span<const PlanPart> ps = parts(plan);
    if (ps.empty()) {
        return 0;
    }
    const std::array<derive::PlanVec, 16> v = footprint_of(ps);
    std::int64_t best = 0;
    for (std::size_t k = 0; k < 8; ++k) {
        best = std::max(best, derive::plan_isqrt(derive::plan_len2(v[k] - v[k + 8])));
    }
    return best;
}

std::string_view PlanIndex::race_key(std::int64_t race) const noexcept {
    const auto it = std::lower_bound(race_keys_.begin(), race_keys_.end(), race,
                                     [](const auto& p, std::int64_t v) { return p.first < v; });
    if (it != race_keys_.end() && it->first == race) {
        return it->second;
    }
    const auto k = std::find_if(kits_.begin(), kits_.end(), [race](const db::PlanKitRow& r) { return r.race == race; });
    return k != kits_.end() ? std::string_view(k->key) : std::string_view();
}

// --- words ---------------------------------------------------------------------------------------

std::string_view plan_part_word(int kind) noexcept {
    static constexpr std::array<std::string_view, 15> WORDS{
        "footprint", "surface", "wall",    "gate",       "street", "bridge", "plot",  "district",
        "quay",      "landing stage", "tunnel", "lot row", "terrace", "trunk ring", "tower"};
    return kind >= 1 && kind <= 15 ? WORDS[static_cast<std::size_t>(kind - 1)] : std::string_view();
}

std::string_view wall_kind_word(int wall_kind) noexcept {
    static constexpr std::array<std::string_view, 4> WORDS{"palisade", "stone", "earth bank", "hedge"};
    return wall_kind >= 1 && wall_kind <= 4 ? WORDS[static_cast<std::size_t>(wall_kind - 1)] : std::string_view();
}

std::string_view plan_use_word(int kind, int use) noexcept {
    switch (kind) {
        case derive::PART_WALL: return wall_kind_word(use);
        case derive::PART_GATE: {
            static constexpr std::array<std::string_view, 3> W{"trail", "road", "field gate"};
            return use >= 1 && use <= 3 ? W[static_cast<std::size_t>(use - 1)] : std::string_view();
        }
        case derive::PART_STREET:
        case derive::PART_BRIDGE: {  // a bridge has its street's use (1 to 4, r5 8)
            static constexpr std::array<std::string_view, 8> W{"main", "ring", "grid",  "quay lead",
                                                               "lane", "access", "arc", "link"};
            const int top = kind == derive::PART_BRIDGE ? 4 : 8;
            return (use >= 1 && use <= top) || use == derive::STREET_LINK ? W[static_cast<std::size_t>(use - 1)]
                                                                          : std::string_view();
        }
        case derive::PART_PLOT: {
            static constexpr std::array<std::string_view, 23> W{
                "square",  "seat",   "temple",  "guild house",   "order house", "library",   "burial ground",
                "market",  "hall",   "inn",     "well",          "smithy",      "granary",   "wayshrine",
                "shrine",  "sanctum", "harbour house", "old seat", "mine head",  "chapter house", "great building",
                "governing house", "guild hall"};
            return use >= 10 && use <= 32 ? W[static_cast<std::size_t>(use - 10)] : std::string_view();
        }
        case derive::PART_DISTRICT: {
            static constexpr std::array<std::string_view, 8> W{"old town", "homes", "craft", "", "keep", "below", "grove", "warren"};
            return use >= 1 && use <= 8 ? W[static_cast<std::size_t>(use - 1)] : std::string_view();
        }
        case derive::PART_TUNNEL: {
            static constexpr std::array<std::string_view, 3> W{"hall tunnel", "loop", "gallery"};
            return use >= 1 && use <= 3 ? W[static_cast<std::size_t>(use - 1)] : std::string_view();
        }
        case derive::PART_TERRACE: return use == 1 ? std::string_view("terrace") : std::string_view();
        case derive::PART_TOWER: {
            static constexpr std::array<std::string_view, 2> W{"wall tower", "gate tower"};
            return use >= 1 && use <= 2 ? W[static_cast<std::size_t>(use - 1)] : std::string_view();
        }
        default: return {};
    }
}

std::string_view plan_great_word(int code) noexcept {
    static constexpr std::array<std::string_view, 6> W{"keep",      "great hall",   "high house",
                                                       "moot tree", "great burrow", "chieftain's hall"};
    return code >= 1 && code <= 6 ? W[static_cast<std::size_t>(code - 1)] : std::string_view();
}

std::string_view plan_gov_word(int code) noexcept {
    static constexpr std::array<std::string_view, 6> W{"reeve's hall",   "thane's hall", "warden's house",
                                                       "elder's bower", "boss's den",   "war chief's lodge"};
    return code >= 1 && code <= 6 ? W[static_cast<std::size_t>(code - 1)] : std::string_view();
}

std::string_view plan_form_word(int form) noexcept {
    return form == derive::FORM_HILL ? std::string_view("hill")
                                     : (form == derive::FORM_MOUNTAIN ? std::string_view("mountain") : std::string_view());
}

std::string_view plan_sliver_word(int sliver) noexcept {
    static constexpr std::array<std::string_view, 5> W{"moved", "steep", "old ruin", "floor shape", "failed"};
    return sliver >= 1 && sliver <= 5 ? W[static_cast<std::size_t>(sliver - 1)] : std::string_view();
}

std::string_view decay_word(int decay) noexcept {
    static constexpr std::array<std::string_view, 5> WORDS{"", "fresh", "weathered", "old", "ancient"};
    return decay >= 0 && decay <= 4 ? WORDS[static_cast<std::size_t>(decay)] : std::string_view();
}

std::string_view plan_ruin_word(int ruin) noexcept {
    static constexpr std::array<std::string_view, 6> WORDS{"sacked", "overrun", "plague", "famine", "left", "fled"};
    return ruin >= 1 && ruin <= 6 ? WORDS[static_cast<std::size_t>(ruin - 1)] : std::string_view();
}

bool plan_plot_holds(const PlanPart& plot, std::int64_t u, std::int64_t v) noexcept {
    if (plot.points.size() != 4U) {
        return false;
    }
    const auto at = [&plot](std::size_t i) { return derive::PlanVec{plot.points[i].u, plot.points[i].v}; };
    const int o = sgn(derive::plan_cross(at(1) - at(0), at(2) - at(1)));
    for (std::size_t i = 0; i < 4; ++i) {
        const int s = sgn(derive::plan_cross(at((i + 1) % 4) - at(i), derive::PlanVec{u, v} - at(i)));
        if (s != 0 && s != o) {
            return false;
        }
    }
    return true;
}

namespace {

std::string_view kind_word(int kind) noexcept {
    static constexpr std::array<std::string_view, 5> W{"hamlet", "village", "town", "city", "fortress"};
    return kind >= 1 && kind <= 5 ? W[static_cast<std::size_t>(kind - 1)] : std::string_view("settlement");
}

}  // namespace

std::string plan_text(const PlanRow& row, const PlanIndex& index) {
    std::string out(index.race_key(row.kit));
    out += " ";
    out += kind_word(index.kind(row.id));
    out += " plan";
    const std::span<const PlanPart> ps = index.parts(row.id);
    if (ps.empty()) {
        return out + ", empty";
    }
    out += ", across " + db::format_i64(index.across(row.id)) + " m, ";
    int wall = 0, gates = 0;
    std::vector<std::pair<std::int64_t, std::int64_t>> quarters;  // (race, count)
    for (const PlanPart& p : ps) {
        if (p.kind == derive::PART_WALL && wall == 0) {
            wall = p.use;
        }
        gates += p.kind == derive::PART_GATE ? 1 : 0;
        if (p.kind == derive::PART_DISTRICT && p.use != derive::DISTRICT_OLD_TOWN && p.use != derive::DISTRICT_KEEP) {
            auto it = std::find_if(quarters.begin(), quarters.end(), [&p](const auto& q) { return q.first == p.race; });
            if (it == quarters.end()) {
                quarters.emplace_back(p.race, 1);
            } else {
                ++it->second;
            }
        }
    }
    out += wall != 0 ? std::string(wall_kind_word(wall)) + " walls" : std::string("unwalled");
    out += ", " + db::format_i64(gates) + (gates == 1 ? " gate" : " gates");
    // P6-08b 16: lots and civic uses, before the quarters
    const std::int64_t lot_count = index.lots(row.id);
    if (lot_count > 0) {
        out += ", " + db::format_i64(lot_count) + " lots";
        const std::int64_t below = index.lots_below(row.id);  // P6-08c 16
        if (below > 0) {
            out += " (" + db::format_i64(below) + " below)";
        }
    }
    std::string civic;
    for (const PlanPart& p : ps) {
        if (p.kind == derive::PART_PLOT && p.use >= derive::PLOT_MARKET && p.use <= derive::PLOT_WAYSHRINE) {
            civic += (civic.empty() ? "" : ",") + std::string(plan_use_word(p.kind, p.use));
        }
    }
    if (!civic.empty()) {
        out += ", civic: " + civic;
    }
    // P6-08c 16: trunks, the great building, the veil
    std::int64_t trunks = 0;
    for (const PlanPart& p : ps) {
        trunks += p.kind == derive::PART_TRUNK ? static_cast<std::int64_t>(p.points.size()) : 0;
    }
    if (trunks > 0) {
        out += ", " + db::format_i64(trunks) + " trunks";
    }
    for (const PlanPart& p : ps) {
        if (p.kind == derive::PART_PLOT && p.use == derive::PLOT_GREAT) {
            out += ", " + std::string(plan_great_word(static_cast<int>(p.ref)));
        }
    }
    // P6-08c r4 16: the governing house, guild halls, shops and the form
    for (const PlanPart& p : ps) {
        if (p.kind == derive::PART_PLOT && p.use == derive::PLOT_GOV) {
            out += ", " + std::string(plan_gov_word(static_cast<int>(p.ref)));
        }
    }
    const std::int64_t halls = index.guild_halls(row.id);
    if (halls > 0) {
        out += ", " + db::format_i64(halls) + (halls == 1 ? " guild hall" : " guild halls");
    }
    const std::int64_t shop_lots = index.shops(row.id);
    if (shop_lots > 0) {
        out += ", " + db::format_i64(shop_lots) + " shops";
    }
    if (row.form > 0) {
        const int k = index.kind(row.id);
        out += ", " + std::string(plan_form_word(static_cast<int>(row.form))) + " " + std::string(index.race_key(row.kit)) +
               " " + std::string(k == 5 ? std::string_view("hold") : kind_word(k));
    }
    if (row.sliver >= derive::SLIVER_MOVED && row.sliver <= derive::SLIVER_FORCED) {  // r5 16
        out += ", moved " + db::format_i64(index.moved_m(row.id)) + " m";
        if (row.sliver == derive::SLIVER_FORCED) {
            out += ", floor shape";
        }
    }
    if (row.veil > 0) {
        out += ", veiled " + db::format_i64(row.veil) + " m";
    }
    std::stable_sort(quarters.begin(), quarters.end(), [](const auto& a, const auto& b) {
        return a.second != b.second ? a.second > b.second : a.first < b.first;
    });
    if (!quarters.empty()) {
        out += ", quarters: ";
        for (std::size_t i = 0; i < quarters.size(); ++i) {
            out += (i == 0 ? "" : ", ") + std::string(index.race_key(quarters[i].first)) + " " +
                   db::format_i64(quarters[i].second);
        }
    }
    return out;
}

}  // namespace worldgen::inspect

namespace worldgen::inspect {

// --- P6-08b 16 ------------------------------------------------------------------------------------

std::int64_t PlanIndex::lots(std::int64_t plan) const {
    std::int64_t n = 0;
    for (const PlanPart& p : parts(plan)) {
        n += p.kind == derive::PART_LOT_ROW ? p.use : 0;
    }
    return n;
}

// --- P6-08c 16 ------------------------------------------------------------------------------------

bool PlanIndex::below_lot(std::int64_t plan, int seq) const {
    const std::span<const PlanPart> ps = parts(plan);
    if (seq < 1 || static_cast<std::size_t>(seq) > ps.size()) {
        return false;
    }
    const PlanPart& p = ps[static_cast<std::size_t>(seq - 1)];
    if (p.kind != derive::PART_LOT_ROW || p.ref < 1 || static_cast<std::size_t>(p.ref) > ps.size()) {
        return false;
    }
    return ps[static_cast<std::size_t>(p.ref - 1)].kind == derive::PART_TUNNEL;
}

std::int64_t PlanIndex::lots_below(std::int64_t plan) const {
    std::int64_t n = 0;
    const std::span<const PlanPart> ps = parts(plan);
    for (std::size_t i = 0; i < ps.size(); ++i) {
        n += below_lot(plan, static_cast<int>(i + 1)) ? ps[i].use : 0;
    }
    return n;
}

std::int64_t PlanIndex::dwellings(std::int64_t plan) const {
    std::int64_t n = lots(plan);
    for (const PlanPart& p : parts(plan)) {
        n += p.kind == derive::PART_TRUNK ? static_cast<std::int64_t>(p.points.size()) : 0;
    }
    return n;
}

// --- P6-08c r4 16 ---------------------------------------------------------------------------------

std::int64_t PlanIndex::form(std::int64_t plan) const {
    const PlanRow* r = row(plan);
    return r == nullptr ? 0 : r->form;
}

bool PlanIndex::shop_row(std::int64_t plan, int seq) const {
    const std::span<const PlanPart> ps = parts(plan);
    return seq >= 1 && static_cast<std::size_t>(seq) <= ps.size() &&
           ps[static_cast<std::size_t>(seq - 1)].kind == derive::PART_LOT_ROW && ps[static_cast<std::size_t>(seq - 1)].width == 1;
}

std::int64_t PlanIndex::shops(std::int64_t plan) const {
    std::int64_t n = 0;
    for (const PlanPart& p : parts(plan)) {
        n += p.kind == derive::PART_LOT_ROW && p.width == 1 ? p.use : 0;
    }
    return n;
}

std::int64_t PlanIndex::guild_halls(std::int64_t plan) const {
    std::int64_t n = 0;
    for (const PlanPart& p : parts(plan)) {
        n += p.kind == derive::PART_PLOT && p.use == derive::PLOT_GUILD_HALL ? 1 : 0;
    }
    return n;
}

std::int64_t PlanIndex::veil(std::int64_t plan) const {
    const PlanRow* r = row(plan);
    return r == nullptr ? 0 : r->veil;
}

std::int64_t PlanIndex::veil_welcome(std::int64_t plan) const {
    const PlanRow* r = row(plan);
    return r == nullptr ? 0 : r->veil_welcome;
}

const PlanPart* PlanIndex::tunnel_of(std::int64_t plan, int plot_seq) const {
    for (const PlanPart& p : parts(plan)) {
        if (p.kind == derive::PART_TUNNEL && p.use == derive::TUNNEL_HALL && p.ref == plot_seq) {
            return &p;
        }
    }
    return nullptr;
}

derive::PlanReach PlanIndex::reach(std::int64_t plan, int plot_seq) const {
    const PlanRow* r = row(plan);
    const std::span<const PlanPart> ps = parts(plan);
    if (r == nullptr || plot_seq < 1 || static_cast<std::size_t>(plot_seq) > ps.size()) {
        return derive::PlanReach::none;
    }
    std::vector<derive::PlanShape> shapes;
    shapes.reserve(ps.size());
    for (const PlanPart& p : ps) {
        derive::PlanShape s;
        s.kind = p.kind;
        s.use = p.use;
        s.width = p.width;
        s.ref = p.ref;
        for (const PlanPoint& v : p.points) {
            s.points.push_back(derive::PlanVec{v.u, v.v});
        }
        s.below = p.kind == derive::PART_PLOT && below(p);
        shapes.push_back(std::move(s));
    }
    return derive::plan_plot_reach(shapes, static_cast<std::size_t>(plot_seq - 1), derive::PlanVec{r->cx, r->cy},
                                   front_m_);
}

bool PlanIndex::fronts(std::int64_t plan, int plot_seq) const {
    return reach(plan, plot_seq) != derive::PlanReach::none;
}

std::vector<std::array<PlanPoint, 4>> lot_quads(const PlanPart& lot_row) {
    std::vector<std::array<PlanPoint, 4>> out;
    if (lot_row.kind != derive::PART_LOT_ROW || lot_row.points.size() != 4U || lot_row.use < 1) {
        return out;
    }
    const std::int64_t n = lot_row.use;
    const auto at = [&lot_row](std::size_t i) { return derive::PlanVec{lot_row.points[i].u, lot_row.points[i].v}; };
    const derive::PlanVec f0 = at(0), f1 = at(1), b0 = at(3), b1 = at(2);
    const auto lerp = [n](derive::PlanVec a, derive::PlanVec b, std::int64_t i) {
        return PlanPoint{static_cast<std::int32_t>(a.x + derive::plan_rnd((b.x - a.x) * i, n)),
                         static_cast<std::int32_t>(a.y + derive::plan_rnd((b.y - a.y) * i, n))};
    };
    for (std::int64_t i = 0; i < n; ++i) {
        out.push_back({lerp(f0, f1, i), lerp(f0, f1, i + 1), lerp(b0, b1, i + 1), lerp(b0, b1, i)});
    }
    return out;
}

PlanDecayStyle plan_decay_style(int decay) noexcept {
    PlanDecayStyle s;
    switch (decay) {
        case 1:  // P6-08b 8.5 (a) [D]: fresh
            s.fill16 = 8;
            s.plot16 = 10;
            s.wall_mod = 6;
            s.wall_keep_lt = 5;
            s.street16 = 10;
            s.plot_outline = true;
            break;
        case 2:  // 8.5 (a) [D]: weathered
            s.fill16 = 4;
            s.plot16 = 6;
            s.wall_mod = 3;
            s.wall_keep_lt = 2;
            s.street16 = 10;
            s.street_dotted = true;
            s.plot_outline = true;
            break;
        case 3:
            s.fill16 = 0;
            s.plot16 = 16;
            s.wall_mod = 2;
            s.wall_keep_lt = 1;
            s.street_dotted = true;
            s.plots_filled = false;
            s.plot_outline = true;
            break;
        case 4:
            s.fill16 = 0;
            s.plot16 = 8;
            s.wall_mod = 4;
            s.wall_keep_lt = 1;
            s.streets = false;
            s.plots_filled = false;
            s.plot_outline = true;
            s.lot_outline16 = 8;
            break;
        default: break;
    }
    return s;
}

// --- P6-08c r5 16 ---------------------------------------------------------------------------------

std::int64_t PlanIndex::sliver(std::int64_t plan) const {
    const PlanRow* r = row(plan);
    return r == nullptr ? 0 : r->sliver;
}

const PlanPart* PlanIndex::link_of(std::int64_t plan) const {
    for (const PlanPart& p : parts(plan)) {
        if (p.kind == derive::PART_STREET && p.use == derive::STREET_LINK) {
            return &p;
        }
    }
    return nullptr;
}

std::int64_t PlanIndex::moved_m(std::int64_t plan) const {
    const PlanRow* r = row(plan);
    if (r == nullptr) {
        return 0;
    }
    const std::int64_t x = r->cx, y = r->cy;
    return derive::plan_isqrt(x * x + y * y);
}

}  // namespace worldgen::inspect
