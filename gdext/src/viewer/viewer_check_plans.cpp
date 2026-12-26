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

// A hover inside a plan's footprint, within 2 cells of its centre C, that
// holds `want`; the last text read. (P6-08c r5: C, not the anchor, which a
// moved plan leaves up to 240 m behind; for any other plan the two lie within
// 80 m, and the search keeps its old cells by also trying the anchor's.)
bool hover_holds(ViewerScreen& screen, const wi::PlanIndex& own, const wi::PlanRow& r, const std::string& want,
                 std::string& text) {
    const std::int32_t c_x = static_cast<std::int32_t>((16 * std::int64_t{r.anchor_x} + 8 + r.cx) / 16);
    const std::int32_t c_y = static_cast<std::int32_t>((16 * std::int64_t{r.anchor_y} + 8 + r.cy) / 16);
    for (const auto& [bx, by] : {std::pair{r.anchor_x, r.anchor_y}, std::pair{c_x, c_y}}) {
    for (std::int32_t dy = -2; dy <= 2; ++dy) {
        for (std::int32_t dx = -2; dx <= 2; ++dx) {
            const std::int32_t x = bx + dx, y = by + dy;
            if (x < 0 || y < 0 || x >= own.map_size() || y >= own.map_size() || !own.inside(r.id, 16 * x + 8, 16 * y + 8)) {
                continue;
            }
            text = hover(screen, x, y);
            if (text.find(want) != std::string::npos) {
                return true;
            }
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
                // P6-09a: a shop row reads "; shops: ..." and a row below
                // "; lots below: ..." (U9, U14 check those).
                if (p.kind != d::PART_LOT_ROW || own.shop_row(p.plan, p.seq) || own.below_lot(p.plan, p.seq)) {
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
    // U6: a below plot draws a light tint and a dashed outline (P6-08d; was no fill, only its outline).
    {
        std::size_t below = 0, filled = 0, outlined = 0, strong = 0;
        for (const wi::PlanRow& r : shown.rows()) {
            for (const wi::PlanPart& p : shown.parts(r.id)) {
                if (p.kind != d::PART_PLOT || !shown.below(p)) {
                    continue;
                }
                ++below;
                for (const PlanShape& sh : shapes) {
                    if (sh.plan == r.id && sh.seq == p.seq && sh.part_kind == d::PART_PLOT) {
                        filled += sh.kind == PlanShape::Kind::fill ? 1U : 0U;
                        strong += sh.kind == PlanShape::Kind::fill &&
                                          sh.alpha > static_cast<float>(wi::PLAN_BELOW_FILL16) / 16.0F + 0.001F
                                      ? 1U
                                      : 0U;
                        outlined += sh.kind == PlanShape::Kind::line ? 1U : 0U;
                    }
                }
            }
        }
        if (below == 0) {
            godot::UtilityFunctions::print("U6 note: the world has no plot below ground");
        } else {
            // P6-08d (8.5): a light tint (one fill shape at PLAN_BELOW_FILL16 / 16 at most) under a dashed outline.
            expect(filled <= below && strong == 0 && outlined >= below,
                   "U6 the " + to_godot(std::to_string(below)) + " plots below ground draw only a light tint (" +
                       to_godot(std::to_string(filled)) + " fills, " + to_godot(std::to_string(strong)) +
                       " stronger than " + to_godot(std::to_string(wi::PLAN_BELOW_FILL16)) +
                       "/16) and a dashed outline (" + to_godot(std::to_string(outlined)) + " dashes)");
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

// A hover over a cell of a part (plot_cells) that holds `want`; the last text read.
bool part_hover_holds(ViewerScreen& screen, const wi::PlanRow& r, const wi::PlanPart& p, const std::string& want,
                      std::string& text) {
    for (const auto& [x, y] : plot_cells(r, p)) {
        text = hover(screen, x, y);
        if (text.find(want) != std::string::npos) {
            return true;
        }
    }
    return false;
}

// P6-08c 20 and P6-08b 8.5 [D]: U8 to U17.
void check_plans_p608c(ViewerScreen& screen, const ViewerCheckOptions& options, const CheckExpect& expect,
                       const wi::PlanIndex& own, const wi::PlanIndex& shown, const std::vector<PlanShape>& shapes) {
    namespace d = worldgen::derive;
    const auto note = [](const std::string& text) { godot::UtilityFunctions::print(to_godot(text)); };
    const auto witness = [&](bool found, bool required, const std::string& label) {
        if (!found) {
            expect(!required, to_godot(label + ": no witness in this world"));
            if (!required) {
                note(label + " note: the world has no witness");
            }
        }
        return found;
    };
    // U8: a veiled plan names its veil; PlanIndex::veil agrees; two veil rings are drawn.
    {
        const wi::PlanRow* veiled = nullptr;
        for (const wi::PlanRow& r : own.rows()) {
            if (r.veil > 0 && !own.parts(r.id).empty()) {
                veiled = &r;
                break;
            }
        }
        if (witness(veiled != nullptr, options.expect_veil, "U8 a veiled plan")) {
            std::string text;
            const std::string want = ", veiled " + std::to_string(veiled->veil) + " m";
            const bool named = hover_holds(screen, own, *veiled, want, text);
            std::size_t rings = 0;
            for (const PlanShape& sh : shapes) {
                rings += sh.plan == veiled->id && sh.veil ? 1U : 0U;
            }
            expect(named && shown.veil(veiled->id) == veiled->veil && rings == 2U,
                   "U8 plan p" + to_godot(std::to_string(veiled->id)) + " names '" + to_godot(want) + "' and draws " +
                       to_godot(std::to_string(rings)) + " veil rings: " + to_godot(text));
        }
    }
    // U9: a dwarf plan counts its lots below; a below lot row's hover; light tone and dashed outline only.
    {
        const wi::PlanRow* hold = nullptr;
        for (const wi::PlanRow& r : own.rows()) {
            if (own.lots_below(r.id) > 0 && own.race_key(r.kit) == "dwarf") {
                hold = &r;
                break;
            }
        }
        if (witness(hold != nullptr, options.expect_below_lots, "U9 a dwarf plan with lots below")) {
            std::string text, row_text;
            const std::string want = ", " + std::to_string(own.lots(hold->id)) + " lots (" +
                                     std::to_string(own.lots_below(hold->id)) + " below)";
            const bool named = hover_holds(screen, own, *hold, want, text);
            bool row_named = false;
            std::size_t strong = 0, dashes = 0;
            for (const wi::PlanPart& p : own.parts(hold->id)) {
                if (p.kind != d::PART_LOT_ROW || !own.below_lot(hold->id, p.seq)) {
                    continue;
                }
                row_named = part_hover_holds(screen, *hold, p, "; " + std::string(own.shop_row(hold->id, p.seq) ? "shops" : "lots") +
                                                                    " below: " + std::to_string(p.use), row_text);
                for (const PlanShape& sh : shapes) {
                    if (sh.plan == hold->id && sh.seq == p.seq) {
                        strong += sh.kind == PlanShape::Kind::fill &&
                                          sh.alpha > static_cast<float>(wi::PLAN_BELOW_FILL16) / 16.0F + 0.001F
                                      ? 1U
                                      : 0U;
                        dashes += sh.kind == PlanShape::Kind::line ? 1U : 0U;
                    }
                }
                break;
            }
            expect(named && row_named && strong == 0 && dashes > 1U,
                   "U9 plan p" + to_godot(std::to_string(hold->id)) + " names '" + to_godot(want) +
                       "', a below lot row names its lots below and draws a light tone (" +
                       to_godot(std::to_string(strong)) + " strong fills) and a dashed outline (" +
                       to_godot(std::to_string(dashes)) + " dashes): " + to_godot(text) + " | " + to_godot(row_text));
        }
    }
    // U10: a standing city names its seat, old seat or great building (great: the word of its ref).
    {
        const wi::PlanRow* city = nullptr;
        const wi::PlanPart* plot = nullptr;
        for (const wi::PlanRow& r : own.rows()) {
            if (r.decay != 0 || own.kind(r.id) < 4) {
                continue;
            }
            for (const wi::PlanPart& p : own.parts(r.id)) {
                if (p.kind == d::PART_PLOT &&
                    (p.use == d::PLOT_SEAT || p.use == d::PLOT_OLD_SEAT || p.use == d::PLOT_GREAT) &&
                    (plot == nullptr || (p.use == d::PLOT_GREAT && plot->use != d::PLOT_GREAT))) {
                    city = &r;
                    plot = &p;
                }
            }
        }
        if (witness(plot != nullptr, options.expect_great, "U10 a standing city with a seat, old seat or great building")) {
            const std::string word = plot->use == d::PLOT_GREAT ? std::string(wi::plan_great_word(static_cast<int>(plot->ref)))
                                                                : std::string(wi::plan_use_word(plot->kind, plot->use));
            std::string text;
            const bool named = !word.empty() && part_hover_holds(screen, *city, *plot, "; " + word, text);
            expect(named, "U10 plan p" + to_godot(std::to_string(city->id)) + " names its '" + to_godot(word) +
                              "': " + to_godot(text));
        }
    }
    // U11: a faerie plan names its trunks.
    {
        const wi::PlanRow* grove = nullptr;
        std::int64_t trunks = 0;
        for (const wi::PlanRow& r : own.rows()) {
            std::int64_t t = 0;
            for (const wi::PlanPart& p : own.parts(r.id)) {
                t += p.kind == d::PART_TRUNK ? static_cast<std::int64_t>(p.points.size()) : 0;
            }
            if (t > 0) {
                grove = &r;
                trunks = t;
                break;
            }
        }
        if (witness(grove != nullptr, false, "U11 a plan with trunk rings")) {
            std::string text;
            const std::string want = ", " + std::to_string(trunks) + " trunks";
            const bool named = hover_holds(screen, own, *grove, want, text);
            expect(named,
                   "U11 plan p" + to_godot(std::to_string(grove->id)) + " names '" + to_godot(want) + "': " + to_godot(text));
        }
    }
    // U12: a street drawn at decay 1 has strength 10/16 (8.5 (a), through the seam).
    {
        const wi::PlanRow* any = nullptr;
        const wi::PlanPart* street = nullptr;
        for (const wi::PlanRow& r : own.rows()) {
            for (const wi::PlanPart& p : own.parts(r.id)) {
                if (p.kind == d::PART_STREET && p.use != d::STREET_ARC && street == nullptr) {
                    any = &r;
                    street = &p;
                }
            }
            if (street != nullptr && r.decay == 1) {
                break;
            }
        }
        if (witness(street != nullptr, options.expect_plans, "U12 a street")) {
            const std::vector<PlanShape> sh = plan_part_shapes(own, *any, *street, 1);
            const bool ok = !sh.empty() && std::all_of(sh.begin(), sh.end(), [](const PlanShape& x) {
                return std::abs(x.alpha - 10.0F / 16.0F) < 0.001F;
            });
            expect(ok, "U12 a street of plan p" + to_godot(std::to_string(any->id)) + " drawn at decay 1 has strength 10/16 (" +
                           to_godot(std::to_string(sh.size())) + " shapes)");
        }
    }
    // U13: every ruin has one ruin mark at C in the colour of its ending.
    {
        std::size_t ruins = 0, good = 0;
        std::string bad;
        for (const wi::PlanRow& r : shown.rows()) {
            if (r.decay < 1 || shown.parts(r.id).empty()) {
                continue;
            }
            ++ruins;
            std::size_t marks = 0;
            bool placed = false;
            const wi::Rgb want = wi::plan_ruin_colour(r.ruin);
            const float cx = static_cast<float>(r.anchor_x) + 0.5F + static_cast<float>(r.cx) / 16.0F;
            const float cy = static_cast<float>(r.anchor_y) + 0.5F + static_cast<float>(r.cy) / 16.0F;
            for (const PlanShape& sh : shapes) {
                if (sh.plan == r.id && sh.kind == PlanShape::Kind::mark) {
                    ++marks;
                    placed = !sh.x.empty() && std::abs(sh.x[0] - cx) < 0.001F && std::abs(sh.y[0] - cy) < 0.001F &&
                             sh.colour == want;
                }
            }
            if (marks == 1U && placed) {
                ++good;
            } else if (bad.empty()) {
                bad = " (first miss p" + std::to_string(r.id) + ", " + std::to_string(marks) + " marks)";
            }
        }
        if (witness(ruins > 0, false, "U13 a ruin plan")) {
            expect(good == ruins, "U13 " + to_godot(std::to_string(good)) + " of " + to_godot(std::to_string(ruins)) +
                                      " ruins have one ruin mark at C in their ending's colour" + to_godot(bad));
        }
    }
    // U14: tunnels and galleries are 2 screen pixels wide at zoom 12 and 48.
    {
        std::size_t tunnels = 0, two = 0;
        for (const PlanShape& sh : shapes) {
            if (sh.part_kind != d::PART_TUNNEL || sh.kind != PlanShape::Kind::line) {
                continue;
            }
            ++tunnels;
            two += std::abs(plan_line_px(sh, 12.0) - 2.0F) < 0.001F && std::abs(plan_line_px(sh, 48.0) - 2.0F) < 0.001F ? 1U : 0U;
        }
        if (witness(tunnels > 0, false, "U14 a tunnel")) {
            expect(two == tunnels, "U14 " + to_godot(std::to_string(two)) + " of " + to_godot(std::to_string(tunnels)) +
                                       " tunnel shapes are 2 screen pixels wide at zoom 12 and 48");
        }
    }
    // U15: a standing town without a seat or old seat names its governing house;
    // a standing town names its guild halls and shops; a shop row names "; shops:".
    {
        const wi::PlanRow* town = nullptr;
        const wi::PlanPart* gov = nullptr;
        for (const wi::PlanRow& r : own.rows()) {
            if (r.decay != 0 || own.kind(r.id) != 3) {
                continue;
            }
            bool seat = false;
            const wi::PlanPart* g = nullptr;
            for (const wi::PlanPart& p : own.parts(r.id)) {
                seat = seat || (p.kind == d::PART_PLOT && (p.use == d::PLOT_SEAT || p.use == d::PLOT_OLD_SEAT));
                g = p.kind == d::PART_PLOT && p.use == d::PLOT_GOV ? &p : g;
            }
            if (!seat && g != nullptr && own.guild_halls(r.id) > 0 && own.shops(r.id) > 0) {
                town = &r;
                gov = g;
                break;
            }
        }
        if (witness(town != nullptr, options.expect_governed, "U15 a governed town with guild halls and shops")) {
            const std::string word(wi::plan_gov_word(static_cast<int>(gov->ref)));
            std::string text, plan_text_read, shop_text;
            const bool gov_named = !word.empty() && part_hover_holds(screen, *town, *gov, "; " + word, text);
            const std::int64_t g = own.guild_halls(town->id), n = own.shops(town->id);
            const std::string halls = ", " + std::to_string(g) + (g == 1 ? " guild hall" : " guild halls");
            const std::string shops = ", " + std::to_string(n) + " shops";
            const bool counted = hover_holds(screen, own, *town, halls, plan_text_read) &&
                                 plan_text_read.find(shops) != std::string::npos && shown.guild_halls(town->id) == g &&
                                 shown.shops(town->id) == n;
            bool shop_named = false;
            for (const wi::PlanPart& p : own.parts(town->id)) {
                if (p.kind == d::PART_LOT_ROW && own.shop_row(town->id, p.seq)) {
                    shop_named = part_hover_holds(screen, *town, p, "; shops", shop_text);
                    if (shop_named) {
                        break;
                    }
                }
            }
            expect(gov_named && counted && shop_named,
                   "U15 town p" + to_godot(std::to_string(town->id)) + " names its '" + to_godot(word) + "', '" +
                       to_godot(halls) + "' and '" + to_godot(shops) + "', and a shop row '; shops:': " + to_godot(text) +
                       " | " + to_godot(plan_text_read) + " | " + to_godot(shop_text));
        }
    }
    // U16: hill and mountain dwarf plans name their form, agreeing with PlanIndex::form.
    for (const std::int64_t form : {std::int64_t{1}, std::int64_t{2}}) {
        const wi::PlanRow* hold = nullptr;
        for (const wi::PlanRow& r : own.rows()) {
            if (r.form == form && !own.parts(r.id).empty()) {
                hold = &r;
                break;
            }
        }
        const std::string label = "U16 a " + std::string(wi::plan_form_word(static_cast<int>(form))) + " dwarf plan";
        if (witness(hold != nullptr, options.expect_dwarf_forms, label)) {
            std::string text;
            const std::string want =
                ", " + std::string(wi::plan_form_word(static_cast<int>(form))) + " " + std::string(own.race_key(hold->kit)) + " ";
            const bool named = hover_holds(screen, own, *hold, want, text);
            expect(named && shown.form(hold->id) == form,
                   to_godot(label) + " p" + to_godot(std::to_string(hold->id)) + " names '" + to_godot(want) + "': " +
                       to_godot(text));
            // P6-08c r5: the hold's footprint is edged in its form's colour.
            const wi::Rgb want_edge = wi::plan_hold_colour(form);
            const bool edged = std::any_of(shapes.begin(), shapes.end(), [&](const PlanShape& sh) {
                return sh.plan == hold->id && sh.part_kind == d::PART_FOOTPRINT && sh.kind == PlanShape::Kind::line &&
                       sh.colour.r == want_edge.r && sh.colour.g == want_edge.g && sh.colour.b == want_edge.b;
            });
            expect(edged, to_godot(label) + " p" + to_godot(std::to_string(hold->id)) + " has its form's footprint edge");
        }
    }
    // U17 (P6-08c r5): a moved plan (sliver 1 to 4) with a link: the
    // settlement's marker cell (the anchor) names the plan with ", moved <d>
    // m" and "; link"; the link is drawn as a track leading in (a core in
    // PLAN_LINK_CORE at PLAN_LINK_WIDTH_M, the road's, with PLAN_LINK_DASH dashes); the plan's box
    // frames the anchor. A steep plan (sliver 2), when there is one, draws its
    // three contour rings.
    {
        const wi::PlanRow* moved = nullptr;
        const wi::PlanPart* lk = nullptr;
        for (const wi::PlanRow& r : own.rows()) {
            if (r.sliver >= d::SLIVER_MOVED && r.sliver <= d::SLIVER_FORCED && own.link_of(r.id) != nullptr) {
                moved = &r;
                lk = own.link_of(r.id);
                break;
            }
        }
        if (witness(moved != nullptr, options.expect_link, "U17 a moved plan with a link")) {
            const std::string id = std::to_string(moved->id);
            const std::string want = ", moved " + std::to_string(own.moved_m(moved->id)) + " m";
            const std::string text = hover(screen, moved->anchor_x, moved->anchor_y);
            const bool named = text.find(want) != std::string::npos && text.find("; link") != std::string::npos &&
                               shown.sliver(moved->id) == moved->sliver && shown.link_of(moved->id) != nullptr;
            const auto drawn = [&](wi::Rgb c, float w) {
                return std::any_of(shapes.begin(), shapes.end(), [&](const PlanShape& sh) {
                    return sh.plan == moved->id && sh.seq == lk->seq && sh.part_kind == d::PART_STREET &&
                           sh.kind == PlanShape::Kind::line && sh.colour.r == c.r && sh.colour.g == c.g &&
                           sh.colour.b == c.b && std::abs(sh.width_m - w) < 0.01F;
                });
            };
            const auto lw = static_cast<float>(wi::PLAN_LINK_WIDTH_M);
            // A ruin draws the link dotted (several core runs) and without dashes.
            const auto core_runs = std::count_if(shapes.begin(), shapes.end(), [&](const PlanShape& sh) {
                return sh.plan == moved->id && sh.seq == lk->seq && sh.part_kind == d::PART_STREET &&
                       sh.colour.r == wi::PLAN_LINK_CORE.r && sh.colour.g == wi::PLAN_LINK_CORE.g &&
                       sh.colour.b == wi::PLAN_LINK_CORE.b && std::abs(sh.width_m - lw) < 0.01F;
            });
            const bool cased = drawn(wi::PLAN_LINK_CORE, lw) &&
                               (drawn(wi::PLAN_LINK_DASH, static_cast<float>(wi::PLAN_LINK_DASH_M)) || core_runs >= 2);
            const wi::PlanBox box = wi::plan_box(*moved, own);
            const std::int64_t ax = 16 * std::int64_t{moved->anchor_x} + 8, ay = 16 * std::int64_t{moved->anchor_y} + 8;
            const bool framed = box.x0 <= ax - 48 && box.y0 <= ay - 48 && box.x0 + box.side >= ax + 48 &&
                                box.y0 + box.side >= ay + 48;
            expect(named && cased && framed,
                   "U17 moved plan p" + to_godot(id) + " (sliver " + to_godot(std::to_string(moved->sliver)) +
                       "): hover names '" + to_godot(want) + "' and '; link' (" + (named ? "yes" : "no") +
                       "), link drawn as a road, dashed or dotted (" + (cased ? "yes" : "no") + "), box frames the anchor (" +
                       (framed ? "yes" : "no") + "): " + to_godot(text));
        }
        const wi::PlanRow* steep = nullptr;
        for (const wi::PlanRow& r : own.rows()) {
            if (r.sliver == d::SLIVER_STEEP && !own.parts(r.id).empty()) {
                steep = &r;
                break;
            }
        }
        if (witness(steep != nullptr, false, "U17 a steep plan")) {
            const auto rings = std::count_if(shapes.begin(), shapes.end(), [&](const PlanShape& sh) {
                return sh.plan == steep->id && sh.part_kind == d::PART_FOOTPRINT && sh.kind == PlanShape::Kind::line &&
                       sh.colour.r == wi::PLAN_STEEP.r && sh.colour.g == wi::PLAN_STEEP.g && sh.colour.b == wi::PLAN_STEEP.b;
            });
            expect(rings >= 3, "U17 steep plan p" + to_godot(std::to_string(steep->id)) + " draws its contour rings (" +
                                   to_godot(std::to_string(rings)) + " dashes)");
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
    check_plans_p608c(screen, options, expect, own, *shown, shapes ? *shapes : none);
    screen.hover_cell(-1, -1);
}

}  // namespace unmapped
