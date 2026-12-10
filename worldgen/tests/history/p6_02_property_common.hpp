#pragma once

// P6-02 (docs/specs/p6-02-roads-passes-sea.md r2) 19.2 item 13: the checks every property world of the four parts
// and the two slow suites runs: both readers accept the world (13.2), the port's R1 to R13 find nothing, the row
// invariants of 16 hold (items 1, 3, 5, 7a in its property form, 8 on shipped worlds, I0 on zero), and every
// invariant of P5-02 to FA-05 holds as amended (16 item 10: FA-05's property check with its earlier stages).

#include <cstdint>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "fa_05_checks.hpp"
#include "p3_04_engine_api.hpp"
#include "p6_02_checks.hpp"
#include "worldgen/history/digest.hpp"

namespace p602_prop {

using p508_check::I;
using p508_check::S;
using std::int64_t;

// race id -> gate_defense_permille of the content's race records (absent = 0, 10.2)
inline std::map<int64_t, int64_t> gate_races(const p602_check::World& W, const worldgen::data::ContentSet& content) {
    std::map<std::string, int64_t> by_key;
    for (const worldgen::data::KindContent& k : content.kinds) {
        if (k.kind != "race") continue;
        for (const worldgen::data::Definition& d : k.definitions) {
            const worldgen::data::Value* v = d.record.find("gate_defense_permille");
            by_key[d.id] = v == nullptr ? 0 : v->as_int();
        }
    }
    std::map<int64_t, int64_t> out;
    for (const auto& [id, r] : W.f.x.race) out[id] = by_key.count(S(*r, 1)) != 0U ? by_key.at(S(*r, 1)) : 0;
    return out;
}

// The witnesses a world holds (19.4: the fixtures must show every path somewhere in their seeds).
inline std::set<std::string> witnesses(const p602_check::World& W) {
    std::set<std::string> s;
    for (const int64_t e : W.of("road_built")) {
        s.insert("142");
        s.insert("142 motive " + std::to_string(W.val(e, "motive").value_or(0)));
        s.insert("142 works " + std::to_string(W.val(e, "works").value_or(0)));
    }
    for (const int64_t e : W.of("pass_improved")) {
        s.insert("143");
        if (W.val(e, "capped") == 1) s.insert("143 capped");
    }
    for (const int64_t e : W.of("harbour_built")) s.insert("144 motive " + std::to_string(W.val(e, "motive").value_or(0)));
    for (const int64_t e : W.of("voyage")) s.insert(W.val(e, "peopled") == 1 ? "145 peopled" : "145 empty");
    for (const int64_t e : W.of("landfall")) {
        (void)e;
        s.insert("146");
    }
    for (const int64_t e : W.of("sea_route_opened")) {
        (void)e;
        s.insert("147");
    }
    for (const int64_t e : W.of("road_abandoned")) {
        s.insert("148 reason " + std::to_string(W.val(e, "reason").value_or(-1)) + " way " +
                 std::to_string(W.val(e, "way").value_or(-1)));
    }
    std::set<int64_t> forced;
    for (const char* k : {"battle", "allied_battle", "battle_led"}) {
        for (const int64_t e : W.of(k)) {
            if (W.val(e, "landing") == 1) s.insert("landing");
            const int64_t g = W.val(e, "gate").value_or(0);
            if (g > 0) s.insert("gate " + std::to_string(g));
            if (g == 3 || g == 4) forced.insert(e);
        }
    }
    for (const int64_t e : W.of("siege")) {
        for (const int64_t c : W.causes(e)) {
            if (forced.count(c) != 0U) s.insert("siege after a forced gate");
        }
    }
    for (const char* k : {"became_village", "became_town", "became_city"}) {
        for (const int64_t e : W.of(k)) {
            for (const int64_t c : W.causes(e)) {
                if (W.key(c) == "road_built" || W.key(c) == "sea_route_opened") s.insert("promotion by a route");
            }
        }
    }
    return s;
}
inline std::string joined(const std::set<std::string>& s) {
    std::string out;
    for (const std::string& x : s) out += " [" + x + "]";
    return out;
}

inline p602_check::World check_world(const std::string& path, const worldgen::data::ContentSet& content,
                                     const std::string& tuning, const std::string& label, bool earlier = true) {
    CAPTURE(label);
    (void)fa05_prop::check_world(path, content, label, earlier, tuning == "shipped");   // 16 item 10
    const worldgen::db::WorldReader r = chrono_test::open_world(path);
    const auto ve = eng::view_error(r);
    CHECK_MESSAGE(!ve.has_value(), (ve ? ve->message : std::string()));
    CHECK(worldgen::history::read_history_tables(r).ok());
    p602_check::World W = p602_check::rows_of(path);
    CHECK(p602_check::reader_problems(W) == std::vector<std::string>{});
    const auto t = p602api::tuning_of(content);
    CHECK(p602_check::violations(W, t, tuning == "shipped", gate_races(W, content)) == std::vector<std::string>{});
    MESSAGE(label << ":" << joined(witnesses(W)));
    return W;
}

}  // namespace p602_prop
