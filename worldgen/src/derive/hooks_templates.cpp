// P6-07 6: the compiled template catalogue (6.1) and the rules of templates
// 1 to 24 (6.2) as candidates before duplicates and caps (5.6, 7.1, which
// hooks.cpp applies), and the chronicle candidate of T22 (also the floor's).

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "derive/hooks_internal.hpp"
#include "worldgen/core/math.hpp"
#include "worldgen/derive/hooks.hpp"

namespace worldgen::derive {

namespace {

using hooks_detail::T_ARTIFACT;
using hooks_detail::T_CIV;
using hooks_detail::T_FACTION;
using hooks_detail::T_FIGURE;
using hooks_detail::T_GOD;
using hooks_detail::T_MONSTER;
using hooks_detail::T_RACE;
using hooks_detail::T_REGION;
using hooks_detail::T_SETTLEMENT;
using hooks_detail::T_SITE;

constexpr std::int64_t T_PLAIN = 0;
constexpr std::int64_t T_ROAD = HOOK_TYPE_ROAD;
constexpr std::int64_t T_CHRONICLE = HOOK_TYPE_CHRONICLE;
constexpr std::int64_t T_EVENT = PARAM_TYPE_EVENT;
constexpr std::int64_t T_PRIZE = PARAM_TYPE_PRIZE;
constexpr std::int64_t T_BOOK = PARAM_TYPE_BOOK;
constexpr std::int64_t T_COPY = PARAM_TYPE_COPY;

constexpr std::array<HookParamDef, 4> P1{{{"site", T_SITE}, {"cast_out", T_PLAIN}, {"carried", T_PLAIN}, {"monster", T_MONSTER}}};
constexpr std::array<HookParamDef, 2> P2{{{"monster", T_MONSTER}, {"lair", T_SITE}}};
constexpr std::array<HookParamDef, 2> P3{{{"keeper", T_CIV}, {"taken", T_EVENT}}};
constexpr std::array<HookParamDef, 2> P4{{{"ruler", T_FIGURE}, {"corruption", T_EVENT}}};
constexpr std::array<HookParamDef, 3> P5{{{"artifact", T_ARTIFACT}, {"corruption", T_EVENT}, {"realm", T_CIV}}};
constexpr std::array<HookParamDef, 3> P6{{{"artifact", T_ARTIFACT}, {"buried", T_FIGURE}, {"corruptions", T_PLAIN}}};
constexpr std::array<HookParamDef, 3> P7{{{"lair", T_SITE}, {"hold", T_SETTLEMENT}, {"warren", T_PLAIN}}};
constexpr std::array<HookParamDef, 2> P8{{{"faction", T_FACTION}, {"god", T_GOD}}};
constexpr std::array<HookParamDef, 2> P9{{{"faction", T_FACTION}, {"god", T_GOD}}};
constexpr std::array<HookParamDef, 3> P10{{{"faction", T_FACTION}, {"town", T_SETTLEMENT}, {"refuge", T_PLAIN}}};
constexpr std::array<HookParamDef, 3> P11{{{"deed", T_PLAIN}, {"corruption", T_EVENT}, {"race", T_RACE}}};
constexpr std::array<HookParamDef, 3> P12{{{"host", T_CIV}, {"realm", T_CIV}, {"chronicle", T_CHRONICLE}}};
constexpr std::array<HookParamDef, 3> P13{{{"sworn_type", T_PLAIN}, {"sworn_id", T_PLAIN}, {"chronicle", T_CHRONICLE}}};
constexpr std::array<HookParamDef, 2> P14{{{"order", T_FACTION}, {"chronicle", T_CHRONICLE}}};
constexpr std::array<HookParamDef, 2> P15{{{"motive", T_PLAIN}, {"town", T_SETTLEMENT}}};
constexpr std::array<HookParamDef, 3> P16{{{"lair", T_SITE}, {"cells", T_PLAIN}, {"raid", T_EVENT}}};
constexpr std::array<HookParamDef, 2> P17{{{"host", T_CIV}, {"ruler", T_FIGURE}}};
constexpr std::array<HookParamDef, 1> P18{{{"holder", T_CIV}}};
constexpr std::array<HookParamDef, 2> P19{{{"grievance", T_PLAIN}, {"submission", T_EVENT}}};
constexpr std::array<HookParamDef, 3> P20{{{"hero", T_FIGURE}, {"monster", T_MONSTER}, {"artifact", T_ARTIFACT}}};
constexpr std::array<HookParamDef, 3> P21{{{"from", T_SETTLEMENT}, {"to", T_SETTLEMENT}, {"bridges", T_PLAIN}}};
constexpr std::array<HookParamDef, 1> P22{{{"state", T_PLAIN}}};
constexpr std::array<HookParamDef, 3> P23{{{"copy", T_COPY}, {"book", T_BOOK}, {"author", T_FIGURE}}};
constexpr std::array<HookParamDef, 2> P24{{{"dead", T_FIGURE}, {"artifact", T_ARTIFACT}}};
constexpr std::array<HookParamDef, 1> P25{{{"prize", T_PRIZE}}};
// [r2] P6-08a 12a.2.
constexpr std::array<HookParamDef, 4> P26{{{"kind", T_PLAIN}, {"reason", T_PLAIN}, {"mood", T_PLAIN}, {"site", T_SITE}}};

constexpr int R = HOOK_CLASS_READY;
constexpr int T = HOOK_CLASS_TENSION;
constexpr int P = HOOK_CLASS_PRIZE;

constexpr std::array<HookTemplate, HOOK_TEMPLATE_COUNT> TEMPLATES{{
    {1, "relic_lost", R, T_ARTIFACT, P1},
    {2, "relic_hoarded", R, T_ARTIFACT, P2},
    {3, "regalia_held", R, T_ARTIFACT, P3},
    {4, "corrupt_court", R, T_ARTIFACT, P4},
    {5, "forsworn_hero", R, T_FIGURE, P5},
    {6, "dark_blade_rest", R, T_SITE, P6},
    {7, "sealed_horror", R, T_MONSTER, P7},
    {8, "hidden_cult_town", R, T_SETTLEMENT, P8},
    {9, "hidden_cult_sanctum", R, T_SITE, P9},
    {10, "cult_exiles", R, T_SITE, P10},
    {11, "dark_deed_wrong", R, 0, P11},
    {12, "order_exile", R, T_SITE, P12},
    {13, "order_watch", R, T_SITE, P13},
    {14, "order_disbanded", R, T_SITE, P14},
    {15, "guild_barred", R, T_CIV, P15},
    {16, "lair_near_town", T, T_MONSTER, P16},
    {17, "heir_in_exile", T, T_CIV, P17},
    {18, "claim_unpressed", T, 0, P18},
    {19, "vassal_grievance", T, T_CIV, P19},
    {20, "hero_lost", T, T_SITE, P20},
    {21, "road_given_up", R, T_ROAD, P21},
    {22, "chronicle_sought", R, T_CHRONICLE, P22},
    {23, "book_sought", R, T_SITE, P23},
    {24, "restless_dead", R, T_SITE, P24},
    {25, "prize_talk", P, T_SITE, P25},
    {26, "creature_sought", R, HOOK_TYPE_CREATURE, P26},  // [r2] P6-08a 12a
}};

}  // namespace

std::span<const HookTemplate> hook_templates() noexcept {
    return TEMPLATES;
}

const HookTemplate* hook_template(int number) noexcept {
    if (number < 1 || number > HOOK_TEMPLATE_COUNT) {
        return nullptr;
    }
    return &TEMPLATES[static_cast<std::size_t>(number - 1)];
}

const HookTemplate* hook_template(std::string_view key) noexcept {
    for (const HookTemplate& t : TEMPLATES) {
        if (t.key == key) {
            return &t;
        }
    }
    return nullptr;
}

namespace hooks_detail {

namespace {

using Holds = std::set<std::tuple<std::int64_t, std::int64_t, std::int64_t>>;

// A fresh candidate of template n with its target.
Candidate start(int n, std::int64_t target_type, std::int64_t target_id) {
    Candidate c;
    c.templ = n;
    c.target_type = target_type;
    c.target_id = target_id;
    return c;
}

// 5.4: the event and its year, rank newest (7.1). False when the event does
// not exist (never for a stored world).
bool set_event(const HookFacts& f, Candidate& c, std::int64_t event) {
    const db::EventRow* e = f.event(event);
    if (e == nullptr) {
        return false;
    }
    c.event = e->id;
    c.year = e->year;
    c.rank = {-e->year, -e->id, 0};
    return true;
}

// 5.2: the fallback giver N(place, X), fallback 1; false when N is 0.
bool fallback_giver(const HookFacts& f, Candidate& c, std::int64_t flag = 1) {
    const std::int64_t x = c.target_type == T_SETTLEMENT ? c.target_id : 0;
    const std::int64_t n = f.nearest_town(c.place, x);
    if (n == 0) {
        return false;
    }
    c.giver_type = T_SETTLEMENT;
    c.giver_id = n;
    c.fallback = flag;
    return true;
}

// 5.2: the natural giver (type, id) when it passes its test and is not the
// target, else the fallback; false when dropped.
bool give(const HookFacts& f, Candidate& c, std::int64_t type, std::int64_t id) {
    if (type != 0 && id != 0 && f.giver_ok(type, id) && !(type == c.target_type && id == c.target_id)) {
        c.giver_type = type;
        c.giver_id = id;
        c.fallback = 0;
        return true;
    }
    return fallback_giver(f, c);
}

// Adds c to the run (holds first: the condition holds before the giver).
void emit(const HookFacts& f, TemplateRun& run, Candidate c, std::int64_t type, std::int64_t id) {
    run.holds.emplace(c.target_type, c.target_id, c.event);
    if (!give(f, c, type, id)) {
        ++run.skipped;
        return;
    }
    run.candidates.push_back(std::move(c));
}

// The latest (largest id) event of `kind` with a participant (type, id) that
// passes `ok`; 0 none.
template <class Ok>
std::int64_t latest(const HookFacts& f, std::int64_t type, std::int64_t id, std::int64_t kind, const Ok& ok) {
    const std::vector<std::int64_t>& evs = f.of_entity(type, id);
    for (auto it = evs.rbegin(); it != evs.rend(); ++it) {
        const db::EventRow* e = f.event(*it);
        if (e != nullptr && e->kind == kind && ok(*e)) {
            return e->id;
        }
    }
    return 0;
}

std::int64_t roll_of(std::span<const db::ChronicleRow> chronicles, std::int64_t order) {
    for (const db::ChronicleRow& k : chronicles) {
        if (k.kind == CHRONICLE_ROLL && k.subject == order) {
            return k.id;
        }
    }
    return 0;
}

std::int64_t site_origin_event(const HookFacts& f, std::int64_t site) {
    if (const db::SiteRow* s = by_id(f.in.sites, site)) {
        return s->origin_event;
    }
    if (const db::DerivedSiteRow* d = by_id(f.in.derived_sites, site)) {
        return d->origin_event;
    }
    return 0;
}

// --- T1 to T6: artifacts ------------------------------------------------------------------

// P6-07b 6.1: the cult (kind 1, not ended, hidden included) of smallest id
// whose god is `god`; 0 none or god 0.
std::int64_t cult_of(const HookFacts& f, std::int64_t god) {
    if (god == 0) {
        return 0;
    }
    for (const db::FactionRow& x : f.in.factions) {  // ascending id
        if (x.kind == 1 && x.god == god && !x.ended_year) {
            return x.id;
        }
    }
    return 0;
}

void t1(const HookFacts& f, const HooksTuning& t, TemplateRun& run) {
    const std::int64_t k119 = HookFacts::kind("artifact_cast_out");
    for (const db::ArtifactRow& a : f.in.artifacts) {
        const db::ArtifactHoldingRow* h = f.open_holding(a.id);
        if (h == nullptr || h->state != 4) {
            continue;
        }
        Candidate c = start(1, T_ARTIFACT, a.id);
        const std::int64_t s = f.prize_site(a.id);
        if (s == 0 && f.region(h->region) == nullptr) {  // P6-07b A2: the holding's region does not resolve
            ++run.skipped;
            continue;
        }
        c.place = s != 0 ? f.site_place(s) : Place{0, h->settlement, h->region, h->x, h->y};
        if (!set_event(f, c, h->event)) {
            ++run.skipped;
            continue;
        }
        const db::SiteRow* hs = s != 0 ? by_id(f.in.sites, s) : nullptr;
        const db::DungeonTableRow* d = s != 0 ? f.dungeon(s) : nullptr;
        c.params = {s, f.event_kind(h->event) == k119 ? 1 : 0, hs != nullptr && hs->kind == 1 ? 1 : 0,
                    d != nullptr && d->inhabitant_type == 1 ? d->inhabitant : 0};
        if (t.relic_cast_out_cult == 1 && c.params[1] == 1) {  // P6-07b 6.1: sought by its dark god's cult
            emit(f, run, std::move(c), T_FACTION, cult_of(f, a.god));
            continue;
        }
        std::int64_t giver = f.live(a.civ) ? a.civ : 0;
        if (giver == 0) {
            const std::span<const db::ArtifactHoldingRow> hs_all = f.holdings(a.id);
            for (auto it = hs_all.rbegin(); it != hs_all.rend(); ++it) {  // the latest holding of state 1
                if (it->state == 1) {
                    giver = it->holder_type == T_CIV && f.live(it->holder) ? it->holder : 0;
                    break;
                }
            }
        }
        emit(f, run, std::move(c), T_CIV, giver);
    }
}

void t2(const HookFacts& f, TemplateRun& run) {
    for (const db::ArtifactRow& a : f.in.artifacts) {
        const db::ArtifactHoldingRow* h = f.open_holding(a.id);
        if (h == nullptr || h->state != 3 || h->holder_type != T_MONSTER || !f.living_monster(h->holder)) {
            continue;
        }
        const db::MonsterRow* m = by_id(f.in.monsters, h->holder);
        Candidate c = start(2, T_ARTIFACT, a.id);
        if (m == nullptr || m->lair_site == 0 || !f.site_exists(m->lair_site) || !set_event(f, c, h->event)) {
            ++run.skipped;
            continue;
        }
        c.place = f.site_place(m->lair_site);
        c.params = {m->id, m->lair_site};
        std::int64_t giver = f.live(a.civ) ? a.civ : 0;
        if (giver == 0) {
            const std::int64_t first = f.role_first(h->event, "civilization");
            giver = f.live(first) ? first : 0;
        }
        emit(f, run, std::move(c), T_CIV, giver);
    }
}

void t3(const HookFacts& f, TemplateRun& run) {
    const std::int64_t k112 = HookFacts::kind("artifact_taken");
    for (const db::ArtifactRow& a : f.in.artifacts) {
        const db::ArtifactHoldingRow* h = f.open_holding(a.id);
        const std::int64_t cls = f.artifact_class(a.id);
        if (h == nullptr || h->state != 1 || (cls != 3 && cls != 4) || h->holder_type != T_CIV) {
            continue;
        }
        const std::int64_t k = h->holder;
        if (k == a.civ || !f.live(a.civ) || !f.live(k)) {
            continue;
        }
        const std::int64_t taken = latest(f, T_ARTIFACT, a.id, k112, [&](const db::EventRow& e) {
            return e.year <= h->from_year && f.names(e, "artifact", a.id) && f.names(e, "taker", k);
        });
        Candidate c = start(3, T_ARTIFACT, a.id);
        c.place = f.seat(k);
        if (!set_event(f, c, taken != 0 ? taken : h->event)) {
            ++run.skipped;
            continue;
        }
        c.params = {k, c.event};
        emit(f, run, std::move(c), T_CIV, a.civ);
    }
}

void t4(const HookFacts& f, TemplateRun& run) {
    const std::int64_t k117 = HookFacts::kind("artifact_corrupted");
    for (const db::ArtifactRow& a : f.in.artifacts) {
        const db::ArtifactHoldingRow* h = f.open_holding(a.id);
        if (h == nullptr || h->state != 1 || h->holder_type != T_CIV || !f.live(h->holder)) {
            continue;
        }
        const std::int64_t r = h->holder;
        const std::int64_t x = latest(f, T_ARTIFACT, a.id, k117, [&](const db::EventRow& e) {
            return e.year >= h->from_year && f.names(e, "artifact", a.id) && f.names(e, "civilization", r);
        });
        if (x == 0) {
            continue;
        }
        Candidate c = start(4, T_ARTIFACT, a.id);
        c.place = f.seat(r);
        if (!set_event(f, c, x)) {
            ++run.skipped;
            continue;
        }
        c.params = {f.ruler_at_end(r), x};
        emit(f, run, std::move(c), T_CIV, r);
    }
}

void t5(const HookFacts& f, TemplateRun& run) {
    const std::int64_t k118 = HookFacts::kind("bearer_corrupted");
    for (const db::FigureRow& fg : f.in.figures) {
        if (fg.role != 4 || fg.status != 2 || fg.died) {
            continue;
        }
        const std::int64_t x =
            latest(f, T_FIGURE, fg.id, k118, [&](const db::EventRow& e) { return f.names(e, "figure", fg.id); });
        if (x == 0) {
            continue;
        }
        Candidate c = start(5, T_FIGURE, fg.id);
        std::int64_t region = 0;
        const std::vector<std::int64_t>& evs = f.of_entity(T_FIGURE, fg.id);
        for (auto it = evs.rbegin(); it != evs.rend() && region == 0; ++it) {
            const db::EventRow* e = f.event(*it);
            region = e != nullptr ? e->region : 0;
        }
        if (region == 0 || f.region(region) == nullptr || !set_event(f, c, x)) {
            ++run.skipped;
            continue;
        }
        c.place = f.region_place(region);
        std::int64_t art = 0;
        for (const db::ArtifactRow& a : f.in.artifacts) {  // ascending: the smallest
            const db::ArtifactHoldingRow* h = f.open_holding(a.id);
            if (h != nullptr && h->state == 2 && h->holder_type == T_FIGURE && h->holder == fg.id) {
                art = a.id;
                break;
            }
        }
        c.params = {art, x, fg.civ};
        emit(f, run, std::move(c), T_CIV, f.live(fg.civ) ? fg.civ : 0);
    }
}

void t6(const HookFacts& f, TemplateRun& run) {
    for (const db::ArtifactRow& a : f.in.artifacts) {
        const std::int64_t n118 = f.bearer_corruptions(a.id);
        const db::ArtifactHoldingRow* h = f.open_holding(a.id);
        if (n118 == 0 || h == nullptr || h->state != 5) {
            continue;
        }
        const std::int64_t g = h->holder;
        std::int64_t s = f.prize_site(a.id);
        if (s == 0) {
            s = f.rest(g);
        }
        Candidate c = start(6, T_SITE, s);
        if (s == 0 || !f.site_exists(s) || !set_event(f, c, h->event)) {
            ++run.skipped;
            continue;
        }
        c.place = f.site_place(s);
        c.params = {a.id, g, n118};
        emit(f, run, std::move(c), 0, 0);  // H-R5: no natural giver
    }
}

// --- T7 to T15: horrors, cults, deeds, orders, guilds --------------------------------------

void t7(const HookFacts& f, TemplateRun& run) {
    const std::int64_t k94 = HookFacts::kind("deep_woken"), k95 = HookFacts::kind("deep_sealed"),
                       k96 = HookFacts::kind("hold_lost"), k99 = HookFacts::kind("warren_sealed");
    for (const db::MonsterRow& m : f.in.monsters) {
        const db::MonsterKindRow* mk = by_id(f.in.monster_kinds, m.kind);
        if (m.died || mk == nullptr || mk->wake != 3) {
            continue;
        }
        const db::EventRow* x = nullptr;
        const std::vector<std::int64_t>& evs = f.of_entity(T_MONSTER, m.id);
        for (auto it = evs.rbegin(); it != evs.rend(); ++it) {
            const db::EventRow* e = f.event(*it);
            if (e != nullptr && (e->kind == k94 || e->kind == k95 || e->kind == k96 || e->kind == k99) &&
                f.names(*e, "monster", m.id)) {
                x = e;
                break;
            }
        }
        if (x == nullptr || (x->kind != k95 && x->kind != k99) || m.lair_site == 0 || !f.site_open(m.lair_site)) {
            continue;
        }
        Candidate c = start(7, T_MONSTER, m.id);
        c.place = f.site_place(m.lair_site);
        set_event(f, c, x->id);
        c.params = {m.lair_site, x->settlement, x->kind == k99 ? 1 : 0};
        std::int64_t giver = f.role_first(*x, "civilization");
        if (!f.live(giver)) {
            giver = 0;
            const db::SettlementRow* u = by_id(f.in.settlements, x->settlement);
            if (u != nullptr && f.stands(u->id) && f.live(u->owner_civ)) {
                giver = u->owner_civ;
            }
        }
        emit(f, run, std::move(c), T_CIV, giver);
    }
}

void t8(const HookFacts& f, TemplateRun& run) {
    for (const db::RelationRow* r : f.relations("hidden_in")) {  // table order
        if (r->until || r->a_type != T_FACTION || r->b_type != T_SETTLEMENT) {
            continue;
        }
        const db::FactionRow* x = by_id(f.in.factions, r->a_id);
        const db::SettlementRow* u = by_id(f.in.settlements, r->b_id);
        if (x == nullptr || u == nullptr || !f.stands(u->id) || !f.not_ended(x->id)) {
            continue;
        }
        Candidate c = start(8, T_SETTLEMENT, u->id);
        c.place = f.settlement_place(u->id);
        if (!set_event(f, c, r->since_event)) {
            ++run.skipped;
            continue;
        }
        c.params = {x->id, x->god};
        emit(f, run, std::move(c), T_CIV, f.live(u->owner_civ) ? u->owner_civ : 0);
    }
}

void t9(const HookFacts& f, TemplateRun& run) {
    const std::int64_t k108 = HookFacts::kind("cult_suppressed");
    for (const db::SiteRow& s : f.in.sites) {
        if (s.kind != 7 || f.event_kind(s.origin_event) != k108) {
            continue;
        }
        const db::FactionRow* x = by_id(f.in.factions, f.role_first(s.origin_event, "faction"));
        if (x == nullptr || !f.not_ended(x->id)) {
            continue;
        }
        Candidate c = start(9, T_SITE, s.id);
        c.place = f.site_place(s.id);
        set_event(f, c, s.origin_event);
        c.params = {x->id, x->god};
        emit(f, run, std::move(c), T_CIV, f.live(s.founder_civ) ? s.founder_civ : 0);
    }
}

void t10(const HookFacts& f, TemplateRun& run) {
    for (const std::int64_t id : f.of_kind(HookFacts::kind("cult_uncovered"))) {
        const db::EventRow& x = *f.event(id);
        const std::int64_t refuge = f.value(x, "refuge");
        if (refuge != 1 && refuge != 2) {
            continue;
        }
        const std::int64_t s = f.role_first(x, "site"), fc = f.role_first(x, "faction"),
                           u = f.role_first(x, "settlement"), r = f.role_first(x, "civilization");
        if (s == 0 || !f.site_open(s) || !f.not_ended(fc) || !f.live(r)) {
            continue;
        }
        Candidate c = start(10, T_SITE, s);
        c.place = f.site_place(s);
        set_event(f, c, x.id);
        c.params = {fc, u, refuge};
        emit(f, run, std::move(c), T_CIV, r);
    }
}

void t11(const HookFacts& f, TemplateRun& run) {
    const std::array<std::int64_t, 7> deed_kind = {0, 0, 0, HookFacts::kind("alliance_betrayed"),
                                                   HookFacts::kind("people_expelled"),
                                                   HookFacts::kind("cult_suppressed"), HookFacts::kind("exiled")};
    for (const std::int64_t id : f.of_kind(HookFacts::kind("artifact_corrupted"))) {
        const db::EventRow& k = *f.event(id);
        const std::int64_t d = f.value(k, "deed");
        if (d < 3 || d > 6) {
            continue;
        }
        const std::int64_t r = f.role_first(k, "civilization");
        const db::EventRow* dv = nullptr;
        for (const std::int64_t e : f.caused_by(k.id)) {  // ascending: the smallest id
            const db::EventRow* x = f.event(e);
            if (x != nullptr && x->kind == deed_kind[static_cast<std::size_t>(d)]) {
                dv = x;
                break;
            }
        }
        if (dv == nullptr) {
            ++run.skipped;
            continue;
        }
        if (!f.live(r)) {
            continue;
        }
        Candidate c;
        std::int64_t gtype = 0, gid = 0, race = 0;
        if (d == 3) {
            const std::int64_t b = f.role_first(*dv, "betrayed");
            if (!f.live(b)) continue;
            c = start(11, T_CIV, r);
            c.place = f.seat(r);
            gtype = T_CIV;
            gid = b;
        } else if (d == 4) {
            const std::int64_t u = f.role_first(*dv, "settlement");
            if (!f.stands(u)) continue;
            race = f.role_first(*dv, "race");
            c = start(11, T_SETTLEMENT, u);
            c.place = f.settlement_place(u);
            std::int64_t best = 0, best_d = 0;
            for (const db::CivilizationRow& cv : f.in.civilizations) {  // ascending id: ties keep the smaller
                const std::int64_t cp = f.cap(cv.id);
                if (cv.race != race || !f.live(cv.id) || cp == 0) {
                    continue;
                }
                const Place p = f.settlement_place(cp);
                const std::int64_t dd = HookFacts::d2(p.x, p.y, c.place.x, c.place.y);
                if (best == 0 || dd < best_d) {
                    best = cv.id;
                    best_d = dd;
                }
            }
            gtype = T_CIV;
            gid = best;
        } else if (d == 5) {
            const std::int64_t fc = f.role_first(*dv, "faction");
            if (!f.not_ended(fc)) continue;
            c = start(11, T_CIV, r);
            c.place = f.seat(r);
            gtype = T_FACTION;
            gid = fc;
        } else {
            const std::int64_t g = f.role_first(*dv, "figure");
            if (!f.alive(g)) continue;
            c = start(11, T_CIV, r);
            c.place = f.seat(r);
            gtype = T_FIGURE;
            gid = g;
        }
        set_event(f, c, dv->id);
        c.params = {d, k.id, d == 4 ? race : 0};
        emit(f, run, std::move(c), gtype, gid);
    }
}

// The first `kind` relation row in force at E with a = (7, order), table order; null none.
const db::RelationRow* order_relation(const HookFacts& f, std::string_view kind, std::int64_t order) {
    for (const db::RelationRow* r : f.relations(kind)) {
        if (!r->until && r->a_type == T_FACTION && r->a_id == order) {
            return r;
        }
    }
    return nullptr;
}

// o's latest order_bereft (139) with value outcome; 0 none.
std::int64_t latest_bereft(const HookFacts& f, std::int64_t order, std::int64_t outcome) {
    return latest(f, T_FACTION, order, HookFacts::kind("order_bereft"), [&](const db::EventRow& e) {
        return f.names(e, "order", order) && f.value(e, "outcome") == outcome;
    });
}

void t12(const HookFacts& f, TemplateRun& run, std::span<const db::ChronicleRow> chronicles) {
    for (const db::FactionRow& o : f.in.factions) {
        if (o.kind != 3 || o.status != 4) {
            continue;
        }
        const db::RelationRow* sv = order_relation(f, "serves", o.id);
        const std::int64_t h = sv != nullptr && sv->b_type == T_CIV ? sv->b_id : 0;
        const std::int64_t l = f.last_seat(o.id);
        if (!f.live(h) || l == 0) {
            continue;
        }
        Candidate c = start(12, T_SITE, l);
        c.place = f.site_place(l);
        if (!set_event(f, c, latest_bereft(f, o.id, 1))) {
            ++run.skipped;
            continue;
        }
        c.params = {h, o.civ, roll_of(chronicles, o.id)};
        emit(f, run, std::move(c), T_FACTION, o.id);
    }
}

void t13(const HookFacts& f, TemplateRun& run, std::span<const db::ChronicleRow> chronicles) {
    for (const db::FactionRow& o : f.in.factions) {
        if (o.kind != 3 || o.status != 5) {
            continue;
        }
        const std::int64_t l = f.last_seat(o.id);
        if (l == 0 || !f.site_open(l)) {
            continue;
        }
        Candidate c = start(13, T_SITE, l);
        c.place = f.site_place(l);
        if (!set_event(f, c, latest_bereft(f, o.id, 0))) {
            ++run.skipped;
            continue;
        }
        const db::RelationRow* sw = order_relation(f, "sworn", o.id);
        c.params = {sw != nullptr ? sw->b_type : 0, sw != nullptr ? sw->b_id : 0, roll_of(chronicles, o.id)};
        emit(f, run, std::move(c), T_FACTION, o.id);
    }
}

void t14(const HookFacts& f, TemplateRun& run, std::span<const db::ChronicleRow> chronicles) {
    for (const db::FactionRow& o : f.in.factions) {
        if (o.kind != 3 || o.ending != 3) {
            continue;
        }
        const std::int64_t l = f.last_seat(o.id);
        if (l == 0) {
            continue;
        }
        Candidate c = start(14, T_SITE, l);
        c.place = f.site_place(l);
        if (!set_event(f, c, o.ending_event)) {
            ++run.skipped;
            continue;
        }
        c.params = {o.id, roll_of(chronicles, o.id)};
        emit(f, run, std::move(c), T_CIV, f.live(o.civ) ? o.civ : 0);
    }
}

void t15(const HookFacts& f, TemplateRun& run) {
    const std::int64_t k133 = HookFacts::kind("chapter_opened");
    for (const std::int64_t id : f.of_kind(HookFacts::kind("guild_driven_out"))) {
        const db::EventRow& x = *f.event(id);
        const std::int64_t r = f.role_first(x, "civilization"), g = f.role_first(x, "guild");
        if (!f.live(r)) {
            continue;
        }
        bool returned = false;
        for (const std::int64_t e : f.of_entity(T_FACTION, g)) {
            const db::EventRow* y = f.event(e);
            if (y != nullptr && y->kind == k133 && y->year > x.year && f.names(*y, "guild", g) &&
                f.names(*y, "civilization", r)) {
                returned = true;
                break;
            }
        }
        if (returned) {
            continue;
        }
        Candidate c = start(15, T_CIV, r);
        c.place = f.seat(r);
        set_event(f, c, x.id);
        c.params = {f.value(x, "motive"), f.role_first(x, "settlement")};
        emit(f, run, std::move(c), T_FACTION, g);
    }
}

// --- T16 to T21: tensions and roads ---------------------------------------------------------

void t16(const HookFacts& f, const HooksTuning& t, TemplateRun& run, std::span<const Candidate> rows_so_far) {
    const std::int64_t k48 = HookFacts::kind("monster_raid");
    std::set<std::int64_t> sealed;
    for (const Candidate& r : rows_so_far) {
        if (r.templ == 7) {
            sealed.insert(r.target_id);
        }
    }
    const std::int64_t near2 = t.near_cells * t.near_cells;
    for (const db::MonsterRow& m : f.in.monsters) {
        if (m.died || m.lair_site == 0 || !f.site_open(m.lair_site) || sealed.count(m.id) != 0) {
            continue;
        }
        const Place lp = f.site_place(m.lair_site);
        const Place probe{0, 0, lp.region, lp.x, lp.y};
        const std::int64_t u = f.nearest_town(probe, lp.settlement);
        if (u == 0) {
            continue;
        }
        const Place up = f.settlement_place(u);
        const std::int64_t dd = HookFacts::d2(up.x, up.y, lp.x, lp.y);
        if (dd > near2) {
            continue;
        }
        Candidate c = start(16, T_MONSTER, m.id);
        c.place = lp;
        if (!set_event(f, c, site_origin_event(f, m.lair_site))) {
            ++run.skipped;
            continue;
        }
        const std::int64_t raid = latest(f, T_MONSTER, m.id, k48, [&](const db::EventRow& e) {
            return e.settlement == u && f.names(e, "monster", m.id);
        });
        c.params = {m.lair_site, static_cast<std::int64_t>(isqrt_u64(static_cast<std::uint64_t>(dd))), raid};
        // P6-07b 6.2: a lair that raided the town ranks before every quiet lair.
        c.rank = t.lair_raid_first == 1 ? std::array<std::int64_t, 3>{raid == 0 ? 1 : 0, dd, m.id}
                                        : std::array<std::int64_t, 3>{dd, m.id, 0};
        emit(f, run, std::move(c), T_SETTLEMENT, u);
    }
}

void t17(const HookFacts& f, TemplateRun& run) {
    const std::int64_t k82 = HookFacts::kind("exiled");
    for (const db::FigureRow& fg : f.in.figures) {
        if (fg.role != 2 || fg.status != 2 || fg.died || !f.live(fg.civ)) {
            continue;
        }
        std::int64_t x =
            latest(f, T_FIGURE, fg.id, k82, [&](const db::EventRow& e) { return f.names(e, "figure", fg.id); });
        if (x == 0) {
            x = fg.start_event;
        }
        Candidate c = start(17, T_CIV, fg.civ);
        if (!set_event(f, c, x)) {
            ++run.skipped;
            continue;
        }
        const std::int64_t h = f.role_first(x, "host");
        c.place = f.live(h) && f.cap(h) != 0 ? f.seat(h) : f.seat(fg.civ);
        c.params = {h, f.ruler_at_end(fg.civ)};
        emit(f, run, std::move(c), T_FIGURE, fg.id);
    }
}

bool pair_of(const db::RelationRow& r, std::int64_t a, std::int64_t b) {
    return r.a_type == T_CIV && r.b_type == T_CIV &&
           ((r.a_id == a && r.b_id == b) || (r.a_id == b && r.b_id == a));
}

// 6.2 T18 (g): c and h bound at E.
bool bound_at_end(const HookFacts& f, std::int64_t c, std::int64_t h) {
    for (const db::RelationRow* r : f.relations("vassal")) {
        if (!r->until && pair_of(*r, c, h)) {
            return true;
        }
    }
    // A shared overlord: every overlord of c against every overlord of h.
    for (const db::RelationRow* rc : f.relations("vassal")) {
        if (rc->until || rc->a_type != T_CIV || rc->b_type != T_CIV || rc->a_id != c) continue;
        for (const db::RelationRow* rh : f.relations("vassal")) {
            if (!rh->until && rh->a_type == T_CIV && rh->b_type == T_CIV && rh->a_id == h && rh->b_id == rc->b_id) {
                return true;
            }
        }
    }
    for (const db::RelationRow* r : f.relations("alliance")) {
        if (r->until) continue;
        for (const db::RelationRow* v : f.relations("vassal")) {
            if (v->until || v->a_type != T_CIV || v->b_type != T_CIV) continue;
            if ((v->a_id == c && pair_of(*r, v->b_id, h)) || (v->a_id == h && pair_of(*r, v->b_id, c))) {
                return true;
            }
        }
    }
    return false;
}

void t18(const HookFacts& f, const HooksTuning& t, TemplateRun& run) {
    const std::int64_t k20 = HookFacts::kind("claim"), k39 = HookFacts::kind("claim_settlements"),
                       k41 = HookFacts::kind("claim_dropped"), k121 = HookFacts::kind("vassal_submitted");
    std::vector<std::int64_t> claims = f.of_kind(k20);
    const std::vector<std::int64_t>& more = f.of_kind(k39);
    claims.insert(claims.end(), more.begin(), more.end());
    std::stable_sort(claims.begin(), claims.end());
    const std::vector<std::int64_t>& subs = f.of_kind(k121);
    for (const std::int64_t id : claims) {
        const db::EventRow& cl = *f.event(id);
        const std::int64_t c = f.role_first(cl, "claimant"), h = f.role_first(cl, "holder");
        if (!f.live(c) || !f.live(h)) continue;                       // (a)
        if (f.in.end_year - cl.year > t.claim_years) continue;         // (b)
        bool cleared = false;
        for (const std::int64_t e : f.caused_by(cl.id)) {               // (c)
            cleared = cleared || f.event_kind(e) == k41;
        }
        for (const db::RelationRow* r : f.relations("war")) {           // (d)
            cleared = cleared || (pair_of(*r, c, h) && r->since_event > cl.id);
        }
        for (const db::RelationRow* r : f.relations("alliance")) {      // (e)
            cleared = cleared || (pair_of(*r, c, h) && (r->since_event > cl.id || !r->until));
        }
        for (auto it = std::upper_bound(subs.begin(), subs.end(), cl.id); it != subs.end() && !cleared; ++it) {  // (f)
            const db::EventRow& x = *f.event(*it);
            const std::int64_t v = f.role_first(x, "vassal"), o = f.role_first(x, "overlord");
            const std::int64_t z = v == c ? h : v == h ? c : 0;
            if (z == 0) continue;
            if (z == o) {
                cleared = true;
                break;
            }
            if (z == v) continue;
            for (const db::RelationRow* r : f.relations("alliance")) {
                cleared = cleared || (pair_of(*r, o, z) && HookFacts::in_force_at(*r, x.id));
            }
            for (const db::RelationRow* r : f.relations("vassal")) {
                cleared = cleared || (r->a_type == T_CIV && r->b_type == T_CIV && r->a_id == z && r->b_id == o &&
                                      HookFacts::in_force_at(*r, x.id));
            }
        }
        if (cleared || bound_at_end(f, c, h)) continue;                // (g)
        Candidate cand;
        if (cl.kind == k20) {
            const std::int64_t region = cl.region;
            bool held = false;
            for (const db::RegionControlRow& rc : f.in.region_control) {
                held = held || (rc.region == region && !rc.to_year && rc.civ == h);
            }
            if (!held || f.region(region) == nullptr) continue;
            cand = start(18, T_REGION, region);
            cand.place = f.region_place(region);
        } else {
            const history::KindDef* kd = history::compiled_event_catalogue().find_id(cl.kind);
            const history::RoleDef* rd = kd != nullptr ? kd->find_role("settlement") : nullptr;
            std::int64_t u = 0;
            const auto lo = std::lower_bound(f.in.event_participants.begin(), f.in.event_participants.end(), cl.id,
                                             [](const db::EventParticipantRow& p, std::int64_t e) { return p.event < e; });
            for (auto it = lo; rd != nullptr && it != f.in.event_participants.end() && it->event == cl.id; ++it) {
                const db::SettlementRow* s = by_id(f.in.settlements, it->entity_id);
                if (it->role == rd->seq && s != nullptr && f.stands(s->id) && s->owner_civ == h) {
                    u = s->id;
                    break;
                }
            }
            if (u == 0) continue;
            cand = start(18, T_SETTLEMENT, u);
            cand.place = f.settlement_place(u);
        }
        set_event(f, cand, cl.id);
        cand.params = {h};
        emit(f, run, std::move(cand), T_CIV, c);
    }
}

void t19(const HookFacts& f, TemplateRun& run) {
    const std::int64_t k122 = HookFacts::kind("vassal_tribute"), k124 = HookFacts::kind("vassal_refused"),
                       k125 = HookFacts::kind("vassal_rebelled");
    for (const db::RelationRow* r : f.relations("vassal")) {
        if (r->until || r->a_type != T_CIV || r->b_type != T_CIV) continue;
        const std::int64_t v = r->a_id, o = r->b_id;
        if (!f.live(v) || !f.live(o)) continue;
        std::int64_t g = 0, grievance = 0;
        const std::vector<std::int64_t>& evs = f.of_entity(T_CIV, v);
        for (auto it = evs.rbegin(); it != evs.rend() && g == 0; ++it) {
            const db::EventRow& e = *f.event(*it);
            if (e.year < r->since) continue;
            if (e.kind == k122 && f.names(e, "payer", v) && f.names(e, "payee", o)) {
                g = e.id;
                grievance = 1;
            } else if (e.kind == k124 && f.names(e, "vassal", v) && f.names(e, "overlord", o) &&
                       f.value(e, "counted") == 1) {
                g = e.id;
                grievance = 2;
            } else if (e.kind == k125 && f.names(e, "rebel", v) && f.names(e, "overlord", o)) {
                g = e.id;
                grievance = 3;
            }
        }
        if (g == 0) continue;
        Candidate c = start(19, T_CIV, o);
        c.place = f.seat(o);
        set_event(f, c, g);
        c.params = {grievance, r->since_event};
        emit(f, run, std::move(c), T_CIV, v);
    }
}

void t20(const HookFacts& f, TemplateRun& run) {
    for (const std::int64_t id : f.of_kind(HookFacts::kind("hero_slain"))) {
        const db::EventRow& x = *f.event(id);
        const std::int64_t fg = f.role_first(x, "figure"), m = f.role_first(x, "monster");
        const db::MonsterRow* mr = by_id(f.in.monsters, m);
        if (mr == nullptr || mr->died || mr->lair_site == 0 || !f.site_open(mr->lair_site)) continue;
        Candidate c = start(20, T_SITE, mr->lair_site);
        c.place = f.site_place(mr->lair_site);
        set_event(f, c, x.id);
        std::int64_t art = 0;
        for (const db::ArtifactRow& a : f.in.artifacts) {
            const db::ArtifactHoldingRow* h = f.open_holding(a.id);
            if (h == nullptr || h->state != 3 || h->holder_type != T_MONSTER || h->holder != m) continue;
            bool borne = false;
            for (const db::ArtifactHoldingRow& e : f.holdings(a.id)) {
                borne = borne || (e.seq < h->seq && e.state == 2 && e.holder_type == T_FIGURE && e.holder == fg);
            }
            if (borne) {
                art = a.id;
                break;
            }
        }
        c.params = {fg, m, art};
        const db::FigureRow* fr = by_id(f.in.figures, fg);
        const std::int64_t civ = fr != nullptr ? fr->civ : 0;
        emit(f, run, std::move(c), T_CIV, f.live(civ) ? civ : 0);
    }
}

void t21(const HookFacts& f, TemplateRun& run) {
    const std::int64_t k142 = HookFacts::kind("road_built");
    for (const db::RoadTableRow& r : f.in.roads) {
        if ((r.kind != 1 && r.kind != 2) || !r.ended_year) continue;
        const std::int64_t a = r.from_settlement, b = r.to_settlement;
        const std::int64_t giver = f.stands(a) ? a : f.stands(b) ? b : 0;
        if (giver == 0) continue;
        Candidate c = start(21, T_ROAD, r.id);
        c.place = f.settlement_place(giver);
        if (!set_event(f, c, r.ending_event != 0 ? r.ending_event : r.built_event)) {
            ++run.skipped;
            continue;
        }
        const db::EventRow* built = f.event(r.built_event);
        const std::int64_t bridges = built != nullptr && built->kind == k142 ? f.value(*built, "bridges") : 0;
        c.params = {a, b, bridges};
        c.rank = {-bridges, -*r.ended_year, r.id};
        emit(f, run, std::move(c), T_SETTLEMENT, giver);
    }
}

// --- T22 to T24: chronicles, books, the restless dead ---------------------------------------

void t22(const HookFacts& f, TemplateRun& run, std::span<const db::ChronicleRow> chronicles) {
    for (const db::ChronicleRow& k : chronicles) {
        if (k.state != CHRONICLE_LEFT && k.state != CHRONICLE_PLUNDERED) continue;
        Candidate c;
        run.holds.emplace(T_CHRONICLE, k.id, k.event);
        if (!chronicle_candidate(f, k, c)) {
            ++run.skipped;
            continue;
        }
        run.candidates.push_back(std::move(c));
    }
}

void t23(const HookFacts& f, const HooksTuning& t, TemplateRun& run) {
    for (const db::SpellbookTableRow& k : f.in.spellbooks) {
        if ((k.state != 2 && k.state != 4) || k.site == 0 || f.dungeon(k.site) == nullptr) continue;
        const db::BookRow* b = by_id(f.in.books, k.book);
        const std::int64_t author = b != nullptr ? b->author : 0;
        const db::FigureRow* fr = by_id(f.in.figures, author);
        Candidate c = start(23, T_SITE, k.site);
        c.place = f.site_place(k.site);
        if (!set_event(f, c, k.event)) {
            ++run.skipped;
            continue;
        }
        c.params = {k.id, k.book, author};
        if (t.books_oldest_first == 1) {  // P6-07b 6.5: oldest first
            c.rank = {c.year, c.event, 0};
        }
        std::vector<std::int64_t> guilds;
        for (const std::int64_t g : f.learning_guilds()) {
            if (f.not_ended(g)) guilds.push_back(g);
        }
        std::int64_t giver = 0;
        for (const std::int64_t g : guilds) {  // G1
            const db::FactionRow* gr = by_id(f.in.factions, g);
            if (author != 0 && gr != nullptr && gr->founder == author) {
                giver = g;
                break;
            }
        }
        if (giver == 0 && fr != nullptr) {  // G2
            const db::CivilizationRow* cv = fr->civ != 0 ? by_id(f.in.civilizations, fr->civ) : nullptr;
            const std::int64_t race = fr->civ != 0 ? (cv != nullptr ? cv->race : 0) : fr->race;
            const std::int64_t side = f.race_side(race);
            for (const std::int64_t g : guilds) {
                const db::FactionRow* gr = by_id(f.in.factions, g);
                const db::GuildKindRow* gk = gr != nullptr ? by_id(f.in.guild_kinds, gr->subkind) : nullptr;
                if (side != 0 && gk != nullptr && gk->side == side) {
                    giver = g;
                    break;
                }
            }
        }
        if (giver == 0) {  // G3
            std::int64_t best_d = 0;
            for (const std::int64_t g : guilds) {
                const std::int64_t hs = f.house(g);
                if (hs == 0) continue;
                const Place hp = f.site_place(hs);
                const std::int64_t dd = HookFacts::d2(hp.x, hp.y, c.place.x, c.place.y);
                if (giver == 0 || dd < best_d) {
                    giver = g;
                    best_d = dd;
                }
            }
        }
        emit(f, run, std::move(c), T_FACTION, giver);
    }
}

void t24(const HookFacts& f, TemplateRun& run, std::span<const Candidate> rows_so_far) {
    std::set<std::int64_t> rest_targets;
    for (const Candidate& r : rows_so_far) {
        if (r.templ == 6) rest_targets.insert(r.target_id);
    }
    for (const db::DungeonTableRow& d : f.in.dungeons) {  // ascending site
        if (d.inhabitant_type != 5 || rest_targets.count(d.site) != 0) continue;
        Candidate c = start(24, T_SITE, d.site);
        c.place = f.site_place(d.site);
        if (!set_event(f, c, site_origin_event(f, d.site))) {
            ++run.skipped;
            continue;
        }
        std::int64_t art = 0;
        for (const db::ArtifactRow& a : f.in.artifacts) {
            const db::ArtifactHoldingRow* h = f.open_holding(a.id);
            if (d.inhabitant != 0 && h != nullptr && h->state == 5 && h->holder_type == T_FIGURE &&
                h->holder == d.inhabitant) {
                art = a.id;
                break;
            }
        }
        c.params = {d.inhabitant, art};
        run.holds.emplace(c.target_type, c.target_id, c.event);
        if (!fallback_giver(f, c, 0)) {  // 5.2: the natural giver is N(s, 0), fallback 0
            ++run.skipped;
            continue;
        }
        run.candidates.push_back(std::move(c));
    }
}

}  // namespace

bool chronicle_giver(const HookFacts& f, const db::ChronicleRow& k, Candidate& c) {
    if (k.kind == CHRONICLE_ANNALS) {
        return give(f, c, T_CIV, f.live(k.subject) ? k.subject : 0);
    }
    return give(f, c, T_FACTION, f.not_ended(k.subject) ? k.subject : 0);
}

bool chronicle_candidate(const HookFacts& f, const db::ChronicleRow& k, Candidate& c) {
    c = start(22, T_CHRONICLE, k.id);
    c.place = k.site != 0 ? f.site_place(k.site) : f.settlement_place(k.settlement);
    if (!set_event(f, c, k.event)) {
        return false;
    }
    c.params = {k.state};
    return chronicle_giver(f, k, c);
}

TemplateRun template_candidates(const HookFacts& f, int number, const HooksTuning& t,
                                std::span<const db::ChronicleRow> chronicles, std::span<const Candidate> rows_so_far) {
    TemplateRun run;
    switch (number) {
        case 1: t1(f, t, run); break;
        case 2: t2(f, run); break;
        case 3: t3(f, run); break;
        case 4: t4(f, run); break;
        case 5: t5(f, run); break;
        case 6: t6(f, run); break;
        case 7: t7(f, run); break;
        case 8: t8(f, run); break;
        case 9: t9(f, run); break;
        case 10: t10(f, run); break;
        case 11: t11(f, run); break;
        case 12: t12(f, run, chronicles); break;
        case 13: t13(f, run, chronicles); break;
        case 14: t14(f, run, chronicles); break;
        case 15: t15(f, run); break;
        case 16: t16(f, t, run, rows_so_far); break;
        case 17: t17(f, run); break;
        case 18: t18(f, t, run); break;
        case 19: t19(f, run); break;
        case 20: t20(f, run); break;
        case 21: t21(f, run); break;
        case 22: t22(f, run, chronicles); break;
        case 23: t23(f, t, run); break;
        case 24: t24(f, run, rows_so_far); break;
        default: fail("template " + num(number) + " has no rule here");
    }
    return run;
}

}  // namespace hooks_detail

}  // namespace worldgen::derive
