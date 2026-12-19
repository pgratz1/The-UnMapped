// P6-08 18 (spec docs/specs/p6-08-settlement-plans.md): the reader checks PL0
// to PL7 of the tables plan_kit, site_plan and plan_part, first failure
// returned, prefix "site_plan: ". PL7 recomputes every plan.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "worldgen/core/error.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/plans.hpp"

namespace worldgen::derive {

namespace {

std::string problem(const std::string& what) {
    return "site_plan: " + what;
}

std::string pid(std::int64_t id) {
    return "p" + db::format_i64(id);
}

std::string part(const db::PlanPartRow& r) {
    return pid(r.plan) + " part " + db::format_i64(r.seq);
}

template <class Row>
bool has_id(std::span<const Row> rows, std::int64_t id) {
    const auto it =
        std::lower_bound(rows.begin(), rows.end(), id, [](const Row& r, std::int64_t v) { return r.id < v; });
    return it != rows.end() && it->id == id;
}

template <class Row>
const Row* find_id(std::span<const Row> rows, std::int64_t id) {
    const auto it =
        std::lower_bound(rows.begin(), rows.end(), id, [](const Row& r, std::int64_t v) { return r.id < v; });
    return it != rows.end() && it->id == id ? &*it : nullptr;
}

bool kit_canonical(const db::PlanKitRow& r, std::span<const db::RaceRow> races) {
    const db::RaceRow* race = find_id(races, r.race);
    if (race == nullptr || race->key != r.key || r.rays.size() != 32U) {
        return false;
    }
    const std::optional<std::vector<PlanKit>> kits = plan_kits_from_rows(std::span<const db::PlanKitRow>(&r, 1));
    if (!kits || kits->size() != 1U) {
        return false;
    }
    const PlanKit& k = kits->front();
    for (std::size_t i = 0; i < PLAN_KIT_FIELD_COUNT; ++i) {
        const std::int64_t v = plan_kit_field(k, i);
        if (v < plan_kit_fields()[i].min || v > plan_kit_fields()[i].max) {
            return false;
        }
    }
    return !plan_kit_values_problem(k);
}

}  // namespace

std::optional<std::string> plan_tables_problem(std::span<const db::PlanKitRow> kits,
                                               std::span<const db::SitePlanRow> plans,
                                               std::span<const db::PlanPartRow> parts, const PlanCheckWorld& w,
                                               PlansStats* stats) {
    // PL0
    if (!w.plans_ran) {
        if (!kits.empty() || !plans.empty() || !parts.empty()) {
            return problem("rows in a world without plans");
        }
        return std::nullopt;
    }
    for (const db::SitePlanRow& p : plans) {
        for (const std::int64_t race : {p.kit, p.owner_kit}) {
            const bool ok = std::any_of(kits.begin(), kits.end(), [race](const db::PlanKitRow& k) { return k.race == race; });
            if (!ok) {
                return problem("no kit for race " + db::format_i64(race));
            }
        }
    }
    if (w.inputs == nullptr) {
        return problem("the world has no inputs for the plans");
    }
    const PlanInputs& in = *w.inputs;
    // PL0 (P6-08b 9, A4): E read through plans_end_year equals the history tables' end year.
    if (w.history_end_year && *w.history_end_year != in.end_year) {
        return problem("end year differs");
    }
    // PL1: ever-stood settlements, ascending id
    std::vector<const db::SettlementRow*> stood;
    for (const db::SettlementRow& s : in.settlements) {
        if (s.founded_year <= in.end_year && (!s.ruined_year || s.founded_year < *s.ruined_year)) {
            stood.push_back(&s);
        }
    }
    for (std::size_t k = 0; k < plans.size(); ++k) {
        const db::SitePlanRow& p = plans[k];
        if (p.id != static_cast<std::int64_t>(k) + 1 || p.owner_type != PLAN_OWNER_SETTLEMENT || k >= stood.size() ||
            p.owner_id != stood[k]->id) {
            return problem(pid(p.id) + " is out of place");
        }
    }
    if (plans.size() < stood.size()) {
        return problem(pid(static_cast<std::int64_t>(plans.size()) + 1) + " is out of place");
    }
    // PL2
    for (std::size_t k = 0; k < plans.size(); ++k) {
        const db::SitePlanRow& p = plans[k];
        const db::SettlementRow& s = *stood[k];
        const std::int64_t year = s.ruined_year ? *s.ruined_year - 1 : in.end_year;
        std::int64_t decay = 0;
        if (s.ruined_year) {
            decay = 1;
            for (const std::int64_t y : in.tuning.decay_years) {
                decay += y <= in.end_year - *s.ruined_year ? 1 : 0;
            }
        }
        const std::int64_t at = s.y * in.n + s.x;
        const std::uint16_t d = at >= 0 && static_cast<std::size_t>(at) < in.rock_layer.size()
                                    ? in.rock_layer[static_cast<std::size_t>(at)]
                                    : 0;
        const std::int64_t stone = d >= 1 && d <= in.rock_type.size() ? in.rock_type[d - 1U] : 0;
        const bool ok = p.unit == PLAN_UNIT_MM && p.axis >= 0 && p.axis <= 15 && (p.walled == 0 || p.walled == 1) &&
                        p.decay == decay && p.ruin == (s.ruined_year ? s.ending : 0) && p.year == year &&
                        p.stone == stone && p.anchor_x == s.x && p.anchor_y == s.y &&
                        has_id(in.races, p.kit) && has_id(in.races, p.owner_kit);
        if (!ok) {
            return problem(pid(p.id) + " has a bad value");
        }
    }
    // PL3
    const std::int64_t bound = 2 * in.tuning.r_max[3] + 256;
    std::vector<std::vector<PlanVec>> decoded(parts.size());
    {
        std::int64_t prev_plan = 0, prev_seq = 0;
        for (std::size_t i = 0; i < parts.size(); ++i) {
            const db::PlanPartRow& r = parts[i];
            const bool order = r.plan >= 1 && r.plan <= static_cast<std::int64_t>(plans.size()) &&
                               (r.plan == prev_plan ? r.seq == prev_seq + 1 : (r.plan > prev_plan && r.seq == 1));
            const bool kind_ok = r.kind >= 1 && r.kind <= PART_LOT_ROW &&
                                 plan_use_valid(static_cast<int>(r.kind), static_cast<int>(r.use)) &&
                                 (r.kind != PART_LOT_ROW || r.use <= in.tuning.lot_run_max);
            const bool width_ok = ((r.kind >= PART_WALL && r.kind <= PART_BRIDGE) || r.kind == PART_TUNNEL)
                                      ? r.width >= 1
                                      : r.width == 0;
            std::optional<std::vector<PlanVec>> pts = decode_plan_points(r.points);
            bool pts_ok = pts.has_value();
            if (pts_ok) {
                const std::size_t n = pts->size();
                switch (r.kind) {
                    case PART_FOOTPRINT:
                    case PART_SURFACE: pts_ok = n == 16U; break;
                    case PART_PLOT:
                    case PART_LOT_ROW: pts_ok = n == 4U; break;
                    case PART_TUNNEL: pts_ok = n == 2U; break;
                    case PART_DISTRICT: pts_ok = n >= 3U; break;
                    case PART_GATE:
                    case PART_BRIDGE:
                    case PART_QUAY:
                    case PART_LANDING: pts_ok = n == 2U; break;
                    default: pts_ok = n >= 2U; break;
                }
                for (const PlanVec v : *pts) {
                    pts_ok = pts_ok && v.x <= bound && v.x >= -bound && v.y <= bound && v.y >= -bound;
                }
            }
            if (!order || !kind_ok || !width_ok || !pts_ok) {
                return problem(part(r) + " is malformed");
            }
            decoded[i] = std::move(*pts);
            prev_plan = r.plan;
            prev_seq = r.seq;
        }
    }
    // PL4
    {
        std::size_t i = 0;
        while (i < parts.size()) {
            std::size_t j = i;
            int footprints = 0;
            while (j < parts.size() && parts[j].plan == parts[i].plan) {
                footprints += parts[j].kind == PART_FOOTPRINT ? 1 : 0;
                ++j;
            }
            if (parts[i].kind != PART_FOOTPRINT || footprints != 1) {
                return problem(pid(parts[i].plan) + " has no footprint");
            }
            i = j;
        }
    }
    // PL5
    {
        const auto road = [&in](std::int64_t id) {
            return std::any_of(in.roads.begin(), in.roads.end(), [id](const PlanRoad& r) { return r.id == id; });
        };
        const auto site_of_kind = [&in](std::int64_t id, std::int64_t kind) {
            const db::SiteRow* s = find_id(in.sites, id);
            return s != nullptr && (kind == 0 || s->kind == kind);
        };
        // P6-08b: the part of seq `ref` in the plan of parts[i], nullptr when none.
        const auto in_plan = [&parts](std::size_t i, std::int64_t ref) -> const db::PlanPartRow* {
            const db::PlanPartRow& r = parts[i];
            const std::int64_t first = static_cast<std::int64_t>(i) - (r.seq - 1);
            const std::int64_t at = first + ref - 1;
            if (ref < 1 || at < 0 || at >= static_cast<std::int64_t>(parts.size()) ||
                parts[static_cast<std::size_t>(at)].plan != r.plan) {
                return nullptr;
            }
            return &parts[static_cast<std::size_t>(at)];
        };
        for (std::size_t i = 0; i < parts.size(); ++i) {
            const db::PlanPartRow& r = parts[i];
            bool ok = true;
            switch (r.kind) {
                case PART_GATE:
                    ok = r.use == GATE_FIELD ? r.ref == 0 : (road(r.ref) || site_of_kind(r.ref, 10));
                    break;
                case PART_STREET:
                    if (r.use == STREET_MAIN) {  // 0 from a field gate
                        ok = r.ref == 0 || road(r.ref) || site_of_kind(r.ref, 10);
                    } else if (r.use == STREET_QUAY) {
                        ok = site_of_kind(r.ref, 10);
                    } else if (r.use == STREET_ACCESS) {
                        const db::PlanPartRow* p = in_plan(i, r.ref);
                        ok = p != nullptr && p->kind == PART_PLOT;
                    } else {
                        ok = r.ref == 0;
                    }
                    break;
                case PART_BRIDGE: {
                    const std::int64_t first = static_cast<std::int64_t>(i) - (r.seq - 1);
                    const std::int64_t at = first + r.ref - 1;
                    ok = r.ref >= 1 && r.ref < r.seq && at >= 0 &&
                         parts[static_cast<std::size_t>(at)].kind == PART_STREET &&
                         parts[static_cast<std::size_t>(at)].use == r.use;
                    break;
                }
                case PART_PLOT:
                    switch (r.use) {
                        case PLOT_SQUARE: ok = r.ref == 0; break;
                        case PLOT_SEAT: ok = has_id(in.civilizations, r.ref); break;
                        case PLOT_TEMPLE: ok = site_of_kind(r.ref, 6); break;
                        case PLOT_GUILD: ok = site_of_kind(r.ref, 8); break;
                        case PLOT_ORDER: ok = site_of_kind(r.ref, 9); break;
                        case PLOT_LIBRARY: ok = site_of_kind(r.ref, 4); break;
                        case PLOT_MARKET:
                        case PLOT_HALL:
                        case PLOT_INN:
                        case PLOT_WELL:
                        case PLOT_SMITHY:
                        case PLOT_GRANARY:
                        case PLOT_WAYSHRINE: ok = r.ref == 0; break;
                        default: {
                            const db::DerivedSiteRow* d = find_id(in.derived_sites, r.ref);
                            ok = d != nullptr && d->kind == 13;
                            break;
                        }
                    }
                    break;
                case PART_QUAY: ok = site_of_kind(r.ref, 10); break;
                case PART_TUNNEL: {
                    const db::PlanPartRow* p = in_plan(i, r.ref);
                    ok = p != nullptr && p->kind == PART_PLOT;
                    break;
                }
                case PART_LOT_ROW: {
                    const db::PlanPartRow* p = in_plan(i, r.ref);
                    ok = p != nullptr && p->kind == PART_STREET &&
                         (p->use == STREET_MAIN || p->use == STREET_RING || p->use == STREET_GRID ||
                          p->use == STREET_LANE);
                    break;
                }
                case PART_LANDING: ok = road(r.ref); break;
                default: ok = r.ref == 0; break;
            }
            if (!ok) {
                return problem(part(r) + " names a bad ref");
            }
        }
    }
    // PL6 and PL7: the kit rows, then the recomputation.
    for (const db::PlanKitRow& k : kits) {
        if (!kit_canonical(k, in.races)) {
            return problem("kit " + db::format_i64(k.race) + " differs");
        }
    }
    for (std::size_t i = 1; i < kits.size(); ++i) {
        if (kits[i].race <= kits[i - 1].race) {
            return problem("kit " + db::format_i64(kits[i].race) + " differs");
        }
    }
    // PL6 (A1): the meta tuning passes plans_order and plans_values.
    if (w.meta.tuning_bad) {
        return problem("meta differs");
    }
    {
        const std::vector<db::PlanKitRow> expect = plan_kit_rows(in.kits, in.races);
        if (expect.size() != kits.size()) {
            return problem("kit " + db::format_i64(kits.empty() ? 0 : kits.back().race) + " differs");
        }
    }
    PlansOutput again;
    try {
        again = derive_plans(in, 1);
    } catch (const FatalError&) {
        return problem(pid(plans.empty() ? 1 : plans.front().id) + " differs from the rules");
    }
    if (stats != nullptr) {
        *stats = again.stats;
    }
    if (!(again.counters == w.meta.counters)) {
        return problem("meta differs");
    }
    std::size_t at = 0;
    for (std::size_t k = 0; k < plans.size(); ++k) {
        const PlanResult& e = again.plans[k];
        bool same = e.row == plans[k];
        for (std::size_t q = 0; same && q < e.parts.size(); ++q) {
            same = at + q < parts.size() && parts[at + q] == e.parts[q];
        }
        same = same && (at + e.parts.size() == parts.size() || parts[at + e.parts.size()].plan != plans[k].id);
        if (!same) {
            return problem(pid(plans[k].id) + " differs from the rules");
        }
        at += e.parts.size();
    }
    return std::nullopt;
}

}  // namespace worldgen::derive
