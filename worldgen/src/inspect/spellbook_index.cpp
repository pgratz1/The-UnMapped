// P6-06 9: SpellbookIndex.

#include "worldgen/inspect/spellbook_index.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <new>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "worldgen/db/schema.hpp"
#include "worldgen/derive/sites.hpp"
#include "worldgen/derive/spellbooks.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/site_index.hpp"

namespace worldgen::inspect {

db::Result<SpellbookIndex> SpellbookIndex::load(const db::WorldReader& world, const history::LoadedHistory* history,
                                                const SiteIndex* sites) {
    try {
        db::Result<std::vector<db::SpellbookTableRow>> table = db::read_spellbook_rows(world);
        if (!table.ok()) {
            return table.error();
        }
        const std::vector<db::SpellbookTableRow>& rows = table.value();
        const std::vector<std::string> stages = world.stages();
        derive::SpellbookCheckWorld w;
        w.ran = std::find(stages.begin(), stages.end(), "spellbooks") != stages.end();
        if (!w.ran && !rows.empty()) {  // SP0
            return db::Error{db::ErrorCode::corrupt_layer, "spellbook: rows in a world without spellbooks"};
        }
        if (w.ran) {  // SP1
            w.meta = derive::spellbooks_meta_from([&world](const std::string& key) { return world.meta(key); });
            if (w.meta.bad_key) {
                return db::Error{db::ErrorCode::meta_value_invalid,
                                 "meta: " + *w.meta.bad_key + " is missing or not valid"};
            }
        }
        derive::SitesHistoryRows hrows;
        std::vector<db::DerivedSiteRow> derived;
        std::vector<db::DungeonTableRow> dungeons;
        std::vector<std::pair<std::int64_t, std::int64_t>> tombs;
        std::optional<derive::SpellbooksInput> input;
        if (w.ran && history != nullptr) {
            if (sites == nullptr) {
                return db::Error{db::ErrorCode::corrupt_layer,
                                 "spellbook: the stage ran but no site index was given"};
            }
            db::Result<std::vector<db::DerivedSiteRow>> d = db::read_derived_site_rows(world);
            if (!d.ok()) {
                return d.error();
            }
            derived = std::move(d).value();
            db::Result<std::vector<db::DungeonTableRow>> g = db::read_dungeon_rows(world);
            if (!g.ok()) {
                return g.error();
            }
            dungeons = std::move(g).value();
            hrows = derive::sites_history_rows(*history);
            // P6-04's rest(f), as SiteIndex holds it (derive::resting_places).
            std::vector<std::pair<std::int64_t, std::int64_t>> resting;
            for (const db::FigureRow& f : history->tables.figures) {
                const std::int64_t r = sites->resting_place(f.id);
                if (r != 0) {
                    resting.emplace_back(f.id, r);
                }
            }
            tombs = derive::caster_tombs(resting, history->tables.figures, derived);
            derive::SpellbooksInput in;
            in.books = history->tables.books;
            in.figures = history->tables.figures;
            in.sites = history->tables.sites;
            in.derived_sites = derived;
            in.settlements = history->tables.settlements;
            in.civilizations = history->tables.civilizations;
            in.events = hrows.events;
            in.event_participants = hrows.event_participants;
            in.relations = history->tables.relations;
            in.factions = history->tables.factions;
            in.gods = history->tables.gods;
            in.guild_kinds = history->tables.guild_kinds;
            in.tombs = tombs;
            input = in;
        } else if (w.ran && !rows.empty()) {
            return db::Error{db::ErrorCode::corrupt_layer, "spellbook: the table has rows but no history was given"};
        }
        if (const std::optional<std::string> bad =
                derive::spellbook_tables_problem(rows, w, input ? &*input : nullptr, dungeons)) {
            return db::Error{db::ErrorCode::corrupt_layer, *bad};
        }
        SpellbookIndex ix;
        ix.ran_ = w.ran;
        for (const db::SpellbookTableRow& r : rows) {
            ix.rows_.push_back(SpellbookRow{r.id, r.book, static_cast<int>(r.place), static_cast<int>(r.state), r.site,
                                            r.settlement, r.from_site, r.event});
        }
        ix.build();
        return ix;
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while reading the spellbooks"};
    }
}

SpellbookIndex SpellbookIndex::from_rows(std::vector<SpellbookRow> rows) {
    SpellbookIndex ix;
    std::stable_sort(rows.begin(), rows.end(), [](const SpellbookRow& a, const SpellbookRow& b) { return a.id < b.id; });
    ix.rows_ = std::move(rows);
    ix.ran_ = true;
    ix.build();
    return ix;
}

void SpellbookIndex::build() {
    by_book_.clear();
    by_site_.clear();
    by_settlement_.clear();
    for (std::size_t i = 0; i < rows_.size(); ++i) {
        const SpellbookRow& r = rows_[i];
        by_book_.emplace_back(r.book, r.id, i);
        if (r.site != 0) {
            by_site_.emplace_back(r.site, r.id, i);
        } else {
            by_settlement_.emplace_back(r.settlement, r.id, i);
        }
    }
    std::stable_sort(by_book_.begin(), by_book_.end());
    std::stable_sort(by_site_.begin(), by_site_.end());
    std::stable_sort(by_settlement_.begin(), by_settlement_.end());
}

std::vector<const SpellbookRow*> SpellbookIndex::range(const std::vector<Key>& keys, std::int64_t k) const {
    std::vector<const SpellbookRow*> out;
    for (auto it = std::lower_bound(keys.begin(), keys.end(), Key{k, 0, 0});
         it != keys.end() && std::get<0>(*it) == k; ++it) {
        out.push_back(&rows_[std::get<2>(*it)]);
    }
    return out;
}

std::vector<const SpellbookRow*> SpellbookIndex::of_book(std::int64_t book) const {
    return range(by_book_, book);
}

std::vector<const SpellbookRow*> SpellbookIndex::at_site(std::int64_t site) const {
    return site == 0 ? std::vector<const SpellbookRow*>{} : range(by_site_, site);
}

std::vector<const SpellbookRow*> SpellbookIndex::at_settlement(std::int64_t settlement) const {
    return range(by_settlement_, settlement);
}

std::string_view copy_place_word(int place) noexcept {
    switch (place) {
        case 1: return "written";
        case 2: return "tomb";
        case 3: return "guild";
        case 4: return "lore temple";
        case 5: return "sanctum";
        case 6: return "remnant";
        default: return "";
    }
}

std::string_view copy_state_word(int state) noexcept {
    switch (state) {
        case 1: return "kept";
        case 2: return "left";
        case 3: return "plundered";
        case 4: return "entombed";
        default: return "";
    }
}

}  // namespace worldgen::inspect
