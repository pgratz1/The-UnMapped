// Stage P6-09b matter, 5 and 6, amended by P6-09e 4 and 5 (K14, K15, the
// wider event sets of 4.3, the score terms for deaths and recency): the
// candidates of the thirteen regular kinds and the two floor kinds, each an exact test at E over the committed rows,
// and the score. Sources are scanned in ascending id of the table named;
// every X is a sorted vector of distinct event ids.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "derive/matter_internal.hpp"

namespace worldgen::derive::matter_detail {

namespace {

constexpr Id TYPE_EVENT = PARAM_TYPE_EVENT;  // 20

struct Build {
    const MatterFacts& mf;
    const HookFacts& f;
    const MatterTuning& t;
    Thresholds h;
    std::vector<Cand> out;
    std::set<std::pair<int, Ref>> seen;  // 4.2: one candidate per (kind, subject)
    std::set<std::pair<Id, Id>> k8_pairs;  // P6-09e 4.2: the parties (smaller, larger) of the K8 candidates kept
    std::int64_t skipped = 0;

    Build(const MatterFacts& facts, const MatterTuning& tuning, bool relaxed)
        : mf(facts), f(facts.f), t(tuning), h(thresholds_of(tuning, relaxed)) {}

    [[nodiscard]] bool enabled(int kind) const { return mf.kind_data(kind).enabled == 1; }

    // 4.2, 4.4, 4.5: keeps a candidate, or drops it; true when kept.
    bool keep(Cand c) {
        if (seen.count({c.kind, {c.subject_type, c.subject}}) != 0) {
            return false;
        }
        if (c.heart.form == 0 || c.event == 0 || f.event(c.event) == nullptr) {
            ++skipped;
            return false;
        }
        seen.insert({c.kind, {c.subject_type, c.subject}});
        std::stable_sort(c.x.begin(), c.x.end());
        c.x.erase(std::unique(c.x.begin(), c.x.end()), c.x.end());
        out.push_back(std::move(c));
        return true;
    }
};

void append(std::vector<Id>& to, const std::vector<Id>& from) {
    to.insert(to.end(), from.begin(), from.end());
}

// 6: the score of a candidate with its X in order.
void score(const MatterFacts& mf, const MatterTuning& t, Cand& c) {
    const HookFacts& f = mf.f;
    c.n_e = static_cast<std::int64_t>(c.x.size());
    std::set<Id> realms;
    std::int64_t first = 0, last = 0;
    bool any = false;
    for (const Id e : c.x) {
        for (const db::EventParticipantRow& p : mf.participants(e)) {
            if (p.entity_type == T_CIV) {
                realms.insert(p.entity_id);
            }
        }
        if (const db::EventRow* row = f.event(e)) {
            first = any ? std::min(first, row->year) : row->year;
            last = any ? std::max(last, row->year) : row->year;
            any = true;
        }
    }
    c.n_r = static_cast<std::int64_t>(realms.size());
    c.n_u = 0;
    for (const db::SettlementRow& u : f.in.settlements) {
        if (u.ruined_year && u.ruin_event != 0 && std::binary_search(c.x.begin(), c.x.end(), u.ruin_event)) {
            ++c.n_u;
        }
    }
    c.span = any ? last - first : 0;
    const std::int64_t e_year = std::max<std::int64_t>(1, mf.end_year());
    // P6-09e 5: n_d, the dead of X, and age, the years since its newest event.
    c.n_d = 0;
    for (const Id e : c.x) {
        if (const db::EventRow* row = f.event(e)) {
            c.n_d += std::max<std::int64_t>(0, f.value(*row, "dead")) + std::max<std::int64_t>(0, f.value(*row, "winner_dead")) +
                     std::max<std::int64_t>(0, f.value(*row, "loser_dead"));
        }
    }
    c.age = std::max<std::int64_t>(0, any ? mf.end_year() - last : mf.end_year());
    const std::int64_t window = std::max<std::int64_t>(1, t.recent_window_years);
    c.score = mf.kind_data(c.kind).base + std::min(t.events_cap, t.events_w * c.n_e) +
              std::min(t.realms_cap, t.realms_w * c.n_r) + std::min(t.ruins_cap, t.ruins_w * c.n_u) +
              (c.span > 0 ? c.span * t.span_cap / e_year : 0) +
              std::min(t.deaths_cap, c.n_d / std::max<std::int64_t>(1, t.deaths_div)) +
              t.recent_cap * std::max<std::int64_t>(0, window - c.age) / window +
              std::min(t.bonus_cap, std::max<std::int64_t>(0, c.bonus));
}

// P6-09e 4.3 (K1, K2, K5): the god's grievance: the born_event of m when it
// is a divine_monster, and the causes of that event.
void append_grievance(const MatterFacts& mf, const db::MonsterRow& m, std::vector<Id>& x) {
    if (m.born_event != 0 && mf.f.event_kind(m.born_event) == HookFacts::kind("divine_monster")) {
        x.push_back(m.born_event);
        append(x, mf.causes_of(m.born_event));
    }
}

// A realm as heir when live, else as fallen (K1, K4, K12).
CoreActor heir_or_fallen(const HookFacts& f, Id civ) {
    return CoreActor{f.live(civ) ? MATTER_ROLE_HEIR : MATTER_ROLE_FALLEN, T_CIV, civ};
}

// K1, K2: x, the latest event naming m as `monster` among 94, 95, 96 and 99,
// and the number of 96 naming m with the latest of them.
struct DeepRecord {
    const db::EventRow* x = nullptr;
    std::int64_t lost = 0;
    Id latest_lost = 0;
};
DeepRecord deep_record(const HookFacts& f, const db::MonsterRow& m) {
    const Id k94 = HookFacts::kind("deep_woken"), k95 = HookFacts::kind("deep_sealed"),
             k96 = HookFacts::kind("hold_lost"), k99 = HookFacts::kind("warren_sealed");
    DeepRecord r;
    for (const Id id : f.of_entity(T_MONSTER, m.id)) {  // ascending
        const db::EventRow* e = f.event(id);
        if (e == nullptr || (e->kind != k94 && e->kind != k95 && e->kind != k96 && e->kind != k99) ||
            !f.names(*e, "monster", m.id)) {
            continue;
        }
        r.x = e;
        if (e->kind == k96) {
            ++r.lost;
            r.latest_lost = e->id;
        }
    }
    return r;
}

void horrors(Build& b) {
    const HookFacts& f = b.f;
    const Id k94 = HookFacts::kind("deep_woken"), k95 = HookFacts::kind("deep_sealed"),
             k96 = HookFacts::kind("hold_lost"), k99 = HookFacts::kind("warren_sealed");
    for (const db::MonsterRow& m : f.in.monsters) {
        const db::MonsterKindRow* mk = by_id(f.in.monster_kinds, m.kind);
        if (m.died || mk == nullptr || mk->wake != 3) {
            continue;
        }
        const DeepRecord d = deep_record(f, m);
        if (d.x == nullptr || m.lair_site == 0 || !f.site_exists(m.lair_site)) {
            continue;
        }
        Cand c;
        c.subject_type = T_MONSTER;
        c.subject = m.id;
        c.heart = b.mf.site_loc(m.lair_site);
        c.event = d.x->id;
        c.x = f.of_entity(T_MONSTER, m.id);
        append_grievance(b.mf, m, c.x);  // P6-09e 4.3
        c.core.push_back(CoreActor{MATTER_ROLE_THREAT, T_MONSTER, m.id});
        if ((d.x->kind == k94 || d.x->kind == k96) && b.enabled(MATTER_KIND_HORROR_AWAKE)) {  // K1
            c.kind = MATTER_KIND_HORROR_AWAKE;
            c.state = d.lost > 0 ? MATTER_STATE_UNREDRESSED : MATTER_STATE_AT_LARGE;
            const Id realm = f.role_first(d.latest_lost != 0 ? d.latest_lost : d.x->id, "civilization");
            if (realm != 0) {
                c.core.push_back(heir_or_fallen(f, realm));
            }
            c.bonus = 150 * d.lost;
            b.keep(std::move(c));
        } else if ((d.x->kind == k95 || d.x->kind == k99) && f.site_open(m.lair_site) &&
                   b.enabled(MATTER_KIND_HORROR_SEALED)) {  // K2
            c.kind = MATTER_KIND_HORROR_SEALED;
            c.state = MATTER_STATE_CONTAINED;
            // P6-09e 4.3: every event at the lair, at the site of the latest
            // waking and of x; the founding of x's settlement.
            append(c.x, f.of_entity(T_SITE, m.lair_site));
            Id woken = 0;
            for (const Id id : f.of_entity(T_MONSTER, m.id)) {  // ascending: the latest stays
                const db::EventRow* e = f.event(id);
                if (e != nullptr && e->kind == k94 && f.names(*e, "monster", m.id)) {
                    woken = id;
                }
            }
            for (const Id ev : {woken, d.x->id}) {
                const Id site = ev != 0 ? f.role_first(ev, "site") : 0;
                if (site != 0) {
                    append(c.x, f.of_entity(T_SITE, site));
                }
            }
            if (const db::SettlementRow* town = d.x->settlement != 0 ? by_id(f.in.settlements, d.x->settlement) : nullptr) {
                if (town->founding_event != 0) {
                    c.x.push_back(town->founding_event);
                }
            }
            const Id warden = f.role_first(*d.x, "civilization");
            const bool has_warden = f.live(warden);
            if (has_warden) {
                c.core.push_back(CoreActor{MATTER_ROLE_WARDEN, T_CIV, warden});
            }
            const db::SettlementRow* u = d.x->settlement != 0 ? by_id(f.in.settlements, d.x->settlement) : nullptr;
            if (u != nullptr && !u->ruined_year && f.live(u->owner_civ) && !(has_warden && u->owner_civ == warden)) {
                c.core.push_back(CoreActor{MATTER_ROLE_HEIR, T_CIV, u->owner_civ});
            }
            for (const db::RelationRow* r : f.relations("sworn")) {
                if (!r->until && r->a_type == T_FACTION &&
                    ((r->b_type == T_SITE && r->b_id == m.lair_site) ||
                     (d.x->settlement != 0 && r->b_type == T_SETTLEMENT && r->b_id == d.x->settlement))) {
                    c.bonus = 100;
                }
            }
            b.keep(std::move(c));
        }
    }
}

// K3: the 117 and 118 naming a as `artifact`, ascending.
std::vector<Id> corruptions(const HookFacts& f, Id artifact) {
    const Id k117 = HookFacts::kind("artifact_corrupted"), k118 = HookFacts::kind("bearer_corrupted");
    std::vector<Id> out;
    for (const Id id : f.of_entity(T_ARTIFACT, artifact)) {
        const db::EventRow* e = f.event(id);
        if (e != nullptr && (e->kind == k117 || e->kind == k118) && f.names(*e, "artifact", artifact)) {
            out.push_back(id);
        }
    }
    return out;
}

bool relic_eligible(const Build& b, Id artifact) {
    return static_cast<std::int64_t>(corruptions(b.f, artifact).size()) >= b.h.relic_min_corruptions &&
           b.mf.artifact_loc(artifact).loc.form != 0;
}

void dark_relics(Build& b) {
    if (!b.enabled(MATTER_KIND_DARK_RELIC)) {
        return;
    }
    const HookFacts& f = b.f;
    for (const db::ArtifactRow& a : f.in.artifacts) {
        const std::vector<Id> cor = corruptions(f, a.id);
        const MatterFacts::ArtLoc loc = b.mf.artifact_loc(a.id);
        if (static_cast<std::int64_t>(cor.size()) < b.h.relic_min_corruptions || loc.loc.form == 0) {
            continue;
        }
        const db::ArtifactHoldingRow* h = f.open_holding(a.id);
        const bool kept = h->state == 1 && h->holder_type == T_CIV && f.live(h->holder);
        const bool at_large = kept || h->state == 2 || h->state == 3 || (h->state == 6 && f.site_open(h->site));
        Cand c;
        c.kind = MATTER_KIND_DARK_RELIC;
        c.subject_type = T_ARTIFACT;
        c.subject = a.id;
        c.state = at_large ? MATTER_STATE_AT_LARGE : MATTER_STATE_CONTAINED;
        c.heart = loc.loc;
        c.event = cor.empty() ? 0 : cor.back();
        c.x = f.of_entity(T_ARTIFACT, a.id);
        for (const Id e : cor) {
            append(c.x, f.caused_by(e));
        }
        Id holder_realm = 0;
        if (h->state == 1 && h->holder_type == T_CIV) {
            holder_realm = h->holder;
            c.core.push_back(CoreActor{MATTER_ROLE_BEARER, T_CIV, h->holder});
            c.core.push_back(CoreActor{MATTER_ROLE_BEARER, T_FIGURE, f.ruler_at_end(h->holder)});
        } else if (h->state == 2 && h->holder_type == T_FIGURE) {
            c.core.push_back(CoreActor{MATTER_ROLE_BEARER, T_FIGURE, h->holder});
        } else if (h->state == 3 && h->holder_type == T_MONSTER) {
            c.core.push_back(CoreActor{MATTER_ROLE_BEARER, T_MONSTER, h->holder});
        }
        if (f.live(a.civ) && a.civ != holder_realm) {
            c.core.push_back(CoreActor{MATTER_ROLE_HEIR, T_CIV, a.civ});
        }
        int fallen = 0;
        for (auto it = cor.rbegin(); it != cor.rend() && fallen < 3; ++it) {  // the latest first
            const Id fig = f.role_first(*it, "figure");
            const db::FigureRow* g = fig != 0 ? by_id(f.in.figures, fig) : nullptr;
            if (g != nullptr && g->died) {
                c.core.push_back(CoreActor{MATTER_ROLE_FALLEN, T_FIGURE, fig});
                ++fallen;
            }
        }
        if (a.god != 0) {
            c.core.push_back(CoreActor{MATTER_ROLE_PATRON, T_GOD, a.god});
        }
        c.bonus = 80 * static_cast<std::int64_t>(cor.size()) + (c.state == MATTER_STATE_AT_LARGE ? 60 : 0);
        b.keep(std::move(c));
    }
}

void hoards(Build& b) {
    if (!b.enabled(MATTER_KIND_HOARD_REGALIA)) {
        return;
    }
    const HookFacts& f = b.f;
    for (const db::ArtifactRow& a : f.in.artifacts) {
        const std::int64_t cls = f.artifact_class(a.id);
        const db::ArtifactHoldingRow* h = f.open_holding(a.id);
        if ((cls != 3 && cls != 4) || h == nullptr || h->state != 3 || h->holder_type != T_MONSTER ||
            !f.living_monster(h->holder) || a.civ == 0 || relic_eligible(b, a.id)) {
            continue;
        }
        const db::MonsterRow* m = by_id(f.in.monsters, h->holder);
        if (m->lair_site == 0 || !f.site_exists(m->lair_site)) {
            continue;
        }
        const db::MonsterKindRow* mk = by_id(f.in.monster_kinds, m->kind);
        Cand c;
        c.kind = MATTER_KIND_HOARD_REGALIA;
        c.subject_type = T_ARTIFACT;
        c.subject = a.id;
        c.state = MATTER_STATE_AT_LARGE;
        c.heart = b.mf.site_loc(m->lair_site);
        c.event = h->event;
        c.x = f.of_entity(T_ARTIFACT, a.id);
        append(c.x, f.of_entity(T_MONSTER, m->id));
        c.core.push_back(CoreActor{MATTER_ROLE_THREAT, T_MONSTER, m->id});
        c.core.push_back(heir_or_fallen(f, a.civ));
        const std::int64_t might = mk != nullptr ? std::max<std::int64_t>(0, mk->might) : 0;
        c.bonus = (f.live(a.civ) ? 150 : 0) + std::min<std::int64_t>(150, might / 40);
        b.keep(std::move(c));
    }
}

void scourges(Build& b) {
    if (!b.enabled(MATTER_KIND_SCOURGE)) {
        return;
    }
    const HookFacts& f = b.f;
    const Id k48 = HookFacts::kind("monster_raid"), k89 = HookFacts::kind("hero_slain"),
             k51 = HookFacts::kind("monster_driven_off"), k103 = HookFacts::kind("divine_monster");
    for (const db::MonsterRow& m : f.in.monsters) {
        const db::MonsterKindRow* mk = by_id(f.in.monster_kinds, m.kind);
        if (m.died || mk == nullptr || mk->wake == 3 || m.lair_site == 0 || !f.site_exists(m.lair_site)) {
            continue;
        }
        std::int64_t raids = 0, heroes = 0, maimed = 0;
        Id latest = 0;
        for (const Id id : f.of_entity(T_MONSTER, m.id)) {  // ascending
            const db::EventRow* e = f.event(id);
            if (e == nullptr || (e->kind != k48 && e->kind != k89 && e->kind != k51) || !f.names(*e, "monster", m.id)) {
                continue;
            }
            latest = id;
            raids += e->kind == k48 ? 1 : 0;
            heroes += e->kind == k89 ? 1 : 0;
            if (e->kind == k51 && f.value(*e, "maimed") == 1) {
                maimed = 1;
            }
        }
        const Loc lair = b.mf.site_loc(m.lair_site);
        const std::int64_t taken = lair.settlement != 0 ? 1 : 0;
        if (raids < b.h.scourge_min_raids && heroes < 1 && maimed == 0 && taken == 0) {
            continue;
        }
        Cand c;
        c.kind = MATTER_KIND_SCOURGE;
        c.subject_type = T_MONSTER;
        c.subject = m.id;
        c.state = taken == 1 ? MATTER_STATE_UNREDRESSED : MATTER_STATE_AT_LARGE;
        c.heart = lair;
        c.event = latest != 0 ? latest : m.born_event;
        c.x = f.of_entity(T_MONSTER, m.id);
        append_grievance(b.mf, m, c.x);  // P6-09e 4.3
        c.core.push_back(CoreActor{MATTER_ROLE_THREAT, T_MONSTER, m.id});
        if (taken == 1) {
            const db::SettlementRow* u = by_id(f.in.settlements, lair.settlement);
            if (u != nullptr && f.live(u->founder_civ)) {
                c.core.push_back(CoreActor{MATTER_ROLE_HEIR, T_CIV, u->founder_civ});
            }
        }
        if (f.event_kind(m.born_event) == k103) {
            // Spec correction C2: kind divine_monster names its god in role `actor`.
            c.core.push_back(CoreActor{MATTER_ROLE_PATRON, T_GOD, f.role_first(m.born_event, "actor")});
        }
        const std::int64_t might = std::max<std::int64_t>(0, mk->might);
        c.bonus = 100 * std::min<std::int64_t>(2, heroes) + 100 * maimed + 100 * taken +
                  std::min<std::int64_t>(100, might / 60);
        b.keep(std::move(c));
    }
}

void refuges(Build& b) {
    if (!b.enabled(MATTER_KIND_LAST_REFUGE)) {
        return;
    }
    const HookFacts& f = b.f;
    const Id k62 = HookFacts::kind("people_expelled");
    for (const db::RaceRow& r : f.in.races) {
        if (r.present != 1) {
            continue;
        }
        std::vector<Id> all, live;  // C_r, L_r, ascending
        for (const db::CivilizationRow& c : f.in.civilizations) {
            if (c.race == r.id) {
                all.push_back(c.id);
                if (!c.ended_year) {
                    live.push_back(c.id);
                }
            }
        }
        if (live.size() != 1) {
            continue;
        }
        const Id realm = live.front();
        const auto in_all = [&all](Id c) { return std::binary_search(all.begin(), all.end(), c); };
        std::vector<const db::SettlementRow*> lost, own;
        for (const db::SettlementRow& u : f.in.settlements) {
            if (!u.ruined_year && u.owner_civ == realm) {
                own.push_back(&u);
            }
            if (in_all(u.founder_civ) && (u.ruined_year || u.owner_civ != realm)) {
                lost.push_back(&u);
            }
        }
        if (own.empty() || static_cast<std::int64_t>(own.size()) > b.h.refuge_max_towns ||
            static_cast<std::int64_t>(lost.size()) < b.h.refuge_min_lost) {
            continue;
        }
        Cand c;
        c.kind = MATTER_KIND_LAST_REFUGE;
        c.subject_type = T_RACE;
        c.subject = r.id;
        c.state = MATTER_STATE_UNREDRESSED;
        const db::SettlementRow* seat = own.front();
        for (const db::SettlementRow* u : own) {  // ascending id: a tie keeps the smaller
            if (u->population > seat->population) {
                seat = u;
            }
        }
        c.heart = b.mf.settlement_loc(seat->id);
        Id event = 0;
        for (const db::SettlementRow* u : lost) {
            if (u->ruined_year) {
                event = std::max(event, u->ruin_event);
            }
            if (u->ruin_event != 0) {
                c.x.push_back(u->ruin_event);
            }
        }
        Id ending = 0;
        for (const Id id : all) {
            const db::CivilizationRow* civ = by_id(f.in.civilizations, id);
            if (civ->ended_year && civ->ending_event != 0) {
                ending = std::max(ending, civ->ending_event);
                c.x.push_back(civ->ending_event);
            }
        }
        c.event = event != 0 ? event : ending;
        for (const Id id : f.of_entity(T_RACE, r.id)) {
            if (f.event_kind(id) == k62) {
                c.x.push_back(id);
            }
        }
        std::stable_sort(c.x.begin(), c.x.end());
        c.x.erase(std::unique(c.x.begin(), c.x.end()), c.x.end());
        c.core.push_back(CoreActor{MATTER_ROLE_PEOPLE, T_RACE, r.id});
        c.core.push_back(CoreActor{MATTER_ROLE_HEIR, T_CIV, realm});
        // The foe: the live realm of another people that holds the most of the lost towns.
        std::map<Id, std::int64_t> holds;
        for (const db::SettlementRow* u : lost) {
            if (!u->ruined_year && !in_all(u->owner_civ) && f.live(u->owner_civ)) {
                ++holds[u->owner_civ];
            }
        }
        if (holds.empty()) {
            for (const Id e : c.x) {
                std::set<Id> once;
                for (const db::EventParticipantRow& p : b.mf.participants(e)) {
                    if (p.entity_type == T_CIV && !in_all(p.entity_id) && f.live(p.entity_id)) {
                        once.insert(p.entity_id);
                    }
                }
                for (const Id k : once) {
                    ++holds[k];
                }
            }
        }
        Id foe = 0;
        std::int64_t most = 0;
        for (const auto& [k, n] : holds) {  // ascending id: a tie keeps the smaller
            if (n > most) {
                foe = k;
                most = n;
            }
        }
        if (foe != 0) {
            c.core.push_back(CoreActor{MATTER_ROLE_THREAT, T_CIV, foe});
        }
        c.bonus = own.size() == 1 ? 200 : 0;
        b.keep(std::move(c));
    }
}

void fallen_realms(Build& b) {
    if (!b.enabled(MATTER_KIND_FALLEN_REALM)) {
        return;
    }
    const HookFacts& f = b.f;
    for (const db::CivilizationRow& c : f.in.civilizations) {
        if (!c.ended_year || c.ending_event == 0) {
            continue;
        }
        const Id foe = b.mf.first_of_type(c.ending_event, T_CIV, c.id);
        if (foe == 0 || !f.live(foe)) {
            continue;
        }
        bool kept = false, loose = false, annals = false;
        for (const db::ArtifactRow& a : f.in.artifacts) {
            const db::ArtifactHoldingRow* h = a.civ == c.id ? f.open_holding(a.id) : nullptr;
            if (h == nullptr) {
                continue;
            }
            kept = kept || (h->state == 1 && h->holder_type == T_CIV && h->holder != c.id && f.live(h->holder));
            loose = loose || h->state == 3 || h->state == 4 || h->state == 5;
        }
        std::vector<Id> orders;
        for (const db::FactionRow& o : f.in.factions) {
            if (o.kind == 3 && o.civ == c.id && !o.ended_year) {
                orders.push_back(o.id);
            }
        }
        for (const db::ChronicleRow& k : b.mf.in.chronicles) {
            annals = annals || (k.kind == CHRONICLE_ANNALS && k.subject == c.id && k.state == CHRONICLE_LEFT);
        }
        const std::int64_t rho = (kept ? 1 : 0) + (loose ? 1 : 0) + (orders.empty() ? 0 : 1) + (annals ? 1 : 0);
        std::int64_t towns = 0;
        for (const db::SettlementRow& u : f.in.settlements) {
            towns += u.founder_civ == c.id ? 1 : 0;
        }
        if (rho < b.h.fallen_min_remnants ||
            (towns < b.h.fallen_min_towns && *c.ended_year - c.founded_year < b.h.fallen_min_years)) {
            continue;
        }
        Cand m;
        m.kind = MATTER_KIND_FALLEN_REALM;
        m.subject_type = T_CIV;
        m.subject = c.id;
        m.state = MATTER_STATE_UNREDRESSED;
        m.heart = b.mf.seat_place(c.id);
        m.event = c.ending_event;
        const std::int64_t from = *c.ended_year - b.t.fallen_window_years;
        for (const Id id : f.of_entity(T_CIV, c.id)) {
            const db::EventRow* e = f.event(id);
            if (e != nullptr && e->year >= from) {
                m.x.push_back(id);
            }
        }
        m.core.push_back(CoreActor{MATTER_ROLE_FALLEN, T_CIV, c.id});
        m.core.push_back(CoreActor{MATTER_ROLE_THREAT, T_CIV, foe});
        m.core.push_back(CoreActor{MATTER_ROLE_PEOPLE, T_RACE, c.race});
        for (std::size_t i = 0; i < orders.size() && i < 2; ++i) {
            m.core.push_back(CoreActor{MATTER_ROLE_HEIR, T_FACTION, orders[i]});
        }
        const db::SettlementRow* cap = c.capital != 0 ? by_id(f.in.settlements, c.capital) : nullptr;
        m.bonus = 80 * rho + (cap != nullptr && !cap->ruined_year && cap->owner_civ == foe ? 60 : 0);
        b.keep(std::move(m));
    }
}

void long_wars(Build& b) {
    if (!b.enabled(MATTER_KIND_LONG_WAR)) {
        return;
    }
    const HookFacts& f = b.f;
    const Id k21 = HookFacts::kind("war_declared");
    for (const db::RelationRow* r : f.relations("war")) {  // table order
        if (r->until || r->a_type != T_CIV || r->b_type != T_CIV || f.event_kind(r->since_event) != k21 ||
            !f.live(r->a_id) || !f.live(r->b_id) || b.mf.end_year() - r->since < b.h.war_min_years) {
            continue;
        }
        const Id w = r->since_event;
        Cand c;
        c.kind = MATTER_KIND_LONG_WAR;
        c.subject_type = TYPE_EVENT;
        c.subject = w;
        c.state = MATTER_STATE_AT_LARGE;
        c.event = w;
        // P6-09e 4.3: every event naming both realms, whatever its id (the
        // earlier wars of the pair); the heart reads the events from w on.
        c.x = b.mf.naming_both(r->a_id, r->b_id);
        c.x.push_back(w);
        std::stable_sort(c.x.begin(), c.x.end());
        c.x.erase(std::unique(c.x.begin(), c.x.end()), c.x.end());
        Id region = 0;
        for (const Id id : c.x) {  // ascending: the latest stays
            const db::EventRow* e = f.event(id);
            if (id >= w && e != nullptr && e->region != 0) {
                region = e->region;
            }
        }
        c.heart = region != 0 ? b.mf.region_loc(region) : b.mf.seat_place(r->b_id);
        // Spec correction C1: war_declared has the roles attacker and
        // defender; the first party is its first realm by seq.
        Id first = b.mf.first_of_type(w, T_CIV, 0);
        if (first != r->a_id && first != r->b_id) {
            first = r->a_id;
        }
        c.core.push_back(CoreActor{MATTER_ROLE_PARTY, T_CIV, first});
        c.core.push_back(CoreActor{MATTER_ROLE_PARTY, T_CIV, first == r->a_id ? r->b_id : r->a_id});
        c.bonus = std::min<std::int64_t>(200, std::max<std::int64_t>(0, b.mf.end_year() - r->since) / 5);
        if (b.keep(std::move(c))) {
            b.k8_pairs.insert({std::min(r->a_id, r->b_id), std::max(r->a_id, r->b_id)});
        }
    }
}

void dominions(Build& b) {
    if (!b.enabled(MATTER_KIND_DOMINION)) {
        return;
    }
    const HookFacts& f = b.f;
    const Id k117 = HookFacts::kind("artifact_corrupted"), k118 = HookFacts::kind("bearer_corrupted"),
             k125 = HookFacts::kind("vassal_rebelled");
    const std::vector<Id> yoke = {HookFacts::kind("vassal_submitted"), HookFacts::kind("vassal_tribute"),
                                  HookFacts::kind("vassal_joined_war"), HookFacts::kind("vassal_refused"),
                                  HookFacts::kind("vassal_rebelled"),   HookFacts::kind("vassal_freed"),
                                  HookFacts::kind("vassal_absorbed"),   HookFacts::kind("overlord_defended")};
    for (const db::CivilizationRow& o : f.in.civilizations) {
        if (o.ended_year) {
            continue;
        }
        std::vector<const db::RelationRow*> rows;  // V, table order
        for (const db::RelationRow* r : f.relations("vassal")) {
            if (!r->until && r->a_type == T_CIV && r->b_type == T_CIV && r->b_id == o.id && f.live(r->a_id)) {
                rows.push_back(r);
            }
        }
        if (rows.empty()) {
            continue;
        }
        std::int64_t rebelled = 0;
        Id event = 0;
        for (const db::RelationRow* r : rows) {
            event = std::max(event, r->since_event);
            for (const Id id : f.of_entity(T_CIV, r->a_id)) {
                const db::EventRow* e = f.event(id);
                if (e != nullptr && e->kind == k125 && id > r->since_event && f.names(*e, "rebel", r->a_id) &&
                    f.names(*e, "overlord", o.id)) {
                    rebelled = 1;
                }
            }
        }
        const auto vassals = static_cast<std::int64_t>(rows.size());
        if (vassals < b.h.dominion_min_vassals && rebelled == 0) {
            continue;
        }
        Cand c;
        c.kind = MATTER_KIND_DOMINION;
        c.subject_type = T_CIV;
        c.subject = o.id;
        c.state = MATTER_STATE_AT_LARGE;
        c.heart = b.mf.seat_place(o.id);
        c.event = event;
        for (const Id id : f.of_entity(T_CIV, o.id)) {
            if (std::find(yoke.begin(), yoke.end(), f.event_kind(id)) != yoke.end()) {
                c.x.push_back(id);
            }
        }
        // P6-09e 4.3: the war that followed each rebellion.
        const std::vector<Id> yoked = c.x;
        for (const Id id : yoked) {
            const db::EventRow* e = f.event(id);
            if (e == nullptr || e->kind != k125 || !f.names(*e, "overlord", o.id)) {
                continue;
            }
            const Id rebel = f.role_first(*e, "rebel");
            for (const Id later : b.mf.naming_both(rebel, o.id)) {
                if (later > id) {
                    c.x.push_back(later);
                }
            }
        }
        c.core.push_back(CoreActor{MATTER_ROLE_THREAT, T_CIV, o.id});
        // Lead ruling L-B2 (spec correction C4: artifact_corrupted names no
        // figure): the ruler at E is the bearer when a bearer_corrupted (118)
        // names that figure, or when a 117 names o as `civilization` with an
        // id above the since_event of the ruler's open `ruled` row.
        Id bearer = 0;
        for (const db::RelationRow* r : f.relations("ruled")) {
            if (r->until || r->a_type != T_FIGURE || r->b_type != T_CIV || r->b_id != o.id) {
                continue;
            }
            for (const Id id : f.of_entity(T_FIGURE, r->a_id)) {
                const db::EventRow* e = f.event(id);
                if (e != nullptr && e->kind == k118 && f.names(*e, "figure", r->a_id)) {
                    bearer = r->a_id;
                }
            }
            for (const Id id : f.of_entity(T_CIV, o.id)) {
                const db::EventRow* e = f.event(id);
                if (e != nullptr && e->kind == k117 && id > r->since_event && f.names(*e, "civilization", o.id)) {
                    bearer = r->a_id;
                }
            }
            break;  // the ruler at E: the first such row (P6-07 2)
        }
        if (bearer != 0) {
            c.core.push_back(CoreActor{MATTER_ROLE_BEARER, T_FIGURE, bearer});
        }
        std::stable_sort(rows.begin(), rows.end(), [](const db::RelationRow* a, const db::RelationRow* x) {
            return std::make_pair(a->since, a->a_id) < std::make_pair(x->since, x->a_id);
        });
        for (std::size_t i = 0; i < rows.size() && i < 4; ++i) {
            c.core.push_back(CoreActor{MATTER_ROLE_HEIR, T_CIV, rows[i]->a_id});
        }
        for (const db::RelationRow* r : rows) {  // P6-09e 9.2: V by (since, id)
            c.aux.push_back(r->a_id);
        }
        c.bonus = 80 * std::min<std::int64_t>(3, vassals) + 80 * rebelled + (bearer != 0 ? 80 : 0);
        b.keep(std::move(c));
    }
}

void hidden_faiths(Build& b) {
    if (!b.enabled(MATTER_KIND_HIDDEN_FAITH)) {
        return;
    }
    const HookFacts& f = b.f;
    const Id k108 = HookFacts::kind("cult_suppressed"), k129 = HookFacts::kind("cult_hidden"),
             k131 = HookFacts::kind("cult_uncovered"), k100 = HookFacts::kind("divine_bless"),
             k101 = HookFacts::kind("divine_curse"), k104 = HookFacts::kind("divine_mark"),
             k130 = HookFacts::kind("faith_changed");
    for (const db::FactionRow& x : f.in.factions) {
        if (x.kind != 1 || x.ended_year || x.status != 2) {
            continue;
        }
        const db::SettlementRow* town = nullptr;  // of H: the largest population, then the smaller id
        std::int64_t hidden = 0;
        std::vector<Id> towns;
        for (const db::RelationRow* r : f.relations("hidden_in")) {
            if (r->until || r->a_type != T_FACTION || r->a_id != x.id || r->b_type != T_SETTLEMENT ||
                !f.stands(r->b_id) || std::find(towns.begin(), towns.end(), r->b_id) != towns.end()) {
                continue;
            }
            towns.push_back(r->b_id);
            ++hidden;
            const db::SettlementRow* u = by_id(f.in.settlements, r->b_id);
            if (town == nullptr || u->population > town->population ||
                (u->population == town->population && u->id < town->id)) {
                town = u;
            }
        }
        Id refuge = 0;
        for (const db::SiteRow& s : f.in.sites) {  // ascending id: the smallest
            const Id k = f.event_kind(s.origin_event);
            if (s.kind == 7 && !s.ended_year && (k == k108 || k == k131) &&
                f.role_first(s.origin_event, "faction") == x.id) {
                refuge = s.id;
                break;
            }
        }
        if (hidden < b.h.faith_min_towns && refuge == 0) {
            continue;
        }
        Cand c;
        c.kind = MATTER_KIND_HIDDEN_FAITH;
        c.subject_type = T_FACTION;
        c.subject = x.id;
        c.state = MATTER_STATE_CONTAINED;
        c.heart = refuge != 0 ? b.mf.site_loc(refuge) : (town != nullptr ? b.mf.settlement_loc(town->id) : Loc{});
        Id latest = 0, latest_108 = 0;
        for (const Id id : f.of_entity(T_FACTION, x.id)) {  // ascending
            const Id k = f.event_kind(id);
            if (k == k108 || k == k129 || k == k131) {
                latest = id;
            }
            if (k == k108) {
                latest_108 = id;
            }
        }
        c.event = latest != 0 ? latest : x.founding_event;
        c.x = f.of_entity(T_FACTION, x.id);
        const db::GodRow* god = x.god != 0 ? by_id(f.in.gods, x.god) : nullptr;
        const bool evil = god != nullptr && god->camp == 2;
        c.core.push_back(CoreActor{evil ? MATTER_ROLE_THREAT : MATTER_ROLE_PARTY, T_FACTION, x.id});
        c.core.push_back(CoreActor{MATTER_ROLE_PATRON, T_GOD, x.god});
        const Id warden = latest_108 != 0 ? f.role_first(latest_108, "civilization") : 0;
        if (f.live(warden)) {
            c.core.push_back(CoreActor{MATTER_ROLE_WARDEN, T_CIV, warden});
        }
        // P6-09e 4.3: the god's acts on the faith's realm or on the warden;
        // every change of faith naming f.
        if (x.god != 0) {
            for (const Id id : f.of_entity(T_GOD, x.god)) {
                const db::EventRow* e = f.event(id);
                if (e != nullptr && (e->kind == k100 || e->kind == k101 || e->kind == k104) &&
                    f.names(*e, "actor", x.god) &&
                    ((x.civ != 0 && f.names(*e, "civilization", x.civ)) ||
                     (f.live(warden) && f.names(*e, "civilization", warden)))) {
                    c.x.push_back(id);
                }
            }
        }
        for (const Id id : f.of_entity(T_FACTION, x.id)) {
            const db::EventRow* e = f.event(id);
            if (e != nullptr && e->kind == k130 && (f.names(*e, "faction", x.id) || f.names(*e, "former", x.id))) {
                c.x.push_back(id);  // already of X; kept for the rule's sake
            }
        }
        c.bonus = (evil ? 100 : 0) + 60 * std::min<std::int64_t>(3, hidden);
        b.keep(std::move(c));
    }
}

void blights(Build& b) {
    if (!b.enabled(MATTER_KIND_BLIGHTED_LAND)) {
        return;
    }
    const HookFacts& f = b.f;
    for (const Id id : f.of_kind(HookFacts::kind("blight"))) {  // ascending
        const db::EventRow* e = f.event(id);
        const std::int64_t strength = f.value(*e, "strength");
        const db::LandMarkTableRow* k = b.mf.mark_of_event(id);
        if (strength < b.h.blight_min_strength || k == nullptr) {
            continue;
        }
        const Id fig = f.role_first(*e, "figure");
        const bool alive = f.alive(fig);
        Cand c;
        c.kind = MATTER_KIND_BLIGHTED_LAND;
        c.subject_type = TYPE_EVENT;
        c.subject = id;
        c.state = alive ? MATTER_STATE_AT_LARGE : MATTER_STATE_UNREDRESSED;
        c.heart = b.mf.cell_loc(k->region, k->x, k->y);
        c.event = id;
        c.x.push_back(id);
        append(c.x, f.caused_by(id));
        // P6-09e 4.3: the causes of b, the caster's life, and what the blight
        // took: the famines, dwindlings and abandonments within
        // blight_after_years whose settlement lies within the mark.
        append(c.x, b.mf.causes_of(id));
        if (fig != 0) {
            append(c.x, f.of_entity(T_FIGURE, fig));
        }
        for (const std::string_view key : {std::string_view("famine"), std::string_view("settlement_dwindled"),
                                           std::string_view("settlement_abandoned"),
                                           std::string_view("settlement_abandoned_to")}) {
            for (const Id later : f.of_kind(HookFacts::kind(key))) {
                const db::EventRow* le = f.event(later);
                const db::SettlementRow* u =
                    le != nullptr && le->settlement != 0 ? by_id(f.in.settlements, le->settlement) : nullptr;
                if (u != nullptr && le->year >= e->year && le->year <= e->year + b.t.blight_after_years &&
                    HookFacts::d2(u->x, u->y, k->x, k->y) <= k->radius * k->radius) {
                    c.x.push_back(later);
                }
            }
        }
        if (fig != 0) {
            c.core.push_back(CoreActor{alive ? MATTER_ROLE_THREAT : MATTER_ROLE_FALLEN, T_FIGURE, fig});
        }
        const Id realm = b.mf.controller(k->region);
        if (f.live(realm)) {
            c.core.push_back(CoreActor{MATTER_ROLE_HEIR, T_CIV, realm});
        }
        c.bonus = 100 * std::max<std::int64_t>(0, strength - 1);
        b.keep(std::move(c));
    }
}

// P6-09e 4.1: K14, a realm being ground down now.
void besieged_realms(Build& b) {
    if (!b.enabled(MATTER_KIND_REALM_BESIEGED)) {
        return;
    }
    const HookFacts& f = b.f;
    const Id k15 = HookFacts::kind("civ_seceded"), k21 = HookFacts::kind("war_declared"),
             k25 = HookFacts::kind("sacked"), k26 = HookFacts::kind("settlement_captured"),
             k40 = HookFacts::kind("settlements_ceded"), k49 = HookFacts::kind("settlement_overrun"),
             k56 = HookFacts::kind("settlement_fled"), k96 = HookFacts::kind("hold_lost");
    const std::int64_t y0 = b.mf.end_year() - b.t.besieged_window_years;
    for (const db::CivilizationRow& c : f.in.civilizations) {
        if (c.ended_year) {
            continue;
        }
        std::vector<Id> loss, seceded, wars;
        std::set<Id> gone;  // U
        std::int64_t sec = 0;
        std::map<Id, std::int64_t> realms, monsters;  // who is named by how many of those events
        for (const Id id : f.of_entity(T_CIV, c.id)) {  // ascending
            const db::EventRow* e = f.event(id);
            if (e == nullptr || e->year < y0) {
                continue;
            }
            Id foe = 0;
            bool lost = false;
            if ((e->kind == k25 || e->kind == k26) && f.names(*e, "defender", c.id)) {
                lost = true;
                foe = f.role_first(*e, "attacker");
            } else if ((e->kind == k49 || e->kind == k56 || e->kind == k96) && f.names(*e, "civilization", c.id)) {
                lost = true;
            } else if (e->kind == k40 && f.names(*e, "from", c.id)) {
                lost = true;
                foe = f.role_first(*e, "to");
            } else if (e->kind == k15 && f.names(*e, "from", c.id)) {
                seceded.push_back(id);
                sec += std::max<std::int64_t>(0, f.value(*e, "settlements"));
                foe = f.role_first(*e, "civilization");
            } else if (e->kind == k21) {
                wars.push_back(id);
            }
            if (foe != 0 && foe != c.id && f.live(foe)) {
                ++realms[foe];
            }
            if (!lost) {
                continue;
            }
            loss.push_back(id);
            const auto note = [&](Id u) {
                const db::SettlementRow* row = u != 0 ? by_id(f.in.settlements, u) : nullptr;
                if (row != nullptr && (row->ruined_year || row->owner_civ != c.id)) {
                    gone.insert(u);
                }
            };
            if (e->kind == k40) {
                for (const db::EventParticipantRow& p : b.mf.participants(id)) {
                    if (p.entity_type == T_SETTLEMENT) {
                        note(p.entity_id);
                    }
                }
            } else {
                note(e->settlement);
            }
            std::set<Id> once;
            for (const db::EventParticipantRow& p : b.mf.participants(id)) {
                if (p.entity_type == T_MONSTER && f.living_monster(p.entity_id)) {
                    once.insert(p.entity_id);
                }
            }
            for (const Id m : once) {
                ++monsters[m];
            }
        }
        std::int64_t held = 0;
        for (const db::SettlementRow& u : f.in.settlements) {
            held += !u.ruined_year && u.owner_civ == c.id ? 1 : 0;
        }
        const std::int64_t lost = static_cast<std::int64_t>(gone.size()) + sec;
        if (held < 1 || lost < b.h.besieged_min_lost || 1000 * lost < b.h.besieged_permille * (lost + held)) {
            continue;
        }
        bool at_war = false;
        for (const Id other : b.mf.partners("war", c.id)) {
            at_war = at_war || f.live(other);
        }
        Cand m;
        m.kind = MATTER_KIND_REALM_BESIEGED;
        m.subject_type = T_CIV;
        m.subject = c.id;
        m.state = at_war ? MATTER_STATE_AT_LARGE : MATTER_STATE_UNREDRESSED;
        m.heart = b.mf.seat_place(c.id);
        m.event = std::max(loss.empty() ? Id{0} : loss.back(), seceded.empty() ? Id{0} : seceded.back());
        Id foe = 0, beast = 0;
        std::int64_t most = 0;
        for (const auto& [k, n] : realms) {  // ascending id: a tie keeps the smaller
            if (n > most) {
                foe = k;
                most = n;
            }
        }
        if (foe == 0) {
            for (const auto& [k, n] : monsters) {
                if (n > most) {
                    beast = k;
                    most = n;
                }
            }
        }
        m.x = loss;
        append(m.x, seceded);
        append(m.x, wars);
        if (foe != 0) {
            for (const Id id : b.mf.naming_both(c.id, foe)) {
                const db::EventRow* e = f.event(id);
                if (e != nullptr && e->year >= y0) {
                    m.x.push_back(id);
                }
            }
        }
        m.core.push_back(CoreActor{MATTER_ROLE_HEIR, T_CIV, c.id});
        if (foe != 0) {
            m.core.push_back(CoreActor{MATTER_ROLE_THREAT, T_CIV, foe});
        } else if (beast != 0) {
            m.core.push_back(CoreActor{MATTER_ROLE_THREAT, T_MONSTER, beast});
        }
        m.core.push_back(CoreActor{MATTER_ROLE_PEOPLE, T_RACE, c.race});
        std::set<Id> breakaways;
        for (const Id id : seceded) {
            const Id away = f.role_first(id, "civilization");
            if (away != 0) {
                breakaways.insert(away);
            }
        }
        m.aux.assign(breakaways.begin(), breakaways.end());
        m.bonus = 60 * std::min<std::int64_t>(4, lost) + (at_war ? 60 : 0);
        b.keep(std::move(m));
    }
}

// P6-09e 4.2: K15, many wars between two living realms.
void old_enmities(Build& b) {
    if (!b.enabled(MATTER_KIND_OLD_ENMITY)) {
        return;
    }
    const HookFacts& f = b.f;
    for (const auto& [pair, w] : b.mf.war_pairs()) {  // ascending (smaller id, larger id)
        const Id p = pair.first, q = pair.second;
        if (!f.live(p) || !f.live(q) || static_cast<std::int64_t>(w.size()) < b.h.enmity_min_wars ||
            b.k8_pairs.count(pair) != 0) {
            continue;
        }
        Cand c;
        c.kind = MATTER_KIND_OLD_ENMITY;
        c.subject_type = TYPE_EVENT;
        c.subject = w.front();
        c.state = b.mf.joined("war", p, q) ? MATTER_STATE_AT_LARGE : MATTER_STATE_CONTAINED;
        c.event = w.back();
        Id region = 0;
        for (const Id id : b.mf.naming_both(p, q)) {  // ascending: the latest stays
            if (id < c.subject) {
                continue;
            }
            c.x.push_back(id);
            const db::EventRow* e = f.event(id);
            if (e != nullptr && e->region != 0) {
                region = e->region;
            }
        }
        c.heart = region != 0 ? b.mf.region_loc(region) : b.mf.seat_place(q);
        Id first = f.role_first(c.event, "attacker");
        if (first != p && first != q) {
            first = p;
        }
        c.core.push_back(CoreActor{MATTER_ROLE_PARTY, T_CIV, first});
        c.core.push_back(CoreActor{MATTER_ROLE_PARTY, T_CIV, first == p ? q : p});
        c.bonus = 50 * std::min<std::int64_t>(6, static_cast<std::int64_t>(w.size()));
        b.keep(std::move(c));
    }
}

}  // namespace

std::vector<Cand> build_candidates(const MatterFacts& mf, const MatterTuning& t, bool relaxed, std::int64_t& skipped) {
    Build b(mf, t, relaxed);
    horrors(b);        // K1, K2
    dark_relics(b);    // K3
    hoards(b);         // K4
    scourges(b);       // K5
    refuges(b);        // K6
    fallen_realms(b);  // K7
    long_wars(b);      // K8
    dominions(b);      // K9
    hidden_faiths(b);  // K10
    blights(b);        // K11
    besieged_realms(b);  // K14 (P6-09e 4.1)
    old_enmities(b);     // K15 (after K8: 4.2)
    for (Cand& c : b.out) {
        score(mf, t, c);
    }
    std::stable_sort(b.out.begin(), b.out.end(), cand_before);
    skipped = b.skipped;
    return std::move(b.out);
}

std::optional<Cand> floor_candidate(const MatterFacts& mf, const MatterTuning& t, int kind) {
    const HookFacts& f = mf.f;
    if (mf.kind_data(kind).enabled != 1) {
        return std::nullopt;
    }
    Cand c;
    c.kind = kind;
    if (kind == MATTER_KIND_GREAT_DELVE) {  // K12
        const Id g = mf.in.great_first;
        const Id s = g != 0 ? mf.owner_site(g) : 0;
        if (s == 0 || !f.site_exists(s)) {
            return std::nullopt;
        }
        const db::DungeonTableRow* d = f.dungeon(s);
        c.subject_type = TYPE_STRUCTURE;
        c.subject = g;
        c.state = d != nullptr && d->inhabitant_type != 0 ? MATTER_STATE_CONTAINED : MATTER_STATE_UNREDRESSED;
        c.heart = mf.site_loc(s);
        Id founder = 0;
        if (const db::SiteRow* row = by_id(f.in.sites, s)) {
            c.event = row->origin_event;
            founder = row->founder_civ;
        } else if (const db::DerivedSiteRow* dr = by_id(f.in.derived_sites, s)) {
            c.event = dr->origin_event;
            founder = dr->founder_civ;
        }
        for (const Id site : mf.covered_sites(g)) {
            append(c.x, mf.events_at_site(site));
        }
        if (d != nullptr && d->inhabitant_type >= 1 && d->inhabitant_type <= 3 && f.living_monster(d->inhabitant)) {
            c.core.push_back(CoreActor{MATTER_ROLE_THREAT, T_MONSTER, d->inhabitant});
        }
        if (founder != 0) {
            c.core.push_back(heir_or_fallen(f, founder));
        }
    } else if (kind == MATTER_KIND_ELDER_SEAT) {  // K13
        const db::CivilizationRow* best = nullptr;
        for (int pass = 0; pass < 2 && best == nullptr; ++pass) {  // the ended realms, then all
            for (const db::CivilizationRow& r : f.in.civilizations) {  // ascending id
                if ((pass == 1 || r.ended_year) && (best == nullptr || r.founded_year < best->founded_year)) {
                    best = &r;
                }
            }
        }
        if (best == nullptr) {
            return std::nullopt;
        }
        c.subject_type = T_CIV;
        c.subject = best->id;
        c.state = best->ended_year ? MATTER_STATE_UNREDRESSED : MATTER_STATE_CONTAINED;
        c.heart = mf.seat_place(best->id);
        c.event = best->ending_event != 0 ? best->ending_event : best->founding_event;
        c.x = f.of_entity(T_CIV, best->id);
        c.core.push_back(CoreActor{best->ended_year ? MATTER_ROLE_FALLEN : MATTER_ROLE_HEIR, T_CIV, best->id});
        c.core.push_back(CoreActor{MATTER_ROLE_PEOPLE, T_RACE, best->race});
    } else {
        return std::nullopt;
    }
    if (c.heart.form == 0 || c.event == 0 || f.event(c.event) == nullptr) {
        return std::nullopt;
    }
    std::stable_sort(c.x.begin(), c.x.end());
    c.x.erase(std::unique(c.x.begin(), c.x.end()), c.x.end());
    score(mf, t, c);
    return c;
}

}  // namespace worldgen::derive::matter_detail
