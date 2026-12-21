// P6-07 11 and 12: ChronicleIndex and HookIndex, the one reader path of the
// chronicles and the quest hooks.

#include "worldgen/inspect/hook_index.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <new>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "worldgen/db/schema.hpp"
#include "worldgen/derive/hooks.hpp"
#include "worldgen/derive/sites.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/site_index.hpp"

namespace worldgen::inspect {

namespace {

bool stage_ran(const db::WorldReader& world) {
    const std::vector<std::string> stages = world.stages();
    return std::find(stages.begin(), stages.end(), "hooks") != stages.end();
}

// The rows of 3 behind both checks, read from the world and the loaded history.
struct InputHolder {
    std::vector<db::RegionRow> regions;
    std::vector<db::DerivedSiteRow> derived;
    std::vector<db::RoadTableRow> roads;
    std::vector<db::DungeonTableRow> dungeons;
    std::vector<db::DungeonPrizeRow> prizes;
    std::vector<db::SpellbookTableRow> spellbooks;
    std::vector<std::pair<std::int64_t, std::int64_t>> resting;
    std::vector<derive::HookTemplateData> templates;
    std::vector<db::CreatureKindTableRow> creature_kinds;    // [r2] P6-08a 12a.4
    std::vector<db::CreaturePlaceTableRow> creature_places;
    derive::SitesHistoryRows hrows;
    derive::HooksInput in;
};

template <class T>
std::optional<db::Error> take(db::Result<std::vector<T>> r, std::vector<T>& out) {
    if (!r.ok()) {
        return r.error();
    }
    out = std::move(r).value();
    return std::nullopt;
}

std::optional<db::Error> fill(InputHolder& h, const db::WorldReader& world, const history::LoadedHistory& hist,
                              const SiteIndex& sites) {
    if (auto e = take(db::read_region_rows(world), h.regions)) return e;
    if (auto e = take(db::read_derived_site_rows(world), h.derived)) return e;
    if (auto e = take(db::read_road_rows(world), h.roads)) return e;
    if (auto e = take(db::read_dungeon_rows(world), h.dungeons)) return e;
    if (auto e = take(db::read_dungeon_prize_rows(world), h.prizes)) return e;
    if (auto e = take(db::read_spellbook_rows(world), h.spellbooks)) return e;
    if (auto e = take(db::read_creature_kind_rows(world), h.creature_kinds)) return e;
    if (auto e = take(db::read_creature_place_rows(world), h.creature_places)) return e;
    std::vector<db::QuestTemplateRow> trows;
    if (auto e = take(db::read_quest_template_rows(world), trows)) return e;
    for (const db::QuestTemplateRow& t : trows) {
        h.templates.push_back(derive::HookTemplateData{static_cast<int>(t.id), t.title, t.form, t.cap});
    }
    for (const db::FigureRow& f : hist.tables.figures) {  // P6-04's rest(f), as SiteIndex holds it
        const std::int64_t r = sites.resting_place(f.id);
        if (r != 0) {
            h.resting.emplace_back(f.id, r);
        }
    }
    h.hrows = derive::sites_history_rows(hist);
    derive::HooksInput& in = h.in;
    const history::HistoryTables& t = hist.tables;
    in.end_year = t.end_year;
    in.regions = h.regions;
    in.races = t.races;
    in.gods = t.gods;
    in.civilizations = t.civilizations;
    in.settlements = t.settlements;
    in.figures = t.figures;
    in.books = t.books;
    in.factions = t.factions;
    in.guild_kinds = t.guild_kinds;
    in.monsters = t.monsters;
    in.monster_kinds = t.monster_kinds;
    in.artifacts = t.artifacts;
    in.artifact_kinds = t.artifact_kinds;
    in.artifact_holdings = t.artifact_holdings;
    in.sites = t.sites;
    in.derived_sites = h.derived;
    in.events = h.hrows.events;
    in.event_participants = h.hrows.event_participants;
    in.event_values = h.hrows.event_values;
    in.event_causes = h.hrows.event_causes;
    in.relations = t.relations;
    in.region_control = t.region_control;
    in.roads = h.roads;
    in.dungeons = h.dungeons;
    in.dungeon_prizes = h.prizes;
    in.spellbooks = h.spellbooks;
    in.resting = h.resting;
    in.templates = h.templates;
    in.creature_kinds = h.creature_kinds;
    in.creature_places = h.creature_places;
    return std::nullopt;
}

ChronicleEntry entry_of(const db::ChronicleRow& r) {
    return ChronicleEntry{r.id, static_cast<int>(r.kind), static_cast<int>(r.subject_type), r.subject, r.from_year,
                          r.to_year, r.events, static_cast<int>(r.state), r.site, r.settlement, r.from_site, r.event};
}

db::ChronicleRow row_of(const ChronicleEntry& e) {
    return db::ChronicleRow{e.id,   e.kind, e.subject_type, e.subject,    e.from_year, e.to_year,
                            e.events, e.state, e.site,      e.settlement, e.from_site, e.event};
}

struct Loaded {
    ChronicleIndex chronicles;
    std::vector<db::ChronicleRow> rows;
    derive::HookCheckWorld w;
};

db::Result<Loaded> load_chronicles(const db::WorldReader& world, const InputHolder* holder) {
    db::Result<std::vector<db::ChronicleRow>> table = db::read_chronicle_rows(world);
    if (!table.ok()) {
        return table.error();
    }
    Loaded out;
    out.rows = std::move(table).value();
    out.w.ran = stage_ran(world);
    if (!out.w.ran && !out.rows.empty()) {  // C0 before C1
        return db::Error{db::ErrorCode::corrupt_layer, "chronicle: rows in a world without hooks"};
    }
    if (out.w.ran) {  // C1
        out.w.meta = derive::hooks_meta_from([&world](const std::string& key) { return world.meta(key); });
        if (out.w.meta.bad_tuning_key) {
            return db::Error{db::ErrorCode::meta_value_invalid,
                             "meta: " + *out.w.meta.bad_tuning_key + " is missing or not valid"};
        }
    }
    if (out.w.ran && holder == nullptr && !out.rows.empty()) {
        return db::Error{db::ErrorCode::corrupt_layer, "chronicle: the table has rows but no history was given"};
    }
    if (const std::optional<std::string> bad =
            derive::chronicle_tables_problem(out.rows, out.w, holder != nullptr ? &holder->in : nullptr)) {
        return db::Error{db::ErrorCode::corrupt_layer, *bad};
    }
    std::vector<ChronicleEntry> entries;
    for (const db::ChronicleRow& r : out.rows) {
        entries.push_back(entry_of(r));
    }
    out.chronicles = ChronicleIndex::from_rows(std::move(entries));
    if (!out.w.ran) {
        out.chronicles = ChronicleIndex{};
    }
    return out;
}

}  // namespace

// --- ChronicleIndex --------------------------------------------------------------------------

db::Result<ChronicleIndex> ChronicleIndex::load(const db::WorldReader& world, const history::LoadedHistory* history,
                                                const SiteIndex* sites) {
    try {
        std::optional<InputHolder> holder;
        if (stage_ran(world) && history != nullptr && sites != nullptr) {
            holder.emplace();
            if (std::optional<db::Error> e = fill(*holder, world, *history, *sites)) {
                return *e;
            }
        }
        db::Result<Loaded> l = load_chronicles(world, holder ? &*holder : nullptr);
        if (!l.ok()) {
            return l.error();
        }
        return std::move(l).value().chronicles;
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while reading the chronicles"};
    }
}

ChronicleIndex ChronicleIndex::from_rows(std::vector<ChronicleEntry> rows) {
    ChronicleIndex ix;
    std::stable_sort(rows.begin(), rows.end(),
                     [](const ChronicleEntry& a, const ChronicleEntry& b) { return a.id < b.id; });
    ix.rows_ = std::move(rows);
    ix.ran_ = true;
    ix.build();
    return ix;
}

void ChronicleIndex::build() {
    by_site_.clear();
    by_settlement_.clear();
    for (std::size_t i = 0; i < rows_.size(); ++i) {
        const ChronicleEntry& r = rows_[i];
        if (r.site != 0) {
            by_site_.emplace_back(r.site, r.id, i);
        } else {
            by_settlement_.emplace_back(r.settlement, r.id, i);
        }
    }
    std::stable_sort(by_site_.begin(), by_site_.end());
    std::stable_sort(by_settlement_.begin(), by_settlement_.end());
}

std::vector<const ChronicleEntry*> ChronicleIndex::range(const std::vector<Key>& keys, std::int64_t k) const {
    std::vector<const ChronicleEntry*> out;
    for (auto it = std::lower_bound(keys.begin(), keys.end(), Key{k, 0, 0}); it != keys.end() && std::get<0>(*it) == k;
         ++it) {
        out.push_back(&rows_[std::get<2>(*it)]);
    }
    return out;
}

const ChronicleEntry* ChronicleIndex::of_subject(int kind, std::int64_t subject) const {
    for (const ChronicleEntry& r : rows_) {  // at most two rows per subject; rows ascend (kind, subject)
        if (r.kind == kind && r.subject == subject) {
            return &r;
        }
    }
    return nullptr;
}

std::vector<const ChronicleEntry*> ChronicleIndex::at_site(std::int64_t site) const {
    return site == 0 ? std::vector<const ChronicleEntry*>{} : range(by_site_, site);
}

std::vector<const ChronicleEntry*> ChronicleIndex::at_settlement(std::int64_t s) const {
    return range(by_settlement_, s);
}

// --- HookIndex -------------------------------------------------------------------------------

db::Result<HookIndex> HookIndex::load(const db::WorldReader& world, const history::LoadedHistory* history,
                                      const SiteIndex* sites, const RoadIndex* roads,
                                      const SpellbookIndex* spellbooks) {
    try {
        const bool ran = stage_ran(world);
        std::optional<InputHolder> holder;
        if (ran && history != nullptr && sites != nullptr) {
            holder.emplace();
            if (std::optional<db::Error> e = fill(*holder, world, *history, *sites)) {
                return *e;
            }
        }
        db::Result<Loaded> l = load_chronicles(world, holder ? &*holder : nullptr);
        if (!l.ok()) {
            return l.error();
        }
        Loaded& lc = l.value();
        std::vector<db::QuestTemplateRow> trows;
        std::vector<db::QuestTemplateParamRow> tprows;
        std::vector<db::QuestHookRow> hrows;
        std::vector<db::QuestHookParamRow> prows;
        if (auto e = take(db::read_quest_template_rows(world), trows)) return *e;
        if (auto e = take(db::read_quest_template_param_rows(world), tprows)) return *e;
        if (auto e = take(db::read_quest_hook_rows(world), hrows)) return *e;
        if (auto e = take(db::read_quest_hook_param_rows(world), prows)) return *e;
        const derive::HookTables tables{trows, tprows, hrows, prows};
        if (!ran && (!trows.empty() || !tprows.empty() || !hrows.empty() || !prows.empty())) {  // H0 before H1
            return db::Error{db::ErrorCode::corrupt_layer, "quest_hook: rows in a world without hooks"};
        }
        if (ran && lc.w.meta.bad_count_key) {  // H1
            return db::Error{db::ErrorCode::meta_value_invalid,
                             "meta: " + *lc.w.meta.bad_count_key + " is missing or not valid"};
        }
        const bool indexes = roads != nullptr && spellbooks != nullptr;
        if (ran && !hrows.empty() && (!holder || !indexes)) {
            return db::Error{db::ErrorCode::corrupt_layer, "quest_hook: the table has rows but no history was given"};
        }
        if (const std::optional<std::string> bad =
                derive::hook_tables_problem(tables, lc.w, holder ? &holder->in : nullptr, lc.rows)) {
            return db::Error{db::ErrorCode::corrupt_layer, *bad};
        }
        HookIndex ix;
        ix.ran_ = ran;
        ix.chronicles_ = std::move(lc.chronicles);
        for (const db::QuestTemplateRow& t : trows) {
            ix.templates_.push_back(TemplateEntry{static_cast<int>(t.id), t.key, t.title, t.form,
                                                  static_cast<int>(t.cls), static_cast<int>(t.target_type),
                                                  static_cast<int>(t.cap)});
        }
        std::size_t p = 0;
        for (const db::QuestHookRow& r : hrows) {
            HookEntry e{r.id,         static_cast<int>(r.templ), static_cast<int>(r.giver_type), r.giver_id,
                        static_cast<int>(r.target_type), r.target_id, r.site, r.settlement, r.region, r.x, r.y,
                        r.year,       r.event,  r.fallback == 1, r.floor == 1, {}};
            const derive::HookTemplate* t = derive::hook_template(e.templ);
            for (; p < prows.size() && prows[p].hook == r.id; ++p) {
                const auto s = static_cast<std::size_t>(prows[p].seq - 1);
                e.params.push_back(HookParam{std::string(t->params[s].key), static_cast<int>(t->params[s].type),
                                             prows[p].value});
            }
            ix.rows_.push_back(std::move(e));
        }
        ix.build();
        return ix;
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while reading the quest hooks"};
    }
}

HookIndex HookIndex::from_rows(std::vector<TemplateEntry> templates, std::vector<HookEntry> rows,
                               ChronicleIndex chronicles) {
    HookIndex ix;
    std::stable_sort(templates.begin(), templates.end(),
                     [](const TemplateEntry& a, const TemplateEntry& b) { return a.id < b.id; });
    std::stable_sort(rows.begin(), rows.end(), [](const HookEntry& a, const HookEntry& b) { return a.id < b.id; });
    ix.templates_ = std::move(templates);
    ix.rows_ = std::move(rows);
    ix.chronicles_ = std::move(chronicles);
    ix.ran_ = true;
    ix.build();
    return ix;
}

void HookIndex::build() {
    by_entity_.clear();
    by_site_.clear();
    std::vector<db::ChronicleRow> ch;
    for (const ChronicleEntry& e : chronicles_.rows()) {
        ch.push_back(row_of(e));
    }
    for (std::size_t i = 0; i < rows_.size(); ++i) {
        const HookEntry& r = rows_[i];
        std::vector<std::pair<std::int64_t, std::int64_t>> ents = {{r.giver_type, r.giver_id},
                                                                   {r.target_type, r.target_id}};
        std::vector<std::int64_t> values;
        for (const HookParam& p : r.params) {
            values.push_back(p.value);
            if (p.type != 0 && p.type != derive::PARAM_TYPE_BOOK && p.type != derive::PARAM_TYPE_COPY && p.value != 0) {
                ents.emplace_back(p.type, p.value);
            }
        }
        std::stable_sort(ents.begin(), ents.end());
        ents.erase(std::unique(ents.begin(), ents.end()), ents.end());
        for (const auto& [type, id] : ents) {
            by_entity_.emplace_back(type, id, r.id, i);
        }
        db::QuestHookRow q;
        q.templ = r.templ;
        q.target_type = r.target_type;
        q.target_id = r.target_id;
        q.site = r.site;
        for (const std::int64_t s : derive::hook_points_at(q, values, ch)) {
            by_site_.emplace_back(s, 0, r.id, i);
        }
    }
    std::stable_sort(by_entity_.begin(), by_entity_.end());
    std::stable_sort(by_site_.begin(), by_site_.end());
}

std::vector<const HookEntry*> HookIndex::of_template(int templ) const {
    std::vector<const HookEntry*> out;
    for (const HookEntry& r : rows_) {  // rows ascend by template (9.2)
        if (r.templ == templ) {
            out.push_back(&r);
        }
    }
    return out;
}

std::vector<const HookEntry*> HookIndex::of_entity(int type, std::int64_t id) const {
    std::vector<const HookEntry*> out;
    for (auto it = std::lower_bound(by_entity_.begin(), by_entity_.end(), Key{type, id, 0, 0});
         it != by_entity_.end() && std::get<0>(*it) == type && std::get<1>(*it) == id; ++it) {
        out.push_back(&rows_[std::get<3>(*it)]);
    }
    return out;
}

std::vector<const HookEntry*> HookIndex::at_site(std::int64_t site) const {
    std::vector<const HookEntry*> out;
    for (auto it = std::lower_bound(by_site_.begin(), by_site_.end(), Key{site, 0, 0, 0});
         it != by_site_.end() && std::get<0>(*it) == site; ++it) {
        out.push_back(&rows_[std::get<3>(*it)]);
    }
    return out;
}

std::string_view chronicle_kind_word(int kind) noexcept {
    switch (kind) {
        case 1: return "annals";
        case 2: return "roll of battles";
        default: return "";
    }
}

std::string_view chronicle_state_word(int state) noexcept {
    switch (state) {
        case 1: return "kept";
        case 2: return "left";
        case 3: return "plundered";
        case 4: return "carried";
        default: return "";
    }
}

std::string_view hook_class_word(int cls) noexcept {
    switch (cls) {
        case 1: return "ready";
        case 2: return "tension";
        case 3: return "prize talk";
        default: return "";
    }
}

}  // namespace worldgen::inspect
