// Stage matter, P6-09e (docs/specs/p6-09e-matter-sides.md) 7.2 steps 8 and
// 9, 8 to 11 and 9.6: the sides of a matter with their leads and wants (the
// lines of 9.2 by kind, the sub-rules of 9.1, the dark side of 9.6, the
// fallback of 9.3), the stances of the actors (8), the side, want and ending
// of each actor (9.5, 10.1), the endings (10.2), the voices and openers
// (11.1) and the service a side would value (11.2).
//
// No draw. Every scan ascends an id; every "most, then the smaller id" is a
// strict comparison over an ascending scan; sides, endings and targets are
// vectors built in the stated order.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <map>
#include <set>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "derive/matter_internal.hpp"

namespace worldgen::derive::matter_detail {

namespace {

constexpr Ref NONE{0, 0};

// A lead must exist; a realm live, a faction not ended, a figure alive.
bool usable_lead(const MatterFacts& mf, const Ref& r) {
    if (r.second == 0) {
        return false;
    }
    switch (r.first) {
        case T_CIV: return mf.f.live(r.second);
        case T_FACTION: return mf.f.not_ended(r.second);
        case T_FIGURE: return mf.f.alive(r.second);
        case T_GOD: return mf.entity_exists(T_GOD, r.second);
        default: return false;
    }
}

// 11.1: the opener of a lead; (0, 0) for a god, a monster, a race.
Ref opener_of(const MatterFacts& mf, const Ref& lead) {
    switch (lead.first) {
        case T_CIV: return mf.f.live(lead.second) ? lead : NONE;
        case T_FACTION: return mf.f.not_ended(lead.second) ? lead : NONE;
        case T_FIGURE: return mf.f.alive(lead.second) ? lead : NONE;
        default: return NONE;
    }
}

bool is_kind(const HookFacts& /*f*/, const db::EventRow& e, std::initializer_list<std::string_view> keys) {
    for (const std::string_view key : keys) {
        if (e.kind == HookFacts::kind(key)) {
            return true;
        }
    }
    return false;
}

// The realms named as `civilization` by an event of one of the kinds naming m as `monster`, ascending.
std::vector<Id> struck_by(const MatterFacts& mf, Id monster, std::initializer_list<std::string_view> keys,
                          std::map<Id, std::int64_t>* counts = nullptr) {
    const HookFacts& f = mf.f;
    std::set<Id> out;
    for (const Id id : f.of_entity(T_MONSTER, monster)) {
        const db::EventRow* e = f.event(id);
        if (e == nullptr || !is_kind(f, *e, keys) || !f.names(*e, "monster", monster)) {
            continue;
        }
        const Id civ = f.role_first(*e, "civilization");
        if (civ != 0) {
            out.insert(civ);
            if (counts != nullptr) {
                ++(*counts)[civ];
            }
        }
    }
    return {out.begin(), out.end()};
}

// 10.2: the extra endings of a kind, in the table's order.
struct Extra {
    int outcome = 0;
    Ref object;
    bool star = false;
};
std::array<Extra, 2> extras_raw(const Cand& c) {
    const Ref heart = MatterFacts::heart_entity(c.heart);
    const Ref subject{c.subject_type, c.subject};
    switch (c.kind) {
        case MATTER_KIND_HORROR_AWAKE:
        case MATTER_KIND_HORROR_SEALED:
        case MATTER_KIND_DARK_RELIC:
        case MATTER_KIND_SCOURGE:
            return {Extra{MATTER_WANT_DESTROY, subject, true}, Extra{MATTER_WANT_KEEP_SEALED, subject, false}};
        case MATTER_KIND_HOARD_REGALIA:
            return {Extra{MATTER_WANT_DESTROY, {T_MONSTER, core_first(c, MATTER_ROLE_THREAT, T_MONSTER)}, true},
                    Extra{MATTER_WANT_RECOVER, subject, false}};
        case MATTER_KIND_LAST_REFUGE:
            return {Extra{MATTER_WANT_RESTORE, subject, false}, Extra{MATTER_WANT_KEEP, heart, false}};
        case MATTER_KIND_FALLEN_REALM:
            return {Extra{MATTER_WANT_RESTORE, subject, false},
                    Extra{MATTER_WANT_DESTROY, {T_CIV, core_first(c, MATTER_ROLE_THREAT, T_CIV)}, false}};
        case MATTER_KIND_LONG_WAR:
        case MATTER_KIND_OLD_ENMITY:
            return {Extra{MATTER_WANT_RECONCILE, heart, true}, Extra{MATTER_WANT_POSSESS, heart, false}};
        case MATTER_KIND_DOMINION:
            return {Extra{MATTER_WANT_THROW_OFF, subject, false}, Extra{MATTER_WANT_KEEP, subject, false}};
        case MATTER_KIND_HIDDEN_FAITH:
            return {Extra{MATTER_WANT_EXPOSE, subject, false}, Extra{MATTER_WANT_KEEP_HIDDEN, subject, false}};
        case MATTER_KIND_BLIGHTED_LAND:
            return {Extra{MATTER_WANT_RESTORE, heart, false}, Extra{MATTER_WANT_KEEP, heart, false}};
        case MATTER_KIND_GREAT_DELVE:
            return {Extra{MATTER_WANT_RECOVER, heart, false}, Extra{MATTER_WANT_KEEP_SEALED, heart, false}};
        case MATTER_KIND_ELDER_SEAT:
            return {Extra{MATTER_WANT_RESTORE, subject, false}, Extra{MATTER_WANT_KEEP, heart, false}};
        case MATTER_KIND_REALM_BESIEGED:
        default: return {Extra{MATTER_WANT_RESTORE, subject, false}, Extra{MATTER_WANT_POSSESS, subject, false}};
    }
}
// An extra whose object does not exist (K7 with no conqueror stored) reads the heart entity (impl notes).
std::array<Extra, 2> extras_of(const Cand& c) {
    std::array<Extra, 2> out = extras_raw(c);
    for (Extra& x : out) {
        if (x.object.second == 0) {
            x.object = MatterFacts::heart_entity(c.heart);
        }
    }
    return out;
}

// --- 9.1, 9.2, 9.6: the lines ----------------------------------------------------------------------

struct Lines {
    const MatterFacts& mf;
    const HookFacts& f;
    const MatterTuning& t;
    Composed& m;
    const Cand& c;
    Ref dark = NONE;
    std::int64_t cap = 0;

    [[nodiscard]] bool taken(const Ref& r) const {
        return (dark.second != 0 && r == dark) ||
               std::any_of(m.sides.begin(), m.sides.end(),
                           [&r](const SideOut& s) { return s.lead_type == r.first && s.lead == r.second; });
    }
    [[nodiscard]] bool in_z(Id civ) const { return taken({T_CIV, civ}); }
    [[nodiscard]] bool free(const Ref& r) const { return usable_lead(mf, r) && !taken(r); }
    // The first alternative that gives a usable lead not yet taken (L-E11, T-6).
    [[nodiscard]] Ref first_free(std::initializer_list<Ref> alternatives) const {
        for (const Ref& r : alternatives) {
            if (free(r)) {
                return r;
            }
        }
        return NONE;
    }
    bool add(const Ref& lead, int want, const Ref& object, int rule) {
        if (!free(lead) || static_cast<std::int64_t>(m.sides.size()) >= cap) {
            return false;
        }
        SideOut s;
        s.rule = rule;
        s.lead_type = lead.first;
        s.lead = lead.second;
        s.want = want;
        s.want_type = object.first;
        s.want_ref = object.second;
        m.sides.push_back(s);
        return true;
    }

    // FAITHFUL(g): the cult of g, present before hidden, then the smaller id; none: the god itself.
    [[nodiscard]] Ref faithful(Id god) const {
        if (god == 0) {
            return NONE;
        }
        const db::FactionRow* best = nullptr;
        for (const db::FactionRow& x : f.in.factions) {  // ascending id
            if (x.kind == 1 && !x.ended_year && x.god == god && (best == nullptr || x.status < best->status)) {
                best = &x;
            }
        }
        return best != nullptr ? Ref{T_FACTION, best->id} : Ref{T_GOD, god};
    }

    // CLAIM(R): the controller, the latest claimant, the owner of the town nearest the heart.
    [[nodiscard]] Ref claim(Id region) const {
        const auto fits = [this](Id civ) { return civ != 0 && f.live(civ) && !in_z(civ); };
        const Id holder = mf.controller(region);
        if (fits(holder)) {
            return {T_CIV, holder};
        }
        Id latest = 0;
        for (const std::string_view key : {std::string_view("claim"), std::string_view("claim_settlements")}) {
            const std::vector<Id>& events = f.of_kind(HookFacts::kind(key));
            for (auto it = events.rbegin(); it != events.rend() && *it > latest; ++it) {
                const db::EventRow* e = f.event(*it);
                if (e != nullptr && e->region == region) {
                    latest = *it;
                    break;
                }
            }
        }
        const Id claimant = latest != 0 ? f.role_first(latest, "claimant") : 0;
        if (fits(claimant)) {
            return {T_CIV, claimant};
        }
        const Id town = f.nearest_town(hooks_detail::Place{0, 0, c.heart.region, c.heart.x, c.heart.y}, 0);
        const db::SettlementRow* u = town != 0 ? by_id(f.in.settlements, town) : nullptr;
        return u != nullptr && fits(u->owner_civ) ? Ref{T_CIV, u->owner_civ} : NONE;
    }

    // SHIELD(m): a realm the monster never struck, at odds with those it did.
    [[nodiscard]] Ref shield(Id monster) const {
        if (monster == 0) {
            return NONE;
        }
        const std::vector<Id> struck =
            struck_by(mf, monster, {"monster_raid", "settlement_overrun", "settlement_fled", "hold_lost"});
        std::set<Id> near;  // the realms at odds with a live realm of V
        for (const Id v : struck) {
            if (!f.live(v)) {
                continue;
            }
            for (const std::string_view kind : {std::string_view("war"), std::string_view("enmity")}) {
                const std::vector<Id>& with = mf.partners(kind, v);
                near.insert(with.begin(), with.end());
            }
        }
        Id best = 0;
        std::int64_t most = -1;
        for (const Id r : near) {  // ascending id: a tie keeps the smaller
            if (!f.live(r) || in_z(r) || std::binary_search(struck.begin(), struck.end(), r)) {
                continue;
            }
            std::int64_t sum = 0;
            for (const Id v : struck) {
                sum += mf.wars(r, v);
            }
            if (sum > most) {
                best = r;
                most = sum;
            }
        }
        return best != 0 ? Ref{T_CIV, best} : NONE;
    }

    // ENEMY(o): a live realm at odds with o, no vassal of it, by the wars between them.
    [[nodiscard]] Ref enemy(Id o) const {
        std::set<Id> near;
        for (const std::string_view kind : {std::string_view("war"), std::string_view("enmity")}) {
            const std::vector<Id>& with = mf.partners(kind, o);
            near.insert(with.begin(), with.end());
        }
        Id best = 0;
        std::int64_t most = -1;
        for (const Id e : near) {
            if (!f.live(e) || in_z(e) || mf.in_force("vassal", T_CIV, e, T_CIV, o)) {
                continue;
            }
            const std::int64_t n = mf.wars(e, o);
            if (n > most) {
                best = e;
                most = n;
            }
        }
        return best != 0 ? Ref{T_CIV, best} : NONE;
    }

    // VICTIM(m): the live realm the monster struck most often.
    [[nodiscard]] Ref victim(Id monster) const {
        std::map<Id, std::int64_t> counts;
        struck_by(mf, monster, {"monster_raid", "settlement_overrun", "settlement_fled", "hold_lost"}, &counts);
        Id best = 0;
        std::int64_t most = 0;
        for (const auto& [civ, n] : counts) {
            if (f.live(civ) && n > most) {
                best = civ;
                most = n;
            }
        }
        return best != 0 ? Ref{T_CIV, best} : NONE;
    }

    // SUCCESSOR(c) of an ended realm with conqueror k.
    [[nodiscard]] Ref successor(Id ended, Id conqueror) const {
        const db::CivilizationRow* row = by_id(f.in.civilizations, ended);
        if (row == nullptr) {
            return NONE;
        }
        Ref order = NONE, seceded = NONE, kin = NONE;
        for (const db::FactionRow& o : f.in.factions) {  // ascending id: the smallest
            if (o.kind == 3 && o.civ == ended && !o.ended_year) {
                order = {T_FACTION, o.id};
                break;
            }
        }
        Id away = 0;
        for (const Id id : f.of_entity(T_CIV, ended)) {
            const db::EventRow* e = f.event(id);
            if (e != nullptr && is_kind(f, *e, {"civ_seceded"}) && f.names(*e, "from", ended)) {
                const Id civ = f.role_first(*e, "civilization");
                if (f.live(civ) && (away == 0 || civ < away)) {
                    away = civ;
                }
            }
        }
        if (away != 0) {
            seceded = {T_CIV, away};
        }
        std::map<Id, std::int64_t> towns;
        for (const db::SettlementRow& u : f.in.settlements) {
            if (!u.ruined_year && u.founder_civ == ended && u.owner_civ != 0) {
                ++towns[u.owner_civ];
            }
        }
        Id best = 0;
        std::int64_t most = 0;
        for (const auto& [civ, n] : towns) {  // ascending id: a tie keeps the smaller
            const db::CivilizationRow* k = by_id(f.in.civilizations, civ);
            if (k != nullptr && !k->ended_year && k->race == row->race && civ != conqueror && n > most) {
                best = civ;
                most = n;
            }
        }
        if (best != 0) {
            kin = {T_CIV, best};
        }
        return first_free({order, seceded, kin});
    }

    // The smallest order with a sworn row in force naming one of the entities.
    [[nodiscard]] Ref sworn_order(std::initializer_list<Ref> named) const {
        for (const db::FactionRow& o : f.in.factions) {  // ascending id
            if (o.kind != 3 || o.ended_year) {
                continue;
            }
            for (const Ref& r : named) {
                if (r.second != 0 && mf.in_force("sworn", T_FACTION, o.id, r.first, r.second)) {
                    return {T_FACTION, o.id};
                }
            }
        }
        return NONE;
    }

    // The latest event of one kind naming (type, id) in role `as`; null none.
    [[nodiscard]] const db::EventRow* latest_of(std::string_view kind, Id type, Id id, std::string_view as) const {
        const Id k = HookFacts::kind(kind);
        const std::vector<Id>& events = f.of_entity(type, id);
        for (auto it = events.rbegin(); it != events.rend(); ++it) {
            const db::EventRow* e = f.event(*it);
            if (e != nullptr && e->kind == k && f.names(*e, as, id)) {
                return e;
            }
        }
        return nullptr;
    }

    void dark_lead();
    void by_kind();
};

// 9.6: V, and the lead of DARK.
void Lines::dark_lead() {
    const bool monster = c.kind == MATTER_KIND_HORROR_AWAKE || c.kind == MATTER_KIND_HORROR_SEALED ||
                         c.kind == MATTER_KIND_SCOURGE;
    if (!monster && c.kind != MATTER_KIND_DARK_RELIC) {
        return;
    }
    std::set<Id> v;
    Id god = 0;
    if (monster) {
        const db::MonsterRow* mo = by_id(f.in.monsters, c.subject);
        if (mo == nullptr) {
            return;
        }
        for (const Id civ : struck_by(mf, mo->id,
                                      {"monster_raid", "settlement_overrun", "settlement_fled", "deep_sealed",
                                       "hold_lost", "warren_sealed"})) {
            v.insert(civ);
        }
        for (const Id id : f.of_entity(T_MONSTER, mo->id)) {
            const db::EventRow* e = f.event(id);
            if (e != nullptr && is_kind(f, *e, {"ally_aided_hold"}) && f.names(*e, "monster", mo->id)) {
                const Id ally = f.role_first(*e, "ally");
                if (ally != 0) {
                    v.insert(ally);
                }
            }
        }
        for (const CoreActor& a : c.core) {
            if (a.type == T_CIV && a.id != 0 && (a.role == MATTER_ROLE_HEIR || a.role == MATTER_ROLE_WARDEN)) {
                v.insert(a.id);
            }
        }
        if (mo->born_event != 0 && f.event_kind(mo->born_event) == HookFacts::kind("divine_monster")) {
            god = f.role_first(mo->born_event, "actor");
        }
    } else {
        const db::ArtifactRow* a = by_id(f.in.artifacts, c.subject);
        if (a == nullptr) {
            return;
        }
        if (a->civ != 0) {
            v.insert(a->civ);
        }
        const db::ArtifactHoldingRow* h = f.open_holding(a->id);
        if (h != nullptr && h->state == 1 && h->holder_type == T_CIV && h->holder != 0) {
            v.insert(h->holder);
        }
        for (const Id id : f.of_entity(T_ARTIFACT, a->id)) {
            const db::EventRow* e = f.event(id);
            if (e != nullptr && is_kind(f, *e, {"artifact_corrupted", "artifact_cast_out"}) &&
                f.names(*e, "artifact", a->id)) {
                const Id civ = f.role_first(*e, "civilization");
                if (civ != 0) {
                    v.insert(civ);
                }
            }
        }
        god = a->god;
    }
    m.victims.assign(v.begin(), v.end());
    const auto set_dark = [this](const Ref& lead, int step) {
        dark = lead;
        m.dark_step = step;
    };
    // Step 1: its god's cult.
    if (mf.evil_god(god)) {
        const Ref cult = faithful(god);
        if (cult.first == T_FACTION) {
            set_dark(cult, 1);
            return;
        }
    }
    // Step 2: a wronged cult.
    const Id k108 = HookFacts::kind("cult_suppressed"), k131 = HookFacts::kind("cult_uncovered");
    Id best = 0;
    std::int64_t most = -1;
    for (const db::FactionRow& x : f.in.factions) {  // ascending id: a tie keeps the smaller
        if (x.kind != 1 || x.ended_year || !mf.evil_god(x.god)) {
            continue;
        }
        std::int64_t wrongs = 0;
        for (const Id id : f.of_entity(T_FACTION, x.id)) {
            const db::EventRow* e = f.event(id);
            if (e == nullptr || (e->kind != k108 && e->kind != k131) || !f.names(*e, "faction", x.id)) {
                continue;
            }
            const Id civ = f.role_first(*e, "civilization");
            wrongs += v.count(civ) != 0 && f.live(civ) ? 1 : 0;
        }
        bool hidden = false;
        for (const Id town : mf.hidden_towns(x.id, true)) {
            const db::SettlementRow* u = by_id(f.in.settlements, town);
            hidden = hidden || (u != nullptr && v.count(u->owner_civ) != 0 && f.live(u->owner_civ));
        }
        if ((wrongs > 0 || hidden) && wrongs > most) {
            best = x.id;
            most = wrongs;
        }
    }
    if (best != 0) {
        set_dark({T_FACTION, best}, 2);
        return;
    }
    // Step 3: an evil people at enmity with the victims.
    std::set<Id> near;
    for (const Id victim_realm : v) {
        if (!f.live(victim_realm)) {
            continue;
        }
        for (const std::string_view kind : {std::string_view("war"), std::string_view("enmity")}) {
            const std::vector<Id>& with = mf.partners(kind, victim_realm);
            near.insert(with.begin(), with.end());
        }
    }
    most = -1;
    for (const Id r : near) {  // ascending id
        if (!f.live(r) || !mf.evil_realm(r) || v.count(r) != 0) {
            continue;
        }
        std::int64_t sum = 0;
        for (const Id victim_realm : v) {
            sum += f.live(victim_realm) ? mf.wars(r, victim_realm) : 0;
        }
        if (sum > most) {
            best = r;
            most = sum;
        }
    }
    if (best != 0) {
        set_dark({T_CIV, best}, 3);
        return;
    }
    // Step 4: a cult near by.
    if (t.dark_reach_cells <= 0) {
        return;
    }
    const std::int64_t reach2 = t.dark_reach_cells * t.dark_reach_cells;
    std::int64_t nearest = 0;
    for (const db::FactionRow& x : f.in.factions) {  // ascending id: a tie keeps the smaller
        if (x.kind != 1 || x.ended_year || !mf.evil_god(x.god)) {
            continue;
        }
        const Loc court = mf.court_of(T_FACTION, x.id);
        if (court.form == 0) {
            continue;
        }
        const std::int64_t d = HookFacts::d2(court.x, court.y, c.heart.x, c.heart.y);
        if (d <= reach2 && (best == 0 || d < nearest)) {
            best = x.id;
            nearest = d;
        }
    }
    if (best != 0) {
        set_dark({T_FACTION, best}, 4);
    }
}

// 9.2: the lines of the kind, in the table's order.
void Lines::by_kind() {
    const Ref heart = MatterFacts::heart_entity(c.heart);
    const Ref subject{c.subject_type, c.subject};
    const Id heir = core_first(c, MATTER_ROLE_HEIR, T_CIV);
    const Id warden = core_first(c, MATTER_ROLE_WARDEN, T_CIV);
    const Id threat = core_first(c, MATTER_ROLE_THREAT, T_CIV);
    const auto realm = [](Id civ) { return Ref{T_CIV, civ}; };
    switch (c.kind) {
        case MATTER_KIND_HORROR_AWAKE: {
            const bool lost = c.state == MATTER_STATE_UNREDRESSED;
            add(realm(heir), lost ? MATTER_WANT_RECOVER : MATTER_WANT_DESTROY, lost ? heart : subject,
                MATTER_SIDE_RULE_FIRST);
            if (lost) {
                add(claim(c.heart.region), MATTER_WANT_POSSESS, heart, MATTER_SIDE_RULE_CLAIMANT);
            }
            add(shield(c.subject), MATTER_WANT_KEEP, subject, MATTER_SIDE_RULE_SHIELDED);
            break;
        }
        case MATTER_KIND_HORROR_SEALED: {
            const db::EventRow* x = f.event(c.event);
            const db::MonsterRow* mo = by_id(f.in.monsters, c.subject);
            if (x == nullptr || mo == nullptr) {
                fail("a sealed horror without its event or monster");
            }
            Ref ally = NONE;
            for (const Id id : f.of_entity(T_MONSTER, mo->id)) {  // ascending: the earliest
                const db::EventRow* e = f.event(id);
                if (e != nullptr && is_kind(f, *e, {"ally_aided_hold"}) && f.names(*e, "monster", mo->id)) {
                    ally = realm(f.role_first(*e, "ally"));
                    break;
                }
            }
            add(first_free({sworn_order({{T_SITE, mo->lair_site}, {T_SETTLEMENT, x->settlement}}), ally, realm(warden)}),
                MATTER_WANT_KEEP_SEALED, subject, MATTER_SIDE_RULE_KEEPER);
            const bool delved = f.role_first(*x, "site") != 0 || is_kind(f, *x, {"warren_sealed"});
            add(first_free({delved ? realm(f.role_first(*x, "civilization")) : NONE, realm(heir)}), MATTER_WANT_REOPEN,
                heart, MATTER_SIDE_RULE_OPPONENT);
            add(claim(c.heart.region), MATTER_WANT_REOPEN, heart, MATTER_SIDE_RULE_CLAIMANT);
            add(shield(c.subject), MATTER_WANT_REOPEN, heart, MATTER_SIDE_RULE_SHIELDED);
            break;
        }
        case MATTER_KIND_DARK_RELIC: {
            const db::ArtifactRow* a = by_id(f.in.artifacts, c.subject);
            const db::ArtifactHoldingRow* h = a != nullptr ? f.open_holding(a->id) : nullptr;
            if (a == nullptr || h == nullptr) {
                fail("a dark relic without its artifact or holding");
            }
            Ref bearer = NONE;
            if (h->state == 1 && h->holder_type == T_CIV) {
                bearer = realm(h->holder);
            } else if (h->state == 2 && h->holder_type == T_FIGURE) {
                bearer = {T_FIGURE, h->holder};
            }
            add(bearer, MATTER_WANT_KEEP, subject, MATTER_SIDE_RULE_FIRST);
            // r3 9.2.1: the realm that cast the relic out does not want it back; it
            // leads the side that would destroy it. The recover line has no "else".
            const Id k = mf.cast_out(a->id);
            if (a->civ != k) {
                add(realm(a->civ), MATTER_WANT_RECOVER, subject, MATTER_SIDE_RULE_OPPONENT);
            }
            const Ref caster = realm(k);
            if (free(caster)) {
                add(caster, MATTER_WANT_DESTROY, subject, MATTER_SIDE_RULE_ENEMY);
            } else {
                add(sworn_order({subject}), MATTER_WANT_KEEP_SEALED, subject, MATTER_SIDE_RULE_ENEMY);
            }
            if (mf.evil_god(a->god)) {
                add(faithful(a->god), MATTER_WANT_POSSESS, subject, MATTER_SIDE_RULE_FAITHFUL);
            }
            break;
        }
        case MATTER_KIND_HOARD_REGALIA: {
            const db::ArtifactRow* a = by_id(f.in.artifacts, c.subject);
            if (a == nullptr) {
                fail("a hoard without its artifact");
            }
            add(realm(a->civ), MATTER_WANT_RECOVER, subject, MATTER_SIDE_RULE_FIRST);
            const db::EventRow* occasion = a->occasion_event != 0 ? f.event(a->occasion_event) : nullptr;
            if (occasion != nullptr && is_kind(f, *occasion, {"succession_disputed"})) {
                add(first_free({realm(f.role_first(*occasion, "new_realm")),
                                Ref{T_FIGURE, f.role_first(*occasion, "claimant")}}),
                    MATTER_WANT_POSSESS, subject, MATTER_SIDE_RULE_CLAIMANT);
            }
            const db::EventRow* taken_event = latest_of("artifact_taken", T_ARTIFACT, a->id, "artifact");
            if (taken_event != nullptr) {
                add(realm(f.role_first(*taken_event, "from")), MATTER_WANT_RECOVER, subject, MATTER_SIDE_RULE_CLAIMANT);
            }
            add(shield(core_first(c, MATTER_ROLE_THREAT, T_MONSTER)), MATTER_WANT_KEEP, heart, MATTER_SIDE_RULE_SHIELDED);
            break;
        }
        case MATTER_KIND_SCOURGE: {
            const bool taken_town = c.state == MATTER_STATE_UNREDRESSED;  // o = 1: the lair holds a settlement
            if (taken_town) {
                add(realm(heir), MATTER_WANT_RECOVER, heart, MATTER_SIDE_RULE_FIRST);
            } else {
                add(victim(c.subject), MATTER_WANT_DESTROY, subject, MATTER_SIDE_RULE_FIRST);
            }
            const Id patron = core_first(c, MATTER_ROLE_PATRON, T_GOD);
            if (patron != 0) {
                add(faithful(patron), MATTER_WANT_KEEP, subject, MATTER_SIDE_RULE_FAITHFUL);
            }
            add(shield(c.subject), MATTER_WANT_KEEP, subject, MATTER_SIDE_RULE_SHIELDED);
            if (taken_town) {
                add(claim(c.heart.region), MATTER_WANT_POSSESS, heart, MATTER_SIDE_RULE_CLAIMANT);
            }
            break;
        }
        case MATTER_KIND_LAST_REFUGE: {
            add(realm(heir), MATTER_WANT_RESTORE, subject, MATTER_SIDE_RULE_FIRST);
            if (threat != 0) {
                const db::CivilizationRow* k = by_id(f.in.civilizations, threat);
                const bool finish = heir != 0 && k != nullptr && mf.joined("war", threat, heir) &&
                                    mf.race_band(c.subject, k->race) == 0;
                add(realm(threat), finish ? MATTER_WANT_DESTROY : MATTER_WANT_KEEP, subject, MATTER_SIDE_RULE_OPPONENT);
            }
            std::map<Id, std::int64_t> expellers;
            for (const Id id : c.x) {
                const db::EventRow* e = f.event(id);
                if (e != nullptr && is_kind(f, *e, {"people_expelled"})) {
                    const Id civ = f.role_first(*e, "civilization");
                    if (civ != 0 && civ != threat && f.live(civ)) {
                        ++expellers[civ];
                    }
                }
            }
            Id best = 0;
            std::int64_t most = 0;
            for (const auto& [civ, n] : expellers) {  // ascending id: a tie keeps the smaller
                if (n > most) {
                    best = civ;
                    most = n;
                }
            }
            add(realm(best), MATTER_WANT_KEEP, subject, MATTER_SIDE_RULE_ENEMY);
            break;
        }
        case MATTER_KIND_FALLEN_REALM:
            add(successor(c.subject, threat), MATTER_WANT_RESTORE, subject, MATTER_SIDE_RULE_SUCCESSOR);
            add(realm(threat), MATTER_WANT_KEEP, subject, MATTER_SIDE_RULE_OPPONENT);
            add(realm(mf.heart_holder(c.heart)), MATTER_WANT_KEEP, heart, MATTER_SIDE_RULE_HOLDER);
            break;
        case MATTER_KIND_LONG_WAR:
        case MATTER_KIND_OLD_ENMITY: {
            const Id holder = mf.controller(c.heart.region);
            int rule = MATTER_SIDE_RULE_FIRST;
            for (const CoreActor& a : c.core) {
                if (a.role == MATTER_ROLE_PARTY && a.type == T_CIV && rule <= MATTER_SIDE_RULE_OPPONENT) {
                    add(realm(a.id), a.id == holder ? MATTER_WANT_KEEP : MATTER_WANT_POSSESS, heart, rule);
                    ++rule;
                }
            }
            break;
        }
        case MATTER_KIND_DOMINION: {
            Id rebel = c.aux.empty() ? 0 : c.aux.front();
            for (const Id v : c.aux) {  // V by (since, id)
                if (mf.aggrieved(v, c.subject)) {
                    rebel = v;
                    break;
                }
            }
            add(realm(rebel), MATTER_WANT_THROW_OFF, subject, MATTER_SIDE_RULE_FIRST);
            add(subject, MATTER_WANT_KEEP, subject, MATTER_SIDE_RULE_OPPONENT);
            add(enemy(c.subject), MATTER_WANT_DESTROY, subject, MATTER_SIDE_RULE_ENEMY);
            break;
        }
        case MATTER_KIND_HIDDEN_FAITH: {
            const db::FactionRow* x = by_id(f.in.factions, c.subject);
            const bool evil = x != nullptr && mf.evil_god(x->god);
            add(subject, evil ? MATTER_WANT_KEEP_HIDDEN : MATTER_WANT_RESTORE, subject, MATTER_SIDE_RULE_FIRST);
            const int against = evil ? MATTER_WANT_EXPOSE : MATTER_WANT_DESTROY;
            add(realm(warden), against, subject, MATTER_SIDE_RULE_OPPONENT);
            const Id holder = mf.heart_holder(c.heart);
            if (holder != warden) {
                add(realm(holder), against, subject, MATTER_SIDE_RULE_HOLDER);
            }
            break;
        }
        case MATTER_KIND_BLIGHTED_LAND: {
            add(realm(heir), MATTER_WANT_RESTORE, heart, MATTER_SIDE_RULE_FIRST);
            const Id caster = f.role_first(c.subject, "figure");
            const db::FigureRow* g = caster != 0 ? by_id(f.in.figures, caster) : nullptr;
            if (g != nullptr && !g->died) {
                add({T_FIGURE, caster}, MATTER_WANT_KEEP, heart, MATTER_SIDE_RULE_OPPONENT);
            } else if (g != nullptr && heir != 0 && g->civ != 0 && mf.at_odds(g->civ, heir)) {
                add(realm(g->civ), MATTER_WANT_KEEP, heart, MATTER_SIDE_RULE_OPPONENT);
            }
            add(claim(c.heart.region), MATTER_WANT_POSSESS, heart, MATTER_SIDE_RULE_CLAIMANT);
            break;
        }
        case MATTER_KIND_GREAT_DELVE: {
            const Id s = mf.owner_site(c.subject);
            Id founder = 0;
            if (const db::SiteRow* row = by_id(f.in.sites, s)) {
                founder = row->founder_civ;
            } else if (const db::DerivedSiteRow* dr = by_id(f.in.derived_sites, s)) {
                founder = dr->founder_civ;
            }
            add(realm(founder), MATTER_WANT_RECOVER, heart, MATTER_SIDE_RULE_FIRST);
            add(claim(c.heart.region), MATTER_WANT_POSSESS, heart, MATTER_SIDE_RULE_CLAIMANT);
            break;
        }
        case MATTER_KIND_ELDER_SEAT: {
            const db::CivilizationRow* row = by_id(f.in.civilizations, c.subject);
            if (row == nullptr) {
                fail("an elder seat without its realm");
            }
            if (row->ended_year) {
                const Id conqueror = row->ending_event != 0 ? mf.first_of_type(row->ending_event, T_CIV, row->id) : 0;
                add(successor(row->id, conqueror), MATTER_WANT_RESTORE, subject, MATTER_SIDE_RULE_SUCCESSOR);
                add(realm(conqueror), MATTER_WANT_KEEP, subject, MATTER_SIDE_RULE_OPPONENT);
                add(realm(mf.heart_holder(c.heart)), MATTER_WANT_KEEP, heart, MATTER_SIDE_RULE_HOLDER);
            } else {
                add(subject, MATTER_WANT_KEEP, subject, MATTER_SIDE_RULE_FIRST);
                add(enemy(row->id), MATTER_WANT_POSSESS, subject, MATTER_SIDE_RULE_ENEMY);
            }
            break;
        }
        case MATTER_KIND_REALM_BESIEGED: {
            add(subject, MATTER_WANT_RESTORE, subject, MATTER_SIDE_RULE_FIRST);
            add(realm(threat), MATTER_WANT_POSSESS, subject, MATTER_SIDE_RULE_OPPONENT);
            for (const Id away : c.aux) {  // ascending id
                add(realm(away), MATTER_WANT_KEEP, subject, MATTER_SIDE_RULE_ENEMY);
            }
            const Id beast = core_first(c, MATTER_ROLE_THREAT, T_MONSTER);
            if (beast != 0) {
                add(shield(beast), MATTER_WANT_KEEP, subject, MATTER_SIDE_RULE_SHIELDED);
            }
            break;
        }
        default: break;
    }
}

// --- 8: stances ------------------------------------------------------------------------------------

// The events of xs (ascending) that are among the events naming (type, id), ascending.
template <class Fn>
bool any_event_of(const MatterFacts& mf, std::span<const Id> x, Id type, Id id, const Fn& test) {
    for (const Id e : mf.f.of_entity(type, id)) {
        if (std::binary_search(x.begin(), x.end(), e)) {
            const db::EventRow* row = mf.f.event(e);
            if (row != nullptr && test(*row)) {
                return true;
            }
        }
    }
    return false;
}

// 8: test n (1 to 7) of p against q.
bool test_holds(const MatterFacts& mf, int test, const Ref& p, const Ref& q, std::span<const Id> x) {
    const HookFacts& f = mf.f;
    const bool p_realm = p.first == T_CIV, q_realm = q.first == T_CIV;
    const bool p_faction = p.first == T_FACTION, p_order = p_faction && mf.is_order(p.second);
    const bool q_order = q.first == T_FACTION && mf.is_order(q.second);
    const bool q_monster = q.first == T_MONSTER;
    const Id a = p.second, b = q.second;
    switch (test) {
        case 1: return p_realm && q_realm && mf.in_force("vassal", T_CIV, a, T_CIV, b);
        case 2: {
            if (p_realm && q_order) {
                const db::FactionRow* o = by_id(f.in.factions, b);
                return o != nullptr && mf.serves(b) == a && a != o->civ;
            }
            if (p_realm && q.first == T_FIGURE) {
                const db::FigureRow* g = by_id(f.in.figures, b);
                if (g == nullptr || g->status != 2) {
                    return false;
                }
                const Id k82 = HookFacts::kind("exiled");
                const std::vector<Id>& events = f.of_entity(T_FIGURE, b);
                for (auto it = events.rbegin(); it != events.rend(); ++it) {  // the latest
                    const db::EventRow* e = f.event(*it);
                    if (e != nullptr && e->kind == k82 && f.names(*e, "figure", b)) {
                        return f.names(*e, "host", a);
                    }
                }
            }
            return false;
        }
        case 3:
            return p_realm && q_realm && any_event_of(mf, x, T_CIV, a, [&](const db::EventRow& e) {
                       return is_kind(f, e, {"ally_refused", "ally_withdrew"}) && f.names(e, "ally", a) &&
                              f.names(e, "partner", b);
                   });
        case 4: {
            if (p_realm && q_realm) {
                return mf.at_odds(a, b);
            }
            if (p_order && q_realm) {
                const Id k138 = HookFacts::kind("order_seat_lost");
                const std::vector<Id>& events = f.of_entity(T_FACTION, a);
                for (auto it = events.rbegin(); it != events.rend(); ++it) {  // the latest
                    const db::EventRow* e = f.event(*it);
                    if (e != nullptr && e->kind == k138 && f.names(*e, "order", a)) {
                        return f.names(*e, "taker", b);
                    }
                }
            }
            return false;
        }
        case 5: {
            if (p_realm && q_realm) {
                // r3 8: the event clause does not hold for a parted pair (F1).
                return mf.joined("alliance", a, b) || (!mf.parted(a, b) && any_event_of(mf, x, T_CIV, a, [&](const db::EventRow& e) {
                           if (is_kind(f, e, {"ally_joined_war", "ally_aided_hold"})) {
                               return f.names(e, "ally", a) && f.names(e, "partner", b);
                           }
                           if (is_kind(f, e, {"overlord_defended"})) {
                               return f.names(e, "overlord", a) && f.names(e, "vassal", b);
                           }
                           if (is_kind(f, e, {"allied_battle", "battle_led"})) {
                               return (f.names(e, "winner_ally", a) && f.names(e, "winner", b)) ||
                                      (f.names(e, "loser_ally", a) && f.names(e, "loser", b));
                           }
                           return false;
                       }));
            }
            if (p_order && q_realm) {
                return mf.serves(a) == b;
            }
            if (p_realm && q_order) {
                const db::FactionRow* o = by_id(f.in.factions, b);
                return o != nullptr && mf.serves(b) == a && a == o->civ;
            }
            return false;
        }
        case 6: {
            if (p_realm && q_monster) {
                for (const Id id : f.of_entity(T_MONSTER, b)) {
                    const db::EventRow* e = f.event(id);
                    if (e == nullptr || !f.names(*e, "monster", b) || !f.names(*e, "civilization", a)) {
                        continue;
                    }
                    if (is_kind(f, *e, {"monster_driven_off", "hero_rose"}) ||
                        (is_kind(f, *e, {"order_founded"}) && f.not_ended(f.role_first(*e, "order")))) {
                        return true;
                    }
                }
                return false;
            }
            if (p_order && q_monster) {
                const db::FactionRow* o = by_id(f.in.factions, a);
                const db::EventRow* e = o != nullptr && o->founding_event != 0 ? f.event(o->founding_event) : nullptr;
                return e != nullptr && is_kind(f, *e, {"order_founded"}) && f.names(*e, "monster", b);
            }
            return false;
        }
        case 7: {
            if (p_realm && q_monster) {
                for (const Id id : f.of_entity(T_MONSTER, b)) {
                    const db::EventRow* e = f.event(id);
                    if (e != nullptr &&
                        is_kind(f, *e, {"monster_raid", "settlement_overrun", "settlement_fled", "hold_lost"}) &&
                        f.names(*e, "monster", b) && f.names(*e, "civilization", a)) {
                        return true;
                    }
                }
                return false;
            }
            if (p_realm && q_realm) {
                return any_event_of(mf, x, T_CIV, a, [&](const db::EventRow& e) {
                    return is_kind(f, e, {"sacked", "settlement_captured"}) && f.names(e, "attacker", b) &&
                           f.names(e, "defender", a);
                });
            }
            if (p_faction && q_realm) {
                for (const Id id : f.of_entity(T_FACTION, a)) {
                    const db::EventRow* e = f.event(id);
                    if (e != nullptr && is_kind(f, *e, {"cult_suppressed", "cult_uncovered"}) &&
                        f.names(*e, "faction", a) && f.names(*e, "civilization", b)) {
                        return true;
                    }
                }
            }
            return false;
        }
        default: return false;
    }
}

constexpr std::array<int, 8> STANCE_OF_TEST = {0,
                                               MATTER_STANCE_VASSAL,
                                               MATTER_STANCE_SHELTERING,
                                               MATTER_STANCE_REFUSED,
                                               MATTER_STANCE_ENEMY,
                                               MATTER_STANCE_ALLY,
                                               MATTER_STANCE_HUNTING,
                                               MATTER_STANCE_VICTIM};

int find_actor(const Composed& m, Id type, Id id) {
    for (std::size_t i = 0; i < m.actors.size(); ++i) {
        if (m.actors[i].type == type && m.actors[i].id == id) {
            return static_cast<int>(i) + 1;
        }
    }
    return 0;
}

bool equivalent(const Cand& c, const Ref& a, const Ref& b) {
    const Ref subject{c.subject_type, c.subject}, heart = MatterFacts::heart_entity(c.heart);
    const auto prize = [&](const Ref& r) { return r == subject || r == heart; };
    return a == b || (prize(a) && prize(b));
}

bool sides_opposed(const Composed& m, const SideOut& a, const SideOut& b) {
    return opposed(m.cand, a.want, {a.want_type, a.want_ref}, b.want, {b.want_type, b.want_ref});
}

// 9.5: the first side opposed to side s (1-based); 0 none.
int first_opposed(const Composed& m, int s) {
    if (s < 1 || s > static_cast<int>(m.sides.size())) {
        return 0;
    }
    for (std::size_t i = 0; i < m.sides.size(); ++i) {
        if (static_cast<int>(i) + 1 != s && sides_opposed(m, m.sides[i], m.sides[static_cast<std::size_t>(s - 1)])) {
            return static_cast<int>(i) + 1;
        }
    }
    return 0;
}

// r3 0: allied(a, b), two leads: test 1 (the vassal not aggrieved), test 2
// or test 5 of 8 one way or the other; their realms not at odds, not parted.
bool allied(const MatterFacts& mf, const Ref& a, const Ref& b, std::span<const Id> x) {
    const auto one_way = [&](const Ref& p, const Ref& q) {
        if (test_holds(mf, 1, p, q, x) && !mf.aggrieved(p.second, q.second)) {
            return true;
        }
        return test_holds(mf, 2, p, q, x) || test_holds(mf, 5, p, q, x);
    };
    if (a == b || (!one_way(a, b) && !one_way(b, a))) {
        return false;
    }
    const Id ra = mf.realm_of(a), rb = mf.realm_of(b);
    return !(ra != 0 && rb != 0 && mf.at_odds(ra, rb)) && !mf.parted(ra, rb);
}

// 6.1 over a vector of sides, the side at `skip` left out (npos: none).
bool two_sided_of(const MatterFacts& mf, const Composed& m, const std::vector<SideOut>& sides, std::size_t skip) {
    for (std::size_t a = 0; a < sides.size(); ++a) {
        for (std::size_t b = a + 1; b < sides.size(); ++b) {
            if (a == skip || b == skip) {
                continue;
            }
            if (opener_of(mf, {sides[a].lead_type, sides[a].lead}).second != 0 &&
                opener_of(mf, {sides[b].lead_type, sides[b].lead}).second != 0 &&
                sides_opposed(m, sides[a], sides[b])) {
                return true;
            }
        }
    }
    return false;
}

// r3 9.2.2: allied leads that want the same thing are one side. t = 2, 3, ...
// in seq order is merged into the smallest earlier kept side that passes the
// four tests; the kept sides keep their order.
void merge_sides(const MatterFacts& mf, Composed& m) {
    std::vector<SideOut>& sides = m.sides;
    for (std::size_t t = 1; t < sides.size();) {
        bool merged = false;
        for (std::size_t s = 0; s < t && !merged; ++s) {
            const SideOut& a = sides[s];
            const SideOut& b = sides[t];
            if (a.rule == MATTER_SIDE_RULE_DARK || b.rule == MATTER_SIDE_RULE_DARK) {
                continue;  // 1
            }
            if (a.want != b.want || a.want_type != b.want_type || a.want_ref != b.want_ref) {
                continue;  // 2: equal objects, not equivalent ones
            }
            const Ref lead_s{a.lead_type, a.lead}, lead_t{b.lead_type, b.lead};
            if (!allied(mf, lead_t, lead_s, m.cand.x)) {
                continue;  // 3
            }
            if (b.want == MATTER_WANT_RECOVER || b.want == MATTER_WANT_POSSESS) {
                const Ref holder = mf.holder_of_object(b.want_type, b.want_ref);
                const Id realm = mf.realm_of(lead_t);
                if (holder.second != 0 && (holder == lead_t || (realm != 0 && holder == Ref{T_CIV, realm}))) {
                    continue;  // 3: a co-lead is never the loser of its own side's ending
                }
            }
            if (two_sided_of(mf, m, sides, sides.size()) && !two_sided_of(mf, m, sides, t)) {
                continue;  // 4: the guard
            }
            sides[s].co_leads.push_back(lead_t);
            sides.erase(sides.begin() + static_cast<std::ptrdiff_t>(t));
            merged = true;
        }
        if (!merged) {
            ++t;
        }
    }
}

// 11.1: the voice of a lead by its own rule, as a figure; 0 none.
Id own_voice(const MatterFacts& mf, const Ref& lead) {
    const HookFacts& f = mf.f;
    Id voice = 0;
    if (lead.first == T_CIV) {
        voice = f.ruler_at_end(lead.second);
    } else if (lead.first == T_FACTION) {
        const db::FactionRow* x = by_id(f.in.factions, lead.second);
        voice = x == nullptr ? 0 : (x->kind == 3 ? mf.master(x->id) : x->founder);
    } else if (lead.first == T_FIGURE) {
        voice = lead.second;
    }
    return voice != 0 && f.alive(voice) ? voice : 0;
}

// r3 11.1.1 row 4: the live realm of the smallest id that took the faith of
// cult x in and has not turned on it; 0 none.
Id host_of_cult(const MatterFacts& mf, Id cult) {
    const HookFacts& f = mf.f;
    const Id k107 = HookFacts::kind("cult_adopted"), k108 = HookFacts::kind("cult_suppressed"),
             k130 = HookFacts::kind("faith_changed"), k131 = HookFacts::kind("cult_uncovered");
    std::map<Id, bool> took;  // realm -> its latest event about the cult is an adoption
    for (const Id id : f.of_entity(T_FACTION, cult)) {  // ascending: the latest stays
        const db::EventRow* e = f.event(id);
        if (e == nullptr || (e->kind != k107 && e->kind != k108 && e->kind != k130 && e->kind != k131)) {
            continue;
        }
        const Id civ = f.role_first(*e, "civilization");
        if (civ != 0) {
            took[civ] = e->kind == k107 || (e->kind == k130 && f.names(*e, "faction", cult));
        }
    }
    for (const auto& [civ, good] : took) {  // ascending id
        if (good && f.live(civ)) {
            return civ;
        }
    }
    return 0;
}

// 11.1 and r3 11.1.1: the voice of each side as a figure, and the realm of a borrowed court.
void find_voices(const MatterFacts& mf, Composed& m) {
    const HookFacts& f = mf.f;
    std::vector<Id> voices;  // pass 1, in side order (a figure that leads is its own voice, I-5)
    std::vector<Id> speaking;  // every figure that is the voice of a side
    for (SideOut& s : m.sides) {
        s.voice_figure = 0;
        s.court_realm = 0;
        if (s.lead_type == T_FIGURE) {
            speaking.push_back(s.lead);
            continue;
        }
        const Id voice = own_voice(mf, {s.lead_type, s.lead});
        if (voice == 0 || std::find(voices.begin(), voices.end(), voice) != voices.end()) {
            continue;
        }
        voices.push_back(voice);
        speaking.push_back(voice);
        s.voice_figure = voice;
    }
    for (SideOut& s : m.sides) {  // pass 2
        if (s.lead_type != T_FACTION || s.voice_figure != 0 || opener_of(mf, {s.lead_type, s.lead}).second == 0) {
            continue;
        }
        std::vector<std::pair<Id, Id>> candidates;  // (figure, the realm of its court; 0: the lead's own)
        for (const Ref& co : s.co_leads) {
            candidates.emplace_back(own_voice(mf, co), 0);
        }
        const db::FactionRow* x = by_id(f.in.factions, s.lead);
        if (x != nullptr && x->kind == 3) {
            const Id served = mf.serves(x->id);
            if (served != 0 && f.live(served)) {
                candidates.emplace_back(f.ruler_at_end(served), served);
            }
            if (x->civ != 0 && x->civ != served && f.live(x->civ)) {
                candidates.emplace_back(f.ruler_at_end(x->civ), x->civ);
            }
        } else if (x != nullptr && x->kind == 1) {
            const Id host = host_of_cult(mf, x->id);
            if (host != 0) {
                candidates.emplace_back(f.ruler_at_end(host), host);
            }
        }
        for (const auto& [figure, realm] : candidates) {
            if (figure != 0 && f.alive(figure) && std::find(speaking.begin(), speaking.end(), figure) == speaking.end()) {
                s.voice_figure = figure;
                s.court_realm = realm;
                speaking.push_back(figure);
                break;
            }
        }
    }
}

// 8: the stance of an actor and the entity it points at. seq: its row (1-based); 0 for a
// party that is no actor yet (10.3), which is no voice and no co-lead.
void stance_of(const MatterFacts& mf, const Composed& m, const ActorOut& p, int seq, const std::vector<Ref>& targets,
               ActorOut& out) {
    const HookFacts& f = mf.f;
    const Cand& c = m.cand;
    const Ref self{p.type, p.id};
    const auto set = [&out](int stance, const Ref& toward) {
        out.stance = stance;
        out.toward_type = toward.first;
        out.toward = toward.second;
    };
    set(MATTER_STANCE_NONE, NONE);
    // A voice, whatever its role: 9, toward the lead it speaks for (lead ruling L-E14). A figure
    // that leads a side is its own voice and keeps the stance of its tests.
    for (const SideOut& s : m.sides) {
        if (seq != 0 && s.voice == seq && s.lead_seq != s.voice) {
            set(MATTER_STANCE_SPEAKS, {s.lead_type, s.lead});
            return;
        }
    }
    if (p.role == MATTER_ROLE_VOICE) {
        return;
    }
    // r3 8: a co-lead: the first of tests 1, 2 and 5 toward its side's lead, else ally of it.
    for (const SideOut& s : m.sides) {
        if (seq == 0 || std::find(s.co_lead_seqs.begin(), s.co_lead_seqs.end(), seq) == s.co_lead_seqs.end()) {
            continue;
        }
        const Ref lead{s.lead_type, s.lead};
        int stance = MATTER_STANCE_ALLY;
        for (const int test : {1, 2, 5}) {
            if (test_holds(mf, test, self, lead, c.x)) {
                stance = STANCE_OF_TEST[static_cast<std::size_t>(test)];
                break;
            }
        }
        set(stance, lead);
        return;
    }
    if (p.type == T_GOD) {
        const db::MonsterRow* mo = c.subject_type == T_MONSTER ? by_id(f.in.monsters, c.subject) : nullptr;
        const db::ArtifactRow* a = c.subject_type == T_ARTIFACT ? by_id(f.in.artifacts, c.subject) : nullptr;
        if (mo != nullptr && mo->born_event != 0 && f.event_kind(mo->born_event) == HookFacts::kind("divine_monster") &&
            f.role_first(mo->born_event, "actor") == p.id) {
            set(MATTER_STANCE_PATRON, {T_MONSTER, mo->id});
        } else if (a != nullptr && a->god == p.id) {
            set(MATTER_STANCE_PATRON, {T_ARTIFACT, a->id});
        } else {
            for (const ActorOut& o : m.actors) {
                const db::FactionRow* x = o.type == T_FACTION ? by_id(f.in.factions, o.id) : nullptr;
                if (x != nullptr && x->god == p.id) {
                    set(MATTER_STANCE_PATRON, {T_FACTION, x->id});
                    break;
                }
            }
        }
        return;
    }
    const bool live_realm = p.type == T_CIV && f.live(p.id);
    const bool faction = p.type == T_FACTION && f.not_ended(p.id);
    const bool alive = p.type == T_FIGURE && f.alive(p.id);
    const bool monster = p.type == T_MONSTER && f.living_monster(p.id);
    if (monster || alive) {  // the holder of the subject artifact or of a key
        const auto holds = [&](Id artifact) {
            const db::ArtifactHoldingRow* h = f.open_holding(artifact);
            return h != nullptr && h->holder_type == p.type && h->holder == p.id && (h->state == 2 || h->state == 3);
        };
        if (c.subject_type == T_ARTIFACT && holds(c.subject)) {
            set(MATTER_STANCE_HOLDING, {T_ARTIFACT, c.subject});
            return;
        }
        for (const KeyOut& k : m.keys) {
            if (k.type == T_ARTIFACT && holds(k.ref)) {
                set(MATTER_STANCE_HOLDING, {T_ARTIFACT, k.ref});
                return;
            }
        }
    }
    if (!live_realm && !faction) {
        return;  // a race, a monster, a figure, an ended realm or faction
    }
    for (int test = 1; test <= 7; ++test) {
        for (const Ref& q : targets) {
            if (q != self && test_holds(mf, test, self, q, c.x)) {
                set(STANCE_OF_TEST[static_cast<std::size_t>(test)], q);
                return;
            }
        }
    }
    // Test 8: holding.
    const Ref heart = MatterFacts::heart_entity(c.heart);
    if (live_realm) {
        if (mf.heart_holder(c.heart) == p.id) {
            set(MATTER_STANCE_HOLDING, heart);
            return;
        }
        for (const KeyOut& k : m.keys) {
            if (k.holder == p.id) {
                set(MATTER_STANCE_HOLDING, {k.type, k.ref});
                return;
            }
        }
        const db::ArtifactHoldingRow* h = c.subject_type == T_ARTIFACT ? f.open_holding(c.subject) : nullptr;
        if (h != nullptr && h->state == 1 && h->holder_type == T_CIV && h->holder == p.id) {
            set(MATTER_STANCE_HOLDING, {T_ARTIFACT, c.subject});
        }
        return;
    }
    if (mf.is_order(p.id)) {
        if (mf.in_force("sworn", T_FACTION, p.id, c.subject_type, c.subject)) {
            set(MATTER_STANCE_HOLDING, {c.subject_type, c.subject});
            return;
        }
        // Lead ruling L-E7: sworn to the heart's site or settlement: toward the heart entity.
        if ((c.heart.form == MATTER_FORM_SITE && mf.in_force("sworn", T_FACTION, p.id, T_SITE, c.heart.site)) ||
            (c.heart.settlement != 0 && mf.in_force("sworn", T_FACTION, p.id, T_SETTLEMENT, c.heart.settlement))) {
            set(MATTER_STANCE_HOLDING, heart);
            return;
        }
        for (const KeyOut& k : m.keys) {
            if (k.type == T_ARTIFACT && mf.in_force("sworn", T_FACTION, p.id, T_ARTIFACT, k.ref)) {
                set(MATTER_STANCE_HOLDING, {T_ARTIFACT, k.ref});
                return;
            }
        }
    }
}

// 10.2: the endings of the sides and the kind's extras.
void compose_endings(const MatterFacts& mf, const MatterTuning& t, Composed& m) {
    const HookFacts& f = mf.f;
    const Cand& c = m.cand;
    m.endings.clear();
    const auto held = [&m](int outcome, const Ref& object, const Ref& gainer, bool with_gainer) {
        for (std::size_t i = 0; i < m.endings.size(); ++i) {
            const EndingOut& e = m.endings[i];
            if (e.outcome == outcome && e.object_type == object.first && e.object == object.second &&
                (!with_gainer || (e.gainer_type == gainer.first && e.gainer == gainer.second))) {
                return static_cast<int>(i) + 1;
            }
        }
        return 0;
    };
    const auto make = [&](int outcome, const Ref& object, const Ref& lead, int side) {
        EndingOut e;
        e.outcome = outcome;
        e.object_type = object.first;
        e.object = object.second;
        e.gainer_type = lead.first;
        e.gainer = lead.second;
        e.side = side;
        Ref opp = NONE;
        const int against = side != 0 ? first_opposed(m, side) : 0;
        if (against != 0) {
            const SideOut& o = m.sides[static_cast<std::size_t>(against - 1)];
            opp = {o.lead_type, o.lead};
        }
        Ref loser = NONE;
        const bool contained = c.state == MATTER_STATE_CONTAINED;
        switch (outcome) {
            case MATTER_WANT_DESTROY:
                loser = object;
                e.seal = contained ? MATTER_SEAL_LOOSED : MATTER_SEAL_NONE;
                break;
            case MATTER_WANT_KEEP_SEALED: e.seal = MATTER_SEAL_CONTAINED; break;
            case MATTER_WANT_REOPEN: e.seal = MATTER_SEAL_LOOSED; break;
            case MATTER_WANT_RECOVER:
            case MATTER_WANT_POSSESS: {
                const Ref holder = mf.holder_of_object(object.first, object.second);
                // Lead ruling L-E13: an item nobody holds loses the opposing lead.
                loser = holder.second != 0 && holder != lead ? holder : opp;
                break;
            }
            case MATTER_WANT_RESTORE: loser = opp; break;
            case MATTER_WANT_KEEP:
                loser = opp;
                e.seal = contained ? MATTER_SEAL_CONTAINED : MATTER_SEAL_NONE;
                break;
            case MATTER_WANT_THROW_OFF: loser = object; break;
            case MATTER_WANT_EXPOSE:
                loser = object;
                e.seal = MATTER_SEAL_LOOSED;
                break;
            case MATTER_WANT_KEEP_HIDDEN: e.seal = MATTER_SEAL_CONTAINED; break;
            case MATTER_WANT_UNLEASH: {
                loser = opp;
                if (loser.second == 0) {
                    for (const Id v : m.victims) {  // ascending: the smallest live realm of V
                        if (f.live(v)) {
                            loser = {T_CIV, v};
                            break;
                        }
                    }
                }
                e.seal = MATTER_SEAL_LOOSED;
                break;
            }
            default: break;  // reconcile: no gainer, no loser
        }
        if (outcome == MATTER_WANT_RECONCILE) {
            e.gainer_type = 0;
            e.gainer = 0;
        }
        e.loser_type = loser.second != 0 ? loser.first : 0;
        e.loser = loser.second;
        return e;
    };
    // 1: the sides in order (the fallback side adds none, 9.3 and L-E6).
    for (std::size_t i = 0; i < m.sides.size(); ++i) {
        SideOut& s = m.sides[i];
        if (s.rule == MATTER_SIDE_RULE_FALLBACK) {
            continue;
        }
        const Ref object{s.want_type, s.want_ref}, lead{s.lead_type, s.lead};
        int at = held(s.want, object, lead, true);
        if (at == 0 && static_cast<std::int64_t>(m.endings.size()) < t.endings_max) {
            m.endings.push_back(make(s.want, object, lead, static_cast<int>(i) + 1));
            at = static_cast<int>(m.endings.size());
        }
        s.ending = at;
    }
    // 2: the extras, gainer none.
    const std::array<Extra, 2> extras = extras_of(c);
    for (const Extra& x : extras) {
        const bool room = static_cast<std::int64_t>(m.endings.size()) < t.endings_max;
        const bool add = x.star ? room && held(x.outcome, x.object, NONE, false) == 0
                                : m.endings.size() < 2 && held(x.outcome, x.object, NONE, true) == 0;
        if (add) {
            m.endings.push_back(make(x.outcome, x.object, NONE, 0));
        }
    }
    // L-E6: the fallback side's ending is the kind's first extra ending.
    for (SideOut& s : m.sides) {
        if (s.rule != MATTER_SIDE_RULE_FALLBACK) {
            continue;
        }
        const Ref object{s.want_type, s.want_ref};
        int at = held(s.want, object, NONE, true);
        if (at == 0) {
            at = held(s.want, object, NONE, false);
        }
        if (at == 0 && static_cast<std::int64_t>(m.endings.size()) < t.endings_max) {
            m.endings.push_back(make(s.want, object, NONE, 0));
            at = static_cast<int>(m.endings.size());
        }
        s.ending = at != 0 ? at : 1;
    }
}

// The same test as hook_links' giver: a hook of the opener (11.2).
bool hook_of_opener(const MatterFacts& mf, const db::QuestHookRow& h, const SideOut& s, Id voice) {
    const Ref giver{h.giver_type, h.giver_id};
    if (giver == Ref{s.open_type, s.open_ref}) {
        return true;
    }
    if (voice != 0 && giver == Ref{T_FIGURE, voice}) {
        return true;
    }
    if (s.open_type != T_CIV) {
        return false;
    }
    if (giver.first == T_SETTLEMENT) {
        const db::SettlementRow* u = by_id(mf.f.in.settlements, giver.second);
        return u != nullptr && !u->ruined_year && u->owner_civ == s.open_ref;
    }
    return giver.first == T_FACTION && mf.is_order(giver.second) && mf.serves(giver.second) == s.open_ref;
}

// 11.2: the service a side would value.
void service_of(const MatterFacts& mf, const Composed& m, SideOut& s) {
    const HookFacts& f = mf.f;
    s.service = MATTER_SERVICE_STANDING;
    s.service_type = s.service_ref = s.service_hook = 0;
    if (s.open_type == 0) {
        return;
    }
    const Id voice = s.voice != 0 ? m.actors[static_cast<std::size_t>(s.voice - 1)].id : 0;
    const Id voice_figure = s.voice != 0 && m.actors[static_cast<std::size_t>(s.voice - 1)].type == T_FIGURE ? voice : 0;
    Id own = 0, part = 0;
    for (const db::QuestHookRow& h : mf.in.quest_hooks) {  // ascending id: the smallest of each
        if (!hook_of_opener(mf, h, s, voice_figure)) {
            continue;
        }
        const bool linked = std::any_of(m.hooks.begin(), m.hooks.end(),
                                        [&h](const std::pair<Id, int>& l) { return l.first == h.id; });
        if (linked && part == 0) {
            part = h.id;
        } else if (!linked && own == 0) {
            own = h.id;
        }
    }
    if (own != 0) {
        s.service = MATTER_SERVICE_OWN_WORK;
        s.service_hook = own;
        return;
    }
    const auto set = [&s](int service, Id type, Id ref) {
        s.service = service;
        s.service_type = type;
        s.service_ref = ref;
    };
    if (s.open_type == T_CIV) {
        const Id c = s.open_ref;
        for (const Id other : mf.partners("war", c)) {  // ascending: the smallest live realm
            if (f.live(other)) {
                set(MATTER_SERVICE_FOE, T_CIV, other);
                return;
            }
        }
        Id foe = 0;
        std::int64_t most = -1;
        for (const Id other : mf.partners("enmity", c)) {
            if (f.live(other) && mf.wars(c, other) > most) {
                foe = other;
                most = mf.wars(c, other);
            }
        }
        if (foe != 0) {
            set(MATTER_SERVICE_FOE, T_CIV, foe);
            return;
        }
        const std::vector<Id>& events = f.of_entity(T_CIV, c);
        for (auto it = events.rbegin(); it != events.rend(); ++it) {  // the latest first
            const db::EventRow* e = f.event(*it);
            if (e == nullptr || !is_kind(f, *e, {"monster_raid", "settlement_overrun", "settlement_fled"}) ||
                !f.names(*e, "civilization", c)) {
                continue;
            }
            const Id monster = f.role_first(*e, "monster");
            if (f.living_monster(monster) && find_actor(m, T_MONSTER, monster) == 0) {
                set(MATTER_SERVICE_MONSTER, T_MONSTER, monster);
                return;
            }
        }
        for (const db::ArtifactRow& a : f.in.artifacts) {  // ascending id
            if (a.civ != c || (m.cand.subject_type == T_ARTIFACT && m.cand.subject == a.id)) {
                continue;
            }
            const db::ArtifactHoldingRow* h = f.open_holding(a.id);
            if (h != nullptr && !(h->state == 1 && h->holder_type == T_CIV && h->holder == c)) {
                set(MATTER_SERVICE_RELIC, T_ARTIFACT, a.id);
                return;
            }
        }
        const db::SettlementRow* town = nullptr;
        for (const db::SettlementRow& u : f.in.settlements) {  // ascending id: a tie keeps the smaller
            if (!u.ruined_year && u.founder_civ == c && u.owner_civ != c && f.live(u.owner_civ) &&
                (town == nullptr || u.population > town->population)) {
                town = &u;
            }
        }
        if (town != nullptr) {
            set(MATTER_SERVICE_TOWN, T_SETTLEMENT, town->id);
            return;
        }
    }
    if (s.open_type == T_FACTION && mf.is_cult(s.open_ref)) {
        const db::FactionRow* x = by_id(f.in.factions, s.open_ref);
        set(MATTER_SERVICE_GOD, T_GOD, x->god);
        return;
    }
    if (part != 0) {
        s.service = MATTER_SERVICE_MATTER;
        s.service_hook = part;
    }
}

}  // namespace

Id core_first(const Cand& c, int role, Id type) {
    for (const CoreActor& a : c.core) {
        if (a.role == role && a.type == type && a.id != 0) {
            return a.id;
        }
    }
    return 0;
}

Id approach_town(const MatterFacts& mf, const Loc& heart) {
    const hooks_detail::Place cell{0, 0, heart.region, heart.x, heart.y};
    return mf.f.nearest_town(cell, heart.form == MATTER_FORM_SETTLEMENT ? heart.settlement : 0);
}

bool opposed(const Cand& c, int want_a, Ref obj_a, int want_b, Ref obj_b) {
    return equivalent(c, obj_a, obj_b) && matter_opposed(want_a, want_b);
}

int stance_between(const MatterFacts& mf, Ref p, Ref q, std::span<const Id> x, int last_test) {
    if (p == q) {
        return 0;
    }
    for (int test = 1; test <= last_test && test <= 7; ++test) {
        if (test_holds(mf, test, p, q, x)) {
            return STANCE_OF_TEST[static_cast<std::size_t>(test)];
        }
    }
    return 0;
}

void build_sides(const MatterFacts& mf, const MatterTuning& t, Composed& m) {
    const HookFacts& f = mf.f;
    const Cand& c = m.cand;
    Lines lines{mf, f, t, m, c};
    lines.dark_lead();  // 9.6: found first; it is in Z and keeps a slot
    lines.cap = lines.dark.second != 0 ? t.sides_max - 1 : t.sides_max;
    lines.by_kind();
    if (lines.dark.second != 0) {  // 9.6: rule 11, after the lines
        bool contained = false;
        if (c.kind == MATTER_KIND_HORROR_SEALED) {
            contained = true;
        } else if (c.kind == MATTER_KIND_DARK_RELIC) {
            contained = c.state == MATTER_STATE_CONTAINED;
        } else if (c.kind == MATTER_KIND_SCOURGE) {
            const db::MonsterRow* mo = by_id(f.in.monsters, c.subject);
            contained = mo != nullptr && mo->status == 2;  // asleep (lead ruling L-E10)
        }
        SideOut s;
        s.rule = MATTER_SIDE_RULE_DARK;
        s.lead_type = lines.dark.first;
        s.lead = lines.dark.second;
        s.want = contained ? MATTER_WANT_UNLEASH
                           : (c.subject_type == T_ARTIFACT ? MATTER_WANT_POSSESS : MATTER_WANT_KEEP);
        s.want_type = c.subject_type;
        s.want_ref = c.subject;
        m.sides.push_back(s);
    }
    // r3 9.5.1: V+, the realms the dark thing or its bearers struck.
    if (c.kind == MATTER_KIND_HORROR_AWAKE || c.kind == MATTER_KIND_HORROR_SEALED ||
        c.kind == MATTER_KIND_DARK_RELIC || c.kind == MATTER_KIND_SCOURGE) {
        std::set<Id> plus(m.victims.begin(), m.victims.end());
        for (const Id id : c.x) {
            const db::EventRow* e = f.event(id);
            if (e == nullptr) {
                continue;
            }
            Id realm = 0;
            // Lead ruling L-E32 (a): the defender of a war and the holder of a claim that this
            // event of X caused, whether or not the caused event is itself in X.
            for (const Id caused : f.caused_by(id)) {  // ascending
                const db::EventRow* w = f.event(caused);
                if (w == nullptr) {
                    continue;
                }
                const Id struck = is_kind(f, *w, {"war_declared"}) ? f.role_first(*w, "defender")
                                  : (is_kind(f, *w, {"claim"}) ? f.role_first(*w, "holder") : 0);
                if (struck != 0) {
                    plus.insert(struck);
                }
            }
            if (is_kind(f, *e, {"siege", "sacked", "settlement_captured"})) {
                realm = f.role_first(*e, "defender");
            } else if (is_kind(f, *e, {"battle", "battle_at_pass", "allied_battle", "battle_led"})) {
                realm = f.role_first(*e, "loser");
                for (const db::EventParticipantRow& part : mf.participants(id)) {  // L-E32 (b): every loser_ally
                    if (part.entity_type == T_CIV && f.names(*e, "loser_ally", part.entity_id)) {
                        plus.insert(part.entity_id);
                    }
                }
            }
            if (realm != 0) {
                plus.insert(realm);
            }
        }
        if (c.kind == MATTER_KIND_DARK_RELIC) {
            for (const Id id : f.of_entity(T_ARTIFACT, c.subject)) {
                const db::EventRow* e = f.event(id);
                if (e != nullptr && is_kind(f, *e, {"tyranny"}) && f.names(*e, "artifact", c.subject)) {
                    const Id realm = f.role_first(*e, "civilization");
                    if (realm != 0) {
                        plus.insert(realm);
                    }
                }
            }
        }
        m.victims_plus.assign(plus.begin(), plus.end());
    }
    merge_sides(mf, m);  // r3 9.2.2: after the lines and the dark side, before the fallback
    // 9.3: the fallback side when no side has an opener.
    const bool open = std::any_of(m.sides.begin(), m.sides.end(), [&mf](const SideOut& s) {
        return opener_of(mf, {s.lead_type, s.lead}).second != 0;
    });
    if (!open) {
        const Id town = approach_town(mf, c.heart);
        const db::SettlementRow* u = town != 0 ? by_id(f.in.settlements, town) : nullptr;
        Id lead = u != nullptr && f.live(u->owner_civ) ? u->owner_civ : 0;
        for (const db::CivilizationRow& row : f.in.civilizations) {  // ascending id: the first live realm
            if (lead != 0) {
                break;
            }
            if (!row.ended_year) {
                lead = row.id;
            }
        }
        if (lead != 0) {
            const Extra first = extras_of(c)[0];
            SideOut s;
            s.rule = MATTER_SIDE_RULE_FALLBACK;
            s.lead_type = T_CIV;
            s.lead = lead;
            s.want = first.outcome;
            s.want_type = first.object.first;
            s.want_ref = first.object.second;
            m.sides.push_back(s);
        } else {
            m.sideless = true;
        }
    }
    find_voices(mf, m);  // r3 3 (c): the voices are a function of the sides; the courts of 12.1 read them
}

namespace {

// 8: the targets: the leads of each side in side order, a side's co-leads
// after its lead (r3), then the actors of role 1 in actor order.
std::vector<Ref> targets_of(const Composed& m) {
    std::vector<Ref> targets;
    for (const SideOut& s : m.sides) {
        targets.emplace_back(s.lead_type, s.lead);
        targets.insert(targets.end(), s.co_leads.begin(), s.co_leads.end());
    }
    for (const ActorOut& a : m.actors) {
        const Ref r{a.type, a.id};
        if (a.role == MATTER_ROLE_THREAT && std::find(targets.begin(), targets.end(), r) == targets.end()) {
            targets.push_back(r);
        }
    }
    return targets;
}

// r3 0: RL(s), the realms of the leads of a side, ascending.
std::vector<Id> realms_of_leads(const MatterFacts& mf, const SideOut& s) {
    std::set<Id> out;
    const auto add = [&](const Ref& lead) {
        const Id realm = mf.realm_of(lead);
        if (realm != 0) {
            out.insert(realm);
        }
    };
    add({s.lead_type, s.lead});
    for (const Ref& co : s.co_leads) {
        add(co);
    }
    return {out.begin(), out.end()};
}

// r3 9.5.1: the bar (1 to 4 for B1 to B4) that keeps p off side `side` (1-based); 0 none.
int bar_of(const MatterFacts& mf, const Composed& m, const Ref& p, int side) {
    const HookFacts& f = mf.f;
    const Cand& c = m.cand;
    const SideOut& s = m.sides[static_cast<std::size_t>(side - 1)];
    const Id realm = mf.realm_of(p);
    // B1: the loser of the side's ending.
    if (s.ending >= 1 && s.ending <= static_cast<int>(m.endings.size())) {
        const EndingOut& e = m.endings[static_cast<std::size_t>(s.ending - 1)];
        const Ref loser{e.loser_type, e.loser};
        if (e.loser != 0 && (loser == p || (realm != 0 && loser == Ref{T_CIV, realm}))) {
            return 1;
        }
    }
    if (realm == 0) {
        return 0;
    }
    const std::vector<Id> leads = realms_of_leads(mf, s);
    // B2 (a): at odds with a lead's realm, or sacked or taken by it in X with no newer bond.
    for (const Id a : leads) {
        if (a == realm) {
            continue;
        }
        if (mf.at_odds(a, realm)) {
            return 2;
        }
        const Id bond = std::max(mf.bond_since("alliance", a, realm), mf.bond_since("vassal", a, realm));
        for (const Id id : f.of_entity(T_CIV, realm)) {  // ascending
            if (id <= bond || !std::binary_search(c.x.begin(), c.x.end(), id)) {
                continue;
            }
            const db::EventRow* e = f.event(id);
            if (e != nullptr && is_kind(f, *e, {"sacked", "settlement_captured"}) && f.names(*e, "attacker", a) &&
                f.names(*e, "defender", realm)) {
                return 2;
            }
        }
    }
    // B2 (b): the side profits by the dark thing and the realm is one it struck.
    const bool dark_kind = c.kind == MATTER_KIND_HORROR_AWAKE || c.kind == MATTER_KIND_HORROR_SEALED ||
                           c.kind == MATTER_KIND_DARK_RELIC || c.kind == MATTER_KIND_SCOURGE;
    const bool on_dark = s.want_type == c.subject_type && s.want_ref == c.subject;
    const bool profits = dark_kind && (s.rule == MATTER_SIDE_RULE_DARK || s.rule == MATTER_SIDE_RULE_FAITHFUL ||
                                       ((s.want == MATTER_WANT_KEEP || s.want == MATTER_WANT_UNLEASH) && on_dark));
    if (profits && std::binary_search(m.victims_plus.begin(), m.victims_plus.end(), realm)) {
        return 2;
    }
    // B3: parted from a lead's realm.
    for (const Id a : leads) {
        if (mf.parted(a, realm)) {
            return 3;
        }
    }
    // B4: the realm that cast the relic out, on a side that would hold or loose it.
    if (s.want_type == T_ARTIFACT &&
        (s.want == MATTER_WANT_RECOVER || s.want == MATTER_WANT_POSSESS || s.want == MATTER_WANT_KEEP ||
         s.want == MATTER_WANT_UNLEASH) &&
        mf.cast_out(s.want_ref) == realm) {
        return 4;
    }
    return 0;
}

// Lead ruling L-E33 (9.5): a realm that is "ally of" (test 5 of 8) a lead or
// co-lead of side `side` and of a lead or co-lead of a side opposed to it.
bool allied_across(const MatterFacts& mf, const Composed& m, const Ref& p, int side) {
    if (p.first != T_CIV || side < 1 || side > static_cast<int>(m.sides.size())) {
        return false;
    }
    const auto allied_to = [&](const SideOut& s) {
        if (test_holds(mf, 5, p, {s.lead_type, s.lead}, m.cand.x)) {
            return true;
        }
        return std::any_of(s.co_leads.begin(), s.co_leads.end(),
                           [&](const Ref& co) { return test_holds(mf, 5, p, co, m.cand.x); });
    };
    const SideOut& own = m.sides[static_cast<std::size_t>(side - 1)];
    if (!allied_to(own)) {
        return false;
    }
    for (std::size_t i = 0; i < m.sides.size(); ++i) {  // seq order
        if (static_cast<int>(i) + 1 != side && sides_opposed(m, m.sides[i], own) && allied_to(m.sides[i])) {
            return true;
        }
    }
    return false;
}

// 9.5, r3 9.5.1: the side of an actor that is no lead and no co-lead: the
// first candidate of its route from which it is not barred; 0 none.
int side_by_route(const MatterFacts& mf, const Composed& m, const ActorOut& a) {
    const Cand& c = m.cand;
    const Ref heart = MatterFacts::heart_entity(c.heart);
    const Ref self{a.type, a.id};
    const Ref q{a.toward_type, a.toward};
    int q_side = 0;
    if (a.stance != 0) {
        const int seq = find_actor(m, q.first, q.second);
        q_side = seq != 0 ? m.actors[static_cast<std::size_t>(seq - 1)].side : 0;
    }
    std::vector<int> route;
    bool bars = true;
    const auto opposed_to = [&](int side) {
        if (side < 1 || side > static_cast<int>(m.sides.size())) {
            return;
        }
        for (std::size_t i = 0; i < m.sides.size(); ++i) {  // seq order
            if (static_cast<int>(i) + 1 != side && sides_opposed(m, m.sides[i], m.sides[static_cast<std::size_t>(side - 1)])) {
                route.push_back(static_cast<int>(i) + 1);
            }
        }
    };
    switch (a.stance) {
        case MATTER_STANCE_SPEAKS:
        case MATTER_STANCE_PATRON: return q_side;  // never barred
        case MATTER_STANCE_ALLY:
            if (allied_across(mf, m, self, q_side)) {
                return 0;  // lead ruling L-E33: allied to the leads of two opposed sides
            }
            [[fallthrough]];
        case MATTER_STANCE_SHELTERING:
            if (q_side != 0) {
                route.push_back(q_side);
            }
            break;
        case MATTER_STANCE_VASSAL:
            if (!mf.aggrieved(a.id, q.second)) {
                if (q_side != 0) {
                    route.push_back(q_side);
                }
                break;
            }
            for (std::size_t i = 0; i < m.sides.size(); ++i) {
                if (m.sides[i].want == MATTER_WANT_THROW_OFF && m.sides[i].want_type == T_CIV &&
                    m.sides[i].want_ref == q.second) {
                    route.push_back(static_cast<int>(i) + 1);
                }
            }
            opposed_to(q_side);
            break;
        case MATTER_STANCE_ENEMY:
        case MATTER_STANCE_VICTIM:
            if (q_side != 0) {
                opposed_to(q_side);
                break;
            }
            for (std::size_t i = 0; i < m.sides.size(); ++i) {
                const Ref object{m.sides[i].want_type, m.sides[i].want_ref};
                if ((m.sides[i].want == MATTER_WANT_DESTROY || m.sides[i].want == MATTER_WANT_RECOVER) &&
                    (equivalent(c, object, q) || equivalent(c, object, heart))) {
                    route.push_back(static_cast<int>(i) + 1);
                }
            }
            break;
        case MATTER_STANCE_HUNTING:  // r3: a hunter joins a side that would destroy the monster, no other
            for (std::size_t i = 0; i < m.sides.size(); ++i) {
                if (m.sides[i].want == MATTER_WANT_DESTROY && Ref{m.sides[i].want_type, m.sides[i].want_ref} == q) {
                    route.push_back(static_cast<int>(i) + 1);
                }
            }
            break;
        default: return 0;  // refused, holding, none: uncommitted
    }
    for (const int side : route) {
        if (!bars || bar_of(mf, m, self, side) == 0) {
            return side;
        }
    }
    return 0;
}

// 10.1: the want of an actor of side 0 (the first row that holds), into a.
void want_uncommitted(const MatterFacts& mf, const Composed& m, const std::vector<Ref>& targets, ActorOut& a) {
    const HookFacts& f = mf.f;
    const Cand& c = m.cand;
    const Ref heart = MatterFacts::heart_entity(c.heart);
    const Ref self{a.type, a.id};
    const Ref q{a.toward_type, a.toward};
    const Id realm = mf.realm_of(self);
    const auto want = [&a](int w, const Ref& object) {
        a.want = w;
        a.want_type = object.first;
        a.want_ref = object.second;
    };
    want(MATTER_WANT_NONE, NONE);
    if (a.stance == MATTER_STANCE_VASSAL && mf.aggrieved(a.id, q.second)) {  // 1
        want(MATTER_WANT_THROW_OFF, q);
        return;
    }
    // Reading I-23: rows 2 and 3 are for a party that can act: a live realm, a faction not
    // ended, an alive figure (a dead figure of the realm is given no want).
    const bool acts = (a.type == T_CIV && f.live(a.id)) || (a.type == T_FACTION && f.not_ended(a.id)) ||
                      (a.type == T_FIGURE && f.alive(a.id));
    if (realm != 0 && acts) {  // 2: the freed realm of a parted pair, toward the first such lead in target order
        for (const Ref& o : targets) {
            const bool leads = std::any_of(m.sides.begin(), m.sides.end(), [&o](const SideOut& s) {
                return Ref{s.lead_type, s.lead} == o || std::find(s.co_leads.begin(), s.co_leads.end(), o) != s.co_leads.end();
            });
            if (leads && o.first == T_CIV && mf.freed_of(realm, o.second) == realm) {
                want(MATTER_WANT_THROW_OFF, o);
                return;
            }
        }
        if (c.subject_type == T_ARTIFACT && mf.cast_out(c.subject) == realm) {  // 3
            want(MATTER_WANT_DESTROY, {T_ARTIFACT, c.subject});
            return;
        }
    }
    if (a.stance == MATTER_STANCE_HOLDING) {  // 4
        want(MATTER_WANT_KEEP, q);
        return;
    }
    const Id holder = mf.heart_holder(c.heart);
    if (a.type == T_CIV && holder != 0 && a.id == holder) {  // 5
        want(MATTER_WANT_KEEP, heart);
        return;
    }
    if ((a.stance == MATTER_STANCE_HUNTING || a.stance == MATTER_STANCE_VICTIM) && q.first == T_MONSTER) {  // 6
        want(MATTER_WANT_DESTROY, q);
        return;
    }
    const bool war_kind = c.kind == MATTER_KIND_LONG_WAR || c.kind == MATTER_KIND_OLD_ENMITY;
    std::vector<Id> parties;
    for (const CoreActor& core : c.core) {
        if (core.role == MATTER_ROLE_PARTY && core.type == T_CIV) {
            parties.push_back(core.id);
        }
    }
    if (!war_kind || parties.size() != 2) {
        return;
    }
    if (a.stance == MATTER_STANCE_REFUSED && q.first == T_CIV && (q.second == parties[0] || q.second == parties[1]) &&
        realm != 0 && !mf.at_odds(realm, parties[0]) && !mf.at_odds(realm, parties[1])) {  // 7
        want(MATTER_WANT_RECONCILE, heart);
        return;
    }
    if (a.type == T_CIV && f.live(a.id) &&
        (mf.joined("alliance", a.id, parties[0]) || mf.joined("trade", a.id, parties[0])) &&
        (mf.joined("alliance", a.id, parties[1]) || mf.joined("trade", a.id, parties[1]))) {  // 8
        want(MATTER_WANT_RECONCILE, heart);
    }
}

// 10.2: the first ending with the actor's want and object; 0 none.
int ending_wanted(const Composed& m, const ActorOut& a) {
    if (a.want == 0) {
        return 0;
    }
    for (std::size_t e = 0; e < m.endings.size(); ++e) {
        if (m.endings[e].outcome == a.want && m.endings[e].object_type == a.want_type &&
            m.endings[e].object == a.want_ref) {
            return static_cast<int>(e) + 1;
        }
    }
    return 0;
}

// r3 10.3: the candidates for the advocate of an ending of side 0, in order.
std::vector<Ref> advocate_candidates(const MatterFacts& mf, const Composed& m, const EndingOut& e) {
    const HookFacts& f = mf.f;
    const Cand& c = m.cand;
    std::vector<Ref> out;
    if (e.outcome == MATTER_WANT_RECONCILE) {
        std::vector<Id> parties;
        for (const CoreActor& core : c.core) {
            if (core.role == MATTER_ROLE_PARTY && core.type == T_CIV) {
                parties.push_back(core.id);
            }
        }
        if ((c.kind != MATTER_KIND_LONG_WAR && c.kind != MATTER_KIND_OLD_ENMITY) || parties.size() != 2) {
            return out;
        }
        const auto party = [&parties](Id civ) { return civ == parties[0] || civ == parties[1]; };
        // 1: the realms that refused or left a party's call, by the number of such events.
        std::map<Id, std::int64_t> refused;
        for (const Id id : c.x) {
            const db::EventRow* row = f.event(id);
            if (row == nullptr || !is_kind(f, *row, {"ally_refused", "ally_withdrew"}) ||
                !party(f.role_first(*row, "partner"))) {
                continue;
            }
            const Id ally = f.role_first(*row, "ally");
            if (ally != 0 && !party(ally) && f.live(ally) && !mf.at_odds(ally, parties[0]) && !mf.at_odds(ally, parties[1])) {
                ++refused[ally];
            }
        }
        std::vector<std::pair<std::int64_t, Id>> order;
        for (const auto& [civ, n] : refused) {
            order.emplace_back(-n, civ);
        }
        std::stable_sort(order.begin(), order.end());
        for (const auto& [n, civ] : order) {
            out.emplace_back(T_CIV, civ);
        }
        // 2: the realms tied to both parties.
        for (const db::CivilizationRow& row : f.in.civilizations) {  // ascending id
            if (!row.ended_year && !party(row.id) &&
                (mf.joined("alliance", row.id, parties[0]) || mf.joined("trade", row.id, parties[0])) &&
                (mf.joined("alliance", row.id, parties[1]) || mf.joined("trade", row.id, parties[1]))) {
                out.emplace_back(T_CIV, row.id);
            }
        }
        return out;
    }
    if (e.outcome != MATTER_WANT_DESTROY) {
        return out;
    }
    if (e.object_type == T_ARTIFACT) {
        const Id k = mf.cast_out(e.object);
        if (k != 0) {
            out.emplace_back(T_CIV, k);
        }
        return out;
    }
    if (e.object_type != T_MONSTER) {
        return out;
    }
    const Id monster = e.object;
    const Id k136 = HookFacts::kind("order_founded");
    // 1: the orders founded against the monster, ascending id.
    for (const db::FactionRow& o : f.in.factions) {
        const db::EventRow* row = o.kind == 3 && !o.ended_year && o.founding_event != 0 ? f.event(o.founding_event) : nullptr;
        if (row != nullptr && row->kind == k136 && f.names(*row, "monster", monster)) {
            out.emplace_back(T_FACTION, o.id);
        }
    }
    // 2: the realms that drove it off, raised a hero against it or founded an order against it,
    // by the latest such event descending.
    std::map<Id, Id> latest;  // realm -> event
    for (const Id id : f.of_entity(T_MONSTER, monster)) {  // ascending: the latest stays
        const db::EventRow* row = f.event(id);
        if (row == nullptr || !is_kind(f, *row, {"monster_driven_off", "hero_rose", "order_founded"}) ||
            !f.names(*row, "monster", monster)) {
            continue;
        }
        const Id civ = f.role_first(*row, "civilization");
        if (civ != 0 && f.live(civ)) {
            latest[civ] = id;
        }
    }
    std::vector<std::pair<Id, Id>> order;
    for (const auto& [civ, event] : latest) {
        order.emplace_back(-event, civ);
    }
    std::stable_sort(order.begin(), order.end());
    for (const auto& [event, civ] : order) {
        out.emplace_back(T_CIV, civ);
    }
    return out;
}

// r3 10.3, 7.2 step 10: an advocate for each ending of side 0 with outcome
// reconcile or destroy that no actor favours.
void add_advocates(const MatterFacts& mf, Composed& m, const std::vector<Ref>& targets) {
    std::vector<Ref> taken;
    const auto leads_or_speaks = [&m](const Ref& p, int seq) {
        for (const SideOut& s : m.sides) {
            if (Ref{s.lead_type, s.lead} == p || std::find(s.co_leads.begin(), s.co_leads.end(), p) != s.co_leads.end() ||
                (seq != 0 && s.voice == seq) || (p.first == T_FIGURE && s.voice_figure == p.second)) {
                return true;
            }
        }
        return false;
    };
    for (std::size_t i = 0; i < m.endings.size(); ++i) {
        const EndingOut& e = m.endings[i];
        const int seq_e = static_cast<int>(i) + 1;
        if (e.side != 0 || (e.outcome != MATTER_WANT_RECONCILE && e.outcome != MATTER_WANT_DESTROY) ||
            std::any_of(m.actors.begin(), m.actors.end(), [seq_e](const ActorOut& a) { return a.ending == seq_e; })) {
            continue;
        }
        for (const Ref& p : advocate_candidates(mf, m, e)) {
            if (std::find(taken.begin(), taken.end(), p) != taken.end()) {
                continue;
            }
            const int seq = find_actor(m, p.first, p.second);
            if (leads_or_speaks(p, seq)) {
                continue;
            }
            if (seq != 0) {
                ActorOut& a = m.actors[static_cast<std::size_t>(seq - 1)];
                if (a.side != 0 || a.want != 0) {
                    continue;
                }
                a.want = e.outcome;
                a.want_type = e.object_type;
                a.want_ref = e.object;
                a.ending = seq_e;
                taken.push_back(p);
                break;
            }
            if (!mf.entity_exists(p.first, p.second)) {
                continue;
            }
            // A party that is no actor: evaluated as one (stance by 8, side by 9.5 and 9.5.1, want by 10.1).
            ActorOut a;
            a.role = MATTER_ROLE_WITNESS;
            a.type = p.first;
            a.id = p.second;
            const Id named = mf.latest_naming(m.cand.x, p.first, p.second);
            a.event = named != 0 ? named : m.cand.event;
            ActorOut stance = a;
            stance_of(mf, m, a, 0, targets, stance);
            a = stance;
            if (side_by_route(mf, m, a) != 0) {
                continue;
            }
            want_uncommitted(mf, m, targets, a);
            // Reading I-22: it qualifies with no want of its own, or with the want of this ending.
            const bool same = a.want == e.outcome && a.want_type == e.object_type && a.want_ref == e.object;
            if (a.want != 0 && !same) {
                continue;
            }
            a.side = 0;
            a.want = e.outcome;
            a.want_type = e.object_type;
            a.want_ref = e.object;
            a.ending = seq_e;
            m.actors.push_back(a);
            ++m.advocates;
            taken.push_back(p);
            break;
        }
    }
}

}  // namespace

void assign_stances(const MatterFacts& mf, Composed& m) {
    // The advocates of an earlier pass go; they are found again below.
    m.actors.resize(m.actors.size() - m.advocates);
    m.advocates = 0;
    const std::vector<Ref> targets = targets_of(m);
    for (std::size_t i = 0; i < m.actors.size(); ++i) {
        ActorOut out = m.actors[i];
        stance_of(mf, m, m.actors[i], static_cast<int>(i) + 1, targets, out);
        out.side = 0;
        out.want = 0;
        out.want_type = out.want_ref = 0;
        out.ending = 0;
        m.actors[i] = out;
    }
    // 9.5: the side of each actor: the leads and co-leads first, then in actor order.
    std::vector<std::uint8_t> lead(m.actors.size(), 0);
    for (std::size_t s = 0; s < m.sides.size(); ++s) {
        const auto place = [&](int seq) {
            if (seq != 0) {
                m.actors[static_cast<std::size_t>(seq - 1)].side = static_cast<int>(s) + 1;
                lead[static_cast<std::size_t>(seq - 1)] = 1;
            }
        };
        place(m.sides[s].lead_seq);
        for (const int seq : m.sides[s].co_lead_seqs) {
            place(seq);
        }
    }
    for (std::size_t i = 0; i < m.actors.size(); ++i) {
        if (lead[i] == 0) {
            m.actors[i].side = side_by_route(mf, m, m.actors[i]);
        }
    }
    // 10.1: the want of each actor; 10.2: the ending it favours.
    for (ActorOut& a : m.actors) {
        if (a.side != 0) {
            const SideOut& s = m.sides[static_cast<std::size_t>(a.side - 1)];
            a.want = s.want;
            a.want_type = s.want_type;
            a.want_ref = s.want_ref;
            a.ending = s.ending;
            continue;
        }
        want_uncommitted(mf, m, targets, a);
        a.ending = ending_wanted(m, a);
    }
    add_advocates(mf, m, targets);  // 10.3
}

void finish_sides(const MatterFacts& mf, const MatterTuning& t, Composed& m, bool great) {
    const HookFacts& f = mf.f;
    const auto add_actor = [&](int role, Id type, Id id, Id event) {
        if (!mf.entity_exists(type, id) || find_actor(m, type, id) != 0) {
            return false;
        }
        Id named = event;
        if (named == 0) {
            named = mf.latest_naming(m.cand.x, type, id);
        }
        ActorOut a;
        a.role = role;
        a.type = type;
        a.id = id;
        a.event = named != 0 ? named : m.cand.event;
        m.actors.push_back(a);
        return true;
    };
    for (SideOut& s : m.sides) {
        s.lead_seq = find_actor(m, s.lead_type, s.lead);
        if (s.lead_seq == 0) {
            fail("a side lead is no actor");
        }
        s.co_lead_seqs.clear();
        for (const Ref& co : s.co_leads) {
            const int seq = find_actor(m, co.first, co.second);
            if (seq == 0) {
                fail("a co-lead is no actor");
            }
            s.co_lead_seqs.push_back(seq);
        }
        const Ref open = opener_of(mf, {s.lead_type, s.lead});
        s.open_type = open.second != 0 ? open.first : 0;
        s.open_ref = open.second;
    }
    // 7.2 step 8: the keepers of the keys (rank 1), in key order.
    if (great) {
        std::int64_t added = 0;
        for (std::size_t i = 0; i < m.keys.size() && added < t.keepers_max; ++i) {
            const Id holder = m.keys[i].holder;
            if (holder != 0 && f.live(holder)) {
                added += add_actor(MATTER_ROLE_KEEPER, T_CIV, holder, 0) ? 1 : 0;
            }
        }
    }
    // 7.2 step 9, 11.1, 11.1.1: the voices found with the sides, in side order.
    for (SideOut& s : m.sides) {
        if (s.lead_type == T_FIGURE) {
            s.voice = s.lead_seq;  // the figure itself; no row is added
            continue;
        }
        if (s.voice_figure == 0) {
            continue;
        }
        add_actor(MATTER_ROLE_VOICE, T_FIGURE, s.voice_figure, m.actors[static_cast<std::size_t>(s.lead_seq - 1)].event);
        s.voice = find_actor(m, T_FIGURE, s.voice_figure);
    }
    compose_endings(mf, t, m);
    assign_stances(mf, m);
    m.hooks = hook_links(mf, m);  // 12.3
    for (SideOut& s : m.sides) {
        service_of(mf, m, s);
    }
    compose_rumours(mf, t, m);
    // 6.1: two sides s < t that are opposed, each with an opener.
    m.two_sided = false;
    for (std::size_t a = 0; a < m.sides.size(); ++a) {
        for (std::size_t b = a + 1; b < m.sides.size(); ++b) {
            m.two_sided = m.two_sided || (m.sides[a].open_type != 0 && m.sides[b].open_type != 0 &&
                                          sides_opposed(m, m.sides[a], m.sides[b]));
        }
    }
}

}  // namespace worldgen::derive::matter_detail
