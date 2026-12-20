// P6-08 18 (spec docs/specs/p6-08-settlement-plans.md): the reader checks PL0
// to PL7 of the tables plan_kit, site_plan and plan_part, first failure
// returned, prefix "site_plan: ". PL7 recomputes every plan.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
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
    // PL0 (P6-08c 17, audit A2): out-of-range meta tuning is refused before PL1 reads it.
    if (w.meta.tuning_bad) {
        return problem("meta differs");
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
                        has_id(in.races, p.kit) && has_id(in.races, p.owner_kit) &&
                        // P6-08c 17: the veil
                        p.veil >= 0 && p.veil_welcome >= p.veil && (decay == 0 || (p.veil == 0 && p.veil_welcome == 0)) &&
                        (p.veil != 0 || p.veil_welcome == 0) &&
                        // P6-08c r4 PL2: form in 0..2 (integration: out of range is a bad value, as the reference)
                        p.form >= FORM_NONE && p.form <= FORM_MOUNTAIN;
        if (!ok) {
            return problem(pid(p.id) + " has a bad value");
        }
    }
    // PL2 (P6-08c r4): the form. A plan of form 2 has no wall part and no tower; the per-plan flags come from a
    // scan of the part rows' plan and kind columns only (PL3 checks their order after).
    {
        std::vector<std::uint8_t> walls(plans.size() + 1, 0);
        for (const db::PlanPartRow& r : parts) {
            if (r.plan >= 1 && r.plan <= static_cast<std::int64_t>(plans.size()) &&
                (r.kind == PART_WALL || r.kind == PART_TOWER)) {
                walls[static_cast<std::size_t>(r.plan)] = 1;
            }
        }
        for (const db::SitePlanRow& p : plans) {
            const PlanKit* kit = nullptr;
            for (const PlanKit& k : in.kits) {
                kit = k.race == p.kit ? &k : kit;
            }
            const bool formless = kit == nullptr || kit->gate_only_mm == 0 || kit->above >= 1000;
            if (p.form < FORM_NONE || p.form > FORM_MOUNTAIN || (formless && p.form != FORM_NONE)) {
                return problem(pid(p.id) + " form differs");
            }
            if (p.form == FORM_MOUNTAIN && walls[static_cast<std::size_t>(p.id)] != 0U) {
                return problem(pid(p.id) + " gate-only plan has a wall");
            }
        }
    }
    // PL2 (P6-08c r5 10.16.6): sliver in 0..5, 0 on an empty plan; a moved plan within the move bound of its
    // anchor; the stored footprint passes the sliver test unless the value is 5, and fails it when it is 5. The
    // footprint is the plan's first part of kind 1 (PL3 and PL4 check the rows after; a footprint that cannot be
    // read is left to them).
    {
        std::vector<std::int64_t> first_part(plans.size() + 1, -1);
        for (std::size_t i = 0; i < parts.size(); ++i) {
            const db::PlanPartRow& r = parts[i];
            if (r.plan >= 1 && r.plan <= static_cast<std::int64_t>(plans.size()) &&
                first_part[static_cast<std::size_t>(r.plan)] < 0) {
                first_part[static_cast<std::size_t>(r.plan)] = static_cast<std::int64_t>(i);
            }
        }
        const PlansTuning& t = in.tuning;
        const std::int64_t reach = std::max({t.sliver_move_max_m, t.centre_max_m, std::int64_t{48}});
        for (std::size_t k = 0; k < plans.size(); ++k) {
            const db::SitePlanRow& p = plans[k];
            const std::int64_t fp = first_part[static_cast<std::size_t>(p.id)];
            bool ok = p.sliver >= SLIVER_NONE && p.sliver <= SLIVER_FAILED && (fp >= 0 || p.sliver == SLIVER_NONE);
            if (ok && p.sliver >= SLIVER_MOVED && p.sliver <= SLIVER_FORCED) {
                // integration reading R-15: off(r, k) can lie up to 1 m beyond r (|D16| > 1024 on odd k), so the
                // bound is (reach + 1)^2
                const std::int64_t lim = reach + 1;
                ok = p.cx <= lim && p.cx >= -lim && p.cy <= lim && p.cy >= -lim && p.cx * p.cx + p.cy * p.cy <= lim * lim;
            }
            if (ok && fp >= 0 && parts[static_cast<std::size_t>(fp)].kind == PART_FOOTPRINT) {
                const std::optional<std::vector<PlanVec>> v = decode_plan_points(parts[static_cast<std::size_t>(fp)].points);
                if (v && v->size() == 16U) {
                    const db::SettlementRow& s = *stood[k];
                    std::int64_t kind = s.kind;
                    if (s.ruined_year) {  // the kind at the plan's year, as the pre-pass reads it
                        const auto lo = std::lower_bound(
                            in.census.begin(), in.census.end(), std::make_pair(s.id, *s.ruined_year),
                            [](const db::SettlementCensusRow& c, std::pair<std::int64_t, std::int64_t> key) {
                                return std::make_pair(c.settlement, c.year) < key;
                            });
                        kind = lo != in.census.begin() && std::prev(lo)->settlement == s.id ? std::prev(lo)->kind : s.kind;
                    }
                    const std::int64_t across =
                        kind >= 1 && kind <= PLAN_KINDS ? t.sliver_across[static_cast<std::size_t>(kind - 1)] : 0;
                    const PlanSliverMeasure m = plan_sliver_test(std::span<const PlanVec, 16>(v->data(), 16),
                                                                 PlanVec{p.cx, p.cy}, p.radius, across,
                                                                 t.sliver_fill_permille);
                    ok = m.passes == (p.sliver != SLIVER_FAILED);
                }
            }
            if (!ok) {
                return problem(pid(p.id) + " sliver differs");
            }
        }
    }
    // PL3
    const std::int64_t bound = 2 * in.tuning.r_max[3] + 256;
    std::vector<std::vector<PlanVec>> decoded(parts.size());
    {
        std::int64_t prev_plan = 0, prev_seq = 0, link_plan = 0;
        for (std::size_t i = 0; i < parts.size(); ++i) {
            const db::PlanPartRow& r = parts[i];
            const bool order = r.plan >= 1 && r.plan <= static_cast<std::int64_t>(plans.size()) &&
                               (r.plan == prev_plan ? r.seq == prev_seq + 1 : (r.plan > prev_plan && r.seq == 1));
            const bool kind_ok = r.kind >= 1 && r.kind <= PART_TOWER &&
                                 plan_use_valid(static_cast<int>(r.kind), static_cast<int>(r.use)) &&
                                 (r.kind != PART_LOT_ROW || r.use <= in.tuning.lot_run_max);
            const bool width_ok = ((r.kind >= PART_WALL && r.kind <= PART_BRIDGE) || r.kind == PART_TUNNEL ||
                                   r.kind == PART_TRUNK)
                                      ? r.width >= 1
                                      : (r.width == 0 || (r.kind == PART_LOT_ROW && r.width == 1));  // r4: a shop row
            std::optional<std::vector<PlanVec>> pts = decode_plan_points(r.points);
            bool pts_ok = pts.has_value();
            if (pts_ok) {
                const std::size_t n = pts->size();
                switch (r.kind) {
                    case PART_FOOTPRINT:
                    case PART_SURFACE: pts_ok = n == 16U; break;
                    case PART_PLOT:
                    case PART_LOT_ROW:
                    case PART_TOWER: pts_ok = n == 4U; break;
                    case PART_TRUNK: pts_ok = n >= 1U; break;
                    case PART_TERRACE: {  // P6-08c 14: at least three distinct points
                        std::vector<PlanVec> d;
                        for (const PlanVec v : *pts) {
                            if (std::find(d.begin(), d.end(), v) == d.end()) {
                                d.push_back(v);
                            }
                        }
                        pts_ok = d.size() >= 3U;
                        break;
                    }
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
            // P6-08c r5: a link has two points, the last (0, 0); at most one per plan, none with sliver 0 or 5
            if (pts_ok && r.kind == PART_STREET && r.use == STREET_LINK) {
                const std::int64_t sl = order ? plans[static_cast<std::size_t>(r.plan - 1)].sliver : 0;
                pts_ok = pts->size() == 2U && pts->back() == PlanVec{} && sl >= SLIVER_MOVED &&
                         sl <= SLIVER_FORCED && link_plan != r.plan;
                link_plan = r.plan;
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
        // The number of parts of each plan (PL3 has checked the order).
        std::vector<std::int64_t> count(plans.size() + 1, 0);
        for (const db::PlanPartRow& r : parts) {
            ++count[static_cast<std::size_t>(r.plan)];
        }
        // P6-08b: the part of seq `ref` in the plan of parts[i], nullptr when none; P6-08c (audit A3):
        // ref is tested against 1..(parts of the plan) before any index is formed.
        const auto in_plan = [&parts, &count](std::size_t i, std::int64_t ref) -> const db::PlanPartRow* {
            const db::PlanPartRow& r = parts[i];
            if (ref < 1 || ref > count[static_cast<std::size_t>(r.plan)]) {
                return nullptr;
            }
            const std::size_t first = i - static_cast<std::size_t>(r.seq - 1);
            return &parts[first + static_cast<std::size_t>(ref - 1)];
        };
        const auto site_here = [&in, &plans](std::int64_t id, std::int64_t kind, std::int64_t plan) {
            const db::SiteRow* s = find_id(in.sites, id);
            return s != nullptr && s->kind == kind && s->settlement == plans[static_cast<std::size_t>(plan - 1)].owner_id;
        };
        const auto chapter_here = [&in, &plans](std::int64_t faction, std::int64_t plan) {
            const std::int64_t u = plans[static_cast<std::size_t>(plan - 1)].owner_id;
            return has_id(in.factions, faction) &&
                   std::any_of(in.relations.begin(), in.relations.end(), [faction, u](const db::RelationRow& x) {
                       return x.kind == "chapter" && x.a_type == 7 && x.a_id == faction && x.b_type == 4 && x.b_id == u;
                   });
        };
        const auto great_of = [&in, &plans](std::int64_t plan) -> std::int64_t {
            const std::int64_t kit = plans[static_cast<std::size_t>(plan - 1)].kit;
            for (const PlanKit& k : in.kits) {
                if (k.race == kit) {
                    return k.great;
                }
            }
            return 0;
        };
        // r4: the settlement kind of each plan at its year (as the pre-pass reads it), for the bound of use 32;
        // and the refs of use 32 seen so far in the current plan.
        const auto kind_of = [&in, &stood](std::int64_t plan) -> std::int64_t {
            const db::SettlementRow& s = *stood[static_cast<std::size_t>(plan - 1)];
            if (!s.ruined_year) {
                return s.kind;
            }
            const auto lo = std::lower_bound(in.census.begin(), in.census.end(), std::make_pair(s.id, *s.ruined_year),
                                             [](const db::SettlementCensusRow& c, std::pair<std::int64_t, std::int64_t> k) {
                                                 return std::make_pair(c.settlement, c.year) < k;
                                             });
            return lo != in.census.begin() && std::prev(lo)->settlement == s.id ? std::prev(lo)->kind : s.kind;
        };
        std::int64_t halls_plan = 0;
        std::vector<std::int64_t> halls_seen;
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
                    } else if (r.use == STREET_LINK) {  // r5: 0, or a road or harbour of the plan's settlement
                        const std::int64_t u = plans[static_cast<std::size_t>(r.plan - 1)].owner_id;
                        const db::SiteRow* s = find_id(in.sites, r.ref);
                        ok = r.ref == 0 ||
                             std::any_of(in.roads.begin(), in.roads.end(),
                                         [&r, u](const PlanRoad& x) {
                                             return x.id == r.ref && (x.from_settlement == u || x.to_settlement == u);
                                         }) ||
                             (s != nullptr && s->kind == 10 && s->settlement == u);
                    } else if (r.use == STREET_ACCESS) {
                        const db::PlanPartRow* p = in_plan(i, r.ref);
                        ok = p != nullptr && p->kind == PART_PLOT;
                    } else {
                        ok = r.ref == 0;
                    }
                    break;
                case PART_BRIDGE: {
                    const db::PlanPartRow* p = r.ref < r.seq ? in_plan(i, r.ref) : nullptr;
                    ok = p != nullptr && p->kind == PART_STREET && p->use == r.use;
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
                        case PLOT_SHRINE: ok = site_here(r.ref, 5, r.plan); break;
                        case PLOT_SANCTUM: ok = site_here(r.ref, 7, r.plan); break;
                        case PLOT_HARBOUR: ok = site_here(r.ref, 10, r.plan); break;
                        case PLOT_MINE: ok = site_here(r.ref, 3, r.plan); break;
                        case PLOT_OLD_SEAT: ok = has_id(in.civilizations, r.ref); break;
                        case PLOT_CHAPTER: ok = chapter_here(r.ref, r.plan); break;
                        case PLOT_GREAT:
                        case PLOT_GOV: {  // r4: 31 also names the founder kit's great code
                            const std::int64_t g = great_of(r.plan);
                            ok = g >= 1 && r.ref == g;
                            break;
                        }
                        case PLOT_GUILD_HALL: {  // r4: 1..guild_halls_max_<kind>, each once per plan
                            const std::int64_t kd = kind_of(r.plan);
                            const std::int64_t top =
                                kd >= 1 && kd <= PLAN_KINDS ? in.tuning.guild_halls_max[static_cast<std::size_t>(kd - 1)] : 0;
                            if (r.plan != halls_plan) {
                                halls_plan = r.plan;
                                halls_seen.clear();
                            }
                            ok = r.ref >= 1 && r.ref <= top &&
                                 std::find(halls_seen.begin(), halls_seen.end(), r.ref) == halls_seen.end();
                            halls_seen.push_back(r.ref);
                            break;
                        }
                        default: {
                            const db::DerivedSiteRow* d = find_id(in.derived_sites, r.ref);
                            ok = d != nullptr && d->kind == 13;
                            break;
                        }
                    }
                    break;
                case PART_QUAY: ok = site_of_kind(r.ref, 10); break;
                case PART_TUNNEL: {
                    if (r.use == TUNNEL_GALLERY) {
                        ok = r.ref == 0;
                        break;
                    }
                    const db::PlanPartRow* p = in_plan(i, r.ref);
                    ok = p != nullptr && p->kind == PART_PLOT;
                    break;
                }
                case PART_LOT_ROW: {
                    const db::PlanPartRow* p = in_plan(i, r.ref);
                    ok = p != nullptr &&
                         ((p->kind == PART_STREET &&
                           (p->use == STREET_MAIN || p->use == STREET_RING || p->use == STREET_GRID ||
                            p->use == STREET_LANE || p->use == STREET_ARC)) ||
                          (p->kind == PART_TUNNEL && p->use == TUNNEL_GALLERY));
                    break;
                }
                case PART_TOWER: {
                    const db::PlanPartRow* p = in_plan(i, r.ref);
                    ok = p != nullptr && p->kind == (r.use == TOWER_WALL ? PART_WALL : PART_GATE);
                    break;
                }
                case PART_TERRACE: ok = r.ref != 0; break;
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
    {
        const std::vector<db::PlanKitRow> expect = plan_kit_rows(in.kits, in.races);
        if (expect.size() != kits.size()) {
            return problem("kit " + db::format_i64(kits.empty() ? 0 : kits.back().race) + " differs");
        }
    }
    // PL6: every counter key present and valid; plans.empty equals the plans with no part (integration,
    // as the reference's C-5).
    if (w.meta.counters_bad) {
        return problem("meta differs");
    }
    {
        std::vector<std::uint8_t> has_part(plans.size() + 1, 0);
        for (const db::PlanPartRow& r : parts) {
            if (r.plan >= 1 && r.plan <= static_cast<std::int64_t>(plans.size())) {
                has_part[static_cast<std::size_t>(r.plan)] = 1;
            }
        }
        const auto empty = std::count_if(plans.begin(), plans.end(), [&has_part](const db::SitePlanRow& p) {
            return has_part[static_cast<std::size_t>(p.id)] == 0U;
        });
        if (static_cast<std::int64_t>(empty) != w.meta.counters.empty) {
            return problem("meta differs");
        }
    }
    // PL6 (P6-08c r4): plans.gate_only equals the number of plans of form 2.
    {
        const auto mountains = std::count_if(plans.begin(), plans.end(),
                                             [](const db::SitePlanRow& p) { return p.form == FORM_MOUNTAIN; });
        if (static_cast<std::int64_t>(mountains) != w.meta.counters.gate_only) {
            return problem("meta differs");
        }
    }
    // PL6 (P6-08c r5): each sliver counter equals the number of plans with its value.
    for (std::int64_t v = SLIVER_MOVED; v <= SLIVER_FAILED; ++v) {
        const auto n = std::count_if(plans.begin(), plans.end(), [v](const db::SitePlanRow& p) { return p.sliver == v; });
        if (static_cast<std::int64_t>(n) != w.meta.counters.sliver[static_cast<std::size_t>(v - 1)]) {
            return problem("meta differs");
        }
    }
    // P6-08c 17 (L-B14): PL7 runs only when asked (PlanIndex::verify)
    if (!w.recompute) {
        return std::nullopt;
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
