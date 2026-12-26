// P6-08a 15.2: the reader checks CP0 to CP10 of the tables creature_kind,
// creature_rule and creature_place.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "derive/creatures_internal.hpp"
#include "derive/marks_internal.hpp"
#include "derive/moods_internal.hpp"
#include "worldgen/derive/creatures.hpp"
#include "worldgen/derive/sites.hpp"

namespace worldgen::derive {

namespace {

using moods_detail::num;

bool in_range(std::int64_t v, std::int64_t lo, std::int64_t hi) {
    return v >= lo && v <= hi;
}

bool mask_ok(std::int64_t m, std::int64_t top_bit) {
    if (m < 0 || (m & 1) != 0) {
        return false;
    }
    return top_bit >= 62 || (m >> (top_bit + 1)) == 0;
}

bool rule_values_ok(const db::CreatureRuleTableRow& r) {
    return in_range(r.anchor, 1, ANCHOR_COUNT) && in_range(r.weight, 1, 1000) && mask_ok(r.biomes, 62) &&
           in_range(r.height_min, -1000, 5000) && in_range(r.height_max, -1000, 5000) && mask_ok(r.rock, 6) &&
           in_range(r.timber_min, 0, 255) && in_range(r.water, 0, 5) && in_range(r.mood, 0, 5) &&
           in_range(r.focus, 0, 3) && in_range(r.camp, 0, 4) && in_range(r.profane, 0, 2) && mask_ok(r.prize, 11) &&
           in_range(r.strength_min, 0, 1000000000) && in_range(r.min_cells, 1, 16384) &&
           mask_ok(r.sources, MOOD_SOURCE_COUNT) && (r.sources == 0 || r.anchor == ANCHOR_HEART);
}

bool same_filters(const db::CreatureRuleTableRow& a, const db::CreatureRuleTableRow& b) {
    return a.anchor == b.anchor && a.biomes == b.biomes && a.height_min == b.height_min &&
           a.height_max == b.height_max && a.rock == b.rock && a.timber_min == b.timber_min && a.water == b.water &&
           a.mood == b.mood && a.focus == b.focus && a.camp == b.camp && a.profane == b.profane &&
           a.prize == b.prize && a.strength_min == b.strength_min && a.min_cells == b.min_cells &&
           a.sources == b.sources;
}

// [r2] 6.3a: a heart row (a point row holding at E, not of C6, C7, N2, N5).
bool heart_row(const db::LandMoodTableRow& m, std::int64_t end_year) {
    return m.radius >= 1 && land_mood_holds(m, end_year) && m.source != MOOD_SRC_RELIC_REST &&
           m.source != MOOD_SRC_RESTLESS && m.source != MOOD_SRC_FAE_TOWN && m.source != MOOD_SRC_FAIR_RELIC;
}

const db::CreatureRuleTableRow* rule_of(std::span<const db::CreatureRuleTableRow> rules, std::int64_t kind,
                                        std::int64_t seq) {
    const auto it = std::lower_bound(rules.begin(), rules.end(), std::make_pair(kind, seq),
                                     [](const db::CreatureRuleTableRow& r, const std::pair<std::int64_t, std::int64_t>& k) {
                                         return std::make_pair(r.kind, r.seq) < k;
                                     });
    return it != rules.end() && it->kind == kind && it->seq == seq ? &*it : nullptr;
}

// CP4: the site of a site anchor is of the anchor's kind.
bool site_kind_fits(std::int64_t anchor, const moods_detail::SiteView& s, const db::DungeonTableRow* d) {
    switch (anchor) {
        case ANCHOR_BATTLEFIELD: return s.derived && s.kind == SITE_KIND_BATTLEFIELD;
        case ANCHOR_BARROW: return s.derived && s.kind == SITE_KIND_BARROW;
        case ANCHOR_TOMB: return s.derived && s.kind == SITE_KIND_TOMB;
        case ANCHOR_FORTRESS: return d != nullptr && d->origin == ORIGIN_FALLEN_FORTRESS;
        case ANCHOR_MINE: return d != nullptr && d->origin == ORIGIN_MINE;
        case ANCHOR_LAIR: return !s.derived && s.kind == 1 && d != nullptr && d->origin == ORIGIN_LAIR;
        case ANCHOR_DEN: return s.derived && s.kind == SITE_KIND_DEN;
        case ANCHOR_TEMPLE: return !s.derived && s.kind == 6;
        case ANCHOR_SHRINE: return !s.derived && s.kind == 5;
        case ANCHOR_SANCTUM: return !s.derived && s.kind == 7;
        case ANCHOR_TOWER: return !s.derived && s.kind == 4;
        case ANCHOR_RELIC: return d != nullptr;
        default: return false;
    }
}

}  // namespace

std::optional<std::string> creature_tables_problem(std::span<const db::CreatureKindTableRow> kinds,
                                                   std::span<const db::CreatureRuleTableRow> rules,
                                                   std::span<const db::CreaturePlaceTableRow> places,
                                                   const CreatureCheckWorld& w, const CreaturesInput* input) {
    const std::string P = "creature: ";
    // CP0
    if ((!kinds.empty() || !rules.empty() || !places.empty()) && (!w.creatures_ran || !w.moods_ran)) {
        return P + "rows in a world without creatures";
    }
    // CP1
    for (std::size_t i = 0; i < kinds.size(); ++i) {
        const db::CreatureKindTableRow& k = kinds[i];
        if (k.id != static_cast<std::int64_t>(i) + 1 || (i > 0 && !(kinds[i - 1].key < k.key))) {
            return P + "kind k" + num(k.id) + " is out of place";
        }
        if (!in_range(k.nature, 1, 8) || !in_range(k.temper, 1, 3) || !in_range(k.might, 1, 10000000) ||
            !in_range(k.group_min, 1, 64) || !in_range(k.group_max, 1, 64) || !in_range(k.world_max, 0, 64) ||
            k.group_min > k.group_max || k.key.empty() || k.name.empty() || k.plural.empty() || k.noun.empty() ||
            !in_range(k.quest, 0, 4) || ((k.quest != 0) != (k.temper == TEMPER_FRIENDLY))) {
            return P + "kind k" + num(k.id) + " has a bad value";
        }
    }
    // CP2
    {
        std::size_t i = 0;
        for (const db::CreatureKindTableRow& k : kinds) {
            std::int64_t seq = 0;
            const std::size_t first = i;
            while (i < rules.size() && rules[i].kind == k.id) {
                const db::CreatureRuleTableRow& r = rules[i];
                ++seq;
                bool bad = r.seq != seq || seq > 8 || !rule_values_ok(r) || creature_rule_problem(r, false).has_value();
                for (std::size_t j = first; j < i && !bad; ++j) {
                    bad = same_filters(rules[j], r);
                }
                if (bad) {
                    return P + "rule k" + num(r.kind) + "." + num(r.seq) + " has a bad value";
                }
                ++i;
            }
            if (seq == 0) {
                return P + "kind k" + num(k.id) + " has a bad value";
            }
        }
        if (i < rules.size()) {
            return P + "rule k" + num(rules[i].kind) + "." + num(rules[i].seq) + " has a bad value";
        }
    }
    const std::vector<moods_detail::SiteView> sites =
        input != nullptr ? moods_detail::site_views(input->history->sites, input->derived_sites)
                         : std::vector<moods_detail::SiteView>{};
    // CP3
    for (std::size_t i = 0; i < places.size(); ++i) {
        const db::CreaturePlaceTableRow& p = places[i];
        const db::CreatureKindTableRow* k =
            in_range(p.kind, 1, static_cast<std::int64_t>(kinds.size())) ? &kinds[static_cast<std::size_t>(p.kind - 1)] : nullptr;
        const db::CreatureRuleTableRow* r = k != nullptr ? rule_of(rules, p.kind, p.rule) : nullptr;
        if (p.id != static_cast<std::int64_t>(i) + 1 || r == nullptr || r->anchor != p.anchor ||
            !in_range(p.role, 1, 6) || !in_range(p.floor, 0, 1) || !in_range(p.count, k->group_min, k->group_max) ||
            (p.floor == 1 && p.count != k->group_min)) {
            return P + "place p" + num(p.id) + " has a bad value";
        }
    }
    if (input == nullptr) {
        return places.empty() ? std::nullopt : std::optional<std::string>(P + "place p1 has a bad place");
    }
    const CreaturesInput& in = *input;
    // CP4
    for (const db::CreaturePlaceTableRow& p : places) {
        bool bad = p.x < 0 || p.y < 0 || p.x >= w.n || p.y >= w.n;
        const std::size_t c = bad ? 0 : static_cast<std::size_t>(p.y * w.n + p.x);
        bad = bad || std::int64_t{in.region_layer[c]} != p.region;
        if (!bad && p.anchor == ANCHOR_HEART) {  // [r2]
            const db::LandMoodTableRow* m = in_range(p.ref, 1, static_cast<std::int64_t>(in.moods.size()))
                                                ? &in.moods[static_cast<std::size_t>(p.ref - 1)]
                                                : nullptr;
            bad = p.site != 0 || m == nullptr || !heart_row(*m, in.end_year) || m->x != p.x || m->y != p.y;
        } else if (!bad && (p.anchor == ANCHOR_WILD || p.anchor == ANCHOR_CROSSING)) {
            bad = p.site != 0;
            if (!bad && p.anchor == ANCHOR_CROSSING) {
                const CreatureRoad* road = nullptr;
                for (const CreatureRoad& rd : in.roads) {
                    if (rd.id == p.ref) {
                        road = &rd;
                    }
                }
                bad = road == nullptr || !road->ended_year ||
                      std::find(road->cells.begin(), road->cells.end(), static_cast<std::int32_t>(c)) == road->cells.end();
            }
        } else if (!bad) {
            const moods_detail::SiteView* s = moods_detail::site_view(sites, p.site);
            bad = s == nullptr || s->x != p.x || s->y != p.y ||
                  !site_kind_fits(p.anchor, *s, moods_detail::dungeon_of(in.dungeons, p.site));
        }
        if (bad) {
            return P + "place p" + num(p.id) + " has a bad place";
        }
    }
    // CP5
    for (std::size_t i = 0; i < places.size(); ++i) {
        const db::CreaturePlaceTableRow& p = places[i];
        std::int64_t want = ROLE_WILD;
        if (p.anchor == ANCHOR_CROSSING) {
            want = ROLE_CROSSING;
        } else if (p.anchor == ANCHOR_HEART) {
            want = ROLE_HEART;
        } else if (p.anchor != ANCHOR_WILD) {
            const db::DungeonTableRow* d = moods_detail::dungeon_of(in.dungeons, p.site);
            if (d == nullptr) {
                want = ROLE_HAUNT;
            } else if (d->inhabitant_type == 0) {
                want = ROLE_TENANT;
            } else if (d->inhabitant_type == 6 || d->inhabitant_type == 7) {
                want = ROLE_SUCCESSOR;
            } else {
                want = 0;
            }
        }
        bool bad = p.role != want ||
                   (p.role == ROLE_SUCCESSOR && kinds[static_cast<std::size_t>(p.kind - 1)].nature == NATURE_UNDEAD);
        for (std::size_t j = 0; j < i && !bad; ++j) {
            bad = (p.site != 0 && places[j].site == p.site) || (places[j].x == p.x && places[j].y == p.y);
        }
        if (bad) {
            return P + "place p" + num(p.id) + " has a bad role";
        }
    }
    // CP6: the mood row fits the rule (7.1), a wild place's event is its mood's.
    for (const db::CreaturePlaceTableRow& p : places) {
        const db::CreatureRuleTableRow& r = *rule_of(rules, p.kind, p.rule);
        if (p.anchor == ANCHOR_HEART) {  // [r2] 7.1: the heart's own row and event
            const db::LandMoodTableRow& m = in.moods[static_cast<std::size_t>(p.ref - 1)];
            if (p.mood != p.ref || p.event != m.event) {
                return P + "place p" + num(p.id) + " is not explained";
            }
            continue;
        }
        bool bad = false;
        const bool wants = (r.focus >= 1 && r.focus <= 3) || (r.mood >= 2 && r.mood <= 5);
        const db::LandMoodTableRow* m =
            in_range(p.mood, 1, static_cast<std::int64_t>(in.moods.size())) ? &in.moods[static_cast<std::size_t>(p.mood - 1)] : nullptr;
        if (wants != (p.mood != 0) || (p.mood != 0 && m == nullptr)) {
            bad = true;
        } else if (m != nullptr) {
            const auto x = static_cast<std::int32_t>(p.x), y = static_cast<std::int32_t>(p.y);
            const bool covers = r.mood == 5 && r.focus == 0
                                    ? land_mood_core_covers(*m, x, y)
                                    : land_mood_covers(*m, x, y, in.region_layer, in.biome_layer, in.woodland, w.n);
            bad = !covers || !land_mood_holds(*m, in.end_year);
        }
        if (!bad && p.anchor == ANCHOR_WILD) {
            bad = p.event != (m != nullptr ? m->event : 0);
        } else if (!bad && p.anchor == ANCHOR_CROSSING) {
            for (const CreatureRoad& rd : in.roads) {
                if (rd.id == p.ref) {
                    bad = p.event != rd.ending_event;
                }
            }
        } else if (!bad) {
            bad = marks_detail::by_id(in.history->events, p.event) == nullptr;
        }
        if (bad) {
            return P + "place p" + num(p.id) + " is not explained";
        }
    }
    if (!w.creatures_ran) {
        return std::nullopt;
    }
    // CP9 [r2]: one or two friendly creatures (before CP7, so the first error names it).
    {
        std::int64_t friendly = 0;
        for (const db::CreaturePlaceTableRow& p : places) {
            friendly += kinds[static_cast<std::size_t>(p.kind - 1)].temper == TEMPER_FRIENDLY ? 1 : 0;
        }
        if (friendly > w.meta.tuning.friendly_max ||
            (friendly < w.meta.tuning.friendly_min && w.meta.floor.friendly_short == 0)) {
            return P + num(friendly) + " friendly creatures";
        }
    }
    // CP10 [r4] L-18 (d): no two friendly places share a region (after CP9, before CP7).
    {
        std::vector<const db::CreaturePlaceTableRow*> seen;  // friendly places, ascending id
        for (const db::CreaturePlaceTableRow& p : places) {
            if (kinds[static_cast<std::size_t>(p.kind - 1)].temper != TEMPER_FRIENDLY) {
                continue;
            }
            for (const db::CreaturePlaceTableRow* q : seen) {
                if (q->region == p.region) {
                    return P + "friendly places p" + num(q->id) + " and p" + num(p.id) + " share region " +
                           num(p.region);
                }
            }
            seen.push_back(&p);
        }
    }
    // CP0 (P6-09a 14): the keys of creatures.kin are kinds of this world.
    std::string kin_problem;
    const std::optional<std::vector<CreatureKin>> kin =
        creature_kin_from(w.meta.kin, kinds, in.history->monster_kinds, kin_problem);
    if (!kin) {
        return P + "meta: " + std::string(CREATURES_META_KIN) + ": " + kin_problem;
    }
    // CP11 (P6-09a 14): no place of a kin kind in a region that holds the
    // lair_site of a living monster of its named kind. Places ascending.
    for (const db::CreaturePlaceTableRow& p : places) {
        for (const CreatureKin& pair : *kin) {
            if (p.kind != pair.creature) {
                continue;
            }
            for (const db::MonsterRow& m : in.history->monsters) {
                if (m.kind != pair.monster || (m.status != 1 && m.status != 2) || m.lair_site == 0) {
                    continue;
                }
                for (const db::SiteRow& s : in.history->sites) {
                    if (s.id == m.lair_site && s.region == p.region) {
                        return P + "place " + num(p.id) + " shares a region with its named kin";
                    }
                }
            }
        }
    }
    // CP7
    const CreaturesOutput out = derive_creatures(in, w.meta.tuning, w.meta.kin);
    for (std::size_t i = 0; i < places.size(); ++i) {
        if (i >= out.places.size() || !(out.places[i] == places[i])) {
            return P + "places disagree at p" + num(places[i].id);
        }
    }
    if (out.places.size() > places.size()) {
        return P + "places disagree at the end";
    }
    // CP8
    const std::pair<std::string_view, std::pair<std::int64_t, std::int64_t>> keys[5] = {
        {CREATURES_META_FLOOR_ADDED, {w.meta.floor.added, out.floor.added}},
        {CREATURES_META_SHORT_PLACES, {w.meta.floor.short_places, out.floor.short_places}},
        {CREATURES_META_SHORT_KINDS, {w.meta.floor.short_kinds, out.floor.short_kinds}},
        {CREATURES_META_SHORT_GENTLE, {w.meta.floor.short_gentle, out.floor.short_gentle}},
        {CREATURES_META_FRIENDLY_SHORT, {w.meta.floor.friendly_short, out.floor.friendly_short}},
    };
    for (const auto& [key, v] : keys) {
        if (v.first != v.second) {
            return P + "meta: " + std::string(key) + " is " + num(v.first) + " and does not fit the places";
        }
    }
    if (w.meta.kin_removed != out.kin_removed) {  // P6-09a 10
        return P + "meta: " + std::string(CREATURES_META_KIN_REMOVED) + " is " + num(w.meta.kin_removed) +
               " and does not fit the places";
    }
    return std::nullopt;
}

}  // namespace worldgen::derive
