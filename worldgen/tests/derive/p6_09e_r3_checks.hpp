#pragma once

// P6-09e round 2 (docs/specs/p6-09e-matter-sides.md r3), section 20: invariants 23 to 27 by an independent scan of a
// world file. It reads the stored matter rows (p609e_f::World), `event`, `event_participant`, `event_kind_role`,
// `relation`, `civilization`, `figure`, `faction` and `artifact_holding` through the database reader and calls no
// code of the stage: R(p), "parted" and K(a) of section 0 are written here a second time from the spec's text.
//
// What a stored world cannot show without the stage is left to the Python reference's `check-world` (24), and said so
// at each place: the event set X of a matter is not stored, so the clauses that read X are checked over the matter's
// stored events (`matter_event`, a subset of X or of X u W), and "the first candidate of the route" is not recomputed.
// The co-leads of a side are no stored column (9.2.2): the caller passes them as MatterIndex::load gave them (17).
//
// Event kinds by their catalogue numbers, as the spec writes them; roles by name from the world's own
// `event_kind_role`.
//
// Written in part 4 (round 2) with no build (docs/reviews/p6-09e-tests-notes.md, part 4).

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "p6_09e_checks.hpp"

namespace p609e_r3 {

using namespace p609e_f;

inline constexpr I64 K_CLAIM = 20, K_WAR_DECLARED = 21, K_BATTLE = 22, K_SIEGE = 23, K_RAZED = 24, K_SACKED = 25, K_CAPTURED = 26, K_PEACE = 27,
                     K_TRUCE = 28, K_CIV_CONQUERED = 30, K_WAR_WON = 34, K_BATTLE_AT_PASS = 71, K_BATTLE_LED = 85,
                     K_ARTIFACT_TAKEN = 112, K_ARTIFACT_RECOVERED = 115, K_ARTIFACT_CAST_OUT = 119, K_VASSAL_REBELLED = 125,
                     K_VASSAL_FREED = 126;
inline constexpr I64 T_RACE = 1, T_GOD = 2, T_ARTIFACT = 10;

struct Part {
    std::string role;
    I64 type = 0;
    I64 id = 0;
};
struct Rel {
    I64 a_type = 0, a = 0, b_type = 0, b = 0;
    std::string kind;
    bool in_force = false;   // `until` is NULL: in force at E
    I64 since_event = 0;
};
struct Hist {
    std::map<I64, I64> kind_of;                 // event -> kind
    std::map<I64, std::vector<Part>> parts;     // event -> participants in seq order
    std::map<I64, std::vector<I64>> caused_by;  // cause -> the events that cite it (`event_cause`), ascending
    std::vector<Rel> rels;
    std::set<I64> live;                         // realms with ended_year NULL
    std::map<I64, I64> civ_race;
    std::map<I64, I64> figure_civ;
    std::map<I64, I64> faction_kind, faction_civ;
    std::map<I64, I64> holder_realm;            // artifact -> the realm of its open holding (holder_type 3), else absent
    // the ids of the events of one kind, ascending
    [[nodiscard]] std::vector<I64> events_of(I64 kind) const {
        std::vector<I64> out;
        for (const auto& [event, k] : kind_of) {
            if (k == kind) out.push_back(event);
        }
        return out;
    }
    // the entity ids an event names in one role, of one entity type
    [[nodiscard]] std::vector<I64> named(I64 event, const std::string& role, I64 type) const {
        std::vector<I64> out;
        const auto it = parts.find(event);
        if (it == parts.end()) return out;
        for (const Part& p : it->second) {
            if (p.role == role && p.type == type) out.push_back(p.id);
        }
        return out;
    }
    [[nodiscard]] bool names(I64 event, const std::string& role, I64 type, I64 id) const {
        const auto v = named(event, role, type);
        return std::find(v.begin(), v.end(), id) != v.end();
    }
    [[nodiscard]] bool names_any(I64 event, I64 type, I64 id) const {
        const auto it = parts.find(event);
        if (it == parts.end()) return false;
        for (const Part& p : it->second) {
            if (p.type == type && p.id == id) return true;
        }
        return false;
    }
    // the largest since_event of a row of `kind` in force that joins realms a and b in either order; -1 when none
    [[nodiscard]] I64 row_in_force(const std::string& kind, I64 a, I64 b) const {
        I64 best = -1;
        for (const Rel& r : rels) {
            if (!r.in_force || r.kind != kind || r.a_type != T_CIV || r.b_type != T_CIV) continue;
            if ((r.a == a && r.b == b) || (r.a == b && r.b == a)) best = std::max(best, r.since_event);
        }
        return best;
    }
    // 0: S(o), the realm an order serves by a `serves` row in force (0 when none)
    [[nodiscard]] I64 serves(I64 order) const {
        for (const Rel& r : rels) {
            if (r.in_force && r.kind == "serves" && r.a_type == T_FACTION && r.a == order && r.b_type == T_CIV) return r.b;
        }
        return 0;
    }
    // 0 (r3): the realm of an entity; a result that is not a live realm is read as 0
    [[nodiscard]] I64 realm(I64 type, I64 id) const {
        I64 c = 0;
        if (type == T_CIV) {
            c = id;
        } else if (type == T_FIGURE) {
            const auto it = figure_civ.find(id);
            c = it != figure_civ.end() ? it->second : 0;
        } else if (type == T_FACTION) {
            const auto k = faction_kind.find(id);
            if (k != faction_kind.end() && k->second == 3) {
                c = serves(id);
                if (c == 0) {
                    const auto it = faction_civ.find(id);
                    c = it != faction_civ.end() ? it->second : 0;
                }
            }
        }
        return live.count(c) != 0U ? c : 0;
    }
    // 0 (r3): parted(p, q); `freed` is the vassal or rebel of the latest parting event
    [[nodiscard]] bool parted(I64 p, I64 q, I64* freed = nullptr) const {
        if (p == 0 || q == 0 || p == q) return false;
        I64 z = 0, who = 0;
        for (const auto& [event, kind] : kind_of) {
            if (kind != K_VASSAL_FREED && kind != K_VASSAL_REBELLED) continue;
            const std::string low = kind == K_VASSAL_FREED ? "vassal" : "rebel";
            for (const auto& [v, o] : {std::pair<I64, I64>{p, q}, std::pair<I64, I64>{q, p}}) {
                if (names(event, low, T_CIV, v) && names(event, "overlord", T_CIV, o) && event > z) {
                    z = event;
                    who = v;
                }
            }
        }
        if (z == 0) return false;
        if (row_in_force("vassal", p, q) >= 0) return false;
        if (row_in_force("alliance", p, q) > z) return false;
        if (freed != nullptr) *freed = who;
        return true;
    }
    // 0 (r3): K(a), the realm that cast an artifact out and has not had it since
    [[nodiscard]] I64 cast_out(I64 artifact) const {
        I64 x = 0;
        for (const I64 e : events_of(K_ARTIFACT_CAST_OUT)) {
            if (names(e, "artifact", T_ARTIFACT, artifact)) x = std::max(x, e);
        }
        if (x == 0) return 0;
        const auto ks = named(x, "civilization", T_CIV);
        if (ks.empty()) return 0;
        const I64 k = ks.front();
        if (live.count(k) == 0U) return 0;
        const auto h = holder_realm.find(artifact);
        if (h != holder_realm.end() && h->second == k) return 0;
        for (const I64 e : events_of(K_ARTIFACT_TAKEN)) {
            if (e > x && names(e, "artifact", T_ARTIFACT, artifact) && names(e, "taker", T_CIV, k)) return 0;
        }
        for (const I64 e : events_of(K_ARTIFACT_RECOVERED)) {
            if (e > x && names(e, "artifact", T_ARTIFACT, artifact) && names(e, "civilization", T_CIV, k)) return 0;
        }
        return k;
    }
};

inline Hist read_hist(const std::string& path) {
    using p603_f::detail::I;
    using p603_f::detail::rows;
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE_MESSAGE(opened.ok(), "cannot open " << path);
    const worldgen::db::WorldReader& r = opened.value();
    const auto null_at = [](const Cells& c, std::size_t k) { return c.at(k).type == worldgen::db::ValueType::null; };
    Hist h;
    std::map<std::pair<I64, I64>, std::string> role_name;   // (kind, seq) -> role
    for (const Cells& c : rows(r, "event_kind_role")) role_name[{I(c, 0), I(c, 1)}] = cell_text(c.at(2));
    for (const Cells& c : rows(r, "event")) h.kind_of[I(c, 0)] = I(c, 3);
    for (const Cells& c : rows(r, "event_participant")) {   // event, seq, role, entity_type, entity_id
        const I64 event = I(c, 0);
        const auto k = h.kind_of.find(event);
        REQUIRE_MESSAGE(k != h.kind_of.end(), "event_participant of no event " << event);
        const auto n = role_name.find({k->second, I(c, 2)});
        h.parts[event].push_back(Part{n != role_name.end() ? n->second : std::string(), I(c, 3), I(c, 4)});
    }
    for (const Cells& c : rows(r, "event_cause")) h.caused_by[I(c, 1)].push_back(I(c, 0));   // event, cause
    for (const Cells& c : rows(r, "relation")) {   // a_type, a_id, b_type, b_id, kind, since, until, since_event, until_event
        h.rels.push_back(Rel{I(c, 0), I(c, 1), I(c, 2), I(c, 3), cell_text(c.at(4)), null_at(c, 6), null_at(c, 7) ? I64{0} : I(c, 7)});
    }
    for (const Cells& c : rows(r, "civilization")) {   // 2 race, 8 ended_year
        h.civ_race[I(c, 0)] = I(c, 2);
        if (null_at(c, 8)) h.live.insert(I(c, 0));
    }
    for (const Cells& c : rows(r, "figure")) h.figure_civ[I(c, 0)] = null_at(c, 6) ? I64{0} : I(c, 6);   // 6 civ
    for (const Cells& c : rows(r, "faction")) {                                                           // 2 kind, 3 civ
        h.faction_kind[I(c, 0)] = I(c, 2);
        h.faction_civ[I(c, 0)] = null_at(c, 3) ? I64{0} : I(c, 3);
    }
    for (const Cells& c : rows(r, "artifact_holding")) {   // 0 artifact, 3 to_year, 5 holder_type, 6 holder
        if (null_at(c, 3) && !null_at(c, 5) && I(c, 5) == T_CIV) h.holder_realm[I(c, 0)] = I(c, 6);
    }
    return h;
}

// (matter, side seq) -> the actor seq of each co-lead, as MatterIndex::load gives them (17)
using CoLeads = std::map<std::pair<I64, I64>, std::vector<I64>>;

// Column numbers of the stored rows (15.1):
//   matter        0 id, 1 kind, 5 subject_type, 6 subject
//   matter_actor  1 seq, 2 role, 3 type, 4 ref, 6 side, 7 stance, 8 toward_type, 9 toward, 10 want, 11 want_type, 12 want_ref, 13 ending
//   matter_side   1 seq, 2 rule, 3 lead (an actor seq), 4 want, 5 want_type, 6 want_ref, 7 ending, 8 voice (an actor seq, 0 none)
//   matter_ending 1 seq, 2 outcome, 3 object_type, 4 object, 5 gainer_type, 6 gainer, 7 loser_type, 8 loser, 10 side
inline std::vector<std::string> r3_problems(const World& w, const Hist& h, const CoLeads& co) {
    std::vector<std::string> out;
    for (const Row& m : w.rows("matter")) {
        const I64 mid = num(m, 0), kind = num(m, 1);
        const std::string tag = "m" + m[0] + " ";
        const auto bad = [&](const std::string& s) { out.push_back(tag + s); };
        const auto actors = w.of("matter_actor", mid);
        const auto sides = w.of("matter_side", mid);
        const auto endings = w.of("matter_ending", mid);
        std::set<I64> stored_events;
        for (const Row& e : w.of("matter_event", mid)) stored_events.insert(num(e, 1));
        const auto actor = [&](I64 seq) -> const Row* {
            for (const Row& a : actors) {
                if (num(a, 1) == seq) return &a;
            }
            return nullptr;
        };
        const auto ending = [&](I64 seq) -> const Row* {
            for (const Row& e : endings) {
                if (num(e, 1) == seq) return &e;
            }
            return nullptr;
        };
        // the leads of each side (its lead, then its co-leads) as actor seqs, and RL(s)
        std::map<I64, std::vector<I64>> leads;
        std::map<I64, std::set<I64>> RL;
        std::set<I64> lead_seqs, voices;
        for (const Row& s : sides) {
            const I64 sq = num(s, 1);
            leads[sq].push_back(num(s, 3));
            const auto it = co.find({mid, sq});
            if (it != co.end()) {
                for (const I64 c : it->second) leads[sq].push_back(c);
            }
            for (const I64 a : leads[sq]) {
                lead_seqs.insert(a);
                const Row* row = actor(a);
                if (row == nullptr) {
                    bad("25: side " + s[1] + " has a lead or co-lead " + d(a) + " that is no actor");
                    continue;
                }
                const I64 realm = h.realm(num(*row, 3), num(*row, 4));
                if (realm != 0) RL[sq].insert(realm);
            }
            if (num(s, 8) != 0) voices.insert(num(s, 8));
        }
        const I64 relic = num(m, 5) == T_ARTIFACT ? num(m, 6) : 0;
        const I64 K = relic != 0 ? h.cast_out(relic) : 0;
        const bool dark_kind = kind == 1 || kind == 2 || kind == 3 || kind == 5;

        // --- 23: no actor stands against the record ---------------------------------------------------------------------
        for (const Row& a : actors) {
            const I64 s = num(a, 6);
            if (s == 0) continue;
            if (lead_seqs.count(num(a, 1)) != 0U || num(a, 3) == T_GOD) continue;
            if (voices.count(num(a, 1)) != 0U) continue;
            const Row* side = nullptr;
            for (const Row& q : sides) {
                if (num(q, 1) == s) side = &q;
            }
            if (side == nullptr) {
                bad("23: actor " + a[1] + " stands on side " + a[6] + ", which is not stored");
                continue;
            }
            const I64 R = h.realm(num(a, 3), num(a, 4));
            const std::string who = "23: actor " + a[1] + " (" + a[3] + ":" + a[4] + ") on side " + a[6] + ": ";
            // (a) the loser of the side's ending
            if (const Row* e = ending(num(*side, 7))) {
                const bool itself = num(*e, 7) == num(a, 3) && num(*e, 8) == num(a, 4) && num(*e, 8) != 0;
                const bool its_realm = R != 0 && num(*e, 7) == T_CIV && num(*e, 8) == R;
                if (itself || its_realm) bad(who + "(a) the side's ending names it or its realm the loser");
            }
            if (R == 0) continue;   // 9.5.1: only the first clause of B1 can hold
            for (const I64 lead_realm : RL[s]) {
                const std::string with = " realm " + d(lead_realm);
                // (b) a war or enmity row in force
                if (h.row_in_force("war", R, lead_realm) >= 0 || h.row_in_force("enmity", R, lead_realm) >= 0) {
                    bad(who + "(b) a war or enmity row in force joins its realm " + d(R) + " and" + with);
                }
                // (c) a sack or capture, over the matter's stored events (a subset of X)
                for (const I64 x : stored_events) {
                    const auto k = h.kind_of.find(x);
                    if (k == h.kind_of.end() || (k->second != K_SACKED && k->second != K_CAPTURED)) continue;
                    if (!h.names(x, "attacker", T_CIV, lead_realm) || !h.names(x, "defender", T_CIV, R)) continue;
                    if (h.row_in_force("alliance", R, lead_realm) > x || h.row_in_force("vassal", R, lead_realm) > x) continue;
                    bad(who + "(c) event " + d(x) + " is a sack or capture of its realm by" + with);
                }
                // (e) parted
                if (h.parted(R, lead_realm)) bad(who + "(e) its realm " + d(R) + " is parted from" + with);
            }
            // (d) the side profits by the dark thing and the realm is a victim, over the stored events (a subset of V+)
            const bool keeps_dark = (num(*side, 4) == WANT_KEEP || num(*side, 4) == WANT_UNLEASH) && num(*side, 5) == num(m, 5) &&
                                    num(*side, 6) == num(m, 6);
            if (dark_kind && (num(*side, 2) == RULE_DARK || num(*side, 2) == 3 || keeps_dark)) {
                for (const I64 x : stored_events) {
                    const auto k = h.kind_of.find(x);
                    if (k == h.kind_of.end()) continue;
                    const bool taking = k->second == K_RAZED || k->second == K_SACKED || k->second == K_CAPTURED;
                    const bool fight = k->second == K_BATTLE || k->second == K_SIEGE || k->second == K_BATTLE_AT_PASS || k->second == K_BATTLE_LED;
                    if ((taking && h.names(x, "defender", T_CIV, R)) || (fight && h.names(x, "loser", T_CIV, R))) {
                        bad(who + "(d) the side profits by the dark thing and event " + d(x) + " names its realm the victim");
                    }
                    // lead ruling L-E32 (b): the `loser_ally` of a battle of X
                    if (fight && h.names(x, "loser_ally", T_CIV, R)) {
                        bad(who + "(d, L-E32) the side profits by the dark thing and the battle " + d(x) + " names its realm a loser_ally");
                    }
                    // lead ruling L-E32 (a): the `defender` of a war_declared and the `holder` of a claim that an event
                    // of X caused (reading T-37: by the cause alone, the event caused need not be stored or in X)
                    const auto kids = h.caused_by.find(x);
                    if (kids == h.caused_by.end()) continue;
                    for (const I64 y : kids->second) {
                        const auto ky = h.kind_of.find(y);
                        if (ky == h.kind_of.end()) continue;
                        if ((ky->second == K_WAR_DECLARED && h.names(y, "defender", T_CIV, R)) ||
                            (ky->second == K_CLAIM && h.names(y, "holder", T_CIV, R))) {
                            bad(who + "(d, L-E32) the side profits by the dark thing and event " + d(y) + ", caused by event " + d(x) +
                                ", is a war or a claim on its realm");
                        }
                    }
                }
            }
            // lead ruling L-E33: a realm allied to the leads of two opposed sides is uncommitted. Checked for alliance rows
            // in force (the event clauses of test 5 need X) and for sides opposed over one equal object.
            if (num(a, 3) == T_CIV && num(a, 7) == 1 && num(a, 8) == T_CIV && h.row_in_force("alliance", R, num(a, 9)) >= 0) {
                for (const Row& t : sides) {
                    if (num(t, 1) == s || !opposed_wants(num(*side, 4), num(t, 4))) continue;
                    if (num(t, 5) != num(*side, 5) || num(t, 6) != num(*side, 6)) continue;
                    for (const I64 lead_seq : leads[num(t, 1)]) {
                        const Row* lead = actor(lead_seq);
                        if (lead == nullptr || num(*lead, 3) != T_CIV || num(*lead, 4) == num(a, 4)) continue;
                        if (h.row_in_force("alliance", R, num(*lead, 4)) >= 0) {
                            bad(who + "(L-E33) it has an alliance with realm " + (*lead)[4] + ", a lead of the opposed side " + t[1]);
                        }
                    }
                }
            }
            // (f) B4
            const I64 want = num(*side, 4);
            if (K != 0 && R == K && num(*side, 5) == T_ARTIFACT && num(*side, 6) == relic &&
                (want == WANT_RECOVER || want == WANT_POSSESS || want == WANT_KEEP || want == WANT_UNLEASH)) {
                bad(who + "(f) its realm cast the relic out and the side would have, keep or loose it");
            }
        }

        // --- lead ruling L-E34: a dead figure of no side wants nothing -------------------------------------------------
        for (const Row& a : actors) {
            if (num(a, 3) == T_FIGURE && num(a, 6) == 0 && num(a, 10) != 0 && w.alive.count(num(a, 4)) == 0U) {
                bad("L-E34: the dead figure " + a[4] + " (actor " + a[1] + ") has want " + a[10]);
            }
        }

        // --- 24: the caster-out -----------------------------------------------------------------------------------------
        if (K != 0) {
            for (const Row& s : sides) {
                const I64 want = num(s, 4);
                if (num(s, 5) != T_ARTIFACT || num(s, 6) != relic) continue;
                if (want != WANT_RECOVER && want != WANT_POSSESS && want != WANT_KEEP && want != WANT_UNLEASH) continue;
                for (const I64 a : leads[num(s, 1)]) {
                    const Row* row = actor(a);
                    if (row != nullptr && num(*row, 3) == T_CIV && num(*row, 4) == K) {
                        bad("24: the caster-out realm " + d(K) + " leads side " + s[1] + " of want " + s[4]);
                    }
                }
            }
            for (const Row& a : actors) {
                if (num(a, 3) != T_CIV || num(a, 4) != K || num(a, 13) == 0) continue;
                const Row* e = ending(num(a, 13));
                if (e == nullptr || num(*e, 2) != WANT_DESTROY || num(*e, 3) != T_ARTIFACT || num(*e, 4) != relic) {
                    bad("24: the caster-out realm " + d(K) + " favours ending " + a[13] + ", which does not destroy the relic");
                }
            }
        }

        // --- 25: merged sides -------------------------------------------------------------------------------------------
        for (const auto& [sq, ls] : leads) {
            for (std::size_t k = 1; k < ls.size(); ++k) {   // the co-leads
                const Row* row = actor(ls[k]);
                if (row == nullptr) continue;   // reported above
                if (num(*row, 6) != sq) bad("25: co-lead " + d(ls[k]) + " of side " + d(sq) + " stands on side " + (*row)[6]);
                if (num(*row, 2) != 9) bad("25: co-lead " + d(ls[k]) + " has role " + (*row)[2] + ", not 9");
                for (const Row& s : sides) {
                    if (num(s, 3) == ls[k]) bad("25: co-lead " + d(ls[k]) + " leads the stored side " + s[1]);
                }
            }
        }
        for (std::size_t i = 0; i < sides.size(); ++i) {
            for (std::size_t j = i + 1; j < sides.size(); ++j) {
                const Row& s = sides[i];
                const Row& t = sides[j];
                if (num(s, 4) != num(t, 4) || num(s, 5) != num(t, 5) || num(s, 6) != num(t, 6)) continue;
                if (num(s, 2) == RULE_DARK || num(t, 2) == RULE_DARK) continue;                // test 1
                if (num(s, 4) == WANT_RECOVER || num(s, 4) == WANT_POSSESS) continue;           // test 3's holder clause: not recomputed
                const Row* a = actor(num(s, 3));
                const Row* b = actor(num(t, 3));
                if (a == nullptr || b == nullptr || num(*a, 3) != T_CIV || num(*b, 3) != T_CIV) continue;
                const I64 p = num(*a, 4), q = num(*b, 4);
                // allied by a row (the event clauses of test 5 need X and are left to the reference)
                if (h.row_in_force("alliance", p, q) < 0 && h.row_in_force("vassal", p, q) < 0) continue;
                if (h.row_in_force("war", p, q) >= 0 || h.row_in_force("enmity", p, q) >= 0 || h.parted(p, q)) continue;
                // the guard: with the later side removed, is a pair of opposed wants left?
                bool two = false;
                for (std::size_t x = 0; x < sides.size(); ++x) {
                    for (std::size_t y = x + 1; y < sides.size(); ++y) {
                        if (x == j || y == j) continue;
                        two = two || opposed_wants(num(sides[x], 4), num(sides[y], 4));
                    }
                }
                if (two) bad("25: sides " + s[1] + " and " + t[1] + " have one want, one object and allied leads, and are not merged");
            }
        }

        // --- 26: advocates ----------------------------------------------------------------------------------------------
        // The rows of step 10 are not marked. In a matter that was not widened every witness row (role 5) after the last
        // row of role 10 (the voices of step 9) is one of them: step 10 is the only step after step 9.
        if (w.meta_int("matter.widened") == 0) {
            I64 last_voice = 0;
            for (const Row& a : actors) {
                if (num(a, 2) == ROLE_VOICE) last_voice = num(a, 1);
            }
            std::set<I64> advocated;
            for (const Row& a : actors) {
                if (last_voice == 0 || num(a, 1) < last_voice) continue;
                if (num(a, 2) == ROLE_VOICE) continue;
                if (num(a, 2) != 5) {
                    bad("26: actor " + a[1] + " follows the voices and has role " + a[2] + ", not 5");
                    continue;
                }
                if (num(a, 6) != 0) bad("26: the advocate row " + a[1] + " has side " + a[6]);
                const Row* e = num(a, 13) != 0 ? ending(num(a, 13)) : nullptr;
                if (e == nullptr) {
                    bad("26: the advocate row " + a[1] + " favours no ending");
                    continue;
                }
                if (num(*e, 10) != 0) bad("26: the advocate row " + a[1] + " favours ending " + a[13] + ", which has a side");
                if (num(*e, 2) != WANT_DESTROY && num(*e, 2) != WANT_RECONCILE) {
                    bad("26: the advocate row " + a[1] + " favours an ending of outcome " + (*e)[2]);
                }
                if (!advocated.insert(num(a, 13)).second) bad("26: ending " + a[13] + " has two advocates added by step 10");
            }
        }

        // --- 27: the wars of a last refuge ------------------------------------------------------------------------------
        // The foe is not stored as such: it is read here as the realm that leads the side of rule 2 (9.2 K6: "the foe");
        // a K6 matter without that side is not checked. The score's half of the invariant needs X: the reference's.
        if (kind == 6 && num(m, 5) == T_RACE && w.meta_int("matter.events_max") >= 5) {
            I64 foe = 0;
            for (const Row& s : sides) {
                const Row* row = num(s, 2) == 2 ? actor(num(s, 3)) : nullptr;
                if (row != nullptr && num(*row, 3) == T_CIV) foe = num(*row, 4);
            }
            if (foe != 0) {
                const auto in_w = [&](I64 event) {   // names the foe and a realm of the race
                    if (!h.names_any(event, T_CIV, foe)) return false;
                    const auto it = h.parts.find(event);
                    for (const Part& p : it->second) {
                        if (p.type != T_CIV || p.id == foe) continue;
                        const auto race = h.civ_race.find(p.id);
                        if (race != h.civ_race.end() && race->second == num(m, 6)) return true;
                    }
                    return false;
                };
                I64 war = 0;
                for (const I64 e : h.events_of(K_WAR_DECLARED)) {
                    if (in_w(e)) war = std::max(war, e);
                }
                if (war != 0) {
                    if (stored_events.count(war) == 0U) bad("27: the latest war_declared of W, event " + d(war) + ", is not stored");
                    I64 end = 0;
                    for (const auto& [event, k] : h.kind_of) {   // ascending ids
                        if (event <= war || end != 0) continue;
                        if ((k == K_PEACE || k == K_TRUCE || k == K_CIV_CONQUERED || k == K_WAR_WON) && in_w(event)) end = event;
                    }
                    if (end != 0 && stored_events.count(end) == 0U) bad("27: the end of the last war, event " + d(end) + ", is not stored");
                }
            }
        }
    }
    return out;
}

}  // namespace p609e_r3
