// P6-09b 15 and 16: MatterIndex, the one reader path of the matter tables,
// the words of the codes and the rings of render --markers --matter.

#include "worldgen/inspect/matter_index.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <new>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "worldgen/core/error.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/matter.hpp"
#include "worldgen/derive/sites.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/hook_index.hpp"
#include "worldgen/inspect/site_index.hpp"

namespace worldgen::inspect {

namespace {

bool stage_ran(const db::WorldReader& world) {
    const std::vector<std::string> stages = world.stages();
    return std::find(stages.begin(), stages.end(), "matter") != stages.end();
}

template <class T>
std::optional<db::Error> take(db::Result<std::vector<T>> r, std::vector<T>& out) {
    if (!r.ok()) {
        return r.error();
    }
    out = std::move(r).value();
    return std::nullopt;
}

// The stored rows behind the recomputation (spec 2).
struct InputHolder {
    std::vector<db::RegionRow> regions;
    std::vector<db::DerivedSiteRow> derived;
    std::vector<db::DungeonTableRow> dungeons;
    std::vector<db::DungeonPrizeRow> prizes;
    std::vector<db::SpellbookTableRow> spellbooks;
    std::vector<std::pair<std::int64_t, std::int64_t>> resting;
    std::vector<db::ChronicleRow> chronicles;
    std::vector<db::LandMarkTableRow> land_marks;
    std::vector<db::QuestHookRow> hooks;
    std::vector<db::QuestHookParamRow> hook_params;
    std::vector<db::QuestTemplateParamRow> template_params;
    std::vector<db::StructureTableRow> structures;
    std::vector<db::StructureSiteTableRow> structure_sites;
    std::vector<db::EventSiteTableRow> event_sites;
    derive::SitesHistoryRows hrows;
    derive::MatterInput in;
};

std::optional<db::Error> fill(InputHolder& h, const db::WorldReader& world, const history::LoadedHistory& hist,
                              const SiteIndex& sites) {
    if (auto e = take(db::read_region_rows(world), h.regions)) return e;
    if (auto e = take(db::read_derived_site_rows(world), h.derived)) return e;
    if (auto e = take(db::read_dungeon_rows(world), h.dungeons)) return e;
    if (auto e = take(db::read_dungeon_prize_rows(world), h.prizes)) return e;
    if (auto e = take(db::read_spellbook_rows(world), h.spellbooks)) return e;
    if (auto e = take(db::read_chronicle_rows(world), h.chronicles)) return e;
    if (auto e = take(db::read_land_mark_rows(world), h.land_marks)) return e;
    if (auto e = take(db::read_quest_hook_rows(world), h.hooks)) return e;
    if (auto e = take(db::read_quest_hook_param_rows(world), h.hook_params)) return e;
    if (auto e = take(db::read_quest_template_param_rows(world), h.template_params)) return e;
    if (auto e = take(db::read_structure_rows(world), h.structures)) return e;
    if (auto e = take(db::read_structure_site_rows(world), h.structure_sites)) return e;
    if (auto e = take(db::read_event_site_rows(world), h.event_sites)) return e;
    for (const db::FigureRow& f : hist.tables.figures) {  // P6-04's rest(f), as SiteIndex holds it
        const std::int64_t r = sites.resting_place(f.id);
        if (r != 0) {
            h.resting.emplace_back(f.id, r);
        }
    }
    h.hrows = derive::sites_history_rows(hist);
    const history::HistoryTables& t = hist.tables;
    derive::HooksInput& w = h.in.world;
    w.end_year = t.end_year;
    w.regions = h.regions;
    w.races = t.races;
    w.gods = t.gods;
    w.civilizations = t.civilizations;
    w.settlements = t.settlements;
    w.figures = t.figures;
    w.books = t.books;
    w.factions = t.factions;
    w.guild_kinds = t.guild_kinds;
    w.monsters = t.monsters;
    w.monster_kinds = t.monster_kinds;
    w.artifacts = t.artifacts;
    w.artifact_kinds = t.artifact_kinds;
    w.artifact_holdings = t.artifact_holdings;
    w.sites = t.sites;
    w.derived_sites = h.derived;
    w.events = h.hrows.events;
    w.event_participants = h.hrows.event_participants;
    w.event_values = h.hrows.event_values;
    w.event_causes = h.hrows.event_causes;
    w.relations = t.relations;
    w.region_control = t.region_control;
    w.dungeons = h.dungeons;
    w.dungeon_prizes = h.prizes;
    w.spellbooks = h.spellbooks;
    w.resting = h.resting;
    h.in.region_names = t.region_names;
    h.in.chronicles = h.chronicles;
    h.in.land_marks = h.land_marks;
    h.in.quest_hooks = h.hooks;
    h.in.quest_hook_params = h.hook_params;
    h.in.quest_template_params = h.template_params;
    h.in.structures = h.structures;
    h.in.structure_sites = h.structure_sites;
    h.in.event_sites = h.event_sites;
    // meta structures.great (P6-09 17.3; checked by the structures reader) and n.
    const std::optional<std::string> great = world.meta("structures.great");
    const std::optional<std::uint64_t> great_id = great ? db::parse_canonical_u64(*great) : std::nullopt;
    h.in.great_first = great_id ? static_cast<std::int64_t>(*great_id) : 0;
    const std::optional<std::string> size = world.meta(db::META_PARAM_MAP_SIZE);
    const std::optional<std::uint64_t> n = size ? db::parse_canonical_u64(*size) : std::nullopt;
    h.in.map_size = n ? static_cast<std::int64_t>(*n) : 0;
    return std::nullopt;
}

}  // namespace

db::Result<MatterIndex> MatterIndex::load(const db::WorldReader& world, const history::LoadedHistory* history,
                                          const SiteIndex* sites, const HookIndex* hooks) {
    try {
        const bool ran = stage_ran(world);
        std::vector<db::MatterKindRow> kinds;
        std::vector<db::MatterRow> matters;
        std::vector<db::MatterPlaceRow> places;
        std::vector<db::MatterActorRow> actors;
        std::vector<db::MatterEventRow> events;
        std::vector<db::MatterKeyRow> keys;
        std::vector<db::MatterDungeonRow> dungeons;
        std::vector<db::MatterHookRow> links;
        if (auto e = take(db::read_matter_kind_rows(world), kinds)) return *e;
        if (auto e = take(db::read_matter_rows(world), matters)) return *e;
        if (auto e = take(db::read_matter_place_rows(world), places)) return *e;
        if (auto e = take(db::read_matter_actor_rows(world), actors)) return *e;
        if (auto e = take(db::read_matter_event_rows(world), events)) return *e;
        if (auto e = take(db::read_matter_key_rows(world), keys)) return *e;
        if (auto e = take(db::read_matter_dungeon_rows(world), dungeons)) return *e;
        if (auto e = take(db::read_matter_hook_rows(world), links)) return *e;
        const derive::MatterTables tables{kinds, matters, places, actors, events, keys, dungeons, links};
        derive::MatterMeta meta;
        std::optional<InputHolder> holder;
        if (ran) {
            // GM0 cannot fail here; GM1 before the row checks.
            meta = derive::matter_meta_from([&world](const std::string& key) { return world.meta(key); });
            if (meta.bad_key) {
                return db::Error{db::ErrorCode::meta_value_invalid, "meta: " + *meta.bad_key + " is missing or not valid"};
            }
            if (history != nullptr && sites != nullptr && hooks != nullptr) {
                holder.emplace();
                if (std::optional<db::Error> e = fill(*holder, world, *history, *sites)) {
                    return *e;
                }
            }
        }
        try {
            if (const std::optional<std::string> bad =
                    derive::matter_tables_problem(tables, ran, meta, holder ? &holder->in : nullptr)) {
                return db::Error{db::ErrorCode::corrupt_layer, *bad};
            }
        } catch (const FatalError& e) {  // P6-07 10.3: places: ... (and the input order checks)
            const std::string what = e.what();
            return db::Error{db::ErrorCode::corrupt_layer, what.rfind("matter: ", 0) == 0 ? what : "matter: " + what};
        }
        MatterIndex ix;
        ix.ran_ = ran;
        for (const db::MatterKindRow& k : kinds) {
            ix.kinds_.push_back(MatterKindEntry{static_cast<int>(k.id), k.key, k.label});
        }
        for (const db::MatterRow& m : matters) {
            MatterEntry e;
            e.id = static_cast<int>(m.id);
            e.kind = static_cast<int>(m.kind);
            e.state = static_cast<int>(m.state);
            e.floor = static_cast<int>(m.floor);
            e.score = m.score;
            e.subject_type = static_cast<int>(m.subject_type);
            e.subject = m.subject;
            e.title = m.title;
            e.year = m.year;
            e.event = m.event;
            e.origin_event = m.origin_event;
            e.chronicle = m.chronicle;
            ix.rows_.push_back(std::move(e));
        }
        const auto entry = [&ix](std::int64_t matter) -> MatterEntry& {
            return ix.rows_[static_cast<std::size_t>(matter - 1)];  // GM3: ids 1, 2, ...
        };
        for (const db::MatterPlaceRow& p : places) {
            entry(p.matter).places.push_back(MatterPlace{static_cast<int>(p.seq), static_cast<int>(p.role),
                                                         static_cast<int>(p.form), p.site, p.settlement, p.region, p.x,
                                                         p.y, p.structure, static_cast<int>(p.ref_type), p.ref_id});
        }
        for (const db::MatterActorRow& a : actors) {
            entry(a.matter).actors.push_back(
                MatterActor{static_cast<int>(a.seq), static_cast<int>(a.role), static_cast<int>(a.type), a.ref, a.event});
        }
        for (const db::MatterEventRow& v : events) {
            entry(v.matter).events.push_back(MatterEvent{v.event, static_cast<int>(v.role)});
        }
        for (const db::MatterKeyRow& k : keys) {
            entry(k.matter).keys.push_back(MatterKey{static_cast<int>(k.seq), static_cast<int>(k.type), k.ref,
                                                     static_cast<int>(k.cls), static_cast<int>(k.place), k.holder_civ});
        }
        for (const db::MatterHookRow& l : links) {
            entry(l.matter).hooks.emplace_back(l.hook, static_cast<int>(l.tie));
        }
        for (const db::MatterDungeonRow& d : dungeons) {
            ix.dungeons_.push_back(MatterDungeon{d.structure, static_cast<int>(d.matter), static_cast<int>(d.tie)});
        }
        ix.build();
        return ix;
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while reading the great matter"};
    }
}

MatterIndex MatterIndex::from_rows(std::vector<MatterEntry> rows, std::vector<MatterDungeon> dungeons) {
    MatterIndex ix;
    std::stable_sort(rows.begin(), rows.end(), [](const MatterEntry& a, const MatterEntry& b) { return a.id < b.id; });
    std::stable_sort(dungeons.begin(), dungeons.end(),
                     [](const MatterDungeon& a, const MatterDungeon& b) { return a.structure < b.structure; });
    ix.rows_ = std::move(rows);
    ix.dungeons_ = std::move(dungeons);
    ix.ran_ = true;
    ix.build();
    return ix;
}

void MatterIndex::build() {
    by_entity_.clear();
    by_site_.clear();
    by_settlement_.clear();
    for (const MatterEntry& m : rows_) {
        by_entity_.emplace_back(m.subject_type, m.subject, m.id, 0);
        for (const MatterActor& a : m.actors) {
            by_entity_.emplace_back(a.type, a.ref, m.id, a.role);
        }
        for (const MatterPlace& p : m.places) {
            if (p.site != 0) {
                by_site_.emplace_back(p.site, 0, m.id, p.role);
            } else if (p.settlement != 0) {
                by_settlement_.emplace_back(p.settlement, 0, m.id, p.role);
            }
        }
    }
    std::stable_sort(by_entity_.begin(), by_entity_.end());
    std::stable_sort(by_site_.begin(), by_site_.end());
    std::stable_sort(by_settlement_.begin(), by_settlement_.end());
}

const MatterDungeon* MatterIndex::dungeon(std::int64_t structure) const {
    const auto it = std::lower_bound(dungeons_.begin(), dungeons_.end(), structure,
                                     [](const MatterDungeon& d, std::int64_t x) { return d.structure < x; });
    return it != dungeons_.end() && it->structure == structure ? &*it : nullptr;
}

std::vector<std::pair<int, int>> MatterIndex::of_entity(int type, std::int64_t id) const {
    std::vector<std::pair<int, int>> out;
    for (auto it = std::lower_bound(by_entity_.begin(), by_entity_.end(), Key{type, id, 0, 0});
         it != by_entity_.end() && std::get<0>(*it) == type && std::get<1>(*it) == id; ++it) {
        out.emplace_back(std::get<2>(*it), std::get<3>(*it));
    }
    return out;
}

std::vector<std::pair<int, int>> MatterIndex::at_site(std::int64_t site) const {
    std::vector<std::pair<int, int>> out;
    for (auto it = std::lower_bound(by_site_.begin(), by_site_.end(), Key{site, 0, 0, 0});
         site != 0 && it != by_site_.end() && std::get<0>(*it) == site; ++it) {
        out.emplace_back(std::get<2>(*it), std::get<3>(*it));
    }
    return out;
}

std::vector<std::pair<int, int>> MatterIndex::at_settlement(std::int64_t s) const {
    std::vector<std::pair<int, int>> out;
    for (auto it = std::lower_bound(by_settlement_.begin(), by_settlement_.end(), Key{s, 0, 0, 0});
         s != 0 && it != by_settlement_.end() && std::get<0>(*it) == s; ++it) {
        out.emplace_back(std::get<2>(*it), std::get<3>(*it));
    }
    return out;
}

std::string_view matter_kind_word(int kind) noexcept {
    const derive::MatterKind* k = derive::matter_kind(kind);
    return k != nullptr ? k->key : std::string_view();
}

std::string_view matter_state_word(int state) noexcept {
    switch (state) {
        case 1: return "at large";
        case 2: return "contained";
        case 3: return "unredressed";
        default: return "";
    }
}

std::string_view matter_actor_word(int role) noexcept {
    switch (role) {
        case 1: return "threat";
        case 2: return "bearer";
        case 3: return "heir";
        case 4: return "warden";
        case 5: return "witness";
        case 6: return "patron";
        case 7: return "fallen";
        case 8: return "people";
        case 9: return "party";
        default: return "";
    }
}

std::string_view matter_place_word(int role) noexcept {
    switch (role) {
        case 1: return "heart";
        case 2: return "approach";
        case 3: return "stronghold";
        case 4: return "key place";
        case 5: return "record";
        case 6: return "seat";
        case 7: return "scar";
        default: return "";
    }
}

std::string_view matter_tie_word(int tie) noexcept {
    switch (tie) {
        case 1: return "heart";
        case 2: return "holds a key";
        case 3: return "near";
        case 4: return "on its land";
        case 5: return "kin";
        default: return "free";
    }
}

void draw_matter_rings(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height, std::uint32_t scale,
                       const MatterIndex& matters) {
    if (scale < 1U || scale > 16U ||
        rgb.size() != static_cast<std::size_t>(width) * scale * static_cast<std::size_t>(height) * scale * 3U) {
        fatal("draw_matter_rings: the buffer does not fit the image");
    }
    const MatterEntry* m = matters.great();
    if (m == nullptr) {
        return;
    }
    const std::size_t row_bytes = static_cast<std::size_t>(width) * scale * 3U;
    const auto fill_cell = [&](std::int64_t cx, std::int64_t cy) {
        if (cx < 0 || cy < 0 || cx >= static_cast<std::int64_t>(width) || cy >= static_cast<std::int64_t>(height)) {
            return;
        }
        for (std::uint32_t dy = 0; dy < scale; ++dy) {
            for (std::uint32_t dx = 0; dx < scale; ++dx) {
                const std::size_t at = (static_cast<std::size_t>(cy) * scale + dy) * row_bytes +
                                       (static_cast<std::size_t>(cx) * scale + dx) * 3U;
                rgb[at] = MARKER_MATTER.r;
                rgb[at + 1U] = MARKER_MATTER.g;
                rgb[at + 2U] = MARKER_MATTER.b;
            }
        }
    };
    for (auto it = m->places.rbegin(); it != m->places.rend(); ++it) {  // the heart last, above the others
        const std::int64_t r = it->role == derive::MATTER_PLACE_HEART ? 2 : 1;
        for (std::int64_t dy = -r; dy <= r; ++dy) {
            for (std::int64_t dx = -r; dx <= r; ++dx) {
                if (std::max(dx < 0 ? -dx : dx, dy < 0 ? -dy : dy) == r) {  // the square ring at distance r
                    fill_cell(it->x + dx, it->y + dy);
                }
            }
        }
    }
}

}  // namespace worldgen::inspect
