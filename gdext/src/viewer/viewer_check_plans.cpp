#include "viewer/viewer_check_plans.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/variant/char_string.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "viewer/layer_map_view.hpp"
#include "viewer/viewer_model.hpp"
#include "viewer/viewer_screen.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/derive/plans.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/plan_index.hpp"

namespace unmapped {

namespace {

namespace wi = worldgen::inspect;

godot::String to_godot(const std::string& text) {
    return godot::String::utf8(text.c_str());
}

std::string to_utf8(const godot::String& text) {
    const godot::CharString c = text.utf8();
    return std::string(c.get_data(), static_cast<std::size_t>(c.length()));
}

struct OwnPlans {
    std::optional<worldgen::db::WorldReader> reader;
    std::optional<worldgen::history::LoadedHistory> history;
    std::optional<wi::PlanIndex> plans;
    std::string problem;
};

OwnPlans open_own(const godot::String& path) {
    OwnPlans w;
    try {
        auto reader = worldgen::db::WorldReader::open(to_utf8(path));
        if (!reader.ok()) {
            w.problem = reader.error().message;
            return w;
        }
        w.reader.emplace(std::move(reader).value());
        auto h = worldgen::history::load_history(*w.reader);
        if (!h.ok()) {
            w.problem = h.error().message;
            return w;
        }
        w.history.emplace(std::move(h).value());
        auto p = wi::PlanIndex::load(*w.reader, &*w.history);
        if (!p.ok()) {
            w.problem = p.error().message;
            return w;
        }
        w.plans.emplace(std::move(p).value());
    } catch (const std::exception& e) {
        w.problem = e.what();
    }
    return w;
}

// The cells whose centre lies on a plot, row by row.
std::vector<std::pair<std::int32_t, std::int32_t>> plot_cells(const wi::PlanRow& row, const wi::PlanPart& plot) {
    std::vector<std::pair<std::int32_t, std::int32_t>> out;
    const std::int64_t ox = 16 * std::int64_t{row.anchor_x} + 8, oy = 16 * std::int64_t{row.anchor_y} + 8;
    std::int64_t lx = 0, hx = 0, ly = 0, hy = 0;
    bool first = true;
    for (const wi::PlanPoint& p : plot.points) {
        const std::int64_t x = ox + p.u, y = oy + p.v;
        lx = first ? x : std::min(lx, x);
        hx = first ? x : std::max(hx, x);
        ly = first ? y : std::min(ly, y);
        hy = first ? y : std::max(hy, y);
        first = false;
    }
    for (std::int64_t cy = ly / 16 - 1; cy <= hy / 16 + 1; ++cy) {
        for (std::int64_t cx = lx / 16 - 1; cx <= hx / 16 + 1; ++cx) {
            if (cx < 0 || cy < 0) {
                continue;
            }
            // The hover names a plot that covers any point of the cell.
            bool covers = false;
            for (std::int64_t dv = -7; dv <= 7 && !covers; dv += 2) {
                for (std::int64_t du = -7; du <= 7 && !covers; du += 2) {
                    covers = wi::plan_plot_holds(plot, 16 * cx + 8 + du - ox, 16 * cy + 8 + dv - oy);
                }
            }
            if (covers) {
                out.emplace_back(static_cast<std::int32_t>(cx), static_cast<std::int32_t>(cy));
            }
        }
    }
    return out;
}

std::string hover(ViewerScreen& screen, std::int32_t x, std::int32_t y) {
    screen.hover_cell(x, y);
    return to_utf8(screen.cell_label()->get_text());
}

}  // namespace

void check_plans(ViewerScreen& screen, const ViewerCheckOptions& options, const CheckExpect& expect) {
    godot::Ref<ViewerModel> model = screen.get_model();
    const wi::PlanIndex* shown = model->plan_index();
    if (shown == nullptr) {
        expect(!options.expect_plans, "U0 the viewer read the settlement plans");
        return;
    }
    const OwnPlans w = open_own(model->get_world_path());
    if (!w.plans) {
        expect(false, "U0 the check reads the plans itself: " + to_godot(w.problem));
        return;
    }
    const wi::PlanIndex& own = *w.plans;
    const worldgen::history::HistoryTables& t = w.history->tables;
    // U0
    std::size_t stood = 0;
    bool every = true;
    for (const worldgen::db::SettlementRow& s : t.settlements) {
        if (s.founded_year <= t.end_year && (!s.ruined_year || s.founded_year < *s.ruined_year)) {
            ++stood;
            every = every && shown->of_settlement(s.id) != nullptr;
        }
    }
    bool parts_equal = shown->rows().size() == own.rows().size();
    for (const wi::PlanRow& r : own.rows()) {
        parts_equal = parts_equal && shown->parts(r.id).size() == own.parts(r.id).size();
    }
    expect(every && stood == shown->rows().size() && parts_equal,
           "U0 the viewer lists a plan for each of the " + to_godot(std::to_string(stood)) +
               " settlements that ever stood, with the part counts of PlanIndex (" +
               to_godot(std::to_string(shown->rows().size())) + " plans)");
    expect(screen.map_view()->plans_shown() == model->get_marker_option("plans"),
           "U0 the map view draws the plans while the Plans box is on");
    // U1: the main capital's seat.
    {
        bool found = false, named = false;
        std::string text, name;
        for (const worldgen::db::CivilizationRow& c : t.civilizations) {
            if (c.ended_year || c.capital == 0) {
                continue;
            }
            const wi::PlanRow* row = own.of_settlement(c.capital);
            if (row == nullptr) {
                continue;
            }
            for (const wi::PlanPart& p : own.parts(row->id)) {
                if (p.kind != worldgen::derive::PART_PLOT || p.use != worldgen::derive::PLOT_SEAT || p.ref != c.id) {
                    continue;
                }
                found = true;
                name = c.name;
                for (const auto& [x, y] : plot_cells(*row, p)) {
                    text = hover(screen, x, y);
                    if (text.find("; seat: " + c.name) != std::string::npos) {
                        named = true;
                        break;
                    }
                }
                break;
            }
            if (found) {
                break;
            }
        }
        expect(found && named, "U1 the main capital's hover names its seat (" + to_godot(name) + "): " + to_godot(text));
    }
    // U2: a ruin plan's decay.
    {
        bool found = false, named = false;
        std::string text, word;
        for (const wi::PlanRow& r : own.rows()) {
            if (r.decay == 0 || own.parts(r.id).empty()) {
                continue;
            }
            found = true;
            word = std::string(wi::decay_word(r.decay));
            for (std::int32_t dy = -2; dy <= 2 && !named; ++dy) {
                for (std::int32_t dx = -2; dx <= 2 && !named; ++dx) {
                    const std::int32_t x = r.anchor_x + dx, y = r.anchor_y + dy;
                    if (x < 0 || y < 0 || x >= own.map_size() || y >= own.map_size() ||
                        !own.inside(r.id, 16 * x + 8, 16 * y + 8)) {
                        continue;
                    }
                    text = hover(screen, x, y);
                    named = text.find("; plan: ") != std::string::npos && text.find(", " + word) != std::string::npos;
                }
            }
            if (named) {
                break;
            }
        }
        expect(!found || named, "U2 a ruin's hover names its decay '" + to_godot(word) + "': " + to_godot(text));
        if (!found) {
            godot::UtilityFunctions::print("U2 note: the world has no ruin plan");
        }
    }
    // U3: a mixed plan's hover lists two races.
    {
        bool found = false, listed = false;
        std::string text;
        for (const wi::PlanRow& r : own.rows()) {
            std::vector<std::int64_t> races;
            for (const wi::PlanPart& p : own.parts(r.id)) {
                if (p.kind == worldgen::derive::PART_DISTRICT && p.use != worldgen::derive::DISTRICT_OLD_TOWN &&
                    p.use != worldgen::derive::DISTRICT_KEEP &&
                    std::find(races.begin(), races.end(), p.race) == races.end()) {
                    races.push_back(p.race);
                }
            }
            if (races.size() < 2U) {
                continue;
            }
            found = true;
            for (std::int32_t dy = -2; dy <= 2 && !listed; ++dy) {
                for (std::int32_t dx = -2; dx <= 2 && !listed; ++dx) {
                    const std::int32_t x = r.anchor_x + dx, y = r.anchor_y + dy;
                    if (x < 0 || y < 0 || x >= own.map_size() || y >= own.map_size() ||
                        !own.inside(r.id, 16 * x + 8, 16 * y + 8)) {
                        continue;
                    }
                    text = hover(screen, x, y);
                    const std::size_t q = text.find("quarters: ");
                    if (q != std::string::npos) {
                        const std::size_t end = text.find(';', q);
                        const std::string list = text.substr(q, end == std::string::npos ? std::string::npos : end - q);
                        listed = list.find(", ") != std::string::npos;
                    }
                }
            }
            if (listed) {
                break;
            }
        }
        if (options.expect_mixed_plan || found) {
            expect(listed || (!found && !options.expect_mixed_plan),
                   "U3 a mixed plan's hover lists two races: " + to_godot(text));
        } else {
            godot::UtilityFunctions::print("U3 note: the world has no mixed plan");
        }
    }
    screen.hover_cell(-1, -1);
}

}  // namespace unmapped
