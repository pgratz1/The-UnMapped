#pragma once
// Spec P5-11a (docs/specs/p5-11a-artifact-followups.md r1): the formulas of 5.2, 6.1, 6.3, 8.3 and 12.1 (p511a_f,
// hand-checkable) and the reader checks of 11, the invariants of 13 and the statistics of 8.7 checked from the rows of a
// world file (p511a_check), ported from the independent reference (worldgen/tests/reference/
// p5_11a_followups_reference.py: reader_problems, violations, stats_of_tables, epithet_events). Written from the spec
// alone; the only library names are the generic row reader (through p511_check::World) and the content set, so this
// header compiles on 0.31.0.
//
// What rows cannot show is left out and named at each check (13 item 3's replay of stream 130; the place's height
// cell; a quiet step's period years): the reference checks those inside its replay (golden p5-11a-followups.txt).
#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "p5_11_checks.hpp"
#include "p5_11a_api.hpp"

namespace p511a_f {

// 5.2's tuning, as the formulas read it (the temper bonus by temper code 0 steady, 1 warlike, 2 peaceable,
// 3 grasping, 4 just).
struct Cast {
    std::int64_t ruler = 0, general = 0, hero = 0;
    std::int64_t temper[5] = {0, 0, 0, 0, 0};
    std::int64_t reign = 0, reign_long = 0, skill = 0, skill_min = 0, slayer = 0, max = 0;
};
inline std::int64_t clamp(std::int64_t v, std::int64_t lo, std::int64_t hi) { return std::max(lo, std::min(hi, v)); }
// 5.2 ruler: base + temper bonus (may be negative) + the long-reign bonus, clamped to [0, cast_max].
inline std::int64_t q_ruler(const Cast& t, std::int64_t temper, std::int64_t reign_pm) {
    const std::int64_t q = t.ruler + t.temper[static_cast<std::size_t>(temper)] + (reign_pm >= t.reign_long ? t.reign : 0);
    return clamp(q, 0, t.max);
}
// 5.2 general (role 3: the skill bonus) and hero (role 4: the slayer bonus).
inline std::int64_t q_bearer(const Cast& t, std::int64_t role, std::int64_t skill, std::int64_t slew_might) {
    const std::int64_t q = role == 3 ? t.general + (skill >= t.skill_min ? t.skill : 0)
                                     : t.hero + (slew_might > 0 ? t.slayer : 0);
    return clamp(q, 0, t.max);
}
// 5.2: cast out exactly when u < q.
inline bool casts_out(std::int64_t u, std::int64_t q) { return u < q; }
// 12.1: max(0, year - start) x 1000 div generation.
inline std::int64_t reign_permille(std::int64_t year, std::int64_t start, std::int64_t generation) {
    return std::max<std::int64_t>(0, year - start) * 1000 / generation;
}
// 6.3: 1 for maker_kind 1 to 3; 2 a god not of camp 2; 3 a god of camp 2.
inline std::int64_t gift_of(std::int64_t maker_kind, std::int64_t god_camp) {
    if (maker_kind != 4) return 1;
    return god_camp == 2 ? 3 : 2;
}
// 8.3: A and B; A, B and C; n >= 4: A, B and <n - 2> more.
inline std::string join_names(const std::vector<std::string>& xs) {
    if (xs.size() >= 4U) return xs[0] + ", " + xs[1] + " and " + std::to_string(xs.size() - 2U) + " more";
    if (xs.size() == 1U) return xs[0];
    std::string s;
    for (std::size_t i = 0; i + 1U < xs.size(); ++i) s += (i ? ", " : "") + xs[i];
    return s + " and " + xs.back();
}
struct Epithet {
    std::string role, deed;
    std::int64_t min = 0, substantial = 0;
    std::string text;
};
// 6.1 figures_epithet_deed_first (reference reading B-R4): the first offending entries, each
// `epithets[<k>]: deed <d> must lead its role with min 1 and substantial 1`.
inline std::vector<std::string> epithet_deed_first(const std::vector<Epithet>& es) {
    std::vector<std::string> out;
    std::map<std::string, std::vector<std::string>> before;
    for (std::size_t k = 0; k < es.size(); ++k) {
        const Epithet& e = es[k];
        auto& b = before[e.role];
        if (e.deed == "corrupted" || e.deed == "cast_out") {
            bool bad = e.min != 1 || e.substantial != 1;
            for (const std::string& d : b) bad = bad || !(e.deed == "cast_out" && d == "corrupted");
            if (bad) out.push_back("epithets[" + std::to_string(k) + "]: deed " + e.deed +
                                   " must lead its role with min 1 and substantial 1");
        }
        b.push_back(e.deed);
    }
    return out;
}
// P5-06 6.14: the Roman numeral of a regnal number (>= 2 shown).
inline std::string roman(std::int64_t v) {
    static const std::pair<std::int64_t, const char*> t[] = {{1000, "M"}, {900, "CM"}, {500, "D"}, {400, "CD"},
                                                             {100, "C"},  {90, "XC"},  {50, "L"},  {40, "XL"},
                                                             {10, "X"},   {9, "IX"},   {5, "V"},   {4, "IV"},
                                                             {1, "I"}};
    std::string s;
    for (const auto& [n, r] : t) {
        while (v >= n) {
            s += r;
            v -= n;
        }
    }
    return s;
}
inline std::string display_name(const std::string& name, std::int64_t regnal, const std::string& epithet) {
    std::string s = name;
    if (regnal >= 2) s += " " + roman(regnal);
    if (!epithet.empty()) s += " " + epithet;
    return s;
}

}  // namespace p511a_f

namespace p511a_check {

using p511_check::I;
using p511_check::n;
using p511_check::null_at;
using p511_check::Row;
using p511_check::S;
using p511_check::World;
namespace wd = worldgen::data;

// The data the checks read.
struct Tuning {
    std::int64_t corrupt_years = 25, corrupt_bearer_years = 10, cast_max = 0, sack_term = 0;
    std::vector<std::int64_t> temper_spoils;   // P5-06 temper_spoils_permille by temper code, empty when absent
    std::vector<p511a_f::Epithet> epithets;
};
inline Tuning tuning_of(const wd::ContentSet& c) {
    Tuning t;
    t.corrupt_years = p511api::tuning_or(c, "artifacts", "corrupt_years", t.corrupt_years);
    t.corrupt_bearer_years = p511api::tuning_or(c, "artifacts", "corrupt_bearer_years", t.corrupt_bearer_years);
    t.cast_max = p511api::tuning_or(c, "artifacts", "cast_max_permille", 0);
    t.sack_term = p511api::tuning_or(c, "artifacts", "corrupt_ruler_sack_permille", 0);
    if (const wd::Definition* d = c.find("history", "figures"); d != nullptr) {
        if (const wd::Value* v = d->record.find("temper_spoils_permille"); v != nullptr) {
            for (const char* k : {"steady", "warlike", "peaceable", "grasping", "just"}) {
                t.temper_spoils.push_back(v->as_record().get_int(k));
            }
        }
        if (const wd::Value* v = d->record.find("epithets"); v != nullptr) {
            for (const wd::Value& x : v->as_array()) {
                const wd::Record& r = x.as_record();
                t.epithets.push_back({r.get_string("role"), r.get_string("deed"), r.get_int("min"),
                                      r.get_int("substantial"), r.get_string("text")});
            }
        }
    }
    return t;
}

inline const char* temper_word(std::int64_t t) {
    static const char* const w[5] = {"steady", "warlike", "peaceable", "grasping", "just"};
    return t >= 0 && t < 5 ? w[t] : "?";
}

// The recorded ruler of c at event e (its ruled row: since_event <= e, until_event 0 or above e) and the row.
inline std::pair<std::int64_t, const Row*> ruled_at(const World& w, std::int64_t c, std::int64_t e) {
    for (const Row& q : w.base.rows("relation")) {
        if (S(q, 4) == "ruled" && I(q, 0) == 6 && I(q, 2) == 3 && I(q, 3) == c && I(q, 7) <= e &&
            (I(q, 8) == 0 || I(q, 8) > e)) {
            return {I(q, 1), &q};
        }
    }
    return {0, nullptr};
}
inline const Row* closed_by(const World& w, std::int64_t a, std::int64_t e) {
    const auto it = w.hold.find(a);
    if (it == w.hold.end()) return nullptr;
    for (const Row* h : it->second) {
        if (I(*h, 13) == e) return h;
    }
    return nullptr;
}
inline const Row* opened_by(const World& w, std::int64_t a, std::int64_t e) {
    const auto it = w.hold.find(a);
    if (it == w.hold.end()) return nullptr;
    for (const Row* h : it->second) {
        if (I(*h, 12) == e) return h;
    }
    return nullptr;
}
// The events 117 and 118 of artifact a (below `below` when it is not 0), ascending.
inline std::vector<std::int64_t> corruptions_of(const World& w, std::int64_t a, std::int64_t below = 0) {
    std::vector<std::int64_t> out;
    for (const char* k : {"artifact_corrupted", "bearer_corrupted"}) {
        for (const std::int64_t e : w.of(k)) {
            if (w.one(e, "artifact") == a && (below == 0 || e < below)) out.push_back(e);
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}
inline std::int64_t god_camp(const World& w, std::int64_t g) {
    const auto it = w.base.god.find(g);
    return it == w.base.god.end() ? -1 : I(*it->second, 2);
}

// 6.2 HistoryView::epithet_event for the figures with a stored epithet.
inline std::map<std::int64_t, std::int64_t> epithet_events(const World& w) {
    std::map<std::int64_t, std::int64_t> cor, cast, out;
    const auto first = [](std::map<std::int64_t, std::int64_t>& m, std::int64_t f, std::int64_t e) {
        if (f == 0) return;
        const auto it = m.find(f);
        if (it == m.end() || e < it->second) m[f] = e;
    };
    for (const std::int64_t e : w.of("bearer_corrupted")) first(cor, w.one(e, "figure"), e);
    for (const std::int64_t e : w.of("artifact_corrupted")) first(cor, ruled_at(w, w.one(e, "civilization"), e).first, e);
    for (const std::int64_t e : w.of("artifact_cast_out")) first(cast, w.one(e, "figure"), e);
    for (const auto& [f, r] : w.base.figure) {
        if (S(*r, 2).empty()) continue;
        if (cor.count(f) != 0U) {
            out[f] = cor[f];
        } else if (cast.count(f) != 0U) {
            out[f] = cast[f];
        }
    }
    return out;
}

// 11 items 1 to 6 (events ascending) and 6.3's gift check, each `corrupt table 'event': row <k>: <reason>`.
inline std::vector<std::string> reader_problems(const World& w) {
    std::vector<std::string> out;
    for (const std::int64_t e : w.of("artifact_made")) {
        const std::int64_t g = w.one(e, "god");
        const std::int64_t want = p511a_f::gift_of(w.val(e, "maker_kind"), g != 0 ? god_camp(w, g) : -1);
        if (w.val(e, "gift") != want) {
            out.push_back("corrupt table 'event': row " + n(e) + ": artifact_made gift " + n(w.val(e, "gift")) +
                          " does not match maker_kind and the god's camp");
        }
    }
    for (const std::int64_t e : w.of("artifact_cast_out")) {
        const std::string pre = "corrupt table 'event': row " + n(e) + ": ";
        const std::int64_t a = w.one(e, "artifact"), c = w.one(e, "civilization"), g = w.one(e, "god"),
                           f = w.one(e, "figure"), y = w.year(e), role = w.val(e, "role");
        const auto fr = w.base.figure.find(f);
        const Row* fig = fr == w.base.figure.end() ? nullptr : fr->second;
        if ((role != 1 && role != 3 && role != 4) || fig == nullptr || I(*fig, 3) != role) {
            out.push_back(pre + "artifact_cast_out role " + n(role) + " is not the figure's");
        }
        const auto ai = w.art.find(a);
        if (ai == w.art.end() || g != I(*ai->second, 6) || god_camp(w, g) != 2) {
            out.push_back(pre + "artifact_cast_out: ar" + n(a) + " is not of an evil god");
        }
        const Row* h0 = closed_by(w, a, e);
        const bool held = h0 != nullptr && ((role == 1 && I(*h0, 4) == p511api::KEPT && I(*h0, 6) == c) ||
                                            ((role == 3 || role == 4) && I(*h0, 4) == p511api::BORNE && I(*h0, 6) == f));
        if (!held) {
            out.push_back(pre + "artifact_cast_out: ar" + n(a) + " not held by c" + n(c) + " or f" + n(f) + " before e" +
                          n(e));
        }
        const Row* h1 = opened_by(w, a, e);
        const std::int64_t region = w.base.ev.count(e) != 0U ? w.base.ev.at(e).region : -1;
        bool ok = h1 != nullptr && I(*h1, 4) == p511api::LOST && I(*h1, 5) == p511api::ENTITY_REGION &&
                  I(*h1, 6) == region && I(*h1, 7) == region;
        if (ok && I(*h1, 8) != 0) {
            const auto s = w.base.stl.find(I(*h1, 8));
            ok = s != w.base.stl.end() && I(*s->second, 2) == I(*h1, 10) && I(*s->second, 3) == I(*h1, 11);
        }
        if (ok && I(*h1, 9) != 0) {
            const auto s = w.base.site.find(I(*h1, 9));
            ok = s != w.base.site.end() && I(*s->second, 4) == I(*h1, 10) && I(*s->second, 5) == I(*h1, 11);
        }
        if (!ok) out.push_back(pre + "artifact_cast_out: ar" + n(a) + " not lost by e" + n(e) + " at a definite place");
        bool of_c = false;
        if (role == 1) {
            of_c = ruled_at(w, c, e).first == f;
        } else if (fig != nullptr) {
            of_c = I(*fig, 7) <= y && (null_at(*fig, 10) || I(*fig, 10) >= y) && I(*fig, 6) == c;
        }
        if (!of_c) out.push_back(pre + "artifact_cast_out: f" + n(f) + " not of c" + n(c) + " at e" + n(e));
        std::set<std::int64_t> want;
        if (h0 != nullptr) want.insert(I(*h0, 12));
        if (ai != w.art.end()) want.insert(I(*ai->second, 10));
        const auto prior = corruptions_of(w, a, e);
        if (!prior.empty()) want.insert(prior.back());
        const auto cs = w.causes(e);
        const std::set<std::int64_t> have(cs.begin(), cs.end());
        if (!std::includes(have.begin(), have.end(), want.begin(), want.end())) {
            out.push_back(pre + "artifact_cast_out: ar" + n(a) + " does not cite its holding, making and last corruption");
        }
    }
    return out;
}

// A corruption 117 of the rows: (event, civ, temper, the exposing kept holding, the ruled row open at it).
struct Corruption {
    std::int64_t e = 0, c = 0, temper = 0, ruler = 0;
    const Row* h = nullptr;
    const Row* ruled = nullptr;
};
inline std::vector<Corruption> corruptions(const World& w) {
    std::vector<Corruption> out;
    for (const std::int64_t e : w.of("artifact_corrupted")) {
        Corruption x;
        x.e = e;
        x.c = w.one(e, "civilization");
        x.temper = w.val(e, "temper");
        const std::int64_t a = w.one(e, "artifact"), y = w.year(e);
        for (const Row* h : w.hold.at(a)) {   // the last kept holding by c in force at y (a faith exposure: none)
            if (I(*h, 4) == p511api::KEPT && I(*h, 6) == x.c && I(*h, 2) <= y && p511_check::open_at(*h, 3, y)) x.h = h;
        }
        const auto r = ruled_at(w, x.c, e);
        x.ruler = r.first;
        x.ruled = r.second;
        out.push_back(x);
    }
    return out;
}
// Reference reading B-R9: x surely in force at event e (its ruled row and kept holding closed by no event before e).
inline bool in_force_strict(const Corruption& x, std::int64_t e) {
    if (x.e >= e || x.h == nullptr) return false;
    if (x.ruled != nullptr && I(*x.ruled, 8) != 0 && I(*x.ruled, 8) < e) return false;
    return !(I(*x.h, 13) != 0 && I(*x.h, 13) < e);
}
// Not surely out of force at e (closed by an event before e only within e's year, or not at all). A faith corruption
// (no kept holding) is accepted: its temple and faith rows are timed by year only (the replay checks it).
inline bool maybe_in_force(const World& w, const Corruption& x, std::int64_t e) {
    if (x.e >= e) return false;
    if (x.h == nullptr) return true;
    const std::int64_t y = w.year(e);
    if (x.ruled != nullptr && I(*x.ruled, 8) != 0 && I(*x.ruled, 8) < e && w.year(I(*x.ruled, 8)) < y) return false;
    return !(I(*x.h, 13) != 0 && I(*x.h, 13) < e && w.year(I(*x.h, 13)) < y);
}

// 13 items 1, 2, 4, 5 (C3 to C6 by their conditions), 6 (epithets, when the data pass 6.1's check) and I4 on rows.
inline std::vector<std::string> violations(const World& w, const Tuning& t) {
    using namespace p511api;
    std::vector<std::string> out = p511a_check::reader_problems(w);
    std::map<std::int64_t, std::int64_t> per_artifact;
    for (const std::int64_t e : w.of("artifact_cast_out")) {
        const std::int64_t a = w.one(e, "artifact"), c = w.one(e, "civilization"), f = w.one(e, "figure"),
                           role = w.val(e, "role"), y = w.year(e);
        per_artifact[a] += 1;
        const Row* h0 = closed_by(w, a, e);
        const std::int64_t T = role == 1 ? t.corrupt_years : t.corrupt_bearer_years;
        if (h0 != nullptr && y < I(*h0, 2) + T) out.push_back("1: e" + n(e) + " before its first period");
        if (role == 1) {
            for (const std::int64_t x : w.of("artifact_corrupted")) {
                if (w.one(x, "artifact") == a && w.one(x, "civilization") == c && ruled_at(w, c, x).first == f) {
                    out.push_back("2: e" + n(e) + ": its ruler was corrupted by the same artifact (e" + n(x) + ")");
                }
            }
        } else {
            for (const std::int64_t x : w.of("bearer_corrupted")) {
                if (w.one(x, "figure") == f && x < e) out.push_back("2: e" + n(e) + ": f" + n(f) + " corrupted before");
            }
        }
        for (const std::int64_t x : corruptions_of(w, a)) {
            if (w.year(x) != y) continue;
            const bool names = w.one(x, "figure") == f || ruled_at(w, w.one(x, "civilization"), x).first == f;
            if (names) out.push_back("2: e" + n(e) + " and e" + n(x) + " name its figure and artifact in one year");
        }
        const Row* h1 = opened_by(w, a, e);
        if (h1 == nullptr || h1 != w.hold.at(a).back() || !null_at(*h1, 3)) {
            out.push_back("4: ar" + n(a) + "'s holding opened by e" + n(e) + " is not open at E");
        }
        if (h1 != nullptr && I(*h1, 8) != 0) {
            const auto s = w.base.stl.find(I(*h1, 8));
            if (s == w.base.stl.end() || I(*s->second, 4) != I(*h1, 7)) out.push_back("4: e" + n(e) + " names a settlement outside its region");
        }
        if (I(*w.art.at(a), 13) != LOST) out.push_back("4: ar" + n(a) + " cast out but not lost at E");
    }
    for (const auto& [a, k] : per_artifact) {
        if (k > 1) out.push_back("2: ar" + n(a) + " cast out " + n(k) + " times");
    }
    // 5: citations (reading B-R9)
    const std::vector<Corruption> xs = corruptions(w);
    std::map<std::int64_t, const Corruption*> k117;
    std::map<std::int64_t, std::vector<const Corruption*>> by_civ;
    for (const Corruption& x : xs) {
        k117[x.e] = &x;
        by_civ[x.c].push_back(&x);
    }
    const auto cited_117 = [&](std::int64_t e) {
        std::vector<std::int64_t> v;
        for (const std::int64_t x : w.causes(e)) {
            if (k117.count(x) != 0U) v.push_back(x);
        }
        return v;
    };
    const auto has = [](const std::vector<std::int64_t>& v, std::int64_t x) {
        return std::find(v.begin(), v.end(), x) != v.end();
    };
    for (const std::int64_t e : w.of("sacked")) {
        const std::int64_t taker = w.one(e, "attacker");
        const auto cited = cited_117(e);
        for (const std::int64_t x : cited) {
            const Corruption& c = *k117.at(x);
            if (c.c != taker || c.temper != 1 || t.sack_term <= 0 || !maybe_in_force(w, c, e)) {
                out.push_back("5: sacked e" + n(e) + " cites e" + n(x) + ", no warlike corruption of its taker in force");
            }
        }
        // P11a-R4 (integration): a falling refuge's sack (the flight, P3-06 20.1: a refugees_settled cites it) has no
        // sack chance for C3's term to sway, so it cites no corruption.
        bool flight = false;
        for (const std::int64_t q : w.of("refugees_settled")) {
            for (const std::int64_t x : w.causes(q)) flight = flight || x == e;
        }
        if (t.sack_term > 0 && !flight) {
            for (const Corruption* c : by_civ[taker]) {
                if (c->temper == 1 && in_force_strict(*c, e) && !has(cited, c->e)) {
                    out.push_back("5: sacked e" + n(e) + " does not cite e" + n(c->e));
                }
            }
        } else if (!cited.empty()) {
            out.push_back("I4: sacked e" + n(e) + " cites an event 117 with corrupt_ruler_sack_permille 0");
        }
    }
    for (const char* key : {"spoils_withheld", "spoils_shared"}) {
        const bool withheld = std::string(key) == "spoils_withheld";
        for (const std::int64_t e : w.of(key)) {
            const std::int64_t W = w.one(e, "principal");
            const auto cited = cited_117(e);
            for (const std::int64_t x : cited) {
                if (k117.at(x)->c != W || !maybe_in_force(w, *k117.at(x), e)) {
                    out.push_back(std::string("5: ") + key + " e" + n(e) + " cites e" + n(x) + " not of its principal");
                }
            }
            if (t.temper_spoils.size() != 5U) continue;
            for (const Corruption* c : by_civ[W]) {
                if (!in_force_strict(*c, e) || c->ruler == 0) continue;
                const std::int64_t tau = I(*w.base.figure.at(c->ruler), 17);
                const std::int64_t s = t.temper_spoils.at(static_cast<std::size_t>(c->temper)) -
                                       t.temper_spoils.at(static_cast<std::size_t>(tau));
                const bool want = withheld ? s < 0 : s > 0;
                if (want != has(cited, c->e)) {
                    out.push_back(std::string("5: ") + key + " e" + n(e) + (want ? " does not cite e" : " cites e") +
                                  n(c->e) + " (s " + n(s) + ")");
                }
            }
        }
    }
    for (const std::int64_t e : w.of("alliance_betrayed")) {
        const std::int64_t b = w.one(e, "betrayer");
        const auto cited = cited_117(e);
        for (const std::int64_t x : cited) {
            // P5-11b 5.2 (0.33.0): motive 4 (a deed's betrayal) and C7 (its war_declared cites the 117) also cite one
            bool c7 = false;
            for (const std::int64_t y : w.causes(e)) {
                const auto yc = w.causes(y);
                c7 = c7 || (w.key(y) == "war_declared" && std::find(yc.begin(), yc.end(), x) != yc.end());
            }
            if (w.val(e, "motive") == 4 || (c7 && worldgen::GENERATOR_VERSION != std::string_view("0.32.0"))) continue;
            if (k117.at(x)->c != b || k117.at(x)->temper != 3 || w.val(e, "motive") != 0) {
                out.push_back("5: alliance_betrayed e" + n(e) + " cites e" + n(x) + ", no grasping corruption of its betrayer");
            }
        }
        if (w.val(e, "motive") != 0) continue;
        for (const Corruption* c : by_civ[b]) {
            if (!in_force_strict(*c, e) || c->ruler == 0) continue;
            const bool want = c->temper == 3 && I(*w.base.figure.at(c->ruler), 17) != 3;
            if (want && !has(cited, c->e)) out.push_back("5: alliance_betrayed e" + n(e) + " does not cite e" + n(c->e));
        }
    }
    // 6: epithets (with data that pass 6.1's check and hold the cast_out entries)
    bool leads = p511a_f::epithet_deed_first(t.epithets).empty();
    leads = leads && std::any_of(t.epithets.begin(), t.epithets.end(), [](const p511a_f::Epithet& x) { return x.deed == "cast_out"; });
    if (leads) {
        std::set<std::int64_t> cor, cast;
        for (const std::int64_t e : w.of("bearer_corrupted")) cor.insert(w.one(e, "figure"));
        for (const Corruption& x : xs) {
            if (x.ruler != 0) cor.insert(x.ruler);
        }
        for (const std::int64_t e : w.of("artifact_cast_out")) cast.insert(w.one(e, "figure"));
        const std::map<std::int64_t, std::string> dark = {{1, "the Dark"}, {3, "the Butcher"}, {4, "the Forsworn"}},
                                                  wise = {{1, "the Wise"}, {3, "the Unbowed"}, {4, "the Steadfast"}};
        for (const auto& [f, r] : w.base.figure) {
            const std::string ep = S(*r, 2);
            const std::int64_t role = I(*r, 3);
            const auto want = [&](const std::map<std::int64_t, std::string>& m) {
                const auto it = m.find(role);
                return it == m.end() ? std::string("?") : it->second;
            };
            if (cor.count(f) != 0U) {
                if (ep != want(dark)) out.push_back("6: f" + n(f) + " corrupted, epithet '" + ep + "'");
            } else if (cast.count(f) != 0U) {
                if (ep != want(wise)) out.push_back("6: f" + n(f) + " cast out, epithet '" + ep + "'");
            } else {
                for (const auto& m : {dark, wise}) {
                    for (const auto& [rr, txt] : m) {
                        if (ep == txt) out.push_back("6: f" + n(f) + " carries '" + ep + "' with no deed of it");
                    }
                }
            }
        }
    }
    return out;
}

// 8.7, in this order.
inline std::vector<std::pair<std::string, std::int64_t>> stats(const World& w) {
    const auto e119 = w.of("artifact_cast_out");
    const auto e117 = w.of("artifact_corrupted");
    const auto e118 = w.of("bearer_corrupted");
    const std::set<std::int64_t> s117(e117.begin(), e117.end());
    std::set<std::int64_t> cor(s117);
    cor.insert(e118.begin(), e118.end());
    std::map<std::int64_t, std::int64_t> chain;
    for (const std::int64_t e : cor) chain[w.one(e, "artifact")] += 1;
    std::int64_t chain_max = 0;
    for (const auto& [a, k] : chain) chain_max = std::max(chain_max, k);
    std::set<std::int64_t> cited;
    // L-11 (lead ruling, proposals.md "P5-11a calibration"): the battle kinds also cite a corruption (the Butcher's).
    for (const char* k : {"war_declared", "sacked", "spoils_withheld", "spoils_shared", "alliance_betrayed", "battle",
                          "battle_at_pass", "allied_battle", "battle_led"}) {
        for (const std::int64_t e : w.of(k)) {
            for (const std::int64_t x : w.causes(e)) {
                if (cor.count(x) != 0U) cited.insert(x);
            }
        }
    }
    const std::set<std::int64_t> s118(e118.begin(), e118.end());
    std::int64_t butchers = 0;  // L-11: battles citing a bearer_corrupted
    for (const char* k : {"battle", "battle_at_pass", "allied_battle", "battle_led"}) {
        for (const std::int64_t e : w.of(k)) {
            bool b = false;
            for (const std::int64_t x : w.causes(e)) b = b || s118.count(x) != 0U;
            butchers += b ? 1 : 0;
        }
    }
    const auto cites_117 = [&](std::int64_t e) {
        for (const std::int64_t x : w.causes(e)) {
            if (s117.count(x) != 0U) return true;
        }
        return false;
    };
    std::int64_t by[5] = {0, 0, 0, 0, 0}, after = 0, sacks = 0, spoils = 0, betray = 0;
    for (const std::int64_t e : e119) {
        const std::int64_t r = w.val(e, "role");
        if (r >= 1 && r <= 4) by[r] += 1;
        if (!corruptions_of(w, w.one(e, "artifact"), e).empty()) ++after;
    }
    for (const std::int64_t e : w.of("sacked")) sacks += cites_117(e) ? 1 : 0;
    for (const char* k : {"spoils_withheld", "spoils_shared"}) {
        for (const std::int64_t e : w.of(k)) spoils += cites_117(e) ? 1 : 0;
    }
    for (const std::int64_t e : w.of("alliance_betrayed")) betray += cites_117(e) ? 1 : 0;
    return {{"artifacts_cast_out", static_cast<std::int64_t>(e119.size())},
            {"cast_out_by_rulers", by[1]},
            {"cast_out_by_generals", by[3]},
            {"cast_out_by_heroes", by[4]},
            {"cast_out_after_corruption", after},
            {"corruption_chain_max", chain_max},
            {"corruptions_cited", static_cast<std::int64_t>(cited.size())},
            {"sacks_by_corrupted_rulers", sacks},
            {"spoils_by_corrupted", spoils},
            {"betrayals_by_corrupted", betray},
            {"battles_by_butchers", butchers}};
}
inline std::int64_t stat(const World& w, const std::string& key) {
    for (const auto& [k, v] : p511a_check::stats(w)) {
        if (k == key) return v;
    }
    FAIL("no P5-11a stat " << key);
    return 0;
}

// 13 item 7 on a report's [chronicle] lines: no sentence of an event e names a figure f with its epithet when
// e < epithet_event(f); every grouped line (`<year> e<a>, e<b>... <key>/<sal>: ...`) covers two or more events of one
// kind and one year. Returns the problems and counts the lines checked in *checked.
inline std::vector<std::string> report_problems(const World& w, const std::vector<std::string>& lines,
                                                std::size_t* checked) {
    std::vector<std::string> out;
    const auto ep = epithet_events(w);
    std::map<std::int64_t, std::vector<std::int64_t>> figs_of;   // event -> figure participants
    for (const Row& p : w.base.rows("event_participant")) {
        if (I(p, 3) == 6) figs_of[I(p, 0)].push_back(I(p, 4));
    }
    bool in = false;
    for (const std::string& l : lines) {
        if (!l.empty() && l[0] == '[') {
            in = l == "[chronicle]";
            continue;
        }
        if (!in || l.empty() || l[0] < '0' || l[0] > '9') continue;
        const std::size_t colon = l.find(": ");
        const std::size_t sp = l.find(' ');
        if (colon == std::string::npos || sp == std::string::npos || sp > colon) continue;
        std::vector<std::int64_t> ids;
        std::size_t i = sp + 1U;
        while (i < colon && l[i] == 'e') {
            std::size_t j = i + 1U;
            while (j < l.size() && l[j] >= '0' && l[j] <= '9') ++j;
            if (j == i + 1U) {  // integration: a word after the year (no event id), not an event line
                ids.clear();
                break;
            }
            ids.push_back(std::stoll(l.substr(i + 1U, j - i - 1U)));
            i = l.compare(j, 2, ", ") == 0 ? j + 2U : j + 1U;
        }
        if (ids.empty()) continue;
        const std::size_t slash = l.rfind('/', colon);
        const std::string key = l.substr(i, slash == std::string::npos ? 0 : slash - i);
        if (checked != nullptr) ++*checked;
        if (ids.size() >= 2U) {
            for (const std::int64_t e : ids) {
                if (w.key(e) != key || w.year(e) != w.year(ids[0])) {
                    out.push_back("7: grouped line of e" + n(ids[0]) + " holds e" + n(e) + " of another kind or year");
                }
            }
        }
        const std::size_t brace = l.find(" {", colon);
        const std::string sentence = l.substr(colon + 2U, brace == std::string::npos ? std::string::npos : brace - colon - 2U);
        for (const std::int64_t e : ids) {
            for (const std::int64_t f : figs_of[e]) {
                const auto it = ep.find(f);
                if (it == ep.end() || e >= it->second) continue;
                const Row& r = *w.base.figure.at(f);
                const std::string full = p511a_f::display_name(S(r, 1), I(r, 16), S(r, 2));
                if (sentence.find(full) != std::string::npos) {
                    out.push_back("7: e" + n(e) + " names f" + n(f) + " with its epithet before e" + n(it->second));
                }
            }
        }
    }
    return out;
}

}  // namespace p511a_check
