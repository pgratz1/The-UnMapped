#include "terrain/corruption.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <exception>
#include <new>
#include <string_view>
#include <utility>

#include "terrain/ground.hpp"
#include "terrain/vegetation.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/db/result.hpp"
#include "worldgen/history/event_catalogue.hpp"

namespace unmapped::terrain {

namespace history = worldgen::history;
namespace inspect = worldgen::inspect;

// --- 7.4 ---------------------------------------------------------------------------

std::uint32_t corruption_draw(std::uint64_t h, int e) noexcept {
    const auto low = static_cast<std::uint32_t>(mix64(h ^ CORRUPT_KEY ^ static_cast<std::uint64_t>(e)));
    return static_cast<std::uint32_t>((static_cast<std::uint64_t>(low) * 1000u) >> 32);
}

int corruption_dead_share(int c) noexcept { return c < 100 ? 0 : std::min(950, (c - 100) * 950 / 420); }
int corruption_shrub_keep(int c) noexcept { return 1000 - c * 7 / 10; }
int corruption_dry_share(int c) noexcept { return std::min(1000, c * 3 / 2); }
int corruption_bare_raise(int c) noexcept { return std::min(750, c * 3 / 4); }
int corruption_flower_keep(int c) noexcept { return std::max(0, 1000 - c * 5); }

std::array<int, 3> corruption_colour_factor(int c) noexcept {
    const int s = std::clamp(2 * c, 0, 1000);
    return {1000 - 420 * s / 1000, 1000 - 420 * s / 1000, 1000 - 300 * s / 1000};
}

int corruption_c_eff(int c, std::uint32_t stand) noexcept {
    if (c <= 0) {
        return 0;
    }
    const int jitter = (static_cast<int>((stand >> 8) & 0xFFu) - 128) * 150 / 128;
    return std::clamp(c + jitter, 0, 1000);
}

// --- 7.2 ---------------------------------------------------------------------------

namespace {

std::string name_or(const history::HistoryView& view, history::EntityType type, std::int64_t id, const char* word) {
    const std::string* n = view.name(type, id);
    return n != nullptr && !n->empty() ? *n : std::string(word) + " " + std::to_string(id);
}

std::int64_t kind_id(const history::HistoryView& view, std::string_view key) {
    const history::KindDef* k = view.catalogue().find(key);
    return k != nullptr ? k->id : -1;
}

std::uint64_t now_usec() {
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
}

}  // namespace

CorruptionFacts corruption_facts(const history::LoadedHistory& h, const inspect::MarkerIndex& index, std::int64_t year) {
    CorruptionFacts f;
    f.year = year;
    const history::HistoryView& view = h.view;
    const history::Timeline& tl = h.timeline;
    // Rows 1 to 4: open lairs at Y.
    for (const std::int64_t site : tl.sites_existing(year)) {
        const history::SiteState st = tl.site_at(site, year);
        if (!st.open || st.kind != 1) {
            continue;
        }
        CorruptionFacts::Lair l;
        l.site = site;
        l.x = st.x;
        l.y = st.y;
        l.site_name = name_or(view, history::EntityType::site, site, "site");
        if (st.monster != 0) {
            const history::MonsterState ms = tl.monster_at(st.monster, year);
            l.monster = st.monster;
            l.alive = ms.alive;
            l.awake = ms.awake;
            const worldgen::db::MonsterKindRow* kind = view.monster_kind_row(st.monster);
            l.wake = kind != nullptr ? kind->wake : 1;
            l.kind_name = kind != nullptr ? kind->name : std::string();
            l.monster_name = name_or(view, history::EntityType::monster, st.monster, "monster");
        }
        f.lairs.push_back(std::move(l));
    }
    // Row 5: living monsters with no open lair.
    for (const worldgen::db::MonsterRow& m : view.monster_rows()) {
        const history::MonsterState ms = tl.monster_at(m.id, year);
        if (!ms.alive) {
            continue;
        }
        if (ms.lair_site != 0 && tl.site_at(ms.lair_site, year).open) {
            continue;
        }
        if (m.born_event < 1 || static_cast<std::size_t>(m.born_event) > view.events().size()) {
            continue;
        }
        const auto place = index.event_place(h, m.born_event);
        if (!place) {
            continue;
        }
        f.roamers.push_back(CorruptionFacts::Roamer{m.id, (*place)[0], (*place)[1],
                                                    name_or(view, history::EntityType::monster, m.id, "monster")});
    }
    // Rows 6 and 7: events of year <= Y.
    const std::int64_t blight = kind_id(view, "blight");
    const std::int64_t hold_lost = kind_id(view, "hold_lost");
    for (const history::HistoryView::Event& e : view.events()) {
        if (e.row.year > year) {
            break;  // events are in id order, years ascending
        }
        if (e.row.kind != blight && e.row.kind != hold_lost) {
            continue;
        }
        const auto place = index.event_place(h, e.row.id);
        if (!place) {
            continue;
        }
        if (e.row.kind == blight) {
            f.blights.push_back(CorruptionFacts::Blight{e.row.id, e.row.year, (*place)[0], (*place)[1]});
            continue;
        }
        CorruptionFacts::HoldLost hl;
        hl.event = e.row.id;
        hl.year = e.row.year;
        hl.x = (*place)[0];
        hl.y = (*place)[1];
        for (const worldgen::db::EventParticipantRow& p : e.participants) {
            if (p.entity_type == static_cast<std::int64_t>(history::EntityType::monster)) {
                hl.monster = p.entity_id;
                break;
            }
        }
        if (hl.monster != 0) {
            hl.alive = tl.monster_at(hl.monster, year).alive;
            for (const worldgen::db::MonsterRow& m : view.monster_rows()) {
                if (m.id == hl.monster && m.died) {
                    hl.died = *m.died;
                }
            }
        }
        f.holds.push_back(hl);
    }
    // Rows 8 and 9: ruins overrun or by plague.
    for (const worldgen::db::SettlementRow& s : h.tables.settlements) {
        const history::SettlementState st = tl.settlement_state(s.id, year);
        if (!st.exists || (st.ending != 2 && st.ending != 3)) {
            continue;
        }
        const std::int64_t ruined = index.ruined_year(s.id);
        if (ruined < 0 || ruined > year) {
            continue;
        }
        f.ruins.push_back(CorruptionFacts::Ruin{s.id, st.ending, ruined, s.x, s.y,
                                                name_or(view, history::EntityType::settlement, s.id, "settlement")});
    }
    // Row 10: land held by an evil people.
    for (const std::int64_t region : tl.region_ids()) {
        const history::RegionHolding held = tl.region_holder(region, year);
        if (held.civ == 0) {
            continue;
        }
        const auto info = view.civilization_info(held.civ);
        if (!info) {
            continue;
        }
        const worldgen::db::RaceRow* race = nullptr;
        for (const worldgen::db::RaceRow& r : h.tables.races) {
            if (r.id == info->race) {
                race = &r;
            }
        }
        if (race == nullptr || race->camp != 2) {
            continue;
        }
        const std::string* plural = view.race_plural(info->race);
        f.lands.push_back(CorruptionFacts::EvilLand{region, held.civ,
                                                    name_or(view, history::EntityType::civilization, held.civ, "civilization"),
                                                    plural != nullptr ? *plural : race->plural});
    }
    return f;
}

std::vector<CorruptionSource> corruption_sources(const CorruptionFacts& f) {
    std::vector<CorruptionSource> out;
    const std::int64_t Y = f.year;
    const auto add = [&out](int row, std::int64_t id, std::int64_t x, std::int64_t y, std::int64_t s, std::string text) {
        if (s <= 0) {
            return;
        }
        CorruptionSource src;
        src.row = row;
        src.id = id;
        src.x = static_cast<int>(x);
        src.y = static_cast<int>(y);
        src.s = static_cast<int>(std::min<std::int64_t>(s, 1000));
        src.r0 = SOURCE_RADII[static_cast<std::size_t>(row - 1)][0];
        src.r1 = SOURCE_RADII[static_cast<std::size_t>(row - 1)][1];
        src.text = std::move(text);
        out.push_back(std::move(src));
    };
    const auto lair_row = [](const CorruptionFacts::Lair& l) {
        if (l.monster == 0 || !l.alive) {
            return 4;
        }
        if (l.wake == 2 || l.wake == 3) {
            return 3;
        }
        return l.awake ? 1 : 2;
    };
    const auto lair_text = [](const CorruptionFacts::Lair& l) {
        if (l.monster == 0 || !l.alive) {
            return "lair " + l.site_name;
        }
        return "lair " + l.site_name + " of " + l.monster_name + " (" + l.kind_name + ")";
    };
    static constexpr std::array<int, 4> LAIR_S = {800, 500, 1000, 200};
    for (int row = 1; row <= 4; ++row) {
        for (const CorruptionFacts::Lair& l : f.lairs) {
            if (lair_row(l) == row) {
                add(row, l.site, l.x, l.y, LAIR_S[static_cast<std::size_t>(row - 1)], lair_text(l));
            }
        }
    }
    for (const CorruptionFacts::Roamer& m : f.roamers) {
        add(5, m.monster, m.x, m.y, 400, m.name + " abroad");
    }
    for (const CorruptionFacts::Blight& b : f.blights) {
        if (b.year <= Y) {
            add(6, b.event, b.x, b.y, 1000 * (400 - (Y - b.year)) / 400, "blight of " + std::to_string(b.year));
        }
    }
    for (const CorruptionFacts::HoldLost& hl : f.holds) {
        if (hl.year > Y) {
            continue;
        }
        std::int64_t s = 900;
        if (!hl.alive) {
            const std::int64_t died = hl.monster != 0 && hl.died >= 0 && hl.died <= Y ? hl.died : hl.year;
            s = 900 * (300 - (Y - died)) / 300;
        }
        add(7, hl.event, hl.x, hl.y, s, "hold lost in " + std::to_string(hl.year));
    }
    for (int ending = 2; ending <= 3; ++ending) {
        for (const CorruptionFacts::Ruin& r : f.ruins) {
            if (r.ending != ending || r.ruined_year > Y) {
                continue;
            }
            const std::int64_t age = Y - r.ruined_year;
            const std::int64_t s = ending == 2 ? 400 * (500 - age) / 500 : 200 * (200 - age) / 200;
            add(ending == 2 ? 8 : 9, r.settlement, r.x, r.y, s,
                "ruin of " + r.name + " (" + (ending == 2 ? "overrun" : "plague") + ", " + std::to_string(r.ruined_year) + ")");
        }
    }
    for (const CorruptionFacts::EvilLand& l : f.lands) {
        add(10, l.region, 0, 0, 100, "land of " + l.civ_name + " (" + l.race_plural + ")");
    }
    return out;
}

std::int64_t first_corruption_year(const history::LoadedHistory& h, const inspect::MarkerIndex& index) {
    const std::int64_t end = h.timeline.end_year();
    for (std::int64_t y = 0; y <= end; ++y) {
        if (!corruption_sources(corruption_facts(h, index, y)).empty()) {
            return y;
        }
    }
    return -1;
}

CorruptionLoad load_corruption(const worldgen::db::WorldReader& reader, std::optional<std::int64_t> year, bool first_year, FairyFacts* fairy) {
    CorruptionLoad out;
    const std::uint64_t t0 = now_usec();
    const auto fail = [&out](std::string code, std::string message) {
        out.status = MarkerStatus::failed;
        out.code = std::move(code);
        out.message = std::move(message);
        out.sources.clear();
        return out;
    };
    try {
        worldgen::db::Result<history::LoadedHistory> loaded = history::load_history(reader);
        if (!loaded.ok()) {
            const worldgen::db::Error& error = loaded.error();
            if (error.code == worldgen::db::ErrorCode::history_missing) {
                out.status = MarkerStatus::none;
                out.code = worldgen::db::error_code_name(error.code);
                out.message = error.message;
                return out;
            }
            return fail(worldgen::db::error_code_name(error.code), error.message);
        }
        const history::LoadedHistory& h = loaded.value();
        worldgen::db::Result<inspect::MarkerIndex> index = inspect::MarkerIndex::load(reader, h);
        if (!index.ok()) {
            return fail(worldgen::db::error_code_name(index.error().code), index.error().message);
        }
        out.end_year = h.timeline.end_year();
        out.year = year ? std::min(*year, out.end_year) : out.end_year;
        out.sources = corruption_sources(corruption_facts(h, index.value(), out.year));
        if (first_year) {
            out.first_year = first_corruption_year(h, index.value());
        }
        if (fairy != nullptr) {
            *fairy = fairy_facts(h, out.year);
        }
        out.status = MarkerStatus::loaded;
        out.usec = now_usec() - t0;
        return out;
    } catch (const std::bad_alloc&) {
        return fail("out_of_memory", "out of memory while reading the corruption sources");
    } catch (const std::exception& e) {
        return fail("fatal_error", e.what());
    }
}

// --- 7.3 ---------------------------------------------------------------------------

int corruption_fall(std::int64_t d, int r0, int r1) noexcept {
    if (d <= r0) {
        return 1000;
    }
    if (d >= r1) {
        return 0;
    }
    return static_cast<int>((static_cast<std::int64_t>(r1) - d) * 1000 / (r1 - r0));
}

CorruptionGrid corruption_grid(int n, std::span<const CorruptionSource> sources, std::span<const std::uint16_t> region) {
    CorruptionGrid g;
    g.n = n;
    const std::size_t total = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    g.c.assign(total, 0);
    g.nearest.assign(total, -1);
    std::vector<std::int32_t> by_region;  // row 10: the first source of each region id
    for (std::size_t i = 0; i < sources.size(); ++i) {
        const CorruptionSource& s = sources[i];
        if (s.row == 10) {
            if (s.id >= 0 && s.id < 65536) {
                const auto r = static_cast<std::size_t>(s.id);
                if (by_region.size() <= r) {
                    by_region.resize(r + 1, -1);
                }
                if (by_region[r] < 0) {
                    by_region[r] = static_cast<std::int32_t>(i);
                }
            }
            continue;
        }
        const int reach = s.r1 / 16 + 1;
        const int x0 = std::max(0, s.x - reach);
        const int x1 = std::min(n - 1, s.x + reach);
        const int y0 = std::max(0, s.y - reach);
        const int y1 = std::min(n - 1, s.y + reach);
        for (int y = y0; y <= y1; ++y) {
            const std::int64_t dy = 16 * static_cast<std::int64_t>(y - s.y);
            for (int x = x0; x <= x1; ++x) {
                const std::int64_t dx = 16 * static_cast<std::int64_t>(x - s.x);
                const std::int64_t d = isqrt64(dx * dx + dy * dy);
                const int v = s.s * corruption_fall(d, s.r0, s.r1) / 1000;
                const std::size_t c = static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x);
                if (v > static_cast<int>(g.c[c])) {
                    g.c[c] = static_cast<std::uint16_t>(std::min(1000, v));
                    g.nearest[c] = static_cast<std::int32_t>(i);
                }
            }
        }
    }
    if (!by_region.empty() && region.size() == total) {
        for (std::size_t c = 0; c < total; ++c) {
            const std::size_t r = region[c];
            if (r >= by_region.size() || by_region[r] < 0) {
                continue;
            }
            const std::int32_t i = by_region[r];
            const int v = sources[static_cast<std::size_t>(i)].s;
            if (v > static_cast<int>(g.c[c])) {
                g.c[c] = static_cast<std::uint16_t>(std::min(1000, v));
                g.nearest[c] = i;
            }
        }
    }
    return g;
}

CorruptionStats corruption_stats(const CorruptionGrid& g) {
    CorruptionStats st;
    for (std::size_t i = 0; i < g.c.size(); ++i) {
        const int v = g.c[i];
        st.above_300 += v > 300 ? 1u : 0u;
        if (v > st.largest) {
            st.largest = v;
            st.largest_cell = static_cast<std::int64_t>(i);
        }
    }
    return st;
}

std::optional<std::array<int, 2>> corruption_peak(const CorruptionGrid& g) {
    const CorruptionStats st = corruption_stats(g);
    if (st.largest_cell < 0 || g.n <= 0) {
        return std::nullopt;
    }
    return std::array<int, 2>{static_cast<int>(st.largest_cell % g.n), static_cast<int>(st.largest_cell / g.n)};
}

std::optional<WoodedSource> corruption_wooded_source(const VegetationInputs& in, std::span<const CorruptionSource> sources) {
    if (in.layout == nullptr) {
        return std::nullopt;
    }
    const Layout& layout = *in.layout;
    std::optional<WoodedSource> best;
    for (std::size_t i = 0; i < sources.size(); ++i) {
        const CorruptionSource& s = sources[i];
        if (s.row == 10 || s.s < AT_CORRUPTION_MIN_S || s.r0 <= 0) {
            continue;
        }
        const Vec2 at = cell_to_world(layout, s.x, s.y);
        const int reach = s.r0 / 16 + 2;
        const double r2 = static_cast<double>(s.r0) * static_cast<double>(s.r0);
        int trees = 0;
        for (const Candidate& c : place_candidates(in, s.x - reach, s.y - reach, s.x + reach + 1, s.y + reach + 1)) {
            if (c.kind > 1) {
                continue;
            }
            const double dx = static_cast<double>(c.instance.x) - static_cast<double>(at.x);
            const double dz = static_cast<double>(c.instance.z) - static_cast<double>(at.z);
            trees += dx * dx + dz * dz <= r2 ? 1 : 0;
        }
        if (trees > 0 && (!best || trees > best->trees)) {
            best = WoodedSource{i, trees};
        }
    }
    return best;
}

std::string corruption_fraction(int c) {
    c = std::clamp(c, 0, 1000);
    const int hundredths = c / 10;
    std::string frac = std::to_string(hundredths % 100);
    if (frac.size() < 2) {
        frac.insert(frac.begin(), '0');
    }
    return std::to_string(hundredths / 100) + "." + frac;
}

std::string corruption_status_line(std::span<const CorruptionSource> sources, std::int64_t year, const CorruptionGrid& grid) {
    const CorruptionStats st = corruption_stats(grid);
    // One cell is 16 m x 16 m = 256 m2; tenths of a km2, rounded.
    const std::uint64_t tenths = (st.above_300 * 256u + 50000u) / 100000u;
    std::string text = "corruption: " + std::to_string(sources.size()) + " sources at year " + std::to_string(year) + ", " +
                       std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + " km\xC2\xB2 above 0.3, largest " +
                       corruption_fraction(st.largest);
    if (st.largest_cell >= 0) {
        const std::int32_t i = grid.nearest[static_cast<std::size_t>(st.largest_cell)];
        if (i >= 0 && static_cast<std::size_t>(i) < sources.size()) {
            text += " at " + sources[static_cast<std::size_t>(i)].text;
        }
    }
    return text;
}

void corrupt_colours(std::span<std::uint8_t> pixels, int channels, std::span<const std::uint16_t> c, std::span<const std::uint8_t> land) {
    if (channels < 3) {
        return;
    }
    const std::size_t cells = std::min(pixels.size() / static_cast<std::size_t>(channels), c.size());
    for (std::size_t i = 0; i < cells; ++i) {
        if (c[i] == 0 || (!land.empty() && (i >= land.size() || land[i] == 0))) {
            continue;
        }
        const std::array<int, 3> f = corruption_colour_factor(c[i]);
        std::uint8_t* p = pixels.data() + i * static_cast<std::size_t>(channels);
        for (std::size_t k = 0; k < 3; ++k) {
            p[k] = static_cast<std::uint8_t>((static_cast<int>(p[k]) * f[k] + 500) / 1000);
        }
    }
}

// --- 9 -----------------------------------------------------------------------------

std::string model_info_text(const ModelInfo& info, const Layout& layout) {
    const bool valid = info.slot >= 0 && info.slot < SPECIES_SLOTS;
    std::string text = valid ? SPECIES[static_cast<std::size_t>(info.slot)].name : "placeholder";
    if (info.asset == nullptr) {
        text += " (placeholder)";
    } else {
        const ModelAsset& a = *info.asset;
        text += " (" + a.variant + "), asset " + a.name + "; ";
        if (a.is_woodland()) {
            text += "WOODLAND shape by " + a.author + ", CC0-1.0; CC0 textures";
        } else if (a.licence == "CC0-1.0") {
            text += a.source + ", CC0-1.0";
        } else {
            text += "\"" + a.title + "\" by " + a.author + ", " + a.licence;
        }
    }
    if (info.c_eff > 0 && info.source != nullptr) {
        text += "; corruption " + corruption_fraction(info.c_eff) + " from " + info.source->text;
        if (info.source->row != 10) {
            const Vec2 at = cell_to_world(layout, info.source->x, info.source->y);
            const float dx = at.x - info.X;
            const float dz = at.z - info.Z;
            const double d = std::sqrt(static_cast<double>(dx) * static_cast<double>(dx) + static_cast<double>(dz) * static_cast<double>(dz));
            text += ", " + std::to_string(static_cast<long long>(d)) + " m " + bearing_word(dx, dz);
        }
    } else {
        text += "; corruption 0";
    }
    if (valid) {
        const int kind = SPECIES[static_cast<std::size_t>(info.slot)].kind;
        if (kind == DEAD_KIND || kind == STUMP_KIND) {
            text += info.corrupted ? "; dead by corruption" : "; natural dead";
        }
    }
    return text;
}

}  // namespace unmapped::terrain
