#include "viewer/history_state.hpp"

#include <array>
#include <algorithm>
#include <chrono>
#include <exception>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/db/result.hpp"
#include "worldgen/history/digest.hpp"
#include "worldgen/history/event_catalogue.hpp"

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
                                    worldgen::inspect::GLYPH_ORDER_SEAT, worldgen::inspect::GLYPH_HARBOUR}) {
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
    try {
        update_markers();
    } catch (const std::exception& e) {
        markers_.reset();
        markers_current_ = {};
        markers_error_code_ = "corrupt_layer";
        markers_error_message_ = e.what();
    }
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

// Whether cell (x, y) lies within one cell of the segment a-b (squared
// distance from the cell to the segment at most 2, so the diagonal
// neighbours of a drawn pixel count).
bool near_segment(std::int64_t x, std::int64_t y, const std::array<std::int64_t, 2>& a,
                  const std::array<std::int64_t, 2>& b) {
    const double dx = static_cast<double>(b[0] - a[0]);
    const double dy = static_cast<double>(b[1] - a[1]);
    const double px = static_cast<double>(x - a[0]);
    const double py = static_cast<double>(y - a[1]);
    const double len2 = dx * dx + dy * dy;
    double t = len2 > 0.0 ? (px * dx + py * dy) / len2 : 0.0;
    t = std::clamp(t, 0.0, 1.0);
    const double ex = px - t * dx;
    const double ey = py - t * dy;
    return ex * ex + ey * ey <= 2.0;
}

const char* road_motive_word(int motive) {
    switch (motive) {
        case 1: return "trade";
        case 2: return "opening";
        case 3: return "realm";
        case 4: return "pass";
        default: return "road";
    }
}

}  // namespace

std::string HistoryState::road_links_text(std::int64_t x, std::int64_t y) const {
    using worldgen::history::EntityType;
    if (!loaded() || markers_current_.roads.empty()) {
        return {};
    }
    const auto& view = history_->view;
    const auto name_of = [&view](EntityType type, std::int64_t id, const char* fallback) {
        const std::string* name = id != 0 ? view.name(type, id) : nullptr;
        return name != nullptr && !name->empty() ? *name : std::string(fallback) + " " + std::to_string(id);
    };
    std::vector<worldgen::history::RoadLink> links;  // read only when a link is near
    std::string text;
    for (const worldgen::inspect::RoadLinkMarker& m : markers_current_.roads) {
        bool near = false;
        for (std::size_t i = 0; i + 1 < m.cells.size() && !near; ++i) {
            near = near_segment(x, y, m.cells[i], m.cells[i + 1]);
        }
        if (!near) {
            continue;
        }
        if (links.empty()) {
            links = history_->timeline.roads_at(year_);
        }
        const auto it = std::find_if(links.begin(), links.end(),
                                     [&m](const worldgen::history::RoadLink& l) { return l.opened == m.opened; });
        if (it == links.end()) {
            continue;
        }
        const auto* opened = view.event(it->opened);
        const std::string since = opened != nullptr ? ", since " + std::to_string(opened->row.year) : std::string();
        std::string line;
        if (it->way == 2) {
            line = "sea route from " + name_of(EntityType::settlement, it->from, "settlement") + " to " +
                   name_of(EntityType::settlement, it->to, "settlement") + " by " +
                   name_of(EntityType::site, it->from_site, "site") + " and " +
                   name_of(EntityType::site, it->to_site, "site") + since;
        } else {
            line = "road from " + name_of(EntityType::settlement, it->from, "settlement") + " to " +
                   name_of(EntityType::settlement, it->to, "settlement") + " (" + road_motive_word(it->motive) +
                   "), built by " + name_of(EntityType::civilization, it->builder, "civilization") +
                   (it->partner != 0 ? " with " + name_of(EntityType::civilization, it->partner, "civilization")
                                     : std::string()) +
                   since;
        }
        text += (text.empty() ? "" : "; ") + line;
    }
    return text;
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
           a.artifacts == b.artifacts && a.roads == b.roads;  // P6-02 14.4: the links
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
        markers_scratch_.roads.clear();
    }
    const bool changed = !same_markers(markers_scratch_, markers_current_);
    if (changed) {
        std::swap(markers_scratch_, markers_current_);
    } else {
        markers_current_.year = markers_scratch_.year;
    }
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
    drawn_valid_ = false;
    return std::nullopt;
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

}  // namespace unmapped
