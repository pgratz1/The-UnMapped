#include "viewer/history_state.hpp"

#include <array>
#include <algorithm>
#include <chrono>
#include <climits>
#include <exception>
#include <initializer_list>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/db/result.hpp"
#include "worldgen/history/digest.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/inspect/history_report.hpp"

namespace unmapped {

namespace {

// A row of a table held in ascending id order, by binary search; null when
// absent.
template <class Row>
const Row* find_row(const std::vector<Row>& rows, std::int64_t id) noexcept {
    const auto it = std::lower_bound(rows.begin(), rows.end(), id,
                                     [](const Row& row, std::int64_t key) { return row.id < key; });
    return it != rows.end() && it->id == id ? &*it : nullptr;
}

std::uint32_t rgb_word(worldgen::inspect::Rgb c) noexcept {
    return (static_cast<std::uint32_t>(c.r) << 16U) | (static_cast<std::uint32_t>(c.g) << 8U) |
           static_cast<std::uint32_t>(c.b);
}

std::string phase_text(const worldgen::db::PhaseRow& phase) {
    return "phase p" + std::to_string(phase.id) + " " +
           std::string(worldgen::history::phase_kind_word(phase.kind)) + ", " + std::to_string(phase.start_year) +
           "-" + std::to_string(phase.end_year);
}

constexpr std::uint8_t GLYPH_RUIN = 8;
constexpr std::uint8_t GLYPH_FADED = 9;
constexpr std::uint8_t GLYPH_PASS = 10;
constexpr std::uint8_t GLYPH_RING = 11;

}  // namespace

std::string marker_glyph_name(worldgen::inspect::GlyphKey key) {
    switch (key.base) {
        case GLYPH_RUIN: return key.declining || key.capital ? std::string() : std::string("ruin");
        case GLYPH_FADED: return key.declining || key.capital ? std::string() : std::string("faded");
        case GLYPH_PASS: return key.declining || key.capital ? std::string() : std::string("pass");
        case GLYPH_RING: return key.declining || key.capital ? std::string() : std::string("ring");
        case worldgen::inspect::GLYPH_MINE:  // P5-04 11.3
            return key.declining || key.capital ? std::string() : std::string("mine");
        case worldgen::inspect::GLYPH_TOWER:  // P5-06 11.4
            return key.declining || key.capital ? std::string() : std::string("tower");
        case worldgen::inspect::GLYPH_SHRINE:  // P5-08 11.1
            return key.declining || key.capital ? std::string() : std::string("shrine");
        case worldgen::inspect::GLYPH_TEMPLE:
            return key.declining || key.capital ? std::string() : std::string("temple");
        case worldgen::inspect::GLYPH_SANCTUM:
            return key.declining || key.capital ? std::string() : std::string("sanctum");
        case worldgen::inspect::GLYPH_ARTIFACT:  // P5-11 11.1
            return key.declining || key.capital ? std::string() : std::string("artifact");
        case worldgen::inspect::GLYPH_GUILD_HOUSE:  // FA-03 13.4
            return key.declining || key.capital ? std::string() : std::string("guild house");
        case worldgen::inspect::GLYPH_ORDER_SEAT:  // FA-04 14.4
            return key.declining || key.capital ? std::string() : std::string("order seat");
        case worldgen::inspect::GLYPH_HARBOUR:  // P6-02 14.4
            return key.declining || key.capital ? std::string() : std::string("harbour");
        case worldgen::inspect::GLYPH_BATTLEFIELD:  // P6-04 16.1
            return key.declining || key.capital ? std::string() : std::string("battlefield");
        case worldgen::inspect::GLYPH_BARROW:
            return key.declining || key.capital ? std::string() : std::string("barrow");
        case worldgen::inspect::GLYPH_TOMB:
            return key.declining || key.capital ? std::string() : std::string("tomb");
        case worldgen::inspect::GLYPH_GRAVE:
            return key.declining || key.capital ? std::string() : std::string("grave");
        case worldgen::inspect::GLYPH_SITE_GROUP:  // P6-05 15.1
            return key.declining || key.capital ? std::string() : std::string("site group");
        case worldgen::inspect::GLYPH_DEN:  // P6-04a 16
            return key.declining || key.capital ? std::string() : std::string("den");
        case worldgen::inspect::GLYPH_CREATURE:  // P6-08a 18
            return key.declining || key.capital ? std::string() : std::string("creature");
        case worldgen::inspect::GLYPH_FOCUS:
            return key.declining || key.capital ? std::string() : std::string("focus");
        case worldgen::inspect::GLYPH_CREATURE_WARY:  // P6-08a r2 18: the legend's key rows by temper
            return key.declining || key.capital ? std::string() : std::string("wary creature");
        case worldgen::inspect::GLYPH_CREATURE_FRIENDLY:
            return key.declining || key.capital ? std::string() : std::string("friendly creature");
        default: break;
    }
    const std::string_view word = worldgen::history::settlement_kind_word(key.base);
    if (word.empty()) {
        return {};
    }
    std::string name(word);
    if (key.declining) {
        name += " declining";
    }
    if (key.capital) {
        name += " capital";
    }
    return name;
}

worldgen::inspect::Rgb mood_pixel(worldgen::inspect::Rgb base, std::uint8_t code) noexcept {
    // P6-08a r2 18: out = (colour a + base (16 - a)) div 16; the edge ring
    // takes the colour halved per channel where the base's luma is within
    // 48 of the colour's (the contrast rule of draw_land_moods).
    const auto blend = [](worldgen::inspect::Rgb c, worldgen::inspect::Rgb t, std::uint32_t a) {
        const auto one = [a](std::uint8_t x, std::uint8_t y) {
            return static_cast<std::uint8_t>((std::uint32_t{x} * (16U - a) + std::uint32_t{y} * a) / 16U);
        };
        return worldgen::inspect::Rgb{one(c.r, t.r), one(c.g, t.g), one(c.b, t.b)};
    };
    const auto luma = [](worldgen::inspect::Rgb c) {
        return static_cast<std::int32_t>((299U * c.r + 587U * c.g + 114U * c.b) / 1000U);
    };
    const unsigned tint = code & 0x0FU;
    if (tint >= 1U && tint <= 9U) {
        const unsigned mood = (tint - 1U) / 3U + 1U;
        const unsigned level = (tint - 1U) % 3U;  // 0 fill, 1 hatch, 2 edge ring
        worldgen::inspect::Rgb colour = mood == 1U   ? worldgen::inspect::MOOD_COLOUR_CORRUPTED
                                        : mood == 2U ? worldgen::inspect::MOOD_COLOUR_ENCHANTED
                                                     : worldgen::inspect::MOOD_COLOUR_HALLOWED;
        if (level == 2U) {
            const std::int32_t d = luma(base) - luma(colour);
            if ((d < 0 ? -d : d) < 48) {
                colour = worldgen::inspect::Rgb{static_cast<std::uint8_t>(colour.r / 2U),
                                                static_cast<std::uint8_t>(colour.g / 2U),
                                                static_cast<std::uint8_t>(colour.b / 2U)};
            }
        }
        base = blend(base, colour, 4U * (level + 1U));
    }
    if ((code & 0x10U) != 0U) {
        base = blend(base, worldgen::inspect::MOOD_COLOUR_CORE, 12U);
    }
    return base;
}

std::string figure_display_name(const worldgen::history::LoadedHistory& history, std::int64_t id) {
    if (const worldgen::db::FigureRow* row = find_row(history.tables.figures, id)) {
        return worldgen::history::figure_display_name(*row);
    }
    return "figure " + std::to_string(id);
}

std::optional<worldgen::inspect::GlyphKey> marker_glyph_key(std::string_view name) {
    for (const std::uint8_t base : {GLYPH_RUIN, GLYPH_FADED, GLYPH_PASS, GLYPH_RING, worldgen::inspect::GLYPH_MINE,
                                    worldgen::inspect::GLYPH_TOWER, worldgen::inspect::GLYPH_SHRINE,
                                    worldgen::inspect::GLYPH_TEMPLE, worldgen::inspect::GLYPH_SANCTUM,
                                    worldgen::inspect::GLYPH_ARTIFACT, worldgen::inspect::GLYPH_GUILD_HOUSE,
                                    worldgen::inspect::GLYPH_ORDER_SEAT, worldgen::inspect::GLYPH_HARBOUR,
                                    worldgen::inspect::GLYPH_BATTLEFIELD, worldgen::inspect::GLYPH_BARROW,
                                    worldgen::inspect::GLYPH_TOMB, worldgen::inspect::GLYPH_GRAVE,
                                    worldgen::inspect::GLYPH_SITE_GROUP, worldgen::inspect::GLYPH_DEN,
                                    worldgen::inspect::GLYPH_CREATURE, worldgen::inspect::GLYPH_FOCUS,
                                    worldgen::inspect::GLYPH_CREATURE_WARY, worldgen::inspect::GLYPH_CREATURE_FRIENDLY}) {
        if (name == marker_glyph_name(worldgen::inspect::GlyphKey{base, false, false})) {
            return worldgen::inspect::GlyphKey{base, false, false};
        }
    }
    for (std::uint8_t kind = 1; kind <= 5; ++kind) {
        for (const bool declining : {false, true}) {
            for (const bool capital : {false, true}) {
                const worldgen::inspect::GlyphKey key{kind, declining, capital};
                if (name == marker_glyph_name(key)) {
                    return key;
                }
            }
        }
    }
    return std::nullopt;
}

void HistoryState::reset() {
    status_ = HistoryStatus::none;
    error_code_.clear();
    error_message_.clear();
    history_.reset();
    colours_.clear();
    base_.reset();
    base_bare_.reset();
    year_ = 0;
    state_ = {};
    holders_.clear();
    drawn_holders_.clear();
    overlords_.clear();
    drawn_overlords_.clear();
    drawn_valid_ = false;
    markers_.reset();
    markers_error_code_.clear();
    markers_error_message_.clear();
    markers_enabled_ = true;
    marker_options_ = {};
    markers_current_ = {};
    markers_scratch_ = {};
    last_marker_step_nsec_ = 0;
    roads_.reset();
    route_water_.clear();
    routes_error_code_.clear();
    routes_error_message_.clear();
    route_n_ = 0;
    route_scratch_.clear();
    route_cells_.clear();
    route_strokes_.clear();
    route_geometry_.clear();
    route_rgb_.clear();
    routes_in_force_.clear();
    routes_old_.clear();
    sites_.reset();
    sites_error_code_.clear();
    sites_error_message_.clear();
    derived_current_.clear();
    derived_scratch_.clear();
    groups_current_.clear();
    grouped_ids_.clear();
    marks_.reset();
    marks_error_code_.clear();
    marks_error_message_.clear();
    mark_n_ = 0;
    mark_cells_.clear();
    mark_tints_.clear();
    mark_rings_.clear();
    mark_slots_.clear();
    mark_key_ = {-1, -1, -1};
    moods_.reset();
    creatures_.reset();
    moods_error_code_.clear();
    moods_error_message_.clear();
    creatures_error_code_.clear();
    creatures_error_message_.clear();
    mood_cells_.clear();
    mood_codes_.clear();
    mood_n_ = 0;
    mood_key_ = {-1};
    focus_current_.clear();
    creature_current_.clear();
    spellbooks_.reset();
    spellbooks_error_code_.clear();
    spellbooks_error_message_.clear();
    hooks_.reset();
    hooks_error_code_.clear();
    hooks_error_message_.clear();
    matters_.reset();
    matters_error_code_.clear();
    matters_error_message_.clear();
    great_dungeons_.clear();
    mine_horrors_.clear();
    warren_horrors_.clear();
}

void HistoryState::load(const worldgen::db::WorldReader& reader) {
    reset();
    try {
        auto loaded = worldgen::history::load_history(reader);
        if (!loaded.ok()) {
            if (loaded.error().code != worldgen::db::ErrorCode::history_missing) {
                status_ = HistoryStatus::failed;
                error_code_ = worldgen::db::error_code_name(loaded.error().code);
                error_message_ = loaded.error().message;
            }
            return;
        }
        history_.emplace(std::move(loaded).value());
    } catch (const std::bad_alloc&) {
        reset();
        status_ = HistoryStatus::failed;
        error_code_ = "out_of_memory";
        error_message_ = "out of memory while reading the history";
        return;
    }
    try {
        colours_ = worldgen::inspect::civilization_colours(history_->tables);
        status_ = HistoryStatus::loaded;
        const std::int64_t end = history_->timeline.end_year();
        year_ = end + 1;  // so that set_year(E) computes the state
        if (!set_year(end)) {
            throw std::runtime_error("the end year is not a year of the timeline");
        }
    } catch (const std::bad_alloc&) {
        reset();
        status_ = HistoryStatus::failed;
        error_code_ = "out_of_memory";
        error_message_ = "out of memory while reading the history";
        return;
    } catch (const std::exception& e) {
        // A FatalError of civilization_colours (P4-03 3.1 step 4).
        reset();
        status_ = HistoryStatus::failed;
        error_code_ = "corrupt_layer";
        error_message_ = e.what();
        return;
    }
    // P5-07 11.2: the horror of each mine and warren, from its deep_woken.
    if (const auto* woken = history_->view.catalogue().find("deep_woken")) {
        const auto* site_role = woken->find_role("site");
        const auto* monster_role = woken->find_role("monster");
        for (const auto& e : history_->view.events()) {
            if (e.row.kind != woken->id || monster_role == nullptr) {
                continue;
            }
            std::int64_t site = 0;
            std::int64_t monster = 0;
            for (const auto& p : e.participants) {
                if (site_role != nullptr && p.role == site_role->seq) {
                    site = p.entity_id;
                } else if (p.role == monster_role->seq) {
                    monster = p.entity_id;
                }
            }
            if (monster == 0) {
                continue;
            }
            if (site != 0) {
                mine_horrors_.emplace_back(site, monster);
            } else if (e.row.settlement != 0) {
                warren_horrors_.emplace_back(e.row.settlement, monster);
            }
        }
        std::sort(mine_horrors_.begin(), mine_horrors_.end());
        std::sort(warren_horrors_.begin(), warren_horrors_.end());
    }
    // P4-04 8.1: the marker index; its failure leaves the history loaded.
    try {
        auto index = worldgen::inspect::MarkerIndex::load(reader, *history_);
        if (index.ok()) {
            markers_.emplace(std::move(index).value());
        } else {
            markers_error_code_ = worldgen::db::error_code_name(index.error().code);
            markers_error_message_ = index.error().message;
        }
    } catch (const std::bad_alloc&) {
        markers_.reset();
        markers_error_code_ = "out_of_memory";
        markers_error_message_ = "out of memory while building the markers";
    } catch (const std::exception& e) {
        // A FatalError: the history and the index disagree (a library bug).
        markers_.reset();
        markers_error_code_ = "corrupt_layer";
        markers_error_message_ = e.what();
    }
    // P6-04 17: the sites, through worldgen's one reader (SiteIndex::load);
    // a failure leaves the history and the markers as they are.
    try {
        auto index = worldgen::inspect::SiteIndex::load(reader, &*history_);
        if (!index.ok()) {
            sites_error_code_ = worldgen::db::error_code_name(index.error().code);
            sites_error_message_ = index.error().message;
        } else {
            sites_.emplace(std::move(index).value());
        }
    } catch (const std::bad_alloc&) {
        sites_.reset();
        sites_error_code_ = "out_of_memory";
        sites_error_message_ = "out of memory while reading the sites";
    } catch (const std::exception& e) {
        sites_.reset();
        sites_error_code_ = "corrupt_layer";
        sites_error_message_ = e.what();
    }
    // P6-05 16: the land marks, after the sites (LandMarkIndex::load); a
    // failure leaves everything else as it is.
    try {
        auto index = worldgen::inspect::LandMarkIndex::load(reader, &*history_, sites_ ? &*sites_ : nullptr);
        if (!index.ok()) {
            marks_error_code_ = worldgen::db::error_code_name(index.error().code);
            marks_error_message_ = index.error().message;
        } else {
            marks_.emplace(std::move(index).value());
        }
    } catch (const std::bad_alloc&) {
        marks_.reset();
        marks_error_code_ = "out_of_memory";
        marks_error_message_ = "out of memory while reading the land marks";
    } catch (const std::exception& e) {
        marks_.reset();
        marks_error_code_ = "corrupt_layer";
        marks_error_message_ = e.what();
    }
    // P6-06 12: the copies of the books, after the land marks
    // (SpellbookIndex::load); a failure leaves everything else as it is.
    try {
        auto index = worldgen::inspect::SpellbookIndex::load(reader, &*history_, sites_ ? &*sites_ : nullptr);
        if (!index.ok()) {
            spellbooks_error_code_ = worldgen::db::error_code_name(index.error().code);
            spellbooks_error_message_ = index.error().message;
        } else {
            spellbooks_.emplace(std::move(index).value());
        }
    } catch (const std::bad_alloc&) {
        spellbooks_.reset();
        spellbooks_error_code_ = "out_of_memory";
        spellbooks_error_message_ = "out of memory while reading the spellbooks";
    } catch (const std::exception& e) {
        spellbooks_.reset();
        spellbooks_error_code_ = "corrupt_layer";
        spellbooks_error_message_ = e.what();
    }
    // P6-08a 19: the land moods after the land marks, then the creatures of
    // place (LandMoodIndex::load, CreatureIndex::load); a failure leaves
    // everything else as it is. CreatureIndex::load reads its inputs from the
    // world itself, so the plans need not be loaded first.
    try {
        auto index = worldgen::inspect::LandMoodIndex::load(reader, &*history_, sites_ ? &*sites_ : nullptr,
                                                            marks_ ? &*marks_ : nullptr);
        if (!index.ok()) {
            moods_error_code_ = worldgen::db::error_code_name(index.error().code);
            moods_error_message_ = index.error().message;
        } else {
            moods_.emplace(std::move(index).value());
        }
    } catch (const std::bad_alloc&) {
        moods_.reset();
        moods_error_code_ = "out_of_memory";
        moods_error_message_ = "out of memory while reading the land moods";
    } catch (const std::exception& e) {
        moods_.reset();
        moods_error_code_ = "corrupt_layer";
        moods_error_message_ = e.what();
    }
    try {
        auto index = worldgen::inspect::CreatureIndex::load(reader, &*history_, sites_ ? &*sites_ : nullptr,
                                                            moods_ ? &*moods_ : nullptr, nullptr, nullptr, nullptr);
        if (!index.ok()) {
            creatures_error_code_ = worldgen::db::error_code_name(index.error().code);
            creatures_error_message_ = index.error().message;
        } else {
            creatures_.emplace(std::move(index).value());
        }
    } catch (const std::bad_alloc&) {
        creatures_.reset();
        creatures_error_code_ = "out_of_memory";
        creatures_error_message_ = "out of memory while reading the creatures";
    } catch (const std::exception& e) {
        creatures_.reset();
        creatures_error_code_ = "corrupt_layer";
        creatures_error_message_ = e.what();
    }
    try {
        update_markers();
    } catch (const std::exception& e) {
        markers_.reset();
        markers_current_ = {};
        markers_error_code_ = "corrupt_layer";
        markers_error_message_ = e.what();
    }
    // P6-03 18: the routes, through worldgen's one reader of the road table;
    // a failure leaves the history and the markers as they are.
    try {
        auto index = worldgen::inspect::RoadIndex::load(reader, &*history_);
        if (!index.ok()) {
            routes_error_code_ = worldgen::db::error_code_name(index.error().code);
            routes_error_message_ = index.error().message;
        } else if (!index.value().rows().empty()) {
            auto water = worldgen::inspect::read_layer_values(reader, "water");
            if (!water.ok()) {
                routes_error_code_ = worldgen::db::error_code_name(water.error().code);
                routes_error_message_ = water.error().message;
            } else {
                route_water_.reserve(water.value().size());
                for (const std::int64_t w : water.value()) {
                    route_water_.push_back(static_cast<std::uint8_t>(w));
                }
                route_n_ = static_cast<std::uint32_t>(reader.map_size());
                route_geometry_.clear();
                roads_.emplace(std::move(index).value());
            }
        }
        update_routes();
        update_land_marks();
        update_land_moods();
    } catch (const std::bad_alloc&) {
        roads_.reset();
        route_cells_.clear();
        route_strokes_.clear();
        route_geometry_.clear();
        route_rgb_.clear();
        routes_error_code_ = "out_of_memory";
        routes_error_message_ = "out of memory while reading the routes";
    } catch (const std::exception& e) {
        roads_.reset();
        route_cells_.clear();
        route_strokes_.clear();
        route_geometry_.clear();
        route_rgb_.clear();
        routes_error_code_ = "corrupt_layer";
        routes_error_message_ = e.what();
    }
    // P6-07 14: the hooks and chronicles, after the spellbooks and the
    // routes (HookIndex::load); a failure leaves everything else as it is.
    // The viewer keeps no road index for a world without roads; the reader
    // gets one of its own then (HookIndex keeps no pointer to it).
    try {
        std::optional<worldgen::inspect::RoadIndex> own_roads;
        const worldgen::inspect::RoadIndex* roads = roads_ ? &*roads_ : nullptr;
        if (roads == nullptr) {
            auto loaded_roads = worldgen::inspect::RoadIndex::load(reader, &*history_);
            if (loaded_roads.ok()) {
                own_roads.emplace(std::move(loaded_roads).value());
                roads = &*own_roads;
            }
        }
        auto index = worldgen::inspect::HookIndex::load(reader, &*history_, sites_ ? &*sites_ : nullptr, roads,
                                                        spellbooks_ ? &*spellbooks_ : nullptr);
        if (!index.ok()) {
            hooks_error_code_ = worldgen::db::error_code_name(index.error().code);
            hooks_error_message_ = index.error().message;
        } else {
            hooks_.emplace(std::move(index).value());
        }
    } catch (const std::bad_alloc&) {
        hooks_.reset();
        hooks_error_code_ = "out_of_memory";
        hooks_error_message_ = "out of memory while reading the quest hooks";
    } catch (const std::exception& e) {
        hooks_.reset();
        hooks_error_code_ = "corrupt_layer";
        hooks_error_message_ = e.what();
    }
    load_matters(reader);  // P6-09b 18: after the hooks
}

std::string HistoryState::sealed_text(const std::vector<std::pair<std::int64_t, std::int64_t>>& horrors,
                                      std::int64_t key) const {
    const auto it = std::lower_bound(horrors.begin(), horrors.end(), std::make_pair(key, std::int64_t{0}));
    for (auto i = it; i != horrors.end() && i->first == key; ++i) {
        const std::int64_t sealed = history_->timeline.sealed_year(i->second);
        if (sealed >= 0 && sealed <= year_) {
            return ", sealed in " + std::to_string(sealed);
        }
    }
    return {};
}

std::string HistoryState::mine_depth_text(std::int64_t site) const {
    if (!loaded()) {
        return {};
    }
    std::string text;
    const std::int64_t depth = history_->timeline.mine_depth_at(site, year_);
    if (depth >= 1) {
        text = ", delved " + std::string(worldgen::inspect::mine_depth_word(depth));
    }
    return text + sealed_text(mine_horrors_, site);
}

std::string HistoryState::warren_text(std::int64_t settlement) const {
    if (!loaded()) {
        return {};
    }
    std::string text;
    const std::int64_t depth = history_->timeline.warren_depth_at(settlement, year_);
    if (depth >= 1) {
        text = ", warrens delved " + std::string(worldgen::inspect::mine_depth_word(depth));
    }
    return text + sealed_text(warren_horrors_, settlement);
}

std::string HistoryState::cult_name(std::int64_t id) const {
    const std::string* name = loaded() ? history_->view.name(worldgen::history::EntityType::faction, id) : nullptr;
    return name != nullptr && !name->empty() ? *name : "cult " + std::to_string(id);
}

std::string HistoryState::faith_site_text(std::int64_t site) const {
    using worldgen::history::EntityType;
    if (!loaded()) {
        return {};
    }
    const worldgen::db::SiteRow* row = find_row(history_->tables.sites, site);
    if (row == nullptr || row->kind < 5 || row->kind > 7) {
        return {};
    }
    const worldgen::history::HistoryView& view = history_->view;
    const worldgen::history::HistoryView::Event* origin = view.event(row->origin_event);
    // The first participant of the origin event of that entity type, 0 none.
    const auto participant = [origin](EntityType type) -> std::int64_t {
        if (origin != nullptr) {
            for (const auto& p : origin->participants) {
                if (p.entity_type == static_cast<std::int64_t>(type)) {
                    return p.entity_id;
                }
            }
        }
        return 0;
    };
    std::string text = row->name.empty() ? "site " + std::to_string(row->id) : row->name;
    if (row->kind == 5) {
        bool profane = false;
        if (const auto* mark = view.catalogue().find("divine_mark"); mark != nullptr && origin != nullptr) {
            const std::int64_t seq = mark->value_seq("profane");
            profane = seq >= 1 && static_cast<std::size_t>(seq) <= origin->values.size() &&
                      origin->values[static_cast<std::size_t>(seq - 1)] != 0;
        }
        const std::int64_t god = participant(EntityType::god);
        const std::string* god_name = god != 0 ? view.name(EntityType::god, god) : nullptr;
        text += " (" + std::string(worldgen::inspect::shrine_word(profane)) + " " +
                (god_name != nullptr ? *god_name : "god " + std::to_string(god)) + ")";
    } else if (row->kind == 6) {
        text += " (temple of " + cult_name(participant(EntityType::faction)) + ")";
    } else {
        // FA-02 13.4: a kind 7 site opened by a cult_uncovered (131) is a
        // refuge of the faithful driven from the 131's settlement; one opened
        // by a cult_suppressed (108) is a sanctum.
        const auto* uncovered = view.catalogue().find("cult_uncovered");
        if (uncovered != nullptr && origin != nullptr && origin->row.kind == uncovered->id) {
            const std::int64_t town = participant(EntityType::settlement);
            const std::string* town_name = view.name(EntityType::settlement, town);
            text += " (refuge of the faithful of " + cult_name(participant(EntityType::faction)) + ", driven from " +
                    (town_name != nullptr ? *town_name : "settlement " + std::to_string(town)) + ")";
        } else {
            text += " (sanctum of the hidden cult " + cult_name(participant(EntityType::faction)) + ")";
        }
    }
    text += ", since " + std::to_string(row->origin_year);
    if (row->kind == 6 && row->ended_year && *row->ended_year <= year_) {
        const char* word = row->ending == 8 ? "suppressed" : row->ending == 7 ? "abandoned" : "lost";
        text += std::string(", ") + word + " in " + std::to_string(*row->ended_year);
    }
    return text;
}

std::string HistoryState::settlement_faith_text(std::int64_t settlement) const {
    if (!loaded() || settlement == 0) {
        return {};
    }
    std::string text;
    for (const auto& row : history_->tables.sites) {
        if (row.settlement == settlement && (row.kind == 5 || row.kind == 6) && row.origin_year <= year_) {
            text += "; " + faith_site_text(row.id);
        }
    }
    return text;
}

std::string HistoryState::hidden_cult_text(std::int64_t settlement) const {
    if (!loaded() || settlement == 0) {
        return {};
    }
    std::string text;
    for (const std::int64_t k : history_->timeline.hidden_at(settlement, year_)) {
        text += (text.empty() ? ", hidden cult: " : ", ") + cult_name(k);
    }
    return text;
}

std::string HistoryState::guild_house_text(std::int64_t site) const {
    using worldgen::history::EntityType;
    if (!loaded()) {
        return {};
    }
    const worldgen::db::SiteRow* row = find_row(history_->tables.sites, site);
    if (row == nullptr || row->kind != 8) {
        return {};
    }
    const auto& timeline = history_->timeline;
    std::int64_t guild = 0;
    for (const std::int64_t g : timeline.guilds_at(year_)) {
        if (timeline.guild_house_at(g, year_) == site) {
            guild = g;
            break;
        }
    }
    if (guild == 0) {
        if (const auto* origin = history_->view.event(row->origin_event)) {
            for (const auto& p : origin->participants) {
                if (p.entity_type == static_cast<std::int64_t>(EntityType::faction)) {
                    guild = p.entity_id;
                    break;
                }
            }
        }
    }
    const std::string* name = guild != 0 ? history_->view.name(EntityType::faction, guild) : nullptr;
    return (row->name.empty() ? "site " + std::to_string(row->id) : row->name) + " (house of " +
           (name != nullptr && !name->empty() ? *name : "guild " + std::to_string(guild)) + "), since " +
           std::to_string(row->origin_year);
}

std::string HistoryState::guilds_text(std::int64_t settlement) const {
    if (!loaded() || settlement == 0) {
        return {};
    }
    std::string text;
    for (const std::int64_t g : history_->timeline.chapters_at(settlement, year_)) {
        const std::string* name = history_->view.name(worldgen::history::EntityType::faction, g);
        text += (text.empty() ? ", guilds: " : ", ") +
                (name != nullptr && !name->empty() ? *name : "guild " + std::to_string(g));
    }
    return text;
}

std::string HistoryState::faction_name(std::int64_t id, const char* fallback) const {
    const std::string* name = loaded() ? history_->view.name(worldgen::history::EntityType::faction, id) : nullptr;
    return name != nullptr && !name->empty() ? *name : std::string(fallback) + " " + std::to_string(id);
}

std::string HistoryState::order_state_at(std::int64_t id) const {
    if (!loaded()) {
        return {};
    }
    const worldgen::db::FactionRow* f = find_row(history_->tables.factions, id);
    if (f == nullptr || f->kind != 3) {
        return {};
    }
    if (f->ended_year && *f->ended_year <= year_) {
        return "disbanded";
    }
    const std::int64_t serves = history_->timeline.order_serves_at(id, year_);
    return serves == 0 ? "keeping watch" : serves == f->civ ? "serving" : "in exile";
}

std::string HistoryState::order_seat_text(std::int64_t site) const {
    using worldgen::history::EntityType;
    if (!loaded()) {
        return {};
    }
    const worldgen::db::SiteRow* row = find_row(history_->tables.sites, site);
    if (row == nullptr || row->kind != 9) {
        return {};
    }
    const auto& timeline = history_->timeline;
    std::int64_t order = 0;
    for (const std::int64_t o : timeline.orders_at(year_)) {
        if (timeline.order_seat_at(o, year_) == site) {
            order = o;
            break;
        }
    }
    if (order == 0) {
        if (const auto* origin = history_->view.event(row->origin_event)) {
            for (const auto& p : origin->participants) {
                if (p.entity_type == static_cast<std::int64_t>(EntityType::faction)) {
                    order = p.entity_id;
                    break;
                }
            }
        }
    }
    std::string text = (row->name.empty() ? "site " + std::to_string(row->id) : row->name) + " (seat of " +
                       faction_name(order, "order") + "), since " + std::to_string(row->origin_year);
    if (row->ended_year && *row->ended_year <= year_) {
        text += (row->ending == 9 ? ", taken in " : row->ending == 7 ? ", abandoned in " : ", ended in ") +
                std::to_string(*row->ended_year);
    } else if (order != 0 && order_state_at(order) == "keeping watch") {
        text += ", keeping watch";
    }
    return text;
}

std::string HistoryState::orders_text(std::int64_t settlement) const {
    if (!loaded() || settlement == 0) {
        return {};
    }
    std::string text;
    for (const std::int64_t o : history_->timeline.orders_in(settlement, year_)) {
        text += (text.empty() ? ", orders: " : ", ") + faction_name(o, "order");
    }
    return text;
}

std::string HistoryState::harbour_text(std::int64_t site) const {
    using worldgen::history::EntityType;
    if (!loaded()) {
        return {};
    }
    const worldgen::db::SiteRow* row = find_row(history_->tables.sites, site);
    if (row == nullptr || row->kind != 10) {
        return {};
    }
    const worldgen::history::SiteState s = history_->timeline.site_at(site, year_);
    const std::string* realm = s.founder != 0 ? history_->view.name(EntityType::civilization, s.founder) : nullptr;
    return (row->name.empty() ? "site " + std::to_string(row->id) : row->name) + " (harbour of " +
           (realm != nullptr && !realm->empty() ? *realm : "civilization " + std::to_string(s.founder)) +
           "), since " + std::to_string(row->origin_year);
}

std::string HistoryState::roads_text(std::int64_t settlement) const {
    if (!loaded() || settlement == 0) {
        return {};
    }
    std::int64_t n = 0;
    for (const worldgen::history::RoadLink& l : history_->timeline.roads_at(year_)) {
        n += l.from == settlement || l.to == settlement ? 1 : 0;
    }
    return n > 0 ? ", roads: " + std::to_string(n) : std::string();
}

namespace {

// A colour no route is drawn in (17.3): the overlay is what draw_routes
// paints over it.
constexpr std::array<std::uint8_t, 3> ROUTE_SENTINEL{1, 2, 3};
constexpr bool is_sentinel(worldgen::inspect::Rgb c) {
    return c.r == ROUTE_SENTINEL[0] && c.g == ROUTE_SENTINEL[1] && c.b == ROUTE_SENTINEL[2];
}
static_assert(!is_sentinel(worldgen::inspect::ROUTE_ROAD_CORE) && !is_sentinel(worldgen::inspect::ROUTE_ROAD_EDGE) &&
              !is_sentinel(worldgen::inspect::ROUTE_TRAIL) && !is_sentinel(worldgen::inspect::ROUTE_SEA) &&
              !is_sentinel(worldgen::inspect::ROUTE_OLD_ROAD));

bool contains_sorted(const std::vector<std::int64_t>& ids, std::int64_t id) {
    return std::binary_search(ids.begin(), ids.end(), id);
}

// The position of cell in a row's cells, -1 when absent.
std::int64_t position_of(const worldgen::inspect::RoadRow& row, std::int32_t cell) {
    const auto it = std::find(row.cells.begin(), row.cells.end(), cell);
    return it == row.cells.end() ? -1 : static_cast<std::int64_t>(it - row.cells.begin());
}

}  // namespace

bool HistoryState::routes_drawn() const noexcept {
    return markers_available() && markers_enabled_ && roads_.has_value() && !roads_->rows().empty() &&
           route_n_ > 0 && route_water_.size() == std::size_t{route_n_} * route_n_;
}

void HistoryState::draw_routes(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height) const {
    if (!routes_drawn()) {
        return;
    }
    worldgen::inspect::draw_routes(rgb, width, height, 1U, *roads_, route_water_, year_, marker_options_);
}

bool HistoryState::update_routes() {
    std::vector<std::uint32_t> cells;
    std::vector<std::uint8_t> colours;
    routes_in_force_.clear();
    routes_old_.clear();
    if (routes_drawn()) {
        routes_in_force_ = roads_->in_force(year_);
        routes_old_ = roads_->old_roads(year_);
        const std::size_t count = std::size_t{route_n_} * route_n_;
        route_scratch_.resize(count * 3U);
        for (std::size_t i = 0; i < count; ++i) {
            route_scratch_[i * 3U] = ROUTE_SENTINEL[0];
            route_scratch_[i * 3U + 1U] = ROUTE_SENTINEL[1];
            route_scratch_[i * 3U + 2U] = ROUTE_SENTINEL[2];
        }
        draw_routes(route_scratch_, route_n_, route_n_);
        for (std::size_t i = 0; i < count; ++i) {
            const std::uint8_t* p = route_scratch_.data() + i * 3U;
            if (p[0] != ROUTE_SENTINEL[0] || p[1] != ROUTE_SENTINEL[1] || p[2] != ROUTE_SENTINEL[2]) {
                cells.push_back(static_cast<std::uint32_t>(i));
                colours.insert(colours.end(), p, p + 3);
            }
        }
    }
    const bool changed = cells != route_cells_ || colours != route_rgb_;
    route_cells_ = std::move(cells);
    route_rgb_ = std::move(colours);
    build_route_strokes();
    return changed;
}

void HistoryState::build_route_strokes() {
    // P6-05a: the rows draw_routes draws at Y, in its order (17.3): old
    // roads, sea routes with their two stubs, trails, roads.
    route_strokes_.clear();
    if (!routes_drawn()) {
        return;
    }
    const std::vector<worldgen::inspect::RoadRow>& rows = roads_->rows();
    if (route_geometry_.size() != rows.size()) {
        route_geometry_.assign(rows.size(), RowGeometry{});
    }
    const auto n = static_cast<std::int32_t>(route_n_);
    // The geometries of a row, smoothed once: the whole chain, and for a
    // ferry road (P6-06a 2.9) leg A (a ... La), the crossing from La to Lb
    // (so the dashes meet both legs) and leg B (Lb ... b).
    const auto geometry = [&](std::int64_t id) -> const RowGeometry* {
        const worldgen::inspect::RoadRow* r = roads_->row(id);
        if (r == nullptr) {
            return nullptr;
        }
        RowGeometry& g = route_geometry_[static_cast<std::size_t>(r - rows.data())];
        if (!g.built) {
            g.built = true;
            if (const auto span = ferry_span(*r)) {
                const std::span<const std::int32_t> cells(r->cells);
                const std::size_t i0 = span->first - 1U;  // La
                const std::size_t i1 = span->second + 1U;  // Lb
                g.leg_a = smooth_route(cells.subspan(0, i0 + 1U), n, route_water_);
                g.crossing = smooth_route(cells.subspan(i0, i1 - i0 + 1U), n, route_water_);
                g.leg_b = smooth_route(cells.subspan(i1), n, route_water_);
            } else {
                g.whole = smooth_route(r->cells, n, route_water_);
            }
        }
        return &g;
    };
    // A road's strokes in a style: its whole chain, or a ferry road's two
    // land legs (pass 1 and passes 4, 5 draw only its land cells).
    const auto push_land = [&](RouteStyle style, const RowGeometry& g) {
        for (const auto& part : {g.whole, g.leg_a, g.leg_b}) {
            if (part != nullptr) {
                route_strokes_.push_back({style, part});
            }
        }
    };
    const worldgen::inspect::MarkerOptions& o = marker_options_;
    if (o.old_roads) {
        for (const std::int64_t id : routes_old_) {
            if (const RowGeometry* g = geometry(id)) {
                push_land(RouteStyle::old_road, *g);
                if (g->crossing != nullptr) {
                    route_strokes_.push_back({RouteStyle::old_ferry, g->crossing});  // P6-06a 15.3
                }
            }
        }
    }
    const auto of_kind = [&](RouteStyle style, std::initializer_list<int> kinds) {
        for (const std::int64_t id : routes_in_force_) {
            const worldgen::inspect::RoadRow* r = roads_->row(id);
            if (r == nullptr || std::find(kinds.begin(), kinds.end(), r->kind) == kinds.end()) {
                continue;
            }
            const RowGeometry* g = geometry(id);
            if (g == nullptr) {
                continue;
            }
            if (style == RouteStyle::ferry) {
                if (g->crossing != nullptr) {
                    route_strokes_.push_back({RouteStyle::ferry, g->crossing});
                }
                continue;
            }
            push_land(style, *g);
            if (style == RouteStyle::sea && !r->cells.empty()) {
                route_strokes_.push_back({RouteStyle::sea_stub, route_point(r->cells.front(), n)});
                route_strokes_.push_back({RouteStyle::sea_stub, route_point(r->cells.back(), n)});
            }
        }
    };
    if (o.sea_routes) {
        of_kind(RouteStyle::sea, {4});
    }
    if (o.trails) {
        of_kind(RouteStyle::trail, {3});
    }
    if (o.roads) {
        of_kind(RouteStyle::ferry, {1, 2});  // 3a, P6-06a 2.9
        of_kind(RouteStyle::road, {1, 2});
    }
}

std::optional<std::pair<std::size_t, std::size_t>> HistoryState::ferry_span(
    const worldgen::inspect::RoadRow& row) const {
    if (row.trace != 4 || !roads_.has_value()) {
        return std::nullopt;
    }
    const std::optional<worldgen::inspect::FerryCrossing> f = roads_->ferry(row.id);
    if (!f) {
        return std::nullopt;
    }
    const auto first = std::find(row.cells.begin(), row.cells.end(), f->first_water);
    const auto last = std::find(row.cells.begin(), row.cells.end(), f->last_water);
    if (first == row.cells.begin() || first == row.cells.end() || last == row.cells.end() || last < first ||
        last + 1 == row.cells.end()) {
        return std::nullopt;  // W7 holds in a world the reader accepted
    }
    return std::make_pair(static_cast<std::size_t>(first - row.cells.begin()),
                          static_cast<std::size_t>(last - row.cells.begin()));
}

bool HistoryState::on_crossing(const worldgen::inspect::RoadRow& row, std::int32_t cell) const {
    if (row.trace != 4) {
        return false;
    }
    const auto span = ferry_span(row);
    const std::int64_t p = position_of(row, cell);
    return span && p >= 0 && static_cast<std::size_t>(p) >= span->first && static_cast<std::size_t>(p) <= span->second;
}

bool HistoryState::has_ferry() const noexcept {
    if (!roads_.has_value()) {
        return false;
    }
    const auto& rows = roads_->rows();
    return std::any_of(rows.begin(), rows.end(), [](const worldgen::inspect::RoadRow& r) { return r.trace == 4; });
}

std::string HistoryState::route_text(std::int64_t x, std::int64_t y, bool whole) const {
    using worldgen::history::EntityType;
    if (!routes_drawn() || x < 0 || y < 0 || x >= std::int64_t{route_n_} || y >= std::int64_t{route_n_}) {
        return {};
    }
    const auto& view = history_->view;
    const auto name_of = [&view](EntityType type, std::int64_t id, const char* fallback) {
        const std::string* name = id != 0 ? view.name(type, id) : nullptr;
        return name != nullptr && !name->empty() ? *name : std::string(fallback) + " " + std::to_string(id);
    };
    const auto town = [&name_of](std::int64_t s) { return name_of(EntityType::settlement, s, "settlement"); };
    const auto realm = [&name_of](std::int64_t c) { return name_of(EntityType::civilization, c, "civilization"); };
    const auto more = [](std::size_t n) {
        return n > 1 ? " (and " + std::to_string(n - 1) + " more)" : std::string();
    };
    const auto n = static_cast<std::int64_t>(route_n_);
    const auto cell = static_cast<std::int32_t>(y * n + x);
    const worldgen::inspect::MarkerOptions& o = marker_options_;
    // 1. A road: the in-force rows of kinds 1 and 2 with a cell at or
    // 8-next to (x, y) (a core or a casing cell).
    if (o.roads) {
        std::vector<std::int64_t> near;
        for (std::int64_t dy = -1; dy <= 1; ++dy) {
            for (std::int64_t dx = -1; dx <= 1; ++dx) {
                const std::int64_t nx = x + dx;
                const std::int64_t ny = y + dy;
                if (nx < 0 || ny < 0 || nx >= n || ny >= n) {
                    continue;
                }
                const auto at = static_cast<std::int32_t>(ny * n + nx);
                for (const std::int64_t id : roads_->at_cell(at)) {
                    const worldgen::inspect::RoadRow* r = roads_->row(id);
                    if (r != nullptr && (r->kind == 1 || r->kind == 2) && contains_sorted(routes_in_force_, id) &&
                        !on_crossing(*r, at)) {
                        near.push_back(id);
                    }
                }
            }
        }
        std::sort(near.begin(), near.end());
        near.erase(std::unique(near.begin(), near.end()), near.end());
        if (!near.empty()) {
            const worldgen::inspect::RoadRow& r = *roads_->row(near.front());
            return "road from " + town(r.from_settlement) + " to " + town(r.to_settlement) + ", built by " +
                   realm(r.builder) + (r.partner != 0 ? " with " + realm(r.partner) : std::string()) + " in " +
                   std::to_string(r.built_year) + (r.kind == 2 ? " over the pass" : "") +
                   (r.trace == 4 ? " (with a ferry)" : "") + more(near.size());
        }
    }
    const std::vector<std::int64_t> here = roads_->at_cell(cell);
    // P6-06a 15.2: whether the cell is a drawn crossing cell of a ferry road
    // (a dash cell; any crossing cell with whole).
    const auto crossing_drawn = [&](const worldgen::inspect::RoadRow& r) {
        const auto span = ferry_span(r);
        const std::int64_t p = position_of(r, cell);
        if (!span || p < 0 || static_cast<std::size_t>(p) < span->first || static_cast<std::size_t>(p) > span->second) {
            return false;
        }
        return whole || worldgen::inspect::ferry_dash_cell(static_cast<std::size_t>(p) - span->first,
                                                           span->second - span->first + 1U);
    };
    // 1a (P6-06a 2.9, r2 15.2). A ferry crossing: a drawn cell of the
    // crossing of an in-force ferry road.
    if (o.roads) {
        std::vector<const worldgen::inspect::RoadRow*> drawn;
        for (const std::int64_t id : here) {
            const worldgen::inspect::RoadRow* r = roads_->row(id);
            if (r == nullptr || r->trace != 4 || !contains_sorted(routes_in_force_, id) || !on_crossing(*r, cell)) {
                continue;
            }
            if (crossing_drawn(*r)) {
                drawn.push_back(r);
            }
        }
        if (!drawn.empty()) {
            const worldgen::inspect::RoadRow& r = *drawn.front();
            return "ferry on the road from " + town(r.from_settlement) + " to " + town(r.to_settlement) +
                   ", built by " + realm(r.builder) + (r.partner != 0 ? " with " + realm(r.partner) : std::string()) +
                   " in " + std::to_string(r.built_year) + more(drawn.size());
        }
    }
    // 2. A trail dot (even positions), 3. a sea-route dash (p mod 6 < 4).
    for (const int kind : {3, 4}) {
        if ((kind == 3 && !o.trails) || (kind == 4 && !o.sea_routes)) {
            continue;
        }
        std::vector<const worldgen::inspect::RoadRow*> drawn;
        for (const std::int64_t id : here) {
            const worldgen::inspect::RoadRow* r = roads_->row(id);
            if (r == nullptr || r->kind != kind || !contains_sorted(routes_in_force_, id)) {
                continue;
            }
            const std::int64_t p = position_of(*r, cell);
            if (p >= 0 && (whole || (kind == 3 ? p % 2 == 0 : p % 6 < 4))) {
                drawn.push_back(r);
            }
        }
        if (drawn.empty()) {
            continue;
        }
        const worldgen::inspect::RoadRow& r = *drawn.front();
        if (kind == 3) {
            return "trail between " + town(r.from_settlement) + " and " + town(r.to_settlement) + ", since " +
                   std::to_string(r.built_year) + more(drawn.size());
        }
        return "sea route from " + town(r.from_settlement) + " to " + town(r.to_settlement) + ", opened by " +
               realm(r.builder) + (r.partner != 0 ? " with " + realm(r.partner) : std::string()) + " in " +
               std::to_string(r.built_year) + more(drawn.size());
    }
    // 4. An old road.
    if (o.old_roads) {
        std::vector<const worldgen::inspect::RoadRow*> old;
        for (const std::int64_t id : here) {
            const worldgen::inspect::RoadRow* r = roads_->row(id);
            // P6-06a 15.3: a drawn old crossing cell reads as the old road.
            if (r != nullptr && contains_sorted(routes_old_, id) && (!on_crossing(*r, cell) || crossing_drawn(*r))) {
                old.push_back(r);
            }
        }
        if (!old.empty() && old.front() != nullptr) {
            const worldgen::inspect::RoadRow& r = *old.front();
            return "old road from " + town(r.from_settlement) + " to " + town(r.to_settlement) + ", built by " +
                   realm(r.builder) + " in " + std::to_string(r.built_year) + ", abandoned in " +
                   std::to_string(r.ended_year.value_or(0)) + more(old.size());
        }
    }
    return {};
}

std::string HistoryState::artifact_name(std::int64_t id) const {
    const std::string* name = loaded() ? history_->view.name(worldgen::history::EntityType::artifact, id) : nullptr;
    return name != nullptr && !name->empty() ? *name : "artifact " + std::to_string(id);
}

std::string HistoryState::artifact_text(std::int64_t id) const {
    using worldgen::history::EntityType;
    if (!loaded() || id < 1 || static_cast<std::uint64_t>(id) > history_->timeline.artifact_count()) {
        return {};
    }
    const worldgen::history::ArtifactPlace p = history_->timeline.artifact_at(id, year_);
    if (p.state == 0) {
        return {};
    }
    const worldgen::history::HistoryView& view = history_->view;
    const std::string* kind = view.artifact_kind_text(id);
    std::string text = artifact_name(id) + ", " + (kind != nullptr ? *kind : std::string("an artifact")) + " (" +
                       std::string(worldgen::inspect::artifact_state_word(p.state));
    const auto named = [&view](EntityType type, std::int64_t holder, const char* word) {
        const std::string* name = view.name(type, holder);
        return name != nullptr && !name->empty() ? *name : std::string(word) + " " + std::to_string(holder);
    };
    switch (p.state) {
        case 1: text += " by " + named(EntityType::civilization, p.holder, "civilization"); break;
        case 2: text += " by " + figure_display_name(*history_, p.holder); break;
        case 3: text += " by " + named(EntityType::monster, p.holder, "monster"); break;
        case 5: text += " with " + figure_display_name(*history_, p.holder); break;
        default: break;
    }
    return text + "), since " + std::to_string(p.since);
}

namespace {

// The marker sets of two years are the same when their lists are (the
// year itself is no difference, P4-04 8.1).
bool same_markers(const worldgen::inspect::YearMarkers& a, const worldgen::inspect::YearMarkers& b) {
    return a.sites == b.sites && a.settlements == b.settlements && a.places == b.places && a.passes == b.passes &&
           a.artifacts == b.artifacts;
}

}  // namespace

bool HistoryState::update_markers() {
    const auto start = std::chrono::steady_clock::now();
    if (markers_available() && markers_enabled_) {
        markers_->markers_at(*history_, state_, marker_options_, markers_scratch_);
    } else {
        markers_scratch_.year = loaded() ? year_ : 0;
        markers_scratch_.sites.clear();
        markers_scratch_.settlements.clear();
        markers_scratch_.places.clear();
        markers_scratch_.passes.clear();
        markers_scratch_.artifacts.clear();
    }
    // P6-04 17: the derived sites drawn at Y.
    derived_scratch_.clear();
    if (markers_available() && markers_enabled_ && sites_) {
        // (r3, L-S9) one tomb glyph per cell: a tomb whose cell an earlier
        // visible tomb has is skipped (16.2), so a burial ground draws once.
        std::vector<std::int64_t> tomb_cells;
        for (const std::int64_t id : sites_->derived(year_)) {
            const worldgen::inspect::SiteRow* row = sites_->row(id);
            if (row == nullptr || !(row->kind == 11 ? marker_options_.battlefields : marker_options_.tombs)) {
                continue;
            }
            if (row->kind == 13) {
                const std::int64_t cell = row->y * sites_->map_size() + row->x;
                if (std::find(tomb_cells.begin(), tomb_cells.end(), cell) != tomb_cells.end()) {
                    continue;
                }
                tomb_cells.push_back(cell);
            }
            derived_scratch_.push_back(id);
        }
        // P6-04a 16: the dens of Y while the option dens is on, after the
        // other derived sites (every den id is above theirs, reader check S1),
        // so the list stays ascending.
        if (marker_options_.dens) {
            for (const worldgen::inspect::SiteRow& row : sites_->rows()) {
                if (row.kind == 16 && row.origin_year <= year_) {
                    derived_scratch_.push_back(row.id);
                }
            }
        }
    }
    bool derived_changed = derived_scratch_ != derived_current_;
    if (derived_changed) {
        std::swap(derived_scratch_, derived_current_);
    }
    // P6-05 15.1: the groups of Y; a change is a change of the markers.
    std::vector<worldgen::inspect::SiteGroup> groups;
    if (markers_available() && markers_enabled_ && sites_) {
        groups = worldgen::inspect::site_groups(*sites_, year_, marker_options_);
    }
    if (groups != groups_current_) {
        groups_current_ = std::move(groups);
        grouped_ids_.clear();
        for (const worldgen::inspect::SiteGroup& g : groups_current_) {
            grouped_ids_.insert(grouped_ids_.end(), g.members.begin(), g.members.end());
        }
        std::sort(grouped_ids_.begin(), grouped_ids_.end());
        derived_changed = true;
    }
    // P6-08a 19: the foci and creature places of Y.
    {
        std::vector<std::int64_t> foci = foci_shown();
        std::vector<std::int64_t> places = creatures_shown();
        if (foci != focus_current_ || places != creature_current_) {
            focus_current_ = std::move(foci);
            creature_current_ = std::move(places);
            derived_changed = true;
        }
    }
    const bool lists_changed = !same_markers(markers_scratch_, markers_current_);
    if (lists_changed) {
        std::swap(markers_scratch_, markers_current_);
    } else {
        markers_current_.year = markers_scratch_.year;
    }
    const bool changed = lists_changed || derived_changed;
    last_marker_step_nsec_ = std::chrono::duration_cast<std::chrono::nanoseconds>(
                                 std::chrono::steady_clock::now() - start)
                                 .count();
    return changed;
}

std::int64_t HistoryState::end_year() const noexcept {
    return loaded() ? history_->timeline.end_year() : -1;
}

bool HistoryState::valid_year(std::int64_t y) const noexcept {
    return loaded() && history_->timeline.valid_year(y);
}

bool HistoryState::set_year(std::int64_t y) {
    if (!valid_year(y)) {
        return false;
    }
    if (y == year_) {
        return true;
    }
    year_ = y;
    const auto& timeline = history_->timeline;
    timeline.year_state(year_, state_);
    holders_ = worldgen::inspect::territory_holders(timeline, year_);
    overlords_ = worldgen::inspect::territory_overlords(timeline, year_);
    return true;
}

const worldgen::db::CivilizationRow* HistoryState::civilization(std::int64_t id) const noexcept {
    return loaded() ? find_row(history_->tables.civilizations, id) : nullptr;
}

const worldgen::db::RaceRow* HistoryState::race(std::int64_t id) const noexcept {
    return loaded() ? find_row(history_->tables.races, id) : nullptr;
}

const worldgen::db::AgeRow* HistoryState::age(std::int64_t id) const noexcept {
    return loaded() ? find_row(history_->tables.ages, id) : nullptr;
}

const worldgen::db::PhaseRow* HistoryState::phase(std::int64_t id) const noexcept {
    return loaded() ? find_row(history_->tables.phases, id) : nullptr;
}

std::int64_t HistoryState::colour_of(std::int64_t civilization) const noexcept {
    if (!loaded() || civilization < 1 || static_cast<std::uint64_t>(civilization) > colours_.size()) {
        return -1;
    }
    return rgb_word(colours_[static_cast<std::size_t>(civilization - 1)]);
}

std::optional<worldgen::history::RegionHolding> HistoryState::holding(std::int64_t region) const {
    if (!loaded()) {
        return std::nullopt;
    }
    const auto& regions = state_.regions;
    const auto it = std::lower_bound(
        regions.begin(), regions.end(), region,
        [](const worldgen::history::RegionHolding& h, std::int64_t key) { return h.region < key; });
    if (it == regions.end() || it->region != region) {
        return std::nullopt;
    }
    return *it;
}

std::optional<std::string> HistoryState::region_name(std::int64_t region) const {
    if (region <= 0 || !holding(region)) {  // holding: the timeline has the region
        return std::nullopt;
    }
    return std::string(history_->timeline.region_name(region, year_));
}

std::string HistoryState::vassal_text(std::int64_t civ) const {
    if (!loaded() || civ <= 0) {
        return {};
    }
    std::string text;
    const std::int64_t overlord = history_->timeline.overlord_at(civ, year_);
    if (overlord != 0) {
        const worldgen::db::CivilizationRow* o = civilization(overlord);
        text += ", vassal of " + (o != nullptr ? o->name : "civilization " + std::to_string(overlord));
    }
    const std::size_t vassals = history_->timeline.vassals_of(civ, year_).size();
    if (vassals != 0) {
        text += ", vassals: " + std::to_string(vassals);
    }
    return text;
}

std::string HistoryState::holding_text(std::int64_t region) const {
    if (region <= 0) {
        return {};
    }
    const auto h = holding(region);
    if (!h) {
        return {};
    }
    if (h->civ != 0) {
        const worldgen::db::CivilizationRow* civ = civilization(h->civ);
        std::string text = "   |   held by " + (civ != nullptr ? civ->name : "civilization " + std::to_string(h->civ)) +
                           " since " + std::to_string(h->since);
        // FA-01 16.4: the realm's overlord and the number of its vassals at Y
        // (after the realm's clause "held by <name> since <year>").
        text += vassal_text(h->civ);
        // P5-06 12: the realm's recorded ruler at Y.
        const std::int64_t ruler = history_->timeline.ruler_at(h->civ, year_);
        text += ruler != 0 ? ", ruled by " + figure_display_name(*history_, ruler) : std::string(", ruler unrecorded");
        // P5-11 11.2 item 2: the artifacts the realm keeps at Y (before the faith,
        // which P5-08 M18 reads as the hover's end).
        const std::size_t kept = history_->timeline.artifacts_held(3, h->civ, year_).size();
        if (kept != 0) {
            text += ", artifacts: " + std::to_string(kept);
        }
        // P5-08 11.2 item 2: the realm's faith at Y.
        const std::int64_t faith = history_->timeline.faith_at(h->civ, year_);
        if (faith != 0) {
            text += ", faith: " + cult_name(faith);
        }
        return text;
    }
    return h->since > 0 ? "   |   free since " + std::to_string(h->since) : std::string("   |   free");
}

std::int64_t HistoryState::regions_held() const noexcept {
    std::int64_t n = 0;
    for (const auto& h : state_.regions) {
        n += h.civ != 0 ? 1 : 0;
    }
    return n;
}

std::int64_t HistoryState::settlements_standing() const noexcept {
    std::int64_t n = 0;
    for (const auto& s : state_.settlements) {
        n += s.exists && (s.status == 1 || s.status == 2) ? 1 : 0;
    }
    return n;
}

std::int64_t HistoryState::wars() const noexcept {
    if (!loaded()) {
        return 0;
    }
    const auto relations = history_->timeline.relations();
    std::int64_t n = 0;
    for (const std::size_t i : state_.relations) {
        n += i < relations.size() && relations[i].kind == "war" ? 1 : 0;
    }
    return n;
}

std::optional<std::int64_t> HistoryState::previous_event_year() const {
    return loaded() ? history_->timeline.previous_event_year(year_) : std::nullopt;
}

std::optional<std::int64_t> HistoryState::next_event_year() const {
    return loaded() ? history_->timeline.next_event_year(year_) : std::nullopt;
}

std::optional<std::int64_t> HistoryState::previous_change_year() const {
    if (!loaded()) {
        return std::nullopt;
    }
    const auto years = history_->timeline.holder_change_years();
    const auto it = std::lower_bound(years.begin(), years.end(), year_);  // first >= Y
    if (it == years.begin()) {
        return std::nullopt;
    }
    return *(it - 1);
}

std::optional<std::int64_t> HistoryState::next_change_year() const {
    if (!loaded()) {
        return std::nullopt;
    }
    const auto years = history_->timeline.holder_change_years();
    const auto it = std::upper_bound(years.begin(), years.end(), year_);  // first > Y
    if (it == years.end()) {
        return std::nullopt;
    }
    return *it;
}

std::vector<YearMark> HistoryState::year_marks() const {
    std::vector<YearMark> marks;
    if (!loaded()) {
        return marks;
    }
    // Rank by kind for the ties of 5.4; each list is already in ascending
    // id order, which a stable sort keeps within a year and kind.
    std::vector<std::pair<int, YearMark>> ranked;
    for (const auto& race : history_->tables.races) {
        if (race.present != 0 && race.awakening_year) {
            ranked.push_back({0, YearMark{*race.awakening_year, "awakening",
                                          "awakening of the " + race.plural + ", " +
                                              std::to_string(*race.awakening_year)}});
        }
    }
    for (const auto& phase : history_->tables.phases) {
        ranked.push_back({1, YearMark{phase.start_year, "phase", phase_text(phase)}});
    }
    const std::int64_t end = end_year();
    ranked.push_back({2, YearMark{end, "present", "the present, " + std::to_string(end)}});
    std::stable_sort(ranked.begin(), ranked.end(), [](const auto& a, const auto& b) {
        return a.second.year != b.second.year ? a.second.year < b.second.year : a.first < b.first;
    });
    marks.reserve(ranked.size());
    for (auto& entry : ranked) {
        marks.push_back(std::move(entry.second));
    }
    return marks;
}

std::vector<worldgen::inspect::LegendEntry> HistoryState::legend(
    std::span<const worldgen::inspect::BiomeRecord> biomes) const {
    using worldgen::inspect::LegendEntry;
    std::vector<LegendEntry> out;
    if (!loaded()) {
        return out;
    }
    // 1. Races in ascending id with a civilization alive at Y, each with its
    // civilizations alive at Y in ascending id.
    for (const auto& race : history_->tables.races) {
        bool heading = false;
        for (const std::int64_t id : state_.civilizations) {
            const worldgen::db::CivilizationRow* civ = civilization(id);
            if (civ == nullptr || civ->race != race.id) {
                continue;
            }
            if (!heading) {
                out.push_back(LegendEntry{race.plural, {}});
                heading = true;
            }
            const std::int64_t colour = colour_of(id);
            out.push_back(LegendEntry{civ->name, {static_cast<std::uint32_t>(colour < 0 ? 0 : colour)}});
        }
    }
    // 2 to 4. The three borders (P4-03 r4 6.4).
    out.push_back(LegendEntry{"border between holders", {0x000000U}});
    out.push_back(LegendEntry{"border inside a realm", {}});
    out.push_back(LegendEntry{"vassal and overlord", {}});  // FA-01 16.4
    out.push_back(LegendEntry{"border in free land", {}});
    // 5. Free land: the regions composite's rows after its border row and
    // before its last three rows (the land biomes). 6. Water: its last three
    // rows (ocean, lake, river) under their own heading.
    std::vector<LegendEntry> rows = worldgen::inspect::composite_legend(worldgen::inspect::Composite::regions, biomes);
    std::size_t first = 0;
    while (first < rows.size() && rows[first].label != "region border") {
        ++first;
    }
    first = first < rows.size() ? first + 1U : 0U;
    constexpr std::size_t WATER_ROWS = 3;
    const std::size_t water = rows.size() >= first + WATER_ROWS ? rows.size() - WATER_ROWS : rows.size();
    out.push_back(LegendEntry{"free land", {}});
    for (std::size_t i = first; i < water; ++i) {
        out.push_back(std::move(rows[i]));
    }
    out.push_back(LegendEntry{"water", {}});
    for (std::size_t i = water; i < rows.size(); ++i) {
        out.push_back(std::move(rows[i]));
    }
    return out;
}

std::string_view HistoryState::legend_tooltip(std::string_view label) noexcept {
    // P4-03 r4 6.4: the longer explanation of the three border rows.
    if (label == "border between holders") {
        return "black, between regions of different holders";
    }
    if (label == "border inside a realm") {
        return "the realm's colour, darker";
    }
    if (label == "vassal and overlord") {  // FA-01 16.4
        return "between a vassal and its overlord: the realm's colour, darker, not black";
    }
    if (label == "border in free land") {
        return "the land's colour, darker";
    }
    return {};
}

std::optional<std::string> HistoryState::build_base(const TerritoryLayers& layers,
                                                    std::span<const worldgen::inspect::BiomeColour> biome_table) {
    if (base_) {
        return std::nullopt;
    }
    if (layers.elevation == nullptr) {
        return std::string("the world has no layer 'elevation'");
    }
    if (layers.biome == nullptr) {
        return std::string("the world has no layer 'biome'");
    }
    if (layers.region == nullptr) {
        return std::string("the world has no layer 'region'");
    }
    if (auto problem = worldgen::inspect::composite_regions_problem(*layers.elevation, layers.water, layers.river,
                                                                    layers.flow_dir, *layers.biome, *layers.region)) {
        return problem;
    }
    base_.emplace(worldgen::inspect::TerritoryBase::build(*layers.elevation, layers.water, layers.river,
                                                          layers.flow_dir, *layers.biome, *layers.region,
                                                          biome_table));
    base_bare_.emplace(worldgen::inspect::TerritoryBase::build_bare(*layers.elevation, layers.water, *layers.biome,
                                                                    *layers.region, biome_table));
    drawn_valid_ = false;
    return std::nullopt;
}

void HistoryState::draw_bare(std::span<std::uint8_t> out) const {
    if (!base_bare_ || !loaded()) {
        return;
    }
    worldgen::inspect::render_territory(*base_bare_, history_->timeline, colours_, year_, 1U, out);
}

bool HistoryState::needs_draw() const noexcept {
    return !drawn_valid_ || drawn_holders_ != holders_ || drawn_overlords_ != overlords_;
}

void HistoryState::draw(std::span<std::uint8_t> out) {
    if (!base_ || !loaded()) {
        return;
    }
    worldgen::inspect::render_territory(*base_, history_->timeline, colours_, year_, 1U, out);
    drawn_holders_ = holders_;
    drawn_overlords_ = overlords_;
    drawn_valid_ = true;
}


// --- P6-04 17: derived sites and dungeons -------------------------------------

namespace {

// The value of key `key` of event e, 0 when the kind has none (a missing row
// reads as 0, P6-02 L-R8).
std::int64_t event_value_of(const worldgen::history::HistoryView& view,
                            const worldgen::history::HistoryView::Event& e, std::string_view key) {
    const worldgen::history::KindDef* k = view.catalogue().find_id(e.row.kind);
    const std::int64_t seq = k != nullptr ? k->value_seq(key) : 0;
    return seq >= 1 && static_cast<std::size_t>(seq) <= e.values.size() ? e.values[static_cast<std::size_t>(seq - 1)]
                                                                        : 0;
}

// The entity of the first participant of e in role `role`; 0 when none.
std::int64_t role_entity(const worldgen::history::HistoryView& view, const worldgen::history::HistoryView::Event& e,
                         std::string_view role) {
    const worldgen::history::KindDef* k = view.catalogue().find_id(e.row.kind);
    const worldgen::history::RoleDef* r = k != nullptr ? k->find_role(role) : nullptr;
    if (r == nullptr) {
        return 0;
    }
    for (const auto& p : e.participants) {
        if (p.role == r->seq) {
            return p.entity_id;
        }
    }
    return 0;
}

}  // namespace

std::pair<std::int64_t, std::int64_t> HistoryState::battle_sides(std::int64_t event) const {
    const worldgen::history::HistoryView::Event* e = loaded() ? history_->view.event(event) : nullptr;
    if (e == nullptr) {
        return {0, 0};
    }
    return {role_entity(history_->view, *e, "winner"), role_entity(history_->view, *e, "loser")};
}

void HistoryState::draw_site_markers(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height) const {
    if (!markers_available() || !markers_enabled_ || !sites_) {
        return;
    }
    worldgen::inspect::draw_site_markers(rgb, width, height, 1U, *sites_, year_, marker_options_);
}

std::vector<std::int64_t> HistoryState::resting_figures(std::int64_t site) const {
    std::vector<std::int64_t> out;
    if (!loaded() || !sites_ || site == 0) {
        return out;
    }
    for (const worldgen::db::FigureRow& f : history_->tables.figures) {
        if (sites_->resting_place(f.id) == site) {
            out.push_back(f.id);
        }
    }
    return out;
}

std::int64_t HistoryState::buried_figure(std::int64_t site) const {
    const worldgen::inspect::SiteRow* row = sites_ ? sites_->row(site) : nullptr;
    if (!loaded() || row == nullptr) {
        return 0;
    }
    const std::vector<std::int64_t> resting = resting_figures(site);
    if (!resting.empty()) {
        return resting.front();
    }
    if (row->kind == 13) {  // 5.1: a tomb's origin is its figure's death
        for (const worldgen::db::FigureRow& f : history_->tables.figures) {
            if (f.death_event != 0 && f.death_event == row->origin_event) {
                return f.id;
            }
        }
    }
    const worldgen::history::HistoryView::Event* e = history_->view.event(row->origin_event);
    return e != nullptr ? role_entity(history_->view, *e, "figure") : 0;
}

std::string HistoryState::site_place_text(std::int64_t site) const {
    const worldgen::inspect::SiteRow* row = sites_ ? sites_->row(site) : nullptr;
    if (row == nullptr) {
        return {};
    }
    return std::string(worldgen::inspect::site_kind_word(row->kind)) + " (" + std::to_string(row->x) + ", " +
           std::to_string(row->y) + ")";
}

std::string HistoryState::derived_site_text(std::int64_t site) const {
    using worldgen::history::EntityType;
    const worldgen::inspect::SiteRow* row = sites_ && loaded() ? sites_->row(site) : nullptr;
    if (row == nullptr || row->kind < 11 || row->kind > 16 || row->kind == 15) {
        return {};
    }
    if (row->kind == 16) {  // P6-04a 16
        return den_text(site) + quest_site_text(site);  // P6-07 14
    }
    const worldgen::history::HistoryView& view = history_->view;
    const auto realm = [&view](std::int64_t civ) {
        const std::string* name = civ != 0 ? view.name(EntityType::civilization, civ) : nullptr;
        return name != nullptr && !name->empty() ? *name : "civilization " + std::to_string(civ);
    };
    const std::string year = std::to_string(row->origin_year);
    std::string text;
    if (row->kind == 11 || row->kind == 12) {
        const auto [winner, loser] = battle_sides(row->origin_event);
        const std::string sides = realm(winner) + " against " + realm(loser);
        if (row->kind == 11) {
            text = "battlefield of " + sides + ", " + year;
            // A pass battle, named as the chronicle names it ("at the pass
            // into <region>", report.toml's battle_at_pass).
            const worldgen::history::HistoryView::Event* e = view.event(row->origin_event);
            if (e != nullptr && event_value_of(view, *e, "pass") > 0) {
                const std::string* region = view.region_name_at_event(e->row.region, e->row.id);
                text += " at the pass into " +
                        (region != nullptr && !region->empty() ? *region : "region " + std::to_string(e->row.region));
            }
        } else {
            text = "barrow of the fallen of " + year + ", " + sides;
            const std::vector<std::int64_t> resting = resting_figures(site);
            for (std::size_t i = 0; i < resting.size(); ++i) {
                text += (i == 0 ? ", resting: " : ", ") + figure_display_name(*history_, resting[i]);
            }
        }
    } else if (row->kind == 13 && sites_->tombs_at(static_cast<std::int32_t>(row->y * sites_->map_size() + row->x),
                                                  year_)
                                         .size() >= 2) {
        return burial_ground_text(site);
    } else {
        const std::int64_t f = buried_figure(site);
        text = std::string(row->kind == 13 ? "tomb of " : "grave of ") +
               (f != 0 ? figure_display_name(*history_, f) : std::string("an unknown figure"));
        if (row->founder_civ != 0) {
            text += " of " + realm(row->founder_civ);
        }
        text += row->kind == 13 ? ", died " + year : ", " + year;
    }
    return text + dungeon_text(site) + books_text(site) +  // P6-06 12: a caster's tomb holds a copy
           quest_site_text(site);                         // P6-07 14
}

std::string HistoryState::burial_ground_text(std::int64_t site) const {
    using worldgen::history::EntityType;
    const worldgen::inspect::SiteRow* row = sites_ && loaded() ? sites_->row(site) : nullptr;
    if (row == nullptr || row->kind != 13) {
        return {};
    }
    const worldgen::history::HistoryView& view = history_->view;
    const std::vector<std::int64_t> tombs =
        sites_->tombs_at(static_cast<std::int32_t>(row->y * sites_->map_size() + row->x), year_);
    std::int64_t settlement = 0;
    for (const std::int64_t t : tombs) {
        settlement = settlement != 0 ? settlement : sites_->burial_settlement(t);
    }
    if (settlement == 0) {
        settlement = row->settlement;
    }
    const std::string* name = settlement != 0 ? view.name(EntityType::settlement, settlement) : nullptr;
    std::string text = "burial ground of " +
                       (name != nullptr ? *name : "settlement " + std::to_string(settlement)) + ", " +
                       std::to_string(tombs.size()) + " tombs";
    std::size_t notable = 0;
    for (const std::int64_t t : tombs) {
        if (sites_->dungeon(t) == nullptr) {
            continue;
        }
        ++notable;
        if (notable > 4) {
            continue;
        }
        const worldgen::inspect::SiteRow* tr = sites_->row(t);
        const std::int64_t f = buried_figure(t);
        text += "; " + (f != 0 ? figure_display_name(*history_, f) : std::string("an unknown figure"));
        if (tr->founder_civ != 0) {
            const std::string* civ = view.name(EntityType::civilization, tr->founder_civ);
            text += " of " + (civ != nullptr && !civ->empty() ? *civ
                                                              : "civilization " + std::to_string(tr->founder_civ));
        }
        text += ", died " + std::to_string(tr->origin_year) + dungeon_text(t) + books_text(t);  // P6-06 12
    }
    if (notable > 4) {
        text += "; and " + std::to_string(notable - 4) + " more";
    }
    // P6-07 14: the hooks and chronicles of every tomb of the ground.
    return text + hooks_sites_text(tombs) + chronicles_sites_text(tombs) + matter_sites_text(tombs);  // P6-09b 18
}

std::string HistoryState::dungeon_text(std::int64_t site) const {
    using worldgen::history::EntityType;
    const worldgen::inspect::DungeonRow* d = sites_ && loaded() ? sites_->dungeon(site) : nullptr;
    if (d == nullptr) {
        return {};
    }
    const worldgen::history::HistoryView& view = history_->view;
    const auto monster = [&view](std::int64_t id) {
        const std::string* name = view.name(EntityType::monster, id);
        return name != nullptr && !name->empty() ? *name : "monster " + std::to_string(id);
    };
    std::string text = "; dungeon: " + std::string(worldgen::inspect::dungeon_origin_word(d->origin)) + ", " +
                       std::to_string(d->levels) + (d->levels == 1 ? " level" : " levels");
    if (d->inhabitant_type == 5) {  // (r3, L-S8) the restless dead: a figure, or none named
        text += ", " + std::string(worldgen::inspect::inhabitant_word(5)) +
                (d->inhabitant != 0 ? " " + figure_display_name(*history_, d->inhabitant) : std::string());
    } else if (d->inhabitant_type == 6 || d->inhabitant_type == 7) {  // P6-04a 16: beasts, drawn
        text += ", " + std::string(worldgen::inspect::inhabitant_word(d->inhabitant_type)) + " " +
                (d->inhabitant_type == 6 ? beast_plural(d->inhabitant) : monster_kind_name(d->inhabitant));
    } else if (d->inhabitant_type != 0) {
        text += ", " + std::string(worldgen::inspect::inhabitant_word(d->inhabitant_type)) + " " +
                (d->inhabitant_type == 4 ? cult_name(d->inhabitant) : monster(d->inhabitant));
    }
    // P6-04a 16: the prize row the goal is, if any (an artifact's names its
    // subkind, a hoard's its monster, a lesser goal's its id).
    const std::vector<const worldgen::inspect::PrizeRow*> prizes = sites_->prizes_of(site);
    const worldgen::inspect::PrizeRow* goal_row = nullptr;
    for (const worldgen::inspect::PrizeRow* p : prizes) {
        const bool is_goal = (d->goal_type == 1 && p->kind == 1 && p->ref == d->goal) ||
                             (d->goal_type == 2 && p->kind == 2 && p->ref == d->goal) ||
                             ((d->goal_type == 5 || d->goal_type == 6) && p->id == d->goal);
        if (is_goal && goal_row == nullptr) {
            goal_row = p;
        }
    }
    switch (d->goal_type) {
        case 1: text += ", holds " + (goal_row != nullptr ? prize_text(*goal_row) : artifact_name(d->goal)); break;
        case 5:
        case 6:
            if (goal_row != nullptr) {
                text += ", holds " + prize_text(*goal_row);
            }
            break;
        case 2: text += ", holds the hoard of " + monster(d->goal); break;
        case 3: {
            std::string title = "book " + std::to_string(d->goal);
            for (const worldgen::db::BookRow& b : view.book_rows()) {
                if (b.id == d->goal && !b.title.empty()) {
                    title = b.title;
                }
            }
            text += ", holds " + title;
            break;
        }
        case 4: text += ", holds the seal of e" + std::to_string(d->goal); break;
        default: break;
    }
    // P6-04a 16: "; also <p>, ..." for the other prizes in rank order, at
    // most three, then " and <k> more".
    std::size_t shown = 0, more = 0;
    for (const worldgen::inspect::PrizeRow* p : prizes) {
        if (p == goal_row) {
            continue;
        }
        if (shown == 3) {
            ++more;
            continue;
        }
        text += (shown == 0 ? "; also " : ", ") + prize_text(*p);
        ++shown;
    }
    if (more > 0) {
        text += " and " + std::to_string(more) + " more";
    }
    return text + occupant_text(site);  // P6-08a 19: a tenant or successor creature place
}

std::string HistoryState::beast_plural(std::int64_t beast) const {
    for (const worldgen::db::BeastRow& b : history_->tables.beasts) {
        if (b.id == beast) {
            std::string out = b.plural.empty() ? b.name : b.plural;
            for (char& c : out) {
                c = (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
            }
            return out;
        }
    }
    return "beast " + std::to_string(beast);
}

std::string HistoryState::monster_kind_name(std::int64_t kind) const {
    for (const worldgen::db::MonsterKindRow& k : history_->tables.monster_kinds) {
        if (k.id == kind) {
            return k.name;
        }
    }
    return "monster kind " + std::to_string(kind);
}

std::string HistoryState::prize_text(const worldgen::inspect::PrizeRow& p) const {
    using worldgen::history::EntityType;
    const worldgen::history::HistoryView& view = history_->view;
    switch (p.kind) {
        case 1: return artifact_name(p.ref) + (p.subkind == 2 ? " (carried off)" : "");
        case 2: {
            const std::string* name = view.name(EntityType::monster, p.ref);
            return "the hoard of " + (name != nullptr && !name->empty() ? *name : "monster " + std::to_string(p.ref));
        }
        case 3: {
            const std::string cls(worldgen::inspect::item_class_word(p.subkind));
            if (p.figure != 0) {
                return "the " + cls + " of " + figure_display_name(*history_, p.figure);
            }
            const std::string quality(worldgen::inspect::quality_word(p.quality));
            std::string out = "a " + (quality.empty() ? cls : quality + " " + cls);
            if (p.civ != 0) {
                const std::string* civ = view.name(EntityType::civilization, p.civ);
                out += " of " + (civ != nullptr && !civ->empty() ? *civ : "civilization " + std::to_string(p.civ));
            }
            return out;
        }
        case 4:
            return "a cache of " + std::string(worldgen::inspect::cache_word(p.subkind)) + ", worth " +
                   std::to_string(p.worth);
        default: return "prize " + std::to_string(p.id);
    }
}

std::string HistoryState::den_text(std::int64_t site) const {
    using worldgen::history::EntityType;
    const worldgen::inspect::SiteRow* row = sites_ && loaded() ? sites_->row(site) : nullptr;
    if (row == nullptr || row->kind != 16) {
        return {};
    }
    const worldgen::history::HistoryView& view = history_->view;
    const worldgen::inspect::DungeonRow* d = sites_->dungeon(site);
    std::string text = "den";
    if (d != nullptr && d->inhabitant_type == 6) {
        text += " of " + beast_plural(d->inhabitant);
    } else if (d != nullptr && d->inhabitant_type == 7) {
        text += " of " + monster_kind_noun(d->inhabitant);
    }
    // The key artifact: the smallest of the den's artifact prizes (5.1, 4.2).
    std::int64_t key = 0;
    for (const worldgen::inspect::PrizeRow* p : sites_->prizes_of(site)) {
        if (p->kind == 1 && (key == 0 || p->ref < key)) {
            key = p->ref;
        }
    }
    const worldgen::history::HistoryView::Event* e = view.event(row->origin_event);
    const worldgen::history::KindDef* cast = view.catalogue().find("artifact_cast_out");
    const bool cast_out = e != nullptr && cast != nullptr && e->row.kind == cast->id;
    text += " where " + (key != 0 ? artifact_name(key) : std::string("an artifact")) + " was " +
            (cast_out ? "cast out" : "lost") + ", " + std::to_string(row->origin_year);
    return text + dungeon_text(site);
}

std::string HistoryState::lair_keeper_name(std::int64_t site) const {
    using worldgen::history::EntityType;
    if (!sites_ || !loaded()) {
        return {};
    }
    const worldgen::inspect::DungeonRow* d = sites_->dungeon(site);
    const worldgen::inspect::SiteRow* row = sites_->row(site);
    std::int64_t m = d != nullptr && d->inhabitant_type == 1 ? d->inhabitant : 0;
    if (m == 0 && row != nullptr) {
        m = row->monster;
    }
    if (m == 0) {
        return "a monster";
    }
    const std::string* name = history_->view.name(EntityType::monster, m);
    return name != nullptr && !name->empty() ? *name : "monster " + std::to_string(m);
}

std::string HistoryState::lair_text(std::int64_t x, std::int64_t y) const {
    if (!loaded()) {
        return {};
    }
    std::string out;
    for (const worldgen::db::SiteRow& s : history_->tables.sites) {
        if (s.kind != 1 || s.x != x || s.y != y || s.origin_year > year_) {
            continue;
        }
        std::string part;
        if (!s.ended_year.has_value() || *s.ended_year > year_) {
            const std::string* name = s.monster != 0 ? history_->view.name(worldgen::history::EntityType::monster, s.monster) : nullptr;
            part = s.name + " (lair of " + (name != nullptr && !name->empty() ? *name : std::string("a monster")) + ")";
        } else if (s.ending == 10) {
            part = worldgen::inspect::former_lair_text(history_->tables, s.id);
        }
        if (!part.empty()) {
            out += (out.empty() ? "   |   " : "; ") + part;
        }
    }
    return out;
}

std::string HistoryState::monster_kind_noun(std::int64_t kind) const {
    for (const worldgen::db::MonsterKindRow& k : history_->tables.monster_kinds) {
        if (k.id == kind) {
            return k.noun.empty() ? k.name : k.noun;
        }
    }
    return "monster kind " + std::to_string(kind);
}

std::string HistoryState::fallen_temple_text(std::int64_t artifact) const {
    if (!sites_ || !loaded()) {
        return {};
    }
    const std::int64_t site = sites_->dungeon_of_artifact(artifact);
    const worldgen::inspect::SiteRow* row = site != 0 ? sites_->row(site) : nullptr;
    if (row == nullptr || row->kind != 6 || !row->ended_year.has_value() || *row->ended_year > year_) {
        return {};
    }
    const worldgen::history::ArtifactPlace p = history_->timeline.artifact_at(artifact, year_);
    return p.state == 6 ? dungeon_text(site) : std::string();
}

std::string HistoryState::ruin_dungeon_text(std::int64_t settlement) const {
    if (!sites_ || !loaded() || settlement == 0) {
        return {};
    }
    // 8.1: the derived ruin (kind 15) when the settlement has one, else a
    // lair on the ruin (kind 1 with this settlement: a fallen fortress).
    for (const int kind : {15, 1}) {
        for (const worldgen::inspect::SiteRow& row : sites_->rows()) {
            if (row.kind == kind && row.settlement == settlement && sites_->dungeon(row.id) != nullptr) {
                return dungeon_text(row.id);
            }
        }
    }
    return {};
}

}  // namespace unmapped

namespace unmapped {

// --- P6-05 15: grouped sites and the burial headstone ---------------------------

bool HistoryState::grouped(std::int64_t site) const {
    return std::binary_search(grouped_ids_.begin(), grouped_ids_.end(), site);
}

std::string HistoryState::site_group_text(std::size_t index) const {
    if (index >= groups_current_.size() || !sites_) {
        return {};
    }
    const worldgen::inspect::SiteGroup& g = groups_current_[index];
    std::int64_t fields = 0, barrows = 0, graves = 0;
    std::int64_t first = INT64_MAX, last = INT64_MIN;
    for (const std::int64_t id : g.members) {
        const worldgen::inspect::SiteRow* r = sites_->row(id);
        if (r == nullptr) {
            continue;
        }
        fields += r->kind == 11 ? 1 : 0;
        barrows += r->kind == 12 ? 1 : 0;
        graves += r->kind == 14 ? 1 : 0;
        first = std::min(first, r->origin_year);
        last = std::max(last, r->origin_year);
    }
    const auto count = [](std::int64_t n, const char* one, const char* many) {
        return std::to_string(n) + " " + (n == 1 ? one : many);
    };
    return count(static_cast<std::int64_t>(g.members.size()), "site", "sites") + ": " +
           count(fields, "battlefield", "battlefields") + ", " + count(barrows, "barrow", "barrows") + ", " +
           count(graves, "grave", "graves") + ", " + std::to_string(first) + " to " + std::to_string(last) +
           "; zoom in to see them";
}

std::array<std::int64_t, 2> HistoryState::derived_glyph_cell(std::int64_t site) const {
    const worldgen::inspect::SiteRow* r = sites_ ? sites_->row(site) : nullptr;
    if (r == nullptr) {
        return {0, 0};
    }
    std::array<std::int64_t, 2> at{r->x, r->y};
    if (r->kind == 13) {
        const std::int64_t town = sites_->burial_settlement(site);
        if (town != 0) {
            if (const auto cell = sites_->settlement_cell(town)) {
                at = worldgen::inspect::burial_glyph_offset(at, *cell);
            }
        }
    }
    return at;
}

// --- P6-05 14.1, 16: land marks ----------------------------------------------------

bool HistoryState::land_marks_drawn() const noexcept {
    return markers_available() && markers_enabled_ && marker_options_.land_marks && marks_.has_value() &&
           !marks_->rows().empty() && marks_->map_size() > 0;
}

void HistoryState::draw_land_marks(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height) const {
    if (!land_marks_drawn()) {
        return;
    }
    worldgen::inspect::draw_land_marks(rgb, width, height, 1U, *marks_, marks_->region_layer(), year_,
                                       marker_options_);
}

bool HistoryState::update_land_marks() {
    std::array<std::int64_t, 3> key{-1, -1, 0};
    if (land_marks_drawn()) {
        key = {static_cast<std::int64_t>(marks_->in_year(year_).size()),
               static_cast<std::int64_t>(marks_->in_year(year_ - worldgen::inspect::OLD_RUIN_YEARS).size()), 1};
    }
    if (key == mark_key_) {
        return false;
    }
    mark_key_ = key;
    // P6-06a 15.1: the shown mark and ring of every cell from the library
    // (shown_land_marks); for each shown cell 4 bytes: kind, old (0 or 1),
    // ring (0 or 1), 0; the point marks of radius 2 or more (kind != 8) that
    // are shown somewhere, for the smooth view's ring lines, and the slot of
    // each shown cell in that list (UINT32_MAX for none).
    std::vector<std::uint32_t> cells;
    std::vector<std::uint8_t> tints;
    std::vector<MarkRing> rings;
    std::vector<std::uint32_t> slots;
    std::uint32_t n = 0;
    if (key[2] == 1) {
        n = static_cast<std::uint32_t>(marks_->map_size());
        const worldgen::inspect::ShownLandMarks shown =
            worldgen::inspect::shown_land_marks(*marks_, marks_->region_layer(), n, n, year_);
        std::vector<std::pair<std::int64_t, std::uint32_t>> slot_of;  // (mark id, slot), ascending id
        for (std::size_t i = 0; i < shown.id.size(); ++i) {
            const std::int64_t id = shown.id[i];
            if (id == 0) {
                continue;
            }
            const worldgen::inspect::LandMarkRow* m = marks_->row(id);
            const bool old = year_ - m->year >= worldgen::inspect::OLD_RUIN_YEARS;
            cells.push_back(static_cast<std::uint32_t>(i));
            tints.push_back(static_cast<std::uint8_t>(m->kind));
            tints.push_back(old ? 1U : 0U);
            tints.push_back(shown.ring[i]);
            tints.push_back(0U);
            std::uint32_t slot = UINT32_MAX;
            if (m->radius >= 2 && m->kind != 8) {
                const auto it = std::lower_bound(slot_of.begin(), slot_of.end(), std::make_pair(id, std::uint32_t{0}));
                if (it != slot_of.end() && it->first == id) {
                    slot = it->second;
                } else {
                    slot = static_cast<std::uint32_t>(rings.size());
                    rings.push_back({static_cast<std::int32_t>(m->x), static_cast<std::int32_t>(m->y), m->radius,
                                     static_cast<std::uint8_t>(m->kind), old});
                    slot_of.insert(it, {id, slot});
                }
            }
            slots.push_back(slot);
        }
    }
    const bool changed = cells != mark_cells_ || tints != mark_tints_ || n != mark_n_ || slots != mark_slots_ ||
                         rings.size() != mark_rings_.size();
    mark_cells_ = std::move(cells);
    mark_tints_ = std::move(tints);
    mark_rings_ = std::move(rings);
    mark_slots_ = std::move(slots);
    mark_n_ = n;
    return changed;
}

std::string HistoryState::land_mark_text(std::int64_t x, std::int64_t y) const {
    if (!land_marks_drawn()) {
        return {};
    }
    const std::int64_t n = marks_->map_size();
    if (x < 0 || y < 0 || x >= n || y >= n) {
        return {};
    }
    std::vector<std::int64_t> ids = marks_->at_cell(static_cast<std::int32_t>(y * n + x), year_);
    // P6-06a 4: youngest first (larger year, then larger id); the index
    // gives ascending id.
    const auto year_of = [this](std::int64_t id) {
        const worldgen::inspect::LandMarkRow* m = marks_->row(id);
        return m != nullptr ? m->year : std::int64_t{0};
    };
    std::sort(ids.begin(), ids.end(), [&year_of](std::int64_t a, std::int64_t b) {
        const std::int64_t ya = year_of(a), yb = year_of(b);
        return ya != yb ? ya > yb : a > b;
    });
    std::string text;
    std::size_t shown = 0;
    for (const std::int64_t id : ids) {
        if (shown == 4) {
            text += "; and " + std::to_string(ids.size() - shown) + " more";
            break;
        }
        const worldgen::inspect::LandMarkRow* m = marks_->row(id);
        if (m == nullptr) {
            continue;
        }
        std::string source(worldgen::inspect::land_mark_source_word(m->source));
        if (m->radius == 0) {
            const std::optional<std::string> name = region_name(m->region);
            source += " of " + (name ? *name : "region " + std::to_string(m->region));
        }
        text += "; marked: " + std::string(worldgen::inspect::land_mark_word(m->kind)) + " (" + source + ", " +
                std::to_string(m->year) + ")";
        ++shown;
    }
    return text;
}

std::string HistoryState::land_mark_place_text(std::int64_t id) const {
    const worldgen::inspect::LandMarkRow* m = marks_ ? marks_->row(id) : nullptr;
    if (m == nullptr) {
        return {};
    }
    return std::string(worldgen::inspect::land_mark_word(m->kind)) + " at (" + std::to_string(m->x) + ", " +
           std::to_string(m->y) + ")" +
           (m->radius == 0 ? std::string(", the whole region") : ", " + std::to_string(m->radius) + " cells");
}

// --- P6-08a 18, 19: land moods and creatures of place ----------------------------

bool HistoryState::land_moods_drawn() const noexcept {
    return markers_available() && markers_enabled_ && marker_options_.moods && moods_.has_value() &&
           !moods_->rows().empty() && moods_->map_size() > 0;
}

bool HistoryState::creatures_drawn() const noexcept {
    return markers_available() && markers_enabled_ && marker_options_.creatures && creatures_.has_value() &&
           !creatures_->places().empty();
}

void HistoryState::draw_land_moods(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height) const {
    if (!land_moods_drawn()) {
        return;
    }
    worldgen::inspect::draw_land_moods(rgb, width, height, 1U, *moods_, year_, marker_options_);
}

void HistoryState::draw_creature_glyphs(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height) const {
    if (!markers_available() || !markers_enabled_ || !moods_ || !creatures_) {
        return;
    }
    worldgen::inspect::draw_creature_glyphs(rgb, width, height, 1U, *moods_, *creatures_, year_, marker_options_);
}

bool HistoryState::update_land_moods() {
    // The key: the ids of the rows holding at Y (rows of N2 and H2 end).
    std::vector<std::int64_t> key{-1};
    if (land_moods_drawn()) {
        key = {1};
        for (const worldgen::inspect::LandMoodRow& m : moods_->rows()) {
            if (m.from_year <= year_ && (!m.to_year || year_ < *m.to_year)) {
                key.push_back(m.id);
            }
        }
    }
    if (key == mood_key_) {
        return false;
    }
    mood_key_ = key;
    std::vector<std::uint32_t> cells;
    std::vector<std::uint8_t> codes;
    std::uint32_t n = 0;
    if (key.front() == 1) {
        n = static_cast<std::uint32_t>(moods_->map_size());
        // Every code's pixel over black; the decoding is exact, as each
        // differs from the others (checked here, a program invariant).
        std::vector<std::pair<std::uint32_t, std::uint8_t>> table;
        for (const std::uint8_t core : {std::uint8_t{0}, std::uint8_t{0x10}}) {
            for (std::uint8_t tint = 0; tint <= 9; ++tint) {
                const auto code = static_cast<std::uint8_t>(core | tint);
                if (code == 0) {
                    continue;
                }
                const worldgen::inspect::Rgb p = mood_pixel(worldgen::inspect::Rgb{0, 0, 0}, code);
                const std::uint32_t packed = (std::uint32_t{p.r} << 16U) | (std::uint32_t{p.g} << 8U) | p.b;
                for (const auto& e : table) {
                    if (e.first == packed || packed == 0U) {
                        throw std::runtime_error("the land-mood tints cannot be told apart over black");
                    }
                }
                table.emplace_back(packed, code);
            }
        }
        std::vector<std::uint8_t> scratch(std::size_t{n} * n * 3U, 0U);
        worldgen::inspect::draw_land_moods(scratch, n, n, 1U, *moods_, year_, marker_options_);
        for (std::size_t c = 0; c < std::size_t{n} * n; ++c) {
            const std::uint32_t packed = (std::uint32_t{scratch[c * 3U]} << 16U) |
                                         (std::uint32_t{scratch[c * 3U + 1U]} << 8U) | scratch[c * 3U + 2U];
            if (packed == 0U) {
                continue;
            }
            std::uint8_t code = 0;
            for (const auto& e : table) {
                if (e.first == packed) {
                    code = e.second;
                }
            }
            if (code == 0) {
                throw std::runtime_error("draw_land_moods drew a colour the viewer cannot decode at cell " +
                                         std::to_string(c));
            }
            cells.push_back(static_cast<std::uint32_t>(c));
            codes.push_back(code);
        }
    }
    const bool changed = cells != mood_cells_ || codes != mood_codes_ || n != mood_n_;
    mood_cells_ = std::move(cells);
    mood_codes_ = std::move(codes);
    mood_n_ = n;
    return changed;
}

std::string HistoryState::land_mood_text(std::int64_t x, std::int64_t y) const {
    if (!land_moods_drawn()) {
        return {};
    }
    const std::int64_t n = moods_->map_size();
    if (x < 0 || y < 0 || x >= n || y >= n) {
        return {};
    }
    const auto xi = static_cast<std::int32_t>(x), yi = static_cast<std::int32_t>(y);
    const std::vector<std::int64_t> ids = moods_->at_cell(xi, yi, year_);
    std::string text;
    std::size_t shown = 0;
    for (const std::int64_t id : ids) {
        if (shown == 3) {
            text += "; and " + std::to_string(ids.size() - shown) + " more";
            break;
        }
        const worldgen::inspect::LandMoodRow* m = moods_->row(id);
        if (m == nullptr) {
            continue;
        }
        text += "; mood: " + std::string(worldgen::inspect::mood_word(m->mood)) + " (" +
                std::string(worldgen::inspect::mood_source_word(m->source)) + ", " + std::to_string(m->from_year) +
                (m->to_year ? " to " + std::to_string(*m->to_year) : std::string()) + ")";
        ++shown;
    }
    if (moods_->mood_at(xi, yi, year_).core) {
        text += "; blighted waste";
    }
    return text;
}

std::vector<std::int64_t> HistoryState::foci_shown() const {
    std::vector<std::int64_t> out;
    if (!land_moods_drawn()) {
        return out;
    }
    for (const std::int64_t id : moods_->foci()) {
        const worldgen::inspect::LandMoodRow* m = moods_->row(id);
        if (m != nullptr && m->from_year <= year_ && (!m->to_year || year_ < *m->to_year)) {
            out.push_back(id);
        }
    }
    return out;
}

std::int64_t HistoryState::creature_from_year(std::int64_t id) const {
    // 14.2, through the library's one rule (the check keeps its own read).
    return creatures_ ? creatures_->shown_from(id) : 0;
}

std::vector<std::int64_t> HistoryState::creatures_shown() const {
    std::vector<std::int64_t> out;
    if (!creatures_drawn()) {
        return out;
    }
    for (const worldgen::inspect::CreaturePlaceRow& p : creatures_->places()) {
        if (creature_from_year(p.id) <= year_) {
            out.push_back(p.id);
        }
    }
    return out;
}

std::string HistoryState::focus_text(std::int64_t id) const {
    const worldgen::inspect::LandMoodRow* m = moods_ ? moods_->row(id) : nullptr;
    if (m == nullptr) {
        return {};
    }
    std::string text = "fae " + std::string(worldgen::inspect::mood_source_word(m->source)) + " of the fae wood";
    if (m->cause != 0) {
        const std::optional<std::string> name = region_name(m->cause);
        text += " of " + (name ? *name : "region " + std::to_string(m->cause));
    }
    return text + ", since " + std::to_string(m->from_year);
}

std::string HistoryState::creature_text(std::int64_t id, bool sought) const {
    const worldgen::inspect::CreaturePlaceRow* p = creatures_ ? creatures_->place(id) : nullptr;
    if (p == nullptr || !moods_ || !sites_) {
        return {};
    }
    std::string text = worldgen::inspect::creature_why_text(*creatures_, *sites_, *moods_, *p);
    // P6-08a r2 19: a friendly place adds why it is sought (T26's reason).
    const worldgen::inspect::CreatureKindRow* k = creatures_->kind(p->kind);
    if (sought && k != nullptr && k->temper == 3 && k->quest != 0) {
        text += "; sought for: " + std::string(worldgen::inspect::creature_quest_word(k->quest));
    }
    return text;
}

std::string HistoryState::occupant_text(std::int64_t site) const {
    if (!creatures_ || !moods_ || !sites_) {
        return {};
    }
    const worldgen::inspect::Occupant o = creatures_->occupant_of(site);
    if (o.type != 8) {
        return {};
    }
    const std::string why = creature_text(o.id);
    return why.empty() ? std::string() : "; creatures: " + why;
}

// --- Spellbooks (spec P6-06 12) -----------------------------------------------

const worldgen::db::BookRow* HistoryState::book(std::int64_t id) const noexcept {
    return loaded() ? find_row(history_->tables.books, id) : nullptr;
}

bool HistoryState::copy_shown(const worldgen::inspect::SpellbookRow& row) const {
    const worldgen::db::BookRow* b = book(row.book);
    if (b == nullptr || b->year > year_) {
        return false;
    }
    const worldgen::history::HistoryView::Event* e = history_->view.event(row.event);
    return e == nullptr || e->row.year <= year_;
}

std::string HistoryState::copy_site_name(std::int64_t site) const {
    using worldgen::history::EntityType;
    if (!loaded()) {
        return {};
    }
    const std::string* name = history_->view.name(EntityType::site, site);
    if (name != nullptr && !name->empty()) {
        return *name;
    }
    const worldgen::inspect::SiteRow* row = sites_ ? sites_->row(site) : nullptr;
    if (row != nullptr && row->settlement != 0) {
        const std::string* town = history_->view.name(EntityType::settlement, row->settlement);
        if (town != nullptr && !town->empty()) {
            return *town;
        }
    }
    return row != nullptr ? std::string(worldgen::inspect::site_kind_word(row->kind)) : "site " + std::to_string(site);
}

namespace {

// P6-06 12: "; books: a, b, c and <k> more".
std::string books_list(const std::vector<std::string>& items) {
    if (items.empty()) {
        return {};
    }
    std::string text = "; books: ";
    const std::size_t shown = std::min<std::size_t>(items.size(), 3);
    for (std::size_t i = 0; i < shown; ++i) {
        text += (i == 0 ? "" : ", ") + items[i];
    }
    if (items.size() > shown) {
        text += " and " + std::to_string(items.size() - shown) + " more";
    }
    return text;
}

}  // namespace

std::string HistoryState::books_text(std::int64_t site) const {
    if (!spellbooks_ || !loaded() || site == 0) {
        return {};
    }
    std::vector<std::string> items;
    for (const worldgen::inspect::SpellbookRow* r : spellbooks_->at_site(site)) {
        if (copy_shown(*r)) {
            items.push_back(book(r->book)->title + " (" + std::string(worldgen::inspect::copy_state_word(r->state)) +
                            ")");
        }
    }
    return books_list(items);
}

std::string HistoryState::plundered_books_text(std::int64_t settlement) const {
    if (!spellbooks_ || !loaded() || settlement == 0) {
        return {};
    }
    std::vector<std::string> items;
    for (const worldgen::inspect::SpellbookRow* r : spellbooks_->at_settlement(settlement)) {
        if (copy_shown(*r)) {
            items.push_back(book(r->book)->title + " (" + std::string(worldgen::inspect::copy_state_word(r->state)) +
                            " from " + copy_site_name(r->from_site) + ")");
        }
    }
    return books_list(items);
}

std::string HistoryState::left_books_text(std::int64_t settlement) const {
    if (!spellbooks_ || !sites_ || !loaded() || settlement == 0) {
        return {};
    }
    std::vector<std::string> items;
    for (const worldgen::inspect::SpellbookRow& r : spellbooks_->rows()) {
        if (r.state != 2 || r.site == 0) {
            continue;
        }
        const worldgen::inspect::SiteRow* site = sites_->row(r.site);
        if (site == nullptr || site->settlement != settlement || !copy_shown(r)) {
            continue;
        }
        items.push_back(book(r.book)->title + " (left at " + copy_site_name(r.site) + ")");
    }
    return books_list(items);
}

}  // namespace unmapped
