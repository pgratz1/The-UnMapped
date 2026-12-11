#pragma once
// Spec P5-11b (docs/specs/p5-11b-dark-deed.md r1): the formulas of 3.3, 5.3, 7 and 10.4 (p511b_f, hand-checkable) and
// the reader checks of 8, the invariants of 11 and the statistics of 10.5 checked from the rows of a world file
// (p511b_check), ported from the independent reference (worldgen/tests/reference/p5_11b_dark_deed_reference.py:
// pick_deed, cand_weight, act_of, repeat_term, q_ruler_n, fallback_messages, summary_order, deed_events,
// reader_problems, violations, stats_of_tables). Written from the spec alone; the only library names are the generic
// row reader (through p511_check::World) and the content set, so this header compiles on 0.32.0.
//
// What rows cannot show is left out and named at each check (11 items 2 and 6, the replays of streams 131, 132 and
// 130's rising q): the reference checks those inside its replay (golden p5-11b-dark-deed.txt).
#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "p5_11a_checks.hpp"
#include "p5_11b_api.hpp"

namespace p511b_f {

// 3.3: the candidate weight W (the weights of the possible deeds with w > 0); `possible` holds deed codes 1 to 7.
inline std::int64_t cand_weight(const std::vector<std::int64_t>& w, const std::set<std::int64_t>& possible) {
    std::int64_t s = 0;
    for (std::int64_t d = 1; d <= 7; ++d) {
        const std::int64_t x = w.at(static_cast<std::size_t>(d - 1));
        if (x > 0 && possible.count(d) != 0U) s += x;
    }
    return s;
}
// 3.3: the first d of cand whose cumulative weight is above u; 0 when cand is empty.
inline std::int64_t pick_deed(const std::vector<std::int64_t>& w, const std::set<std::int64_t>& possible, std::int64_t u) {
    std::int64_t cum = 0;
    for (std::int64_t d = 1; d <= 7; ++d) {
        const std::int64_t x = w.at(static_cast<std::size_t>(d - 1));
        if (x <= 0 || possible.count(d) == 0U) continue;
        cum += x;
        if (cum > u) return d;
    }
    return 0;
}
// 3.3 choose_act: warlike 1 + k, grasping 3 + k (k = pick(D, 2)).
inline std::int64_t act_of(std::int64_t temper, std::int64_t k) { return (temper == 1 ? 1 : 3) + k; }
// 3.3: deeds are on for a temper when its record's weights sum above 0.
inline bool deeds_on(const std::vector<std::int64_t>& w) {
    std::int64_t s = 0;
    for (const std::int64_t x : w) s += x;
    return s > 0;
}
// 5.3: min(n x cast_repeat_permille, cast_repeat_max_permille).
inline std::int64_t repeat_term(std::int64_t n, std::int64_t per, std::int64_t cap) { return std::min(n * per, cap); }
// P5-11a 5.2 with 5.3's term added before the clamp.
inline std::int64_t q_ruler(const p511a_f::Cast& t, std::int64_t temper, std::int64_t reign_pm, std::int64_t n,
                            std::int64_t per, std::int64_t cap) {
    const std::int64_t q = t.ruler + t.temper[static_cast<std::size_t>(temper)] +
                           (reign_pm >= t.reign_long ? t.reign : 0) + repeat_term(n, per, cap);
    return p511a_f::clamp(q, 0, t.max);
}
inline std::int64_t q_bearer(const p511a_f::Cast& t, std::int64_t role, std::int64_t skill, std::int64_t slew_might,
                             std::int64_t n, std::int64_t per, std::int64_t cap) {
    const std::int64_t q = (role == 3 ? t.general + (skill >= t.skill_min ? t.skill : 0)
                                      : t.hero + (slew_might > 0 ? t.slayer : 0)) +
                           repeat_term(n, per, cap);
    return p511a_f::clamp(q, 0, t.max);
}
// 7 artifacts_deed_fallback: each record all 0 or tyranny (index 6) >= 1.
inline std::vector<std::string> fallback_messages(const std::vector<std::int64_t>& warlike,
                                                  const std::vector<std::int64_t>& grasping) {
    std::vector<std::string> out;
    const std::pair<const char*, const std::vector<std::int64_t>*> recs[2] = {{"warlike", &warlike},
                                                                             {"grasping", &grasping}};
    for (const auto& [word, w] : recs) {
        if (deeds_on(*w) && w->at(6) < 1) {
            out.push_back(std::string("deed_weight_") + word + ": tyranny must be at least 1 when any deed weight is set");
        }
    }
    return out;
}
// 10.4 on items (id, evil, S, events 117 to 119, holdings): the ids shown, in L order.
struct Item {
    std::int64_t id = 0;
    bool evil = false;
    std::int64_t s = 0, events = 0, holdings = 0;
};
inline std::vector<std::int64_t> summary_order(std::vector<Item> items) {
    std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
        const auto ka = std::make_tuple(a.evil ? 0 : 1, a.s, -a.events, -a.holdings, a.id);
        const auto kb = std::make_tuple(b.evil ? 0 : 1, b.s, -b.events, -b.holdings, b.id);
        return ka < kb;
    });
    const std::size_t m = std::min<std::size_t>(items.size(), static_cast<std::size_t>(p511bapi::SUMMARY_ARTIFACTS_MAX));
    std::vector<std::size_t> shown;
    for (std::size_t i = 0; i < m; ++i) shown.push_back(i);
    std::size_t r = 0;
    for (const std::size_t i : shown) r += items[i].s <= 2 ? 1U : 0U;
    const std::size_t want = static_cast<std::size_t>(p511bapi::SUMMARY_RESERVED);
    if (r < want) {
        std::vector<std::size_t> extra;
        for (std::size_t i = m; i < items.size() && extra.size() < want - r; ++i) {
            if (items[i].s <= 2) extra.push_back(i);
        }
        std::vector<std::size_t> drop;
        for (std::size_t k = shown.size(); k > 0 && drop.size() < extra.size(); --k) {
            if (items[shown[k - 1U]].s >= 3) drop.push_back(shown[k - 1U]);
        }
        extra.resize(drop.size());
        std::vector<std::size_t> keep;
        for (const std::size_t i : shown) {
            if (std::find(drop.begin(), drop.end(), i) == drop.end()) keep.push_back(i);
        }
        keep.insert(keep.end(), extra.begin(), extra.end());
        std::sort(keep.begin(), keep.end());
        shown = keep;
    }
    std::vector<std::int64_t> out;
    for (const std::size_t i : shown) out.push_back(items[i].id);
    return out;
}

}  // namespace p511b_f

namespace p511b_check {

using p511_check::I;
using p511_check::n;
using p511_check::Row;
using p511_check::S;
using p511_check::World;
namespace wd = worldgen::data;

struct Tuning {
    std::vector<std::int64_t> warlike = std::vector<std::int64_t>(7, 0), grasping = std::vector<std::int64_t>(7, 0);
    std::int64_t expel_gap = 0;
    [[nodiscard]] const std::vector<std::int64_t>& of(std::int64_t temper) const {
        static const std::vector<std::int64_t> none(7, 0);
        return temper == 1 ? warlike : temper == 3 ? grasping : none;
    }
};
inline std::vector<std::int64_t> weights_of(const wd::Record& r, const std::string& field) {
    std::vector<std::int64_t> out(7, 0);
    if (const wd::Value* v = r.find(field); v != nullptr) {
        for (std::size_t i = 0; i < 7U; ++i) out[i] = v->as_record().get_int(p511bapi::deed_words()[i]);
    }
    return out;
}
inline Tuning tuning_of(const wd::ContentSet& c) {
    Tuning t;
    if (const wd::Definition* d = c.find("history", "artifacts"); d != nullptr) {
        t.warlike = weights_of(d->record, "deed_weight_warlike");
        t.grasping = weights_of(d->record, "deed_weight_grasping");
    }
    t.expel_gap = p511api::tuning_or(c, "relations", "expel_gap_years", 0);
    return t;
}

// 8.1's kinds of each deed (reading T11b-1: deed 2 may be kind 20 or 39).
inline bool deed_kind(std::int64_t d, const std::string& k) {
    switch (d) {
        case 1: return k == "war_declared";
        case 2: return k == "claim" || k == "claim_settlements";
        case 3: return k == "alliance_betrayed";
        case 4: return k == "people_expelled";
        case 5: return k == "cult_suppressed";
        case 6: return k == "exiled";
        case 7: return k == "tyranny";
        default: return false;
    }
}
inline bool deed_matches(const World& w, std::int64_t d, std::int64_t c, std::int64_t x) {
    if (!deed_kind(d, w.key(x))) return false;
    switch (d) {
        case 1: return w.one(x, "attacker") == c;
        case 2: return w.one(x, "claimant") == c;
        case 3: return w.one(x, "betrayer") == c && w.val(x, "motive") == p511bapi::MOTIVE_TURNED;
        case 4: return w.one(x, "civilization") == c && w.val(x, "turned") == 1;
        case 6: {
            const std::int64_t v = w.val(x, "driven");
            return w.one(x, "civilization") == c && v != 0 && v != p511_check::NONE;
        }
        default: return w.one(x, "civilization") == c;
    }
}
// e -> the events citing e, ascending.
inline std::map<std::int64_t, std::vector<std::int64_t>> citers_of(const World& w) {
    std::map<std::int64_t, std::vector<std::int64_t>> out;
    for (const auto& [x, ev] : w.base.ev) {
        for (const std::int64_t e : ev.causes) out[e].push_back(x);
    }
    return out;
}
inline bool has(const std::vector<std::int64_t>& v, std::int64_t x) { return std::find(v.begin(), v.end(), x) != v.end(); }
// {117 with a deed: its deed event (the first event citing it of d's kind with c, of its year) or 0}.
inline std::map<std::int64_t, std::int64_t> deed_events(const World& w,
                                                        const std::map<std::int64_t, std::vector<std::int64_t>>& citers) {
    std::map<std::int64_t, std::int64_t> out;
    for (const std::int64_t e : w.of("artifact_corrupted")) {
        const std::int64_t d = w.val(e, "deed");
        if (d <= 0) continue;
        const std::int64_t c = w.one(e, "civilization"), y = w.year(e);
        std::int64_t found = 0;
        const auto it = citers.find(e);
        if (it != citers.end()) {
            for (const std::int64_t x : it->second) {
                if (x > e && w.year(x) == y && deed_matches(w, d, c, x)) {
                    found = x;
                    break;
                }
            }
        }
        out[e] = found;
    }
    return out;
}
inline std::map<std::int64_t, std::int64_t> deed_events(const World& w) { return deed_events(w, citers_of(w)); }

// 8 items 1 to 6, each `corrupt table 'event': row <k>: <reason>` (item by item, events ascending within each).
inline std::vector<std::string> reader_problems(const World& w) {
    std::vector<std::string> out;
    const auto de = deed_events(w);
    const auto pre = [](std::int64_t e) { return "corrupt table 'event': row " + n(e) + ": "; };
    const auto e117 = w.of("artifact_corrupted");
    const std::set<std::int64_t> k117(e117.begin(), e117.end());
    for (const std::int64_t e : e117) {
        const std::int64_t d = w.val(e, "deed");
        const auto it = de.find(e);
        if (d < 0 || d > 7 || (d != 0 && (it == de.end() || it->second == 0))) {
            out.push_back(pre(e) + "artifact_corrupted deed " + (d == p511_check::NONE ? std::string("None") : n(d)) +
                          " has no deed event");
        }
    }
    for (const std::int64_t x : w.of("tyranny")) {
        std::vector<std::int64_t> cs;
        for (const std::int64_t e : w.causes(x)) {
            if (k117.count(e) != 0U) cs.push_back(e);
        }
        bool ok = cs.size() == 1U;
        if (ok) {
            const std::int64_t e = cs[0], c = w.one(x, "civilization");
            ok = w.one(e, "civilization") == c && w.year(e) == w.year(x) && w.val(e, "deed") == 7 &&
                 w.one(e, "artifact") == w.one(x, "artifact");
            const std::int64_t tau = w.val(e, "temper"), act = w.val(x, "act");
            ok = ok && ((tau == 1 && (act == 1 || act == 2)) || (tau == 3 && (act == 3 || act == 4)));
            const std::int64_t f = w.one(x, "ruler");
            ok = ok && (f == 0 || p511a_check::ruled_at(w, c, x).first == f);
        }
        if (!ok) out.push_back(pre(x) + "tyranny does not follow its corruption");
    }
    for (const std::int64_t x : w.of("alliance_betrayed")) {
        const std::int64_t m = w.val(x, "motive"), b = w.one(x, "betrayer");
        std::vector<std::int64_t> cs;
        for (const std::int64_t e : w.causes(x)) {
            if (k117.count(e) != 0U) cs.push_back(e);
        }
        bool ok = true;
        if (m == p511bapi::MOTIVE_TURNED) {
            ok = false;
            for (const std::int64_t e : cs) {
                const std::int64_t d = w.val(e, "deed");
                ok = ok || (w.one(e, "civilization") == b && w.year(e) == w.year(x) && (d == 1 || d == 3));
            }
        } else {
            for (const std::int64_t e : cs) {
                bool via = false;
                for (const std::int64_t y : w.causes(x)) via = via || (w.key(y) == "war_declared" && has(w.causes(y), e));
                ok = ok && via;
            }
        }
        if (!ok) out.push_back(pre(x) + "alliance_betrayed motive " + n(m) + " and its corruption disagree");
    }
    for (const std::int64_t x : w.of("exiled")) {
        const std::int64_t v = w.val(x, "driven"), f = w.one(x, "figure"), c = w.one(x, "civilization");
        bool ok = false;
        if (v == 3 || v == 4) {
            const auto fr = w.base.figure.find(f);
            ok = fr != w.base.figure.end() && I(*fr->second, 3) == v;
            bool cites = false;
            for (const std::int64_t y : w.causes(x)) {
                cites = cites || (k117.count(y) != 0U && w.one(y, "civilization") == c && w.val(y, "deed") == 6);
            }
            ok = ok && cites;
        } else if (v == 0) {
            for (const std::int64_t y : w.causes(x)) ok = ok || w.key(y) == "succession_disputed";
        }
        if (!ok) out.push_back(pre(x) + "exiled driven " + n(v) + " and its causes disagree");
    }
    for (const std::int64_t x : w.of("people_expelled")) {
        const std::int64_t v = w.val(x, "turned");
        bool ok = v == 0;
        if (v == 1) {
            const std::int64_t c = w.one(x, "civilization");
            for (const std::int64_t y : w.causes(x)) {
                ok = ok || (k117.count(y) != 0U && w.one(y, "civilization") == c && w.val(y, "deed") == 4);
            }
        }
        if (!ok) out.push_back(pre(x) + "people_expelled turned and its causes disagree");
    }
    const auto e119 = w.of("artifact_cast_out");
    const std::set<std::int64_t> k119(e119.begin(), e119.end());
    for (const std::int64_t x : w.of("figure_died")) {
        bool bad = false;
        for (const std::int64_t y : w.causes(x)) bad = bad || k119.count(y) != 0U;
        if (bad) out.push_back(pre(x) + "figure_died cites a casting out");
    }
    return out;
}

// 11 items 1, 3, 4, 5 and 7's death causes on rows (with 8's checks); 2 and 6 are the reference's replay, 7's text the
// report tests' (report_problems), 8 the P5-11 and P5-11a checks (run by the callers).
inline std::vector<std::string> violations(const World& w, const Tuning& t) {
    std::vector<std::string> out = reader_problems(w);
    const auto citers = citers_of(w);
    const auto de = deed_events(w, citers);
    const auto cited_by = [&](std::int64_t e) {
        const auto it = citers.find(e);
        return it == citers.end() ? std::vector<std::int64_t>{} : it->second;
    };
    for (const std::int64_t e : w.of("artifact_corrupted")) {
        const std::int64_t tau = w.val(e, "temper"), d = std::max<std::int64_t>(0, w.val(e, "deed"));
        const bool on = p511b_f::deeds_on(t.of(tau));
        if (on && d == 0) out.push_back("1: e" + n(e) + " of temper " + n(tau) + " has no deed with deeds on");
        if (!on && d != 0) out.push_back("1: e" + n(e) + " of temper " + n(tau) + " has deed " + n(d) + " with deeds off");
        const auto it = de.find(e);
        if (d != 0 && it != de.end() && it->second != 0) {
            std::int64_t first = 0;
            for (const std::int64_t y : cited_by(e)) {
                if (deed_kind(d, w.key(y))) {
                    first = y;
                    break;
                }
            }
            if (first != it->second) {
                out.push_back("1: e" + n(e) + "'s deed event e" + n(it->second) + " is not the first of its kind citing it");
            }
        }
    }
    // 3: a deed war in a T3 step, answered in its own pass (reading T11b-12)
    std::vector<std::int64_t> stops;
    for (const char* k : {"artifact_corrupted", "bearer_corrupted", "artifact_cast_out", "tyranny"}) {
        for (const std::int64_t e : w.of(k)) stops.push_back(e);
    }
    std::sort(stops.begin(), stops.end());
    for (const auto& [e, x] : de) {
        if (w.val(e, "deed") != 1 || x == 0) continue;
        if (w.base.quiet(x)) out.push_back("3: deed war e" + n(x) + " declared in a quiet step");
        const std::int64_t y = w.year(x);
        const auto nx = std::upper_bound(stops.begin(), stops.end(), x);
        std::map<std::string, std::int64_t> cnt;
        for (const std::int64_t z : cited_by(x)) {
            const std::string k = w.key(z);
            if (k != "alliance_betrayed" && k != "trade_broken" && k != "ally_joined_war" && k != "ally_refused" &&
                k != "general_appointed") {
                continue;
            }
            if (k == "general_appointed" && w.year(z) != y) continue;
            if (k == "general_appointed") {   // lead ruling (P6-02 tests round three): a champion raised later takes
                bool champion = false;        // command of the open war (P5-08), not an answer to the declaration
                for (const std::int64_t c : w.causes(z)) champion = champion || w.key(c) == "divine_champion";
                if (champion) continue;
            }
            cnt[k] += 1;
            if (w.year(z) != y || (nx != stops.end() && z > *nx)) {
                out.push_back("3: e" + n(z) + " (" + k + ") answers deed war e" + n(x) + " outside its pass");
            }
        }
        for (const char* k : {"alliance_betrayed", "trade_broken"}) {
            if (cnt[k] > 1) out.push_back("3: deed war e" + n(x) + " has " + n(cnt[k]) + " events " + k);
        }
    }
    // 4: one realm's expulsions at least expel_gap_years apart; a deed's people of standing 0 or 1; a deed's
    // suppression of a cult not of an evil god and not the realm's faith
    if (t.expel_gap > 0) {
        std::map<std::int64_t, std::vector<std::int64_t>> years;
        for (const std::int64_t x : w.of("people_expelled")) years[w.one(x, "civilization")].push_back(w.year(x));
        for (auto& [c, ys] : years) {
            std::sort(ys.begin(), ys.end());
            for (std::size_t i = 1; i < ys.size(); ++i) {
                if (ys[i] - ys[i - 1U] < t.expel_gap) {
                    out.push_back("4: c" + n(c) + " expels in " + n(ys[i - 1U]) + " and " + n(ys[i]));
                }
            }
        }
    }
    for (const std::int64_t x : w.of("people_expelled")) {
        const std::int64_t st = w.val(x, "standing");
        if (w.val(x, "turned") == 1 && st != 0 && st != 1) {
            out.push_back("4: e" + n(x) + " expels a people of standing " + n(st));
        }
    }
    for (const auto& [e, x] : de) {
        if (x == 0) continue;
        const std::int64_t d = w.val(e, "deed");
        if (d == 5) {
            const std::int64_t k = w.one(x, "faction"), c = w.one(x, "civilization");
            if (p511a_check::god_camp(w, w.one(x, "god")) == 2) {
                out.push_back("4: deed suppression e" + n(x) + " of an evil god's cult");
            }
            for (const Row& q : w.base.rows("relation")) {
                if (S(q, 4) == "faith_of" && I(q, 1) == k && I(q, 3) == c && I(q, 7) < x && (I(q, 8) == 0 || I(q, 8) > x)) {
                    out.push_back("4: deed suppression e" + n(x) + " of c" + n(c) + "'s own faith");
                }
            }
        }
        if (d == 6) {   // 5: the served row closes with the exile; a later death is in exile; status 2 or 3 at E
            const std::int64_t f = w.one(x, "figure");
            for (const Row& q : w.base.rows("relation")) {
                if (S(q, 4) == "served" && I(q, 1) == f && I(q, 7) < x && (I(q, 8) == 0 || I(q, 8) > x)) {
                    out.push_back("5: f" + n(f) + "'s served row is open after its exile e" + n(x));
                }
            }
            for (const std::int64_t z : w.of("figure_died")) {
                if (w.one(z, "figure") == f && z > x && w.val(z, "how") != 2) {
                    out.push_back("5: exiled f" + n(f) + " dies with how " + n(w.val(z, "how")));
                }
            }
            const auto fr = w.base.figure.find(f);
            if (fr != w.base.figure.end() && I(*fr->second, 14) != 2 && I(*fr->second, 14) != 3) {
                out.push_back("5: exiled f" + n(f) + " has status " + n(I(*fr->second, 14)) + " at E");
            }
        }
    }
    return out;
}

// 10.5, in this order.
inline std::vector<std::pair<std::string, std::int64_t>> stats(const World& w) {
    const auto citers = citers_of(w);
    const auto de = deed_events(w, citers);
    const auto e117 = w.of("artifact_corrupted"), e118 = w.of("bearer_corrupted");
    std::int64_t by[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    for (const std::int64_t e : e117) {
        const std::int64_t d = w.val(e, "deed");
        if (d >= 0 && d <= 7) by[d] += 1;
    }
    const auto other = [&](std::int64_t x) {
        const std::string k = w.key(x);
        return k != "artifact_corrupted" && k != "bearer_corrupted" && k != "artifact_cast_out";
    };
    const auto cited_by = [&](std::int64_t e) {
        const auto it = citers.find(e);
        return it == citers.end() ? std::vector<std::int64_t>{} : it->second;
    };
    std::int64_t aftermath = 0, beyond = 0, fought = 0, pursued = 0;
    for (const auto* es : {&e117, &e118}) {
        for (const std::int64_t e : *es) {
            bool any = false;
            for (const std::int64_t x : cited_by(e)) any = any || other(x);
            aftermath += any ? 1 : 0;
        }
    }
    for (const std::int64_t e : e117) {
        const auto it = de.find(e);
        const std::int64_t own = it == de.end() ? 0 : it->second;
        bool any = false;
        for (const std::int64_t x : cited_by(e)) any = any || (other(x) && x != own);
        beyond += any ? 1 : 0;
    }
    for (const auto& [e, x] : de) {
        if (x == 0) continue;
        const std::int64_t d = w.val(e, "deed");
        bool hit = false;
        for (const std::int64_t z : cited_by(x)) {
            const std::string k = w.key(z);
            if (d == 1) hit = hit || k == "battle" || k == "battle_at_pass" || k == "allied_battle" || k == "battle_led" ||
                              k == "siege";
            if (d == 2) hit = hit || (k == "war_declared" && z > x);
        }
        if (d == 1 && hit) ++fought;
        if (d == 2 && hit) ++pursued;
    }
    std::int64_t dark = 0;
    for (std::size_t d = 1; d < 8U; ++d) dark += by[d];
    std::vector<std::pair<std::string, std::int64_t>> out = {{"dark_deeds", dark}};
    for (std::size_t d = 1; d < 8U; ++d) out.emplace_back("deeds_" + p511bapi::deed_words()[d - 1U], by[d]);
    out.emplace_back("corruptions_aftermath", aftermath);
    out.emplace_back("corruptions_beyond_deed", beyond);
    out.emplace_back("deed_wars_fought", fought);
    out.emplace_back("deed_claims_pursued", pursued);
    return out;
}
inline std::int64_t stat(const World& w, const std::string& key) {
    for (const auto& [k, v] : p511b_check::stats(w)) {
        if (k == key) return v;
    }
    FAIL("no P5-11b stat " << key);
    return 0;
}

// 11 item 7 (5.4) on a report's [chronicle] lines: P5-11a's rule (no epithet before the earning event) and, in
// addition, no sentence of an event 117 or 118 shows the epithet that event earns. Counts the lines in *checked.
inline std::vector<std::string> report_problems(const World& w, const std::vector<std::string>& lines,
                                                std::size_t* checked) {
    std::vector<std::string> out = p511a_check::report_problems(w, lines, checked);
    const auto ep = p511a_check::epithet_events(w);
    std::map<std::int64_t, std::int64_t> earner;   // the event 117 or 118 -> the figure whose epithet it earns
    for (const auto& [f, e] : ep) {
        const std::string k = w.key(e);
        if (k == "artifact_corrupted" || k == "bearer_corrupted") earner[e] = f;
    }
    bool in = false;
    for (const std::string& l : lines) {
        if (!l.empty() && l[0] == '[') {
            in = l == "[chronicle]";
            continue;
        }
        if (!in || l.empty() || l[0] < '0' || l[0] > '9') continue;
        const std::size_t colon = l.find(": "), sp = l.find(' ');
        if (colon == std::string::npos || sp == std::string::npos || l.compare(sp + 1U, 1, "e") != 0) continue;
        std::size_t j = sp + 2U;
        while (j < l.size() && l[j] >= '0' && l[j] <= '9') ++j;
        if (j == sp + 2U) continue;
        const std::int64_t e = std::stoll(l.substr(sp + 2U, j - sp - 2U));
        const auto it = earner.find(e);
        if (it == earner.end()) continue;
        const Row& r = *w.base.figure.at(it->second);
        const std::string full = p511a_f::display_name(S(r, 1), I(r, 16), S(r, 2));
        if (l.find(full, colon) != std::string::npos) {
            out.push_back("7: e" + n(e) + " shows the epithet of f" + n(it->second) + " it earns");
        }
    }
    return out;
}

}  // namespace p511b_check
