// P6-08a 17: the report sections [moods] and [creatures] (world report v16).

#include <algorithm>
#include <array>
#include <cstdint>
#include <new>
#include <string>
#include <vector>

#include "derive/marks_internal.hpp"
#include "inspect/derived_world.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/creatures.hpp"
#include "worldgen/derive/moods.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/creature_index.hpp"
#include "worldgen/inspect/land_mood_index.hpp"
#include "worldgen/inspect/route_index.hpp"
#include "worldgen/inspect/site_index.hpp"

namespace worldgen::inspect {

namespace {

std::string num(std::int64_t v) {
    return db::format_i64(v);
}

std::int64_t permille(std::int64_t a, std::int64_t b) {
    return b > 0 ? a * 1000 / b : 0;
}

template <std::size_t N>
std::string slashed(const std::array<std::int64_t, N>& v) {
    std::string out;
    for (std::size_t i = 0; i < N; ++i) {
        out += (i == 0 ? "" : "/") + num(v[i]);
    }
    return out;
}

std::int64_t meta_int(const db::WorldReader& world, const std::string& key) {
    const std::optional<std::int64_t> v = derive::parse_meta_integer(world.meta(key));
    return v.value_or(0);
}

}  // namespace

db::Result<std::string> moods_section(const db::WorldReader& world) {
    try {
        db::Result<history::LoadedHistory> loaded = history::load_history(world);
        if (!loaded.ok()) {
            return loaded.error();
        }
        db::Result<LandMoodIndex> index = LandMoodIndex::load(world, &loaded.value(), nullptr, nullptr);
        if (!index.ok()) {
            return index.error();
        }
        const LandMoodIndex& ix = index.value();
        db::Result<std::vector<db::RegionRow>> regions = db::read_region_rows(world);
        if (!regions.ok()) {
            return regions.error();
        }
        const std::int64_t end = loaded.value().tables.end_year;
        const std::int32_t n = static_cast<std::int32_t>(world.map_size());
        std::array<std::int64_t, 3> by_mood{};
        std::array<std::int64_t, 26> by_source{};
        std::array<std::int64_t, 3> foci{};
        std::int64_t region_rows = 0, cores = 0, ended = 0;
        const std::size_t cells = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
        std::vector<std::uint8_t> bits(cells, 0U);  // 1 corrupted, 2 enchanted, 4 hallowed, 8 core
        const std::span<const std::uint16_t> rl = ix.region_layer();
        for (const LandMoodRow& m : ix.rows()) {
            if (m.mood >= 1 && m.mood <= 3) {
                ++by_mood[static_cast<std::size_t>(m.mood - 1)];
            }
            if (m.source >= 1 && m.source <= derive::MOOD_SOURCE_COUNT) {
                ++by_source[static_cast<std::size_t>(m.source - 1)];
            }
            if (derive::is_focus_source(m.source)) {
                ++foci[static_cast<std::size_t>(m.source - derive::MOOD_SRC_RING)];
            }
            region_rows += m.radius == 0 ? 1 : 0;
            cores += m.source == derive::MOOD_SRC_BLIGHT ? 1 : 0;
            ended += m.to_year ? 1 : 0;
            std::int64_t x0 = 0, x1 = n - 1, y0 = 0, y1 = n - 1;
            if (m.radius > 0) {
                x0 = std::max<std::int64_t>(0, m.x - m.radius);
                x1 = std::min<std::int64_t>(n - 1, m.x + m.radius);
                y0 = std::max<std::int64_t>(0, m.y - m.radius);
                y1 = std::min<std::int64_t>(n - 1, m.y + m.radius);
            } else {
                const db::RegionRow* r = derive::marks_detail::by_id(std::span<const db::RegionRow>(regions.value()), m.region);
                if (r == nullptr) {
                    continue;
                }
                // Audit A4: the box clamped to the map, as for_cover does.
                x0 = std::max<std::int64_t>(0, r->x_min);
                x1 = std::min<std::int64_t>(n - 1, r->x_max);
                y0 = std::max<std::int64_t>(0, r->y_min);
                y1 = std::min<std::int64_t>(n - 1, r->y_max);
            }
            const bool holds = m.from_year <= end && (!m.to_year || end < *m.to_year);
            const auto bit = static_cast<std::uint8_t>(1U << static_cast<unsigned>(m.mood - 1));
            for (std::int64_t y = y0; y <= y1; ++y) {
                for (std::int64_t x = x0; x <= x1; ++x) {
                    const auto xi = static_cast<std::int32_t>(x), yi = static_cast<std::int32_t>(y);
                    const std::size_t c = static_cast<std::size_t>(y * n + x);
                    if (holds && mood_covers(m, xi, yi, ix.region_layer(), ix.biome_layer(), ix.woodland(), n)) {
                        bits[c] |= bit;
                    }
                    if (m.source == derive::MOOD_SRC_BLIGHT && mood_core_covers(m, xi, yi)) {
                        bits[c] |= 8U;
                    }
                }
            }
        }
        std::int64_t land = 0, core_cells = 0;
        std::array<std::int64_t, 4> covered{};
        for (std::size_t c = 0; c < cells; ++c) {
            core_cells += (bits[c] & 8U) != 0U ? 1 : 0;
            if (c < rl.size() && rl[c] > 0U) {
                ++land;
                for (unsigned k = 0; k < 3; ++k) {
                    covered[k] += (bits[c] >> k & 1U) != 0U ? 1 : 0;
                }
                covered[3] += (bits[c] & 7U) != 0U ? 1 : 0;
            }
        }
        if (rl.empty()) {
            // A world without mood rows holds no layer in the index: count land from the file.
            db::Result<std::vector<std::int64_t>> r = read_layer_values(world, "region");
            if (!r.ok()) {
                return r.error();
            }
            for (const std::int64_t v : r.value()) {
                land += v > 0 ? 1 : 0;
            }
        }
        std::array<std::int64_t, 4> cover_pm{};
        for (std::size_t k = 0; k < 4; ++k) {
            cover_pm[k] = permille(covered[k], land);
        }
        std::string out = "[moods]\n";
        out += "moods = " + num(static_cast<std::int64_t>(ix.rows().size())) + "\n";
        out += "by_mood = " + slashed(by_mood) + "\n";
        out += "by_source = " + slashed(by_source) + "\n";
        out += "region_moods = " + num(region_rows) + "\n";
        out += "foci = " + slashed(foci) + "\n";
        out += "blight_cores = " + num(cores) + "/" + num(core_cells) + "\n";
        out += "ended = " + num(ended) + "\n";
        out += "covered_land_permille = " + slashed(cover_pm) + "\n";
        out += "foci_short = " + num(meta_int(world, std::string(derive::MOODS_META_FOCI_SHORT))) + "\n";
        out += "bless_unplaced = " + num(meta_int(world, std::string(derive::MOODS_META_BLESS_UNPLACED))) + "\n";
        out += "curse_unplaced = " + num(meta_int(world, std::string(derive::MOODS_META_CURSE_UNPLACED))) + "\n";
        out += "court_unplaced = " + num(meta_int(world, std::string(derive::MOODS_META_COURT_UNPLACED))) + "\n";
        out += "corrupt_floor = " + num(meta_int(world, std::string(derive::MOODS_META_FLOOR_ADDED))) + "/" +
               num(meta_int(world, std::string(derive::MOODS_META_FLOOR_SHORT))) + "\n";
        return out;
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while building the moods section"};
    }
}

db::Result<std::string> creatures_section(const db::WorldReader& world) {
    try {
        db::Result<history::LoadedHistory> loaded = history::load_history(world);
        if (!loaded.ok()) {
            return loaded.error();
        }
        db::Result<CreatureIndex> index =
            CreatureIndex::load(world, &loaded.value(), nullptr, nullptr, nullptr, nullptr, nullptr);
        if (!index.ok()) {
            return index.error();
        }
        const CreatureIndex& ix = index.value();
        db::Result<std::vector<db::DungeonTableRow>> dungeons = db::read_dungeon_rows(world);
        if (!dungeons.ok()) {
            return dungeons.error();
        }
        std::array<std::int64_t, 6> by_role{};
        std::array<std::int64_t, 15> by_anchor{};
        std::array<std::int64_t, 3> by_temper{};
        std::array<std::int64_t, 8> by_nature{};
        std::int64_t undead = 0;
        std::vector<std::int64_t> placed;
        for (const CreaturePlaceRow& p : ix.places()) {
            const CreatureKindRow* k = ix.kind(p.kind);
            if (p.role >= 1 && p.role <= 6) {
                ++by_role[static_cast<std::size_t>(p.role - 1)];
            }
            if (p.anchor >= 1 && p.anchor <= derive::ANCHOR_COUNT) {
                ++by_anchor[static_cast<std::size_t>(p.anchor - 1)];
            }
            if (k != nullptr) {
                ++by_temper[static_cast<std::size_t>(k->temper - 1)];
                ++by_nature[static_cast<std::size_t>(k->nature - 1)];
                undead += k->nature == derive::NATURE_UNDEAD ? 1 : 0;
            }
            placed.push_back(p.kind);
        }
        std::stable_sort(placed.begin(), placed.end());
        placed.erase(std::unique(placed.begin(), placed.end()), placed.end());
        // [r2] the eligible mines and lairs, the hearts and the clear cells (5, 6.3a).
        derive::CreatureEligibility elig;
        std::vector<db::LandMoodTableRow> mood_rows;
        std::int64_t friendly_short = 0;
        if (ix.has_creatures()) {
            db::Result<std::vector<db::CreatureKindTableRow>> kinds = db::read_creature_kind_rows(world);
            if (!kinds.ok()) {
                return kinds.error();
            }
            db::Result<std::vector<db::CreatureRuleTableRow>> rules = db::read_creature_rule_rows(world);
            if (!rules.ok()) {
                return rules.error();
            }
            detail::DerivedWorld dw;
            if (const std::optional<db::Error> e = detail::load_derived_world(world, loaded.value(), true, dw)) {
                return *e;
            }
            const derive::CreaturesInput input =
                detail::creatures_input_of(dw, loaded.value(), kinds.value(), rules.value());
            const derive::CreaturesMeta meta =
                derive::creatures_meta_from([&world](const std::string& key) { return world.meta(key); });
            elig = derive::creature_eligibility(input, meta.tuning);
            mood_rows = dw.moods;
            friendly_short = meta.floor.friendly_short;
        }
        const auto eligible = [](const std::vector<std::int64_t>& v, std::int64_t site) {
            return std::binary_search(v.begin(), v.end(), site);
        };
        std::stable_sort(elig.mines.begin(), elig.mines.end());
        std::stable_sort(elig.lairs.begin(), elig.lairs.end());
        std::int64_t occupied = 0, occupied_undead = 0, mines = 0, mines_empty = 0, lairs = 0, lairs_empty = 0;
        std::int64_t e_mines = 0, e_mines_empty = 0, e_lairs = 0, e_lairs_empty = 0;
        const std::vector<db::MonsterKindRow>& mk = loaded.value().tables.monster_kinds;
        for (const db::DungeonTableRow& d : dungeons.value()) {
            const Occupant o = ix.occupant_of(d.site);
            const bool empty = o.type == 0;
            occupied += empty ? 0 : 1;
            if (o.type == 5) {
                ++occupied_undead;
            } else if (o.type == 7) {
                const db::MonsterKindRow* m = derive::marks_detail::by_id(std::span<const db::MonsterKindRow>(mk), o.id);
                occupied_undead += m != nullptr && m->wake == 2 ? 1 : 0;
            } else if (o.type == 8) {
                const CreaturePlaceRow* p = ix.place(o.id);
                const CreatureKindRow* k = p != nullptr ? ix.kind(p->kind) : nullptr;
                occupied_undead += k != nullptr && k->nature == derive::NATURE_UNDEAD ? 1 : 0;
            }
            if (d.origin == 2) {
                ++mines;
                mines_empty += empty ? 1 : 0;
                if (eligible(elig.mines, d.site)) {
                    ++e_mines;
                    e_mines_empty += empty ? 1 : 0;
                }
            } else if (d.origin == 5) {
                ++lairs;
                lairs_empty += empty ? 1 : 0;
                if (eligible(elig.lairs, d.site)) {
                    ++e_lairs;
                    e_lairs_empty += empty ? 1 : 0;
                }
            }
        }
        std::string out = "[creatures]\n";
        out += "kinds = " + num(static_cast<std::int64_t>(ix.kinds().size())) + "/";
        std::int64_t rules = 0;
        for (const CreatureKindRow& k : ix.kinds()) {
            rules += static_cast<std::int64_t>(ix.rules_of(k.id).size());
        }
        out += num(rules) + "\n";
        out += "places = " + num(static_cast<std::int64_t>(ix.places().size())) + "\n";
        out += "by_role = " + slashed(by_role) + "\n";
        out += "by_anchor = " + slashed(by_anchor) + "\n";
        out += "by_temper = " + slashed(by_temper) + "\n";
        out += "by_nature = " + slashed(by_nature) + "\n";
        out += "kinds_placed = " + num(static_cast<std::int64_t>(placed.size())) + "\n";
        out += "undead_places = " + num(undead) + "\n";
        out += "dungeons_occupied = " + num(occupied) + "/" + num(static_cast<std::int64_t>(dungeons.value().size())) + "\n";
        out += "dungeons_undead = " + num(occupied_undead) + "\n";
        out += "mines_empty = " + num(e_mines_empty) + "/" + num(e_mines) + "/" + num(mines_empty) + "/" + num(mines) + "\n";
        out += "lairs_empty = " + num(e_lairs_empty) + "/" + num(e_lairs) + "/" + num(lairs_empty) + "/" + num(lairs) + "\n";
        // [r2] hearts, dwellers and friendly places.
        std::int64_t heart_places = 0, friendly = 0;
        for (const CreaturePlaceRow& p : ix.places()) {
            heart_places += p.anchor == derive::ANCHOR_HEART ? 1 : 0;
            const CreatureKindRow* k = ix.kind(p.kind);
            friendly += k != nullptr && k->temper == derive::TEMPER_FRIENDLY ? 1 : 0;
        }
        out += "hearts = " + num(elig.hearts) + "/" + num(heart_places) + "\n";
        const std::int64_t end = loaded.value().tables.end_year;
        const auto n = static_cast<std::int64_t>(world.map_size());
        const auto covers_place = [&ix](const db::LandMoodTableRow& m) {
            for (const CreaturePlaceRow& p : ix.places()) {
                const std::int64_t dx = p.x - m.x, dy = p.y - m.y;
                if (dx * dx + dy * dy <= m.radius * m.radius) {
                    return true;
                }
            }
            return false;
        };
        std::array<std::int64_t, 6> dwell{};
        for (const db::LandMoodTableRow& m : mood_rows) {
            if (m.radius < 1) {
                continue;
            }
            if (derive::is_focus_source(m.source)) {
                ++dwell[1];
                dwell[0] += covers_place(m) ? 1 : 0;
                continue;
            }
            if (m.mood == derive::MOOD_ENCHANTED || !derive::land_mood_holds(m, end) || m.x < 0 || m.y < 0 ||
                m.x >= n || m.y >= n || elig.clear.empty() ||
                elig.clear[static_cast<std::size_t>(m.y * n + m.x)] == 0U) {
                continue;
            }
            const std::size_t at = m.mood == derive::MOOD_HALLOWED ? 2 : 4;
            ++dwell[at + 1];
            dwell[at] += covers_place(m) ? 1 : 0;
        }
        out += "dwellers = " + slashed(dwell) + "\n";
        out += "friendly = " + num(friendly) + "/" + num(friendly_short) + "\n";
        out += "floor = " + num(meta_int(world, std::string(derive::CREATURES_META_FLOOR_ADDED))) + "/" +
               num(meta_int(world, std::string(derive::CREATURES_META_SHORT_PLACES))) + "/" +
               num(meta_int(world, std::string(derive::CREATURES_META_SHORT_KINDS))) + "/" +
               num(meta_int(world, std::string(derive::CREATURES_META_SHORT_GENTLE))) + "\n";
        out += "kin_removed = " + num(meta_int(world, std::string(derive::CREATURES_META_KIN_REMOVED))) + "\n";  // v21
        return out;
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while building the creatures section"};
    }
}

}  // namespace worldgen::inspect

namespace worldgen::inspect {

db::Result<std::string> creatures_listing(const db::WorldReader& world) {
    try {
        std::string out = "# worldgen creatures v1\n";
        const std::vector<std::string> stages = world.stages();
        if (std::find(stages.begin(), stages.end(), "creatures") == stages.end()) {
            return out;
        }
        db::Result<history::LoadedHistory> loaded = history::load_history(world);
        if (!loaded.ok()) {
            return loaded.error();
        }
        db::Result<CreatureIndex> index =
            CreatureIndex::load(world, &loaded.value(), nullptr, nullptr, nullptr, nullptr, nullptr);
        if (!index.ok()) {
            return index.error();
        }
        // The why text reads only the index's resolved phrases; the other
        // indices are empty stand-ins.
        const SiteIndex sites = SiteIndex::from_rows({}, {}, {}, 1);
        const LandMoodIndex moods = LandMoodIndex::from_rows({}, {}, {}, {}, 1);
        for (const CreaturePlaceRow& p : index.value().places()) {
            out += "p" + num(p.id) + " " + num(p.x) + "," + num(p.y) + " " +
                   creature_why_text(index.value(), sites, moods, p) + "\n";
        }
        return out;
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while listing the creatures"};
    }
}

}  // namespace worldgen::inspect
