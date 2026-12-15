// P6-04 6: the taken and near masks, the anchors of 6.3 and the search of 6.2.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "derive/sites_internal.hpp"
#include "worldgen/core/checked.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/core/streams.hpp"
#include "worldgen/derive/routes.hpp"
#include "worldgen/derive/sites.hpp"
#include "worldgen/history/draw.hpp"
#include "worldgen/stages/elevation.hpp"

namespace worldgen::derive {

using sites_detail::Battle;
using sites_detail::Facts;
using sites_detail::fail;
using sites_detail::num;

namespace {

std::size_t cell_count(const SitesInput& in) {
    return static_cast<std::size_t>(in.n) * static_cast<std::size_t>(in.n);
}

void require_layers(const SitesInput& in) {
    const std::size_t cells = cell_count(in);
    if (in.n < 1 || in.water.size() != cells || in.walk_area.size() != cells || in.region.size() != cells ||
        in.elevation.size() != cells) {
        fail("the layers water, walk_area, region and elevation are not " + num(in.n) + " squared");
    }
}

std::int64_t cell_of(const SitesInput& in, std::int64_t x, std::int64_t y) {
    if (x < 0 || y < 0 || x >= in.n || y >= in.n) {
        fail("a cell (" + num(x) + ", " + num(y) + ") outside the map");
    }
    return y * in.n + x;
}

// The pass path of P1-01 9.1: u32 little-endian cell indices.
std::vector<std::int64_t> pass_path(const db::PassRow& p) {
    std::vector<std::int64_t> out;
    for (std::size_t k = 0; k + 3U < p.path.size(); k += 4U) {
        const std::uint32_t v = std::uint32_t{p.path[k]} | (std::uint32_t{p.path[k + 1U]} << 8U) |
                                (std::uint32_t{p.path[k + 2U]} << 16U) | (std::uint32_t{p.path[k + 3U]} << 24U);
        out.push_back(static_cast<std::int64_t>(v));
    }
    return out;
}

const db::PassRow* pass_row(const SitesInput& in, std::int64_t id) {
    for (const db::PassRow& p : in.passes) {
        if (p.id == id) {
            return &p;
        }
    }
    return nullptr;
}

std::int64_t region_at(const SitesInput& in, std::int64_t c) {
    return in.region[static_cast<std::size_t>(c)];
}

// 6.3 (S-R4): the oldest settlement of R standing in Y, else R's seed cell.
Anchor default_anchor(const Facts& facts, std::int64_t region, std::int64_t year) {
    Anchor a;
    a.region = region;
    for (const db::SettlementRow* s : facts.region_settlements(region)) {
        if (s->founded_year <= year && (!s->ruined_year || year < *s->ruined_year)) {
            a.x = s->x;
            a.y = s->y;
            a.how = 5;
            return a;
        }
    }
    const db::RegionRow* r = facts.region_row(region);
    if (r == nullptr) {
        fail("region " + num(region) + " does not exist");
    }
    a.x = r->seed_x;
    a.y = r->seed_y;
    a.how = 6;
    return a;
}

Anchor anchor_of_battle(const Facts& facts, const SitesTuning& t, const Battle& b) {
    const SitesInput& in = facts.in;
    const std::int64_t r = b.region;
    Anchor a;
    if (b.pass > 0) {
        const db::PassRow* p = pass_row(in, b.pass);
        bool found = false;
        if (p != nullptr) {
            if (region_at(in, cell_of(in, p->col_x, p->col_y)) == r) {
                a.x = p->col_x;
                a.y = p->col_y;
                a.how = 1;
                found = true;
            } else {
                for (const std::int64_t c : pass_path(*p)) {
                    if (c >= 0 && static_cast<std::size_t>(c) < cell_count(in) && region_at(in, c) == r) {
                        a.x = c % in.n;
                        a.y = c / in.n;
                        a.how = 2;
                        found = true;
                        break;
                    }
                }
            }
        }
        if (!found) {
            a = default_anchor(facts, r, b.year);
        }
        a.region = r;
        a.rmin = 0;
        a.rmax = t.pass_field_cells;
        a.walk = false;
        a.factor = 0;
        return a;
    }
    if (b.gate >= 1) {
        bool found = false;
        const std::int64_t k_road = facts.kind_id("road_built");
        for (const std::int64_t c : facts.causes(b.id)) {
            const db::EventRow* ce = facts.event(c);
            if (ce == nullptr || ce->kind != k_road) {
                continue;
            }
            // The smallest cause of kind 142 decides; a missing row or cell
            // falls back to the default anchor.
            for (const db::RoadTableRow& road : in.roads) {
                if (road.built_event != c) {
                    continue;
                }
                const db::Result<std::vector<std::int32_t>> chain = decode_points(road.points, in.n);
                if (!chain.ok()) {
                    fail("road r" + num(road.id) + " has points that cannot be decoded");
                }
                const std::vector<std::int32_t>& cells = chain.value();
                std::size_t pick = cells.size();
                for (std::size_t i = 1; i < cells.size(); ++i) {
                    if (region_at(in, cells[i]) == r && region_at(in, cells[i - 1U]) != r) {
                        pick = i;
                        break;
                    }
                }
                if (pick == cells.size()) {
                    for (std::size_t i = 0; i < cells.size(); ++i) {
                        if (region_at(in, cells[i]) == r) {
                            pick = i;
                            break;
                        }
                    }
                }
                if (pick < cells.size()) {
                    a.x = cells[pick] % in.n;
                    a.y = cells[pick] / in.n;
                    a.how = 3;
                    found = true;
                }
                break;
            }
            break;
        }
        if (!found) {
            a = default_anchor(facts, r, b.year);
        }
        a.region = r;
        a.rmin = 0;
        a.rmax = t.field_max_cells;
        a.walk = true;
        a.factor = 1;
        a.road_year = b.year;
        return a;
    }
    a = default_anchor(facts, r, b.year);
    if (b.landing == 1) {
        a.beach = true;
        a.how = 4;
    }
    a.rmin = t.field_min_cells;
    a.rmax = t.field_max_cells;
    a.walk = true;
    a.factor = 1;
    a.road_year = b.year;
    return a;
}

// beside(c, Y) of 6.3, over the road rows of kinds 1 and 2.
class RoadCells {
public:
    explicit RoadCells(const SitesInput& in) : in_(in) {
        for (std::size_t k = 0; k < in.roads.size(); ++k) {
            const db::RoadTableRow& r = in.roads[k];
            if (r.kind != ROAD_KIND_ROAD && r.kind != ROAD_KIND_PASS_ROAD) {
                continue;
            }
            const db::Result<std::vector<std::int32_t>> cells = decode_points(r.points, in.n);
            if (!cells.ok()) {
                fail("road r" + num(r.id) + " has points that cannot be decoded");
            }
            for (const std::int32_t c : cells.value()) {
                by_cell_.emplace_back(c, k);
            }
        }
        std::stable_sort(by_cell_.begin(), by_cell_.end());
        by_cell_.erase(std::unique(by_cell_.begin(), by_cell_.end()), by_cell_.end());
    }

    [[nodiscard]] bool beside(std::int64_t x, std::int64_t y, std::int64_t year) const {
        if (by_cell_.empty()) {
            return false;
        }
        for (std::int64_t ny = y - 1; ny <= y + 1; ++ny) {
            for (std::int64_t nx = x - 1; nx <= x + 1; ++nx) {
                if (nx < 0 || ny < 0 || nx >= in_.n || ny >= in_.n) {
                    continue;
                }
                const std::int32_t c = static_cast<std::int32_t>(ny * in_.n + nx);
                auto it = std::lower_bound(by_cell_.begin(), by_cell_.end(), std::make_pair(c, std::size_t{0}));
                for (; it != by_cell_.end() && it->first == c; ++it) {
                    const db::RoadTableRow& r = in_.roads[it->second];
                    if (r.built_year <= year && (!r.ended_year || year < *r.ended_year)) {
                        return true;
                    }
                }
            }
        }
        return false;
    }

private:
    const SitesInput& in_;
    std::vector<std::pair<std::int32_t, std::size_t>> by_cell_;
};

std::int64_t height_at(const SitesInput& in, std::int64_t c) {
    return height_mm(static_cast<std::int32_t>(in.elevation[static_cast<std::size_t>(c)]));
}

bool beach(const SitesInput& in, std::int64_t x, std::int64_t y) {
    for (std::int64_t ny = y - 1; ny <= y + 1; ++ny) {
        for (std::int64_t nx = x - 1; nx <= x + 1; ++nx) {
            if ((nx != x || ny != y) && nx >= 0 && ny >= 0 && nx < in.n && ny < in.n &&
                in.water[static_cast<std::size_t>(ny * in.n + nx)] == 3) {
                return true;
            }
        }
    }
    return false;
}

Placement search(const SitesInput& in, const SitesTuning& t, const PlaceMask& mask, std::int64_t kind,
                 std::int64_t key, const Anchor& a, const RoadCells& roads) {
    const std::int64_t n = in.n;
    const std::uint64_t place_key = stream_key(in.seed, streams::derive_sites_place);
    const std::int64_t h_anchor = height_at(in, cell_of(in, a.x, a.y));
    const auto factor = [&](std::int64_t x, std::int64_t y, std::int64_t c) -> std::int64_t {
        if (a.factor == 1) {
            return roads.beside(x, y, a.road_year) ? t.road_permille : 1000;
        }
        if (a.factor == 2) {
            return height_at(in, c) >= h_anchor ? 2000 : 1000;
        }
        return 1000;
    };
    const auto free_cell = [&](std::int64_t c) {
        const std::size_t i = static_cast<std::size_t>(c);
        return region_at(in, c) == a.region && in.water[i] == 0 && mask.taken[i] == 0U && mask.near[i] == 0U;
    };
    // Levels 0 and 1: a keyed weighted draw over the ring.
    for (int level = 0; level <= 1; ++level) {
        const std::int64_t rmin = level == 0 ? a.rmin : 0;
        const std::int64_t rmax = level == 0 ? a.rmax : checked_mul(a.rmax, t.fallback_factor);
        const std::int64_t w_top = 5 * rmax + 1;
        std::vector<std::int64_t> cells;
        std::vector<std::int64_t> weights;
        for (std::int64_t y = std::max<std::int64_t>(0, a.y - rmax); y <= std::min<std::int64_t>(n - 1, a.y + rmax);
             ++y) {
            for (std::int64_t x = std::max<std::int64_t>(0, a.x - rmax); x <= std::min<std::int64_t>(n - 1, a.x + rmax);
                 ++x) {
                const std::int64_t c = y * n + x;
                const std::int64_t d = octile5(x - a.x, y - a.y);
                if (d < 5 * rmin || d > 5 * rmax || !free_cell(c)) {
                    continue;
                }
                if (level == 0) {
                    if (a.walk && in.walk_area[static_cast<std::size_t>(c)] <= 0) {
                        continue;
                    }
                    if (a.beach && !beach(in, x, y)) {
                        continue;
                    }
                }
                cells.push_back(c);
                weights.push_back(checked_mul(w_top - d, factor(x, y, c)));
            }
        }
        if (!cells.empty()) {
            const std::uint64_t u = history::draw(place_key, static_cast<std::uint64_t>(kind), encode_i64(key), 0,
                                                  static_cast<std::uint64_t>(level));
            const std::int64_t c = cells[history::weighted(u, weights)];
            return Placement{c % n, c / n, level};
        }
    }
    // Levels 2 and 3: the smallest (D, index) in the region's bounds.
    const db::RegionRow* r = sites_detail::by_id(in.regions, a.region);
    if (r == nullptr) {
        fail("region " + num(a.region) + " does not exist");
    }
    for (int level = 2; level <= 3; ++level) {
        std::int64_t best = -1, best_d = 0;
        for (std::int64_t y = std::max<std::int64_t>(0, r->y_min); y <= std::min<std::int64_t>(n - 1, r->y_max); ++y) {
            for (std::int64_t x = std::max<std::int64_t>(0, r->x_min); x <= std::min<std::int64_t>(n - 1, r->x_max);
                 ++x) {
                const std::int64_t c = y * n + x;
                const std::size_t i = static_cast<std::size_t>(c);
                const bool ok = level == 2 ? free_cell(c) : region_at(in, c) == a.region && in.water[i] == 0;
                if (!ok) {
                    continue;
                }
                const std::int64_t d = octile5(x - a.x, y - a.y);
                if (best < 0 || d < best_d) {  // ascending index: ties keep the smaller index
                    best = c;
                    best_d = d;
                }
            }
        }
        if (best >= 0) {
            return Placement{best % n, best / n, level};
        }
    }
    fail("region " + num(a.region) + " has no dry cell");
}

}  // namespace

PlaceMask initial_place_mask(const SitesInput& in, const SitesTuning& t) {
    require_layers(in);
    PlaceMask m;
    m.taken.assign(cell_count(in), 0U);
    m.near.assign(cell_count(in), 0U);
    for (const db::SiteRow& s : in.sites) {
        m.taken[static_cast<std::size_t>(cell_of(in, s.x, s.y))] = 1U;
    }
    const std::int64_t g = t.settlement_gap_cells - 1;
    for (const db::SettlementRow& s : in.settlements) {
        m.taken[static_cast<std::size_t>(cell_of(in, s.x, s.y))] = 1U;
        if (g < 0) {
            continue;
        }
        for (std::int64_t y = std::max<std::int64_t>(0, s.y - g); y <= std::min<std::int64_t>(in.n - 1, s.y + g); ++y) {
            for (std::int64_t x = std::max<std::int64_t>(0, s.x - g); x <= std::min<std::int64_t>(in.n - 1, s.x + g);
                 ++x) {
                m.near[static_cast<std::size_t>(y * in.n + x)] = 1U;
            }
        }
    }
    return m;
}

Anchor battle_anchor(const SitesInput& input, const SitesTuning& t, std::int64_t battle) {
    require_layers(input);
    const Facts facts(input);
    const Battle* b = facts.battle(battle);
    if (b == nullptr) {
        fail("event e" + num(battle) + " is not a battle");
    }
    return anchor_of_battle(facts, t, *b);
}

namespace sites_detail {

Anchor anchor_for(const Facts& facts, const SitesTuning& t, const SiteIntent& i,
                  std::span<const db::DerivedSiteRow> placed) {
    const SitesInput& in = facts.in;
    if (i.kind == SITE_KIND_BATTLEFIELD) {
        const Battle* b = facts.battle(i.origin_event);
        if (b == nullptr) {
            fail("event e" + num(i.origin_event) + " is not a battle");
        }
        return anchor_of_battle(facts, t, *b);
    }
    Anchor a;
    a.region = i.region;
    a.walk = true;
    if (i.kind == SITE_KIND_BARROW) {
        const db::DerivedSiteRow* field = nullptr;
        for (std::size_t k = placed.size(); k > 0; --k) {  // the battlefield is the row just before
            const db::DerivedSiteRow& d = placed[k - 1U];
            if (d.kind == SITE_KIND_BATTLEFIELD && d.origin_event == i.origin_event) {
                field = &d;
                break;
            }
        }
        if (field == nullptr) {
            fail("the barrow of battle e" + num(i.origin_event) + " has no battlefield");
        }
        a.x = field->x;
        a.y = field->y;
        a.rmin = 1;
        a.rmax = t.barrow_max_cells;
        a.factor = 2;
        a.how = 7;
        return a;
    }
    const db::FigureRow* f = facts.figure(i.key);
    if (f == nullptr) {
        fail("figure f" + num(i.key) + " does not exist");
    }
    if (i.kind == SITE_KIND_TOMB) {
        a.factor = 1;
        a.road_year = f->died.value_or(0);
        if (f->role == 1) {
            const db::SettlementRow* s = facts.settlement(f->death_settlement);
            a.x = s->x;
            a.y = s->y;
            a.rmin = t.tomb_min_cells;
            a.rmax = t.tomb_max_cells;
            a.how = 8;
        } else {
            const db::SiteRow* tower = facts.site(facts.tower_of(*f));
            a.x = tower->x;
            a.y = tower->y;
            a.rmin = 1;
            a.rmax = t.caster_tomb_max_cells;
            a.how = 9;
        }
        return a;
    }
    // Kind 14, the grave (6.3).
    a.rmin = 1;
    a.rmax = t.grave_max_cells;
    a.factor = 0;
    if (f->status == 5) {
        const db::EventRow* death = facts.event(f->death_event);
        const db::MonsterRow* m = death != nullptr ? facts.monster(facts.role_first(*death, "monster")) : nullptr;
        const db::SiteRow* lair = m != nullptr ? facts.site(m->lair_site) : nullptr;
        if (lair != nullptr && lair->region == f->death_region) {
            a.region = lair->region;
            a.x = lair->x;
            a.y = lair->y;
            a.how = 10;
            return a;
        }
    }
    const db::ArtifactHoldingRow* h = facts.burial_holding(i.origin_event);
    if (h != nullptr) {
        a.region = h->region;
        a.x = h->x;
        a.y = h->y;
        a.how = 11;
        return a;
    }
    // Reading (impl notes): a 116 with no state-5 holding falls back to the
    // 116's region and that region's seed cell.
    const db::EventRow* e = facts.event(i.origin_event);
    const std::int64_t region = f->death_region != 0 ? f->death_region : (e != nullptr ? e->region : 0);
    const db::RegionRow* r = facts.region_row(region);
    if (r == nullptr) {
        fail("the grave of figure f" + num(f->id) + " has no region");
    }
    a.region = region;
    a.x = r->seed_x;
    a.y = r->seed_y;
    a.how = 6;
    (void)in;
    return a;
}

Placed place_all(const Facts& facts, const SitesTuning& t, std::span<const SiteIntent> intents) {
    const SitesInput& in = facts.in;
    PlaceMask mask = initial_place_mask(in, t);
    const RoadCells roads(in);
    Placed out;
    std::map<std::int64_t, std::size_t> grounds;  // 6.5: settlement -> row of its first ruler's tomb
    for (const SiteIntent& i : intents) {
        db::DerivedSiteRow row{i.id, i.kind, i.region, 0, 0, i.settlement, i.founder_civ, i.origin_year,
                               i.origin_event};
        const db::FigureRow* ruler = i.kind == SITE_KIND_TOMB ? facts.figure(i.key) : nullptr;
        const bool ruler_tomb = ruler != nullptr && ruler->role == 1;
        const auto ground = ruler_tomb ? grounds.find(i.settlement) : grounds.end();
        if (ground != grounds.end()) {
            // 6.5 (r3, L-S9): a later tomb of a burial ground takes the first
            // tomb's cell and region: no search, no draw, taken unchanged.
            const db::DerivedSiteRow& first = out.rows[ground->second];
            row.region = first.region;
            row.x = first.x;
            row.y = first.y;
            out.levels.push_back(-1);
            out.anchors.push_back(0);
            out.rows.push_back(row);
            continue;
        }
        if (i.kind == SITE_KIND_RUIN) {
            const db::SettlementRow* s = facts.settlement(i.key);
            if (s == nullptr) {
                fail("settlement t" + num(i.key) + " does not exist");
            }
            row.x = s->x;
            row.y = s->y;
            out.levels.push_back(-1);
            out.anchors.push_back(0);
        } else {
            const Anchor a = anchor_for(facts, t, i, out.rows);
            row.region = a.region;
            // 11, stream 163: the draw key is the battle id for kinds 11 and 12
            // (the intent's key is 0 there, 5.2) and the figure id for 13 and 14.
            const bool battle = i.kind == SITE_KIND_BATTLEFIELD || i.kind == SITE_KIND_BARROW;
            const Placement p = search(in, t, mask, i.kind, battle ? i.origin_event : i.key, a, roads);
            row.x = p.x;
            row.y = p.y;
            out.levels.push_back(p.level);
            out.anchors.push_back(a.how);
            if (p.level > 0) {
                ++out.fallbacks;
            }
        }
        mask.taken[static_cast<std::size_t>(cell_of(in, row.x, row.y))] = 1U;
        if (ruler_tomb) {
            grounds.emplace(i.settlement, out.rows.size());
        }
        out.rows.push_back(row);
    }
    return out;
}

// P6-04a 5.2: the dens, in plan.dens order, on P6-04's final taken mask.
Placed place_dens(const Facts& facts, const SitesTuning& t, const PrizesTuning& pt,
                  std::span<const db::DerivedSiteRow> derived, const PrizePlan& plan, std::int64_t first_id) {
    const SitesInput& in = facts.in;
    PlaceMask mask = initial_place_mask(in, t);
    for (const db::DerivedSiteRow& d : derived) {
        mask.taken[static_cast<std::size_t>(cell_of(in, d.x, d.y))] = 1U;
    }
    const RoadCells roads(in);
    Placed out;
    for (std::size_t k = 0; k < plan.dens.size(); ++k) {
        const DenGroup& g = plan.groups[plan.dens[k]];
        db::DerivedSiteRow row{first_id + static_cast<std::int64_t>(k), SITE_KIND_DEN, g.region, 0, 0, 0, 0,
                               g.origin_year, g.origin_event};
        const std::int64_t c = cell_of(in, g.x, g.y);
        const std::size_t i = static_cast<std::size_t>(c);
        if (in.water[i] == 0 && region_at(in, c) == g.region && mask.taken[i] == 0U && mask.near[i] == 0U) {
            row.x = g.x;
            row.y = g.y;
            out.levels.push_back(0);
        } else {
            Anchor a;
            a.region = g.region;
            a.x = g.x;
            a.y = g.y;
            a.rmin = 0;
            a.rmax = pt.den_max_cells;
            a.walk = false;
            a.factor = 0;
            a.how = 11;
            const Placement p = search(in, t, mask, SITE_KIND_DEN, g.key, a, roads);
            row.x = p.x;
            row.y = p.y;
            out.levels.push_back(p.level);
            if (p.level > 0) {
                ++out.fallbacks;
            }
        }
        out.anchors.push_back(11);
        mask.taken[static_cast<std::size_t>(cell_of(in, row.x, row.y))] = 1U;
        out.rows.push_back(row);
    }
    return out;
}

}  // namespace sites_detail

Anchor site_anchor(const SitesInput& input, const SitesTuning& t, const SiteIntent& intent,
                   std::span<const db::DerivedSiteRow> placed) {
    require_layers(input);
    const Facts facts(input);
    return sites_detail::anchor_for(facts, t, intent, placed);
}

Placement place_site(const SitesInput& input, const SitesTuning& t, const PlaceMask& mask, std::int64_t kind,
                     std::int64_t key, const Anchor& anchor) {
    require_layers(input);
    if (mask.taken.size() != cell_count(input) || mask.near.size() != cell_count(input)) {
        fail("the place mask is not " + num(input.n) + " squared");
    }
    const RoadCells roads(input);
    return search(input, t, mask, kind, key, anchor, roads);
}

}  // namespace worldgen::derive
