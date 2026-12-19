#include "viewer/viewer_check_plans.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/variant/char_string.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "viewer/layer_map_view.hpp"
#include "viewer/plan_shapes.hpp"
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

// A hover inside a plan's footprint, within 2 cells of its anchor, that
// holds `want`; the last text read.
bool hover_holds(ViewerScreen& screen, const wi::PlanIndex& own, const wi::PlanRow& r, const std::string& want,
                 std::string& text) {
    for (std::int32_t dy = -2; dy <= 2; ++dy) {
        for (std::int32_t dx = -2; dx <= 2; ++dx) {
            const std::int32_t x = r.anchor_x + dx, y = r.anchor_y + dy;
            if (x < 0 || y < 0 || x >= own.map_size() || y >= own.map_size() || !own.inside(r.id, 16 * x + 8, 16 * y + 8)) {
                continue;
            }
            text = hover(screen, x, y);
            if (text.find(want) != std::string::npos) {
                return true;
            }
        }
    }
    return false;
}

// P6-08b 20: U4 to U7.
void check_plans_p608b(ViewerScreen& screen, const ViewerCheckOptions& options, const CheckExpect& expect,
                       const wi::PlanIndex& own, const wi::PlanIndex& shown, const std::vector<PlanShape>& shapes) {
    namespace d = worldgen::derive;
    // U4: a standing town's lot count, in its hover (plan_text ", <n> lots"), equals PlanIndex::lots.
    {
        const wi::PlanRow* town = nullptr;
        for (const wi::PlanRow& r : own.rows()) {
            if (r.decay == 0 && own.lots(r.id) > 0 && (town == nullptr || (own.kind(r.id) == 3 && own.kind(town->id) != 3))) {
                town = &r;
            }
        }
        if (town == nullptr) {
            expect(!options.expect_lots, "U4 a standing town with lots: none");
            if (!options.expect_lots) {
                godot::UtilityFunctions::print("U4 note: the world has no standing plan with lots");
            }
        } else {
            const std::int64_t n = own.lots(town->id);
            std::string text;
            const bool named = hover_holds(screen, own, *town, ", " + std::to_string(n) + " lots", text);
            expect(named && shown.lots(town->id) == n,
                   "U4 plan p" + to_godot(std::to_string(town->id)) + ": the viewer's lot count equals PlanIndex::lots (" +
                       to_godot(std::to_string(n)) + "): " + to_godot(text));
            // The hover of a lot row: "; lots: <n> (<race key>)".
            bool lot_named = false;
            std::string lot_text, lot_want;
            for (const wi::PlanPart& p : own.parts(town->id)) {
                if (p.kind != d::PART_LOT_ROW) {
                    continue;
                }
                lot_want = "; lots: " + std::to_string(p.use) + " (" + std::string(own.race_key(p.race)) + ")";
                for (const auto& [x, y] : plot_cells(*town, p)) {
                    lot_text = hover(screen, x, y);
                    if (lot_text.find(lot_want) != std::string::npos) {
                        lot_named = true;
                        break;
                    }
                }
                break;
            }
            expect(lot_named, "U4 a lot row's hover names '" + to_godot(lot_want) + "': " + to_godot(lot_text));
        }
    }
    // U5: a standing town's hover names a civic plot ("; <use word>", not below).
    {
        bool found = false, named = false;
        std::string text, word;
        for (const wi::PlanRow& r : own.rows()) {
            if (r.decay != 0) {
                continue;
            }
            for (const wi::PlanPart& p : own.parts(r.id)) {
                if (p.kind != d::PART_PLOT || p.use < d::PLOT_MARKET || p.use > d::PLOT_WAYSHRINE || own.below(p)) {
                    continue;
                }
                found = true;
                word = std::string(wi::plan_use_word(p.kind, p.use));
                const std::string want = "; " + word;
                for (const auto& [x, y] : plot_cells(r, p)) {
                    text = hover(screen, x, y);
                    for (std::size_t at = text.find(want); at != std::string::npos && !named; at = text.find(want, at + 1)) {
                        const std::size_t end = at + want.size();
                        named = end == text.size() || text[end] == ';';
                    }
                    if (named) {
                        break;
                    }
                }
                break;
            }
            if (named) {
                break;
            }
        }
        if (found || options.expect_lots) {
            expect(named, "U5 a standing town's hover names its civic plot '" + to_godot(word) + "': " + to_godot(text));
        } else {
            godot::UtilityFunctions::print("U5 note: the world has no standing civic plot");
        }
    }
    // U6: a below plot draws no fill, only its outline (and its hover says "(below)").
    {
        std::size_t below = 0, filled = 0, outlined = 0;
        for (const wi::PlanRow& r : shown.rows()) {
            for (const wi::PlanPart& p : shown.parts(r.id)) {
                if (p.kind != d::PART_PLOT || !shown.below(p)) {
                    continue;
                }
                ++below;
                for (const PlanShape& sh : shapes) {
                    if (sh.plan == r.id && sh.seq == p.seq && sh.part_kind == d::PART_PLOT) {
                        filled += sh.kind == PlanShape::Kind::fill ? 1U : 0U;
                        outlined += sh.kind == PlanShape::Kind::line ? 1U : 0U;
                    }
                }
            }
        }
        if (below == 0) {
            godot::UtilityFunctions::print("U6 note: the world has no plot below ground");
        } else {
            expect(filled == 0 && outlined == below,
                   "U6 the " + to_godot(std::to_string(below)) + " plots below ground draw no fill (" +
                       to_godot(std::to_string(filled)) + ") and one outline each (" +
                       to_godot(std::to_string(outlined)) + ")");
        }
    }
    // L-B12: at the plan zoom no river line of the map is drawn inside a plan
    // box that holds a river band (the band takes its place).
    {
        godot::Ref<ViewerModel> model = screen.get_model();
        LayerMapView* view = screen.map_view();
        const PlanShape* band = nullptr;
        const PlanShape* box = nullptr;
        for (const PlanShape& sh : shapes) {
            if (sh.kind == PlanShape::Kind::river && band == nullptr) {
                band = &sh;
            }
        }
        for (const PlanShape& sh : shapes) {
            if (band != nullptr && sh.kind == PlanShape::Kind::box && sh.plan == band->plan) {
                box = &sh;
            }
        }
        const int64_t before = model->get_selected_view();
        const int64_t territory = model->get_territory_view();
        if (box == nullptr || territory < 0 || !model->select_view(territory)) {
            godot::UtilityFunctions::print("L-B12 note: no plan with a river band, or no territory view");
        } else {
            const double z = 2.0 * LayerMapView::PLAN_ZOOM;
            const godot::Vector2 centre((box->x0 + box->x1) / 2.0F, (box->y0 + box->y1) / 2.0F);
            view->centre_on(godot::Vector2(std::floor(centre.x), std::floor(centre.y)), z);
            const godot::Vector2 o = view->get_shown_rect().position;
            const auto zf = static_cast<float>(z);
            const godot::Rect2 r(o + godot::Vector2(box->x0, box->y0) * zf + godot::Vector2(1.0F, 1.0F),
                                 godot::Vector2(box->x1 - box->x0, box->y1 - box->y0) * zf - godot::Vector2(2.0F, 2.0F));
            std::size_t inside = 0, items = 0;
            for (const auto& item : view->river_draw_items()) {
                ++items;
                for (std::size_t i = 0; i + 1 < item.points.size(); ++i) {
                    inside += r.has_point((item.points[i] + item.points[i + 1]) / 2.0F) ? 1U : 0U;
                }
            }
            expect(inside == 0 && view->plans_shown(),
                   "L-B12 plan p" + to_godot(std::to_string(box->plan)) + ": no map river line inside its box at zoom " +
                       to_godot(std::to_string(static_cast<int>(z))) + " (" + to_godot(std::to_string(inside)) +
                       " segments inside, " + to_godot(std::to_string(items)) + " river lines drawn)");
            model->select_view(before);
            view->fit_to_view();
        }
    }
    // U7: a ruin of decay 3 or 4 draws fewer wall pixels than the same plan at decay 0 (test seam).
    {
        const wi::PlanRow* ruin = nullptr;
        for (const wi::PlanRow& r : own.rows()) {
            if (r.decay < 3) {
                continue;
            }
            for (const wi::PlanPart& p : own.parts(r.id)) {
                ruin = p.kind == d::PART_WALL ? &r : ruin;
            }
            if (ruin != nullptr) {
                break;
            }
        }
        if (ruin == nullptr) {
            godot::UtilityFunctions::print("U7 note: the world has no walled ruin of decay 3 or 4");
        } else {
            double now = 0.0, whole = 0.0;
            for (const wi::PlanPart& p : own.parts(ruin->id)) {
                if (p.kind != d::PART_WALL) {
                    continue;
                }
                for (const PlanShape& sh : plan_part_shapes(own, *ruin, p, ruin->decay)) {
                    now += plan_shape_cover_m2(sh);
                }
                for (const PlanShape& sh : plan_part_shapes(own, *ruin, p, 0)) {
                    whole += plan_shape_cover_m2(sh);
                }
            }
            expect(now < whole, "U7 ruin p" + to_godot(std::to_string(ruin->id)) + " (decay " +
                                    to_godot(std::to_string(ruin->decay)) + ") draws walls over " +
                                    to_godot(std::to_string(static_cast<std::int64_t>(now))) + " m2 against " +
                                    to_godot(std::to_string(static_cast<std::int64_t>(whole))) + " at decay 0");
        }
    }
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
    const std::shared_ptr<const std::vector<PlanShape>> shapes = model->plan_shapes();
    const std::vector<PlanShape> none;
    check_plans_p608b(screen, options, expect, own, *shown, shapes ? *shapes : none);
    screen.hover_cell(-1, -1);
}

}  // namespace unmapped
