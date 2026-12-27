// Stage P6-09b matter, 8 to 12, amended by P6-09e 7.2 (actors of roles 9 to
// 14), 12.1 (courts) and 12.2 (a reason per key): the composition of a chosen matter: its
// actors, places, events, keys and record, the ties of the great dungeons to
// the great matter, the widening of 7.2 and the links to the quest hooks.
// Sets are sorted vectors; every choice is a minimum over a total integer key.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "derive/matter_internal.hpp"

namespace worldgen::derive::matter_detail {

namespace {

bool has_actor(const Composed& m, Id type, Id id) {
    return std::any_of(m.actors.begin(), m.actors.end(),
                       [type, id](const ActorOut& a) { return a.type == type && a.id == id; });
}

// 8.2: adds an actor that exists and is not yet present; true when added.
bool add_actor(const MatterFacts& mf, Composed& m, int role, Id type, Id id) {
    if (!mf.entity_exists(type, id) || has_actor(m, type, id)) {
        return false;
    }
    const Id named = mf.latest_naming(m.cand.x, type, id);
    m.actors.push_back(ActorOut{role, type, id, named != 0 ? named : m.cand.event});
    return true;
}

// 9.1: adds a place unless it equals an earlier one; the seq of the row that
// names it (0 when the place cannot be formed); `added` tells a new row.
int add_place(Composed& m, int role, const Loc& loc, Id ref_type, Id ref_id, bool* added = nullptr) {
    if (added != nullptr) {
        *added = false;
    }
    if (loc.form == 0) {
        return 0;
    }
    for (std::size_t i = 0; i < m.places.size(); ++i) {
        if (same_place(m.places[i].loc, loc)) {
            return static_cast<int>(i) + 1;
        }
    }
    m.places.push_back(PlaceOut{role, loc, ref_type, ref_id});
    if (added != nullptr) {
        *added = true;
    }
    return static_cast<int>(m.places.size());
}

// 8.2 steps 3 and 4: the entities of a type named by X, by the number of
// events of X naming them descending, then id.
std::vector<Id> ranked_named(const MatterFacts& mf, const std::vector<Id>& x, Id type) {
    std::map<Id, std::int64_t> count;
    for (const Id e : x) {
        std::set<Id> once;  // per (event, entity) once
        for (const db::EventParticipantRow& p : mf.participants(e)) {
            if (p.entity_type == type) {
                once.insert(p.entity_id);
            }
        }
        for (const Id id : once) {
            ++count[id];
        }
    }
    std::vector<std::pair<std::int64_t, Id>> order;
    for (const auto& [id, n] : count) {
        order.emplace_back(-n, id);
    }
    std::stable_sort(order.begin(), order.end());
    std::vector<Id> out;
    for (const auto& [n, id] : order) {
        out.push_back(id);
    }
    return out;
}

void compose_actors(const MatterFacts& mf, const MatterTuning& t, Composed& m) {
    const HookFacts& f = mf.f;
    const Cand& c = m.cand;
    for (const CoreActor& a : c.core) {  // 1: the core
        add_actor(mf, m, a.role, a.type, a.id);
    }
    // 2: the wardens.
    const Id heart_site = c.heart.form == MATTER_FORM_SITE ? c.heart.site : 0;
    const Id heart_town = c.heart.settlement;
    for (const db::FactionRow& o : f.in.factions) {  // ascending id
        if (o.kind != 3 || o.ended_year) {
            continue;
        }
        bool sworn = false;
        for (const db::RelationRow* r : f.relations("sworn")) {
            if (r->until || r->a_type != T_FACTION || r->a_id != o.id) {
                continue;
            }
            sworn = sworn || (r->b_type == c.subject_type && r->b_id == c.subject) ||
                    (heart_site != 0 && r->b_type == T_SITE && r->b_id == heart_site) ||
                    (heart_town != 0 && r->b_type == T_SETTLEMENT && r->b_id == heart_town);
        }
        if (sworn) {
            add_actor(mf, m, MATTER_ROLE_WARDEN, T_FACTION, o.id);
        }
    }
    // 3: the patrons, at most two.
    std::int64_t added = 0;
    for (const Id god : ranked_named(mf, c.x, T_GOD)) {
        if (added >= 2) {
            break;
        }
        added += add_actor(mf, m, MATTER_ROLE_PATRON, T_GOD, god) ? 1 : 0;
    }
    // P6-09e 7.2 step 4: the side leads not yet actors, in side order.
    for (const SideOut& s : m.sides) {
        add_actor(mf, m, MATTER_ROLE_PARTY, s.lead_type, s.lead);
        for (const Ref& co : s.co_leads) {  // r3 9.2.2: each side's co-leads after its lead
            add_actor(mf, m, MATTER_ROLE_PARTY, co.first, co.second);
        }
    }
    // Step 5: the orders named in X, by the number of events, then id.
    added = 0;
    for (const Id order : ranked_named(mf, c.x, T_FACTION)) {
        if (added >= t.orders_max) {
            break;
        }
        if (mf.is_order(order)) {
            added += add_actor(mf, m, MATTER_ROLE_ORDER, T_FACTION, order) ? 1 : 0;
        }
    }
    // Step 6: the hosts of the orders in exile, in actor order.
    for (std::size_t i = 0; i < m.actors.size(); ++i) {
        const ActorOut a = m.actors[i];
        const db::FactionRow* o = a.type == T_FACTION && mf.is_order(a.id) ? by_id(f.in.factions, a.id) : nullptr;
        const Id host = o != nullptr ? mf.serves(o->id) : 0;
        if (o != nullptr && host != 0 && host != o->civ && f.live(host)) {
            add_actor(mf, m, MATTER_ROLE_HOST, T_CIV, host);
        }
    }
    // Step 7: the holder of the heart, then the witnesses, at most witness_max.
    add_actor(mf, m, MATTER_ROLE_HOLDER, T_CIV, mf.heart_holder(c.heart));
    added = 0;
    for (const Id civ : ranked_named(mf, c.x, T_CIV)) {
        if (added >= t.witness_max) {
            break;
        }
        if (f.live(civ)) {
            added += add_actor(mf, m, MATTER_ROLE_WITNESS, T_CIV, civ) ? 1 : 0;
        }
    }
}

// 9.1: the stronghold of an actor of role 1, 2 or 9; form 0 none.
Loc stronghold_of(const MatterFacts& mf, const ActorOut& a) {
    const HookFacts& f = mf.f;
    switch (a.type) {
        case T_CIV: return f.live(a.id) ? mf.seat_place(a.id) : Loc{};
        case T_FACTION: {
            const db::FactionRow* x = by_id(f.in.factions, a.id);
            if (x != nullptr && x->kind == 3) {
                return mf.site_loc(f.last_seat(a.id));  // its open seat is L(o) when open
            }
            if (x != nullptr && x->kind == 1 && x->seat != 0 && f.site_open(x->seat)) {
                return mf.site_loc(x->seat);
            }
            return {};
        }
        case T_MONSTER: {
            const db::MonsterRow* mo = by_id(f.in.monsters, a.id);
            return mo != nullptr && !mo->died ? mf.site_loc(mo->lair_site) : Loc{};
        }
        case T_FIGURE: {
            const db::FigureRow* g = by_id(f.in.figures, a.id);
            return g != nullptr && !g->died && f.live(g->civ) ? mf.seat_place(g->civ) : Loc{};
        }
        default: return {};
    }
}

// 9.1: the seat of an actor of role 3, 4 or 7; form 0 none.
Loc seat_of(const MatterFacts& mf, const ActorOut& a) {
    const HookFacts& f = mf.f;
    switch (a.type) {
        case T_CIV: return mf.seat_place(a.id);
        case T_FACTION: {
            const db::FactionRow* x = by_id(f.in.factions, a.id);
            return x != nullptr && x->kind == 3 ? mf.site_loc(f.last_seat(a.id)) : Loc{};
        }
        case T_FIGURE: {
            const db::FigureRow* g = by_id(f.in.figures, a.id);
            return g != nullptr && g->died ? mf.site_loc(f.rest(a.id)) : Loc{};
        }
        default: return {};
    }
}

void compose_places(const MatterFacts& mf, const MatterTuning& t, Composed& m) {
    const HookFacts& f = mf.f;
    const Cand& c = m.cand;
    add_place(m, MATTER_PLACE_HEART, c.heart, 0, 0);
    // The approach: the standing town nearest the heart.
    const hooks_detail::Place cell{0, 0, c.heart.region, c.heart.x, c.heart.y};
    const Id town = f.nearest_town(cell, c.heart.form == MATTER_FORM_SETTLEMENT ? c.heart.settlement : 0);
    if (town != 0) {
        add_place(m, MATTER_PLACE_APPROACH, mf.settlement_loc(town), 0, 0);
    }
    for (const ActorOut& a : m.actors) {  // strongholds
        if (a.role == MATTER_ROLE_THREAT || a.role == MATTER_ROLE_BEARER || a.role == MATTER_ROLE_PARTY) {
            add_place(m, MATTER_PLACE_STRONGHOLD, stronghold_of(mf, a), a.type, a.id);
        }
    }
    std::int64_t seats = 0;
    for (const ActorOut& a : m.actors) {  // seats, at most seats_max
        if (seats >= t.seats_max) {
            break;
        }
        if (a.role == MATTER_ROLE_HEIR || a.role == MATTER_ROLE_WARDEN || a.role == MATTER_ROLE_FALLEN) {
            bool added = false;
            add_place(m, MATTER_PLACE_SEAT, seat_of(mf, a), a.type, a.id, &added);
            seats += added ? 1 : 0;
        }
    }
    // The scars: the settlements counted in n_u, by ruin_event descending.
    std::vector<std::pair<Id, Id>> ruins;  // (-ruin_event, settlement)
    for (const db::SettlementRow& u : f.in.settlements) {
        if (u.ruined_year && u.ruin_event != 0 && std::binary_search(c.x.begin(), c.x.end(), u.ruin_event)) {
            ruins.emplace_back(-u.ruin_event, u.id);
        }
    }
    std::stable_sort(ruins.begin(), ruins.end());
    std::int64_t scars = 0;
    for (const auto& [neg, u] : ruins) {
        if (scars >= t.scars_max) {
            break;
        }
        const Id ruin = ruin_site_of(f.place_world(), u);
        bool added = false;
        add_place(m, MATTER_PLACE_SCAR, ruin != 0 ? mf.site_loc(ruin) : mf.settlement_loc(u), T_SETTLEMENT, u, &added);
        scars += added ? 1 : 0;
    }
    // P6-09e 12.1: the courts, one per side in order; one equal to an earlier place folds into it.
    for (SideOut& s : m.sides) {
        // r3 11.1.1: a voice borrowed from a realm's ruler is found at that realm's seat.
        const Loc court = s.court_realm != 0 ? mf.seat_place(s.court_realm) : mf.court_of(s.lead_type, s.lead);
        s.place = add_place(m, MATTER_PLACE_COURT, court, s.lead_type, s.lead);
    }
}

// 10.1: the stored events.
void compose_events(const MatterFacts& mf, const MatterTuning& t, Composed& m) {
    const HookFacts& f = mf.f;
    const Cand& c = m.cand;
    const Id d = c.event;
    if (c.x.empty()) {
        m.origin_event = d;
        m.events.emplace_back(d, 4);
        return;
    }
    const Id o = c.x.front(), l = c.x.back();
    m.origin_event = o;
    std::set<Id> held = {o, l, d};
    // r3 4.3.1: a last refuge with a foe takes its wars first (c.x is X with W here).
    // True when e is newly held: an event already held is passed over and counts toward no cap
    // (round 2 integration: reading I-20 withdrawn for the letter, "were taken").
    const auto take = [&held, &t](Id e) {
        if (e == 0 || static_cast<std::int64_t>(held.size()) >= t.events_max) {
            return false;
        }
        return held.insert(e).second;
    };
    const std::vector<Id> w = mf.refuge_wars(c);
    const Id k21 = HookFacts::kind("war_declared");
    std::vector<Id> declared;  // ascending
    for (const Id e : w) {
        if (f.event_kind(e) == k21) {
            declared.push_back(e);
        }
    }
    if (!declared.empty()) {
        const auto kind_in = [&f](Id e, std::initializer_list<std::string_view> keys) {
            const Id k = f.event_kind(e);
            for (const std::string_view key : keys) {
                if (k == HookFacts::kind(key)) {
                    return true;
                }
            }
            return false;
        };
        // The end of the war declared by v: the first peace, truce, conquest or war_won after it, below `before`.
        const auto end_of = [&](Id v, Id before) {
            for (const Id e : w) {  // ascending
                if (e > v && (before == 0 || e < before) && kind_in(e, {"peace", "truce", "civ_conquered", "war_won"})) {
                    return e;
                }
            }
            return Id{0};
        };
        // The events of W after v of those kinds, by (dead descending, id ascending).
        const auto by_dead = [&](Id v, std::initializer_list<std::string_view> keys) {
            std::vector<std::pair<std::int64_t, Id>> order;
            for (const Id e : w) {
                if (e > v && kind_in(e, keys)) {
                    order.emplace_back(-mf.dead(e), e);
                }
            }
            std::stable_sort(order.begin(), order.end());
            return order;
        };
        // 1: the last war, its end, its takings, its battles.
        const Id last = declared.back();
        take(last);
        take(end_of(last, 0));
        const auto takings = by_dead(last, {"sacked", "settlement_captured", "settlements_ceded"});
        int taken = 0;
        for (std::size_t i = 0; i < takings.size() && taken < 3; ++i) {
            taken += take(takings[i].second) ? 1 : 0;
        }
        if (taken < 2) {
            const auto battles = by_dead(last, {"battle", "battle_at_pass", "allied_battle", "battle_led"});
            for (std::size_t i = 0; i < battles.size() && taken < 3; ++i) {
                taken += take(battles[i].second) ? 1 : 0;
            }
        }
        // 2: the earlier wars, at most four events taken.
        std::vector<Id> earlier;
        for (std::size_t i = declared.size() - 1; i-- > 0;) {  // descending id
            earlier.push_back(declared[i]);
            const Id end = end_of(declared[i], declared[i + 1]);
            if (end != 0) {
                earlier.push_back(end);
            }
        }
        taken = 0;
        for (std::size_t i = 0; i < earlier.size() && taken < 4; ++i) {
            taken += take(earlier[i]) ? 1 : 0;
        }
    }
    std::vector<std::pair<std::int64_t, Id>> rest;  // (-salience, id)
    for (const Id e : c.x) {
        if (held.count(e) == 0) {
            const db::EventRow* row = f.event(e);
            rest.emplace_back(row != nullptr ? -row->salience : 0, e);
        }
    }
    std::stable_sort(rest.begin(), rest.end());
    for (const auto& [neg, e] : rest) {
        if (static_cast<std::int64_t>(held.size()) >= t.events_max) {
            break;
        }
        held.insert(e);
    }
    for (const Id e : held) {  // ascending; the largest role number of an event that is several
        m.events.emplace_back(e, e == d ? 4 : (e == l ? 3 : (e == o ? 1 : 2)));
    }
}

// 10.2: one thing that may be a key.
struct Item {
    Id type = 0, ref = 0;
    Loc loc;
    Id holder = 0;
    std::int64_t worth = 0;
};

// 10.2: the holder realm of an item at a place.
Id holder_of(const MatterFacts& mf, const Loc& loc, Id loc_holder) {
    if (loc_holder != 0) {
        return loc_holder;
    }
    const db::SettlementRow* u = loc.settlement != 0 ? by_id(mf.in.world.settlements, loc.settlement) : nullptr;
    return u != nullptr && !u->ruined_year && mf.f.live(u->owner_civ) ? u->owner_civ : 0;
}

std::optional<Item> artifact_item(const MatterFacts& mf, Id artifact, std::int64_t worth) {
    const MatterFacts::ArtLoc l = mf.artifact_loc(artifact);
    if (l.loc.form == 0 || by_id(mf.in.world.artifacts, artifact) == nullptr) {
        return std::nullopt;
    }
    return Item{T_ARTIFACT, artifact, l.loc, holder_of(mf, l.loc, l.holder_civ), worth};
}

std::optional<Item> placed_item(const MatterFacts& mf, Id type, Id ref, Id site, Id settlement, std::int64_t worth) {
    const Loc loc = site != 0 ? mf.site_loc(site) : mf.settlement_loc(settlement);
    if (loc.form == 0) {
        return std::nullopt;
    }
    return Item{type, ref, loc, holder_of(mf, loc, 0), worth};
}

// A findable prize as an item (a kind-1 prize as its artifact, a kind-3 prize as itself).
std::optional<Item> prize_item(const MatterFacts& mf, const db::DungeonPrizeRow& p) {
    if (p.kind == 1) {
        return artifact_item(mf, p.ref, p.worth);
    }
    if (p.kind == 3) {
        return placed_item(mf, PARAM_TYPE_PRIZE, p.id, p.site, 0, p.worth);
    }
    return std::nullopt;
}

struct KeyState {
    std::set<Ref> taken;
    std::vector<Id> regions;  // the regions holding the heart or a key
    std::vector<Id> holders;  // the realms holding a key
};

// P6-09e 12.2 reason 6: the item lies at a site or settlement that is a
// place of the matter of role 1, 3, 6, 7 or 8; (0, 0) when not. Lead ruling
// L-E15: the item's site equals a place's site, else its settlement equals
// the settlement of any such place row, whatever the place's form.
Ref lies_at(const Composed& m, const Loc& loc) {
    const auto role_fits = [](int role) {
        return role == MATTER_PLACE_HEART || role == MATTER_PLACE_STRONGHOLD || role == MATTER_PLACE_SEAT ||
               role == MATTER_PLACE_SCAR || role == MATTER_PLACE_COURT;
    };
    for (const PlaceOut& p : m.places) {
        if (role_fits(p.role) && loc.site != 0 && p.loc.site == loc.site) {
            return {T_SITE, loc.site};
        }
    }
    for (const PlaceOut& p : m.places) {
        if (role_fits(p.role) && loc.settlement != 0 && p.loc.settlement == loc.settlement) {
            return {T_SETTLEMENT, loc.settlement};
        }
    }
    return {0, 0};
}

// P6-09e 12.2: the first reason 1 to 6 that holds for an item, A being the
// actors present (those of 7.2 steps 1 to 7); {8, (0, 0)} when none.
std::pair<int, Ref> reason_of(const MatterFacts& mf, const Composed& m, const Item& it) {
    const HookFacts& f = mf.f;
    const auto in_a = [&m](Id type, Id id) { return id != 0 && has_actor(m, type, id); };
    const db::ArtifactRow* a = it.type == T_ARTIFACT ? by_id(f.in.artifacts, it.ref) : nullptr;
    const db::ArtifactHoldingRow* h = a != nullptr ? f.open_holding(a->id) : nullptr;
    const db::DungeonPrizeRow* prize = it.type == PARAM_TYPE_PRIZE ? by_id(f.in.dungeon_prizes, it.ref) : nullptr;
    const db::ChronicleRow* chronicle = it.type == HOOK_TYPE_CHRONICLE ? by_id(mf.in.chronicles, it.ref) : nullptr;
    const db::SpellbookTableRow* copy = it.type == PARAM_TYPE_COPY ? by_id(f.in.spellbooks, it.ref) : nullptr;
    const db::BookRow* book = copy != nullptr ? by_id(f.in.books, copy->book) : nullptr;
    if (a != nullptr && in_a(T_CIV, a->civ)) {
        return {MATTER_REASON_FORGED_FOR, {T_CIV, a->civ}};
    }
    if (a != nullptr) {
        const Id k112 = HookFacts::kind("artifact_taken");
        const std::vector<Id>& events = f.of_entity(T_ARTIFACT, a->id);
        for (auto e = events.rbegin(); e != events.rend(); ++e) {  // the latest first
            const db::EventRow* row = f.event(*e);
            const Id from = row != nullptr && row->kind == k112 && f.names(*row, "artifact", a->id)
                                ? f.role_first(*row, "from")
                                : 0;
            if (in_a(T_CIV, from)) {
                return {MATTER_REASON_TAKEN_FROM, {T_CIV, from}};
            }
        }
    }
    if (h != nullptr && h->state == 5 && h->holder_type == T_FIGURE && in_a(T_FIGURE, h->holder)) {
        return {MATTER_REASON_BURIED_WITH, {T_FIGURE, h->holder}};
    }
    if (prize != nullptr && in_a(T_FIGURE, prize->figure)) {
        return {MATTER_REASON_BURIED_WITH, {T_FIGURE, prize->figure}};
    }
    if (a != nullptr) {
        const Id named = mf.latest_naming(m.cand.x, T_ARTIFACT, a->id);
        if (named != 0) {
            return {MATTER_REASON_NAMED_IN, {PARAM_TYPE_EVENT, named}};
        }
    }
    if (chronicle != nullptr && in_a(chronicle->subject_type, chronicle->subject)) {
        return {MATTER_REASON_NAMED_IN, {chronicle->subject_type, chronicle->subject}};
    }
    if (book != nullptr && in_a(T_FIGURE, book->author)) {
        return {MATTER_REASON_NAMED_IN, {T_FIGURE, book->author}};
    }
    if (h != nullptr && h->holder != 0 && in_a(h->holder_type, h->holder)) {
        return {MATTER_REASON_HELD_BY, {h->holder_type, h->holder}};
    }
    if (in_a(T_CIV, it.holder)) {
        return {MATTER_REASON_HELD_BY, {T_CIV, it.holder}};
    }
    const Ref at = lies_at(m, it.loc);
    if (at.first != 0) {
        return {MATTER_REASON_LIES_AT, at};
    }
    return {MATTER_REASON_NEAR, {0, 0}};
}

// 12.2: w of the key orders: 0 when the item has a reason 1 to 6, else 1.
std::int64_t unreasoned(const MatterFacts& mf, const Composed& m, const Item& it) {
    return reason_of(mf, m, it).first == MATTER_REASON_NEAR ? 1 : 0;
}

// structure: the great structure of a class-2 key (reason 7 when no earlier reason holds).
void take_key(const MatterFacts& mf, Composed& m, KeyState& s, const Item& it, int cls, Id structure = 0) {
    std::pair<int, Ref> reason = reason_of(mf, m, it);
    if (reason.first == MATTER_REASON_NEAR && cls == MATTER_KEY_GREAT) {
        reason = {MATTER_REASON_PRIZE_OF, {TYPE_STRUCTURE, structure}};
    }
    const int seq = add_place(m, MATTER_PLACE_KEY, it.loc, 0, 0);
    m.keys.push_back(KeyOut{it.type, it.ref, cls, seq, it.holder, reason.first, reason.second.first,
                            reason.second.second});
    s.taken.insert({it.type, it.ref});
    s.regions.push_back(it.loc.region);
    if (it.holder != 0) {
        s.holders.push_back(it.holder);
    }
}

std::int64_t ur_of(const KeyState& s, const Item& it) {
    return std::find(s.regions.begin(), s.regions.end(), it.loc.region) != s.regions.end() ? 1 : 0;
}

// 10.3: the record's chronicle (null none).
const db::ChronicleRow* record_of(const MatterFacts& mf, const Composed& m) {
    const db::ChronicleRow* best = nullptr;
    for (const db::ChronicleRow& k : mf.in.chronicles) {  // ascending id: a tie keeps the smaller
        const bool fits = (k.kind == CHRONICLE_ANNALS && k.subject_type == T_CIV) ||
                          (k.kind == CHRONICLE_ROLL && k.subject_type == T_FACTION);
        if (fits && has_actor(m, k.subject_type, k.subject) && (best == nullptr || k.from_year < best->from_year)) {
            best = &k;
        }
    }
    return best;
}

// 11: the tie of great structure x to the great matter among ties `from` to `to`; 0 none.
int great_tie(const MatterFacts& mf, const MatterTuning& t, const Composed& m, Id x, int from, int to) {
    const HookFacts& f = mf.f;
    const Loc& heart = m.cand.heart;
    const Id s = mf.owner_site(x);
    const Loc at = mf.site_loc(s);
    for (int tie = from; tie <= to; ++tie) {
        bool holds = false;
        if (tie == MATTER_TIE_HEART) {
            holds = heart.form == MATTER_FORM_SITE && mf.covering(heart.site) == x;
        } else if (tie == MATTER_TIE_KEY) {
            for (const KeyOut& k : m.keys) {
                const Loc& l = m.places[static_cast<std::size_t>(k.place - 1)].loc;
                holds = holds || (k.cls == MATTER_KEY_BOUND && l.form == MATTER_FORM_SITE && mf.covering(l.site) == x);
            }
        } else if (at.form == 0) {
            holds = false;
        } else if (tie == MATTER_TIE_NEAR) {
            const std::int64_t reach = mf.in.map_size * t.great_reach_permille / 1000;
            holds = HookFacts::d2(at.x, at.y, heart.x, heart.y) <= reach * reach;
        } else if (tie == MATTER_TIE_LAND) {
            const Id realm = mf.controller(at.region);
            for (const ActorOut& a : m.actors) {
                holds = holds || (realm != 0 && a.type == T_CIV && a.id == realm &&
                                  (a.role == MATTER_ROLE_THREAT || a.role == MATTER_ROLE_BEARER ||
                                   a.role == MATTER_ROLE_HEIR || a.role == MATTER_ROLE_WARDEN ||
                                   a.role == MATTER_ROLE_PARTY));
            }
        } else if (tie == MATTER_TIE_KIN) {
            Id founder = 0, monster = 0;
            if (const db::SiteRow* row = by_id(f.in.sites, s)) {
                founder = row->founder_civ;
                monster = row->monster;
            } else if (const db::DerivedSiteRow* dr = by_id(f.in.derived_sites, s)) {
                founder = dr->founder_civ;
            }
            holds = (founder != 0 && has_actor(m, T_CIV, founder)) || (monster != 0 && has_actor(m, T_MONSTER, monster));
        }
        if (holds) {
            return tie;
        }
    }
    return 0;
}

// 10.2 and 11: the keys of the great matter and the ties of the great dungeons.
void compose_keys(const MatterFacts& mf, const MatterTuning& t, Composed& m, const db::ChronicleRow* record) {
    const HookFacts& f = mf.f;
    const Cand& c = m.cand;
    const Ref subject{c.subject_type, c.subject};
    KeyState s;
    s.regions.push_back(c.heart.region);
    // The bound items (class 1).
    std::vector<Item> bound;
    for (const db::ArtifactRow& a : f.in.artifacts) {  // ascending id
        if (subject == Ref{T_ARTIFACT, a.id}) {
            continue;
        }
        bool tied = (a.civ != 0 && has_actor(m, T_CIV, a.civ)) || (a.maker != 0 && has_actor(m, T_FIGURE, a.maker)) ||
                    (a.god != 0 && has_actor(m, T_GOD, a.god));
        for (const db::ArtifactHoldingRow& h : f.holdings(a.id)) {
            tied = tied || (h.holder != 0 && has_actor(m, h.holder_type, h.holder));
        }
        // P6-09e 12.2: an artifact named by an event of X; one that lies at a place of the matter.
        tied = tied || mf.latest_naming(c.x, T_ARTIFACT, a.id) != 0;
        const std::optional<Item> it = artifact_item(mf, a.id, 0);
        if (it && (tied || (f.prize_site(a.id) != 0 && lies_at(m, it->loc).first != 0))) {
            bound.push_back(*it);
        }
    }
    for (const db::DungeonPrizeRow& p : f.in.dungeon_prizes) {  // ascending id: the lesser items (P6-09e 12.2)
        if (p.kind != 3) {
            continue;
        }
        const std::optional<Item> it = placed_item(mf, PARAM_TYPE_PRIZE, p.id, p.site, 0, 0);
        if (it && ((p.civ != 0 && has_actor(m, T_CIV, p.civ)) || (p.figure != 0 && has_actor(m, T_FIGURE, p.figure)) ||
                   lies_at(m, it->loc).first != 0)) {
            bound.push_back(*it);
        }
    }
    for (const db::SpellbookTableRow& copy : f.in.spellbooks) {  // ascending id
        const db::BookRow* book = by_id(f.in.books, copy.book);
        const std::optional<Item> it = placed_item(mf, PARAM_TYPE_COPY, copy.id, copy.site, copy.settlement, 0);
        if (it && ((book != nullptr && book->author != 0 && has_actor(m, T_FIGURE, book->author)) ||
                   lies_at(m, it->loc).first != 0)) {
            bound.push_back(*it);
        }
    }
    for (const db::ChronicleRow& k : mf.in.chronicles) {  // ascending id
        if ((record == nullptr || k.id != record->id) && has_actor(m, k.subject_type, k.subject)) {
            if (const std::optional<Item> it = placed_item(mf, HOOK_TYPE_CHRONICLE, k.id, k.site, k.settlement, 0)) {
                bound.push_back(*it);
            }
        }
    }
    // Step 1: the bound keys.
    for (std::int64_t n = 0; n < t.keys_bound_max; ++n) {
        const Item* best = nullptr;
        std::tuple<std::int64_t, std::int64_t, std::int64_t, Id, Id> best_key;
        for (const Item& it : bound) {
            if (s.taken.count({it.type, it.ref}) != 0) {
                continue;
            }
            const std::int64_t uh =
                it.holder != 0 && std::find(s.holders.begin(), s.holders.end(), it.holder) != s.holders.end() ? 1 : 0;
            const std::int64_t g =
                it.loc.form == MATTER_FORM_SITE && mf.is_great(mf.covering(it.loc.site)) ? 1 : 0;
            const auto key = std::make_tuple(ur_of(s, it), uh, -g, it.type, it.ref);
            if (best == nullptr || key < best_key) {
                best = &it;
                best_key = key;
            }
        }
        if (best == nullptr) {
            break;
        }
        take_key(mf, m, s, *best, MATTER_KEY_BOUND);
    }
    // 11: ties 1 and 2 after step 1; ties 3 to 5 before step 2.
    for (const Id x : mf.greats()) {
        m.great_ties.emplace_back(x, great_tie(mf, t, m, x, MATTER_TIE_HEART, MATTER_TIE_KIN));
    }
    // Step 2: the great keys.
    for (const auto& [x, tie] : m.great_ties) {  // ascending structure
        // P6-09e 12.2: a structure tied by nearness alone gives a key only below the floor.
        if (tie < MATTER_TIE_NEAR ||
            (tie == MATTER_TIE_NEAR && static_cast<std::int64_t>(m.keys.size()) >= t.keys_floor)) {
            continue;
        }
        const std::vector<Id> covered = mf.covered_sites(x);
        const auto at = [&covered](Id site) { return std::binary_search(covered.begin(), covered.end(), site); };
        std::optional<Item> best;
        std::tuple<std::int64_t, std::int64_t, std::int64_t, Id, Id> best_key;
        const auto offer = [&](const std::optional<Item>& it, std::int64_t q) {
            if (!it || s.taken.count({it->type, it->ref}) != 0 || Ref{it->type, it->ref} == subject) {
                return;
            }
            const auto key = std::make_tuple(unreasoned(mf, m, *it), q, -it->worth, it->type, it->ref);
            if (!best || key < best_key) {
                best = it;
                best_key = key;
            }
        };
        for (const db::DungeonPrizeRow& p : f.in.dungeon_prizes) {  // ascending id
            if (at(p.site) && (p.kind == 1 || p.kind == 3)) {
                offer(prize_item(mf, p), p.kind == 1 ? 0 : 1);
            }
        }
        for (const db::SpellbookTableRow& copy : f.in.spellbooks) {
            if (copy.site != 0 && at(copy.site)) {
                offer(placed_item(mf, PARAM_TYPE_COPY, copy.id, copy.site, copy.settlement, 0), 2);
            }
        }
        if (best) {
            take_key(mf, m, s, *best, MATTER_KEY_GREAT, x);
        } else {
            ++m.great_keyless;
        }
    }
    // Step 3: the floor keys.
    while (static_cast<std::int64_t>(m.keys.size()) < t.keys_floor) {
        std::optional<Item> best;
        std::tuple<std::int64_t, std::int64_t, std::int64_t, Id, Id> best_key;
        for (const db::DungeonPrizeRow& p : f.in.dungeon_prizes) {
            const std::optional<Item> it = prize_item(mf, p);
            if (!it || s.taken.count({it->type, it->ref}) != 0 || Ref{it->type, it->ref} == subject) {
                continue;
            }
            const auto key = std::make_tuple(unreasoned(mf, m, *it), ur_of(s, *it), -it->worth, it->type, it->ref);
            if (!best || key < best_key) {
                best = it;
                best_key = key;
            }
        }
        if (!best) {
            m.keys_short = t.keys_floor - static_cast<std::int64_t>(m.keys.size());
            break;
        }
        take_key(mf, m, s, *best, MATTER_KEY_FLOOR);
    }
}

// 12: the type of parameter seq of a template, from the committed
// quest_template_param rows (spec 2; ascending (template, seq)); 0 none.
Id param_type(std::span<const db::QuestTemplateParamRow> rows, Id templ, Id seq) {
    const auto it = std::lower_bound(rows.begin(), rows.end(), std::make_pair(templ, seq),
                                     [](const db::QuestTemplateParamRow& r, const std::pair<Id, Id>& k) {
                                         return std::make_pair(r.templ, r.seq) < k;
                                     });
    return it != rows.end() && it->templ == templ && it->seq == seq ? it->type : Id{0};
}

// 12: the typed parameters of a hook, (type, value) with both non-zero.
std::vector<Ref> typed_params(const MatterFacts& mf, const db::QuestHookRow& h,
                              std::span<const db::QuestHookParamRow> params) {
    std::vector<Ref> out;
    for (const db::QuestHookParamRow& p : params) {
        const Id type = param_type(mf.in.quest_template_params, h.templ, p.seq);
        if (type != 0 && p.value != 0) {
            out.emplace_back(type, p.value);
        }
    }
    return out;
}

// P6-07 2: the sites a hook points at (its site, a target site, the site of
// a target chronicle, its parameters of type site), ascending, distinct.
std::vector<Id> points_at(const MatterFacts& mf, const db::QuestHookRow& h, std::span<const Ref> typed) {
    std::vector<Id> out;
    if (h.site != 0) {
        out.push_back(h.site);
    }
    if (h.target_type == T_SITE && h.target_id != 0) {
        out.push_back(h.target_id);
    }
    if (h.target_type == HOOK_TYPE_CHRONICLE) {
        const db::ChronicleRow* k = by_id(mf.in.chronicles, h.target_id);
        if (k != nullptr && k->site != 0) {
            out.push_back(k->site);
        }
    }
    for (const Ref& r : typed) {
        if (r.first == T_SITE) {
            out.push_back(r.second);
        }
    }
    std::stable_sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

}  // namespace

Composed compose(const MatterFacts& mf, const MatterTuning& t, const Cand& c, bool great) {
    Composed m;
    m.cand = c;
    // r3 4.3.1: every rule but the score reads X with W for a last refuge with a foe.
    if (const std::vector<Id> w = mf.refuge_wars(c); !w.empty()) {
        std::vector<Id> x;
        std::set_union(c.x.begin(), c.x.end(), w.begin(), w.end(), std::back_inserter(x));
        m.cand.x = std::move(x);
    }
    build_sides(mf, t, m);  // P6-09e 3: the leads first (7.2 step 4, 12.1)
    compose_actors(mf, t, m);
    compose_places(mf, t, m);
    compose_events(mf, t, m);
    const db::ChronicleRow* record = record_of(mf, m);
    if (great) {
        compose_keys(mf, t, m, record);
    }
    if (record != nullptr) {  // 10.3
        m.chronicle = record->id;
        add_place(m, MATTER_PLACE_RECORD,
                  record->site != 0 ? mf.site_loc(record->site) : mf.settlement_loc(record->settlement), 0, 0);
    }
    finish_sides(mf, t, m, great);  // P6-09e 7.2 steps 8 and 9, 8 to 12
    return m;
}

Richness richness(const Composed& m) {
    Richness r;
    std::set<Id> regions;
    for (const PlaceOut& p : m.places) {
        regions.insert(p.loc.region);
    }
    r.places = static_cast<std::int64_t>(m.places.size());
    r.regions = static_cast<std::int64_t>(regions.size());
    // 6.2: the actors of steps 1 to 8: no voices, and not the advocates (the last rows).
    r.actors = static_cast<std::int64_t>(std::count_if(
                   m.actors.begin(), m.actors.end(), [](const ActorOut& a) { return a.role != MATTER_ROLE_VOICE; })) -
               static_cast<std::int64_t>(m.advocates);
    r.keys = static_cast<std::int64_t>(m.keys.size());
    r.events = static_cast<std::int64_t>(m.events.size());
    return r;
}

void widen(const MatterFacts& mf, Composed& m) {
    const HookFacts& f = mf.f;
    m.widened = true;
    // r3 7.2 step 10: the advocates follow every other actor row, so those of
    // the first pass go before the widening adds its rows; assign_stances
    // finds them again.
    m.actors.resize(m.actors.size() - m.advocates);
    m.advocates = 0;
    const auto in_region = [&m](Id region) {
        return std::any_of(m.places.begin(), m.places.end(),
                           [region](const PlaceOut& p) { return p.loc.region == region; });
    };
    // 1: realms, while places, regions or actors are short.
    std::vector<std::tuple<std::int64_t, Id>> realms;  // (founded_year, id)
    for (const db::CivilizationRow& c : f.in.civilizations) {
        if (!(m.cand.subject_type == T_CIV && c.id == m.cand.subject)) {
            realms.emplace_back(c.founded_year, c.id);
        }
    }
    std::stable_sort(realms.begin(), realms.end());
    for (const auto& [year, id] : realms) {
        const Richness r = richness(m);
        if (r.places >= 3 && r.regions >= 2 && r.actors >= 2) {
            break;
        }
        const Loc seat = mf.seat_place(id);
        const bool present = std::any_of(m.places.begin(), m.places.end(),
                                         [&seat](const PlaceOut& p) { return same_place(p.loc, seat); });
        const bool only_regions = r.places >= 3 && r.actors >= 2;
        if (seat.form == 0 || present || (only_regions && in_region(seat.region))) {
            continue;
        }
        add_actor(mf, m, f.live(id) ? MATTER_ROLE_WITNESS : MATTER_ROLE_FALLEN, T_CIV, id);
        add_place(m, MATTER_PLACE_SEAT, seat, T_CIV, id);
    }
    // 2: regions, while places or regions are short.
    for (const db::RegionRow& g : f.in.regions) {  // ascending id
        const Richness r = richness(m);
        if (r.places >= 3 && r.regions >= 2) {
            break;
        }
        if (!in_region(g.id)) {
            add_place(m, MATTER_PLACE_SEAT, mf.region_loc(g.id), 0, 0);
        }
    }
    // 3: events, while fewer than three are stored.
    const auto stored = [&m](Id e) {
        return std::any_of(m.events.begin(), m.events.end(), [e](const std::pair<Id, int>& x) { return x.first == e; });
    };
    const auto store = [&m](Id e) {
        m.events.emplace_back(e, 2);
        std::stable_sort(m.events.begin(), m.events.end());
    };
    const db::CivilizationRow* c =
        m.cand.subject_type == T_CIV ? by_id(f.in.civilizations, m.cand.subject) : nullptr;
    if (c != nullptr) {
        for (const Id e : f.of_entity(T_RACE, c->race)) {  // ascending id
            if (m.events.size() >= 3) {
                break;
            }
            if (!stored(e)) {
                store(e);
            }
        }
    }
    for (const db::EventRow& e : f.in.events) {  // ascending id
        if (m.events.size() >= 3) {
            break;
        }
        if (!stored(e.id)) {
            store(e.id);
        }
    }
}

std::vector<std::pair<Id, int>> hook_links(const MatterFacts& mf, const Composed& m) {
    const Cand& c = m.cand;
    const Ref subject{c.subject_type, c.subject};
    std::vector<Ref> core;  // the actors of roles 1, 2, 3, 4 and (P6-09e 7.2) 9 to 14
    for (const ActorOut& a : m.actors) {
        if (a.role == MATTER_ROLE_THREAT || a.role == MATTER_ROLE_BEARER || a.role == MATTER_ROLE_HEIR ||
            a.role == MATTER_ROLE_WARDEN || a.role >= MATTER_ROLE_PARTY) {
            core.emplace_back(a.type, a.id);
        }
    }
    std::vector<Id> sites;  // the sites of the places of role 1 or 4
    for (const PlaceOut& p : m.places) {
        if ((p.role == MATTER_PLACE_HEART || p.role == MATTER_PLACE_KEY) && p.loc.site != 0) {
            sites.push_back(p.loc.site);
        }
    }
    const auto is_core = [&core](const Ref& r) { return std::find(core.begin(), core.end(), r) != core.end(); };
    std::vector<std::pair<Id, int>> out;
    std::size_t p = 0;
    const std::span<const db::QuestHookParamRow> params = mf.in.quest_hook_params;
    for (const db::QuestHookRow& h : mf.in.quest_hooks) {  // ascending id
        while (p < params.size() && params[p].hook < h.id) {
            ++p;
        }
        const std::size_t first = p;
        while (p < params.size() && params[p].hook == h.id) {
            ++p;
        }
        const std::vector<Ref> typed = typed_params(mf, h, params.subspan(first, p - first));
        const std::vector<Id> points = points_at(mf, h, typed);
        const Ref giver{h.giver_type, h.giver_id}, target{h.target_type, h.target_id};
        int tie = 0;
        // 1: the subject.
        if (c.subject_type == TYPE_STRUCTURE) {
            for (const Id s : points) {
                if (mf.covering(s) == c.subject) {
                    tie = MATTER_HOOK_SUBJECT;
                }
            }
        } else if (c.subject_type == PARAM_TYPE_EVENT) {
            if (std::find(typed.begin(), typed.end(), subject) != typed.end()) {
                tie = MATTER_HOOK_SUBJECT;
            }
        } else if (target == subject || std::find(typed.begin(), typed.end(), subject) != typed.end()) {
            tie = MATTER_HOOK_SUBJECT;
        }
        // 2: an actor.
        if (tie == 0 && (is_core(giver) || is_core(target) || std::any_of(typed.begin(), typed.end(), is_core))) {
            tie = MATTER_HOOK_ACTOR;
        }
        // 3: a place.
        if (tie == 0) {
            for (const Id s : points) {
                if (std::find(sites.begin(), sites.end(), s) != sites.end()) {
                    tie = MATTER_HOOK_PLACE;
                }
            }
            if (h.site == 0 && h.settlement != 0 && h.settlement == c.heart.settlement) {
                tie = MATTER_HOOK_PLACE;
            }
        }
        if (tie != 0) {
            out.emplace_back(h.id, tie);
        }
    }
    return out;
}

}  // namespace worldgen::derive::matter_detail
