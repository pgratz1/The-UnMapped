// P6-04a dungeon prizes (spec docs/specs/p6-04a-dungeon-prizes.md 3 to 10):
// fallen temples, the artifacts lost or cast out at the end of history (the
// lair rule and the dens), the tenant rule, goals, the prize rows of
// artifacts and hoards, the lesser prizes and the levels. Integers only;
// one keyed stream (165 derive.sites.prize, K_Z) and, for a den's search,
// stream 163 (P6-04's place). Every "smallest" and "largest" by id; ordered
// containers and sorted vectors only.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "derive/sites_internal.hpp"
#include "worldgen/core/checked.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/core/streams.hpp"
#include "worldgen/data/schema.hpp"
#include "worldgen/derive/routes.hpp"
#include "worldgen/derive/sites.hpp"
#include "worldgen/history/draw.hpp"
#include "worldgen/history/event_catalogue.hpp"

namespace worldgen::derive {

namespace {

constexpr PrizesField PRIZES_FIELDS[] = {
    {"lure_cells", 0, 256, &PrizesTuning::lure_cells},
    {"lure_neighbours", 0, 1, &PrizesTuning::lure_neighbours},
    {"den_max_cells", 1, 64, &PrizesTuning::den_max_cells},
    {"den_menace_min", 0, 1000, &PrizesTuning::den_menace_min},
    {"ended_temple_relics", 0, 1, &PrizesTuning::ended_temple_relics},
    {"lesser_max", 0, 4, &PrizesTuning::lesser_max},
    {"cache_sacked", 0, 1000, &PrizesTuning::cache_sacked},
    {"cache_overrun", 0, 1000, &PrizesTuning::cache_overrun},
    {"cache_plague", 0, 1000, &PrizesTuning::cache_plague},
    {"cache_famine", 0, 1000, &PrizesTuning::cache_famine},
    {"cache_left", 0, 1000, &PrizesTuning::cache_left},
    {"cache_fled", 0, 1000, &PrizesTuning::cache_fled},
    {"order_arms", 0, 1000, &PrizesTuning::order_arms},
    {"tower_staff", 0, 1000, &PrizesTuning::tower_staff},
    {"temple_relic", 0, 1000, &PrizesTuning::temple_relic},
    {"smithwork", 0, 1000, &PrizesTuning::smithwork},
    {"leavings", 0, 1000, &PrizesTuning::leavings},
    {"spoils", 0, 1000, &PrizesTuning::spoils},
    {"ore", 0, 1000, &PrizesTuning::ore},
    {"ore_lost", 0, 1000, &PrizesTuning::ore_lost},
    {"mine_smith", 0, 1000, &PrizesTuning::mine_smith},
    {"offerings", 0, 1000, &PrizesTuning::offerings},
    {"sanctum_relic", 0, 1000, &PrizesTuning::sanctum_relic},
    {"grave_goods", 0, 1000, &PrizesTuning::grave_goods},
    {"regalia", 0, 1000, &PrizesTuning::regalia},
    {"caster_staff", 0, 1000, &PrizesTuning::caster_staff},
    {"barrow_arms", 0, 1000, &PrizesTuning::barrow_arms},
    {"town_worth_permille", 0, 1000, &PrizesTuning::town_worth_permille},
    {"leavings_worth_permille", 0, 1000, &PrizesTuning::leavings_worth_permille},
    {"ore_worth_per_level", 1, 100000, &PrizesTuning::ore_worth_per_level},
    {"offerings_worth", 1, 100000, &PrizesTuning::offerings_worth},
    {"grave_worth_permille", 0, 1000, &PrizesTuning::grave_worth_permille},
    {"worth_max", 1, 1000000000, &PrizesTuning::worth_max},
    {"long_reign_years", 1, 1000, &PrizesTuning::long_reign_years},
    {"floor_item", 0, 1, &PrizesTuning::floor_item},
};

}  // namespace

std::span<const PrizesField> prizes_fields() noexcept {
    return PRIZES_FIELDS;
}

PrizesTuning prizes_tuning_from(const data::ContentSet& content) {
    const data::Definition* d = content.find(data::DERIVE_KIND, data::DERIVE_PRIZES_ID);
    if (d == nullptr) {
        fatal("sites: tuning: the content has no definition derive.prizes");
    }
    PrizesTuning t;
    for (const PrizesField& f : PRIZES_FIELDS) {
        t.*(f.member) = d->record.get_int(std::string(f.name));
    }
    return t;
}

namespace sites_detail {

namespace {

constexpr std::int64_t FIGURE_HOLDER = 6;  // artifact_holding.holder_type of a figure (P5-11 9)

std::int64_t kind_of(std::string_view key) {
    const history::KindDef* d = history::compiled_event_catalogue().find(key);
    if (d == nullptr) {
        fail("the event catalogue has no kind " + std::string(key));
    }
    return d->id;
}

std::int64_t bit(bool b) {
    return b ? 1 : 0;
}

// What the rules read of a site of either table.
struct SiteInfo {
    bool found = false, derived = false;
    std::int64_t id = 0, kind = 0, region = 0, x = 0, y = 0, settlement = 0, founder_civ = 0, monster = 0;
    std::int64_t origin_event = 0, ending_event = 0, ending = 0, key = 0;
    bool ended = false;
};

SiteInfo site_info(const Facts& facts, const DerivedIndex& index, std::int64_t id) {
    SiteInfo s;
    s.id = id;
    if (const db::SiteRow* h = facts.site(id)) {
        s.found = true;
        s.kind = h->kind;
        s.region = h->region;
        s.x = h->x;
        s.y = h->y;
        s.settlement = h->settlement;
        s.founder_civ = h->founder_civ;
        s.monster = h->monster;
        s.origin_event = h->origin_event;
        s.ending_event = h->ending_event;
        s.ending = h->ending;
        s.ended = h->ended_year.has_value();
    } else if (const db::DerivedSiteRow* d = index.row(id)) {
        s.found = true;
        s.derived = true;
        s.kind = d->kind;
        s.region = d->region;
        s.x = d->x;
        s.y = d->y;
        s.settlement = d->settlement;
        s.founder_civ = d->founder_civ;
        s.origin_event = d->origin_event;
        s.key = index.key_of(id);
    }
    return s;
}

// The extra indexes of P6-04a over one Facts.
class PrizeFacts {
public:
    explicit PrizeFacts(const Facts& base) : facts(base), in(base.in) {
        const std::int64_t k_raid = kind_of("monster_raid");
        const std::int64_t k_hero_slain = kind_of("hero_slain");
        const std::int64_t k_slain_by_hero = kind_of("monster_slain_by_hero");
        const std::int64_t k_delve = kind_of("delving_deepened");
        const std::int64_t k_adopted = kind_of("cult_adopted");
        for (const db::MonsterKindRow& k : in.monster_kinds) {
            wake_[k.id] = k.wake;
        }
        for (const db::MonsterRow& m : in.monsters) {  // ascending id
            const std::int64_t w = wake(m.kind);
            if (w == 2 && (dead_kind == 0 || m.kind < dead_kind)) {
                dead_kind = m.kind;
            }
        }
        for (const db::BeastPopulationRow& r : in.beast_populations) {
            if (r.year > in.end_year) {
                continue;
            }
            auto [it, fresh] = beast_count_.emplace(std::make_pair(r.region, r.beast), std::make_pair(r.year, r.count));
            if (!fresh && r.year >= it->second.first) {
                it->second = {r.year, r.count};
            }
        }
        for (const db::BeastRow& b : in.beasts) {
            beasts_.push_back(&b);
        }
        std::stable_sort(beasts_.begin(), beasts_.end(),
                         [](const db::BeastRow* a, const db::BeastRow* b) { return a->id < b->id; });
        for (const db::EventRow& e : in.events) {  // ascending id: the last write is the largest
            if (e.kind == k_raid) {
                const std::int64_t m = facts.role_first(e, "monster");
                if (m != 0) {
                    last_raid_[m] = e.id;
                }
            } else if (e.kind == k_hero_slain) {
                const db::MonsterRow* m = facts.monster(facts.role_first(e, "monster"));
                if (m != nullptr && m->lair_site != 0) {
                    hero_slain_at_[m->lair_site] = e.id;
                }
            } else if (e.kind == k_slain_by_hero) {
                const std::int64_t h = facts.role_first(e, "hero");
                if (h != 0) {
                    slayers_.insert(h);
                }
            } else if (e.kind == k_delve) {
                const std::int64_t s = facts.role_first(e, "site");
                if (s != 0) {
                    last_delve_[s] = e.id;
                }
            } else if (e.kind == k_adopted) {
                const std::int64_t f = facts.role_first(e, "faction");
                if (f != 0) {
                    ++adoptions_[f];
                }
            }
        }
        census_.assign(in.settlement_census.begin(), in.settlement_census.end());
        std::stable_sort(census_.begin(), census_.end(), [](const db::SettlementCensusRow& a, const db::SettlementCensusRow& b) {
            return std::make_pair(a.settlement, a.year) < std::make_pair(b.settlement, b.year);
        });
        for (const db::FigureRow& f : in.figures) {  // ascending id: the first is the smallest
            if (f.role == 8) {
                smith_.emplace(f.civ, f.id);
            }
        }
        for (const db::ArtifactRow& a : in.artifacts) {  // ascending id
            forge_made_.emplace(a.maker_civ, a.made_event);
        }
        for (const db::SiteRow& s : in.sites) {
            if (s.kind == 3) {
                mines_.emplace_back(s.founder_civ, s.id);
            }
        }
        std::stable_sort(mines_.begin(), mines_.end());
    }

    const Facts& facts;
    const SitesInput& in;
    std::int64_t dead_kind = 0;  // T1: the smallest kind of wake 2 with a monster row

    [[nodiscard]] std::int64_t wake(std::int64_t kind) const {
        const auto it = wake_.find(kind);
        return it == wake_.end() ? 0 : it->second;
    }
    [[nodiscard]] std::int64_t beast_count(std::int64_t region, std::int64_t beast) const {
        const auto it = beast_count_.find({region, beast});
        return it == beast_count_.end() ? 0 : it->second.second;
    }
    [[nodiscard]] const std::vector<const db::BeastRow*>& beasts() const noexcept { return beasts_; }
    [[nodiscard]] std::int64_t last_raid(std::int64_t monster) const { return find0(last_raid_, monster); }
    [[nodiscard]] std::int64_t hero_slain_at(std::int64_t lair) const { return find0(hero_slain_at_, lair); }
    [[nodiscard]] bool slayer(std::int64_t hero) const { return slayers_.count(hero) != 0; }
    [[nodiscard]] std::int64_t last_delve(std::int64_t site) const { return find0(last_delve_, site); }
    [[nodiscard]] std::int64_t adoptions(std::int64_t faction) const { return find0(adoptions_, faction); }
    [[nodiscard]] std::int64_t smith_of(std::int64_t civ) const { return find0(smith_, civ); }
    [[nodiscard]] std::int64_t forge_made(std::int64_t civ) const { return find0(forge_made_, civ); }
    // The mines (site kind 3) founded by c, ascending id.
    [[nodiscard]] std::vector<std::int64_t> mines_of(std::int64_t civ) const {
        std::vector<std::int64_t> out;
        auto it = std::lower_bound(mines_.begin(), mines_.end(), std::make_pair(civ, std::int64_t{0}));
        for (; it != mines_.end() && it->first == civ; ++it) {
            out.push_back(it->second);
        }
        return out;
    }
    // W-town's P: the largest census population of s, else its population.
    [[nodiscard]] std::int64_t peak(const db::SettlementRow& s) const {
        std::int64_t best = -1;
        for (auto it = census_begin(s.id); it != census_.end() && it->settlement == s.id; ++it) {
            best = std::max(best, it->population);
        }
        return best >= 0 ? best : s.population;
    }
    // W-grave's P_f: the population of s in its census row of largest year
    // <= year, else its population.
    [[nodiscard]] std::int64_t population_at(const db::SettlementRow& s, std::optional<std::int64_t> year) const {
        std::int64_t best = -1;
        if (year) {
            for (auto it = census_begin(s.id); it != census_.end() && it->settlement == s.id; ++it) {
                if (it->year <= *year) {
                    best = it->population;  // ascending year: the last that qualifies
                }
            }
        }
        return best >= 0 ? best : s.population;
    }

private:
    static std::int64_t find0(const std::map<std::int64_t, std::int64_t>& m, std::int64_t k) {
        const auto it = m.find(k);
        return it == m.end() ? 0 : it->second;
    }
    [[nodiscard]] std::vector<db::SettlementCensusRow>::const_iterator census_begin(std::int64_t s) const {
        return std::lower_bound(census_.begin(), census_.end(), s,
                                [](const db::SettlementCensusRow& r, std::int64_t id) { return r.settlement < id; });
    }

    std::map<std::int64_t, std::int64_t> wake_;
    std::map<std::pair<std::int64_t, std::int64_t>, std::pair<std::int64_t, std::int64_t>> beast_count_;  // -> (year, count)
    std::vector<const db::BeastRow*> beasts_;
    std::map<std::int64_t, std::int64_t> last_raid_, hero_slain_at_, last_delve_, adoptions_, smith_, forge_made_;
    std::set<std::int64_t> slayers_;
    std::vector<db::SettlementCensusRow> census_;
    std::vector<std::pair<std::int64_t, std::int64_t>> mines_;  // (founder_civ, site), ascending
};

std::uint64_t prize_key(const SitesInput& in) {
    return stream_key(in.seed, streams::derive_sites_prize);
}

std::uint64_t kz(const SitesInput& in, std::uint64_t w0, std::int64_t site, std::int64_t b, std::uint64_t k) {
    return history::draw(prize_key(in), w0, encode_i64(site), encode_i64(b), k);
}

bool chance(std::uint64_t u, std::int64_t p) {
    return static_cast<std::int64_t>(history::pick(u, 1000)) < p;
}

std::int64_t cap(const PrizesTuning& pt, std::int64_t v) {
    return std::min(pt.worth_max, std::max<std::int64_t>(1, v));
}

Tenant tenant_for(const PrizeFacts& pf, const PrizesTuning& pt, std::int64_t site, std::int64_t region, bool evil) {
    const SitesInput& in = pf.in;
    if (evil && pf.dead_kind != 0) {  // T1
        return Tenant{INHABITANT_DRAWN, pf.dead_kind, 1};
    }
    std::vector<std::int64_t> ids, weights;
    for (const db::BeastRow* b : pf.beasts()) {  // T2, ascending beast id
        if (b->menace < pt.den_menace_min) {
            continue;
        }
        const std::int64_t c = pf.beast_count(region, b->id);
        const std::int64_t w = c > 0 ? checked_mul(c, b->menace) : 0;
        if (w > 0) {
            ids.push_back(b->id);
            weights.push_back(w);
        }
    }
    if (!ids.empty()) {
        return Tenant{INHABITANT_BEASTS, ids[history::weighted(kz(in, 3, site, 0, 0), weights)], 2};
    }
    std::map<std::int64_t, std::int64_t> kinds;  // T3: kind -> monsters laired in the region
    for (const db::MonsterRow& m : in.monsters) {
        const db::SiteRow* s = m.lair_site != 0 ? pf.facts.site(m.lair_site) : nullptr;
        const std::int64_t w = pf.wake(m.kind);
        if (s != nullptr && s->region == region && (w == 1 || w == 2)) {
            ++kinds[m.kind];
        }
    }
    if (!kinds.empty()) {
        ids.clear();
        weights.clear();
        for (const auto& [k, n] : kinds) {
            ids.push_back(k);
            weights.push_back(n);
        }
        return Tenant{INHABITANT_DRAWN, ids[history::weighted(kz(in, 3, site, 0, 1), weights)], 3};
    }
    return Tenant{};
}

// The settlement row of a site's `settlement` (null for 0 or none).
const db::SettlementRow* town_of(const Facts& facts, const SiteInfo& s) {
    return s.settlement > 0 ? facts.settlement(s.settlement) : nullptr;
}

// 8.2: whether the dungeon is held (2).
bool held(const Facts& facts, const SiteInfo& s) {
    if (s.kind == 3) {
        return !s.ended;
    }
    if (s.kind == SITE_KIND_TOMB) {
        const db::SettlementRow* town = town_of(facts, s);
        return town != nullptr && !town->ruined_year;
    }
    return false;
}

// The smallest site of history's table of kind `kind` with settlement s
// (ended only when `ended`); null none.
const db::SiteRow* site_on(const SitesInput& in, std::int64_t kind, std::int64_t settlement, bool ended) {
    for (const db::SiteRow& r : in.sites) {  // ascending id
        if (r.kind == kind && r.settlement == settlement && (!ended || r.ended_year)) {
            return &r;
        }
    }
    return nullptr;
}

// L-P10: an item source whose condition held in an eligible dungeon but whose
// draw failed, while the dungeon stayed below lesser_max.
struct FloorMiss {
    std::int64_t p = 0, site = 0;
    int source = 0;
};

struct Candidate {
    bool ok = false;
    db::DungeonPrizeRow row;
    std::int64_t p = 0;
    int table = 0;  // 0 an item a/a, 1 C-town, 2 C-leavings, 3 C-mine, 4 C-grave, 5 a fixed kind
};

// W-town (8.3, source 1): the worth of a fallen fortress's town cache, capped
// by worth_max. Also the order of L-P10a's second step.
std::int64_t w_town(const PrizeFacts& pf, const PrizesTuning& pt, const db::SettlementRow& town) {
    return cap(pt, checked_mul(checked_mul(pf.peak(town), pt.town_worth_permille) / 1000, town.kind >= 4 ? 2 : 1));
}

// 8 for one dungeon. force (L-P10): a source laid as if its chance draw had
// succeeded (0 none); force SOURCE_FALLEN_ARMS (L-P10a) adds source 16 after
// a fallen fortress's sources. misses: when not null, gains the dungeon's
// FloorMiss entries (none when the dungeon ends at lesser_max).
std::vector<db::DungeonPrizeRow> lesser_for(const PrizeFacts& pf, const DerivedIndex& index, const SitesTuning& st,
                                            const PrizesTuning& pt, const db::DungeonTableRow& d, int force = 0,
                                            std::vector<FloorMiss>* misses = nullptr) {
    (void)st;
    std::vector<FloorMiss> missed;
    std::vector<db::DungeonPrizeRow> out;
    const Facts& facts = pf.facts;
    const SitesInput& in = pf.in;
    if (pt.lesser_max <= 0 || d.goal_type != GOAL_NONE) {
        return out;
    }
    const SiteInfo s = site_info(facts, index, d.site);
    if (!s.found || held(facts, s)) {
        return out;
    }
    const db::SettlementRow* town = town_of(facts, s);
    const bool fortress = d.origin == ORIGIN_FALLEN_FORTRESS && town != nullptr;
    const bool lair = s.kind == 1 && !s.derived;
    std::vector<int> sources;
    if (fortress && s.kind == 1) {
        sources = {1, 2, 3, 4, 5, 6, 7};
    } else if (fortress && s.kind == SITE_KIND_RUIN) {
        sources = {1, 2, 3, 4, 5};
    } else if (lair && s.settlement == 0) {
        sources = {6, 7};
    } else if (s.kind == 3 && !s.derived) {
        sources = {8, 9};
    } else if (s.kind == 7 && !s.derived) {
        sources = {10, 11};
    } else if (s.kind == SITE_KIND_TOMB) {
        const db::FigureRow* f = facts.figure(s.key);
        if (f != nullptr && f->role == 1) {
            sources = {12, 13};
        } else if (f != nullptr && f->role == 5) {
            sources = {14};
        }
    } else if (s.kind == SITE_KIND_BARROW) {
        sources = {15};
    }
    if (fortress && force == SOURCE_FALLEN_ARMS) {
        sources.push_back(SOURCE_FALLEN_ARMS);  // L-P10a: after every fortress source, never tried by 8.1
    }
    const auto item = [&](std::int64_t subkind, std::int64_t quality, std::int64_t civ, std::int64_t figure,
                          std::int64_t event) {
        Candidate c;
        c.ok = true;
        c.row = db::DungeonPrizeRow{0, d.site, PRIZE_ITEM, subkind, 0, quality, 0, civ, figure, event};
        return c;
    };
    const auto cache = [&](int table, std::int64_t worth, std::int64_t civ, std::int64_t figure, std::int64_t event) {
        Candidate c;
        c.ok = true;
        c.table = table;
        c.row = db::DungeonPrizeRow{0, d.site, PRIZE_CACHE, 0, 0, 0, cap(pt, worth), civ, figure, event};
        return c;
    };
    const auto depth_steps = [](std::int64_t depth) { return 1 + bit(depth >= 2) + bit(depth >= 3); };
    for (const int i : sources) {
        if (static_cast<std::int64_t>(out.size()) >= pt.lesser_max) {
            break;
        }
        Candidate c;
        switch (i) {
            case SOURCE_TOWN_CACHE: {
                c = cache(1, w_town(pf, pt, *town), town->owner_civ, 0, town->ruin_event);
                switch (town->ending) {
                    case 1: c.p = pt.cache_sacked; break;
                    case 2: c.p = pt.cache_overrun; break;
                    case 3: c.p = pt.cache_plague; break;
                    case 4: c.p = pt.cache_famine; break;
                    case 6: c.p = pt.cache_fled; break;
                    default: c.p = pt.cache_left; break;
                }
                break;
            }
            case SOURCE_ORDER_ARMS: {
                if (const db::SiteRow* seat = site_on(in, 9, town->id, true)) {
                    c = item(0, 2, seat->founder_civ, 0, seat->ending_event != 0 ? seat->ending_event : seat->origin_event);
                    c.p = pt.order_arms;
                }
                break;
            }
            case SOURCE_TOWER_STAFF: {
                if (const db::SiteRow* tower = site_on(in, 4, town->id, false)) {
                    c = item(ITEM_STAFF, 2, tower->founder_civ, 0, tower->origin_event);
                    c.table = 5;
                    c.p = pt.tower_staff;
                }
                break;
            }
            case SOURCE_TEMPLE_RELIC: {
                if (const db::SiteRow* temple = site_on(in, 6, town->id, false)) {
                    c = item(ITEM_RELIC, 1, temple->founder_civ, 0, temple->origin_event);
                    c.table = 5;
                    c.p = pt.temple_relic;
                }
                break;
            }
            case SOURCE_SMITHWORK: {
                const std::int64_t civ = town->owner_civ;
                if (civ == 0) {
                    break;  // reading: no realm, no forge
                }
                std::int64_t depth = 0, delve = 0;
                for (const std::int64_t m : pf.mines_of(civ)) {
                    depth = std::max(depth, facts.mine_depth(m));
                    delve = std::max(delve, pf.last_delve(m));
                }
                const std::int64_t smith = pf.smith_of(civ);
                if (depth < 1 && smith == 0) {
                    break;
                }
                const std::int64_t made = pf.forge_made(civ);
                const std::int64_t event = made != 0 ? made : delve;
                if (event == 0) {
                    break;  // 8.3: the source does not yield
                }
                c = item(0, depth_steps(depth), civ, smith, event);
                c.p = pt.smithwork;
                break;
            }
            case SOURCE_LEAVINGS: {
                std::int64_t sum = 0, first = 0;
                for (const db::MonsterRow& m : in.monsters) {  // ascending id
                    if (m.lair_site == d.site && m.status == 3) {
                        sum = checked_add(sum, m.hoard);
                        if (first == 0) {
                            first = m.id;
                        }
                    }
                }
                if (sum > 0) {
                    const db::MonsterRow* m = facts.monster(first);
                    c = cache(2, checked_mul(sum, pt.leavings_worth_permille) / 1000, 0, 0, m->death_event);
                    c.p = pt.leavings;
                }
                break;
            }
            case SOURCE_SPOILS: {
                const std::int64_t e = pf.hero_slain_at(d.site);
                const db::EventRow* er = e != 0 ? facts.event(e) : nullptr;
                if (er != nullptr) {
                    const std::int64_t hero = facts.role_first(*er, "figure");
                    const db::FigureRow* f = facts.figure(hero);
                    c = item(0, 1 + bit(pf.slayer(hero)), f != nullptr ? f->civ : 0, hero, e);
                    c.p = pt.spoils;
                }
                break;
            }
            case SOURCE_ORE: {
                const std::int64_t depth = facts.mine_depth(d.site);
                const std::int64_t delve = pf.last_delve(d.site);
                c = cache(3, checked_mul(pt.ore_worth_per_level, std::max<std::int64_t>(1, depth)), s.founder_civ, 0,
                          delve != 0 ? delve : s.origin_event);
                c.p = s.ending == 4 ? pt.ore_lost : pt.ore;
                break;
            }
            case SOURCE_MINE_SMITH: {
                const std::int64_t depth = facts.mine_depth(d.site);
                if (depth >= 1) {
                    const std::int64_t delve = pf.last_delve(d.site);
                    c = item(0, depth_steps(depth), s.founder_civ, 0, delve != 0 ? delve : s.origin_event);
                    c.p = pt.mine_smith;
                }
                break;
            }
            case SOURCE_OFFERINGS: {
                const db::EventRow* er = facts.event(s.origin_event);
                const std::int64_t faction = er != nullptr ? facts.role_first(*er, "faction") : 0;
                const std::int64_t n = faction != 0 ? pf.adoptions(faction) : 0;
                c = cache(5, checked_mul(pt.offerings_worth, 1 + n), 0, 0, s.origin_event);
                c.row.subkind = CACHE_OFFERINGS;
                c.p = pt.offerings;
                break;
            }
            case SOURCE_SANCTUM_RELIC: {
                c = item(ITEM_RELIC, 1 + bit(d.inhabitant_type == INHABITANT_CULT), 0, 0, s.origin_event);
                c.table = 5;
                c.p = pt.sanctum_relic;
                break;
            }
            case SOURCE_GRAVE_GOODS: {
                const db::FigureRow* f = facts.figure(s.key);
                const db::SettlementRow* home = f != nullptr ? facts.settlement(f->death_settlement) : nullptr;
                const std::int64_t pop = home != nullptr ? pf.population_at(*home, f->died) : 0;
                c = cache(4, checked_mul(pop, pt.grave_worth_permille) / 1000, f->civ, f->id, f->death_event);
                c.p = pt.grave_goods;
                break;
            }
            case SOURCE_REGALIA: {
                const db::FigureRow* f = facts.figure(s.key);
                std::int64_t since = 0;
                for (const db::RelationRow& r : in.relations) {
                    if (r.kind == "ruled" && r.a_type == static_cast<std::int64_t>(history::EntityType::figure) &&
                        r.a_id == f->id && (since == 0 || r.since_event < since)) {
                        since = r.since_event;
                    }
                }
                const db::EventRow* se = since != 0 ? facts.event(since) : nullptr;
                const std::int64_t reign = se != nullptr && f->died ? *f->died - se->year : 0;
                c = item(ITEM_REGALIA, 1 + bit(reign >= pt.long_reign_years), f->civ, f->id, f->death_event);
                c.table = 5;
                c.p = pt.regalia;
                break;
            }
            case SOURCE_CASTER_STAFF: {
                const db::FigureRow* f = facts.figure(s.key);
                c = item(ITEM_STAFF, 1, f->civ, f->id, f->death_event);
                c.table = 5;
                c.p = pt.caster_staff;
                break;
            }
            case SOURCE_BARROW_ARMS: {
                for (const db::FigureRow& f : in.figures) {  // ascending id
                    if ((f.role == 3 || f.role == 4 || f.role == 6) && f.status == 4 &&
                        facts.battle_of_fell(f.death_event) == s.origin_event && s.origin_event != 0) {
                        c = item(0, 1 + bit(f.role == 4 || f.role == 6), f.civ, f.id, f.death_event);
                        c.p = pt.barrow_arms;
                        break;
                    }
                }
                break;
            }
            case SOURCE_FALLEN_ARMS: {  // L-P10a: item a/a, quality 1, laid only when forced
                c = item(0, 1, town->owner_civ, 0, town->ruin_event);
                break;
            }
            default:
                break;
        }
        if (!c.ok) {
            continue;
        }
        if (i != force && !chance(kz(in, 1, d.site, i, 0), c.p)) {
            if (c.row.kind == PRIZE_ITEM) {
                missed.push_back(FloorMiss{c.p, d.site, i});
            }
            continue;
        }
        const std::uint64_t u = kz(in, 2, d.site, i, 0);
        if (c.row.kind == PRIZE_ITEM && c.table == 0) {
            const std::int64_t w[2] = {1, 1};
            c.row.subkind = ITEM_ARMS + static_cast<std::int64_t>(history::weighted(u, w));
        } else if (c.row.kind == PRIZE_CACHE && c.table >= 1 && c.table <= 4) {
            const bool rich = town != nullptr && town->kind >= 4;
            const std::int64_t depth = facts.mine_depth(d.site);
            std::int64_t w[5] = {0, 0, 0, 0, 0};
            switch (c.table) {
                case 1: w[0] = 3; w[1] = rich ? 2 : 0; w[2] = 2; break;
                case 2: w[0] = 2; w[1] = 1; w[2] = 2; break;
                case 3: w[1] = depth >= 2 ? 2 : 0; w[3] = 3; break;
                default: w[0] = 1; w[1] = 2; w[2] = 2; break;
            }
            std::vector<std::int64_t> kinds, weights;
            for (std::int64_t k = 0; k < 5; ++k) {
                if (w[k] > 0) {
                    kinds.push_back(k + 1);
                    weights.push_back(w[k]);
                }
            }
            c.row.subkind = kinds[history::weighted(u, weights)];
        }
        out.push_back(c.row);
    }
    if (misses != nullptr && static_cast<std::int64_t>(out.size()) < pt.lesser_max) {
        misses->insert(misses->end(), missed.begin(), missed.end());
    }
    return out;
}

// P6-04 8.3 item 4: the monster whose hoard the site holds, null none.
const db::MonsterRow* hoarder_of(const Facts& facts, const SiteInfo& s, const db::DungeonTableRow& d) {
    if (s.derived || s.kind != 1) {
        return nullptr;
    }
    const bool inside = d.inhabitant_type >= INHABITANT_MONSTER && d.inhabitant_type <= INHABITANT_HORROR_SEALED;
    const db::MonsterRow* m = nullptr;
    if (inside) {
        m = facts.monster(d.inhabitant);
    } else {
        const db::MonsterRow* dead = facts.monster(s.monster);
        if (dead != nullptr && dead->status == 4) {
            m = dead;
        }
    }
    return m != nullptr && m->lair_site == s.id && m->hoard > 0 ? m : nullptr;
}

std::int64_t levels_of(const Facts& facts, const SitesTuning& t, const SiteInfo& s, const db::DungeonTableRow& d) {
    const std::int64_t inhabited = bit(d.inhabitant_type != INHABITANT_NONE);
    const std::int64_t a = bit(d.goal_type == GOAL_ARTIFACT);
    std::int64_t v = 1;
    if (s.kind == SITE_KIND_TOMB) {
        v = 1 + bit(d.goal_type != GOAL_NONE) + inhabited;
    } else if (s.kind == SITE_KIND_BARROW) {
        const Battle* b = facts.battle(s.origin_event);
        v = 1 + bit(b != nullptr && b->dead >= 2 * t.barrow_min_dead) + inhabited;
    } else if (d.origin == ORIGIN_MINE) {
        v = 1 + facts.mine_depth(s.id);
    } else if (d.origin == ORIGIN_FALLEN_FORTRESS) {
        const db::SettlementRow* town = town_of(facts, s);
        v = 1 + bit(town != nullptr && town->kind >= 4) + inhabited + a;
    } else if (d.origin == ORIGIN_CULT_SANCTUM) {
        v = 1 + inhabited + a;
    } else {
        v = 1 + 2 * bit(d.inhabitant_type == INHABITANT_HORROR_AWAKE || d.inhabitant_type == INHABITANT_HORROR_SEALED) +
            bit(d.inhabitant_type == INHABITANT_BEASTS || d.inhabitant_type == INHABITANT_DRAWN) + a;
    }
    return std::min<std::int64_t>(v, LEVELS_MAX);
}

// P6-04 8.3 item 1 for one open holding and one dungeon site (states 4 and 6).
bool lies_in(const db::ArtifactHoldingRow& h, const SiteInfo& s) {
    if (h.site == s.id && h.site != 0) {
        return h.state == 4 || h.state == 6;
    }
    return h.state == 4 && h.holder_type == 4 && s.settlement > 0 && h.holder == s.settlement &&
           (s.kind == 1 || s.kind == SITE_KIND_RUIN);
}

}  // namespace

PrizePlan plan_prizes(const Facts& facts, const DerivedIndex& index, const SitesTuning& t, const PrizesTuning& pt,
                      std::span<const db::DerivedSiteRow> derived) {
    PrizePlan plan;
    plan.dungeons = all_dungeons(facts, index, t.barrow_min_dead, derived);
    const auto fallen_temple = [&](std::int64_t site) {
        const db::SiteRow* s = facts.site(site);
        return pt.ended_temple_relics == 1 && s != nullptr && s->kind == 6 && s->ended_year.has_value();
    };
    // 4.4: the fallen temples that still enshrine a relic.
    std::vector<std::int64_t> temples;
    for (const db::ArtifactHoldingRow* h : facts.open_holdings()) {
        if (h->state == 6 && fallen_temple(h->site)) {
            temples.push_back(h->site);
        }
    }
    std::stable_sort(temples.begin(), temples.end());
    temples.erase(std::unique(temples.begin(), temples.end()), temples.end());
    for (const std::int64_t site : temples) {
        db::DungeonTableRow d;
        d.site = site;
        d.origin = ORIGIN_CULT_SANCTUM;
        for (const db::ArtifactHoldingRow* h : facts.open_holdings()) {  // ascending artifact
            if ((h->state == 6 || h->state == 4) && h->site == site) {
                d.goal_type = GOAL_ARTIFACT;
                d.goal = h->artifact;
                break;
            }
        }
        plan.dungeons.push_back(d);
    }
    std::stable_sort(plan.dungeons.begin(), plan.dungeons.end(),
                     [](const db::DungeonTableRow& a, const db::DungeonTableRow& b) { return a.site < b.site; });
    // 4.1: qualifying, laid or loose.
    std::vector<SiteInfo> infos;
    for (const db::DungeonTableRow& d : plan.dungeons) {
        infos.push_back(site_info(facts, index, d.site));
    }
    std::map<std::pair<std::int64_t, std::int64_t>, std::size_t> by_cell;  // anchor -> group
    for (const db::ArtifactHoldingRow* h : facts.open_holdings()) {  // ascending artifact
        const bool qualifies = h->state == 4 || (h->state == 6 && fallen_temple(h->site));
        if (!qualifies) {
            // L-P7: P6-04 8.3 item 1 for the other states, on P6-04's inhabitant; the smallest site (L-P8).
            for (std::size_t k = 0; k < infos.size(); ++k) {
                const db::DungeonTableRow& d = plan.dungeons[k];
                const bool monster_inside =
                    d.inhabitant_type >= INHABITANT_MONSTER && d.inhabitant_type <= INHABITANT_HORROR_SEALED;
                const bool here = (h->state == 6 && h->site == d.site && h->site != 0) ||
                                  (h->state == 3 && monster_inside && h->holder == d.inhabitant) ||
                                  (h->state == 5 && index.rest_of(h->holder) == d.site);
                if (here) {
                    plan.laid_other.emplace_back(h->artifact, d.site);
                    break;
                }
            }
            continue;
        }
        plan.qualifying.push_back(h->artifact);
        std::int64_t at = 0;
        for (const SiteInfo& s : infos) {  // ascending site: the smallest that holds it
            if (lies_in(*h, s)) {
                at = s.id;
                break;
            }
        }
        if (at != 0) {
            plan.laid.emplace_back(h->artifact, at);
            continue;
        }
        if (h->state != 4) {
            fail("artifact a" + num(h->artifact) + " is enshrined at a fallen temple with no dungeon");
        }
        const auto [it, fresh] = by_cell.emplace(std::make_pair(h->x, h->y), plan.groups.size());
        if (fresh) {
            DenGroup g;
            g.key = h->artifact;
            g.region = h->region;
            g.x = h->x;
            g.y = h->y;
            g.origin_year = h->from_year;
            g.origin_event = h->event;
            plan.groups.push_back(g);
        }
        plan.groups[it->second].artifacts.push_back(h->artifact);
    }
    // 4.3 with L-P11: the lair rule, groups in ascending key. The candidates
    // lie in the group's region or (lure_neighbours 1) in a region sharing a
    // region_border row with it; the smallest (D, L id) over all of them, the
    // own region given no preference (audit A3).
    for (DenGroup& g : plan.groups) {
        if (pt.lure_cells <= 0) {
            continue;
        }
        std::int64_t best = 0, best_d = 0;
        for (const db::SiteRow& s : facts.in.sites) {  // ascending id: ties keep the smaller
            const bool near_region =
                s.region == g.region || (pt.lure_neighbours == 1 && facts.borders(g.region, s.region));
            if (s.kind != 1 || s.ended_year || !near_region || !facts.living_lair(s.id)) {
                continue;
            }
            const std::int64_t dist = octile5(s.x - g.x, s.y - g.y);
            if (dist <= 5 * pt.lure_cells && (best == 0 || dist < best_d)) {
                best = s.id;
                best_d = dist;
            }
        }
        g.lair = best;
    }
    for (std::size_t k = 0; k < plan.groups.size(); ++k) {
        if (plan.groups[k].lair == 0) {
            plan.dens.push_back(k);
        }
    }
    std::stable_sort(plan.dens.begin(), plan.dens.end(), [&plan](std::size_t a, std::size_t b) {
        return std::make_pair(plan.groups[a].origin_event, plan.groups[a].key) <
               std::make_pair(plan.groups[b].origin_event, plan.groups[b].key);
    });
    return plan;
}

PrizeOutcome finish_prizes(const Facts& facts, const DerivedIndex& index, const SitesTuning& t, const PrizesTuning& pt,
                           std::span<const db::DerivedSiteRow> derived, const PrizePlan& plan,
                           std::span<const std::int64_t> den_sites) {
    const PrizeFacts pf(facts);
    PrizeOutcome out;
    out.dungeons = plan.dungeons;
    // Artifact prizes by site: (artifact, subkind).
    std::map<std::int64_t, std::vector<std::pair<std::int64_t, std::int64_t>>> prizes_at;
    std::set<std::int64_t> tenant_sites;  // dens and dungeons holding a laid qualifying artifact
    for (const auto& [a, site] : plan.laid) {
        prizes_at[site].emplace_back(a, PRIZE_LAID);
        tenant_sites.insert(site);
    }
    for (const auto& [a, site] : plan.laid_other) {
        prizes_at[site].emplace_back(a, PRIZE_LAID);
    }
    std::vector<db::EventSiteTableRow> carried;
    for (const DenGroup& g : plan.groups) {
        if (g.lair == 0) {
            continue;
        }
        for (const std::int64_t a : g.artifacts) {
            prizes_at[g.lair].emplace_back(a, PRIZE_CARRIED);
            const db::ArtifactHoldingRow* h = nullptr;
            for (const db::ArtifactHoldingRow* o : facts.open_holdings()) {
                if (o->artifact == a) {
                    h = o;
                    break;
                }
            }
            if (h != nullptr && h->event != 0) {
                carried.push_back(db::EventSiteTableRow{h->event, g.lair, LINK_CARRIED});
            }
        }
    }
    for (std::size_t k = 0; k < plan.dens.size() && k < den_sites.size(); ++k) {
        const std::int64_t site = den_sites[k];
        if (site == 0) {
            continue;
        }
        db::DungeonTableRow d;
        d.site = site;
        d.origin = ORIGIN_LAIR;
        out.dungeons.push_back(d);
        tenant_sites.insert(site);
        for (const std::int64_t a : plan.groups[plan.dens[k]].artifacts) {
            prizes_at[site].emplace_back(a, PRIZE_DENNED);
        }
    }
    std::stable_sort(out.dungeons.begin(), out.dungeons.end(),
                     [](const db::DungeonTableRow& a, const db::DungeonTableRow& b) { return a.site < b.site; });
    std::map<std::int64_t, const db::ArtifactHoldingRow*> open;  // artifact -> open holding
    for (const db::ArtifactHoldingRow* h : facts.open_holdings()) {
        open.emplace(h->artifact, h);
    }
    // Audit A2: every artifact prize has a dungeon row (a carried relic's lair above all).
    for (const auto& [site, list] : prizes_at) {
        const auto at = std::lower_bound(out.dungeons.begin(), out.dungeons.end(), site,
                                         [](const db::DungeonTableRow& d, std::int64_t id) { return d.site < id; });
        if (at == out.dungeons.end() || at->site != site) {
            fail("artifact a" + num(list.front().first) + " is a prize of s" + num(site) + ", which has no dungeon");
        }
    }
    // First pass: tenants, artifact goals, the rows of 7.2 and the lesser rows
    // of 8 for every dungeon, ids and lesser goals left for the last pass.
    std::vector<std::vector<db::DungeonPrizeRow>> heads(out.dungeons.size()), lessers(out.dungeons.size());
    std::vector<FloorMiss> misses;
    for (std::size_t k = 0; k < out.dungeons.size(); ++k) {
        db::DungeonTableRow& d = out.dungeons[k];
        const SiteInfo s = site_info(facts, index, d.site);
        std::vector<std::pair<std::int64_t, std::int64_t>> arts;
        if (const auto it = prizes_at.find(d.site); it != prizes_at.end()) {
            arts = it->second;
        }
        std::stable_sort(arts.begin(), arts.end());
        // 6: the tenant rule.
        if (tenant_sites.count(d.site) != 0 && d.inhabitant_type == INHABITANT_NONE) {
            bool evil = false;
            for (const auto& [a, sub] : arts) {
                evil = evil || facts.evil(a);
            }
            const Tenant tn = tenant_for(pf, pt, d.site, s.region, evil);
            d.inhabitant_type = tn.type;
            d.inhabitant = tn.inhabitant;
            out.tenant_rules.emplace_back(d.site, tn.rule);
        }
        // 7.1 item 1 (reading: P6-04's laid artifact of any state counts).
        if (!arts.empty() && (d.goal_type != GOAL_ARTIFACT || arts.front().first < d.goal)) {
            d.goal_type = GOAL_ARTIFACT;
            d.goal = arts.front().first;
        }
        // 7.2: the artifact rows, then the hoard row.
        std::vector<db::DungeonPrizeRow> rows;
        for (const auto& [a, sub] : arts) {
            const db::ArtifactHoldingRow* h = open.at(a);
            const db::ArtifactRow* ar = by_id(facts.in.artifacts, a);
            rows.push_back(db::DungeonPrizeRow{0, d.site, PRIZE_ARTIFACT, sub, a, 0, 0, ar != nullptr ? ar->civ : 0,
                                               h->holder_type == FIGURE_HOLDER ? h->holder : 0, h->event});
        }
        if (const db::MonsterRow* m = hoarder_of(facts, s, d)) {
            rows.push_back(db::DungeonPrizeRow{0, d.site, PRIZE_HOARD, 0, m->id, 0, cap(pt, m->hoard), 0, 0,
                                               pf.last_raid(m->id)});
        }
        heads[k] = std::move(rows);
        lessers[k] = lesser_for(pf, index, t, pt, d, 0, &misses);  // 8
    }
    // L-P10: the floor item, when no artifact row and no lesser item row was laid.
    if (pt.floor_item == 1) {
        bool any = false;
        for (std::size_t k = 0; k < out.dungeons.size() && !any; ++k) {
            for (const db::DungeonPrizeRow& r : heads[k]) {
                any = any || r.kind == PRIZE_ARTIFACT;
            }
            for (const db::DungeonPrizeRow& r : lessers[k]) {
                any = any || r.kind == PRIZE_ITEM;
            }
        }
        const FloorMiss* best = nullptr;
        for (const FloorMiss& m : misses) {  // ascending site, then source: the first of the highest chance wins
            if (best == nullptr || m.p > best->p) {
                best = &m;
            }
        }
        if (!any && best != nullptr) {
            for (std::size_t k = 0; k < out.dungeons.size(); ++k) {
                if (out.dungeons[k].site == best->site) {
                    lessers[k] = lesser_for(pf, index, t, pt, out.dungeons[k], best->source);
                    out.floor_applied = true;
                    break;
                }
            }
        }
        // L-P10a: the second step, when step 1 had no pair: source 16 at the
        // eligible fallen fortress (8.1: no goal yet, not held, below
        // lesser_max) of largest W-town, ties by smallest site.
        if (!any && best == nullptr && pt.lesser_max > 0) {
            std::size_t pick = out.dungeons.size();
            std::int64_t pick_worth = -1;
            for (std::size_t k = 0; k < out.dungeons.size(); ++k) {  // ascending site
                const db::DungeonTableRow& d = out.dungeons[k];
                if (d.origin != ORIGIN_FALLEN_FORTRESS || d.goal_type != GOAL_NONE ||
                    static_cast<std::int64_t>(lessers[k].size()) >= pt.lesser_max) {
                    continue;
                }
                const SiteInfo s = site_info(facts, index, d.site);
                const db::SettlementRow* town = town_of(facts, s);
                if (!s.found || town == nullptr || held(facts, s) ||
                    (s.kind != 1 && s.kind != SITE_KIND_RUIN)) {
                    continue;
                }
                const std::int64_t w = w_town(pf, pt, *town);
                if (w > pick_worth) {
                    pick = k;
                    pick_worth = w;
                }
            }
            if (pick < out.dungeons.size()) {
                lessers[pick] = lesser_for(pf, index, t, pt, out.dungeons[pick], SOURCE_FALLEN_ARMS);
                out.floor_applied = true;
            }
        }
    }
    // Last pass: 7.1 item 3, ids and levels.
    for (std::size_t k = 0; k < out.dungeons.size(); ++k) {
        db::DungeonTableRow& d = out.dungeons[k];
        const SiteInfo s = site_info(facts, index, d.site);
        std::vector<db::DungeonPrizeRow>& rows = heads[k];
        const std::vector<db::DungeonPrizeRow>& lesser = lessers[k];
        if (!lesser.empty()) {
            d.goal_type = lesser.front().kind == PRIZE_ITEM ? GOAL_ITEM : GOAL_CACHE;
            d.goal = static_cast<std::int64_t>(out.prizes.size() + rows.size()) + 1;
        }
        rows.insert(rows.end(), lesser.begin(), lesser.end());
        for (db::DungeonPrizeRow& r : rows) {
            r.id = static_cast<std::int64_t>(out.prizes.size()) + 1;
            out.prizes.push_back(r);
        }
        d.levels = levels_of(facts, t, s, d);
    }
    // Links: P6-04's (the dens' origins included) and the carried ones.
    out.links = all_links(facts, index, derived);
    out.links.insert(out.links.end(), carried.begin(), carried.end());
    std::stable_sort(out.links.begin(), out.links.end(), [](const db::EventSiteTableRow& a, const db::EventSiteTableRow& b) {
        return std::make_tuple(a.event, a.site, a.link) < std::make_tuple(b.event, b.site, b.link);
    });
    out.links.erase(std::unique(out.links.begin(), out.links.end(),
                                [](const db::EventSiteTableRow& a, const db::EventSiteTableRow& b) {
                                    return a.event == b.event && a.site == b.site;
                                }),
                    out.links.end());
    return out;
}

}  // namespace sites_detail

Tenant tenant_of(const SitesInput& input, const PrizesTuning& pt, std::int64_t site, std::int64_t region, bool evil) {
    const sites_detail::Facts facts(input);
    const sites_detail::PrizeFacts pf(facts);
    return sites_detail::tenant_for(pf, pt, site, region, evil);
}

std::vector<db::DungeonPrizeRow> lesser_prizes_of(const SitesInput& input, const SitesTuning& t,
                                                  const PrizesTuning& pt, std::span<const db::DerivedSiteRow> derived,
                                                  const db::DungeonTableRow& dungeon) {
    const sites_detail::Facts facts(input);
    const sites_detail::DerivedIndex index(facts, derived);
    const sites_detail::PrizeFacts pf(facts);
    return sites_detail::lesser_for(pf, index, t, pt, dungeon);
}

}  // namespace worldgen::derive
