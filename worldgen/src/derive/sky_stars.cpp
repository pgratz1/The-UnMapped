// P6-08d 6, 7 and 9 (spec docs/specs/p6-08d-sky-table.md): the asterisms,
// the constellations of the fifteen gods, the field stars and the separation
// test.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/core/error.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/core/math.hpp"
#include "worldgen/core/streams.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/sky.hpp"
#include "worldgen/history/draw.hpp"

namespace worldgen::derive {

namespace {

std::string num(std::int64_t v) {
    return db::format_i64(v);
}

[[noreturn]] void fail(const std::string& message) {
    throw FatalError(message);
}

std::uint64_t u64(std::int64_t v) noexcept {
    return static_cast<std::uint64_t>(v);
}

// pick(draw(K, w0, a, b, k), n) as a signed value; n >= 1.
std::int64_t pick_in(std::uint64_t key, std::int64_t w0, std::int64_t a, std::int64_t b, std::int64_t k,
                     std::int64_t n) {
    return static_cast<std::int64_t>(history::pick(history::draw(key, u64(w0), u64(a), u64(b), u64(k)), u64(n)));
}

// 7: the unit vector of a star in Q30.
struct Unit {
    std::int64_t x = 0, y = 0, z = 0;
};

Unit unit_of(std::int64_t ra, std::int64_t dec) {
    const std::int64_t cd = sky_cos_q30(dec, SKY_TURN_SU);
    const std::int64_t sd = sky_sin_q30(dec, SKY_TURN_SU);
    Unit u;
    u.x = sky_div(cd * sky_cos_q30(ra, SKY_TURN_SU), SKY_Q30);
    u.y = sky_div(cd * sky_sin_q30(ra, SKY_TURN_SU), SKY_Q30);
    u.z = sd;
    return u;
}

bool closer(const Unit& a, const Unit& b, std::int64_t theta) {
    const std::int64_t dot = a.x * b.x + a.y * b.y + a.z * b.z;
    return dot > sky_cos_q30(theta, SKY_TURN_SU) * SKY_Q30;
}

std::int64_t domain_index(std::string_view word) {
    const auto& w = sky_domain_words();
    for (std::size_t i = 0; i < w.size(); ++i) {
        if (w[i] == word) {
            return static_cast<std::int64_t>(i);
        }
    }
    return 0;
}

std::int64_t camp_index(std::string_view word) {
    for (std::int64_t c = 0; c < 3; ++c) {
        if (sky_camp_word(c) == word) {
            return c;
        }
    }
    return -1;
}

std::string race_key(std::span<const db::RaceRow> races, std::int64_t race) {
    if (race == 0) {
        return {};
    }
    for (const db::RaceRow& r : races) {
        if (r.id == race) {
            return r.key;
        }
    }
    return {};
}

}  // namespace

// --- 9 ------------------------------------------------------------------------------------

std::vector<SkyAsterism> sky_asterisms_from(const data::ContentSet& content) {
    std::vector<SkyAsterism> out;
    const data::KindContent* kind = content.find_kind(SKY_ASTERISM_KIND);
    if (kind == nullptr) {
        return out;
    }
    for (const data::Definition& d : kind->definitions) {  // ascending id
        SkyAsterism a;
        a.id = d.id;
        a.name = d.record.get_string("name");
        a.domain = domain_index(d.record.get_string("domain"));
        a.camp = camp_index(d.record.get_string("camp"));
        a.race = d.record.get_string("race");
        a.heart = d.record.get_int("heart");
        for (const data::Value& v : d.record.get_array("stars")) {
            a.stars.push_back(SkyPoint{v.as_record().get_int("x"), v.as_record().get_int("y")});
        }
        for (const data::Value& v : d.record.get_array("lines")) {
            a.lines.emplace_back(v.as_record().get_int("a"), v.as_record().get_int("b"));
        }
        out.push_back(std::move(a));
    }
    return out;
}

std::optional<std::string> sky_asterism_shape_problem(const SkyAsterism& a) {
    std::string out;
    const auto add = [&out, &a](const std::string& m) {
        out += (out.empty() ? "" : "; ") + ("asterism " + a.id + ": " + m);
    };
    const auto n = static_cast<std::int64_t>(a.stars.size());
    for (std::size_t i = 0; i < a.stars.size(); ++i) {
        const SkyPoint& p = a.stars[i];
        if (p.x * p.x + p.y * p.y > 81) {
            add("star " + num(static_cast<std::int64_t>(i) + 1) + " lies outside radius 9");
        }
    }
    for (std::size_t i = 0; i < a.stars.size(); ++i) {
        for (std::size_t j = i + 1; j < a.stars.size(); ++j) {
            if (a.stars[i] == a.stars[j]) {
                add("stars " + num(static_cast<std::int64_t>(i) + 1) + " and " + num(static_cast<std::int64_t>(j) + 1) +
                    " coincide");
            }
        }
    }
    if (a.heart < 1 || a.heart > n) {
        add("heart " + num(a.heart) + " is not a star");
    }
    std::vector<std::pair<std::int64_t, std::int64_t>> seen;
    std::vector<std::int64_t> parent(a.stars.size());
    for (std::size_t i = 0; i < parent.size(); ++i) {
        parent[i] = static_cast<std::int64_t>(i);
    }
    const auto root = [&parent](std::int64_t v) {
        while (parent[static_cast<std::size_t>(v)] != v) {
            v = parent[static_cast<std::size_t>(v)];
        }
        return v;
    };
    for (std::size_t k = 0; k < a.lines.size(); ++k) {
        const auto [x, y] = a.lines[k];
        const std::string line = num(static_cast<std::int64_t>(k) + 1);
        if (x == y || x < 1 || y < 1 || x > n || y > n) {
            add("line " + line + " is bad");
            continue;
        }
        const std::pair<std::int64_t, std::int64_t> key{std::min(x, y), std::max(x, y)};
        if (std::find(seen.begin(), seen.end(), key) != seen.end()) {
            add("line " + line + " repeats");
            continue;
        }
        seen.push_back(key);
        const std::int64_t rx = root(x - 1), ry = root(y - 1);
        if (rx != ry) {
            parent[static_cast<std::size_t>(std::max(rx, ry))] = std::min(rx, ry);
        }
    }
    for (std::size_t i = 1; i < a.stars.size(); ++i) {
        if (root(static_cast<std::int64_t>(i)) != root(0)) {
            add("the figure is not connected");
            break;
        }
    }
    if (out.empty()) {
        return std::nullopt;
    }
    return out;
}

std::optional<std::size_t> sky_asterism_for(std::span<const SkyAsterism> asterisms, const db::GodRow& god,
                                             std::span<const db::RaceRow> races) {
    const std::string key = race_key(races, god.race);
    std::optional<std::size_t> best;
    int best_spec = -1;
    for (std::size_t i = 0; i < asterisms.size(); ++i) {
        const SkyAsterism& a = asterisms[i];
        const bool fits = (a.domain == 0 || a.domain == god.domain) && (a.camp == -1 || a.camp == god.camp) &&
                          (a.race == "any" || (!key.empty() && a.race == key));
        if (!fits) {
            continue;
        }
        const int spec = (a.domain != 0 ? 1 : 0) + (a.camp != -1 ? 1 : 0) + (a.race != "any" ? 1 : 0);
        if (spec > best_spec) {
            best_spec = spec;
            best = i;
        }
    }
    return best;
}

// --- 6 ------------------------------------------------------------------------------------

std::int64_t sky_band_of(const SkyTuning& t, std::int64_t tide) noexcept {
    return t.bands >= 1 ? sky_mod(tide, t.bands) : 0;
}

std::int64_t sky_band_dec_min(const SkyTuning& t, std::int64_t tide) noexcept {
    return t.dec_min_su + sky_band_of(t, tide) * t.band_step_su;
}

std::int64_t sky_centre_ra(std::int64_t tide) noexcept {
    return sky_mod(1680 * tide + 11820, SKY_TURN_SU);
}

bool sky_closer_than(std::int64_t ra1, std::int64_t dec1, std::int64_t ra2, std::int64_t dec2, std::int64_t theta) {
    return closer(unit_of(ra1, dec1), unit_of(ra2, dec2), theta);
}

SkyFigure sky_figure(std::uint64_t seed, const SkyTuning& t, std::int64_t god, std::int64_t camp, std::int64_t tide,
                     std::span<const SkyGridPoint> points, std::int64_t heart_seq) {
    const std::uint64_t key = stream_key(seed, streams::derive_sky_stars);
    SkyFigure f;
    const std::int64_t rc = sky_centre_ra(tide);
    f.ra = rc;
    f.dec = sky_band_dec_min(t, tide) + pick_in(key, 1, god, 0, 0, t.dec_max_su - t.dec_min_su + 1);
    f.rotation = pick_in(key, 1, god, 1, 0, 2 * t.rot_max + 1) - t.rot_max;
    const std::int64_t c = sky_cos_q14(70 * f.rotation, SKY_TURN_SU);
    const std::int64_t s = sky_sin_q14(70 * f.rotation, SKY_TURN_SU);
    f.scale = t.scale_min + pick_in(key, 1, god, 2, 0, t.scale_max - t.scale_min + 1);
    const std::int64_t u = t.unit_su;
    const std::int64_t j = t.jitter_su;
    const std::int64_t dc = f.dec;
    const auto to_sphere = [rc, dc](std::int64_t e, std::int64_t n, db::SkyStarRow& r) {
        r.dec = dc + n;
        const std::int64_t cosd = sky_cos_q14(r.dec, SKY_TURN_SU);
        if (cosd <= 0) {
            fail("sky: a star lies at or beyond a pole");
        }
        r.ra = sky_mod(rc + sky_rdiv(e * SKY_Q14, cosd), SKY_TURN_SU);
    };
    std::vector<std::pair<std::int64_t, std::int64_t>> local;
    for (const SkyGridPoint& p : points) {
        const std::int64_t e0 = p.x * u * f.scale;
        const std::int64_t n0 = p.y * u * f.scale;
        const std::int64_t e = sky_rdiv(e0 * c - n0 * s, 1000 * SKY_Q14) + pick_in(key, 2, god, p.seq, 0, 2 * j + 1) - j;
        const std::int64_t n = sky_rdiv(e0 * s + n0 * c, 1000 * SKY_Q14) + pick_in(key, 2, god, p.seq, 1, 2 * j + 1) - j;
        db::SkyStarRow r;
        r.god = god;
        r.role = p.seq == heart_seq ? SKY_ROLE_HEART : SKY_ROLE_FIGURE;
        r.seq = p.seq;
        r.gx = p.x;
        r.gy = p.y;
        if (r.role == SKY_ROLE_HEART) {
            r.mag = t.heart_mag_min + pick_in(key, 3, god, p.seq, 0, t.heart_mag_max - t.heart_mag_min + 1);
            r.colour = camp + 1;
        } else {
            r.mag = t.star_mag_min + pick_in(key, 3, god, p.seq, 0, t.star_mag_max - t.star_mag_min + 1);
            r.colour = 0;
        }
        to_sphere(e, n, r);
        local.emplace_back(e, n);
        f.stars.push_back(r);
    }
    // 6.4: loose stars.
    std::int64_t lmin = t.loose_good_min, lmax = t.loose_good_max;
    if (camp == 1) {
        lmin = t.loose_neutral_min;
        lmax = t.loose_neutral_max;
    } else if (camp == 2) {
        lmin = t.loose_evil_min;
        lmax = t.loose_evil_max;
    }
    const std::int64_t count = lmin + pick_in(key, 4, god, 0, 0, lmax - lmin + 1);
    const std::int64_t rl = sky_div(t.loose_r_units * u * f.scale, 1000);
    const std::int64_t gap2 = (2 * t.star_gap_su) * (2 * t.star_gap_su);
    for (std::int64_t q = 1; q <= count; ++q) {
        bool accepted = false;
        std::int64_t e = 0, n = 0;
        for (std::int64_t a = 0; a < 8 && !accepted; ++a) {
            e = pick_in(key, 4, god, q, 1 + 2 * a, 2 * rl + 1) - rl;
            n = pick_in(key, 4, god, q, 2 + 2 * a, 2 * rl + 1) - rl;
            if (e * e + n * n > rl * rl) {
                continue;
            }
            accepted = true;
            for (const auto& [pe, pn] : local) {
                if ((e - pe) * (e - pe) + (n - pn) * (n - pn) < gap2) {
                    accepted = false;
                    break;
                }
            }
        }
        if (!accepted) {
            ++f.loose_dropped;
            continue;
        }
        db::SkyStarRow r;
        r.god = god;
        r.role = SKY_ROLE_LOOSE;
        r.seq = q;
        r.mag = t.loose_mag_min + pick_in(key, 5, god, q, 0, t.loose_mag_max - t.loose_mag_min + 1);
        r.colour = 0;
        to_sphere(e, n, r);
        local.emplace_back(e, n);
        f.stars.push_back(r);
    }
    return f;
}

std::vector<db::SkyStarRow> sky_field_stars(std::uint64_t seed, const SkyTuning& t,
                                            std::span<const db::SkyStarRow> constellation_stars,
                                            std::int64_t& dropped) {
    std::vector<db::SkyStarRow> out;
    dropped = 0;
    if (t.field_stars <= 0) {
        return out;
    }
    const std::uint64_t key = stream_key(seed, streams::derive_sky_field);
    std::vector<Unit> fixed;
    fixed.reserve(constellation_stars.size());
    for (const db::SkyStarRow& s : constellation_stars) {
        fixed.push_back(unit_of(s.ra, s.dec));
    }
    const std::int64_t zmin = sky_sin_q30(t.field_dec_min_su, SKY_TURN_SU);
    for (std::int64_t q = 1; q <= t.field_stars; ++q) {
        bool accepted = false;
        std::int64_t ra = 0, dec = 0;
        for (std::int64_t a = 0; a < 8 && !accepted; ++a) {
            ra = pick_in(key, 1, q, 0, a, SKY_TURN_SU);
            const std::int64_t z = zmin + pick_in(key, 1, q, 1, a, SKY_Q30 - zmin + 1);
            std::int64_t lo = t.field_dec_min_su, hi = SKY_POLE_SU;
            while (lo < hi) {
                const std::int64_t mid = lo + sky_div(hi - lo, 2);
                if (sky_sin_q30(mid, SKY_TURN_SU) >= z) {
                    hi = mid;
                } else {
                    lo = mid + 1;
                }
            }
            dec = lo;
            const Unit v = unit_of(ra, dec);
            accepted = true;
            for (const Unit& w : fixed) {
                if (closer(v, w, t.field_gap_su)) {
                    accepted = false;
                    break;
                }
            }
        }
        if (!accepted) {
            ++dropped;
            continue;
        }
        db::SkyStarRow r;
        r.god = 0;
        r.role = SKY_ROLE_FIELD;
        r.seq = q;
        r.ra = ra;
        r.dec = dec;
        const std::int64_t span = t.field_mag_max - t.field_mag_min;
        r.mag = t.field_mag_min +
                static_cast<std::int64_t>(isqrt_u64(u64(pick_in(key, 2, q, 0, 0, span * span + 1))));
        r.colour = 0;
        out.push_back(r);
    }
    return out;
}

SkyStars sky_constellations(std::uint64_t seed, const SkyTuning& t, std::span<const db::GodRow> gods,
                            std::span<const db::RaceRow> races, const SkyTideOrder& order,
                            std::span<const SkyAsterism> asterisms) {
    SkyStars out;
    if (!order.full()) {
        return out;
    }
    std::vector<std::size_t> sorted;
    for (std::size_t i = 0; i < gods.size(); ++i) {
        sorted.push_back(i);
    }
    std::stable_sort(sorted.begin(), sorted.end(),
              [gods](std::size_t a, std::size_t b) { return gods[a].id < gods[b].id; });
    std::int64_t next_id = 1;
    for (const std::size_t gi : sorted) {
        const db::GodRow* g = &gods[gi];
        std::int64_t tide = 0;
        for (std::size_t i = 0; i < order.god_of_tide.size(); ++i) {
            if (order.god_of_tide[i] == g->id) {
                tide = static_cast<std::int64_t>(i) + 1;
            }
        }
        if (tide == 0) {
            fail("sky: god " + num(g->id) + " holds no tide");
        }
        const std::optional<std::size_t> pick = sky_asterism_for(asterisms, *g, races);
        if (!pick) {
            fail("sky: no asterism fits god " + num(g->id));
        }
        const SkyAsterism& a = asterisms[*pick];
        std::vector<SkyGridPoint> points;
        for (std::size_t i = 0; i < a.stars.size(); ++i) {
            points.push_back(SkyGridPoint{static_cast<std::int64_t>(i) + 1, a.stars[i].x, a.stars[i].y});
        }
        SkyFigure f = sky_figure(seed, t, g->id, g->camp, tide, points, a.heart);
        out.loose_dropped += f.loose_dropped;
        const std::int64_t base = next_id;
        for (db::SkyStarRow& r : f.stars) {
            r.id = next_id++;
            out.stars.push_back(r);
        }
        for (const auto& [x, y] : a.lines) {
            out.lines.push_back(db::SkyLineRow{base + std::min(x, y) - 1, base + std::max(x, y) - 1, g->id});
        }
        db::SkyConstellationRow c;
        c.god = g->id;
        c.tide = tide;
        c.asterism = a.id;
        c.name = a.name;
        c.ra = f.ra;
        c.dec = f.dec;
        c.rotation = f.rotation;
        c.scale = f.scale;
        c.stars = static_cast<std::int64_t>(f.stars.size());
        c.lines = static_cast<std::int64_t>(a.lines.size());
        out.constellations.push_back(std::move(c));
    }
    std::stable_sort(out.lines.begin(), out.lines.end(), [](const db::SkyLineRow& x, const db::SkyLineRow& y) {
        return x.a != y.a ? x.a < y.a : x.b < y.b;
    });
    // 7: separation.
    std::vector<Unit> units;
    units.reserve(out.stars.size());
    for (const db::SkyStarRow& s : out.stars) {
        units.push_back(unit_of(s.ra, s.dec));
    }
    for (std::size_t i = 0; i < out.stars.size(); ++i) {
        for (std::size_t k = i + 1; k < out.stars.size(); ++k) {
            const db::SkyStarRow& a = out.stars[i];
            const db::SkyStarRow& b = out.stars[k];
            if (a.god == b.god) {
                if (closer(units[i], units[k], t.star_gap_su)) {
                    fail("sky: stars of god " + num(a.god) + " are too close");
                }
            } else if (closer(units[i], units[k], t.gap_min_su)) {
                fail("sky: constellations of gods " + num(a.god) + " and " + num(b.god) + " overlap");
            }
        }
    }
    std::vector<db::SkyStarRow> field = sky_field_stars(seed, t, out.stars, out.field_dropped);
    for (db::SkyStarRow& r : field) {
        r.id = next_id++;
        out.stars.push_back(r);
    }
    return out;
}

}  // namespace worldgen::derive
