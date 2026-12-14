#pragma once

// P6-04 integration (docs/specs/p6-04-sites-dungeon-records.md r2): the only file of the P6-04 tests that calls the new
// library API. Compiled only with UNMAPPED_P604_API (p6_04_api.hpp). Bound to the library at integration
// (docs/reviews/p6-04-integration-notes.md). Keep the per-file-state cache of the index (P6-03: a reload per query
// cost a CI timeout).

#include <algorithm>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../p3_01_history_support.hpp"
#include "worldgen/derive/routes.hpp"
#include "worldgen/derive/sites.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/markers.hpp"       // draw_site_markers, MarkerOptions::{battlefields, tombs}
#include "worldgen/inspect/site_index.hpp"    // spec 13

namespace p604api {

namespace ws = worldgen::derive;
namespace wi = worldgen::inspect;

inline p604_f::Tuning from_tuning(const ws::SitesTuning& r) {
    return {{"field_min_cells", r.field_min_cells}, {"field_max_cells", r.field_max_cells}, {"pass_field_cells", r.pass_field_cells},
            {"road_permille", r.road_permille}, {"barrow_min_dead", r.barrow_min_dead}, {"barrow_max_cells", r.barrow_max_cells},
            {"tomb_min_cells", r.tomb_min_cells}, {"tomb_max_cells", r.tomb_max_cells}, {"caster_tomb_max_cells", r.caster_tomb_max_cells},
            {"grave_max_cells", r.grave_max_cells}, {"settlement_gap_cells", r.settlement_gap_cells}, {"fallback_factor", r.fallback_factor}};
}
inline ws::SitesTuning to_tuning(const p604_f::Tuning& t) {
    ws::SitesTuning r;
    r.field_min_cells = t.at("field_min_cells");
    r.field_max_cells = t.at("field_max_cells");
    r.pass_field_cells = t.at("pass_field_cells");
    r.road_permille = t.at("road_permille");
    r.barrow_min_dead = t.at("barrow_min_dead");
    r.barrow_max_cells = t.at("barrow_max_cells");
    r.tomb_min_cells = t.at("tomb_min_cells");
    r.tomb_max_cells = t.at("tomb_max_cells");
    r.caster_tomb_max_cells = t.at("caster_tomb_max_cells");
    r.grave_max_cells = t.at("grave_max_cells");
    r.settlement_gap_cells = t.at("settlement_gap_cells");
    r.fallback_factor = t.at("fallback_factor");
    return r;
}
inline p604_f::Tuning engine_default_tuning() { return from_tuning(ws::SitesTuning{}); }

inline p604_f::Tuning sites_tuning(const wd::ContentSet& content) {
    p604_f::Tuning t = p604_f::shipped_tuning();
    for (const wd::KindContent& k : content.kinds) {
        if (k.kind != "derive") continue;
        for (const wd::Definition& def : k.definitions) {
            if (def.id != "sites") continue;
            for (const p604_f::Field& f : p604_f::fields()) {
                if (const wd::Value* v = def.record.find(f.name); v != nullptr) t[f.name] = v->as_int();
            }
        }
    }
    return t;
}

inline std::vector<std::string> data_messages(const std::string& root) {
    const history_test::Load l = history_test::load_disk(std::filesystem::path(root));
    std::vector<std::string> out;
    if (!l.ok()) {
        for (const auto& e : l.errors) out.push_back(e.message);
    }
    return out;   // `sites_rings` is a named check of the kind's schema (kinds_roads.cpp), so the loader reports it
}

inline I64 engine_layout_seed(std::uint64_t seed, I64 id) { return ws::layout_seed(seed, id); }

// The library's in-memory inputs (ws::SitesInput) built from the port's World; the owner keeps the rows alive.
struct OwnedInputs {
    std::vector<std::int64_t> water, walk, region, elev;
    std::vector<worldgen::db::RegionRow> regions;
    std::vector<worldgen::db::PassRow> passes;
    std::vector<worldgen::db::RoadTableRow> roads;
    std::vector<worldgen::db::EventRow> events;
    std::vector<worldgen::db::EventParticipantRow> parts;
    std::vector<worldgen::db::EventValueRow> values;
    std::vector<worldgen::db::EventCauseRow> causes;
    std::vector<worldgen::db::SettlementRow> settlements;
    std::vector<worldgen::db::SiteRow> sites;
    std::vector<worldgen::db::FigureRow> figures;
    std::vector<worldgen::db::MonsterRow> monsters;
    std::vector<worldgen::db::MonsterKindRow> kinds;
    std::vector<worldgen::db::ArtifactHoldingRow> holdings;
    std::vector<worldgen::db::BookRow> books;
    std::vector<worldgen::db::FactionRow> factions;
    std::vector<worldgen::db::ArtifactRow> artifacts;   // r3 (8.2a)
    std::vector<worldgen::db::GodRow> gods;
    std::vector<worldgen::db::RelationRow> relations;   // the `ruled` rows
    ws::SitesInput in;
};
inline std::unique_ptr<OwnedInputs> to_inputs(const p604_f::World& w);
inline p604_f::Derived engine_derive(const p604_f::World& w, const p604_f::Tuning& t) {
    p604_f::Derived out;
    try {
        const auto o = to_inputs(w);
        const ws::SitesResult r = ws::derive_sites(o->in, to_tuning(t));
        for (const auto& x : r.derived) out.rows.push_back({x.id, x.kind, x.region, x.x, x.y, x.settlement, x.founder_civ, x.origin_year, x.origin_event});
        for (const auto& x : r.layouts) out.layout.push_back({x.site, x.layout_seed});
        for (const auto& x : r.dungeons) out.dungeons.push_back({x.site, x.origin, x.inhabitant_type, x.inhabitant, x.goal_type, x.goal, x.levels});
        for (const auto& x : r.links) out.links.push_back({x.event, x.site, x.link});
        for (std::size_t k = 0; k < r.derived.size(); ++k) {
            out.level[r.derived[k].id] = r.levels[k] < 0 ? std::optional<I64>{} : std::optional<I64>{r.levels[k]};
        }
        out.fallbacks = r.fallbacks;
        for (const auto& [f, fig] : w.figures) out.rest[f] = 0;
        for (const auto& [f, s] : ws::resting_places(o->in, r.derived)) out.rest[f] = s;
    } catch (const worldgen::FatalError& e) {
        out = p604_f::Derived{};
        out.fatal = e.what();
    }
    return out;
}
inline std::optional<p604_f::Placed> engine_place(const p604_f::World& w, const p604_f::Tuning& t, const p604_f::Search& s, std::string& fatal) {
    try {
        const p604_f::Masks m(w, t);
        const auto o = to_inputs(w);
        ws::PlaceMask mask{m.taken, m.near};
        ws::Anchor a;
        a.region = s.R;
        a.x = s.A % w.N;
        a.y = s.A / w.N;
        a.rmin = s.rmin;
        a.rmax = s.rmax;
        a.walk = s.walk;
        a.beach = s.extra == "beach";
        a.factor = s.f == "road" ? 1 : s.f == "rise" ? 2 : 0;
        a.road_year = s.year;
        const ws::Placement r = ws::place_site(o->in, to_tuning(t), mask, s.kind, s.key, a);
        return p604_f::Placed{r.y * w.N + r.x, r.level};
    } catch (const worldgen::FatalError& e) {
        fatal = e.what();
        return std::nullopt;
    }
}

// --- SiteIndex on a world file, loaded once per file state --------------------------------------------------------
struct Loaded {
    std::optional<wi::SiteIndex> index;
    std::string error;
};
inline Loaded load_index(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    if (!opened.ok()) return {std::nullopt, opened.error().message};
    const worldgen::db::WorldReader& r = opened.value();
    std::optional<worldgen::history::LoadedHistory> h;
    if (auto lh = worldgen::history::load_history(r); lh.ok()) h = std::move(lh.value());
    auto idx = wi::SiteIndex::load(r, h ? &*h : nullptr);
    if (!idx.ok()) return {std::nullopt, idx.error().message};
    return {std::move(idx.value()), ""};
}
inline const Loaded& cached_index(const std::string& path) {
    struct Entry {
        std::string path;
        std::uintmax_t size = 0;
        std::filesystem::file_time_type time{};
        Loaded loaded;
    };
    static Entry entry;
    const auto size = std::filesystem::file_size(path);
    const auto time = std::filesystem::last_write_time(path);
    if (entry.path != path || entry.size != size || entry.time != time || (!entry.loaded.index && entry.loaded.error.empty())) {
        entry = Entry{path, size, time, load_index(path)};
    }
    return entry.loaded;
}
inline std::string index_problem(const std::string& path) { return load_index(path).error; }
inline const wi::SiteIndex& idx(const std::string& path) {
    const Loaded& l = cached_index(path);
    REQUIRE_MESSAGE(l.index.has_value(), "SiteIndex::load: " << l.error);
    return *l.index;
}
inline std::vector<IndexRow> index_rows(const std::string& path) {
    std::vector<IndexRow> out;
    for (const wi::SiteRow& r : idx(path).rows()) {
        out.push_back({r.id, r.name, r.kind, r.region, r.x, r.y, r.settlement, r.founder_civ, r.monster, r.origin_year, r.origin_event, r.ended_year,
                       r.ending_event, r.ending, r.layout_seed});
    }
    return out;
}
inline bool index_has_layouts(const std::string& path) { return idx(path).has_layouts(); }
inline std::vector<I64> index_derived(const std::string& path, I64 year) { return idx(path).derived(year); }
inline std::vector<I64> index_at_cell(const std::string& path, std::int32_t cell) { return idx(path).at_cell(cell); }
inline std::optional<p604_f::GRow> index_dungeon(const std::string& path, I64 site) {
    const wi::DungeonRow* r = idx(path).dungeon(site);
    if (r == nullptr) return std::nullopt;
    return p604_f::GRow{r->site, r->origin, r->inhabitant_type, r->inhabitant, r->goal_type, r->goal, r->levels};
}
inline std::vector<p604_f::ERow> to_rows(const std::vector<wi::EventSiteRow>& v) {
    std::vector<p604_f::ERow> out;
    for (const auto& r : v) out.push_back({r.event, r.site, r.link});
    return out;
}
inline std::vector<p604_f::ERow> index_of_event(const std::string& path, I64 event) { return to_rows(idx(path).of_event(event)); }
inline std::vector<p604_f::ERow> index_of_site(const std::string& path, I64 site) { return to_rows(idx(path).of_site(site)); }
inline I64 index_battlefield_of(const std::string& path, I64 battle) { return idx(path).battlefield_of(battle); }
inline I64 index_resting_place(const std::string& path, I64 figure) { return idx(path).resting_place(figure); }

inline bool engine_draw(std::vector<std::uint8_t>& rgb, const std::string& path, std::uint32_t scale, I64 year, bool battlefields, bool tombs) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    const auto n = opened.value().map_size();
    wi::MarkerOptions o;
    o.battlefields = battlefields;
    o.tombs = tombs;
    o.site_groups = false;   // P6-05 15.1: the individual form of P6-04 16.2 (the grouped form is P6-05's)
    try {
        wi::draw_site_markers(rgb, n, n, scale, idx(path), year, o);
    } catch (const worldgen::FatalError&) {
        return false;
    }
    return true;
}
inline bool engine_draw_rows(std::vector<std::uint8_t>& rgb, std::uint32_t width, std::uint32_t height, std::uint32_t scale,
                             const std::vector<p604_f::CanvasRow>& rows, I64 year, bool battlefields, bool tombs) {
    std::vector<wi::SiteRow> sr;
    for (const auto& r : rows) {
        wi::SiteRow x{};
        x.id = r.id;
        x.kind = static_cast<int>(r.kind);
        x.x = r.x;
        x.y = r.y;
        x.origin_year = r.origin_year;
        sr.push_back(x);
    }
    const wi::SiteIndex index = wi::SiteIndex::from_rows(std::move(sr), {}, {}, static_cast<std::int32_t>(width));
    wi::MarkerOptions o;
    o.battlefields = battlefields;
    o.tombs = tombs;
    o.site_groups = false;   // P6-05 15.1: the individual form of P6-04 16.2 (the grouped form is P6-05's)
    try {
        wi::draw_site_markers(rgb, width, height, scale, index, year, o);
    } catch (const worldgen::FatalError&) {
        return false;
    }
    return true;
}
inline std::string word_site_kind(int kind) { return std::string(wi::site_kind_word(kind)); }
inline std::string word_origin(int origin) { return std::string(wi::dungeon_origin_word(origin)); }
inline std::string word_inhabitant(int type) { return std::string(wi::inhabitant_word(type)); }
inline std::string word_goal(int type) { return std::string(wi::goal_word(type)); }

// The library's inputs from the port's World (layers, regions, passes, events with roles, values and causes through
// the compiled catalogue's role and value seqs, settlements, sites, figures, monsters, wake, holdings, books,
// factions, roads with encoded cells).
inline std::unique_ptr<OwnedInputs> to_inputs(const p604_f::World& w) {
    namespace db = worldgen::db;
    auto o = std::make_unique<OwnedInputs>();
    const auto n = static_cast<std::int32_t>(w.N);
    o->water = w.water;
    o->walk = w.walk;
    o->region = w.region;
    o->elev = w.elev;
    for (const auto& [id, b] : w.bounds) {
        db::RegionRow r;
        r.id = id;
        r.x_min = b[0];
        r.y_min = b[1];
        r.x_max = b[2];
        r.y_max = b[3];
        const auto it = w.rseed.find(id);
        if (it != w.rseed.end()) {
            r.seed_x = it->second.first;
            r.seed_y = it->second.second;
        }
        o->regions.push_back(r);
    }
    for (const auto& [id, p] : w.passes) {
        db::PassRow r;
        r.id = id;
        r.col_x = p.col_x;
        r.col_y = p.col_y;
        for (const I64 c : p.path) {
            const auto u = static_cast<std::uint32_t>(c);
            for (unsigned k = 0; k < 4U; ++k) r.path.push_back(static_cast<std::uint8_t>((u >> (8U * k)) & 0xFFU));
        }
        o->passes.push_back(std::move(r));
    }
    for (const p604_f::Road& rd : w.roads) {
        db::RoadTableRow r;
        r.id = rd.id;
        r.kind = rd.kind;
        r.built_year = rd.built;
        r.ended_year = rd.ended;
        r.built_event = rd.event;
        r.trace = rd.trace;
        std::vector<std::int32_t> cells;
        for (const I64 c : rd.cells) cells.push_back(static_cast<std::int32_t>(c));
        r.cells = static_cast<std::int64_t>(cells.size());
        r.points = ws::encode_points(cells, n);
        o->roads.push_back(std::move(r));
    }
    std::sort(o->roads.begin(), o->roads.end(), [](const db::RoadTableRow& a, const db::RoadTableRow& b) { return a.id < b.id; });
    const worldgen::history::EventCatalogue& cat = worldgen::history::compiled_event_catalogue();
    for (const auto& [id, e] : w.events) {
        db::EventRow r;
        r.id = id;
        r.year = e.year;
        r.end_year = e.year;
        r.kind = e.kind;
        r.region = e.region;
        o->events.push_back(r);
        const worldgen::history::KindDef* k = cat.find_id(e.kind);
        REQUIRE_MESSAGE(k != nullptr, "to_inputs: no catalogue kind " << e.kind);
        std::vector<std::pair<I64, I64>> parts;   // (role seq, entity) in role-seq order, the role's order kept
        for (const auto& [name, ids] : e.roles) {
            const worldgen::history::RoleDef* rd = k->find_role(name);
            REQUIRE_MESSAGE(rd != nullptr, "to_inputs: kind " << e.kind << " has no role " << name);
            for (const I64 x : ids) parts.emplace_back(rd->seq, x);
        }
        std::stable_sort(parts.begin(), parts.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        I64 seq = 0;
        for (const auto& [role, x] : parts) o->parts.push_back({id, ++seq, role, 0, x});
        std::vector<std::pair<I64, I64>> vals;
        for (const auto& [name, v] : e.values) {
            const I64 vs = k->value_seq(name);
            REQUIRE_MESSAGE(vs > 0, "to_inputs: kind " << e.kind << " has no value " << name);
            vals.emplace_back(vs, v);
        }
        std::sort(vals.begin(), vals.end());
        for (const auto& [vs, v] : vals) o->values.push_back({id, vs, v});
        for (const I64 c : e.causes) o->causes.push_back({id, c});
    }
    for (const auto& [id, s] : w.settlements) {
        db::SettlementRow r;
        r.id = id;
        r.x = s.x;
        r.y = s.y;
        r.region = s.region;
        r.founded_year = s.founded;
        r.ruined_year = s.ruined;
        r.ruin_event = s.ruin_event;
        r.owner_civ = s.owner;
        r.founder_civ = s.owner;
        r.kind = s.kind;
        r.status = s.ruined ? 3 : 1;
        o->settlements.push_back(std::move(r));
    }
    for (const auto& [id, s] : w.sites) {
        db::SiteRow r;
        r.id = id;
        r.kind = s.kind;
        r.region = s.region;
        r.x = s.x;
        r.y = s.y;
        r.settlement = s.settlement;
        r.founder_civ = s.civ;
        r.monster = s.monster;
        r.origin_year = s.origin_year;
        r.origin_event = s.origin_event;
        o->sites.push_back(std::move(r));
    }
    for (const auto& [id, f] : w.figures) {
        db::FigureRow r;
        r.id = id;
        r.role = f.role;
        r.status = f.status;
        r.civ = f.civ;
        r.died = f.died;
        r.death_event = f.death_event;
        r.death_region = f.death_region;
        r.death_settlement = f.death_settlement;
        o->figures.push_back(std::move(r));
    }
    for (const auto& [id, m] : w.monsters) {
        db::MonsterRow r;
        r.id = id;
        r.kind = m.kind;
        r.lair_site = m.lair;
        r.status = m.status;
        r.hoard = m.hoard;
        o->monsters.push_back(std::move(r));
    }
    for (const auto& [id, wake] : w.wake) {
        db::MonsterKindRow r;
        r.id = id;
        r.wake = wake;
        o->kinds.push_back(std::move(r));
    }
    for (const p604_f::Holding& h : w.holdings) {
        db::ArtifactHoldingRow r;
        r.artifact = h.artifact;
        r.seq = h.seq;
        r.to_year = h.to;
        r.state = h.state;
        r.holder_type = h.type;
        r.holder = h.holder;
        r.region = h.region;
        r.settlement = h.settlement;
        r.site = h.site;
        r.x = h.x;
        r.y = h.y;
        r.event = h.event;
        o->holdings.push_back(r);
    }
    for (const auto& [id, author] : w.books) {
        db::BookRow r;
        r.id = id;
        r.author = author;
        o->books.push_back(std::move(r));
    }
    for (const auto& [id, status] : w.factions) {
        db::FactionRow r;
        r.id = id;
        r.status = status;
        o->factions.push_back(std::move(r));
    }
    for (const auto& [id, god] : w.artifact_god) {   // r3: artifact.god, god.camp and the ruled rows (8.2a)
        db::ArtifactRow r;
        r.id = id;
        r.god = god;
        o->artifacts.push_back(std::move(r));
    }
    for (const auto& [id, camp] : w.god_camp) {
        db::GodRow r;
        r.id = id;
        r.camp = camp;
        o->gods.push_back(std::move(r));
    }
    for (const p604_f::Ruled& u : w.ruled) {
        db::RelationRow r;
        r.a_type = 6;
        r.a_id = u.figure;
        r.b_type = 3;
        r.b_id = u.civ;
        r.kind = "ruled";
        r.since = u.since;
        r.until = u.until;
        r.since_event = u.since_event;
        r.until_event = u.until_event;
        o->relations.push_back(std::move(r));
    }
    ws::SitesInput& in = o->in;
    in.seed = w.seed;
    in.n = n;
    in.end_year = w.E;
    in.water = o->water;
    in.walk_area = o->walk;
    in.region = o->region;
    in.elevation = o->elev;
    in.regions = o->regions;
    in.passes = o->passes;
    in.roads = o->roads;
    in.events = o->events;
    in.event_participants = o->parts;
    in.event_values = o->values;
    in.event_causes = o->causes;
    in.settlements = o->settlements;
    in.sites = o->sites;
    in.figures = o->figures;
    in.monsters = o->monsters;
    in.monster_kinds = o->kinds;
    in.artifact_holdings = o->holdings;
    in.books = o->books;
    in.factions = o->factions;
    in.artifacts = o->artifacts;
    in.gods = o->gods;
    in.relations = o->relations;
    return o;
}

}  // namespace p604api
