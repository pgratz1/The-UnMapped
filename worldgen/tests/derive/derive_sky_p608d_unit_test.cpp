// P6-08d the sky table (docs/specs/p6-08d-sky-table.md r1), 22.1 `worldgen-tests-sky-unit`: the integer sine of 2.1 against
// the golden vectors (every day of 210, m = 25200 at the quadrant edges, negative n, large m), rdiv at +-0.5, sky_lst, the
// day table and its named days (4), the moon (4.1), and sky_tide_order (5) on hand pantheons: all 63 presence sets of the
// shipped six (level 1), a pantheon forcing level 2, one forcing level 3, 14 gods and a pantheon without a harvest god (not
// full), spread 0, p = 0, 1, 2 and 6, the spread filter and the fill (the golden's tides and kinds), and the SKY_* constants.
//
// The port (p6_08d_checks.hpp) is checked against the golden now; the engine (through p6_08d_api.hpp) after integration.
// Asterism choice, loose-star drops and field stars are checked on whole worlds in the golden test (the world cases hold
// every god's asterism and the sky-field case 300 field stars), and the data checks in derive_sky_p608d_test.cpp.

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_08d_api.hpp"

namespace {

using namespace p608d_f;
using p608dapi::HGod;
using p608dapi::HRace;

// The shipped pantheon as chronology writes it (ids, camps, domains, races of every shipped world; the reference reads
// them from a 0.57.0 world and the golden test checks them against a generated world).
std::vector<HGod> shipped_gods() {
    return {{1, 0, 1, 1}, {2, 2, 1, 2}, {3, 1, 1, 3}, {4, 0, 1, 4}, {5, 1, 1, 5}, {6, 2, 1, 6}, {7, 2, 2, 0}, {8, 1, 5, 0},
            {9, 2, 3, 0}, {10, 0, 4, 0}, {11, 0, 8, 0}, {12, 0, 7, 0}, {13, 2, 9, 0}, {14, 1, 2, 0}, {15, 1, 6, 0}};
}
std::vector<HRace> shipped_races(int mask) {   // bit r-1 for race r present; awakening years ascend with race id
    const char* keys[] = {"elf", "goblin", "dwarf", "faerie", "human", "orc"};
    std::vector<HRace> out;
    for (I64 r = 1; r <= 6; ++r) {
        const bool p = (mask >> (r - 1)) & 1;
        out.push_back({r, keys[r - 1], p ? 1 : 0, p ? std::optional<I64>(100 * r) : std::nullopt});
    }
    return out;
}
struct Hand {
    std::vector<HGod> gods;
    std::vector<HRace> races;
    Tuning t;
};
Hand hand(const std::string& name) {   // the reference's hand_pantheons()
    Hand h{shipped_gods(), shipped_races(63), shipped_tuning()};
    if (name == "level2" || name == "level3") {
        h.gods = {{1, 0, 1, 1}, {2, 2, 1, 2}, {3, 0, 1, 3}, {4, 2, 1, 4}, {5, name == "level3" ? 2 : 0, 1, 5}, {6, 0, 4, 0},
                  {7, 1, 2, 0}, {8, 2, 2, 0}, {9, 2, 3, 0}, {10, 2, 9, 0}, {11, 2, 5, 0}, {12, 2, 6, 0}, {13, 2, 7, 0}, {14, 2, 8, 0},
                  {15, 2, 8, 0}};
        h.races.clear();
        for (I64 i = 1; i <= 5; ++i) h.races.push_back({i, "r" + std::to_string(i), 1, 10 * i});
    } else if (name == "fourteen") {
        h.gods.pop_back();
    } else if (name == "all6-spread0") {
        h.t["spread"] = 0;
    } else if (name == "p0") {
        h.races = shipped_races(0);
    } else if (name == "p1-orc") {
        h.races = shipped_races(32);
    } else if (name == "p2-elf-orc") {
        h.races = shipped_races(33);
    } else if (name == "no-harvest") {
        for (HGod& g : h.gods) {
            if (g.domain == 4) g.domain = 7;
        }
    }
    return h;
}
// "... level L skeletons C pick P gaps a b tides g1/../g15 kinds k1..k15" (or "full 0")
struct Expect {
    bool full = true;
    int level = 0;
    I64 skeletons = 0, pick = 0;
    int gmin = 0, gmax = 0;
    std::vector<I64> tides;
    std::string kinds;
};
Expect parse_order(const std::vector<std::string>& w, std::size_t at) {
    Expect e;
    for (std::size_t i = at; i + 1 < w.size(); ++i) {
        if (w[i] == "full") e.full = w[i + 1] == "1";
        if (w[i] == "level") e.level = std::stoi(w[i + 1]);
        if (w[i] == "skeletons") e.skeletons = std::stoll(w[i + 1]);
        if (w[i] == "pick") e.pick = std::stoll(w[i + 1]);
        if (w[i] == "gaps") {
            e.gmin = std::stoi(w[i + 1]);
            e.gmax = std::stoi(w[i + 2]);
        }
        if (w[i] == "tides") e.tides = ints_of(w[i + 1]);
        if (w[i] == "kinds") e.kinds = w[i + 1];
    }
    return e;
}
void check_order(const p608dapi::Order& o, const Expect& e) {
    REQUIRE(o.full == e.full);
    if (!e.full) return;
    CHECK(o.level == e.level);
    CHECK(o.skeletons == e.skeletons);
    CHECK(o.pick == e.pick);
    CHECK(o.gap_min == e.gmin);
    CHECK(o.gap_max == e.gmax);
    std::vector<I64> got;
    std::string kinds;
    for (std::size_t t = 1; t <= 15; ++t) {
        got.push_back(o.god[t]);
        kinds += std::to_string(o.kind[t]);
    }
    CHECK(got == e.tides);
    CHECK(kinds == e.kinds);
}
constexpr std::uint64_t HAND_SEED = 7;

}  // namespace

TEST_SUITE("sky-unit") {

TEST_CASE("P6-08d 2.1: the port's integer sine, rdiv and lst equal the golden vectors (the reference's)") {
    const auto sines = golden_with("sin ");
    REQUIRE(sines.size() > 240U);
    for (const std::string& l : sines) {
        CAPTURE(l);
        const auto w = words(l);
        const I64 m = std::stoll(w[1]), n = std::stoll(w[2]);
        CHECK(sin_q30(n, m) == std::stoll(w[3]));
        if (w.size() == 7) {
            CHECK(cos_q30(n, m) == std::stoll(w[4]));
            CHECK(sin_q14(n, m) == std::stoll(w[5]));
            CHECK(cos_q14(n, m) == std::stoll(w[6]));
        } else {
            CHECK(sin_q14(n, m) == std::stoll(w[4]));
        }
    }
    for (const std::string& l : golden_with("rdiv ")) {
        const auto w = words(l);
        CHECK(rdiv(std::stoll(w[1]), std::stoll(w[2])) == std::stoll(w[3]));
    }
    for (const std::string& l : golden_with("lst ")) {
        const auto w = words(l);
        CHECK(lst(std::stoll(w[1]), std::stoll(w[2])) == std::stoll(w[3]));
    }
    // 2.1's stated symmetry and the quarter turns
    CHECK(sin_q30(52, 210) == sin_q30(53, 210));
    CHECK(sin_q30(0, 25200) == 0);
    CHECK(sin_q30(6300, 25200) == Q30);
    CHECK(sin_q30(18900, 25200) == -Q30);
    CHECK(sin_q30(-1, 210) == -sin_q30(1, 210));
    for (I64 d = 1; d <= 210; ++d) CHECK(lst(d, 720) == fmod(120 * d, TURN));   // 4: at noon the meridian is the sun's
}

TEST_CASE("P6-08d 4, 4.1: the port's day table equals the golden (shipped tuning, seed 7) and has the named days") {
    const Tuning t = shipped_tuning();
    const auto mw = golden_with("moon_new_day 7 ");
    REQUIRE(mw.size() == 1U);
    const I64 M = std::stoll(words(mw[0])[2]);
    const auto days = golden_with("day ");
    REQUIRE(days.size() == 210U);
    for (std::size_t i = 0; i < days.size(); ++i) {
        const auto w = words(days[i]);
        const DayRow r = day_row(t, static_cast<I64>(i) + 1, M);
        for (std::size_t k = 0; k < 12; ++k) CHECK(r[k] == std::stoll(w[k + 1]));
    }
    // 4: day 105 the autumn equinox, 52/53 and 157/158 the extremes of the sun, warmth 12 days later
    const auto sun = [&](I64 d) { return day_row(t, d, M)[4]; };
    CHECK(sun(105) == 0);
    CHECK(sun(52) == sun(53));
    CHECK(sun(157) == sun(158));
    I64 best = 1, worst = 1, warm = 1, cold = 1;
    for (I64 d = 1; d <= 210; ++d) {
        const DayRow r = day_row(t, d, M);
        if (r[4] > sun(best)) best = d;
        if (r[4] < sun(worst)) worst = d;
        if (r[8] > day_row(t, warm, M)[8]) warm = d;
        if (r[8] < day_row(t, cold, M)[8]) cold = d;
        CHECK(r[3] == (d <= 52 ? 1 : d <= 105 ? 2 : d <= 157 ? 3 : 4));   // seasons as 4's table names them
        CHECK(r[6] >= 1166);
        CHECK(r[6] <= 4154);
        CHECK(r[7] >= 480);
        CHECK(r[7] <= 960);
    }
    CHECK(best == 52);
    CHECK(worst == 157);
    CHECK(warm == 64);
    CHECK(cold == 169);
    // 4.1: 30 days a moon; age 0 is dark, age 15 full
    CHECK(day_row(t, M, M)[10] == 0);
    CHECK(day_row(t, M, M)[11] == 0);
    CHECK(day_row(t, M + 15, M)[11] == 1000);
    Tuning nm = t;
    nm["moon_period"] = 0;
    CHECK(day_row(nm, 3, 0)[10] == 0);
    CHECK(day_row(nm, 3, 0)[11] == 0);
}

TEST_CASE("P6-08d 2.1, 4, 12: the engine's sine, rdiv, lst and day table equal the golden") {
    P608D_REQUIRE_INTEGRATED();
    for (const std::string& l : golden_with("sin ")) {
        CAPTURE(l);
        const auto w = words(l);
        const I64 m = std::stoll(w[1]), n = std::stoll(w[2]);
        CHECK(p608dapi::engine_sin_q30(n, m) == std::stoll(w[3]));
        if (w.size() == 7) {
            CHECK(p608dapi::engine_cos_q30(n, m) == std::stoll(w[4]));
            CHECK(p608dapi::engine_sin_q14(n, m) == std::stoll(w[5]));
            CHECK(p608dapi::engine_cos_q14(n, m) == std::stoll(w[6]));
        } else {
            CHECK(p608dapi::engine_sin_q14(n, m) == std::stoll(w[4]));
        }
    }
    for (const std::string& l : golden_with("rdiv ")) {
        const auto w = words(l);
        CHECK(p608dapi::engine_rdiv(std::stoll(w[1]), std::stoll(w[2])) == std::stoll(w[3]));
    }
    for (const std::string& l : golden_with("lst ")) {
        const auto w = words(l);
        CHECK(p608dapi::engine_lst(std::stoll(w[1]), std::stoll(w[2])) == std::stoll(w[3]));
    }
    const auto rows = p608dapi::engine_day_rows(shipped_tuning(), HAND_SEED);
    const auto days = golden_with("day ");
    REQUIRE(rows.size() == days.size());
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const auto w = words(days[i]);
        CAPTURE(days[i]);
        for (std::size_t k = 0; k < 12; ++k) CHECK(rows[i][k] == std::stoll(w[k + 1]));
    }
    // sky-field's moon (28 days, new on day 1) and no moon: the golden's table hashes through the port of the engine rows
    for (const auto& [name, edits] : std::vector<std::pair<std::string, Tuning>>{{"sky-field", fixture_tuning("sky-field")}}) {
        const auto r = p608dapi::engine_day_rows(edits, HAND_SEED);
        REQUIRE(r.size() == 210U);
        for (std::size_t i = 0; i < r.size(); ++i) CHECK(r[i] == day_row(edits, static_cast<I64>(i) + 1, 1));
        (void)name;
    }
    Tuning nm = shipped_tuning();
    nm["moon_period"] = 0;
    for (const auto& r : p608dapi::engine_day_rows(nm, HAND_SEED)) {
        CHECK(r[10] == 0);
        CHECK(r[11] == 0);
    }
}

TEST_CASE("P6-08d 8, 12: SkyTuning{} is the shipped tuning and the SKY_* constants are the design's") {
    P608D_REQUIRE_INTEGRATED();
    CHECK(p608dapi::engine_default_tuning() == shipped_tuning());
    CHECK(p608dapi::sky_tuning(p608dapi::shipped()) == shipped_tuning());
    CHECK(p608dapi::sky_tuning(p608dapi::sky_content("sky-field")) == fixture_tuning("sky-field"));
    for (const auto& [name, v] : p608dapi::engine_constants()) {
        CAPTURE(name);
        if (name == "days") CHECK(v == 210);
        if (name == "tides") CHECK(v == 15);
        if (name == "tide_days") CHECK(v == 14);
        if (name == "run_limit") CHECK(v == 2);
    }
}

TEST_CASE("P6-08d 6.2 (round 2 notes 1): the port's bands equal the golden; three shipped bands put cyclic neighbours apart") {
    const auto gold = golden_with("band ");
    REQUIRE(gold.size() == 45U);   // shipped, bands2, bands1: fifteen tides each
    const std::map<std::string, std::map<std::string, I64>> edits = {
        {"shipped", {}}, {"bands2", {{"bands", 2}, {"band_step_su", 700}}}, {"bands1", {{"bands", 1}, {"band_step_su", 3000}}}};
    for (const std::string& l : gold) {
        CAPTURE(l);
        const auto w = words(l);
        Tuning t = shipped_tuning();
        for (const auto& [k, v] : edits.at(w[1])) t[k] = v;
        const I64 tide = std::stoll(w[2]);
        CHECK(band_of(t, tide) == std::stoll(w[3]));
        CHECK(band_dec_min(t, tide) == std::stoll(w[4]));
        CHECK(band_dec_max(t, tide) == std::stoll(w[5]));
    }
    for (const std::string& l : golden_with("dec_top ")) {
        CAPTURE(l);
        const auto w = words(l);
        Tuning t = shipped_tuning();
        for (const auto& [k, v] : edits.at(w[1])) t[k] = v;
        CHECK(dec_top(t) == std::stoll(w[2]));
    }
    // the notes' figures: shipped bands 140 to 420, 2100 to 2380, 4060 to 4340; tides 3, 6, 9, 12, 15 in band 0; every
    // cyclic neighbour pair (15 and 1 too) in different bands; the shipped top 4340 is below 4900
    const Tuning t = shipped_tuning();
    CHECK(band_dec_min(t, 3) == 140);
    CHECK(band_dec_max(t, 3) == 420);
    CHECK(band_dec_min(t, 1) == 2100);
    CHECK(band_dec_max(t, 1) == 2380);
    CHECK(band_dec_min(t, 2) == 4060);
    CHECK(band_dec_max(t, 2) == 4340);
    CHECK(dec_top(t) == 4340);
    for (I64 tide = 1; tide <= TIDES; ++tide) {
        CHECK(band_of(t, tide) != band_of(t, tide % TIDES + 1));
        CHECK((band_of(t, tide) == 0) == (tide % 3 == 0));
    }
}

TEST_CASE("P6-08d 6.2, 8 (round 2): the engine's sky_band_of, sky_band_dec_min, sky_dec_top and their constants equal the port") {
    P608D_REQUIRE_INTEGRATED();
    CHECK(p608dapi::engine_field_count() == static_cast<I64>(fields().size()));
    CHECK(p608dapi::engine_dec_top_max() == DEC_TOP_MAX_SU);
    for (const auto& edit : std::vector<std::map<std::string, I64>>{
             {}, {{"bands", 2}, {"band_step_su", 700}}, {{"bands", 1}, {"band_step_su", 3000}}, {{"bands", 3}, {"band_step_su", 0}},
             {{"dec_min_su", -2000}, {"dec_max_su", -1000}, {"bands", 3}, {"band_step_su", 2950}}}) {
        Tuning t = shipped_tuning();
        for (const auto& [k, v] : edit) t[k] = v;
        CHECK(p608dapi::engine_dec_top(t) == dec_top(t));
        for (I64 tide = 1; tide <= TIDES; ++tide) {
            CAPTURE(tide);
            CHECK(p608dapi::engine_band_of(t, tide) == band_of(t, tide));
            CHECK(p608dapi::engine_band_dec_min(t, tide) == band_dec_min(t, tide));
        }
    }
}

TEST_CASE("P6-08d 9.1 (round 2 notes 4): the golden's sixteen figures, 10 to 15 stars, within the raised limits") {
    const auto& sh = shapes();
    REQUIRE(sh.size() == 16U);
    for (const auto& [id, x] : sh) {
        CAPTURE(id);
        CHECK(x.stars >= (id == "ring" ? 10 : 11));
        CHECK(x.stars <= 15);
        CHECK(x.lines >= 10);
        CHECK(x.lines <= 24);
        CHECK(x.heart >= 1);
        CHECK(x.heart <= x.stars);
    }
    CHECK(sh.at("stag").stars == 15);
    CHECK(sh.at("moth").lines == 17);
    CHECK(sh.at("sheaf").heart == 13);   // round 3 (the binding)
}

TEST_CASE("P6-08d 5.3, 5.4, 20 SY3: sky_tide_order gives level 1 for all 63 presence sets of the shipped six, as the golden") {
    const auto lines = golden_with("presence ");
    REQUIRE(lines.size() == 63U);
    for (const std::string& l : lines) {   // the golden itself: level 1 everywhere, gaps 2/4 with all six (5.4)
        const auto w = words(l);
        CHECK(parse_order(w, 2).level == 1);
        if (w[1] == "63") {
            CHECK(parse_order(w, 2).gmin == 2);
            CHECK(parse_order(w, 2).gmax == 4);
        }
    }
    P608D_REQUIRE_INTEGRATED();
    for (const std::string& l : lines) {
        CAPTURE(l);
        const auto w = words(l);
        const int mask = std::stoi(w[1]);
        check_order(p608dapi::engine_tide_order(shipped_gods(), shipped_races(mask), HAND_SEED, shipped_tuning()), parse_order(w, 2));
    }
}

TEST_CASE("P6-08d 5.1 to 5.3: hand pantheons (ladder levels 2 and 3, not full, spread 0, p = 0, 1, 2, 6), as the golden") {
    const auto lines = golden_with("hand ");
    REQUIRE(lines.size() == 9U);
    for (const std::string& l : lines) {   // the golden is what the cases are made for
        const auto w = words(l);
        const Expect e = parse_order(w, 2);
        if (w[1] == "level2") CHECK(e.level == 2);
        if (w[1] == "level3") CHECK(e.level == 3);
        if (w[1] == "fourteen" || w[1] == "no-harvest") CHECK_FALSE(e.full);
        if (w[1] == "level2" || w[1] == "level3") CHECK(e.kinds.find('3') == std::string::npos);   // no creator kind below level 1
    }
    P608D_REQUIRE_INTEGRATED();
    for (const std::string& l : lines) {
        CAPTURE(l);
        const auto w = words(l);
        const Hand h = hand(w[1]);
        check_order(p608dapi::engine_tide_order(h.gods, h.races, HAND_SEED, h.t), parse_order(w, 2));
    }
}

TEST_CASE("P6-08d 5.3: the order does not depend on the order of the input rows") {
    P608D_REQUIRE_INTEGRATED();
    std::vector<HGod> g = shipped_gods();
    std::vector<HRace> r = shipped_races(63);
    const auto a = p608dapi::engine_tide_order(g, r, 11, shipped_tuning());
    std::reverse(g.begin(), g.end());
    std::reverse(r.begin(), r.end());
    const auto b = p608dapi::engine_tide_order(g, r, 11, shipped_tuning());
    CHECK(a.god == b.god);
    CHECK(a.pick == b.pick);
}

TEST_CASE("P6-08d 20 SY4 (lead ruling L-1): default worlds use at least 8 distinct tide orders over seeds 0 to 199") {
    // Every default world has the same god and race rows (all six peoples present, P3-03: the awakening order never
    // changes), so the order of a default world depends on its seed only. SY4 as the spec writes it cannot hold (tests
    // notes, finding 1): with the spread filter the rules allow 16 skeletons and 64 orders (5,838 skeletons and 23,352
    // orders without it); the reference measures 62 distinct orders over seeds 0 to 199.
    P608D_REQUIRE_INTEGRATED();
    std::set<std::array<I64, 16>> seen;
    for (std::uint64_t seed = 0; seed < 200; ++seed) {
        const auto o = p608dapi::engine_tide_order(shipped_gods(), shipped_races(63), seed, shipped_tuning());
        REQUIRE(o.full);
        CHECK(o.level == 1);
        CHECK(o.skeletons == 16);
        seen.insert(o.god);
    }
    MESSAGE("distinct tide orders over seeds 0 to 199: " << seen.size());
    CHECK(seen.size() >= 8U);
    CHECK(seen.size() == 62U);   // the reference's count (p6_08d_sky_reference.py tide_order on the same rows)
}

}  // TEST_SUITE
