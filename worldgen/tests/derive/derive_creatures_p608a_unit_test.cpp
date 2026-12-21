// P6-08a creatures of place and land moods (docs/specs/p6-08a-creatures-of-place.md r2), 23.1
// `worldgen-tests-creatures-unit`: the formulas and small rules on hand inputs.
//
// Run now: the keyed draws of streams 173 to 176 (12) through the project's history draw, chance (2), the N2/H2 radius
// (4.3, 4.5), the blight core (4.1), the cap (6.5), the effective weight (6.1), glyphs 34 and 35 and the hatch (18),
// each against the golden file; cover and core cover (4.7) and the shown mood (18) on hand rows. After integration:
// mood_covers, mood_core_covers and the word functions of 14 against the same values.

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_08a_api.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/history/draw.hpp"

namespace {

using namespace p608a_f;

std::vector<std::vector<std::string>> golden_rows(const std::string& word) {
    std::vector<std::vector<std::string>> out;
    for (const std::string& l : golden_with(word + " ")) out.push_back(words(l));
    return out;
}
I64 n_of(const std::string& s) { return std::stoll(s); }
std::uint64_t u(const std::string& s) { return static_cast<std::uint64_t>(std::stoull(s)); }
std::map<std::string, I64> golden_values(const std::string& table) {
    std::map<std::string, I64> out;
    for (const auto& w : golden_rows("field")) {
        if (w[1] == table) out[w[2]] = n_of(w[5]);
    }
    return out;
}

MoodRow point(I64 id, int mood, int source, I64 x, I64 y, I64 radius, I64 core = 0) {
    MoodRow m;
    m.id = id;
    m.mood = mood;
    m.source = source;
    m.region = 1;
    m.x = x;
    m.y = y;
    m.radius = radius;
    m.core = core;
    m.from_year = 100;
    m.event = 1;
    m.cause = 1;
    return m;
}

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-08a 12: the keyed draws of streams 173 to 176 at seed 7 are the golden's") {
    const auto rows = golden_rows("draw");
    REQUIRE(rows.size() == 20U);
    for (const auto& w : rows) {
        CAPTURE(w[2]);
        REQUIRE(w.size() == 8);
        const std::uint64_t got = worldgen::history::draw(worldgen::stream_key(static_cast<std::uint64_t>(n_of(w[1])), w[2]),
                                                          u(w[3]), u(w[4]), u(w[5]), u(w[6]));
        CHECK(std::to_string(got) == w[7]);
    }
}

TEST_CASE("P6-08a 2 (T-6): chance(d, f) = (d mod 1000) < f on the golden's values") {
    for (const auto& w : golden_rows("chance")) {
        const auto d = static_cast<std::uint64_t>(std::stoull(w[1]));
        CHECK(((d % 1000U) < static_cast<std::uint64_t>(n_of(w[2])) ? "1" : "0") == w[3]);
    }
    CHECK(golden_rows("chance").size() == 6U);
}

TEST_CASE("P6-08a 4.3, 4.5: radius = min(max, base + isqrt(span div unit)) on the golden's values; isqrt by hand") {
    for (const auto& w : golden_rows("rad")) CHECK(d(rad(n_of(w[1]), n_of(w[2]), n_of(w[3]), n_of(w[4]))) == w[5]);
    CHECK(golden_rows("rad").size() == 6U);
    CHECK(isqrt(0) == 0);
    CHECK(isqrt(8) == 2);
    CHECK(isqrt(9) == 3);
    CHECK(rad(4, 100, 12, 899) == 6);    // isqrt(8) = 2
    CHECK(rad(4, 100, 12, 900) == 7);    // isqrt(9) = 3
    CHECK(rad(4, 50, 16, 1000000) == 16);
}

TEST_CASE("P6-08a 4.1: a blight's core is max(1, radius x blight_core_permille_<strength> div 1000)") {
    const std::map<std::string, I64> t = golden_values("moods");
    for (const auto& w : golden_rows("core")) {
        const I64 r = n_of(w[1]), s = n_of(w[2]);
        CHECK(d(std::max<I64>(1, r * t.at("blight_core_permille_" + d(s)) / 1000)) == w[3]);
    }
    CHECK(golden_rows("core").size() == 21U);
    // by hand with the shipped 250, 350, 450
    CHECK(std::max<I64>(1, 30 * 250 / 1000) == 7);
    CHECK(std::max<I64>(1, 3 * 250 / 1000) == 1);
    CHECK(std::max<I64>(1, 80 * 450 / 1000) == 36);
}

TEST_CASE("P6-08a 6.5: cap = world_max x max(1, N^2 div 1048576), none for world_max 0") {
    for (const auto& w : golden_rows("cap")) {
        const auto c = cap_of(n_of(w[1]), n_of(w[2]));
        CHECK((c ? d(*c) : std::string("none")) == w[3]);
    }
    CHECK(golden_rows("cap").size() == 20U);
    CHECK(cap_of(2, 2048) == std::optional<I64>(8));
    CHECK(cap_of(3, 1448) == std::optional<I64>(3));   // 1448^2 = 2096704 < 2 x 1048576
}

TEST_CASE("P6-08a 6.1 (lead ruling L-3): the effective weight, multiplying before each division by 1000") {
    const std::map<std::string, I64> t = golden_values("creatures");
    for (const auto& w : golden_rows("weight")) {
        const I64 base = w[2] == "1" ? n_of(w[1]) * t.at("prize_fit_permille") / 1000 : n_of(w[1]);
        CHECK(d(w[3] == "1" ? base : base * t.at("new_kind_permille") / 1000) == w[4]);
    }
    CHECK(golden_rows("weight").size() == 5U);
}

TEST_CASE("P6-08a 18 [r2]: glyphs 34 to 37 with their outlines and the mood hatch and core dots are the golden's") {
    for (const int g : {34, 35, 36, 37}) {
        CAPTURE(g);
        std::vector<std::string> want;
        for (const auto& w : golden_rows("glyph")) {
            if (n_of(w[1]) == g) want.push_back(w[3]);
        }
        CHECK(glyph_rows(g) == want);
    }
    for (const auto& w : golden_rows("hatch")) {
        const I64 x = n_of(w[1]), y = n_of(w[2]);
        CHECK((hatch(x, y) ? "1" : "0") == w[3]);
        CHECK((core_dot(x, y) ? "1" : "0") == w[5]);
    }
    // by hand: the hostile triangle points down, the friendly star is a cross with four diagonal cells
    CHECK(glyph_rows(34)[2] == "OFFFFFFFO");
    CHECK(glyph_rows(34)[5] == "..OOFOO..");
    CHECK(glyph_rows(37)[4] == "OFFFFFFFO");
    CHECK(glyph_rows(35)[3] == "OFO.OFO");
    std::size_t fills[4] = {0, 0, 0, 0};
    for (int g = 34; g <= 37; ++g) {
        for (const std::string& r : glyph_rows(g)) {
            for (const char ch : r) fills[g - 34] += ch == 'F' ? 1U : 0U;
        }
    }
    CHECK(fills[0] == 16U);
    CHECK(fills[1] == 12U);
    CHECK(fills[2] == 20U);
    CHECK(fills[3] == 17U);
}

TEST_CASE("P6-08a 18 [r2]: the temper glyphs and colours, and mood fill, hatch and ring alphas 4, 8, 12 with the contrast rule") {
    const std::map<int, Rgb> mood = {{1, {130, 30, 150}}, {2, {40, 170, 150}}, {3, {230, 200, 90}}};
    const auto rgb = [](const std::string& t) {
        Rgb c{};
        std::size_t a = 0;
        for (int i = 0; i < 3; ++i) {
            const std::size_t b = t.find(',', a);
            c[static_cast<std::size_t>(i)] = std::stoll(t.substr(a, b - a));
            a = b + 1;
        }
        return c;
    };
    const auto rows = golden_rows("mood_draw");
    REQUIRE(rows.size() == 15U);
    for (const auto& w : rows) {
        CAPTURE(w[1]);
        CAPTURE(w[3]);
        const Rgb base = rgb(w[3]), c = mood.at(static_cast<int>(n_of(w[1])));
        CHECK(blend(c, base, 4) == rgb(w[5]));
        CHECK(blend(c, base, 8) == rgb(w[7]));
        CHECK(blend(ring_colour(base, c), base, 12) == rgb(w[9]));
    }
    for (const auto& w : golden_rows("core_draw")) CHECK(blend(Rgb{60, 50, 40}, rgb(w[2]), 12) == rgb(w[3]));
    // the contrast rule by hand: corrupted on a realm of nearly its own luma gets a ring at half its colour
    CHECK(luma({130, 30, 150}) == 73);
    CHECK(ring_colour({140, 40, 150}, {130, 30, 150}) == Rgb{65, 15, 75});
    CHECK(ring_colour({255, 255, 255}, {130, 30, 150}) == Rgb{130, 30, 150});
    const std::vector<std::string> tg = golden_with("temper_glyph ");
    CHECK(tg == std::vector<std::string>{"temper_glyph 1 34 fill 240,110,20 outline 0,0,0", "temper_glyph 2 36 fill 150,190,230 outline 0,0,0",
                                         "temper_glyph 3 37 fill 140,230,40 outline 255,255,255"});
}

TEST_CASE("P6-08a 4.7: a point row covers its disc; a region row its region, on woodland only when ground 1; the core") {
    const I64 n = 8;
    std::vector<I64> region(64, 1), wood(64, 0);
    for (I64 y = 0; y < n; ++y) {
        for (I64 x = 4; x < n; ++x) region[static_cast<std::size_t>(y * n + x)] = 2;
    }
    wood[static_cast<std::size_t>(1 * n + 5)] = 1;
    MoodRow p = point(1, 1, 1, 2, 2, 2, 1);
    CHECK(covers(p, 2, 4, region, wood, n));       // dx 0, dy 2: 4 <= 4
    CHECK(covers(p, 4, 2, region, wood, n));       // crosses into region 2: a point row ignores regions
    CHECK_FALSE(covers(p, 4, 3, region, wood, n));  // 4 + 1 > 4
    CHECK(core_covers(p, 3, 2));
    CHECK_FALSE(core_covers(p, 3, 3));             // 2 > 1
    MoodRow r = point(2, 2, 8, 4, 0, 0);
    r.region = 2;
    r.ground = 1;
    CHECK(covers(r, 5, 1, region, wood, n));
    CHECK_FALSE(covers(r, 6, 1, region, wood, n));  // not woodland
    r.ground = 0;
    CHECK(covers(r, 6, 1, region, wood, n));
    CHECK_FALSE(covers(r, 1, 1, region, wood, n));  // region 1
    CHECK_FALSE(covers(r, 8, 1, region, wood, n));  // outside the map
    MoodRow z = point(3, 1, 2, 4, 0, 0);
    CHECK_FALSE(core_covers(z, 4, 0));              // core 0 covers nothing
}

TEST_CASE("P6-08a 4.1 [r2]: sources 19 to 26 are corrupted, and their keys are the data's (10.2)") {
    for (int s = 19; s <= SOURCES; ++s) CHECK(source_mood(s) == 1);
    CHECK(source_mood(18) == 3);
    CHECK(source_mood(8) == 2);
    CHECK(source_keys()[26] == "lingering_evil");
    CHECK(source_words()[20] == "butcher's field");
    CHECK(quest_words() == std::vector<std::string>{"none", "blessing", "cure", "guide", "token"});
    CHECK(anchor_words()[15] == "heart");
    CHECK(role_words()[6] == "heart");
}

TEST_CASE("P6-08a 4.1, 18: holding, and the shown row: corrupted, hallowed, enchanted, point before region, smallest id") {
    const I64 n = 8;
    std::vector<I64> region(64, 1), wood(64, 1);
    MoodRow e = point(1, 2, 8, 0, 0, 0);            // enchanted region row
    MoodRow h = point(2, 3, 17, 3, 3, 3);
    h.to_year = 600;
    MoodRow c = point(3, 1, 7, 3, 3, 1);
    c.from_year = 500;
    MoodRow e2 = point(4, 2, 11, 3, 3, 2);
    const std::vector<MoodRow> rows = {e, h, c, e2};
    CHECK(holds(h, 599));
    CHECK_FALSE(holds(h, 600));
    CHECK_FALSE(holds(c, 499));
    REQUIRE(shown(rows, 3, 3, region, wood, n, 550) != nullptr);
    CHECK(shown(rows, 3, 3, region, wood, n, 550)->id == 3);   // corrupted first
    CHECK(shown(rows, 3, 3, region, wood, n, 400)->id == 2);   // hallowed before enchanted
    CHECK(shown(rows, 3, 3, region, wood, n, 700)->id == 3);   // the corrupted row still holds (no to_year)
    CHECK(shown(rows, 4, 4, region, wood, n, 700)->id == 4);   // outside its disc: the point row before the region row
    CHECK(shown(rows, 7, 7, region, wood, n, 700)->id == 1);
    CHECK(shown(rows, 7, 7, region, wood, n, 50) == nullptr);
}

TEST_CASE("P6-08a 14.1, 14.2: mood_covers, mood_core_covers and the word functions agree with the port") {
    P608A_REQUIRE_INTEGRATED();
    const std::int32_t n = 8;
    std::vector<I64> region(64, 1), biome(64, 4), wood(64, 0);
    for (std::size_t i = 32; i < 64; ++i) region[i] = 2;
    biome[40] = 3;
    wood[40] = 1;
    std::vector<MoodRow> rows = {point(1, 1, 1, 2, 2, 2, 1), point(2, 2, 8, 0, 4, 0), point(3, 3, 18, 7, 7, 3)};
    rows[1].region = 2;
    rows[1].ground = 1;
    for (const MoodRow& m : rows) {
        for (std::int32_t y = -1; y <= n; ++y) {
            for (std::int32_t x = -1; x <= n; ++x) {
                CAPTURE(m.id);
                CAPTURE(x);
                CAPTURE(y);
                CHECK(p608aapi::engine_covers(m, x, y, region, biome, wood, n) == covers(m, x, y, region, wood, n));
                CHECK(p608aapi::engine_core_covers(m, x, y) == core_covers(m, x, y));
            }
        }
    }
    for (int i = 1; i <= 3; ++i) CHECK(p608aapi::word_mood(i) == mood_words()[static_cast<std::size_t>(i)]);
    for (int i = 1; i <= SOURCES; ++i) CHECK(p608aapi::word_source(i) == source_words()[static_cast<std::size_t>(i)]);
    for (int i = 1; i <= 8; ++i) CHECK(p608aapi::word_nature(i) == nature_words()[static_cast<std::size_t>(i)]);
    for (int i = 1; i <= 3; ++i) CHECK(p608aapi::word_temper(i) == temper_words()[static_cast<std::size_t>(i)]);
    for (int i = 1; i <= 15; ++i) CHECK(p608aapi::word_anchor(i) == anchor_words()[static_cast<std::size_t>(i)]);
    for (int i = 1; i <= 6; ++i) CHECK(p608aapi::word_role(i) == role_words()[static_cast<std::size_t>(i)]);
}

}  // TEST_SUITE
