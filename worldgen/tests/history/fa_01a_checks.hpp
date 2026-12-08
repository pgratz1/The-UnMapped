#pragma once

// FA-01a (docs/specs/fa-01a-vassalage-followups.md r1) checks, written from the spec:
//   - fa01a_f: the arithmetic of 1.1 to 1.4 and 4.1's walk, ported from the reference
//     (worldgen/tests/reference/fa_01_vassalage_reference.py), and the formula vectors of
//     worldgen/tests/golden/fa-01a-vassalage.txt (the same lines);
//   - fa01a_check: on the rows of a world file, the reader checks V9 (amended) and V14 of 5, the invariants 6.1 to 6.6
//     that rows show (with the readings T-1 to T-9 of docs/reviews/fa-01a-tests-notes.md), 4.1's pinned events P, the
//     stats of 4.5, 4.3's lost rebellions, and the event ids of a summary's chronicle.

#include <algorithm>
#include <cstdint>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "fa_01_checks.hpp"
#include "fa_01a_api.hpp"

namespace fa01a_f {

using fa01api::Tuning;

inline bool abandoned(std::int64_t ab_war, bool war_open, std::int64_t Y, std::int64_t ab_until) {   // 1.1
    return ab_war != 0 && (war_open || Y <= ab_until);
}
struct RebelF {
    fa01_f::RebelF f;
    std::int64_t defy = 1000;
};
inline RebelF rebel_factors(const Tuning& t, std::int64_t Y, std::int64_t fV, std::int64_t fO, std::int64_t ow,
                            std::int64_t d, bool ab, std::int64_t tauV, std::int64_t tauO, std::int64_t refusals) {   // 1.2
    RebelF r;
    r.f = fa01_f::rebel_factors(t, Y, fV, fO, ow, d, 0, tauV, tauO);
    r.f.aband = ab ? t["rebel_abandoned_permille"] : 1000;
    r.defy = 1000 + t["rebel_defiant_permille"] * std::min<std::int64_t>(3, refusals);
    return r;
}
inline std::int64_t rebel_p(const Tuning& t, std::int64_t I, const RebelF& r) {   // 1.2: f_defy after f_aband
    return fa01_f::chain(t["rebel_permille"] * I / 1000,
                         {r.f.str, r.f.busy, r.f.hate, r.f.aband, r.defy, r.f.temper, r.f.otemper},
                         t["rebel_max_permille"]);
}
inline std::int64_t rebel_motive(std::int64_t corrupt_event, bool ab, const RebelF& r, std::int64_t hatred_event,
                                 std::int64_t refusals) {   // 1.2
    if (corrupt_event != 0) return 5;
    if (ab) return 6;
    std::vector<std::pair<std::int64_t, std::int64_t>> c = {{1, r.f.busy}, {2, r.f.str}};
    if (hatred_event != 0) c.emplace_back(3, r.f.hate);
    c.emplace_back(4, r.f.temper);
    if (refusals >= 1) c.emplace_back(7, r.defy);
    std::int64_t best = 0, bv = 1000;
    for (const auto& [k, v] : c) {
        if (v > bv) {
            best = k;
            bv = v;
        }
    }
    return best;
}
inline std::int64_t refusal_motive(const std::vector<std::int64_t>& fs, std::int64_t Y, std::int64_t since,
                                   std::int64_t resent_years) {   // 1.4
    const std::int64_t m = fa01_f::refusal_motive(fs);
    return m == 4 && Y - since < resent_years ? 5 : m;
}
inline std::int64_t release_reason(std::int64_t last_service, std::int64_t last_service_year, std::int64_t Y,
                                   std::int64_t reason_years, const std::vector<std::int64_t>& open_wars) {   // 1.3
    if (last_service != 0 && last_service_year >= Y - reason_years) return last_service;
    return open_wars.empty() ? 0 : *std::max_element(open_wars.begin(), open_wars.end());
}
struct PinBond {
    std::int64_t s, length, id121;
    std::vector<std::int64_t> story;
};
inline std::vector<std::int64_t> pin_walk(std::vector<PinBond> bonds, std::int64_t cap = fa01aapi::SUMMARY_VASSAL_PINNED) {   // 4.1
    std::stable_sort(bonds.begin(), bonds.end(), [](const PinBond& a, const PinBond& b) {
        if (a.s != b.s) return a.s > b.s;
        if (a.length != b.length) return a.length > b.length;
        return a.id121 < b.id121;
    });
    std::vector<std::int64_t> P;
    for (const PinBond& b : bonds) {
        if (static_cast<std::int64_t>(P.size() + b.story.size()) <= cap) P.insert(P.end(), b.story.begin(), b.story.end());
    }
    std::sort(P.begin(), P.end());
    return P;
}

// The reference's vectors_035(), the same lines.
inline std::map<std::string, std::vector<std::string>> vectors() {
    using fa01_f::N;
    Tuning t = fa01aapi::starts();
    t.set("rebel_defiant_permille", 300).set("call_resent_years", 100).set("release_reason_years", 100);
    std::map<std::string, std::vector<std::string>> v;
    for (const std::int64_t aw : {0, 7}) {
        for (const std::int64_t op : {0, 1}) {
            for (const std::int64_t Y : {100, 150, 151}) {
                for (const std::int64_t au : {0, 150}) {
                    v["abandoned"].push_back(N(aw) + " " + N(op) + " " + N(Y) + " " + N(au) + " -> " +
                                             N(abandoned(aw, op != 0, Y, au) ? 1 : 0));
                }
            }
        }
    }
    for (const std::int64_t fV : {300, 2000}) {
        for (const std::int64_t ow : {0, 2}) {
            for (const std::int64_t d : {-1500, 0}) {
                for (const std::int64_t ab : {0, 1}) {
                    for (const std::int64_t tv : {-1, 1, 2}) {
                        for (const std::int64_t rf : {0, 1, 3, 5}) {
                            for (const std::int64_t h : {0, 9}) {
                                const RebelF f = rebel_factors(t, 1000, fV, 1000, ow, d, ab != 0, tv, 3, rf);
                                v["rebel_035"].push_back(N(fV) + " " + N(ow) + " " + N(d) + " " + N(ab) + " " + N(tv) +
                                                         " " + N(rf) + " " + N(h) + " -> " + N(f.defy) + " " +
                                                         N(rebel_p(t, 1000, f)) + " " +
                                                         N(rebel_motive(0, ab != 0, f, h, rf)) + " " +
                                                         N(rebel_motive(5, ab != 0, f, h, rf)));
                            }
                        }
                    }
                }
            }
        }
    }
    for (const std::int64_t side : {0, 1}) {
        for (const std::int64_t le : {-1, 960}) {
            for (const std::int64_t ow : {0, 1}) {
                for (const std::int64_t tau : {-1, 2}) {
                    for (const std::int64_t d : {-800, 300}) {
                        for (const std::int64_t age : {0, 99, 100, 500}) {
                            const std::int64_t m =
                                refusal_motive(fa01_f::call_factors(t, 1000, le, ow, tau, d), 1000, 1000 - age, 100);
                            v["refusal_035"].push_back(N(side) + " " + N(le) + " " + N(ow) + " " + N(tau) + " " + N(d) +
                                                       " " + N(age) + " -> " + N(m) + " " + N(fa01_f::counted(m)));
                        }
                    }
                }
            }
        }
    }
    const std::vector<std::vector<std::int64_t>> wss = {{}, {12}, {12, 30}};
    for (const std::int64_t ls : {0, 40}) {
        for (const std::int64_t ly : {850, 900}) {
            for (const std::int64_t ry : {0, 100, 150}) {
                for (const auto& ws : wss) {
                    v["release_reason"].push_back(N(ls) + " " + N(ly) + " 1000 " + N(ry) + " " +
                                                  N(static_cast<std::int64_t>(ws.size())) + " -> " +
                                                  N(release_reason(ls, ly, 1000, ry, ws)));
                }
            }
        }
    }
    const std::vector<PinBond> bonds = {{3, 500, 10, {10, 20, 30}}, {3, 400, 5, {5, 25, 26, 27}}, {2, 900, 40, {40, 41}},
                                        {1, 50, 60, {60}},          {0, 999, 70, {70, 71}},        {3, 500, 8, {8, 9}}};
    for (std::size_t n = 0; n <= bonds.size(); ++n) {
        std::string s = N(static_cast<std::int64_t>(n)) + " -> ";
        const auto P = pin_walk(std::vector<PinBond>(bonds.begin(), bonds.begin() + static_cast<std::ptrdiff_t>(n)));
        for (std::size_t i = 0; i < P.size(); ++i) s += (i != 0U ? " " : "") + N(P[i]);
        v["pin_walk"].push_back(s);
    }
    return v;
}

}  // namespace fa01a_f

namespace fa01a_check {

using fa01_check::I;
using fa01_check::null_at;
using fa01_check::Row;
using fa01_check::S;
using fa01_check::World;
inline std::string n(std::int64_t v) { return std::to_string(v); }

inline std::vector<const Row*> war_rows(const World& w) {
    std::vector<const Row*> out;
    for (const Row& r : w.base.rows("relation")) {
        if (S(r, 4) == "war") out.push_back(&r);
    }
    return out;
}
inline const Row* principal_row(const World& w, std::int64_t d) {
    for (const Row* r : war_rows(w)) {
        if (I(*r, 7) == d) return r;
    }
    return nullptr;
}
inline const Row* row_closed_by(const World& w, std::int64_t v, std::int64_t o, std::int64_t e) {
    for (const Row* r : w.vassal) {
        if (I(*r, 1) == v && I(*r, 3) == o && !fa01_check::open(*r) && I(*r, 8) == e) return r;
    }
    return nullptr;
}
// The vassal row (v, o) whose bond includes event x (since_event <= x, open or until_event >= x).
inline const Row* bond_holding(const World& w, std::int64_t v, std::int64_t o, std::int64_t x) {
    for (const Row* r : w.vassal) {
        if (I(*r, 1) == v && I(*r, 3) == o && I(*r, 7) <= x && (fa01_check::open(*r) || I(*r, 8) >= x)) return r;
    }
    return nullptr;
}
inline std::int64_t joined_war_of(const World& w, std::int64_t j) {
    for (const std::int64_t c : w.causes(j)) {
        if (w.key(c) == "war_declared") return c;
    }
    return 0;
}
// Reading T-8: the wars in which c fights at event x, from the war rows in force at x.
inline std::vector<std::int64_t> open_war_events_at(const World& w, std::int64_t c, std::int64_t x) {
    std::set<std::int64_t> out;
    for (const Row* r : war_rows(w)) {
        if ((I(*r, 1) != c && I(*r, 3) != c) || !fa01_check::in_force_at_event(*r, x)) continue;
        const std::int64_t s = I(*r, 7);
        const std::string k = w.key(s);
        if (k == "war_declared") {
            if (w.one(s, "attacker") == c || w.one(s, "defender") == c) out.insert(s);
            continue;
        }
        const std::int64_t z = k == "vassal_joined_war" ? w.one(s, "vassal") : k == "overlord_defended" ? w.one(s, "overlord") : 0;
        if (z == c || k == "ally_joined_war") {
            const std::int64_t d = joined_war_of(w, s);
            if (d != 0) out.insert(d);
        }
    }
    return {out.begin(), out.end()};
}
inline std::int64_t rebellion_war(const World& w, std::int64_t e) {
    for (const std::int64_t d : w.of("war_declared")) {
        if (fa01_check::rebellion_of_war(w, d) == e) return d;
    }
    return 0;
}
// FA-01 integration ruling L-V12, as the reference's rebellion_outcome: "won", "truce", "lost", "open" or "".
inline std::string rebellion_outcome(const World& w, std::int64_t e) {
    const std::int64_t d = rebellion_war(w, e);
    const std::int64_t v = w.one(e, "rebel"), o = w.one(e, "overlord");
    for (const Row* r : war_rows(w)) {
        if (I(*r, 7) != d || I(*r, 1) != v || I(*r, 3) != o) continue;
        if (null_at(*r, 6)) return "open";
        const std::int64_t u = I(*r, 8);
        const std::string k = w.key(u);
        if (k == "peace" || k == "war_won") return w.one(u, "winner") == v ? "won" : "lost";
        if (k == "truce") return "truce";
        if (k == "civ_conquered" || k == "civ_ended") {
            if (w.one(u, "civilization") != o) return "lost";
            return k == "civ_conquered" && w.one(u, "conqueror") == v ? "won" : "";
        }
        return "lost";
    }
    return "lost";
}
inline std::int64_t last_lost_end(const World& w, const Row& r, std::int64_t x) {   // 1.7's reset
    const std::int64_t v = I(r, 1), o = I(r, 3);
    std::int64_t last = I(r, 7);
    for (const std::int64_t e : w.of("vassal_rebelled")) {
        if (w.one(e, "rebel") != v || w.one(e, "overlord") != o || !(I(r, 7) < e && e < x)) continue;
        const std::int64_t d = rebellion_war(w, e);
        const std::int64_t end = d != 0 ? fa01_check::war_ending(w, d) : 0;
        if (end != 0 && end < x && fa01_check::ending_winner(w, end) == o) last = std::max(last, end);
    }
    return last;
}

// 5: V9 (amended) for `how` 5 and V14, in event id order, every message in full.
inline bool v14_ok(const World& w, std::int64_t e) {
    const std::int64_t m = w.val(e, "motive"), v = w.one(e, "rebel"), o = w.one(e, "overlord");
    const auto cs = w.causes(e);
    if (m == 3) {
        for (const std::int64_t c : cs) {
            if (w.key(c) == "disposition_turned") return true;
        }
        return false;
    }
    if (m == 6) {
        for (const std::int64_t c : cs) {
            if (w.key(c) != "war_declared" || w.one(c, "defender") != v || w.one(c, "attacker") == o) continue;
            bool between = false;
            for (const std::int64_t x : w.of("overlord_defended")) {
                between = between || (c < x && x < e && w.one(x, "overlord") == o && w.one(x, "vassal") == v);
            }
            if (!between) return true;
        }
        return false;
    }
    if (m == 7) {
        for (const std::int64_t c : cs) {
            if (w.key(c) == "vassal_refused" && w.val(c, "counted") == 1 && w.one(c, "vassal") == v &&
                w.one(c, "overlord") == o) {
                return true;
            }
        }
        return false;
    }
    return true;
}
inline std::vector<std::string> reader_problems(const World& w) {
    std::vector<std::string> out;
    for (const auto& [e, ev] : w.base.ev) {
        (void)ev;
        const std::string k = w.key(e);
        const std::string pre = "corrupt table 'event': row " + n(e) + ": ";
        if (k == "vassal_freed" && w.val(e, "how") == 5) {
            const std::int64_t v = w.one(e, "vassal"), o = w.one(e, "overlord");
            const Row* r = row_closed_by(w, v, o, e);
            if (r == nullptr) r = fa01_check::bond_in_year(w, v, o, w.year(e));
            const auto cs = w.causes(e);
            std::vector<std::int64_t> others;
            for (const std::int64_t c : cs) {
                if (r == nullptr || c != I(*r, 7)) others.push_back(c);
            }
            bool ok = r != nullptr && w.cites(e, I(*r, 7)) && others.size() == 1U;
            if (ok) {
                const std::int64_t x = others[0];
                const std::string kx = w.key(x);
                ok = (kx == "vassal_joined_war" && w.one(x, "vassal") == v && w.one(x, "overlord") == o) ||
                     (kx == "war_declared" && (w.one(x, "attacker") == o || w.one(x, "defender") == o));
            }
            if (!ok) out.push_back(pre + "vassal_freed how 5 and its cause disagree");
        }
        if (k == "vassal_rebelled" && !v14_ok(w, e)) {
            out.push_back(pre + "vassal_rebelled motive " + n(w.val(e, "motive")) + " and its cause disagree");
        }
    }
    return out;
}

// 4.1 step 1 (reading T-4): S(b) of a vassal row, ascending.
inline std::vector<std::int64_t> story(const World& w, const Row& r) {
    const std::int64_t v = I(r, 1), o = I(r, 3), E = w.base.end_year;
    const std::int64_t hi = fa01_check::until_or(r, E);
    std::set<std::int64_t> out = {I(r, 7)};
    for (const std::int64_t e : w.of("vassal_rebelled")) {
        if (w.one(e, "rebel") == v && w.one(e, "overlord") == o && I(r, 5) <= w.year(e) && w.year(e) <= hi) out.insert(e);
    }
    if (!fa01_check::open(r)) {
        std::int64_t z = I(r, 8);
        if (w.key(z) != "vassal_freed" && w.key(z) != "vassal_absorbed") {
            std::int64_t f = 0;
            for (const std::int64_t x : w.of("vassal_freed")) {
                if (f == 0 && w.cites(x, z) && w.one(x, "vassal") == v && w.one(x, "overlord") == o) f = x;
            }
            z = f;
        }
        const std::int64_t how = z != 0 && w.key(z) == "vassal_freed" ? w.val(z, "how") : -1;
        if (z != 0 && (w.key(z) == "vassal_absorbed" || how == 0 || how == 1 || how == 2 || how == 5)) out.insert(z);
    }
    return {out.begin(), out.end()};
}
// 4.1: the pinned vassal events P, ascending.
inline std::vector<std::int64_t> pinned(const World& w) {
    std::vector<fa01a_f::PinBond> bonds;
    const std::int64_t E = w.base.end_year;
    for (const Row* r : w.vassal) {
        fa01a_f::PinBond b;
        b.story = story(w, *r);
        bool reb = false, s2 = false;
        for (const std::int64_t x : b.story) {
            reb = reb || w.key(x) == "vassal_rebelled" || w.key(x) == "vassal_absorbed";
            s2 = s2 || (w.key(x) == "vassal_freed" && (w.val(x, "how") == 2 || w.val(x, "how") == 5));
        }
        b.s = reb ? 3 : s2 ? 2 : fa01_check::open(*r) ? 1 : 0;
        b.length = fa01_check::until_or(*r, E) - I(*r, 5);
        b.id121 = I(*r, 7);
        bonds.push_back(b);
    }
    return fa01a_f::pin_walk(bonds);
}

struct Tuning {
    std::int64_t abandoned_years = 0, release_reason_years = 0, call_resent_years = 0;
};
inline Tuning tuning_of(const worldgen::data::ContentSet& c) {
    return {fa01aapi::tuning(c, "abandoned_years", 0), fa01aapi::tuning(c, "release_reason_years", 0),
            fa01aapi::tuning(c, "call_resent_years", 0)};
}

// 6.1 to 6.4, 6.5 on rows (T-8, the refusals' bond age, motive 7's last refusal, motive 3's hatred), 6.6 (|P|).
inline std::vector<std::string> violations(const World& w, const Tuning& t) {
    std::vector<std::string> out;
    const auto defended = w.of("overlord_defended");
    for (const std::int64_t e : w.of("vassal_rebelled")) {
        const std::int64_t v = w.one(e, "rebel"), o = w.one(e, "overlord"), y = w.year(e), m = w.val(e, "motive");
        std::vector<std::int64_t> pair128;
        for (const std::int64_t x : defended) {
            if (w.one(x, "overlord") == o && w.one(x, "vassal") == v) pair128.push_back(x);
        }
        for (const std::int64_t x : pair128) {   // 6.1 (reading T-1)
            if (x < e && w.year(x) == y) out.push_back("6.1: e" + n(e) + " in the year of a 128 of the pair");
            const Row* jr = principal_row(w, x);   // the joined row opened by the 128 (since_event x)
            const std::int64_t d = joined_war_of(w, x);
            const Row* pr = d != 0 ? principal_row(w, d) : nullptr;
            if (x < e && jr != nullptr && pr != nullptr && fa01_check::in_force_at_event(*jr, e) &&
                fa01_check::in_force_at_event(*pr, e)) {
                out.push_back("6.1: e" + n(e) + " while c" + n(o) + " fights for c" + n(v) + " (e" + n(x) + ")");
            }
        }
        if (m == 6) {   // 6.2 (reading T-2)
            std::vector<std::int64_t> ws;
            for (const std::int64_t c : w.causes(e)) {
                if (w.key(c) == "war_declared") ws.push_back(c);
            }
            if (ws.size() != 1U) {
                out.push_back("6.2: e" + n(e) + " motive 6 cites " + n(static_cast<std::int64_t>(ws.size())) + " wars");
            } else {
                const Row* pr = principal_row(w, ws[0]);
                const bool opened = pr != nullptr && fa01_check::in_force_at_event(*pr, e);
                if (!(opened || w.year(ws[0]) >= y - t.abandoned_years)) {
                    out.push_back("6.2: e" + n(e) + "'s war e" + n(ws[0]) + " neither open nor within " +
                                  n(t.abandoned_years) + " years");
                }
                for (const std::int64_t x : pair128) {
                    if (ws[0] < x && x < e) out.push_back("6.2: e" + n(e) + ": a 128 of the pair after its war e" + n(ws[0]));
                }
            }
        }
        if (m == 1) {   // 6.5 (reading T-8)
            const auto ws = open_war_events_at(w, o, e);
            std::vector<std::int64_t> cited;
            for (const std::int64_t c : w.causes(e)) {
                if (w.key(c) == "war_declared") cited.push_back(c);
            }
            if (ws.empty() || cited != std::vector<std::int64_t>{ws.back()}) {
                out.push_back("6.5: e" + n(e) + " motive 1 does not cite the largest open war of c" + n(o));
            }
        }
        if (m == 7) {
            const Row* r = bond_holding(w, v, o, e);
            std::int64_t last = 0;
            if (r != nullptr) {
                const std::int64_t lo = last_lost_end(w, *r, e);
                for (const std::int64_t x : w.of("vassal_refused")) {
                    if (w.one(x, "vassal") == v && w.one(x, "overlord") == o && w.val(x, "counted") == 1 && lo < x && x < e) {
                        last = x;
                    }
                }
            }
            if (last == 0 || !w.cites(e, last)) out.push_back("6.5: e" + n(e) + " motive 7 does not cite the bond's last refusal");
        }
        if (m == 3) {
            bool h = false;
            for (const std::int64_t c : w.causes(e)) h = h || w.key(c) == "disposition_turned";
            if (!h) out.push_back("6.5: e" + n(e) + " motive 3 without a recorded hatred");
        }
    }
    for (const std::int64_t x : w.of("vassal_refused")) {   // 6.5: motives 4 and 5 by the bond's age
        const std::int64_t m = w.val(x, "motive");
        const Row* r = bond_holding(w, w.one(x, "vassal"), w.one(x, "overlord"), x);
        if (r == nullptr || (m != 4 && m != 5)) continue;
        const bool young = w.year(x) - I(*r, 5) < t.call_resent_years;
        if ((m == 5) != young) {
            out.push_back("6.5: refusal e" + n(x) + " motive " + n(m) + " at bond age " + n(w.year(x) - I(*r, 5)));
        }
    }
    for (const std::int64_t z : w.of("vassal_freed")) {   // 6.3 (reading T-7) and 6.4
        if (w.val(z, "how") != 5) continue;
        const std::int64_t v = w.one(z, "vassal"), o = w.one(z, "overlord"), y = w.year(z);
        const Row* r = row_closed_by(w, v, o, z);
        if (r == nullptr) {
            out.push_back("6.3: e" + n(z) + " closes no bond");
            continue;
        }
        std::int64_t svc = 0;
        for (const std::int64_t j : w.of("vassal_joined_war")) {
            if (w.one(j, "vassal") == v && w.one(j, "overlord") == o && I(*r, 7) < j && j < z) svc = j;
        }
        std::vector<std::int64_t> wars;
        for (const std::int64_t d : w.of("war_declared")) {
            const Row* pr = principal_row(w, d);
            if (d < z && (w.one(d, "attacker") == o || w.one(d, "defender") == o) && pr != nullptr &&
                fa01_check::in_force_at_event(*pr, z)) {
                wars.push_back(d);
            }
        }
        const std::int64_t want = fa01a_f::release_reason(svc, svc != 0 ? w.year(svc) : 0, y, t.release_reason_years, wars);
        if (want == 0 || !w.cites(z, want)) out.push_back("6.3: release e" + n(z) + ": reason e" + n(want) + " not cited");
        for (const std::int64_t x : w.of("vassal_tribute")) {
            if (w.one(x, "payer") == v && w.one(x, "payee") == o && w.year(x) == y && x > z) {
                out.push_back("6.4: tribute e" + n(x) + " after release e" + n(z) + " in " + n(y));
            }
        }
    }
    const auto P = pinned(w);
    if (static_cast<std::int64_t>(P.size()) > fa01aapi::SUMMARY_VASSAL_PINNED || (!w.vassal.empty() && P.empty())) {
        out.push_back("6.6: |P| = " + n(static_cast<std::int64_t>(P.size())));
    }
    return out;
}

// 4.5: the three stats, as the report prints them.
inline std::vector<std::pair<std::string, std::string>> stats(const World& w) {
    std::vector<std::int64_t> rm(static_cast<std::size_t>(fa01aapi::REBEL_MOTIVE_MAX + 1), 0);
    std::vector<std::int64_t> fm(static_cast<std::size_t>(fa01aapi::REFUSAL_MOTIVE_MAX + 1), 0);
    for (const std::int64_t e : w.of("vassal_rebelled")) {
        const std::int64_t m = w.val(e, "motive");
        if (m >= 0 && m < static_cast<std::int64_t>(rm.size())) ++rm[static_cast<std::size_t>(m)];
    }
    for (const std::int64_t e : w.of("vassal_refused")) {
        const std::int64_t m = w.val(e, "motive");
        if (m >= 0 && m < static_cast<std::int64_t>(fm.size())) ++fm[static_cast<std::size_t>(m)];
    }
    const auto join = [](const std::vector<std::int64_t>& v) {
        std::string s;
        for (std::size_t i = 0; i < v.size(); ++i) s += (i != 0U ? "/" : "") + std::to_string(v[i]);
        return s;
    };
    return {{"rebellion_motives", join(rm)},
            {"refusal_motives", join(fm)},
            {"vassal_summary_pinned", std::to_string(pinned(w).size())}};
}

// The event ids of a report's [chronicle] block (event lines and group lines).
inline std::set<std::int64_t> chronicle_ids(const std::vector<std::string>& lines) {
    std::set<std::int64_t> out;
    static const std::regex head("^\\d+(?:-\\d+)? ((?:e\\d+, )*e\\d+) ");
    static const std::regex id("e(\\d+)");
    bool in = false;
    for (const std::string& l : lines) {
        if (!l.empty() && l[0] == '[') {
            in = l == "[chronicle]";
            continue;
        }
        std::smatch m;
        if (!in || !std::regex_search(l, m, head)) continue;
        const std::string ids = m[1].str();
        for (auto it = std::sregex_iterator(ids.begin(), ids.end(), id); it != std::sregex_iterator(); ++it) {
            out.insert(std::stoll((*it)[1].str()));
        }
    }
    return out;
}

}  // namespace fa01a_check
