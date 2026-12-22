// P6-08d 13 (spec docs/specs/p6-08d-sky-table.md): the reader checks SK0 to
// SK10 of the five sky tables, prefix "sky: ", first failure returned.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "worldgen/db/schema.hpp"
#include "worldgen/derive/sky.hpp"

namespace worldgen::derive {

namespace {

std::string num(std::int64_t v) {
    return db::format_i64(v);
}

std::optional<std::string> problem(const std::string& m) {
    return "sky: " + m;
}

const db::GodRow* god_of(std::span<const db::GodRow> gods, std::int64_t id) {
    for (const db::GodRow& g : gods) {
        if (g.id == id) {
            return &g;
        }
    }
    return nullptr;
}

std::int64_t fixed_tide_of(std::int64_t domain) {
    if (domain == SKY_DOMAIN_HARVEST) return SKY_TIDE_HARVEST;
    if (domain == SKY_DOMAIN_DEATH) return SKY_TIDE_DEATH;
    if (domain == SKY_DOMAIN_RUIN) return SKY_TIDE_RUIN;
    return 0;
}

// SK0 and SK1.
std::optional<std::string> check_days(const SkyTables& tb, const SkyCheckWorld& w) {
    const bool any_rows = !tb.days.empty() || !tb.tides.empty() || !tb.constellations.empty() ||
                          !tb.stars.empty() || !tb.lines.empty();
    if (!w.sky_ran) {
        return any_rows ? problem("rows in a world without sky") : std::nullopt;
    }
    if (tb.days.size() != static_cast<std::size_t>(SKY_DAYS)) {
        return problem("the world ran sky but has " + num(static_cast<std::int64_t>(tb.days.size())) + " day rows");
    }
    const bool full = w.meta.pantheon_full == 1;
    if (full == tb.tides.empty() || full == tb.constellations.empty() || full == tb.stars.empty() ||
        full == tb.lines.empty()) {
        return problem("tide rows do not match pantheon_full");
    }
    const std::vector<db::SkyDayRow> expected = sky_day_rows(w.meta.tuning, w.seed);
    for (std::size_t k = 0; k < tb.days.size(); ++k) {
        if (!(tb.days[k] == expected[k])) {
            return problem("day " + num(tb.days[k].day) + " has bad values");
        }
    }
    return std::nullopt;
}

// SK5's meta keys against a recomputed order.
std::optional<std::string> check_order_meta(const SkyTideOrder& order, const SkyMeta& m) {
    const std::pair<std::string_view, std::pair<std::int64_t, std::int64_t>> keys[6] = {
        {SKY_META_PANTHEON_FULL, {m.pantheon_full, order.full() ? 1 : 0}},
        {SKY_META_ORDER_LEVEL, {m.order_level, order.level}},
        {SKY_META_ORDER_SKELETONS, {m.order_skeletons, order.skeletons}},
        {SKY_META_ORDER_PICK, {m.order_pick, order.pick}},
        {SKY_META_GAP_MIN, {m.creator_gap_min, order.gap_min}},
        {SKY_META_GAP_MAX, {m.creator_gap_max, order.gap_max}},
    };
    for (const auto& [key, v] : keys) {
        if (v.first != v.second) {
            return problem("meta: " + std::string(key) + " is " + num(v.first) + " and does not fit the order");
        }
    }
    return std::nullopt;
}

// SK10's meta keys.
std::optional<std::string> check_star_meta(const SkyMeta& m, std::int64_t loose, std::int64_t field,
                                           std::int64_t moon) {
    const std::pair<std::string_view, std::pair<std::int64_t, std::int64_t>> keys[3] = {
        {SKY_META_LOOSE_DROPPED, {m.loose_dropped, loose}},
        {SKY_META_FIELD_DROPPED, {m.field_dropped, field}},
        {SKY_META_MOON_NEW_DAY, {m.moon_new_day, moon}},
    };
    for (const auto& [key, v] : keys) {
        if (v.first != v.second) {
            return problem("meta: " + std::string(key) + " is " + num(v.first) + " and does not fit the stars");
        }
    }
    return std::nullopt;
}

// SK2 to SK5.
std::optional<std::string> check_tides(const SkyTables& tb, const SkyCheckWorld& w,
                                       std::span<const db::GodRow> gods, const SkyTideOrder& order) {
    const std::int64_t level = w.meta.order_level;
    const std::vector<std::int64_t> creators = sky_ordered_creators(gods, w.races);
    // SK2.
    std::vector<std::int64_t> seen;
    for (std::size_t k = 0; k < static_cast<std::size_t>(SKY_TIDES); ++k) {
        const std::int64_t t = static_cast<std::int64_t>(k) + 1;
        if (k >= tb.tides.size()) {
            return problem("tide " + num(t) + " has a bad value");
        }
        const db::SkyTideRow& r = tb.tides[k];
        const db::GodRow* g = god_of(gods, r.god);
        bool bad = r.tide != t || r.first_day != SKY_TIDE_DAYS * (t - 1) + 1 || g == nullptr ||
                   std::find(seen.begin(), seen.end(), r.god) != seen.end();
        if (!bad) {
            seen.push_back(r.god);
            std::int64_t expected = SKY_KIND_FREE;
            const std::int64_t fixed = fixed_tide_of(g->domain);
            if (fixed != 0) {
                expected = SKY_KIND_FIXED;
                bad = fixed != t;
            } else if (g->domain == SKY_DOMAIN_WAR) {
                expected = SKY_KIND_WAR;
                bad = t < SKY_WAR_FIRST || t > SKY_WAR_LAST;
            } else if (level == 1 && std::find(creators.begin(), creators.end(), g->id) != creators.end()) {
                expected = SKY_KIND_CREATOR;
            }
            bad = bad || r.camp != g->camp || r.kind != expected;
        }
        if (bad) {
            return problem("tide " + num(t) + " has a bad value");
        }
    }
    if (tb.tides.size() != static_cast<std::size_t>(SKY_TIDES) || seen.size() != gods.size()) {
        return problem("tide " + num(SKY_TIDES) + " has a bad value");
    }
    // SK3.
    if (level <= 2) {
        for (std::size_t k = 0; k < tb.tides.size(); ++k) {
            const std::int64_t a = tb.tides[k].camp;
            const std::int64_t b = tb.tides[(k + 1) % tb.tides.size()].camp;
            const std::int64_t c = tb.tides[(k + 2) % tb.tides.size()].camp;
            if (a == b && b == c) {
                const auto t = static_cast<std::int64_t>(k) + 1;
                return problem("tides " + num(t) + ", " + num(t % SKY_TIDES + 1) + ", " +
                               num((t + 1) % SKY_TIDES + 1) + " share camp " + std::string(sky_camp_word(a)));
            }
        }
    }
    // SK4.
    if (level == 1) {
        std::int64_t previous = 0;
        for (const std::int64_t c : creators) {
            std::int64_t tide = 0;
            for (const db::SkyTideRow& r : tb.tides) {
                if (r.god == c) {
                    tide = r.tide;
                }
            }
            if (tide <= previous) {
                return problem("creators out of awakening order at tide " + num(tide));
            }
            previous = tide;
        }
    }
    // SK5.
    for (std::size_t k = 0; k < tb.tides.size(); ++k) {
        if (tb.tides[k].god != order.god_of_tide[k]) {
            return problem("tide order differs from the rule at tide " + num(static_cast<std::int64_t>(k) + 1));
        }
    }
    return check_order_meta(order, w.meta);
}

std::int64_t tide_of_god(std::span<const db::SkyTideRow> tides, std::int64_t god) {
    for (const db::SkyTideRow& r : tides) {
        if (r.god == god) {
            return r.tide;
        }
    }
    return 0;
}

// SK6.
std::optional<std::string> check_constellations(const SkyTables& tb, const SkyCheckWorld& w,
                                                std::span<const db::GodRow> gods) {
    const SkyTuning& t = w.meta.tuning;
    for (std::size_t k = 0; k < std::max(tb.constellations.size(), gods.size()); ++k) {
        if (k >= tb.constellations.size()) {
            return problem("constellation of god " + num(gods[k].id) + " has a bad value");
        }
        const db::SkyConstellationRow& c = tb.constellations[k];
        std::int64_t stars = 0, lines = 0;
        for (const db::SkyStarRow& s : tb.stars) {
            stars += s.god == c.god ? 1 : 0;
        }
        for (const db::SkyLineRow& l : tb.lines) {
            lines += l.god == c.god ? 1 : 0;
        }
        const std::int64_t tide = tide_of_god(tb.tides, c.god);
        const bool bad = k >= gods.size() || c.god != gods[k].id || c.tide != tide || tide == 0 ||
                         c.ra != sky_centre_ra(tide) || c.dec < sky_band_dec_min(t, tide) ||
                         c.dec > sky_band_dec_min(t, tide) + t.dec_max_su - t.dec_min_su ||
                         c.rotation < -t.rot_max || c.rotation > t.rot_max || c.scale < t.scale_min ||
                         c.scale > t.scale_max || c.stars != stars || c.lines != lines;
        if (bad) {
            return problem("constellation of god " + num(c.god) + " has a bad value");
        }
    }
    return std::nullopt;
}

bool is_figure(const db::SkyStarRow& s) {
    return s.role == SKY_ROLE_HEART || s.role == SKY_ROLE_FIGURE;
}

// SK7.
std::optional<std::string> check_stars(const SkyTables& tb, const SkyCheckWorld& w) {
    const SkyTuning& t = w.meta.tuning;
    using Order = std::array<std::int64_t, 3>;
    Order last{std::numeric_limits<std::int64_t>::min(), 0, 0};
    for (std::size_t k = 0; k < tb.stars.size(); ++k) {
        const db::SkyStarRow& s = tb.stars[k];
        const bool known = s.god == 0 || std::any_of(tb.constellations.begin(), tb.constellations.end(),
                                                     [&s](const db::SkyConstellationRow& c) { return c.god == s.god; });
        const Order key{s.god == 0 ? std::numeric_limits<std::int64_t>::max() : s.god,
                        s.role == SKY_ROLE_LOOSE ? 1 : 0, s.seq};
        const bool bad = s.id != static_cast<std::int64_t>(k) + 1 || s.ra < 0 || s.ra >= SKY_TURN_SU ||
                         s.dec < -SKY_POLE_SU || s.dec > SKY_POLE_SU || s.role < 1 || s.role > 4 || s.colour < 0 ||
                         s.colour > 3 || s.mag < 0 || s.mag > 60 || s.seq < 1 ||
                         (s.role == SKY_ROLE_FIELD) != (s.god == 0) || !known || !(last < key);
        if (bad) {
            return problem("star s" + num(s.id) + " has a bad value");
        }
        last = key;
    }
    for (const db::SkyConstellationRow& c : tb.constellations) {
        const db::SkyStarRow* heart = nullptr;
        const db::SkyStarRow* first = nullptr;
        std::int64_t hearts = 0;
        std::int64_t faintest_bright = std::numeric_limits<std::int64_t>::max();
        for (const db::SkyStarRow& s : tb.stars) {
            if (s.god != c.god) {
                continue;
            }
            first = first == nullptr ? &s : first;
            if (s.role == SKY_ROLE_HEART) {
                ++hearts;
                heart = heart == nullptr ? &s : heart;
            } else if (s.role == SKY_ROLE_FIGURE) {
                faintest_bright = std::min(faintest_bright, s.mag);
            }
        }
        if (hearts != 1 || heart->mag >= faintest_bright) {
            const db::SkyStarRow* at = heart != nullptr ? heart : first;
            return problem("star s" + num(at != nullptr ? at->id : 0) + " has a bad value");
        }
    }
    for (std::size_t i = 0; i < tb.stars.size(); ++i) {
        for (std::size_t k = i + 1; k < tb.stars.size(); ++k) {
            const db::SkyStarRow& a = tb.stars[i];
            const db::SkyStarRow& b = tb.stars[k];
            if (a.god != 0 && a.god == b.god && sky_closer_than(a.ra, a.dec, b.ra, b.dec, t.star_gap_su)) {
                return problem("stars s" + num(a.id) + " and s" + num(b.id) + " are too close");
            }
        }
    }
    return std::nullopt;
}

// SK8.
std::optional<std::string> check_lines(const SkyTables& tb) {
    const auto star = [&tb](std::int64_t id) -> const db::SkyStarRow* {
        return id >= 1 && id <= static_cast<std::int64_t>(tb.stars.size()) ? &tb.stars[static_cast<std::size_t>(id - 1)]
                                                                           : nullptr;
    };
    std::pair<std::int64_t, std::int64_t> last{0, 0};
    for (const db::SkyLineRow& l : tb.lines) {
        const db::SkyStarRow* a = star(l.a);
        const db::SkyStarRow* b = star(l.b);
        const std::pair<std::int64_t, std::int64_t> key{l.a, l.b};
        const bool bad = l.a >= l.b || a == nullptr || b == nullptr || !is_figure(*a) || !is_figure(*b) ||
                         a->god != b->god || l.god != a->god || !(last < key);
        if (bad) {
            return problem("line s" + num(l.a) + "-s" + num(l.b) + " has a bad value");
        }
        last = key;
    }
    for (const db::SkyConstellationRow& c : tb.constellations) {
        std::vector<std::int64_t> ids;
        for (const db::SkyStarRow& s : tb.stars) {
            if (s.god == c.god && is_figure(s)) {
                ids.push_back(s.id);
            }
        }
        if (ids.empty()) {
            continue;
        }
        std::vector<std::int64_t> reached{ids.front()};
        bool grew = true;
        while (grew) {
            grew = false;
            for (const db::SkyLineRow& l : tb.lines) {
                if (l.god != c.god) {
                    continue;
                }
                const bool ha = std::find(reached.begin(), reached.end(), l.a) != reached.end();
                const bool hb = std::find(reached.begin(), reached.end(), l.b) != reached.end();
                if (ha != hb) {
                    reached.push_back(ha ? l.b : l.a);
                    grew = true;
                }
            }
        }
        if (reached.size() != ids.size()) {
            return problem("figure of god " + num(c.god) + " is not connected");
        }
    }
    return std::nullopt;
}

// SK9.
std::optional<std::string> check_overlap(const SkyTables& tb, const SkyCheckWorld& w) {
    for (std::size_t i = 0; i < tb.stars.size(); ++i) {
        for (std::size_t k = i + 1; k < tb.stars.size(); ++k) {
            const db::SkyStarRow& a = tb.stars[i];
            const db::SkyStarRow& b = tb.stars[k];
            if (a.god == 0 || b.god == 0 || a.god == b.god) {
                continue;
            }
            if (sky_closer_than(a.ra, a.dec, b.ra, b.dec, w.meta.tuning.gap_min_su)) {
                return problem("constellations of gods " + num(a.god) + " and " + num(b.god) + " overlap at s" +
                               num(a.id) + " and s" + num(b.id));
            }
        }
    }
    return std::nullopt;
}

// SK10.
std::optional<std::string> check_recompute(const SkyTables& tb, const SkyCheckWorld& w,
                                           std::span<const db::GodRow> gods) {
    std::vector<db::SkyStarRow> re;
    std::int64_t loose = 0;
    for (const db::SkyConstellationRow& c : tb.constellations) {
        std::vector<SkyGridPoint> points;
        std::int64_t heart = 0;
        for (const db::SkyStarRow& s : tb.stars) {
            if (s.god == c.god && is_figure(s)) {
                points.push_back(SkyGridPoint{s.seq, s.gx, s.gy});
                heart = s.role == SKY_ROLE_HEART ? s.seq : heart;
            }
        }
        const db::GodRow* g = god_of(gods, c.god);
        SkyFigure f = sky_figure(w.seed, w.meta.tuning, c.god, g != nullptr ? g->camp : 0, c.tide, points, heart);
        loose += f.loose_dropped;
        for (db::SkyStarRow& s : f.stars) {
            s.id = static_cast<std::int64_t>(re.size()) + 1;
            re.push_back(s);
        }
    }
    std::int64_t field_dropped = 0;
    std::vector<db::SkyStarRow> field = sky_field_stars(w.seed, w.meta.tuning, re, field_dropped);
    for (db::SkyStarRow& s : field) {
        s.id = static_cast<std::int64_t>(re.size()) + 1;
        re.push_back(s);
    }
    for (std::size_t k = 0; k < std::min(re.size(), tb.stars.size()); ++k) {
        if (!(re[k] == tb.stars[k])) {
            return problem("star s" + num(tb.stars[k].id) + " differs from the rule");
        }
    }
    if (re.size() != tb.stars.size()) {
        return problem("stars differ from the rule at the end");
    }
    return check_star_meta(w.meta, loose, field_dropped, sky_moon_new_day(w.meta.tuning, w.seed));
}

}  // namespace

std::optional<std::string> sky_tables_problem(const SkyTables& tables, const SkyCheckWorld& world) {
    if (auto p = check_days(tables, world)) {
        return p;
    }
    if (!world.sky_ran) {
        return std::nullopt;
    }
    std::vector<db::GodRow> gods(world.gods.begin(), world.gods.end());
    std::stable_sort(gods.begin(), gods.end(), [](const db::GodRow& a, const db::GodRow& b) { return a.id < b.id; });
    const SkyTideOrder order = sky_tide_order(gods, world.races, world.seed, world.meta.tuning);
    if (world.meta.pantheon_full != 1) {
        if (auto p = check_order_meta(order, world.meta)) {
            return p;
        }
        return check_star_meta(world.meta, 0, 0, sky_moon_new_day(world.meta.tuning, world.seed));
    }
    if (auto p = check_tides(tables, world, gods, order)) {
        return p;
    }
    if (auto p = check_constellations(tables, world, gods)) {
        return p;
    }
    if (auto p = check_stars(tables, world)) {
        return p;
    }
    if (auto p = check_lines(tables)) {
        return p;
    }
    if (auto p = check_overlap(tables, world)) {
        return p;
    }
    return check_recompute(tables, world, gods);
}

}  // namespace worldgen::derive
