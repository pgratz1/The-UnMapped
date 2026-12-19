#include "viewer/viewer_check_rock.hpp"

#include <cstddef>
#include <cstdint>
#include <exception>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/input_event_mouse_motion.hpp>
#include <godot_cpp/variant/char_string.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>

#include "viewer/layer_map_view.hpp"
#include "viewer/viewer_model.hpp"
#include "viewer/viewer_screen.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/derive/rock.hpp"
#include "worldgen/inspect/layer_catalogue.hpp"
#include "worldgen/inspect/rock_index.hpp"

namespace unmapped {

namespace {

godot::String to_godot(const std::string& text) {
    return godot::String::utf8(text.c_str());
}

std::string to_utf8(const godot::String& text) {
    const godot::CharString c = text.utf8();
    return std::string(c.get_data(), static_cast<std::size_t>(c.length()));
}

struct OwnRock {
    std::optional<worldgen::db::WorldReader> reader;
    std::optional<worldgen::inspect::RockIndex> rock;
    std::optional<worldgen::db::LayerGrid> elevation, water, river, flow_dir;
    std::string problem;
};

std::optional<worldgen::db::LayerGrid> own_layer(const worldgen::db::WorldReader& r, const char* name) {
    auto l = r.read_layer(name);
    if (!l.ok()) {
        return std::nullopt;
    }
    return std::move(l.value().grid);
}

OwnRock open_own(const godot::String& path) {
    OwnRock w;
    try {
        auto reader = worldgen::db::WorldReader::open(to_utf8(path));
        if (!reader.ok()) {
            w.problem = reader.error().message;
            return w;
        }
        w.reader.emplace(std::move(reader).value());
        auto rock = worldgen::inspect::RockIndex::load(*w.reader);
        if (!rock.ok()) {
            w.problem = rock.error().message;
            return w;
        }
        w.rock.emplace(std::move(rock).value());
        w.elevation = own_layer(*w.reader, "elevation");
        w.water = own_layer(*w.reader, "water");
        w.river = own_layer(*w.reader, "river");
        w.flow_dir = own_layer(*w.reader, "flow_dir");
    } catch (const std::exception& e) {
        w.problem = e.what();
    }
    return w;
}

// The view index of a composite by name; -1 when it is not listed.
int64_t view_named(const godot::Ref<ViewerModel>& model, const char* name) {
    for (int64_t i = model->get_layer_count(); i < model->get_view_count(); ++i) {
        if (godot::String(model->get_view_info(i)["name"]) == name) {
            return i;
        }
    }
    return -1;
}

bool legend_has(const godot::Array& legend, const std::string& label) {
    for (int64_t r = 0; r < legend.size(); ++r) {
        if (to_utf8(godot::String(godot::Dictionary(legend[r])["label"])) == label) {
            return true;
        }
    }
    return false;
}

}  // namespace

void check_rock(ViewerScreen& screen, const ViewerCheckOptions& options, const CheckExpect& expect) {
    namespace wi = worldgen::inspect;
    godot::Ref<ViewerModel> model = screen.get_model();
    const OwnRock w = open_own(model->get_world_path());
    if (!w.problem.empty() || !w.rock) {
        expect(false, "RC0 the check reads the rock districts: " + to_godot(w.problem));
        return;
    }
    const wi::RockIndex& rock = *w.rock;
    if (!rock.has_rock()) {
        expect(!options.expect_rock, "RC0 the world has rock districts (--expect-rock)");
        return;
    }
    expect(model->rock_index() != nullptr, "RC0 the viewer reads the rock districts");
    // RC0: the layer under Terrain.
    bool layer_listed = false;
    for (int64_t i = 0; i < model->get_layer_count(); ++i) {
        const godot::Dictionary info = model->get_view_info(i);
        if (godot::String(info["name"]) == "rock_district") {
            layer_listed = godot::String(info["group"]) == "Terrain";
        }
    }
    expect(layer_listed, "RC0 the layer rock_district is listed under Terrain");
    if (!w.elevation || !w.water) {
        expect(false, "RC0 the check reads the layers elevation and water");
        return;
    }
    const wi::Composite composites[2] = {wi::Composite::rock, wi::Composite::rock_type};
    for (const wi::Composite c : composites) {
        const std::string name(wi::composite_name(c));
        const int64_t view = view_named(model, name.c_str());
        if (view < 0) {
            expect(false, "RC0 the composite " + to_godot(name) + " is listed");
            continue;
        }
        screen.choose_view(view);
        const godot::Ref<godot::Image> shown = screen.map_view()->get_image();
        const std::vector<std::uint8_t> want =
            wi::render_rock_composite(*w.elevation, &*w.water, w.river ? &*w.river : nullptr,
                                      w.flow_dir ? &*w.flow_dir : nullptr, rock, c, 1U);
        bool same = shown.is_valid() && shown->get_format() == godot::Image::FORMAT_RGB8;
        std::string first;
        if (same) {
            const godot::PackedByteArray got = shown->get_data();
            same = static_cast<std::size_t>(got.size()) == want.size();
            for (std::size_t k = 0; same && k < want.size(); ++k) {
                if (got[static_cast<int64_t>(k)] != want[k]) {
                    same = false;
                    first = ", first difference at byte " + std::to_string(k);
                }
            }
        }
        expect(same, "RC0 composite " + to_godot(name) + " equals render_rock_composite pixel for pixel" +
                         to_godot(first));
        const godot::Array legend = model->get_legend();
        bool rows = legend_has(legend, "district border");
        if (c == wi::Composite::rock) {
            for (int k = 0; k < worldgen::derive::ROCK_CHARACTER_COUNT; ++k) {
                rows = rows && legend_has(legend, std::string(wi::rock_character_word(k)));
            }
        } else {
            for (int k = 0; k < worldgen::derive::ROCK_TYPE_COUNT; ++k) {
                rows = rows && legend_has(legend, std::string(wi::rock_type_word(k)));
            }
        }
        expect(rows, "RC0 composite " + to_godot(name) + ": the legend has a row per code and the district border");
    }
    // RC1: the first rock cell in index order.
    const std::vector<std::int16_t>* e = w.elevation->get_if<std::int16_t>();
    const std::vector<std::uint8_t>* water = w.water->get_if<std::uint8_t>();
    if (e == nullptr || water == nullptr) {
        expect(false, "RC1 the layers elevation and water have their types");
        return;
    }
    const std::int64_t n = rock.map_size();
    const std::vector<std::uint8_t> mask = worldgen::derive::rock_cells_mask(*e, *water, n, rock.tuning());
    // The first rock cell in index order with no marker over it, hovered by
    // a mouse motion at the cell's centre (as the marker checks do, so that
    // the map view's hovered marker is current).
    LayerMapView* view = screen.map_view();
    view->fit_to_view();  // an earlier check may have left the map zoomed in
    const godot::Rect2 shown_rect = view->get_shown_rect();
    const double zoom = view->get_zoom();
    const godot::Vector2 size = view->get_size();
    std::int32_t x = -1, y = -1;
    std::string text;
    int tried = 0;
    for (std::size_t k = 0; k < mask.size() && tried < 4000; ++k) {
        if (mask[k] == 0U) {
            continue;
        }
        const auto cx = static_cast<std::int32_t>(static_cast<std::int64_t>(k) % n);
        const auto cy = static_cast<std::int32_t>(static_cast<std::int64_t>(k) / n);
        const double px = static_cast<double>(shown_rect.position.x) + (static_cast<double>(cx) + 0.5) * zoom;
        const double py = static_cast<double>(shown_rect.position.y) + (static_cast<double>(cy) + 0.5) * zoom;
        if (px < 0.0 || py < 0.0 || px >= static_cast<double>(size.x) || py >= static_cast<double>(size.y)) {
            continue;
        }
        ++tried;
        godot::Ref<godot::InputEventMouseMotion> motion;
        motion.instantiate();
        motion->set_position(godot::Vector2(static_cast<float>(px), static_cast<float>(py)));
        motion->set_global_position(motion->get_position());
        view->_gui_input(motion);
        if (view->get_hovered_marker() < 0) {
            x = cx;
            y = cy;
            text = to_utf8(screen.cell_label()->get_text());
            break;
        }
    }
    if (x < 0) {
        expect(false, "RC1 the world has a rock cell with no marker over it");
        return;
    }
    const wi::RockDistrict* d = rock.at_cell(x, y);
    if (d == nullptr) {
        expect(false, "RC1 the rock cell has a district");
        return;
    }
    // P6-08 22: the plan part follows the rock part.
    const std::string tail = "; rock: " + wi::rock_district_text(*d) + to_utf8(model->describe_plans(x, y));
    const bool ends = text.size() >= tail.size() && text.compare(text.size() - tail.size(), tail.size(), tail) == 0;
    const bool words = text.find(std::string(wi::rock_character_word(d->character))) != std::string::npos &&
                       text.find(std::string(wi::rock_type_word(d->rock_type))) != std::string::npos;
    expect(ends && words, "RC1 the hover of rock cell (" + to_godot(std::to_string(x)) + ", " +
                              to_godot(std::to_string(y)) + ") ends with '" + to_godot(tail) + "': " +
                              to_godot(text));
    screen.hover_cell(-1, -1);
}

}  // namespace unmapped
