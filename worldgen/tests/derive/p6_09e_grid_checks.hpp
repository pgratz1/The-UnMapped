#pragma once

// P6-09e: what the two unit suites share (docs/specs/p6-09e-matter-sides.md r2, 24): the comparison of the engine's
// lines on a grid of grids-sides.txt with the golden's, and the score of a candidate recomputed from its printed terms.
//
// Written in part 1 with no build; compiled and run in part 2 (docs/reviews/p6-09e-tests-notes.md).

#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_09e_api.hpp"

namespace p609e_grid {

using namespace p609e_f;

inline std::string all(const std::vector<std::string>& ms) {
    std::string s;
    for (const auto& m : ms) s += "\n  " + m;
    return s;
}
// a `cand` line up to its score (17 gives the candidate seam "every candidate with its score, in the total order")
inline std::string cut(const std::string& l) {
    if (l.rfind("cand ", 0) != 0 && l.rfind("relaxed cand ", 0) != 0) return l;
    return l.substr(0, l.find(" heart "));
}
// Round 2 (spec r3, 24.1). The grids of round 2 in grids-sides.txt, by name: they run in their own CTest entry
// (derive_matter_p609e_r3_unit_test.cpp), not in the two unit suites of round 1.
inline bool is_r3(const std::string& name) {
    // "vplus-", "both-allied" and "dead-want" are the grids of lead rulings L-E32, L-E33 and L-E34 (tests notes part 5)
    for (const char* p : {"bar-", "k6", "parted-", "cast-out", "merge", "adv-", "voice-", "hunter-", "vplus-", "both-allied", "dead-want"}) {
        if (name.rfind(p, 0) == 0) return true;
    }
    return false;
}
// The result lines of round 2 that show what a rule decided and that no stored column holds (the head of the round 2
// part of grids-sides.txt): as the `dark` lines they are the reference's own and are left out of the comparison with
// the engine. What they say is held against the stored lines of the same grid in derive_matter_p609e_r3_unit_test.cpp.
inline bool r3_diagnostic(const std::string& line) {
    for (const char* p : {"colead ", "borrow ", "guard ", "bar ", "advocate ", "k6step "}) {
        const std::string q(p);
        if (line.rfind(q, 0) == 0 || line.rfind("no " + q, 0) == 0) return true;
    }
    return false;
}
inline void check_grid(const std::string& name) {
    CAPTURE(name);
    const auto gold = grid_results(name);
    REQUIRE_FALSE(gold.empty());
    const auto got = p609eapi::engine_grid_lines(name);
    REQUIRE(got.has_value());
    std::vector<std::string> want;
    for (const std::string& l : gold) {
        if (l.rfind("dark ", 0) == 0 && !got->dark) continue;   // the DARK step is not stored (see p6_09e_api.hpp)
        if (r3_diagnostic(l)) continue;
        want.push_back(cut(l));
    }
    for (std::size_t k = 0; k < std::min(want.size(), got->lines.size()); ++k) {   // the first difference, readable
        if (want[k] != got->lines[k]) {
            FAIL_CHECK(name << ": first difference at line " << k << ":\n  want " << want[k] << "\n  have " << got->lines[k]);
            break;
        }
    }
    CHECK(got->lines == want);
    // the hand-worked lines against the engine directly (a `cand` expect is compared up to its score)
    for (const Grid& g : grids()) {
        if (g.name != name) continue;
        Grid h{g.name, {}};
        for (const std::string& e : g.expects) {
            if (!got->dark && (e.rfind("dark ", 0) == 0 || e.rfind("no dark ", 0) == 0)) continue;
            if (r3_diagnostic(e)) continue;
            h.expects.push_back(cut(e));
        }
        const auto bad = expect_problems(h, got->lines);
        CHECK_MESSAGE(bad.empty(), all(bad));
    }
}

// The tuning a grid runs under, as far as the score needs it: the golden's `field` values with the `tuning` lines of
// the grid and of the grids it is made from (read from the file; `kind key=... base=` likewise).
struct ScoreTuning {
    std::map<std::string, I64> field;
    std::map<std::string, I64> base;   // kind key -> base
};
inline const std::map<std::string, ScoreTuning>& score_tunings() {
    static const std::map<std::string, ScoreTuning> all_of = [] {
        ScoreTuning shipped;
        for (const std::string& l : with_prefix(golden(), "field ")) {
            const auto t = tokens(l);
            shipped.field[t.at(1)] = std::stoll(t.at(4));
        }
        for (const std::string& l : with_prefix(golden(), "kind ")) {
            const auto t = tokens(l);   // kind <n> <key> floor_only <f> base <b> ...
            shipped.base[t.at(2)] = std::stoll(t.at(6));
        }
        std::map<std::string, ScoreTuning> out;
        std::string cur;
        for (std::string l : file_lines(grids_path())) {
            const std::size_t hash = l.find('#');
            if (hash != std::string::npos) l.erase(hash);
            const auto t = tokens(l);
            if (t.empty()) continue;
            if (t[0] == "grid") {
                cur = t.at(1);
                out[cur] = shipped;
                for (const std::string& x : t) {
                    if (x.rfind("from=", 0) == 0) out[cur] = out.at(x.substr(5));
                }
            } else if (t[0] == "tuning") {
                for (std::size_t k = 1; k < t.size(); ++k) {
                    const std::size_t eq = t[k].find('=');
                    out[cur].field[t[k].substr(0, eq)] = std::stoll(t[k].substr(eq + 1));
                }
            } else if (t[0] == "kind") {
                std::string key;
                for (std::size_t k = 1; k < t.size(); ++k) {
                    if (t[k].rfind("key=", 0) == 0) key = t[k].substr(4);
                }
                for (std::size_t k = 1; k < t.size(); ++k) {
                    if (t[k].rfind("base=", 0) == 0) out[cur].base[key] = std::stoll(t[k].substr(5));
                }
            }
        }
        return out;
    }();
    return all_of;
}
// 5: S = base + min(events_cap, events_w n_e) + min(realms_cap, realms_w n_r) + min(ruins_cap, ruins_w n_u)
//        + span * span_cap div E + min(deaths_cap, n_d div deaths_div)
//        + recent_cap * max(0, recent_window_years - age) div recent_window_years + min(bonus_cap, B),
// from the `cand` line (score, B, n_e/n_r/n_u/span) and the `candx` line (dead, age) of the same candidate. E is 1000
// in every grid of grids-sides.txt.
inline std::vector<std::string> score_problems(const std::string& name) {
    std::vector<std::string> out;
    const ScoreTuning& tn = score_tunings().at(name);
    const auto f = [&](const char* k) { return tn.field.at(k); };
    const auto gold = grid_results(name);
    std::map<std::string, std::pair<I64, I64>> extra;   // "k<kind> <type>:<id>" -> (dead, age)
    for (const std::string& l : gold) {
        const auto t = tokens(l);
        if (t.at(0) == "candx") extra[t.at(1) + " " + t.at(2)] = {std::stoll(t.at(4)), std::stoll(t.at(6))};
    }
    const I64 E = 1000;
    for (const std::string& l : gold) {
        const auto t = tokens(l);   // cand k<kind> <t>:<id> state <s> score <S> heart <h> e<event> B <B> n <a/b/c/d> core ...
        if (t.at(0) != "cand") continue;
        const auto kind_line = with_prefix(golden(), "kind " + t.at(1).substr(1) + " ");
        REQUIRE(kind_line.size() == 1U);
        const I64 base = tn.base.at(tokens(kind_line[0]).at(2));
        const auto n = split(t.at(13), '/');
        const I64 n_e = std::stoll(n.at(0)), n_r = std::stoll(n.at(1)), n_u = std::stoll(n.at(2)), span = std::stoll(n.at(3));
        const I64 B = std::stoll(t.at(11));
        const auto x = extra.find(t.at(1) + " " + t.at(2));
        if (x == extra.end()) {
            out.push_back(name + ": no candx line for " + t.at(1) + " " + t.at(2));
            continue;
        }
        const I64 dead = x->second.first, age = x->second.second;
        const I64 S = base + std::min(f("events_cap"), f("events_w") * n_e) + std::min(f("realms_cap"), f("realms_w") * n_r) +
                      std::min(f("ruins_cap"), f("ruins_w") * n_u) + span * f("span_cap") / E +
                      std::min(f("deaths_cap"), dead / f("deaths_div")) +
                      f("recent_cap") * std::max<I64>(0, f("recent_window_years") - age) / f("recent_window_years") +
                      std::min(f("bonus_cap"), B);
        if (S != std::stoll(t.at(6))) out.push_back(name + ": " + t.at(1) + " " + t.at(2) + ": score " + t.at(6) + ", the terms give " + d(S));
    }
    return out;
}

}  // namespace p609e_grid
