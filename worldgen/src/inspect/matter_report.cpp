// P6-09b 17, amended by P6-09e 18: the block [great_matter] of the world
// report v23 and the dossier of `report --matter`, both through MatterIndex
// (the one reader path).
//
// The dossier, part of the cross-platform text contract. For each matter in
// rank order (a blank line between two):
//   great matter: <title>            (rank 1; "lesser matter <rank>: <title>" after)
//   <label>; <state word>; score <S>[; floor <f>]      (floor only when > 0)
//   sides:
//     <n>. <lead> wants to <want word> <object>; voice: <figure | none>; opens <opening>; court: <place | none>[; the dark party]
//   rumours:
//     <settlement>: <of the matter | of side <n>>, <source word>; points at <entity>
//   actors:
//     <role word>: <entity>[, <stance word> <toward>[, opposed in this matter]][; side <n> | ; uncommitted][; wants to <want word> <object>]
//   places:
//     <place word>: <place> at (<x>, <y>)[; of <entity>]
//   events:
//     <year>: <sentence of render_event>
//   endings:
//     <n>. <outcome word> <object>[; to <gainer>][; <loser> loses][; sealed | ; loosed]; favoured by <actors, actor order, ", " between | no one>
//   keys:                            (rank 1)
//     <class word>: <thing> at <place>[; held by <realm>]; <reason word>[ <entity>]
//   great dungeons:                  (rank 1; every row of matter_dungeon)
//     <owner site>: <tie word>[ (lesser matter <rank>)]
//   hooks:
//     <template title>: <giver> -> <target>
//   crosses:                         (rank 1; every row of matter_link with a = 1)
//     <title of matter b>: <link word> <entity | template title of the hook>
// <opening> is "by standing with <opener> (<service>)" for a realm or a
// faction opener, "by winning over <figure> (<service>)" for a figure
// opener and "cannot be joined" for none; <service> is the service word,
// then ": <entity>" when the service has an object, or ": <template title>"
// when it has a hook. "; uncommitted" is written for a realm or a faction of
// side 0 only. ", opposed in this matter" follows "ally of" when the actor
// and the lead it is an ally of lead two opposed sides (lead ruling L-E9).
// Want and outcome 12 are written "wake" in a matter of kind scourge and
// "unleash" otherwise (lead ruling L-E10).
// The wording of P6-09e r3 18.1 (print only; matter_index.hpp holds it for
// the viewer too): W1 a realm that would keep itself reads "keep its
// vassals" (kind dominion) or "keep what it holds", and on an ending line
// "<realm> keeps its vassals" / "<realm> keeps what it holds" in place of
// "<outcome word> <object>"; on an actor line only for the realm itself.
// W2 a people as an object or a rumour's pointer in a last refuge is printed
// as its heir realm, and with the want keep as "leave <realm> as it is".
// W3 the tail of an ending is by seal and object type: "; sealed" or
// "; loosed" for a monster, site, artifact or structure, "; hidden" or
// "; exposed" for a faction, none otherwise. W4 a key whose head carries
// "held by <realm>" omits the reason "held by" of the same holder, and
// writes "in the keeping of <entity>" for another. W5 the state word of
// state 1 is "asleep" in a horror_awake or scourge matter whose monster
// sleeps. W7 a side with co-leads prints "<lead> with <co-leads, ", "
// between>" in place of the lead.
// An entity is written as the history report writes it: "<name> (<tag>)" with
// the tags ra, g, c, s, rg, f, fa, m, si, ar and the id, or the tag alone when
// it has no name; a derived site is "<kind word> (si<id>)"; a chronicle is
// "<kind word> (ch<id>)", a lesser item "item (pz<id>)", a copy "copy
// (cp<id>)", a road "road (rd<id>)", a creature place "creatures (cr<id>)".

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <new>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/core/error.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/hooks.hpp"
#include "worldgen/derive/matter.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/history_report.hpp"
#include "worldgen/inspect/hook_index.hpp"
#include "worldgen/inspect/matter_index.hpp"
#include "worldgen/inspect/report.hpp"
#include "worldgen/inspect/route_index.hpp"
#include "worldgen/inspect/site_index.hpp"
#include "worldgen/inspect/spellbook_index.hpp"
#include "worldgen/inspect/structure_index.hpp"

namespace worldgen::inspect {

namespace {

bool stage_ran(const db::WorldReader& world) {
    const std::vector<std::string> stages = world.stages();
    return std::find(stages.begin(), stages.end(), "matter") != stages.end();
}

std::string num(std::int64_t v) {
    return db::format_i64(v);
}

// Everything the two texts read, loaded through the readers in their order
// (15: HookIndex, SiteIndex and the structure tables first, their first
// error unchanged).
struct Loaded {
    history::LoadedHistory history;
    SiteIndex sites;
    HookIndex hooks;
    StructureIndex structures;
    MatterIndex matters;
};

db::Result<Loaded> load_all(const db::WorldReader& world) {
    db::Result<history::LoadedHistory> loaded = history::load_history(world);
    if (!loaded.ok()) {
        return loaded.error();
    }
    Loaded out;
    out.history = std::move(loaded).value();
    db::Result<SiteIndex> sites = SiteIndex::load(world, &out.history);
    if (!sites.ok()) {
        return sites.error();
    }
    out.sites = std::move(sites).value();
    db::Result<RoadIndex> roads = RoadIndex::load(world, &out.history);
    if (!roads.ok()) {
        return roads.error();
    }
    db::Result<SpellbookIndex> books = SpellbookIndex::load(world, &out.history, &out.sites);
    if (!books.ok()) {
        return books.error();
    }
    db::Result<HookIndex> hooks = HookIndex::load(world, &out.history, &out.sites, &roads.value(), &books.value());
    if (!hooks.ok()) {
        return hooks.error();
    }
    out.hooks = std::move(hooks).value();
    db::Result<StructureIndex> structures = StructureIndex::load(world, &out.history);
    if (!structures.ok()) {
        return structures.error();
    }
    out.structures = std::move(structures).value();
    db::Result<MatterIndex> matters = MatterIndex::load(world, &out.history, &out.sites, &out.hooks);
    if (!matters.ok()) {
        return matters.error();
    }
    out.matters = std::move(matters).value();
    return out;
}

template <class Values>
std::string slashed(const Values& values, std::size_t from) {
    std::string s;
    for (std::size_t i = from; i < values.size(); ++i) {
        s += (i == from ? "" : "/") + num(values[i]);
    }
    return s;
}

constexpr std::array<std::string_view, 10> PREFIX = {"ra", "g", "c", "s", "rg", "f", "fa", "m", "si", "ar"};

struct Namer {
    const Loaded& l;

    // Lead ruling L-B19 (print only): the name an unnamed ruin or grave is
    // known by: a derived ruin's (kind 15) settlement; a grave's (kind 14)
    // figure, the first by id resting there (P6-04 7.1), else the figure of
    // its origin event. Empty when history names none.
    [[nodiscard]] std::string owner_name(const SiteRow& s) const {
        const history::HistoryView& v = l.history.view;
        std::int64_t figure = 0;
        if (s.kind == 15) {
            const std::string* name = s.settlement != 0 ? v.name(history::EntityType::settlement, s.settlement) : nullptr;
            return name != nullptr ? *name : std::string();
        }
        if (s.kind != 14) {
            return {};
        }
        for (const db::FigureRow& f : l.history.tables.figures) {  // ascending id
            if (l.sites.resting_place(f.id) == s.id) {
                figure = f.id;
                break;
            }
        }
        if (figure == 0) {
            const history::HistoryView::Event* e = v.event(s.origin_event);
            const history::KindDef* k = e != nullptr ? v.catalogue().find_id(e->row.kind) : nullptr;
            const history::RoleDef* r = k != nullptr ? k->find_role("figure") : nullptr;
            if (r != nullptr) {
                for (const auto& p : e->participants) {
                    if (p.role == r->seq) {
                        figure = p.entity_id;
                        break;
                    }
                }
            }
        }
        const std::string* name = figure != 0 ? v.name(history::EntityType::figure, figure) : nullptr;
        return name != nullptr ? *name : std::string();
    }

    [[nodiscard]] std::string entity(std::int64_t type, std::int64_t id) const {
        if (type >= 1 && type <= 10) {
            const std::string tag = std::string(PREFIX[static_cast<std::size_t>(type - 1)]) + num(id);
            const std::optional<history::EntityType> t = history::entity_type_from_code(type);
            const history::HistoryView& v = l.history.view;
            const std::string* name = !t ? nullptr
                                      : *t == history::EntityType::region
                                          ? v.region_name_at_year(id, l.history.tables.end_year)
                                          : v.name(*t, id);
            if (name != nullptr && !name->empty()) {
                return escape_history_text(*name) + " (" + tag + ")";
            }
            if (type == 9) {
                const SiteRow* s = l.sites.row(id);
                const std::string of = s != nullptr ? owner_name(*s) : std::string();
                if (!of.empty()) {  // L-B19: "the ruin of <settlement>", "the grave of <figure>"
                    return "the " + std::string(site_kind_word(s->kind)) + " of " + escape_history_text(of) + " (" + tag +
                           ")";
                }
                if (s != nullptr && !site_kind_word(s->kind).empty()) {
                    return std::string(site_kind_word(s->kind)) + " (" + tag + ")";
                }
            }
            return tag;
        }
        switch (type) {
            case derive::HOOK_TYPE_ROAD: return "road (rd" + num(id) + ")";
            case derive::HOOK_TYPE_CHRONICLE: {
                std::string_view word = "chronicle";
                for (const ChronicleEntry& k : l.hooks.chronicles().rows()) {
                    if (k.id == id) {
                        word = chronicle_kind_word(k.kind);
                    }
                }
                return std::string(word) + " (ch" + num(id) + ")";
            }
            case derive::HOOK_TYPE_CREATURE: return "creatures (cr" + num(id) + ")";
            case derive::PARAM_TYPE_EVENT: return "e" + num(id);
            case derive::PARAM_TYPE_PRIZE: return "item (pz" + num(id) + ")";
            case derive::PARAM_TYPE_COPY: return "copy (cp" + num(id) + ")";
            case derive::TYPE_STRUCTURE: return "x" + num(id);
            default: return "t" + num(type) + ":" + num(id);
        }
    }

    [[nodiscard]] std::string place(const MatterPlace& p) const {
        if (p.site != 0) {
            return entity(9, p.site);
        }
        if (p.settlement != 0) {
            return entity(4, p.settlement);
        }
        return entity(5, p.region);
    }
};

// 9.4 over two stored sides.
bool sides_opposed(const MatterEntry& m, const MatterSide& s, const MatterSide& t) {
    using Ref = std::pair<std::int64_t, std::int64_t>;
    Ref heart{0, 0};
    if (!m.places.empty()) {
        const MatterPlace& h = m.places.front();
        heart = h.form == derive::MATTER_FORM_SITE         ? Ref{9, h.site}
                : h.form == derive::MATTER_FORM_SETTLEMENT ? Ref{4, h.settlement}
                                                           : Ref{5, h.region};
    }
    const Ref subject{m.subject_type, m.subject};
    const auto prize = [&](const Ref& r) { return r == subject || r == heart; };
    const Ref os{s.want_type, s.want_ref}, ot{t.want_type, t.want_ref};
    return (os == ot || (prize(os) && prize(ot))) && derive::matter_opposed(s.want, t.want);
}

std::string_view key_class_word(int cls) {
    switch (cls) {
        case 1: return "bound";
        case 2: return "great";
        case 3: return "floor";
        default: return "";
    }
}

}  // namespace

db::Result<std::string> great_matter_section(const db::WorldReader& world) {
    try {
        if (!stage_ran(world)) {  // GM0 with no history needed
            db::Result<MatterIndex> none = MatterIndex::load(world, nullptr, nullptr, nullptr);
            if (!none.ok()) {
                return none.error();
            }
            return std::string();
        }
        db::Result<Loaded> all = load_all(world);
        if (!all.ok()) {
            return all.error();
        }
        const Loaded& l = all.value();
        const derive::MatterMeta meta =
            derive::matter_meta_from([&world](const std::string& key) { return world.meta(key); });
        const derive::MatterCounts& c = meta.counts;
        const MatterEntry* m = l.matters.great();
        std::string out = "[great_matter]\n";
        const auto line = [&out](std::string_view key, const std::string& value) {
            out += std::string(key) + " =" + (value.empty() ? "" : " " + value) + "\n";
        };
        std::array<std::int64_t, derive::MATTER_PLACE_COUNT + 1> places{};
        std::array<std::int64_t, derive::MATTER_ROLE_COUNT + 1> actors{};
        std::array<std::int64_t, 12> rules{};
        std::array<std::int64_t, 13> outcomes{};
        std::array<std::int64_t, 4> openers{};  // types 3, 7, 6, 0
        std::array<std::int64_t, 8> services{};
        std::array<std::int64_t, 11> stances{};
        std::array<std::int64_t, 9> reasons{};
        std::array<std::int64_t, 4> sources{};
        std::int64_t uncommitted = 0, lesser_full = 0;
        std::array<std::int64_t, 4> classes{};
        std::array<std::int64_t, 4> ties{};
        std::set<std::int64_t> regions, realms, holders;
        if (m != nullptr) {
            for (const MatterPlace& p : m->places) {
                ++places[static_cast<std::size_t>(p.role)];
                regions.insert(p.region);
            }
            for (const MatterActor& a : m->actors) {
                ++actors[static_cast<std::size_t>(a.role)];
                if (a.type == 3) {
                    realms.insert(a.ref);
                }
            }
            for (const MatterKey& k : m->keys) {
                ++classes[static_cast<std::size_t>(k.cls)];
                if (k.holder_civ != 0) {
                    holders.insert(k.holder_civ);
                }
            }
            for (const auto& [hook, tie] : m->hooks) {
                ++ties[static_cast<std::size_t>(tie)];
            }
            for (const MatterActor& a : m->actors) {
                ++stances[static_cast<std::size_t>(a.stance)];
                uncommitted += a.side == 0 && (a.type == 3 || a.type == 7) ? 1 : 0;
            }
            for (const MatterKey& k : m->keys) {
                ++reasons[static_cast<std::size_t>(k.reason)];
            }
            for (const MatterSide& s : m->sides) {
                ++rules[static_cast<std::size_t>(s.rule)];
                ++openers[s.open_type == 3 ? 0U : (s.open_type == 7 ? 1U : (s.open_type == 6 ? 2U : 3U))];
                ++services[static_cast<std::size_t>(s.service)];
            }
            for (const MatterEnding& e : m->endings) {
                ++outcomes[static_cast<std::size_t>(e.outcome)];
            }
            for (const MatterRumour& r : m->rumours) {
                ++sources[static_cast<std::size_t>(r.source)];
            }
        }
        for (const MatterEntry& e : l.matters.rows()) {
            lesser_full += e.id > 1 && e.events.size() >= 3 ? 1 : 0;
        }
        const auto n = [](std::size_t v) { return num(static_cast<std::int64_t>(v)); };
        line("kind", m != nullptr ? std::string(matter_kind_word(m->kind)) : "none");
        line("title", m != nullptr ? escape_report_text(m->title) : "");
        line("state", m != nullptr ? std::string(matter_state_word(m->state)) : "");
        line("floor", num(c.floor));
        line("score", num(c.score));
        line("margin", num(c.margin));
        line("candidates", num(c.candidates));
        line("subject", m != nullptr ? num(m->subject_type) + "/" + num(m->subject) : "0/0");
        line("places", n(m != nullptr ? m->places.size() : 0) + "/" + n(regions.size()));
        line("places_by_role", slashed(places, 1));
        line("actors", n(m != nullptr ? m->actors.size() : 0));
        line("actors_by_role", slashed(actors, 1));
        line("realms", n(realms.size()));
        line("events", n(m != nullptr ? m->events.size() : 0));
        line("keys", n(m != nullptr ? m->keys.size() : 0));
        line("keys_by_class", slashed(classes, 1));
        line("key_holders", n(holders.size()));
        line("keys_short", num(c.keys_short));
        line("great", num(c.great_tied) + "/" + num(c.great_free));
        std::string great_ties;
        for (const MatterDungeon& d : l.matters.dungeons()) {
            great_ties += (great_ties.empty() ? "" : ",") + num(d.structure) + ":" + num(d.matter) + ":" + num(d.tie);
        }
        line("great_ties", great_ties);
        line("hooks", num(c.hooks));
        line("hooks_by_tie", slashed(ties, 1));
        line("lesser", num(c.lesser));
        std::string lesser;
        for (const MatterEntry& e : l.matters.rows()) {
            if (e.id > 1) {
                lesser += (lesser.empty() ? "" : ",") + std::string(matter_kind_word(e.kind));
            }
        }
        line("lesser_kinds", lesser);
        line("thin", num(c.thin));
        line("widened", num(c.widened));
        line("sides", num(c.sides));
        line("sides_by_rule", slashed(rules, 1));
        line("two_sided", num(c.two_sided));
        line("side_pass", num(c.side_pass));
        line("dark", num(c.dark));
        line("endings", num(c.endings));
        line("endings_by_outcome", slashed(outcomes, 1));
        line("voices", num(c.voices));
        line("openers", slashed(openers, 0));
        line("services", slashed(services, 0));
        line("stances", slashed(stances, 0));
        line("uncommitted", num(uncommitted));
        line("keys_by_reason", slashed(reasons, 1));
        line("links", num(c.links));
        line("lesser_full", num(lesser_full));
        line("rumours", num(c.rumours));
        line("rumour_towns", num(c.rumour_towns));
        line("rumours_by_source", slashed(sources, 1));
        return out;
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while building the section [great_matter]"};
    }
}

db::Result<MatterIndex> load_matter_index(const db::WorldReader& world) {
    try {
        if (!stage_ran(world)) {
            return db::Error{db::ErrorCode::history_missing, "the world has no great matter record"};
        }
        db::Result<Loaded> all = load_all(world);
        if (!all.ok()) {
            return all.error();
        }
        return std::move(all.value().matters);
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while reading the great matter"};
    }
}

db::Result<std::string> matter_dossier(const db::WorldReader& world) {
    try {
        if (!stage_ran(world)) {
            return db::Error{db::ErrorCode::history_missing, "the world has no great matter record"};
        }
        db::Result<Loaded> all = load_all(world);
        if (!all.ok()) {
            return all.error();
        }
        const Loaded& l = all.value();
        const Namer name{l};
        std::string out;
        const auto hook_title = [&l](std::int64_t hook) {
            std::string title;
            for (const HookEntry& r : l.hooks.rows()) {  // ascending id
                if (r.id != hook) {
                    continue;
                }
                for (const TemplateEntry& t : l.hooks.templates()) {
                    if (t.id == r.templ) {
                        title = t.title;
                    }
                }
            }
            return title.empty() ? "h" + num(hook) : title;
        };
        for (const MatterEntry& m : l.matters.rows()) {
            if (m.id > 1) {
                out += "\n";
            }
            out += (m.id == 1 ? std::string("great matter: ") : "lesser matter " + num(m.id) + ": ") +
                   escape_history_text(m.title) + "\n";
            std::string label;
            for (const MatterKindEntry& k : l.matters.kinds()) {
                if (k.id == m.kind) {
                    label = k.label;
                }
            }
            bool asleep = false;  // W5
            if (m.subject_type == 8) {
                for (const db::MonsterRow& mo : l.history.tables.monsters) {  // ascending id
                    asleep = asleep || (mo.id == m.subject && mo.status == 2);
                }
            }
            const std::function<std::string(int, std::int64_t)> named = [&name](int type, std::int64_t id) {
                return name.entity(type, id);
            };
            out += label + "; " + std::string(matter_state_text(m, asleep)) + "; score " + num(m.score) +
                   (m.floor > 0 ? "; floor " + num(m.floor) : std::string()) + "\n";
            out += "sides:\n";
            for (const MatterSide& s : m.sides) {
                const MatterActor& lead = m.actors[static_cast<std::size_t>(s.lead - 1)];
                std::string service = std::string(matter_service_word(s.service));
                if (s.service_ref != 0) {
                    service += ": " + name.entity(s.service_type, s.service_ref);
                } else if (s.service_hook != 0) {
                    service += ": " + hook_title(s.service_hook);
                }
                std::string opening = "cannot be joined";
                if (s.open_type != 0) {
                    opening = std::string(s.open_type == 6 ? "by winning over " : "by standing with ") +
                              name.entity(s.open_type, s.open_ref) + " (" + service + ")";
                }
                std::string leads = name.entity(lead.type, lead.ref);
                for (std::size_t i = 0; i < s.co_leads.size(); ++i) {  // W7
                    const MatterActor& co = m.actors[static_cast<std::size_t>(s.co_leads[i] - 1)];
                    leads += (i == 0 ? " with " : ", ") + name.entity(co.type, co.ref);
                }
                out += "  " + num(s.seq) + ". " + leads + " wants to " +
                       matter_object_phrase(m, s.want, s.want_type, s.want_ref, lead.type, lead.ref, named) + "; voice: " +
                       (s.voice != 0 ? name.entity(6, m.actors[static_cast<std::size_t>(s.voice - 1)].ref)
                                     : std::string("none")) +
                       "; opens " + opening + "; court: " +
                       (s.place != 0 ? name.place(m.places[static_cast<std::size_t>(s.place - 1)]) : std::string("none")) +
                       (s.rule == derive::MATTER_SIDE_RULE_DARK ? "; the dark party" : "") + "\n";
            }
            out += "rumours:\n";
            for (const MatterRumour& r : m.rumours) {
                out += "  " + name.entity(4, r.settlement) + ": " +
                       (r.side == 0 ? std::string("of the matter") : "of side " + num(r.side)) + ", " +
                       std::string(matter_rumour_word(r.source)) + "; points at " +
                       name.entity(matter_object_entity(m, r.point_type, r.point_ref).first,
                                   matter_object_entity(m, r.point_type, r.point_ref).second) +
                       "\n";
            }
            out += "actors:\n";
            for (const MatterActor& a : m.actors) {
                out += "  " + std::string(matter_actor_word(a.role)) + ": " + name.entity(a.type, a.ref);
                if (a.stance != 0) {
                    out += ", " + std::string(matter_stance_word(a.stance)) + " " + name.entity(a.toward_type, a.toward);
                    // Lead ruling L-E9: an ally of a lead whose side it opposes.
                    const MatterSide* own = nullptr;
                    const MatterSide* other = nullptr;
                    for (const MatterSide& s : m.sides) {
                        const MatterActor& lead = m.actors[static_cast<std::size_t>(s.lead - 1)];
                        if (s.lead == a.seq) {
                            own = &s;
                        }
                        if (lead.type == a.toward_type && lead.ref == a.toward) {
                            other = &s;
                        }
                    }
                    if (a.stance == derive::MATTER_STANCE_ALLY && own != nullptr && other != nullptr && own != other &&
                        sides_opposed(m, *own, *other)) {
                        out += ", opposed in this matter";
                    }
                }
                if (a.side != 0) {
                    out += "; side " + num(a.side);
                } else if (a.type == 3 || a.type == 7) {
                    out += "; uncommitted";
                }
                if (a.want != 0) {
                    out += "; wants to " + matter_object_phrase(m, a.want, a.want_type, a.want_ref, a.type, a.ref, named);
                }
                out += "\n";
            }
            out += "places:\n";
            for (const MatterPlace& p : m.places) {
                out += "  " + std::string(matter_place_word(p.role)) + ": " + name.place(p) + " at (" + num(p.x) + ", " +
                       num(p.y) + ")" + (p.ref_type != 0 ? "; of " + name.entity(p.ref_type, p.ref_id) : std::string()) +
                       "\n";
            }
            out += "events:\n";
            for (const MatterEvent& e : m.events) {
                const history::HistoryView::Event& ev = l.history.view.events()[static_cast<std::size_t>(e.event - 1)];
                out += "  " + num(ev.row.year) + ": " + escape_history_text(history::render_event(l.history.view, e.event)) +
                       "\n";
            }
            out += "endings:\n";
            for (const MatterEnding& e : m.endings) {
                out += "  " + num(e.seq) + ". " +
                       matter_object_phrase(m, e.outcome, e.object_type, e.object, e.gainer_type, e.gainer, named, true);
                if (e.gainer != 0) {
                    out += "; to " + name.entity(e.gainer_type, e.gainer);
                }
                if (e.loser != 0) {
                    out += "; " + name.entity(e.loser_type, e.loser) + " loses";
                }
                out += std::string(matter_seal_text(e.seal, e.object_type));  // W3
                std::string favoured;
                for (const MatterActor& a : m.actors) {
                    if (a.ending == e.seq) {
                        favoured += (favoured.empty() ? "" : ", ") + name.entity(a.type, a.ref);
                    }
                }
                out += "; favoured by " + (favoured.empty() ? std::string("no one") : favoured) + "\n";
            }
            if (m.id == 1) {
                out += "keys:\n";
                for (const MatterKey& k : m.keys) {
                    const MatterPlace& p = m.places[static_cast<std::size_t>(k.place - 1)];
                    out += "  " + std::string(key_class_word(k.cls)) + ": " + name.entity(k.type, k.ref) + " at " +
                           name.place(p) + (k.holder_civ != 0 ? "; held by " + name.entity(3, k.holder_civ) : std::string());
                    // W4: the head already says who holds it.
                    const bool held_reason = k.reason == derive::MATTER_REASON_HELD_BY && k.holder_civ != 0;
                    if (held_reason && k.reason_type == 3 && k.reason_ref == k.holder_civ) {
                        out += "\n";
                        continue;
                    }
                    out += "; " + (held_reason ? std::string("in the keeping of")
                                               : std::string(matter_reason_word(k.reason))) +
                           (k.reason_ref != 0 ? " " + name.entity(k.reason_type, k.reason_ref) : std::string()) + "\n";
                }
                out += "great dungeons:\n";
                for (const MatterDungeon& d : l.matters.dungeons()) {
                    const StructureRow* x = l.structures.row(d.structure);
                    const std::string owner = x != nullptr ? name.entity(x->owner_type, x->owner_id) : "x" + num(d.structure);
                    out += "  " + owner + ": " + std::string(matter_tie_word(d.tie)) +
                           (d.matter > 1 ? " (lesser matter " + num(d.matter) + ")" : std::string()) + "\n";
                }
            }
            out += "hooks:\n";
            for (const auto& [hook, tie] : m.hooks) {
                const HookEntry* h = nullptr;
                for (const HookEntry& r : l.hooks.rows()) {  // ascending id
                    if (r.id == hook) {
                        h = &r;
                    }
                }
                if (h == nullptr) {
                    continue;  // GM4 refuses a missing hook
                }
                std::string title;
                for (const TemplateEntry& t : l.hooks.templates()) {
                    if (t.id == h->templ) {
                        title = t.title;
                    }
                }
                out += "  " + title + ": " + name.entity(h->giver_type, h->giver_id) + " -> " +
                       name.entity(h->target_type, h->target_id) + "\n";
            }
            if (m.id == 1) {
                out += "crosses:\n";
                for (const MatterLink& k : l.matters.links()) {
                    if (k.a != 1) {
                        continue;
                    }
                    const MatterEntry& other = l.matters.rows()[static_cast<std::size_t>(k.b - 1)];
                    out += "  " + escape_history_text(other.title) + ": " + std::string(matter_link_word(k.tie)) + " " +
                           (k.tie == derive::MATTER_LINK_HOOK ? hook_title(k.ref) : name.entity(k.type, k.ref)) + "\n";
                }
            }
        }
        return out;
    } catch (const FatalError& e) {
        return db::Error{db::ErrorCode::corrupt_layer, std::string("matter: ") + e.what()};
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while building the great matter dossier"};
    }
}

}  // namespace worldgen::inspect
