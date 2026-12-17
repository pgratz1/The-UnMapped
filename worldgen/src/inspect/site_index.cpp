// P6-04 13: SiteIndex.

#include "worldgen/inspect/site_index.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <new>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "worldgen/db/reader.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/sites.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/route_index.hpp"

namespace worldgen::inspect {

namespace {

const std::vector<db::FigureRow>& h_figures(const history::LoadedHistory& h) {
    return h.tables.figures;
}

db::Error meta_error(std::string_view key) {
    return db::Error{db::ErrorCode::meta_value_invalid,
                     "world file has no valid meta key '" + std::string(key) + "' (stage sites)"};
}

}  // namespace

db::Result<SiteIndex> SiteIndex::load(const db::WorldReader& world, const history::LoadedHistory* history) {
    try {
        db::Result<std::vector<db::DerivedSiteRow>> derived = db::read_derived_site_rows(world);
        if (!derived.ok()) {
            return derived.error();
        }
        db::Result<std::vector<db::SiteLayoutRow>> layouts = db::read_site_layout_rows(world);
        if (!layouts.ok()) {
            return layouts.error();
        }
        db::Result<std::vector<db::DungeonTableRow>> dungeons = db::read_dungeon_rows(world);
        if (!dungeons.ok()) {
            return dungeons.error();
        }
        db::Result<std::vector<db::EventSiteTableRow>> links = db::read_event_site_rows(world);
        if (!links.ok()) {
            return links.error();
        }
        db::Result<std::vector<db::DungeonPrizeRow>> prizes = db::read_dungeon_prize_rows(world);
        if (!prizes.ok()) {
            return prizes.error();
        }
        std::vector<db::SiteRow> read_sites;
        if (history == nullptr) {
            db::Result<std::vector<db::SiteRow>> s = db::read_site_rows(world);
            if (!s.ok()) {
                return s.error();
            }
            read_sites = std::move(s).value();
        }
        const std::vector<db::SiteRow>& sites = history != nullptr ? history->tables.sites : read_sites;
        const std::vector<std::string> stages = world.stages();
        derive::SiteCheckWorld w;
        w.seed = world.seed();
        w.n = static_cast<std::int32_t>(world.map_size());
        w.sites_ran = std::find(stages.begin(), stages.end(), "sites") != stages.end();
        if (w.sites_ran) {
            for (const std::string_view key : {derive::META_SITES_BARROW_MIN_DEAD, derive::META_SITES_FALLBACKS,
                                               derive::META_SITES_DEN_FALLBACKS}) {
                const std::optional<std::string> text = world.meta(key);
                const std::optional<std::uint64_t> v = text ? db::parse_canonical_u64(*text) : std::nullopt;
                if (!v || *v > 1000000000U) {
                    return meta_error(key);
                }
                if (key == derive::META_SITES_BARROW_MIN_DEAD) {
                    w.barrow_min_dead = static_cast<std::int64_t>(*v);
                }
            }
            // P6-04a (reading): the prize tuning the stage ran with.
            for (const derive::PrizesField& f : derive::prizes_fields()) {
                const std::string key = std::string(derive::META_PRIZES_PREFIX) + std::string(f.name);
                const std::optional<std::string> text = world.meta(key);
                if (!text && f.late) {  // P6-07b 8 (R-7b-1): a missing new key reads 0
                    w.prizes.*(f.member) = 0;
                    continue;
                }
                const std::optional<std::uint64_t> v = text ? db::parse_canonical_u64(*text) : std::nullopt;
                if (!v || *v < static_cast<std::uint64_t>(f.min) || *v > static_cast<std::uint64_t>(f.max)) {
                    return meta_error(key);
                }
                w.prizes.*(f.member) = static_cast<std::int64_t>(*v);
            }
            {
                const std::optional<std::string> text = world.meta(derive::META_PRIZES_FLOOR_APPLIED);
                const std::optional<std::uint64_t> v = text ? db::parse_canonical_u64(*text) : std::nullopt;
                if (!v || *v > 1U) {
                    return meta_error(derive::META_PRIZES_FLOOR_APPLIED);
                }
                w.floor_applied = static_cast<std::int64_t>(*v);
            }
            // P6-07b 4.8: the four counts, each missing = 0.
            for (const auto& [key, member] :
                 {std::pair{derive::META_PRIZES_FLOOR_ADDED, &derive::SiteCheckWorld::floor_added},
                  std::pair{derive::META_PRIZES_FLOOR_GUARDED, &derive::SiteCheckWorld::floor_guarded},
                  std::pair{derive::META_PRIZES_FLOOR_SHORT, &derive::SiteCheckWorld::floor_short},
                  std::pair{derive::META_PRIZES_FLOOR_UNGUARDED, &derive::SiteCheckWorld::floor_unguarded}}) {
                const std::optional<std::string> text = world.meta(key);
                if (!text) {
                    continue;
                }
                const std::optional<std::uint64_t> v = db::parse_canonical_u64(*text);
                if (!v || *v > 1000000000U) {
                    return meta_error(key);
                }
                w.*member = static_cast<std::int64_t>(*v);
            }
        }
        std::vector<db::RegionBorderRow> borders;  // L-P11: the lair rule's neighbours
        if (w.sites_ran && history != nullptr) {
            db::Result<std::vector<db::RegionBorderRow>> b = db::read_region_border_rows(world);
            if (!b.ok()) {
                return b.error();
            }
            borders = std::move(b).value();
        }
        w.region_borders = borders;
        std::vector<std::int64_t> water, region;
        if (!derived.value().empty()) {
            db::Result<std::vector<std::int64_t>> wl = read_layer_values(world, "water");
            if (!wl.ok()) {
                return wl.error();
            }
            db::Result<std::vector<std::int64_t>> rl = read_layer_values(world, "region");
            if (!rl.ok()) {
                return rl.error();
            }
            water = std::move(wl).value();
            region = std::move(rl).value();
        }
        w.water = water;
        w.region = region;
        const derive::SiteTables tables{sites, derived.value(), layouts.value(), dungeons.value(), links.value(),
                                        prizes.value()};
        if (const std::optional<std::string> bad = derive::site_tables_problem(tables, w, history)) {
            return db::Error{db::ErrorCode::corrupt_layer, *bad};
        }
        std::vector<std::int64_t> seeds(sites.size() + derived.value().size(), 0);
        for (std::size_t k = 0; k < layouts.value().size() && k < seeds.size(); ++k) {
            seeds[k] = layouts.value()[k].layout_seed;  // S2: one row per id, in id order
        }
        std::vector<SiteRow> rows;
        rows.reserve(seeds.size());
        for (const db::SiteRow& s : sites) {
            rows.push_back(SiteRow{s.id, s.name, static_cast<int>(s.kind), s.region, s.x, s.y, s.settlement,
                                   s.founder_civ, s.monster, s.origin_year, s.origin_event, s.ended_year,
                                   s.ending_event, static_cast<int>(s.ending), seeds[rows.size()]});
        }
        for (const db::DerivedSiteRow& d : derived.value()) {
            rows.push_back(SiteRow{d.id, std::string(), static_cast<int>(d.kind), d.region, d.x, d.y, d.settlement,
                                   d.founder_civ, 0, d.origin_year, d.origin_event, std::nullopt, 0, 0,
                                   seeds[rows.size()]});
        }
        std::vector<DungeonRow> drows;
        for (const db::DungeonTableRow& d : dungeons.value()) {
            drows.push_back(DungeonRow{d.site, static_cast<int>(d.origin), static_cast<int>(d.inhabitant_type),
                                       d.inhabitant, static_cast<int>(d.goal_type), d.goal, static_cast<int>(d.levels)});
        }
        std::vector<EventSiteRow> lrows;
        for (const db::EventSiteTableRow& l : links.value()) {
            lrows.push_back(EventSiteRow{l.event, l.site, static_cast<int>(l.link)});
        }
        std::vector<PrizeRow> prows;
        for (const db::DungeonPrizeRow& p : prizes.value()) {
            prows.push_back(PrizeRow{p.id, p.site, static_cast<int>(p.kind), static_cast<int>(p.subkind), p.ref,
                                     static_cast<int>(p.quality), p.worth, p.civ, p.figure, p.source_event});
        }
        SiteIndex ix = from_rows(std::move(rows), std::move(drows), std::move(lrows), std::move(prows), w.n);
        ix.has_layouts_ = !layouts.value().empty();
        if (history != nullptr && !derived.value().empty()) {
            const derive::SitesHistoryRows hrows = derive::sites_history_rows(*history);
            const derive::SitesInput in = derive::sites_input_of(*history, hrows, w.seed, w.n);
            ix.resting_ = derive::resting_places(in, derived.value());
            // r3: a tomb's burial settlement from its figure (role 1 its
            // settlement, role 5 none).
            const std::vector<std::int64_t> keys = derive::derived_site_keys(in, derived.value());
            ix.burial_.clear();
            for (std::size_t k = 0; k < derived.value().size(); ++k) {
                const db::DerivedSiteRow& d = derived.value()[k];
                if (d.kind != derive::SITE_KIND_TOMB) {
                    continue;
                }
                const auto f = std::lower_bound(
                    h_figures(*history).begin(), h_figures(*history).end(), keys[k],
                    [](const db::FigureRow& r, std::int64_t id) { return r.id < id; });
                const bool ruler = f != h_figures(*history).end() && f->id == keys[k] && f->role == 1;
                ix.burial_.emplace_back(d.id, ruler ? d.settlement : 0);
            }
        }
        if (history != nullptr) {  // P6-05 15.2
            std::vector<std::array<std::int64_t, 3>> cells;
            for (const db::SettlementRow& s : history->tables.settlements) {
                cells.push_back({s.id, s.x, s.y});
            }
            ix.set_settlement_cells(std::move(cells));
        }
        return ix;
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while reading the sites"};
    }
}

SiteIndex SiteIndex::from_rows(std::vector<SiteRow> rows, std::vector<DungeonRow> dungeons,
                               std::vector<EventSiteRow> links, std::int32_t n) {
    return from_rows(std::move(rows), std::move(dungeons), std::move(links), std::vector<PrizeRow>{}, n);
}

SiteIndex SiteIndex::from_rows(std::vector<SiteRow> rows, std::vector<DungeonRow> dungeons,
                               std::vector<EventSiteRow> links, std::vector<PrizeRow> prizes, std::int32_t n) {
    SiteIndex ix;
    std::stable_sort(prizes.begin(), prizes.end(), [](const PrizeRow& a, const PrizeRow& b) { return a.id < b.id; });
    for (std::size_t k = 0; k < prizes.size(); ++k) {
        ix.prize_by_site_.emplace_back(prizes[k].site, k);
        if (prizes[k].kind == derive::PRIZE_ARTIFACT) {
            ix.artifact_site_.emplace_back(prizes[k].ref, prizes[k].site);
        }
    }
    std::stable_sort(ix.prize_by_site_.begin(), ix.prize_by_site_.end());
    std::stable_sort(ix.artifact_site_.begin(), ix.artifact_site_.end());
    ix.prizes_ = std::move(prizes);
    ix.n_ = n;
    for (const SiteRow& r : rows) {
        if (r.x >= 0 && r.y >= 0 && r.x < n && r.y < n) {
            ix.by_cell_.emplace_back(static_cast<std::int32_t>(r.y * n + r.x), r.id);
        }
        if (r.layout_seed != 0) {
            ix.has_layouts_ = true;
        }
    }
    std::stable_sort(ix.by_cell_.begin(), ix.by_cell_.end());
    for (const SiteRow& r : rows) {  // ascending id
        if (r.kind == 13) {
            ix.burial_.emplace_back(r.id, r.settlement);
        }
    }
    std::stable_sort(ix.burial_.begin(), ix.burial_.end());  // P6-04 audit A6: burial_settlement searches it
    std::stable_sort(links.begin(), links.end(), [](const EventSiteRow& a, const EventSiteRow& b) {
        return std::make_pair(a.event, a.site) < std::make_pair(b.event, b.site);
    });
    for (std::size_t k = 0; k < links.size(); ++k) {
        ix.by_site_.emplace_back(links[k].site, k);
    }
    std::stable_sort(ix.by_site_.begin(), ix.by_site_.end());
    ix.rows_ = std::move(rows);
    ix.dungeons_ = std::move(dungeons);
    ix.links_ = std::move(links);
    return ix;
}

const SiteRow* SiteIndex::row(std::int64_t id) const noexcept {
    const auto it =
        std::lower_bound(rows_.begin(), rows_.end(), id, [](const SiteRow& r, std::int64_t key) { return r.id < key; });
    return it != rows_.end() && it->id == id ? &*it : nullptr;
}

std::vector<std::int64_t> SiteIndex::derived(std::int64_t year) const {
    std::vector<std::int64_t> out;
    for (const SiteRow& r : rows_) {
        if (r.kind >= 11 && r.kind <= 14 && r.origin_year <= year) {
            out.push_back(r.id);
        }
    }
    return out;
}

std::vector<std::int64_t> SiteIndex::at_cell(std::int32_t cell) const {
    std::vector<std::int64_t> out;
    auto it = std::lower_bound(by_cell_.begin(), by_cell_.end(), std::make_pair(cell, std::int64_t{0}));
    for (; it != by_cell_.end() && it->first == cell; ++it) {
        out.push_back(it->second);
    }
    return out;
}

std::vector<std::int64_t> SiteIndex::tombs_at(std::int32_t cell, std::int64_t year) const {
    std::vector<std::int64_t> out;
    for (const std::int64_t id : at_cell(cell)) {
        const SiteRow* r = row(id);
        if (r != nullptr && r->kind == 13 && r->origin_year <= year) {
            out.push_back(id);
        }
    }
    return out;
}

std::int64_t SiteIndex::burial_settlement(std::int64_t site) const {
    const auto it = std::lower_bound(burial_.begin(), burial_.end(), std::make_pair(site, std::int64_t{0}));
    return it != burial_.end() && it->first == site ? it->second : 0;
}

const DungeonRow* SiteIndex::dungeon(std::int64_t site) const noexcept {
    const auto it = std::lower_bound(dungeons_.begin(), dungeons_.end(), site,
                                     [](const DungeonRow& r, std::int64_t key) { return r.site < key; });
    return it != dungeons_.end() && it->site == site ? &*it : nullptr;
}

std::vector<EventSiteRow> SiteIndex::of_event(std::int64_t event) const {
    std::vector<EventSiteRow> out;
    auto it = std::lower_bound(links_.begin(), links_.end(), event,
                               [](const EventSiteRow& r, std::int64_t key) { return r.event < key; });
    for (; it != links_.end() && it->event == event; ++it) {
        out.push_back(*it);
    }
    return out;
}

std::vector<EventSiteRow> SiteIndex::of_site(std::int64_t site) const {
    std::vector<EventSiteRow> out;
    auto it = std::lower_bound(by_site_.begin(), by_site_.end(), std::make_pair(site, std::size_t{0}));
    for (; it != by_site_.end() && it->first == site; ++it) {
        out.push_back(links_[it->second]);
    }
    return out;
}

std::int64_t SiteIndex::battlefield_of(std::int64_t battle) const {
    for (const EventSiteRow& l : of_event(battle)) {
        const SiteRow* r = row(l.site);
        if (r != nullptr && r->kind == 11 && l.link == 1) {
            return r->id;
        }
    }
    return 0;
}

std::optional<std::array<std::int64_t, 2>> SiteIndex::settlement_cell(std::int64_t settlement) const {
    const auto it = std::lower_bound(settlement_cells_.begin(), settlement_cells_.end(), settlement,
                                     [](const std::array<std::int64_t, 3>& c, std::int64_t id) { return c[0] < id; });
    if (it == settlement_cells_.end() || (*it)[0] != settlement) {
        return std::nullopt;
    }
    return std::array<std::int64_t, 2>{(*it)[1], (*it)[2]};
}

void SiteIndex::set_settlement_cells(std::vector<std::array<std::int64_t, 3>> cells) {
    std::stable_sort(cells.begin(), cells.end());
    settlement_cells_ = std::move(cells);
}

std::int64_t SiteIndex::resting_place(std::int64_t figure) const {
    const auto it = std::lower_bound(resting_.begin(), resting_.end(), std::make_pair(figure, std::int64_t{0}));
    return it != resting_.end() && it->first == figure ? it->second : 0;
}

std::vector<const PrizeRow*> SiteIndex::prizes_of(std::int64_t site) const {
    std::vector<const PrizeRow*> out;
    auto it = std::lower_bound(prize_by_site_.begin(), prize_by_site_.end(), std::make_pair(site, std::size_t{0}));
    for (; it != prize_by_site_.end() && it->first == site; ++it) {
        out.push_back(&prizes_[it->second]);
    }
    return out;
}

const PrizeRow* SiteIndex::prize(std::int64_t id) const {
    const auto it = std::lower_bound(prizes_.begin(), prizes_.end(), id,
                                     [](const PrizeRow& r, std::int64_t key) { return r.id < key; });
    return it != prizes_.end() && it->id == id ? &*it : nullptr;
}

std::int64_t SiteIndex::dungeon_of_artifact(std::int64_t artifact) const {
    const auto it =
        std::lower_bound(artifact_site_.begin(), artifact_site_.end(), std::make_pair(artifact, std::int64_t{0}));
    return it != artifact_site_.end() && it->first == artifact ? it->second : 0;
}

std::string_view prize_kind_word(int kind) noexcept {
    switch (kind) {
        case 1: return "artifact";
        case 2: return "hoard";
        case 3: return "item";
        case 4: return "cache";
        default: return "";
    }
}

std::string_view item_class_word(int c) noexcept {
    switch (c) {
        case 1: return "arms";
        case 2: return "armour";
        case 3: return "regalia";
        case 4: return "relic";
        case 5: return "staff";
        default: return "";
    }
}

std::string_view quality_word(int q) noexcept {
    switch (q) {
        case 1: return "fine";
        case 2: return "rare";
        case 3: return "masterwork";
        default: return "";
    }
}

std::string_view cache_word(int k) noexcept {
    switch (k) {
        case 1: return "coin";
        case 2: return "jewels";
        case 3: return "plate";
        case 4: return "ore";
        case 5: return "offerings";
        default: return "";
    }
}

std::string_view site_kind_word(int kind) noexcept {
    switch (kind) {
        case 1: return "lair";
        case 2: return "outpost";
        case 3: return "mine";
        case 4: return "tower";
        case 5: return "shrine";
        case 6: return "temple";
        case 7: return "sanctum";
        case 8: return "guild house";
        case 9: return "order seat";
        case 10: return "harbour";
        case 11: return "battlefield";
        case 12: return "barrow";
        case 13: return "tomb";
        case 14: return "grave";
        case 15: return "ruin";
        case 16: return "den";
        default: return "";
    }
}

std::string_view dungeon_origin_word(int origin) noexcept {
    switch (origin) {
        case 1: return "tomb";
        case 2: return "mine";
        case 3: return "fallen fortress";
        case 4: return "cult sanctum";
        case 5: return "lair";
        default: return "";
    }
}

std::string_view inhabitant_word(int type) noexcept {
    switch (type) {
        case 1: return "monster";
        case 2: return "horror awake";
        case 3: return "horror sealed";
        case 4: return "cult";
        case 5: return "restless dead";
        case 6: return "beasts";
        case 7: return "drawn";
        default: return "";
    }
}

std::string_view goal_word(int type) noexcept {
    switch (type) {
        case 1: return "artifact";
        case 2: return "hoard";
        case 3: return "book";
        case 4: return "seal";
        case 5: return "item";
        case 6: return "cache";
        default: return "";
    }
}

}  // namespace worldgen::inspect
