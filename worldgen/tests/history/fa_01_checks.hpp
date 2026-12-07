#pragma once
// Spec FA-01 (docs/specs/fa-01-vassalage.md r2): the arithmetic of the rules (fa01_f, hand-checkable, ported from the
// independent reference worldgen/tests/reference/fa_01_vassalage_reference.py: chain, submit_p, threat_p, tribute_k,
// tribute_n, call_factors, refusal_motive, protect_p, rebel_factors, rebel_p, rebel_motive, release_p, absorb_p,
// strength, telling, foothold_region, defiant_town, bloc_members, shed, bound, and the golden vectors) and the checks
// on a world file's rows (fa01_check: the reader checks of 15.2, the invariants of 18 that rows can show, the stats
// and the [vassalage] block of 16.1). Written from the spec alone; the only library names are the generic row reader
// (p508_check::World) and the draw, so this header compiles on 0.33.0.
#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "fa_01_api.hpp"
#include "p5_11_property_common.hpp"

namespace fa01_f {

using fa01api::Temper;
using fa01api::Tuning;
inline constexpr std::int64_t CHAIN_BOUND = 1000000;

// 1: p = base; for each factor p = min(10^6, p x f div 1000); then min(p, cap).
inline std::int64_t chain(std::int64_t base, const std::vector<std::int64_t>& fs, std::int64_t cap) {
    std::int64_t p = base;
    for (const std::int64_t f : fs) p = std::min<std::int64_t>(CHAIN_BOUND, p * f / 1000);
    return std::min(p, cap);
}
inline std::int64_t clamp(std::int64_t v, std::int64_t lo, std::int64_t hi) { return std::max(lo, std::min(hi, v)); }
inline std::int64_t floor_div(std::int64_t a, std::int64_t b) {
    std::int64_t q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0))) --q;
    return q;
}
// 3.1: f_disp.
inline std::int64_t disp_factor(const Tuning& t, std::int64_t d) {
    const std::int64_t mn = t["submit_min_disposition"], full = t["submit_full_disposition"];
    const std::int64_t w = clamp(floor_div((d - mn) * 1000, full - mn), 0, 1000);
    const std::int64_t fl = t["submit_disposition_floor"];
    return fl + (1000 - fl) * w / 1000;
}
// 3.1 A1 to A6: the first failing condition, 0 when eligible.
inline std::int64_t submit_conditions(const Tuning& t, bool W_free, bool L_free, std::int64_t ov_W, std::int64_t ov_L,
                                      std::int64_t nvas_W, std::int64_t fL, std::int64_t fW, bool at_war_outside,
                                      bool bloc_ok) {
    if (!(W_free && L_free && ov_W == 0 && ov_L == 0)) return 1;
    if (!(nvas_W < t["vassals_max"])) return 2;
    if (!(fL * 1000 < t["submit_force_permille"] * fW)) return 3;
    if (at_war_outside) return 4;
    if (!bloc_ok) return 5;
    if (!(t["vassals_max"] > 0 && t["submit_permille"] > 0)) return 6;
    return 0;
}
inline std::int64_t submit_p(const Tuning& t, std::int64_t fL, std::int64_t fW, std::int64_t d, std::int64_t tauW,
                             std::int64_t tauL) {
    const std::int64_t sfp = t["submit_force_permille"];
    const std::int64_t r = fL * 1000 / std::max<std::int64_t>(1, fW);
    const std::int64_t f_weak = (sfp - r) * 1000 / sfp;
    return chain(t["submit_permille"],
                 {f_weak, disp_factor(t, d), t.rec("submit_temper_overlord").at(tauW),
                  t.rec("submit_temper_vassal").at(tauL)},
                 t["submit_max_permille"]);
}
inline std::int64_t threat_rb(std::int64_t fa, std::int64_t fb, const std::vector<std::int64_t>& extras) {
    std::int64_t s = fb;
    for (const std::int64_t x : extras) s += x;
    return s * 1000 / std::max<std::int64_t>(1, fa);
}
inline std::int64_t threat_p(const Tuning& t, std::int64_t rb, std::int64_t d, std::int64_t ta, std::int64_t tb,
                             std::int64_t I) {
    const std::int64_t tfp = t["threat_force_permille"];
    const std::int64_t f_weak = (tfp - rb) * 1000 / tfp;
    return chain(t["threat_permille"] * I / 1000,
                 {f_weak, disp_factor(t, d), t.rec("submit_temper_overlord").at(ta), t.rec("submit_temper_vassal").at(tb)},
                 t["submit_max_permille"]);
}
inline bool tribute_due(std::int64_t Y, std::int64_t L, std::int64_t next, bool quiet) {
    return quiet ? Y + L - 1 >= next : Y >= next;
}
inline std::int64_t tribute_k(std::int64_t Y, std::int64_t L, std::int64_t next, std::int64_t years, bool quiet) {
    return quiet ? 1 + (Y + L - 1 - next) / years : 1;
}
inline std::int64_t tribute_n(const Tuning& t, std::int64_t P, std::int64_t tauO, std::int64_t k) {
    return P * t["tribute_permille"] / 1000 * t.rec("tribute_temper").at(tauO) / 1000 * k;
}
// 4.2: f1 to f4 (last_end_year < 0: never ended a war, reading T-R4).
inline std::vector<std::int64_t> call_factors(const Tuning& t, std::int64_t Y, std::int64_t last_end_year,
                                              std::int64_t open_wars, std::int64_t tauV, std::int64_t d) {
    const std::int64_t f1 = last_end_year >= 0 && last_end_year >= Y - t["call_weary_years"] ? t["call_weary_permille"] : 1000;
    const std::int64_t f2 = std::max<std::int64_t>(0, 1000 - t["call_busy_permille"] * open_wars);
    const std::int64_t f3 = t.rec("call_temper").at(tauV);
    const std::int64_t f4 = std::max(t["call_cold_floor"], std::min<std::int64_t>(1000, 1000 + d));
    return {f1, f2, f3, f4};
}
inline std::int64_t call_p(const Tuning& t, std::int64_t side, std::int64_t Y, std::int64_t last_end_year,
                           std::int64_t open_wars, std::int64_t tauV, std::int64_t d) {
    return chain(side == 0 ? t["call_defend_permille"] : t["call_attack_permille"],
                 call_factors(t, Y, last_end_year, open_wars, tauV, d), 1000);
}
inline std::int64_t refusal_motive(const std::vector<std::int64_t>& fs) {
    std::size_t best = 0;
    for (std::size_t k = 1; k <= fs.size(); ++k) {
        if (fs[k - 1] < 1000 && (best == 0 || fs[k - 1] < fs[best - 1])) best = k;
    }
    return static_cast<std::int64_t>(best);
}
inline std::int64_t counted(std::int64_t motive) { return motive == 1 || motive == 2 ? 0 : 1; }
inline std::int64_t protect_p(const Tuning& t, std::int64_t fO, std::int64_t fb, std::int64_t fa, std::int64_t ow,
                              std::int64_t tauO) {
    const std::int64_t sigma = std::min<std::int64_t>(1000, (fO + fb) * 1000 / std::max<std::int64_t>(1, fa));
    return chain(t["protect_permille"],
                 {std::max<std::int64_t>(0, 1000 - t["call_busy_permille"] * ow), t.rec("protect_temper").at(tauO), sigma},
                 1000);
}
struct RebelF {
    std::int64_t str = 0, busy = 0, hate = 0, aband = 0, temper = 0, otemper = 0;
};
inline RebelF rebel_factors(const Tuning& t, std::int64_t Y, std::int64_t fV, std::int64_t fO, std::int64_t ow,
                            std::int64_t d, std::int64_t abandoned_until, std::int64_t tauV, std::int64_t tauO) {
    const std::int64_t F_O = fO / std::max<std::int64_t>(1, ow);
    const std::int64_t r = fV * 1000 / std::max<std::int64_t>(1, F_O);
    RebelF f;
    f.str = std::min(t["rebel_strength_cap"], r * 1000 / t["rebel_force_permille"]);
    f.busy = ow > 0 ? t["rebel_busy_permille"] : 1000;
    f.hate = 1000 + t["rebel_hate_permille"] * std::min<std::int64_t>(1000, std::max<std::int64_t>(0, -d)) / 1000;
    f.aband = abandoned_until != 0 && abandoned_until >= Y ? t["rebel_abandoned_permille"] : 1000;
    f.temper = t.rec("rebel_temper").at(tauV);
    f.otemper = t.rec("rebel_overlord_temper").at(tauO);
    return f;
}
inline std::int64_t rebel_p(const Tuning& t, std::int64_t I, const RebelF& f) {
    return chain(t["rebel_permille"] * I / 1000, {f.str, f.busy, f.hate, f.aband, f.temper, f.otemper},
                 t["rebel_max_permille"]);
}
inline std::int64_t rebel_motive(std::int64_t corrupt_event, bool abandoned, const RebelF& f) {
    if (corrupt_event != 0) return 5;
    if (abandoned) return 6;
    std::int64_t best = 0, bv = 1000;
    const std::pair<std::int64_t, std::int64_t> xs[] = {{1, f.busy}, {2, f.str}, {3, f.hate}, {4, f.temper}};
    for (const auto& [k, v] : xs) {
        if (v > bv) {
            best = k;
            bv = v;
        }
    }
    return best;
}
inline std::int64_t release_p(const Tuning& t, std::int64_t tauO, std::int64_t L = 0) {
    const std::int64_t p = chain(t["release_permille"], {t.rec("release_temper").at(tauO)}, 1000);
    return L == 0 ? p : std::min<std::int64_t>(1000, p * L);
}
inline std::int64_t absorb_p(const Tuning& t, std::int64_t tauO, std::int64_t L = 0) {
    const std::int64_t p = chain(t["absorb_permille"], {t.rec("absorb_temper").at(tauO)}, 1000);
    return L == 0 ? p : std::min<std::int64_t>(1000, p * L);
}
inline std::int64_t strength(std::int64_t dead, std::int64_t strong, std::int64_t great) {
    return 1 + (dead >= strong ? 1 : 0) + (dead >= great ? 1 : 0);
}
inline std::int64_t telling(std::int64_t n) { return n % 3; }
// 3.4: (region, settlements, people): the most settlements, then people, then the smallest id; 0 none.
inline std::int64_t foothold_region(const std::vector<std::vector<std::int64_t>>& cands) {
    std::int64_t best = 0;
    const std::vector<std::int64_t>* b = nullptr;
    for (const auto& c : cands) {
        if (b == nullptr || c[1] > (*b)[1] || (c[1] == (*b)[1] && (c[2] > (*b)[2] || (c[2] == (*b)[2] && c[0] < (*b)[0])))) {
            b = &c;
            best = c[0];
        }
    }
    return best;
}
// 4.4: (settlement, population): the most populous, then the smallest id; 0 none.
inline std::int64_t defiant_town(const std::vector<std::pair<std::int64_t, std::int64_t>>& cands) {
    std::int64_t best = 0, pop = -1;
    for (const auto& [s, p] : cands) {
        if (p > pop || (p == pop && s < best)) {
            best = s;
            pop = p;
        }
    }
    return best;
}
// P3-05 3.3: (u >> 32) < min(2^32, p x 2^32 div 1000).
inline bool chance_pm(std::uint64_t u, std::int64_t p) {
    const std::uint64_t one = std::uint64_t{1} << 32U;
    const std::uint64_t raw = std::min<std::uint64_t>(one, static_cast<std::uint64_t>(p) * one / 1000U);
    return (u >> 32U) < raw;
}
// The smallest p in [0, 1000] with chance_pm(u, p); 1001 when none.
inline std::int64_t edge_permille(std::uint64_t u) {
    for (std::int64_t p = 0; p <= 1000; ++p) {
        if (chance_pm(u, p)) return p;
    }
    return 1001;
}
// 7.1 on maps: allies {c: set}, ov {vassal: overlord}.
using Allies = std::map<std::int64_t, std::set<std::int64_t>>;
using Ov = std::map<std::int64_t, std::int64_t>;
inline std::set<std::int64_t> vassals_of(const Ov& ov, std::int64_t x) {
    std::set<std::int64_t> out;
    for (const auto& [v, o] : ov) {
        if (o == x) out.insert(v);
    }
    return out;
}
inline std::vector<std::int64_t> bloc_members(const Allies& allies, const Ov& ov, std::int64_t c) {
    const auto it = ov.find(c);
    const std::int64_t base = it != ov.end() && it->second != 0 ? it->second : c;
    std::set<std::int64_t> out = {base};
    const auto al = allies.find(base);
    for (const std::int64_t v : vassals_of(ov, base)) out.insert(v);
    if (al != allies.end()) {
        for (const std::int64_t z : al->second) {
            out.insert(z);
            for (const std::int64_t v : vassals_of(ov, z)) out.insert(v);
        }
    }
    return {out.begin(), out.end()};
}
inline std::int64_t bloc_share(const Allies& allies, const Ov& ov, const std::map<std::int64_t, std::int64_t>& share,
                               std::int64_t c) {
    std::int64_t s = 0;
    for (const std::int64_t m : bloc_members(allies, ov, c)) {
        const auto it = share.find(m);
        s += it == share.end() ? 0 : it->second;
    }
    return std::min<std::int64_t>(1000, s);
}
// 7.3 for O (A(O) empty): the vassals freed, in order.
inline std::vector<std::int64_t> shed(const Allies& allies, Ov ov, const std::map<std::int64_t, std::int64_t>& share,
                                      std::int64_t O, std::int64_t lapse = 700) {
    std::vector<std::int64_t> out;
    if (allies.count(O) != 0U && !allies.at(O).empty()) return out;
    while (bloc_share(allies, ov, share, O) > lapse && !vassals_of(ov, O).empty()) {
        std::int64_t v = 0, sv = 0;
        for (const std::int64_t x : vassals_of(ov, O)) {
            const std::int64_t sx = share.count(x) != 0U ? share.at(x) : 0;
            if (v == 0 || sx < sv || (sx == sv && x > v)) {
                v = x;
                sv = sx;
            }
        }
        out.push_back(v);
        ov.erase(v);
    }
    return out;
}
// 8.1.
template <class Allied>
bool bound(const Ov& ov, const Allied& allied, std::int64_t a, std::int64_t b) {
    const std::int64_t oa = ov.count(a) != 0U ? ov.at(a) : 0, ob = ov.count(b) != 0U ? ov.at(b) : 0;
    return oa == b || ob == a || (oa != 0 && oa == ob) || (oa != 0 && allied(b, oa)) || (ob != 0 && allied(a, ob));
}

// --- The golden vectors (the reference's vectors(), the same lines) -----------------------------------------------

inline std::string list_repr(const std::vector<std::int64_t>& v) {
    std::string s = "[";
    for (std::size_t i = 0; i < v.size(); ++i) s += (i != 0U ? ", " : "") + std::to_string(v[i]);
    return s + "]";
}
inline std::string N(std::int64_t v) { return std::to_string(v); }
inline std::map<std::string, std::vector<std::string>> vectors() {
    const Tuning t = fa01api::starts();
    std::map<std::string, std::vector<std::string>> v;
    const std::vector<std::vector<std::int64_t>> fss = {{}, {1000}, {0, 4000}, {4000, 4000, 4000}, {999, 1001}, {1500, 500}};
    for (const std::int64_t b : {0, 1, 450, 1000, 999999}) {
        for (const auto& fs : fss) {
            for (const std::int64_t cap : {1000, 900}) {
                v["chain"].push_back(N(b) + " " + list_repr(fs) + " " + N(cap) + " -> " + N(chain(b, fs, cap)));
            }
        }
    }
    for (const std::int64_t fL : {0, 100, 349, 699}) {
        for (const std::int64_t d : {-2000, -700, -1, 0, 399, 400, 2000}) {
            for (const std::int64_t tw : {-1, 0, 1, 2, 3, 4}) {
                for (const std::int64_t tl : {-1, 1, 2}) {
                    v["submit_p"].push_back(N(fL) + " 1000 " + N(d) + " " + N(tw) + " " + N(tl) + " -> " +
                                            N(submit_p(t, fL, 1000, d, tw, tl)));
                }
            }
        }
    }
    for (const std::int64_t rb : {0, 100, 349}) {
        for (const std::int64_t d : {-1000, 0, 400}) {
            for (const std::int64_t ta : {-1, 3}) {
                for (const std::int64_t tb : {1, 2}) {
                    for (const std::int64_t I : {500, 1000, 2000}) {
                        v["threat_p"].push_back(N(rb) + " " + N(d) + " " + N(ta) + " " + N(tb) + " " + N(I) + " -> " +
                                                N(threat_p(t, rb, d, ta, tb, I)));
                    }
                }
            }
        }
    }
    const std::int64_t yln[4][3] = {{100, 1, 100}, {100, 50, 100}, {100, 120, 110}, {200, 25, 150}};
    for (const auto& x : yln) {
        for (const std::int64_t P : {0, 49, 1000, 123456}) {
            for (const std::int64_t tau : {-1, 2, 3}) {
                for (const std::int64_t q : {0, 1}) {
                    const std::int64_t k = tribute_k(x[0], x[1], x[2], 50, q != 0);
                    v["tribute"].push_back(N(x[0]) + " " + N(x[1]) + " " + N(x[2]) + " " + N(P) + " " + N(tau) + " " +
                                           N(q) + " -> " + N(k) + " " + N(tribute_n(t, P, tau, k)));
                }
            }
        }
    }
    for (const std::int64_t side : {0, 1}) {
        for (const std::int64_t le : {-1, 949, 950, 1000}) {
            for (const std::int64_t ow : {0, 1, 4}) {
                for (const std::int64_t tau : {-1, 1, 2, 3}) {
                    for (const std::int64_t d : {-1000, -800, 0, 300}) {
                        v["call"].push_back(N(side) + " " + N(le) + " " + N(ow) + " " + N(tau) + " " + N(d) + " -> " +
                                            N(call_p(t, side, 1000, le, ow, tau, d)) + " " +
                                            N(refusal_motive(call_factors(t, 1000, le, ow, tau, d))));
                    }
                }
            }
        }
    }
    for (const std::int64_t fO : {0, 500, 2000}) {
        for (const std::int64_t fa : {0, 1000, 5000}) {
            for (const std::int64_t ow : {0, 1, 3}) {
                for (const std::int64_t tau : {-1, 3, 4}) {
                    v["protect"].push_back(N(fO) + " 100 " + N(fa) + " " + N(ow) + " " + N(tau) + " -> " +
                                           N(protect_p(t, fO, 100, fa, ow, tau)));
                }
            }
        }
    }
    for (const std::int64_t fV : {0, 300, 700, 2000}) {
        for (const std::int64_t fO : {1000, 3000}) {
            for (const std::int64_t ow : {0, 2}) {
                for (const std::int64_t d : {-1500, -300, 0}) {
                    for (const std::int64_t ab : {0, 999, 1000}) {
                        for (const std::int64_t tv : {-1, 1, 2}) {
                            const RebelF f = rebel_factors(t, 1000, fV, fO, ow, d, ab, tv, 3);
                            v["rebel"].push_back(N(fV) + " " + N(fO) + " " + N(ow) + " " + N(d) + " " + N(ab) + " " +
                                                 N(tv) + " -> " + N(rebel_p(t, 1000, f)) + " " +
                                                 N(rebel_motive(0, ab != 0 && ab >= 1000, f)) + " " +
                                                 N(rebel_motive(7, true, f)));
                        }
                    }
                }
            }
        }
    }
    for (const std::int64_t tau : {-1, 0, 1, 2, 3, 4}) {
        for (const std::int64_t L : {0, 1, 50, 2000}) {
            v["release_absorb"].push_back(N(tau) + " " + (L == 0 ? std::string("None") : N(L)) + " -> " +
                                          N(release_p(t, tau, L)) + " " + N(absorb_p(t, tau, L)));
        }
    }
    for (const std::int64_t dead : {std::int64_t{0}, std::int64_t{199}, std::int64_t{200}, std::int64_t{999},
                                    std::int64_t{1000}, std::int64_t{1000000}}) {
        v["strength"].push_back(N(dead) + " -> " + N(strength(dead, 200, 1000)));
    }
    for (std::int64_t k = 0; k < 7; ++k) v["telling"].push_back(N(k) + " -> " + N(telling(k)));
    return v;
}

}  // namespace fa01_f

namespace fa01_check {

namespace db = worldgen::db;
using p508_check::I;
using p508_check::null_at;
using p508_check::Row;
using p508_check::S;
inline std::string n(std::int64_t v) { return std::to_string(v); }

// The rows of a world file: the generic reader plus region_control and the events' end years.
struct World {
    p508_check::World base;
    std::vector<Row> rc;
    std::map<std::int64_t, std::int64_t> end_of;   // event -> end_year
    std::vector<const Row*> vassal;                // relation rows of kind vassal, key order

    [[nodiscard]] std::string key(std::int64_t e) const { return base.kind_of(e); }
    [[nodiscard]] std::int64_t one(std::int64_t e, const std::string& r) const { return base.one(e, r); }
    [[nodiscard]] std::int64_t val(std::int64_t e, const std::string& k) const { return base.v(e, k); }
    [[nodiscard]] std::vector<std::int64_t> of(const std::string& k) const { return base.of(k); }
    [[nodiscard]] std::int64_t year(std::int64_t e) const { return base.year(e); }
    [[nodiscard]] std::vector<std::int64_t> causes(std::int64_t e) const {
        const auto it = base.ev.find(e);
        return it == base.ev.end() ? std::vector<std::int64_t>{} : it->second.causes;
    }
    [[nodiscard]] bool cites(std::int64_t e, std::int64_t c) const {
        const auto cs = causes(e);
        return std::find(cs.begin(), cs.end(), c) != cs.end();
    }
    [[nodiscard]] std::int64_t ending(std::int64_t c) const {
        const auto it = base.civ.find(c);
        return it == base.civ.end() ? 0 : I(*it->second, 9);
    }
    [[nodiscard]] std::optional<std::int64_t> ended_year(std::int64_t c) const {
        const auto it = base.civ.find(c);
        if (it == base.civ.end() || null_at(*it->second, 8)) return std::nullopt;
        return I(*it->second, 8);
    }
    [[nodiscard]] std::string name(std::int64_t c) const {
        const auto it = base.civ.find(c);
        return it == base.civ.end() ? "?" : S(*it->second, 1);
    }
};
inline bool open(const Row& r) { return null_at(r, 6); }
inline std::int64_t until_or(const Row& r, std::int64_t v) { return open(r) ? v : I(r, 6); }

inline World world_of_file(const db::WorldReader& r) {
    World w;
    w.base = p508_check::world_of_file(r);
    auto rc = r.table_rows("region_control");
    REQUIRE_MESSAGE(rc.ok(), "cannot read table region_control");
    w.rc = std::move(rc).value();
    // Reading T-R11 (amended at the replay): an event of a quiet phase (kind 2) is bounded by its phase's end year,
    // since a quiet step's dues run to the step's last year and the rows do not show the step.
    for (const Row& e : w.base.rows("event")) {
        const auto ph = w.base.phase.find(I(e, 4));
        const bool quiet = ph != w.base.phase.end() && I(*ph->second, 2) == 2;
        w.end_of[I(e, 0)] = quiet ? I(*ph->second, 4) : I(e, 2);
    }
    for (const Row& x : w.base.rows("relation")) {
        if (S(x, 4) == "vassal") w.vassal.push_back(&x);
    }
    return w;
}
inline World rows_of(const std::string& path) {
    const db::WorldReader r = chrono_test::open_world(path);
    return world_of_file(r);
}

inline const Row* bond_in_year(const World& w, std::int64_t v, std::int64_t o, std::int64_t y) {
    for (const Row* r : w.vassal) {
        if (I(*r, 1) == v && I(*r, 3) == o && I(*r, 5) <= y && (open(*r) || y <= I(*r, 6))) return r;
    }
    return nullptr;
}
inline bool in_force_at_event(const Row& r, std::int64_t x) { return I(r, 7) < x && (I(r, 8) == 0 || I(r, 8) > x); }
inline std::int64_t claim_of(const World& w, std::int64_t wd) {
    for (const std::int64_t c : w.causes(wd)) {
        if (w.key(c) == "claim" || w.key(c) == "claim_settlements") return c;
    }
    return 0;
}
inline std::int64_t rebellion_of_war(const World& w, std::int64_t wd) {
    const std::int64_t cl = claim_of(w, wd);
    if (cl == 0) return 0;
    for (const std::int64_t c : w.causes(cl)) {
        if (w.key(c) == "vassal_rebelled") return c;
    }
    return 0;
}
// Reading T-R29: an ending cites the war's last event (P3-06 7.7), not its declaration, so a war and its ending are
// joined by the principal `war` row (since_event the war_declared, until_event the ending).
inline std::int64_t war_ending(const World& w, std::int64_t wd) {
    for (const Row& r : w.base.rows("relation")) {
        if (S(r, 4) != "war" || I(r, 7) != wd || null_at(r, 6)) continue;
        const std::string k = w.key(I(r, 8));
        return k == "peace" || k == "war_won" || k == "truce" ? I(r, 8) : 0;
    }
    return 0;
}
inline std::int64_t war_of_ending(const World& w, std::int64_t e) {
    for (const Row& r : w.base.rows("relation")) {
        if (S(r, 4) == "war" && !null_at(r, 6) && I(r, 8) == e && w.key(I(r, 7)) == "war_declared") return I(r, 7);
    }
    return 0;
}
inline std::int64_t ending_winner(const World& w, std::int64_t e) {
    return w.key(e) == "peace" || w.key(e) == "war_won" ? w.one(e, "winner") : 0;
}
inline bool is_deed_v13(const std::string& k) {
    return k == "artifact_corrupted" || k == "artifact_cast_out" || k == "vassal_submitted" || k == "vassal_rebelled" ||
           k == "vassal_freed" || k == "vassal_absorbed" || k == "order_founded";   // FA-04 lead ruling L-O7: 136
}

// 15.2 V1 to V13 (reading T-R9: events in id order, then the vassal rows in key order), every message in full.
inline std::vector<std::string> reader_problems(const World& w) {
    std::vector<std::string> out;
    for (const auto& [e, ev] : w.base.ev) {
        const std::string k = w.key(e);
        const std::string pre = "corrupt table 'event': row " + n(e) + ": ";
        if (k == "vassal_submitted") {   // V4
            const std::int64_t h = w.val(e, "how"), v = w.one(e, "vassal"), o = w.one(e, "overlord");
            std::int64_t rows = 0;
            for (const Row* r : w.vassal) rows += I(*r, 7) == e ? 1 : 0;
            bool ok = rows == 1;
            bool cause = false;
            for (const std::int64_t c : w.causes(e)) {
                const std::string ck = w.key(c);
                if (h == 0 && (ck == "peace" || ck == "war_won") && w.one(c, "loser") == v && w.one(c, "winner") == o) cause = true;
                if (h == 1 && (ck == "claim" || ck == "claim_settlements") && w.one(c, "claimant") == o &&
                    w.one(c, "holder") == v) {
                    cause = true;
                }
            }
            if (!(ok && cause)) out.push_back(pre + "vassal_submitted how " + n(h) + " and its cause disagree");
        }
        if (k == "vassal_tribute" || k == "vassal_joined_war" || k == "vassal_refused" || k == "vassal_rebelled" ||
            k == "overlord_defended") {   // V5
            const std::int64_t v = k == "vassal_rebelled" ? w.one(e, "rebel") : k == "vassal_tribute" ? w.one(e, "payer")
                                                                                                    : w.one(e, "vassal");
            const std::int64_t o = k == "vassal_tribute" ? w.one(e, "payee") : w.one(e, "overlord");
            if (bond_in_year(w, v, o, ev.year) == nullptr) out.push_back(pre + k + " outside a bond");
        }
        if (k == "vassal_tribute") {   // V6
            const std::int64_t f = w.val(e, "forfeit"), per = w.val(e, "periods");
            const std::int64_t v = w.one(e, "payer"), o = w.one(e, "payee");
            const Row* b = bond_in_year(w, v, o, ev.year);
            bool ok = false;
            if (f == 0) {
                ok = per >= 1 && b != nullptr && w.cites(e, I(*b, 7));
            } else {
                for (const std::int64_t c : w.causes(e)) {
                    if (w.key(c) == "vassal_refused" && w.val(c, "counted") == 1 && w.one(c, "vassal") == v &&
                        w.one(c, "overlord") == o) {
                        ok = per == 0;
                    }
                }
            }
            if (!ok) out.push_back(pre + "vassal_tribute forfeit " + n(f) + " and its cause disagree");
        }
        if (k == "vassal_joined_war" || k == "vassal_refused" || k == "overlord_defended") {   // V7
            const std::int64_t enemy = w.one(e, "enemy");
            const std::int64_t prin = k == "overlord_defended" ? w.one(e, "vassal") : w.one(e, "overlord");
            bool ok = false;
            for (const std::int64_t c : w.causes(e)) {
                if (w.key(c) != "war_declared") continue;
                const std::int64_t a = w.one(c, "attacker"), d = w.one(c, "defender");
                if (!((a == prin && d == enemy) || (a == enemy && d == prin))) continue;
                ok = true;
                if (k == "vassal_joined_war" && ((w.val(e, "side") == 0) != (d == prin))) ok = false;
            }
            if (!ok) out.push_back(pre + k + " does not follow its war");
        }
        if (k == "vassal_rebelled") {   // V8
            const std::int64_t v = w.one(e, "rebel"), o = w.one(e, "overlord");
            bool ok = false;
            for (const char* ck : {"claim", "claim_settlements"}) {
                for (const std::int64_t c : w.of(ck)) {
                    if (!w.cites(c, e) || w.one(c, "claimant") != v || w.one(c, "holder") != o || w.year(c) != ev.year) continue;
                    for (const std::int64_t d : w.of("war_declared")) {
                        if (w.cites(d, c) && w.one(d, "attacker") == v) ok = true;
                    }
                }
            }
            if (!ok) out.push_back(pre + "vassal_rebelled without its war");
        }
        if (k == "vassal_freed") {   // V9
            const std::int64_t h = w.val(e, "how"), v = w.one(e, "vassal"), o = w.one(e, "overlord");
            bool ok = true;
            if (h == 0 || h == 1) {
                ok = false;
                for (const std::int64_t c : w.causes(e)) {
                    const std::string ck = w.key(c);
                    if (ck == "peace" || ck == "war_won" || ck == "truce") {
                        const std::int64_t wd = war_of_ending(w, c);
                        const std::int64_t r = wd != 0 ? rebellion_of_war(w, wd) : 0;
                        if (r != 0 && w.one(r, "rebel") == v && w.one(r, "overlord") == o) ok = true;
                    }
                    if (h == 0 && ck == "civ_conquered" && w.one(c, "civilization") == o && w.one(c, "conqueror") == v) ok = true;
                }
            } else if (h == 2) {
                ok = w.ending(o) != 0 && w.cites(e, w.ending(o));
            } else if (h == 3) {
                ok = false;
                for (const std::int64_t c : w.causes(e)) {
                    if (w.key(c) == "vassal_submitted" && w.one(c, "vassal") == o) ok = true;
                }
            }
            if (!ok) out.push_back(pre + "vassal_freed how " + n(h) + " and its cause disagree");
        }
        if (k == "vassal_absorbed" && w.ending(w.one(e, "vassal")) != e) {   // V10
            out.push_back(pre + "vassal_absorbed is not the vassal's end");
        }
        if (k == "settlements_ceded") {   // V11
            bool ok = false;
            for (const std::int64_t c : w.causes(e)) {
                const std::string ck = w.key(c);
                if (ck == "peace" || ck == "war_won" || ck == "vassal_submitted" || ck == "vassal_refused") ok = true;
            }
            if (!ok) out.push_back(pre + "settlements_ceded without its cause");
        }
        if (k == "region_renamed") {   // V12
            const std::int64_t r = w.val(e, "rule");
            if (r != -999999 && (r < 1 || r > 8)) out.push_back(pre + "value rule " + n(r) + " outside 1 to 8");
        }
        if (k == "blight") {
            const std::int64_t s = w.val(e, "strength");
            if (s != -999999 && (s < 1 || s > 3)) out.push_back(pre + "value strength " + n(s) + " outside 1 to 3");
        }
        if (k == "figure_died" && w.val(e, "how") != 2) {   // V13
            for (const std::int64_t c : w.causes(e)) {
                if (is_deed_v13(w.key(c))) {
                    out.push_back(pre + "figure_died cites a deed of its life");
                    break;
                }
            }
        }
    }
    const std::int64_t E = w.base.end_year;
    for (const Row* rp : w.vassal) {
        const Row& r = *rp;
        const std::string rk = "corrupt table 'relation': row (" + n(I(r, 0)) + ", " + n(I(r, 1)) + ", " + n(I(r, 2)) +
                               ", " + n(I(r, 3)) + ", " + S(r, 4) + ", " + n(I(r, 5)) + "): ";
        const std::int64_t s = I(r, 7);
        if (!(I(r, 0) == 3 && I(r, 2) == 3 && I(r, 1) != I(r, 3) && w.key(s) == "vassal_submitted" && w.year(s) == I(r, 5) &&
              w.one(s, "vassal") == I(r, 1) && w.one(s, "overlord") == I(r, 3))) {
            out.push_back(rk + "vassal since_event " + n(s) + " is not a vassal_submitted of the pair");
        }
        if (!open(r)) {
            const std::int64_t u = I(r, 8);
            const std::string ku = w.key(u);
            const bool ok = ((ku == "vassal_freed" || ku == "vassal_absorbed") && w.one(u, "vassal") == I(r, 1) &&
                             w.one(u, "overlord") == I(r, 3)) ||
                            u == w.ending(I(r, 1)) || u == w.ending(I(r, 3));
            if (!ok) out.push_back(rk + "vassal until_event " + n(u) + " does not end the bond");
        }
        const std::int64_t c = I(r, 1), hi = until_or(r, E + 1);
        for (const Row* q : w.vassal) {
            if (q == rp || I(*q, 5) < I(r, 5)) continue;
            const std::int64_t y = std::max(I(r, 5), I(*q, 5));
            if (y < std::min(hi, until_or(*q, E + 1)) && (I(*q, 1) == c || I(*q, 3) == c)) {
                out.push_back(rk + "vassal rows overlap for c" + n(c) + " in " + n(y));
                break;
            }
        }
    }
    return out;
}

struct Tuning {
    std::int64_t tribute_years = 50, defiance_max = 0, rebel_bar_years = 0, strong = -1, great = -1;
};
inline Tuning tuning_of(const worldgen::data::ContentSet& c) {
    Tuning t;
    t.tribute_years = p511api::tuning_or(c, "vassalage", "tribute_years", t.tribute_years);
    t.defiance_max = p511api::tuning_or(c, "vassalage", "defiance_max", 0);
    t.rebel_bar_years = p511api::tuning_or(c, "vassalage", "rebel_bar_years", 0);
    t.strong = p511api::tuning_or(c, "figures", "blight_strong_dead", -1);
    t.great = p511api::tuning_or(c, "figures", "blight_great_dead", -1);
    return t;
}

// 18 on rows: invariants 1, 2, 3, 5, 6 (T-R11), 7 (defiance count and the answer in the declaration's year), 8, 9,
// 10, 12, 13.
inline std::vector<std::string> violations(const World& w, const Tuning& t) {
    std::vector<std::string> out;
    const std::int64_t E = w.base.end_year;
    for (const Row* r : w.vassal) {   // 1
        for (const Row* q : w.vassal) {
            if (q == r) continue;
            const std::int64_t y = std::max(I(*r, 5), I(*q, 5));
            if (y < std::min(until_or(*r, E + 1), until_or(*q, E + 1)) && (I(*q, 1) == I(*r, 1) || I(*q, 3) == I(*r, 1))) {
                out.push_back("1: c" + n(I(*r, 1)) + " under c" + n(I(*r, 3)) + " overlaps another bond in " + n(y));
                break;
            }
        }
    }
    for (const Row* r : w.vassal) {   // 2
        if (w.key(I(*r, 7)) != "vassal_submitted") out.push_back("2: row " + n(I(*r, 1)) + "-" + n(I(*r, 3)) + " opened by e" + n(I(*r, 7)));
        const std::int64_t u = I(*r, 8);
        if (!open(*r) && !(w.key(u) == "vassal_freed" || w.key(u) == "vassal_absorbed" || u == w.ending(I(*r, 1)) ||
                           u == w.ending(I(*r, 3)))) {
            out.push_back("2: row " + n(I(*r, 1)) + "-" + n(I(*r, 3)) + " closed by e" + n(u));
        }
        for (const std::int64_t c : {I(*r, 1), I(*r, 3)}) {
            const auto ey = w.ended_year(c);
            if (ey && (open(*r) || I(*r, 6) > *ey + 1)) out.push_back("2: row in force after c" + n(c) + " ended");
        }
    }
    // 3
    for (const char* kk : {"war_declared", "claim", "claim_settlements"}) {
        for (const std::int64_t x : w.of(kk)) {
            const bool wd = std::string(kk) == "war_declared";
            const std::int64_t a = wd ? w.one(x, "attacker") : w.one(x, "claimant");
            const std::int64_t b = wd ? w.one(x, "defender") : w.one(x, "holder");
            std::int64_t reb = wd ? rebellion_of_war(w, x) : 0;
            if (!wd) {
                for (const std::int64_t c : w.causes(x)) {
                    if (w.key(c) == "vassal_rebelled") reb = c;
                }
            }
            fa01_f::Ov ov;
            for (const Row* r : w.vassal) {
                if (in_force_at_event(*r, x)) ov[I(*r, 1)] = I(*r, 3);
            }
            const auto allied = [&](std::int64_t p, std::int64_t q) {
                for (const Row& r : w.base.rows("relation")) {
                    if (S(r, 4) == "alliance" && I(r, 1) == std::min(p, q) && I(r, 3) == std::max(p, q) &&
                        in_force_at_event(r, x)) {
                        return true;
                    }
                }
                return false;
            };
            if (fa01_f::bound(ov, allied, a, b)) {
                const bool rebel = reb != 0 && ((w.one(reb, "rebel") == a && w.one(reb, "overlord") == b) ||
                                                (w.one(reb, "rebel") == b && w.one(reb, "overlord") == a));
                if (!rebel) out.push_back("3: " + std::string(kk) + " e" + n(x) + " names a bound pair");
            }
        }
    }
    for (const std::int64_t e : w.of("vassal_submitted")) {   // 5
        std::int64_t k = 0;
        for (const std::int64_t x : w.of("settlements_ceded")) {
            if (!w.cites(x, e)) continue;
            ++k;
            if (w.year(x) != w.year(e) || w.one(x, "from") != w.one(e, "vassal") || w.one(x, "to") != w.one(e, "overlord")) {
                out.push_back("5: e" + n(e) + "'s kind 40 e" + n(x));
            }
            for (const Row& rc : w.rc) {
                if (I(rc, 4) == x) out.push_back("5: e" + n(e) + "'s kind 40 moves a region");
            }
        }
        if (k > 1) out.push_back("5: e" + n(e) + " cited by " + n(k) + " kind 40");
    }
    for (const Row* r : w.vassal) {   // 6 and 7
        std::int64_t K = 0, counted = 0;
        for (const std::int64_t x : w.of("vassal_tribute")) {
            if (!w.cites(x, I(*r, 7)) || w.val(x, "forfeit") != 0) continue;
            K += w.val(x, "periods");
            if (I(*r, 5) + K * t.tribute_years > w.end_of.at(x)) out.push_back("6: e" + n(x) + "'s periods run past its year");
        }
        // FA-01a 7.4 (validation F4, reading T-9 of docs/reviews/fa-01a-tests-notes.md): the count runs from the
        // last reset the rows show: the bond's 121, the refusal of the last defiant town, the end of a lost
        // rebellion of the bond (FA-01 5.3); a cession is right when that count is a multiple of defiance_max.
        std::int64_t reset = I(*r, 7);
        for (const std::int64_t x : w.of("vassal_refused")) {
            if (!w.cites(x, I(*r, 7)) || w.val(x, "counted") != 1) continue;
            for (const std::int64_t e : w.of("vassal_rebelled")) {
                if (w.one(e, "rebel") != I(*r, 1) || w.one(e, "overlord") != I(*r, 3) || !(I(*r, 7) < e && e < x)) continue;
                for (const std::int64_t d : w.of("war_declared")) {
                    if (rebellion_of_war(w, d) != e) continue;
                    const std::int64_t end = war_ending(w, d);
                    if (end != 0 && end < x && ending_winner(w, end) == I(*r, 3) && end > reset) {
                        reset = end;
                        counted = 0;
                    }
                }
            }
            ++counted;
            bool ceded = false;
            for (const std::int64_t z : w.of("settlements_ceded")) {
                if (!w.cites(z, x)) continue;
                ceded = true;
                if (t.defiance_max == 0 || counted % t.defiance_max != 0) {
                    out.push_back("7: kind 40 e" + n(z) + " cites refusal e" + n(x) + " at count " + n(counted));
                }
            }
            if (ceded) {
                reset = x;
                counted = 0;
            }
        }
    }
    for (const char* kk : {"vassal_joined_war", "vassal_refused", "overlord_defended"}) {   // 7: the answer's year
        for (const std::int64_t x : w.of(kk)) {
            for (const std::int64_t c : w.causes(x)) {
                if (w.key(c) == "war_declared" && w.year(c) != w.year(x)) {
                    out.push_back("7: " + std::string(kk) + " e" + n(x) + " answers e" + n(c) + " of another year");
                }
            }
        }
    }
    for (const std::int64_t e : w.of("vassal_rebelled")) {   // 8 and 9
        const std::int64_t v = w.one(e, "rebel"), o = w.one(e, "overlord");
        std::vector<std::int64_t> wds;
        for (const std::int64_t d : w.of("war_declared")) {
            if (rebellion_of_war(w, d) == e) wds.push_back(d);
        }
        if (wds.size() != 1U || w.year(wds[0]) != w.year(e) || w.one(wds[0], "attacker") != v) {
            out.push_back("8: e" + n(e) + " has no war of its own");
            continue;
        }
        const std::int64_t end = war_ending(w, wds[0]);
        if (end == 0) continue;
        const std::int64_t win = ending_winner(w, end);
        // the pair's 126 only (another bond's 126 how 4 may cite the same ending as its overlord's last war end);
        // a bond that ended during the war (reading T-R26) has none
        std::vector<std::int64_t> freed;
        for (const std::int64_t z : w.of("vassal_freed")) {   // FA-01a 7.4 (validation F5): how 0 and 1 only
            if (w.cites(z, end) && w.one(z, "vassal") == v && w.one(z, "overlord") == o &&
                (w.val(z, "how") == 0 || w.val(z, "how") == 1)) {
                freed.push_back(z);
            }
        }
        bool held = false;
        for (const Row* r : w.vassal) {
            if (I(*r, 1) == v && I(*r, 3) == o && I(*r, 7) < e && (open(*r) || I(*r, 8) >= end)) held = true;
        }
        if (!held) continue;
        if (w.key(end) == "truce" || win == v) {
            if (freed.size() != 1U || w.val(freed[0], "how") != (w.key(end) == "truce" ? 1 : 0)) {
                out.push_back("8: e" + n(e) + "'s ending does not free the rebel");
            }
            for (const auto& [z, zev] : w.base.ev) {
                const std::string zk = w.key(z);
                if ((zk == "region_ceded" || zk == "tribute" || zk == "settlements_ceded") && w.cites(z, end)) {
                    out.push_back("8: e" + n(e) + "'s ending writes a cost e" + n(z));
                }
            }
        } else if (win == o) {
            if (!freed.empty()) out.push_back("8: e" + n(e) + " lost but frees the rebel");
            const Row* b = bond_in_year(w, v, o, w.year(e));
            for (const std::int64_t e2 : w.of("vassal_rebelled")) {   // 9
                if (e2 > e && w.one(e2, "rebel") == v && w.one(e2, "overlord") == o && bond_in_year(w, v, o, w.year(e2)) == b &&
                    w.year(e2) < w.year(end) + t.rebel_bar_years) {
                    out.push_back("9: e" + n(e2) + " before the bar");
                }
            }
        }
    }
    for (const std::int64_t e : w.of("vassal_absorbed")) {   // 10
        const std::int64_t v = w.one(e, "vassal");
        for (const auto& [sid, s] : w.base.stl) {
            if (I(*s, 8) == v && null_at(*s, 12)) out.push_back("10: settlement " + n(sid) + " of absorbed c" + n(v) + " stands");
        }
        for (const Row& rc : w.rc) {
            if (I(rc, 3) == v && null_at(rc, 2)) out.push_back("10: region " + n(I(rc, 0)) + " still held by c" + n(v));
        }
    }
    for (const std::int64_t e : w.of("region_renamed")) {   // 12
        const std::int64_t r = w.val(e, "rule");
        if (r < 1 || r > 8) out.push_back("12: region_renamed e" + n(e) + " rule " + n(r));
    }
    if (t.strong >= 0 && t.great >= 0) {
        for (const std::int64_t e : w.of("blight")) {
            if (w.val(e, "strength") != fa01_f::strength(w.val(e, "dead"), t.strong, t.great)) {
                out.push_back("12: blight e" + n(e) + " strength " + n(w.val(e, "strength")));
            }
        }
    }
    for (const std::int64_t e : w.of("figure_died")) {   // 13
        if (w.val(e, "how") == 2) continue;
        for (const std::int64_t c : w.causes(e)) {
            if (is_deed_v13(w.key(c))) out.push_back("13: figure_died e" + n(e) + " cites a deed of its life");
        }
    }
    return out;
}

// 16.1's stats from rows (T-R5, T-R7, T-R12), in order; values as the report prints them.
inline std::vector<std::pair<std::string, std::string>> stats(const World& w) {
    const auto count = [&](const std::string& k, const std::string& vk, std::int64_t v) {
        std::int64_t c = 0;
        for (const std::int64_t e : w.of(k)) c += w.val(e, vk) == v ? 1 : 0;
        return c;
    };
    std::int64_t people = 0, open_rows = 0, lost = 0, ends = 0, c40s = 0, c40d = 0;
    for (const std::int64_t e : w.of("vassal_tribute")) people += w.val(e, "forfeit") == 0 ? w.val(e, "people") : 0;
    for (const Row* r : w.vassal) open_rows += open(*r) ? 1 : 0;
    // Lead ruling L-V12, as the reference's rebellion_outcome (FA-01a integration: the earlier count took only a peace
    // or war_won of the overlord as lost and the 126 how 0 and 1 as won and truce, so a rebel conquered or ended, a
    // search_abandoned and a truce whose bond had already ended were miscounted).
    std::int64_t won = 0, truce = 0;
    for (const std::int64_t d : w.of("war_declared")) {
        const std::int64_t rb = rebellion_of_war(w, d);
        if (rb == 0) continue;
        const std::int64_t v = w.one(rb, "rebel"), o = w.one(rb, "overlord");
        std::string outcome = "lost";   // a rebellion without its war (never in a checked world)
        for (const Row& r : w.base.rows("relation")) {
            if (S(r, 4) != "war" || I(r, 7) != d || I(r, 1) != v || I(r, 3) != o) continue;
            if (null_at(r, 6)) {
                outcome = "open";
                break;
            }
            const std::int64_t u = I(r, 8);
            const std::string k = w.key(u);
            if (k == "peace" || k == "war_won") {
                outcome = w.one(u, "winner") == v ? "won" : "lost";
            } else if (k == "truce") {
                outcome = "truce";
            } else if (k == "civ_conquered" || k == "civ_ended") {
                if (w.one(u, "civilization") != o) {
                    outcome = "lost";
                } else {
                    outcome = k == "civ_conquered" && w.one(u, "conqueror") == v ? "won" : "";
                }
            } else {
                outcome = "lost";
            }
            break;
        }
        won += outcome == "won" ? 1 : 0;
        truce += outcome == "truce" ? 1 : 0;
        lost += outcome == "lost" ? 1 : 0;
    }
    for (const char* k : {"peace", "war_won"}) {
        for (const std::int64_t e : w.of(k)) {
            const std::int64_t wd = war_of_ending(w, e);
            ends += wd != 0 && rebellion_of_war(w, wd) != 0 ? 0 : 1;
        }
    }
    for (const std::int64_t x : w.of("settlements_ceded")) {
        for (const std::int64_t c : w.causes(x)) {
            c40s += w.key(c) == "vassal_submitted" ? 1 : 0;
            c40d += w.key(c) == "vassal_refused" ? 1 : 0;
        }
    }
    std::int64_t bl[3] = {0, 0, 0};
    for (const std::int64_t e : w.of("blight")) {
        const std::int64_t s = w.val(e, "strength");
        if (s >= 1 && s <= 3) ++bl[static_cast<std::size_t>(s - 1)];
    }
    const std::int64_t sub_war = count("vassal_submitted", "how", 0);
    const auto N = [](std::int64_t v) { return std::to_string(v); };
    return {{"vassal_submissions", N(static_cast<std::int64_t>(w.of("vassal_submitted").size()))},
            {"vassal_submissions_war", N(sub_war)},
            {"vassal_submissions_threat", N(count("vassal_submitted", "how", 1))},
            {"vassal_bonds_at_end", N(open_rows)},
            {"vassal_tribute_events", N(count("vassal_tribute", "forfeit", 0))},
            {"vassal_tribute_people", N(people)},
            {"vassal_forfeits", N(count("vassal_tribute", "forfeit", 1))},
            {"vassal_calls_joined", N(static_cast<std::int64_t>(w.of("vassal_joined_war").size()))},
            {"vassal_calls_refused", N(static_cast<std::int64_t>(w.of("vassal_refused").size()))},
            {"vassal_calls_excused", N(count("vassal_refused", "counted", 0))},
            {"overlords_defended", N(static_cast<std::int64_t>(w.of("overlord_defended").size()))},
            {"rebellions", N(static_cast<std::int64_t>(w.of("vassal_rebelled").size()))},
            {"rebellions_won", N(won)},
            {"rebellions_truce", N(truce)},
            {"rebellions_lost", N(lost)},
            {"vassals_freed_fall", N(count("vassal_freed", "how", 2))},
            {"vassals_freed_submission", N(count("vassal_freed", "how", 3))},
            {"vassals_freed_weak", N(count("vassal_freed", "how", 4))},
            {"vassals_released", N(count("vassal_freed", "how", 5))},
            {"vassals_let_go", N(count("vassal_freed", "how", 6))},
            {"vassals_absorbed", N(static_cast<std::int64_t>(w.of("vassal_absorbed").size()))},
            {"settlements_ceded_submission", N(c40s)},
            {"settlements_ceded_defiance", N(c40d)},
            {"wars_ended_in_submission_permille", ends == 0 ? std::string("-") : N(sub_war * 1000 / ends)},
            {"blights_by_strength", N(bl[0]) + "/" + N(bl[1]) + "/" + N(bl[2])}};
}

}  // namespace fa01_check
