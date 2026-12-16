// Stage P6-06 spellbooks (spec docs/specs/p6-06-spellbooks.md 3 to 8): the
// tuning, the places of a copy (4), the fate (5, through places.hpp), the
// duplicates and the floor (4.3, 4.4), the order of 6, and the stage, which
// writes the rows and the meta keys of 8.3.

#include "worldgen/derive/spellbooks.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "derive/spellbooks_internal.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/data/schema.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/places.hpp"
#include "worldgen/derive/sites.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/stages/spellbooks.hpp"

namespace worldgen::derive {

namespace spellbooks_detail {

void fail(const std::string& what) {
    throw FatalError("spellbooks: " + what);
}

std::string num(std::int64_t v) {
    return db::format_i64(v);
}

std::optional<std::int64_t> parse_meta_value(const std::optional<std::string>& text, std::int64_t min,
                                             std::int64_t max) {
    if (!text) {
        return std::nullopt;
    }
    const std::optional<std::uint64_t> v = db::parse_canonical_u64(*text);
    if (!v || *v > static_cast<std::uint64_t>(max)) {
        return std::nullopt;
    }
    const auto x = static_cast<std::int64_t>(*v);
    if (x < min) {
        return std::nullopt;
    }
    return x;
}

namespace {

constexpr std::int64_t FACTION_TYPE = static_cast<std::int64_t>(history::EntityType::faction);
constexpr std::int64_t CIV_TYPE = static_cast<std::int64_t>(history::EntityType::civilization);
constexpr std::int64_t SETTLEMENT_TYPE = static_cast<std::int64_t>(history::EntityType::settlement);
constexpr std::int64_t LORE_DOMAIN = 8;
constexpr std::int64_t SITE_TEMPLE = 6;
constexpr std::int64_t SITE_SANCTUM = 7;
constexpr std::int64_t SITE_GUILD_HOUSE = 8;

bool in_force(const db::RelationRow& r, std::int64_t year) {
    return r.since <= year && (!r.until || year < *r.until);
}

}  // namespace

BookFacts::BookFacts(const SpellbooksInput& input) : in(input), catalogue_(history::compiled_event_catalogue()) {
    for (const db::BookRow& b : in.books) {
        std::int64_t& last = last_book_[b.author];
        last = std::max(last, b.id);
    }
    // Guilds of learning (2): subkind the guild_kind id whose key is college or coven.
    std::vector<std::int64_t> learning_kinds;
    for (const db::GuildKindRow& g : in.guild_kinds) {
        if (g.key == "college" || g.key == "coven") {
            learning_kinds.push_back(g.id);
        }
    }
    for (const db::FactionRow& f : in.factions) {
        if (f.kind == 2 && std::find(learning_kinds.begin(), learning_kinds.end(), f.subkind) != learning_kinds.end()) {
            learning_guilds_.push_back(f.id);  // ascending faction id
        }
    }
    for (const db::SiteRow& s : in.sites) {  // ascending id
        if (s.kind == SITE_GUILD_HOUSE && !s.ended_year) {
            const db::EventRow* e = event(s.origin_event);
            const std::int64_t g = e != nullptr ? role_first(*e, "guild") : 0;
            if (g != 0) {
                houses_.emplace(g, s.id);  // the smallest id stays
            }
        } else if (s.kind == SITE_SANCTUM) {
            const db::EventRow* e = event(s.origin_event);
            const std::int64_t x = e != nullptr ? role_first(*e, "faction") : 0;
            if (x != 0) {
                sanctums_[x].push_back(s.id);  // ascending site id
            }
        }
    }
    for (const db::RelationRow& r : in.relations) {  // table order
        if (r.kind == "faith_of" && r.a_type == FACTION_TYPE && r.b_type == CIV_TYPE) {
            faiths_[r.b_id].push_back(&r);
        } else if (r.kind == "chapter" && r.a_type == FACTION_TYPE && r.b_type == SETTLEMENT_TYPE) {
            chapters_[{r.a_id, r.b_id}].push_back(&r);
        }
    }
}

const db::EventRow* BookFacts::event(std::int64_t id) const {
    return by_id(in.events, id);
}

std::int64_t BookFacts::role_first(const db::EventRow& e, std::string_view role) const {
    const history::KindDef* k = catalogue_.find_id(e.kind);
    const history::RoleDef* r = k != nullptr ? k->find_role(role) : nullptr;
    if (r == nullptr) {
        return 0;
    }
    const auto lo = std::lower_bound(in.event_participants.begin(), in.event_participants.end(), e.id,
                                     [](const db::EventParticipantRow& p, std::int64_t id) { return p.event < id; });
    for (auto it = lo; it != in.event_participants.end() && it->event == e.id; ++it) {  // ascending seq
        if (it->role == r->seq) {
            return it->entity_id;
        }
    }
    return 0;
}

std::int64_t BookFacts::last_book(std::int64_t figure) const {
    const auto it = last_book_.find(figure);
    return it == last_book_.end() ? 0 : it->second;
}

std::int64_t BookFacts::tomb(std::int64_t figure) const {
    const auto it = std::lower_bound(in.tombs.begin(), in.tombs.end(), std::make_pair(figure, std::int64_t{0}));
    return it != in.tombs.end() && it->first == figure ? it->second : 0;
}

std::int64_t BookFacts::house(std::int64_t guild) const {
    const auto it = houses_.find(guild);
    return it == houses_.end() ? 0 : it->second;
}

std::vector<std::int64_t> BookFacts::sanctums(std::int64_t following) const {
    const auto it = sanctums_.find(following);
    return it == sanctums_.end() ? std::vector<std::int64_t>{} : it->second;
}

const db::RelationRow* BookFacts::faith_row(std::int64_t civ, std::int64_t year) const {
    const auto it = faiths_.find(civ);
    if (it == faiths_.end()) {
        return nullptr;
    }
    const db::RelationRow* best = nullptr;
    for (const db::RelationRow* r : it->second) {
        if (in_force(*r, year) && (best == nullptr || r->a_id < best->a_id)) {
            best = r;
        }
    }
    return best;
}

const db::RelationRow* BookFacts::chapter(std::int64_t guild, std::int64_t settlement, std::int64_t year) const {
    const auto it = chapters_.find({guild, settlement});
    if (it == chapters_.end()) {
        return nullptr;
    }
    for (const db::RelationRow* r : it->second) {  // the first in force, in table order
        if (in_force(*r, year)) {
            return r;
        }
    }
    return nullptr;
}

bool BookFacts::lore_following(const db::FactionRow& x) const {
    if (x.kind != 1) {
        return false;
    }
    const db::GodRow* g = by_id(in.gods, x.god);
    return g != nullptr && g->domain == LORE_DOMAIN;
}

PlaceWorld BookFacts::place_world() const {
    return PlaceWorld{in.settlements, in.civilizations, in.events, in.event_participants, in.sites, in.derived_sites};
}

}  // namespace spellbooks_detail

using spellbooks_detail::BookFacts;
using spellbooks_detail::by_id;
using spellbooks_detail::fail;
using spellbooks_detail::num;

namespace {

constexpr std::array<SpellbooksField, 6> FIELDS = {
    SpellbooksField{"tomb_copy", 0, 1, &SpellbooksTuning::tomb_copy},
    SpellbooksField{"guild_copy", 0, 1, &SpellbooksTuning::guild_copy},
    SpellbooksField{"lore_temple_copy", 0, 1, &SpellbooksTuning::lore_temple_copy},
    SpellbooksField{"sanctum_copy", 0, 1, &SpellbooksTuning::sanctum_copy},
    SpellbooksField{"plunder", 0, 1, &SpellbooksTuning::plunder},
    SpellbooksField{"remnant", 0, 1, &SpellbooksTuning::remnant},
};

// One candidate of 4: (place, site, event), with the keeper rule of place 5.
struct Candidate {
    std::int64_t place = 0, site = 0, event = 0;
    bool keeper_ended = false;
};

std::vector<Candidate> candidates_of(const BookFacts& facts, const SpellbooksTuning& t, const db::BookRow& b,
                                     const db::SiteRow& tower) {
    std::vector<Candidate> out;
    out.push_back(Candidate{PLACE_WRITTEN, tower.id, b.event, false});  // 1
    const db::FigureRow* f = by_id(facts.in.figures, b.author);
    if (t.tomb_copy == 1 && f != nullptr) {  // 2
        const std::int64_t tomb = facts.tomb(f->id);
        if (tomb != 0 && facts.last_book(f->id) == b.id) {
            out.push_back(Candidate{PLACE_TOMB, tomb, f->death_event, false});
        }
    }
    if (t.guild_copy == 1) {  // 3: guilds of learning, ascending faction id
        for (const std::int64_t g : facts.learning_guilds()) {
            const db::FactionRow* gr = by_id(facts.in.factions, g);
            const std::int64_t house = facts.house(g);
            if (gr == nullptr || house == 0) {
                continue;
            }
            if (b.author != 0 && gr->founder == b.author) {
                out.push_back(Candidate{PLACE_GUILD, house, gr->founding_event, false});
            } else if (tower.settlement != 0) {
                if (const db::RelationRow* ch = facts.chapter(g, tower.settlement, b.year)) {
                    out.push_back(Candidate{PLACE_GUILD, house, ch->since_event, false});
                }
            }
        }
    }
    const db::EventRow* written = facts.event(b.event);
    const std::int64_t civ = written != nullptr ? facts.role_first(*written, "civilization") : 0;
    const db::RelationRow* faith = civ != 0 ? facts.faith_row(civ, b.year) : nullptr;
    const db::FactionRow* x = faith != nullptr ? by_id(facts.in.factions, faith->a_id) : nullptr;
    if (t.lore_temple_copy == 1 && x != nullptr && facts.lore_following(*x) && x->seat != 0) {  // 4
        out.push_back(Candidate{PLACE_LORE_TEMPLE, x->seat, faith->since_event, false});
    }
    if (t.sanctum_copy == 1 && x != nullptr) {  // 5: ascending site id
        for (const std::int64_t s : facts.sanctums(x->id)) {
            const db::SiteRow* sr = by_id(facts.in.sites, s);
            out.push_back(Candidate{PLACE_SANCTUM, s, sr != nullptr ? sr->origin_event : 0, x->ended_year.has_value()});
        }
    }
    return out;
}

}  // namespace

std::span<const SpellbooksField> spellbooks_fields() noexcept {
    return FIELDS;
}

SpellbooksTuning spellbooks_tuning_from(const data::ContentSet& content) {
    const data::Definition* d = content.find(data::DERIVE_KIND, data::DERIVE_SPELLBOOKS_ID);
    if (d == nullptr) {
        fatal("spellbooks: tuning: the content has no definition derive.spellbooks");
    }
    SpellbooksTuning t;
    for (const SpellbooksField& f : FIELDS) {
        t.*(f.member) = d->record.get_int(f.name);
    }
    return t;
}

std::vector<std::string> spellbooks_meta_keys() {
    std::vector<std::string> keys;
    for (const SpellbooksField& f : FIELDS) {
        keys.push_back(std::string(META_SPELLBOOKS_PREFIX) + std::string(f.name));
    }
    keys.emplace_back(META_SPELLBOOKS_LOST);
    keys.emplace_back(META_SPELLBOOKS_REMNANTS);
    std::stable_sort(keys.begin(), keys.end());
    return keys;
}

std::vector<std::pair<std::int64_t, std::int64_t>> caster_tombs(
    std::span<const std::pair<std::int64_t, std::int64_t>> resting, std::span<const db::FigureRow> figures,
    std::span<const db::DerivedSiteRow> derived_sites) {
    std::vector<std::pair<std::int64_t, std::int64_t>> out;
    for (const auto& [figure, site] : resting) {
        const db::FigureRow* f = by_id(figures, figure);
        const db::DerivedSiteRow* d = by_id(derived_sites, site);
        if (f != nullptr && f->role == 5 && d != nullptr && d->kind == SITE_KIND_TOMB) {
            out.emplace_back(figure, site);
        }
    }
    std::stable_sort(out.begin(), out.end());
    return out;
}

SpellbooksResult derive_spellbooks(const SpellbooksInput& input, const SpellbooksTuning& t) {
    const BookFacts facts(input);
    const PlaceWorld world = facts.place_world();
    SpellbooksResult r;
    for (const db::BookRow& b : input.books) {  // ascending id
        const db::SiteRow* tower = by_id(input.sites, b.site);
        if (tower == nullptr) {
            fail("book b" + num(b.id) + " has no tower s" + num(b.site));
        }
        std::vector<db::SpellbookTableRow> rows;
        const auto add = [&rows](const db::SpellbookTableRow& row) {
            for (const db::SpellbookTableRow& q : rows) {  // 4.3: the first (smaller place) wins
                if (q.site == row.site && q.settlement == row.settlement) {
                    return;
                }
            }
            rows.push_back(row);
        };
        for (const Candidate& c : candidates_of(facts, t, b, *tower)) {
            if (c.place == PLACE_TOMB) {  // 5.2 skipped: entombed
                add(db::SpellbookTableRow{0, b.id, PLACE_TOMB, COPY_ENTOMBED, c.site, site_settlement(world, c.site), 0,
                                          c.event});
                continue;
            }
            const PlaceFate fate = place_fate(world, c.site, c.event, FateOptions{t.plunder == 1, c.keeper_ended});
            if (fate.lost) {
                ++r.lost;
                continue;
            }
            add(db::SpellbookTableRow{0, b.id, c.place, fate.state, fate.site, fate.settlement, fate.from_site,
                                      fate.event});
        }
        if (rows.empty() && t.remnant == 1) {  // 4.4
            rows.push_back(db::SpellbookTableRow{0, b.id, PLACE_REMNANT, COPY_LEFT, tower->id, tower->settlement, 0,
                                                 b.event});
            ++r.remnants;
        }
        for (const db::SpellbookTableRow& row : rows) {
            r.rows.push_back(row);
        }
    }
    // 6 step 3: ascending (book, place, site, settlement), ids from 1.
    std::stable_sort(r.rows.begin(), r.rows.end(), [](const db::SpellbookTableRow& a, const db::SpellbookTableRow& b) {
        return std::make_tuple(a.book, a.place, a.site, a.settlement) <
               std::make_tuple(b.book, b.place, b.site, b.settlement);
    });
    for (std::size_t i = 0; i < r.rows.size(); ++i) {
        r.rows[i].id = static_cast<std::int64_t>(i) + 1;
    }
    return r;
}

}  // namespace worldgen::derive

namespace worldgen::stages {

void run_spellbooks(StageContext& context) {
    if (context.regions().empty()) {
        derive::spellbooks_detail::fail("input precondition: no region rows");
    }
    const derive::SpellbooksTuning t = derive::spellbooks_tuning_from(context.content());
    // P6-04's rest(f) through the one function P6-04 uses (resting_places),
    // over the history and derived rows of the same run.
    derive::SitesInput sin;
    sin.seed = context.seed();
    sin.n = static_cast<std::int32_t>(context.map_size());
    sin.end_year = context.history_params().span;
    sin.regions = context.regions();
    sin.passes = context.passes();
    sin.roads = context.roads();
    sin.events = context.events();
    sin.event_participants = context.event_participants();
    sin.event_values = context.event_values();
    sin.event_causes = context.event_causes();
    sin.settlements = context.settlements();
    sin.sites = context.sites();
    sin.figures = context.figures();
    sin.monsters = context.monsters();
    sin.monster_kinds = context.monster_kinds();
    sin.artifact_holdings = context.artifact_holdings();
    sin.books = context.books();
    sin.factions = context.factions();
    sin.artifacts = context.artifacts();
    sin.gods = context.gods();
    sin.relations = context.relations();
    sin.beasts = context.beasts();
    sin.beast_populations = context.beast_populations();
    sin.settlement_census = context.settlement_census();
    sin.region_borders = context.region_borders();
    const std::vector<std::pair<std::int64_t, std::int64_t>> resting =
        derive::resting_places(sin, context.derived_sites());
    const std::vector<std::pair<std::int64_t, std::int64_t>> tombs =
        derive::caster_tombs(resting, context.figures(), context.derived_sites());
    derive::SpellbooksInput in;
    in.books = context.books();
    in.figures = context.figures();
    in.sites = context.sites();
    in.derived_sites = context.derived_sites();
    in.settlements = context.settlements();
    in.civilizations = context.civilizations();
    in.events = context.events();
    in.event_participants = context.event_participants();
    in.relations = context.relations();
    in.factions = context.factions();
    in.gods = context.gods();
    in.guild_kinds = context.guild_kinds();
    in.tombs = tombs;
    const derive::SpellbooksResult r = derive::derive_spellbooks(in, t);
    for (const db::SpellbookTableRow& row : r.rows) {
        context.write_spellbook(row);
    }
    // 8.3: the eight keys in key order.
    for (const std::string& key : derive::spellbooks_meta_keys()) {
        std::int64_t v = 0;
        if (key == derive::META_SPELLBOOKS_LOST) {
            v = r.lost;
        } else if (key == derive::META_SPELLBOOKS_REMNANTS) {
            v = r.remnants;
        } else {
            for (const derive::SpellbooksField& f : derive::spellbooks_fields()) {
                if (key.substr(derive::META_SPELLBOOKS_PREFIX.size()) == f.name) {
                    v = t.*(f.member);
                }
            }
        }
        context.set_meta_integer(key, v);
    }
}

}  // namespace worldgen::stages
