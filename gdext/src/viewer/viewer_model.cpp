#include "viewer/viewer_model.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <new>
#include <span>
#include <optional>
#include <string>
#include <string_view>

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/core/property_info.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <godot_cpp/variant/char_string.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>

#include "worldgen/history/digest.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/inspect/layer_catalogue.hpp"
#include "worldgen/inspect/render.hpp"
#include "worldgen/derive/plans.hpp"
#include "worldgen/inspect/plan_index.hpp"
#include "worldgen/inspect/rock_index.hpp"

namespace unmapped {

namespace {

godot::String to_godot(std::string_view text) {
    return godot::String::utf8(text.data(), static_cast<int64_t>(text.size()));
}

std::string to_utf8(const godot::String& text) {
    const godot::CharString utf8 = text.utf8();
    return {utf8.get_data(), static_cast<std::size_t>(utf8.length())};
}

// Each row: label, colours and tooltip (empty unless tooltips is given and
// has one for the label).
godot::Array legend_array(const std::vector<worldgen::inspect::LegendEntry>& entries,
                          std::string_view (*tooltips)(std::string_view) noexcept = nullptr) {
    godot::Array out;
    for (const auto& entry : entries) {
        godot::Dictionary row;
        row["label"] = to_godot(entry.label);
        row["tooltip"] = to_godot(tooltips == nullptr ? std::string_view{} : tooltips(entry.label));
        godot::PackedInt32Array colours;
        for (const std::uint32_t c : entry.colours) {
            colours.push_back(static_cast<int32_t>(c));
        }
        row["colours"] = colours;
        out.push_back(row);
    }
    return out;
}

int64_t now_usec() {
    return static_cast<int64_t>(godot::Time::get_singleton()->get_ticks_usec());
}

int64_t now_nsec() {
    return static_cast<int64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch())
            .count());
}

}  // namespace

ViewerModel::ViewerModel() {
    world_.instantiate();
}

void ViewerModel::reset_views() {
    matter_expanded_.clear();  // P6-09b 18
    composites_.clear();
    layers_.clear();
    images_.clear();
    smooth_.clear();
    rivers_.clear();
    rivers_built_ = false;
    legend_.clear();
    selected_ = -1;
    history_.reset();
    rock_.reset();
    plans_.reset();
    plan_shapes_.reset();
    timings_ = {};
    marker_timings_ = {};
    marker_order_.clear();
    markers_array_ = godot::Array();
    browser_.reset();
    browser_timings_ = {};
    playback_.reset();  // P4-06 4.4: a world closed or opened stops playback
    playback_timings_ = {};
    mask_.clear();
    mask_width_ = 0;
    mask_height_ = 0;
    ++mask_version_;
}

bool ViewerModel::open_world(const godot::String& path) {
    const bool had_world = has_world();
    reset_views();
    if (had_world) {
        world_->close();
        emit_signal("world_closed");
    }
    if (!world_->open(path)) {
        error_code_ = world_->get_error_code();
        error_message_ = world_->get_error_message();
        emit_signal("world_open_failed", path, error_code_, error_message_);
        return false;
    }
    error_code_ = godot::String();
    error_message_ = godot::String();
    // The history, read once (P4-03 3.1); the territory view first among
    // the composites when it loaded and the composite regions is available.
    if (const worldgen::db::WorldReader* reader = world_->reader()) {
        // P6-07a 14.3: the rock districts, through the one reader of them;
        // a failure leaves the rock composites unshowable and the rest working.
        worldgen::db::Result<worldgen::inspect::RockIndex> rock = worldgen::inspect::RockIndex::load(*reader);
        if (rock.ok()) {
            if (rock.value().has_rock()) {
                rock_.emplace(std::move(rock).value());
            }
        } else {
            godot::UtilityFunctions::push_warning(godot::String("rock districts not read: ") +
                                                  godot::String::utf8(rock.error().message.c_str()));
        }
        history_.load(*reader);
        // P6-08 22: the plans, through the one reader of them (it needs the
        // history); a failure leaves the plans undrawn and the rest working.
        if (history_.loaded()) {
            worldgen::db::Result<worldgen::inspect::PlanIndex> plans =
                worldgen::inspect::PlanIndex::load(*reader, &history_.history());
            if (plans.ok()) {
                if (plans.value().has_plans() && !plans.value().rows().empty()) {
                    plans_.emplace(std::move(plans).value());
                    // P6-08b L-B12: the shapes, with the river bands, once the layers are listed (below).
                }
            } else {
                godot::UtilityFunctions::push_warning(godot::String("settlement plans not read: ") +
                                                      godot::String::utf8(plans.error().message.c_str()));
            }
        }
        rebuild_marker_order();  // P4-04 8.1: the markers of E, computed by load
        // P4-05 5.1: the browser, once history and markers are loaded; its
        // failure leaves both working.
        if (history_.markers_available()) {
            browser_.load(history_.history());
            if (browser_.available()) {
                bool regions_changed = false;
                browser_.refresh_list(history_.history(), history_.year());
                browser_.refresh_highlight(history_, regions_changed);
            }
        }
    }
    const std::vector<worldgen::inspect::Composite> available = world_->composites();
    if (history_.loaded() &&
        std::find(available.begin(), available.end(), worldgen::inspect::Composite::regions) != available.end()) {
        composites_.push_back(std::nullopt);
    }
    for (const auto composite : available) {
        composites_.emplace_back(composite);
    }
    layers_.resize(static_cast<std::size_t>(get_layer_count()));
    images_.resize(static_cast<std::size_t>(get_view_count()));
    smooth_.resize(static_cast<std::size_t>(get_view_count()));
    if (plans_) {
        const worldgen::db::WorldReader* reader = world_->reader();
        // P6-08b L-B12: the plan's own river band from the ground of spec 6.
        std::optional<worldgen::derive::PlanGround> ground;
        const worldgen::db::LayerGrid* e = layer_grid("elevation");
        const worldgen::db::LayerGrid* w = layer_grid("water");
        const worldgen::db::LayerGrid* rv = layer_grid("river");
        const worldgen::db::LayerGrid* f = layer_grid("flow_dir");
        const auto* ec = e != nullptr ? e->get_if<std::int16_t>() : nullptr;
        const auto* wc = w != nullptr ? w->get_if<std::uint8_t>() : nullptr;
        const auto* rc = rv != nullptr ? rv->get_if<std::uint8_t>() : nullptr;
        const auto* fc = f != nullptr ? f->get_if<std::uint8_t>() : nullptr;
        const worldgen::derive::PlansMeta meta = worldgen::derive::plans_tuning_from_meta(
            [reader](const std::string& key) { return reader->meta(key); });
        if (ec != nullptr && wc != nullptr && rc != nullptr && fc != nullptr && !meta.bad_key) {
            ground.emplace();
            ground->n = static_cast<std::int64_t>(e->width);
            ground->elevation = *ec;
            ground->water = *wc;
            ground->river = *rc;
            ground->flow_dir = *fc;
            ground->river_hw = meta.tuning.river_hw;
        }
        plan_shapes_ = build_plan_shapes(*plans_, ground ? &*ground : nullptr);
    }
    emit_signal("world_opened", path);
    if (get_view_count() > 0) {
        select_view(0);
    }
    return true;
}

void ViewerModel::close_world() {
    if (!has_world()) {
        return;
    }
    world_->close();
    reset_views();
    emit_signal("world_closed");
}

bool ViewerModel::has_world() const {
    return world_->is_open();
}

godot::String ViewerModel::get_world_path() const {
    return world_->get_path();
}

godot::String ViewerModel::get_error_code() const {
    return error_code_;
}

godot::String ViewerModel::get_error_message() const {
    return error_message_;
}

godot::Array ViewerModel::get_meta_entries() const {
    return world_->get_meta_entries();
}

int64_t ViewerModel::get_layer_count() const {
    return world_->get_layer_count();
}

int64_t ViewerModel::get_composite_count() const {
    return static_cast<int64_t>(composites_.size());
}

int64_t ViewerModel::get_view_count() const {
    return get_layer_count() + get_composite_count();
}

godot::Dictionary ViewerModel::get_view_info(int64_t index) const {
    if (index < 0 || index >= get_view_count()) {
        return {};
    }
    if (index < get_layer_count()) {
        godot::Dictionary info = world_->get_layer_info(index);
        info["kind"] = "layer";
        const std::string name = to_utf8(info["name"]);
        info["group"] = to_godot(worldgen::inspect::layer_group_title(worldgen::inspect::layer_group(name)));
        info["unit"] = to_godot(worldgen::inspect::layer_unit(name));
        const godot::Ref<WorldLayer> layer = get_layer(index);
        info["palette"] = layer.is_valid() ? layer->get_palette() : godot::String();
        return info;
    }
    const auto composite = composite_of(index);
    godot::Dictionary info;
    info["kind"] = "composite";
    info["group"] = to_godot(worldgen::inspect::layer_group_title(worldgen::inspect::LayerGroup::composites));
    info["unit"] = "";
    info["name"] = composite ? to_godot(worldgen::inspect::composite_name(*composite)) : godot::String("territory");
    const godot::Dictionary elevation = world_->get_layer_info(world_->find_layer("elevation"));
    info["width"] = elevation.get("width", 0);
    info["height"] = elevation.get("height", 0);
    info["element_type"] = "composite";
    info["palette"] = "composite";
    info["codec"] = "";
    info["encoded_size"] = 0;
    return info;
}

bool ViewerModel::decode_layer(int64_t layer_index) {
    const auto i = static_cast<std::size_t>(layer_index);
    if (layers_[i].is_valid()) {
        return true;
    }
    const godot::String name = world_->get_layer_info(layer_index)["name"];
    godot::Ref<WorldLayer> layer = world_->read_layer(name);
    if (layer.is_null()) {
        error_code_ = world_->get_error_code();
        error_message_ = world_->get_error_message();
        return false;
    }
    layers_[i] = layer;
    return true;
}

bool ViewerModel::build_image(int64_t view_index) {
    const auto v = static_cast<std::size_t>(view_index);
    if (images_[v].is_valid()) {
        return true;
    }
    if (view_index < get_layer_count()) {
        if (!decode_layer(view_index)) {
            return false;
        }
        godot::Ref<godot::Image> image = layers_[v]->to_image();
        if (image.is_null()) {
            error_code_ = "not_displayable";
            error_message_ = "Layer " + layers_[v]->get_layer_name() + " cannot be shown as an image";
            return false;
        }
        images_[v] = image;
        return true;
    }

    if (!composite_of(view_index)) {
        return build_territory_image(view_index);
    }
    // A composite: decode the layers it is built from (kept for reuse).
    const auto composite = *composite_of(view_index);
    const godot::String name = to_godot(worldgen::inspect::composite_name(composite));
    CompositeLayers parts;
    bool failed = false;
    const auto grid = [&](std::string_view layer_name) -> const worldgen::db::LayerGrid* {
        const int64_t index = world_->find_layer(layer_name);
        if (index < 0 || failed) {
            return nullptr;
        }
        if (!decode_layer(index)) {
            failed = true;
            return nullptr;
        }
        return &layers_[static_cast<std::size_t>(index)]->layer().grid;
    };
    parts.elevation = grid("elevation");
    if (composite == worldgen::inspect::Composite::biomes || composite == worldgen::inspect::Composite::regions) {
        parts.biome = grid("biome");
    }
    if (composite == worldgen::inspect::Composite::regions) {
        parts.region = grid("region");
    }
    parts.water = grid("water");
    parts.river = grid("river");
    parts.flow_dir = grid("flow_dir");
    parts.rock = rock_ ? &*rock_ : nullptr;  // P6-07a 14.3
    const bool rock_view =
        composite == worldgen::inspect::Composite::rock || composite == worldgen::inspect::Composite::rock_type;
    if (failed) {
        return false;  // error_* set by decode_layer
    }
    godot::String problem;
    godot::Ref<godot::Image> image = composite_image(composite, parts, world_->biome_colours(), problem);
    if (image.is_null()) {
        error_code_ = "not_displayable";
        error_message_ = "Composite " + name + " cannot be shown" + (problem.is_empty() ? "" : ": " + problem);
        return false;
    }
    images_[v] = image;
    if (rock_view) {
        return true;  // P6-07a 14.3: drawn by cell at every zoom (no smooth map)
    }
    // P6-05b: the smooth map, without rivers and borders (none if it fails).
    try {
        auto smooth = std::make_shared<SmoothMap>();
        smooth->width = parts.elevation->width;
        smooth->height = parts.elevation->height;
        smooth->mode = composite == worldgen::inspect::Composite::regions ? SmoothMap::Mode::regions
                                                                           : SmoothMap::Mode::plain;
        smooth->rgb = composite == worldgen::inspect::Composite::map
                          ? worldgen::inspect::render_composite_map_bare(*parts.elevation, parts.water, 1U)
                          : worldgen::inspect::render_composite_biomes_bare(*parts.elevation, *parts.biome,
                                                                            world_->biome_colours(), parts.water, 1U);
        smooth_classes(*smooth, *parts.elevation, parts.water,
                       composite == worldgen::inspect::Composite::regions ? parts.region : nullptr);
        if (smooth->valid()) {
            smooth_[v] = std::move(smooth);
        }
        build_rivers(parts.water, parts.river, parts.flow_dir);
    } catch (const std::exception&) {
        smooth_[v].reset();
    }
    return true;
}

void ViewerModel::build_rivers(const worldgen::db::LayerGrid* water, const worldgen::db::LayerGrid* river,
                               const worldgen::db::LayerGrid* flow_dir) {
    if (rivers_built_ || water == nullptr || river == nullptr || flow_dir == nullptr) {
        return;
    }
    rivers_built_ = true;
    rivers_ = river_strokes(*water, *river, *flow_dir);
}

std::shared_ptr<const SmoothMap> ViewerModel::smooth_map(int64_t view) const {
    if (view < 0 || static_cast<std::size_t>(view) >= smooth_.size()) {
        return nullptr;
    }
    return smooth_[static_cast<std::size_t>(view)];
}

const std::vector<RiverStroke>& ViewerModel::river_strokes_of(int64_t view) const {
    static const std::vector<RiverStroke> none;
    return smooth_map(view) != nullptr ? rivers_ : none;
}

bool ViewerModel::select_view(int64_t index) {
    if (index < 0 || index >= get_view_count()) {
        return false;
    }
    if (!build_image(index)) {
        emit_signal("view_failed", index, error_code_, error_message_);
        return false;
    }
    if (index == get_territory_view()) {
        redraw_territory();  // P4-03 5.3: drawn at the current Y if the holders differ
    }
    error_code_ = godot::String();
    error_message_ = godot::String();
    selected_ = index;
    if (index < get_layer_count()) {
        const godot::Ref<WorldLayer> layer = get_layer(index);
        legend_ = legend_array(worldgen::inspect::layer_legend(layer->layer().name, layer->palette(),
                                                               layer->layer().grid, world_->biome_records()));
    } else if (const auto composite = composite_of(index)) {
        legend_ = legend_array(worldgen::inspect::composite_legend(*composite, world_->biome_records()));
    } else {
        legend_ = legend_array(history_.legend(world_->biome_records()), &HistoryState::legend_tooltip);
    }
    emit_signal("view_selected", index);
    return true;
}

int64_t ViewerModel::get_selected_view() const {
    return selected_;
}

godot::Ref<WorldLayer> ViewerModel::get_layer(int64_t index) const {
    if (index < 0 || static_cast<std::size_t>(index) >= layers_.size()) {
        return {};
    }
    return layers_[static_cast<std::size_t>(index)];
}

godot::Ref<godot::Image> ViewerModel::get_view_image(int64_t index) const {
    if (index < 0 || static_cast<std::size_t>(index) >= images_.size()) {
        return {};
    }
    return images_[static_cast<std::size_t>(index)];
}

godot::String ViewerModel::get_cell_text(int64_t x, int64_t y) const {
    if (selected_ < 0) {
        return {};
    }
    if (selected_ < get_layer_count()) {
        const godot::Ref<WorldLayer> layer = get_layer(selected_);
        return layer.is_valid() ? layer->get_cell_text(x, y) : godot::String();
    }
    const godot::Ref<WorldLayer> elevation = get_layer(world_->find_layer("elevation"));
    if (elevation.is_null()) {
        return {};
    }
    const godot::String value = elevation->get_cell_text(x, y);
    return value.is_empty() ? value : "elevation " + value;
}

const worldgen::db::LayerGrid* ViewerModel::layer_grid(std::string_view name) {
    const int64_t index = world_->find_layer(name);
    if (index < 0 || !decode_layer(index)) {
        return nullptr;
    }
    return &layers_[static_cast<std::size_t>(index)]->layer().grid;
}

godot::String ViewerModel::describe_cell(int64_t x, int64_t y) {
    return describe_cell_with_routes(x, y, false);
}

godot::String ViewerModel::describe_cell_with_routes(int64_t x, int64_t y, bool whole) {
    if (selected_ < 0 || x < 0 || y < 0 || x >= (int64_t{1} << 32) || y >= (int64_t{1} << 32)) {
        return {};
    }
    const auto cx = static_cast<std::uint32_t>(x);
    const auto cy = static_cast<std::uint32_t>(y);
    const godot::String saved_code = error_code_;  // a failed lazy decode is not the view's error
    const godot::String saved_message = error_message_;

    const bool is_layer = selected_ < get_layer_count();
    // The layer whose value is shown: the view's own, or for a composite
    // the elevation.
    const std::string value_layer = is_layer ? get_layer(selected_)->layer().name : std::string("elevation");
    const worldgen::db::LayerGrid* value_grid = layer_grid(value_layer);
    if (value_grid == nullptr || cx >= value_grid->width || cy >= value_grid->height) {
        error_code_ = saved_code;
        error_message_ = saved_message;
        return {};
    }

    std::string text = "x " + std::to_string(cx) + ", y " + std::to_string(cy) + "   " + value_layer + " ";
    std::int64_t value = 0;
    if (worldgen::inspect::cell_value(*value_grid, cx, cy, value)) {
        // P1-07 4.3: water_depth is in 4 cm units in a lake and 10 cm at sea,
        // so its text takes the cell's water code (spec 8.2, context form).
        // Without a water layer the code is read from the elevation (a depth
        // on land is a lake's, 2; else the sea's, 3), so no water_depth text
        // is unitless (P1-07 audit A3).
        std::int64_t water = -1;
        std::int64_t elevation = 0;
        const bool depth = value_layer == "water_depth";
        const worldgen::db::LayerGrid* water_grid = depth ? layer_grid("water") : nullptr;
        if (water_grid != nullptr) {
            if (!worldgen::inspect::cell_value(*water_grid, cx, cy, water)) {
                water = -1;
            }
        } else if (const worldgen::db::LayerGrid* e_grid = depth ? layer_grid("elevation") : nullptr;
                   e_grid != nullptr && worldgen::inspect::cell_value(*e_grid, cx, cy, elevation)) {
            water = elevation > 0 ? 2 : 3;
        }
        if (water >= 0 && water <= 255) {
            text += worldgen::inspect::format_layer_value(value_layer, value, static_cast<std::uint8_t>(water));
        } else {
            text += worldgen::inspect::format_layer_value(value_layer, value);
        }
    } else {
        text += to_utf8(get_layer(world_->find_layer(value_layer))->get_cell_text(x, y));
    }

    std::int64_t biome = 0;
    const worldgen::db::LayerGrid* biome_grid = layer_grid("biome");
    if (biome_grid != nullptr && worldgen::inspect::cell_value(*biome_grid, cx, cy, biome)) {
        const worldgen::inspect::BiomeRecord* record = world_->find_biome(biome);
        text += "   |   biome " + (record != nullptr ? record->name : "code " + std::to_string(biome));
    }
    std::int64_t region = 0;
    const worldgen::db::LayerGrid* region_grid = layer_grid("region");
    if (region_grid != nullptr && worldgen::inspect::cell_value(*region_grid, cx, cy, region)) {
        if (region == 0) {
            text += "   |   no region (ocean)";
        } else {
            // P4-01 r3 16.5: the name in force at the year shown; the
            // geographic name (region.name) without history.
            const std::optional<std::string> named = history_.region_name(region);
            const std::string name = named ? *named : to_utf8(world_->get_region_name(region));
            text += "   |   region " + std::to_string(region) + (name.empty() ? std::string() : " " + name);
            text += history_.holding_text(region);  // P4-03 6.1; empty without history
        }
    }
    // P6-09a 15: a lair at the cell, held at the year shown or left by its monster.
    text += history_.lair_text(x, y);
    // P6-09b 18: a matter's place that no glyph stands for (a lair, a region's or a bare cell's place).
    text += history_.matter_cell_text(x, y);
    // P6-03 18: the road, trail, sea route or old road drawn at the cell.
    const std::string route = history_.route_text(x, y, whole);
    if (!route.empty()) {
        text += "   |   " + route;
    }
    // P6-05 16: the land marks covering the cell at the year shown.
    text += history_.land_mark_text(x, y);
    // P6-08a 19: the land moods holding the cell at the year shown.
    text += history_.land_mood_text(x, y);
    // P6-07a 14.3: the cell's rock district, last.
    text += to_utf8(describe_rock(x, y));
    // P6-08 22: the plans holding the cell, last.
    text += to_utf8(describe_plans(x, y));
    error_code_ = saved_code;
    error_message_ = saved_message;
    return to_godot(text);
}

godot::Array ViewerModel::get_legend() const {
    return legend_;
}

godot::String ViewerModel::get_legend_title() const {
    if (selected_ < 0) {
        return {};
    }
    const godot::Dictionary info = get_view_info(selected_);
    const godot::String name = info["name"];
    if (info["kind"] == godot::Variant("composite")) {
        if (const auto composite = composite_of(selected_)) {
            return name + godot::String(": ") + to_godot(worldgen::inspect::composite_description(*composite));
        }
        return name + godot::String(": holders in year ") + godot::String::num_int64(history_.year()) +
               godot::String("; free land as in regions");
    }
    const godot::String unit = info.get("unit", "");
    // The unit when the catalogue gives one; otherwise the palette.
    return unit.is_empty() ? name + godot::String(" (palette ") + godot::String(info["palette"]) + godot::String(")")
                           : name + godot::String(": ") + unit;
}

godot::Ref<WorldFile> ViewerModel::get_world() const {
    return world_;
}

std::optional<worldgen::inspect::Composite> ViewerModel::composite_of(int64_t view_index) const {
    const int64_t i = view_index - get_layer_count();
    if (i < 0 || static_cast<std::size_t>(i) >= composites_.size()) {
        return std::nullopt;
    }
    return composites_[static_cast<std::size_t>(i)];
}

int64_t ViewerModel::get_territory_view() const {
    return !composites_.empty() && !composites_.front() ? get_layer_count() : -1;
}

bool ViewerModel::build_territory_image(int64_t view_index) {
    const int64_t start = now_usec();
    bool failed = false;
    const auto grid = [&](std::string_view layer_name) -> const worldgen::db::LayerGrid* {
        const int64_t index = world_->find_layer(layer_name);
        if (index < 0 || failed) {
            return nullptr;
        }
        if (!decode_layer(index)) {
            failed = true;
            return nullptr;
        }
        return &layers_[static_cast<std::size_t>(index)]->layer().grid;
    };
    TerritoryLayers parts;
    parts.elevation = grid("elevation");
    parts.biome = grid("biome");
    parts.region = grid("region");
    parts.water = grid("water");
    parts.river = grid("river");
    parts.flow_dir = grid("flow_dir");
    if (failed) {
        return false;  // error_* set by decode_layer
    }
    godot::Ref<godot::Image> image;
    try {
        if (const auto problem = history_.build_base(parts, world_->biome_colours())) {
            error_code_ = "not_displayable";
            error_message_ = "Composite territory cannot be shown: " + to_godot(*problem);
            return false;
        }
        history_.forget_drawn();
        image = make_rgb_image(history_.base_width(), history_.base_height(), "Composite territory",
                               [this](std::span<std::uint8_t> out) { history_.draw(out); });
    } catch (const std::bad_alloc&) {
        error_code_ = "out_of_memory";
        error_message_ = "Out of memory while building the territory image";
        return false;
    } catch (const std::exception& e) {
        error_code_ = "not_displayable";
        error_message_ = godot::String("Composite territory cannot be shown: ") + e.what();
        return false;
    }
    if (image.is_null()) {
        error_code_ = "not_displayable";
        error_message_ = "Composite territory cannot be shown";
        return false;
    }
    images_[static_cast<std::size_t>(view_index)] = image;
    // P6-05b: the smooth map of the territory (none if it fails).
    try {
        auto smooth = std::make_shared<SmoothMap>();
        smooth->mode = SmoothMap::Mode::territory;
        smooth->width = history_.base_width();
        smooth->height = history_.base_height();
        smooth->rgb.assign(std::size_t{smooth->width} * smooth->height * 3U, 0);
        history_.draw_bare(smooth->rgb);
        smooth_classes(*smooth, *parts.elevation, parts.water, parts.region);
        smooth_holders(*smooth, history_.holders(), history_.overlords());
        if (smooth->valid()) {
            smooth_[static_cast<std::size_t>(view_index)] = std::move(smooth);
        }
        build_rivers(parts.water, parts.river, parts.flow_dir);
    } catch (const std::exception&) {
        smooth_[static_cast<std::size_t>(view_index)].reset();
    }
    timings_.first_image_usec = now_usec() - start;
    return true;
}

void ViewerModel::redraw_territory() {
    const int64_t view = get_territory_view();
    if (view < 0 || !history_.has_base() || !history_.needs_draw()) {
        return;
    }
    const godot::Ref<godot::Image> image = images_[static_cast<std::size_t>(view)];
    if (image.is_null()) {
        return;  // drawn on its next selection
    }
    const std::uint32_t width = history_.base_width();
    const std::uint32_t height = history_.base_height();
    if (image->get_format() != godot::Image::FORMAT_RGB8 || image->has_mipmaps() ||
        image->get_width() != static_cast<int32_t>(width) || image->get_height() != static_cast<int32_t>(height)) {
        godot::UtilityFunctions::push_error("ViewerModel: the territory image does not match its base");
        return;
    }
    const int64_t start = now_nsec();
    const auto bytes = static_cast<std::size_t>(width) * height * 3U;
    try {
        history_.draw(std::span<std::uint8_t>(image->ptrw(), bytes));
        // P6-05b: the smooth map follows the year.
        if (const std::shared_ptr<SmoothMap>& smooth = smooth_[static_cast<std::size_t>(view)];
            smooth && smooth->rgb.size() == bytes) {
            history_.draw_bare(smooth->rgb);
            smooth_holders(*smooth, history_.holders(), history_.overlords());
        }
    } catch (const std::exception& e) {
        godot::UtilityFunctions::push_error(godot::String("ViewerModel: cannot redraw the territory image: ") +
                                            e.what());
        return;
    }
    const int64_t drawn = now_nsec();
    year_steps_.draw = drawn - start;
    ++timings_.redraws;
    timings_.slowest_redraw_usec = std::max(timings_.slowest_redraw_usec, year_steps_.draw / 1000);
    emit_signal("view_image_changed", view);
    year_steps_.image_signal = now_nsec() - drawn;
}

godot::String ViewerModel::get_history_status() const {
    switch (history_.status()) {
        case HistoryStatus::loaded:
            return "loaded";
        case HistoryStatus::failed:
            return "failed";
        case HistoryStatus::none:
            break;
    }
    return "none";
}

bool ViewerModel::has_history() const {
    return history_.loaded();
}

godot::String ViewerModel::get_history_error_code() const {
    return history_.status() == HistoryStatus::failed ? to_godot(history_.error_code()) : godot::String();
}

godot::String ViewerModel::get_history_error_message() const {
    return history_.status() == HistoryStatus::failed ? to_godot(history_.error_message()) : godot::String();
}

int64_t ViewerModel::get_end_year() const {
    return history_.end_year();
}

int64_t ViewerModel::get_year() const {
    return history_.year();
}

bool ViewerModel::set_year(int64_t year) {
    if (!history_.valid_year(year)) {
        return false;
    }
    if (year == history_.year()) {
        return true;
    }
    year_steps_ = {};
    const int64_t start = now_nsec();
    in_year_change_ = true;
    try {
        history_.set_year(year);
        year_steps_.state = now_nsec() - start;
        redraw_territory();
        update_markers();  // P4-04 8.1: after the image, before the legend
        if (selected_ >= 0 && selected_ == get_territory_view()) {
            const int64_t legend_start = now_nsec();
            legend_ = legend_array(history_.legend(world_->biome_records()), &HistoryState::legend_tooltip);
            year_steps_.legend = now_nsec() - legend_start;
        }
        // P4-05 5.4, 6.3: the highlight of the new year, and the list only
        // with This year on.
        refresh_browser(browser_.filter.this_year);
    } catch (const std::exception& e) {
        in_year_change_ = false;
        godot::UtilityFunctions::push_error(godot::String("ViewerModel.set_year: ") + e.what());
        return false;
    }
    in_year_change_ = false;
    const int64_t signal_start = now_nsec();
    emit_signal("year_changed", year);
    const int64_t end = now_nsec();
    year_steps_.year_signal = end - signal_start;
    year_steps_.total = end - start;
    // P4-06 5.3: a change not made by playback pauses an open session.
    if (!playback_year_ && playback_.active()) {
        playback_outside_change();
    }
    return true;
}

bool ViewerModel::step_year(int64_t delta) {
    if (!history_.loaded()) {
        return false;
    }
    const int64_t y = history_.year();
    const int64_t end = history_.end_year();
    int64_t target = y;
    if (delta > 0) {
        target = delta > end - y ? end : y + delta;
    } else if (delta < 0) {
        target = delta < -y ? 0 : y + delta;
    }
    return set_year(target);
}

bool ViewerModel::step_event(int64_t direction) {
    // P4-05 5.3: with follow on and a list that is not empty, the step walks
    // the list.
    if (browser_.available() && browser_.follow && !browser_.ids().empty()) {
        const auto next = browser_.follow_target(history_.year(), static_cast<int>(direction));
        if (!next) {
            return false;
        }
        browser_.selection.event = *next;
        if (const auto* e = browser_.event(*next)) {
            set_year(e->year);
        }
        selection_changed(false);
        return true;
    }
    std::optional<int64_t> target;
    try {
        if (direction == -1) {
            target = history_.previous_event_year();
        } else if (direction == 1) {
            target = history_.next_event_year();
        }
    } catch (const std::exception& e) {
        godot::UtilityFunctions::push_error(godot::String("ViewerModel.step_event: ") + e.what());
        return false;
    }
    return target ? set_year(*target) : false;
}

bool ViewerModel::step_holder_change(int64_t direction) {
    std::optional<int64_t> target;
    if (direction == -1) {
        target = history_.previous_change_year();
    } else if (direction == 1) {
        target = history_.next_change_year();
    }
    return target ? set_year(*target) : false;
}

bool ViewerModel::has_previous_event() const {
    if (browser_.available() && browser_.follow && !browser_.ids().empty()) {
        return browser_.follow_target(history_.year(), -1).has_value();
    }
    try {
        return history_.previous_event_year().has_value();
    } catch (const std::exception&) {
        return false;
    }
}

bool ViewerModel::has_next_event() const {
    if (browser_.available() && browser_.follow && !browser_.ids().empty()) {
        return browser_.follow_target(history_.year(), 1).has_value();
    }
    try {
        return history_.next_event_year().has_value();
    } catch (const std::exception&) {
        return false;
    }
}

bool ViewerModel::has_previous_change() const {
    return history_.previous_change_year().has_value();
}

bool ViewerModel::has_next_change() const {
    return history_.next_change_year().has_value();
}

godot::Dictionary ViewerModel::get_year_info() const {
    godot::Dictionary info;
    if (!history_.loaded()) {
        return info;
    }
    const auto& state = history_.state();
    const int64_t y = history_.year();
    const int64_t end = history_.end_year();
    info["year"] = y;
    info["end_year"] = end;
    info["present"] = y == end;
    info["age"] = state.age;
    const worldgen::db::AgeRow* age = history_.age(state.age);
    info["age_name"] = age != nullptr ? to_godot(age->name) : godot::String();
    info["phase"] = state.phase;
    const worldgen::db::PhaseRow* phase = history_.phase(state.phase);
    info["phase_kind"] = phase != nullptr ? to_godot(worldgen::history::phase_kind_word(phase->kind)) : godot::String();
    info["phase_start"] = phase != nullptr ? phase->start_year : int64_t{-1};
    info["phase_end"] = phase != nullptr ? phase->end_year : int64_t{-1};
    info["realms"] = static_cast<int64_t>(state.civilizations.size());
    info["regions_held"] = history_.regions_held();
    info["settlements"] = history_.settlements_standing();
    info["wars"] = history_.wars();
    info["events"] = static_cast<int64_t>(state.events.size());
    info["events_starting"] = static_cast<int64_t>(state.events_starting.size());
    return info;
}

godot::Array ViewerModel::get_year_marks() const {
    godot::Array out;
    for (const YearMark& mark : history_.year_marks()) {
        godot::Dictionary row;
        row["year"] = mark.year;
        row["kind"] = to_godot(mark.kind);
        row["label"] = to_godot(mark.label);
        out.push_back(row);
    }
    return out;
}

godot::Dictionary ViewerModel::get_region_holding(int64_t region) const {
    godot::Dictionary out;
    const auto holding = history_.holding(region);
    if (!holding) {
        return out;
    }
    out["region"] = holding->region;
    out["civilization"] = holding->civ;
    const worldgen::db::CivilizationRow* civ = holding->civ != 0 ? history_.civilization(holding->civ) : nullptr;
    out["name"] = civ != nullptr ? to_godot(civ->name) : godot::String();
    out["since"] = holding->since;
    out["event"] = holding->event;
    return out;
}

godot::Dictionary ViewerModel::get_civilization_info(int64_t civilization) const {
    godot::Dictionary out;
    const worldgen::db::CivilizationRow* civ = history_.civilization(civilization);
    if (civ == nullptr) {
        return out;
    }
    const worldgen::db::RaceRow* race = history_.race(civ->race);
    out["id"] = civ->id;
    out["name"] = to_godot(civ->name);
    out["race"] = civ->race;
    out["race_key"] = race != nullptr ? to_godot(race->key) : godot::String();
    out["race_name"] = race != nullptr ? to_godot(race->name) : godot::String();
    out["race_plural"] = race != nullptr ? to_godot(race->plural) : godot::String();
    out["colour"] = history_.colour_of(civ->id);
    out["founded_year"] = civ->founded_year;
    out["ended_year"] = civ->ended_year ? *civ->ended_year : int64_t{-1};
    return out;
}

godot::PackedInt64Array ViewerModel::get_civilizations_alive() const {
    godot::PackedInt64Array out;
    if (history_.loaded()) {
        for (const int64_t id : history_.state().civilizations) {
            out.push_back(id);
        }
    }
    return out;
}

// --- Markers (P4-04 8.1) -----------------------------------------------------

namespace {

using worldgen::inspect::MarkerType;

constexpr int64_t FADED_FILL = 0x969696;    // MARKER_FADED
constexpr int64_t NO_OWNER_FILL = 0x808080;  // MARKER_NO_OWNER
constexpr int64_t LEGEND_GREY = 0xA0A0A0;    // the key list's icon fill (8.6)

int64_t rgb_of(worldgen::inspect::Rgb c) {
    return (int64_t{c.r} << 16) | (int64_t{c.g} << 8) | int64_t{c.b};
}

const char* marker_type_word(MarkerType type) {
    switch (type) {
        case MarkerType::pass: return "pass";
        case MarkerType::place: return "place";
        case MarkerType::faded: return "faded";
        case MarkerType::ruin: return "ruin";
        case MarkerType::standing: return "standing";
        case MarkerType::site: return "site";
        case MarkerType::figure: return "figure";
        case MarkerType::artifact: return "artifact";  // P5-11 11.1
    }
    return "";
}

// The draw pass of a settlement entry (6.1: 3 faded or old ruin, 4 ruin, 5
// standing, 6 capital), from settlement_marker_type (P5-06 25.1 (e)); 0 for
// a status outside 1 to 4.
int settlement_pass(const worldgen::inspect::SettlementMarker& m) {
    if (m.status < 1 || m.status > 4) {
        return 0;
    }
    switch (worldgen::inspect::settlement_marker_type(m)) {
        case MarkerType::faded: return 3;
        case MarkerType::ruin: return 4;
        case MarkerType::standing: return m.capital ? 6 : 5;
        default: return 0;
    }
}

// P5-04 11.3: "<site name> (mine of <civilization name>), since <year>";
// P5-06 11.4: "<site name> (tower of <figure display name>), since <year>",
// "library of" for a tower in a settlement. A tower's figure is the
// `figure` participant of its tower_founded event (the site's origin event).
std::string site_marker_text(const HistoryState& history, const worldgen::inspect::SiteMarker& m) {
    using worldgen::history::EntityType;
    if (m.kind >= 5 && m.kind <= 7) {  // P5-08 11.2 item 2: shrine, temple, sanctum
        // P6-04 17: every site with a dungeon row (a sanctum's) appends it.
        return history.faith_site_text(m.site) + history.dungeon_text(m.site);
    }
    if (m.kind == 8) {  // FA-03 13.4: a guild house
        return history.guild_house_text(m.site);
    }
    if (m.kind == 9) {  // FA-04 14.4: an order seat
        return history.order_seat_text(m.site);
    }
    if (m.kind == 10) {  // P6-02 14.4: a harbour
        return history.harbour_text(m.site);
    }

    const worldgen::history::LoadedHistory& loaded = history.history();
    const worldgen::history::HistoryView& view = loaded.view;
    const std::string* name = view.name(EntityType::site, m.site);
    std::string text = name != nullptr && !name->empty() ? *name : "site " + std::to_string(m.site);
    const auto& sites = loaded.tables.sites;
    const auto it = std::lower_bound(sites.begin(), sites.end(), m.site,
                                     [](const worldgen::db::SiteRow& row, int64_t key) { return row.id < key; });
    const worldgen::db::SiteRow* row = it != sites.end() && it->id == m.site ? &*it : nullptr;
    if (m.kind == 4) {
        text += m.settlement != 0 ? " (library" : " (tower";
        const worldgen::history::HistoryView::Event* origin = row != nullptr ? view.event(row->origin_event) : nullptr;
        if (origin != nullptr) {
            for (const auto& p : origin->participants) {
                if (p.entity_type == static_cast<std::int64_t>(EntityType::figure)) {
                    text += " of " + figure_display_name(loaded, p.entity_id);
                    break;
                }
            }
        }
    } else {
        text += " (mine";
        if (m.founder != 0) {
            const std::string* civ = view.name(EntityType::civilization, m.founder);
            text += " of " + (civ != nullptr ? *civ : "civilization " + std::to_string(m.founder));
        }
    }
    text += ")";
    if (row != nullptr) {
        text += ", since " + std::to_string(row->origin_year);
    }
    if (m.kind == 3) {
        text += history.mine_depth_text(m.site);  // P5-07 11.2 item 1
    }
    return text + history.dungeon_text(m.site);  // P6-04 17
}

// The fill of a site glyph (P5-04 11.3, P5-06 11.4, P5-08 11.1).
worldgen::inspect::Rgb site_fill(std::uint8_t base) {
    switch (base) {
        case worldgen::inspect::GLYPH_TOWER: return worldgen::inspect::MARKER_TOWER;
        case worldgen::inspect::GLYPH_SHRINE: return worldgen::inspect::MARKER_SHRINE;
        case worldgen::inspect::GLYPH_TEMPLE: return worldgen::inspect::MARKER_TEMPLE;
        case worldgen::inspect::GLYPH_SANCTUM: return worldgen::inspect::MARKER_SANCTUM;
        case worldgen::inspect::GLYPH_GUILD_HOUSE: return worldgen::inspect::MARKER_GUILD_HOUSE;  // FA-03 13.4
        case worldgen::inspect::GLYPH_ORDER_SEAT: return worldgen::inspect::MARKER_ORDER_SEAT;    // FA-04 14.4
        case worldgen::inspect::GLYPH_HARBOUR: return worldgen::inspect::MARKER_HARBOUR;          // P6-02 14.4
        default: break;
    }
    return worldgen::inspect::MARKER_MINE;
}

bool option_ref(worldgen::inspect::MarkerOptions& options, const godot::String& name, bool*& out) {
    if (name == "faded") {
        out = &options.faded;
    } else if (name == "events") {
        out = &options.events;
    } else if (name == "passes") {
        out = &options.passes;
    } else if (name == "sites" || name == "mines") {  // P5-04 11.3, P5-06 11.4: mines and towers
        out = &options.sites;
    } else if (name == "shrines") {  // P5-08 11.1
        out = &options.shrines;
    } else if (name == "temples") {  // temples and sanctums
        out = &options.temples;
    } else if (name == "artifacts") {  // P5-11 11.2 item 1
        out = &options.artifacts;
    } else if (name == "guild_houses") {  // FA-03 13.4 (drawn only with "sites" on)
        out = &options.guild_houses;
    } else if (name == "order_seats") {  // FA-04 14.4 (drawn only with "sites" on)
        out = &options.order_seats;
    } else if (name == "harbours") {  // P6-02 14.4 (drawn only with "sites" on)
        out = &options.harbours;
    } else if (name == "roads") {  // P6-03 18: the drawn roads and pass roads
        out = &options.roads;
    } else if (name == "trails") {  // P6-03 18 (Q-P6-03-2, meanwhile: shown)
        out = &options.trails;
    } else if (name == "sea_routes") {
        out = &options.sea_routes;
    } else if (name == "old_roads") {  // Q-P6-03-3, meanwhile: shown
        out = &options.old_roads;
    } else if (name == "battlefields") {  // P6-04 17
        out = &options.battlefields;
    } else if (name == "tombs") {  // P6-04 17: tombs, barrows and graves
        out = &options.tombs;
    } else if (name == "dens") {  // P6-04a 16
        out = &options.dens;
    } else if (name == "land_marks") {  // P6-05 16
        out = &options.land_marks;
    } else if (name == "moods") {  // P6-08a 19: the land moods and the fae foci
        out = &options.moods;
    } else if (name == "creatures") {  // P6-08a 19
        out = &options.creatures;
    } else {
        return false;
    }
    return true;
}

}  // namespace

bool ViewerModel::get_markers_available() const {
    return history_.markers_available();
}

godot::String ViewerModel::get_markers_error_code() const {
    return to_godot(history_.markers_error_code());
}

godot::String ViewerModel::get_markers_error_message() const {
    return to_godot(history_.markers_error_message());
}

bool ViewerModel::get_markers_enabled() const {
    return history_.markers_enabled();
}

bool ViewerModel::set_markers_enabled(bool on) {
    if (!history_.markers_available()) {
        return false;
    }
    if (on != history_.markers_enabled()) {
        history_.set_markers_enabled(on);
        update_markers();
    }
    return true;
}

bool ViewerModel::get_marker_option(const godot::String& name) const {
    if (!history_.markers_available()) {
        return false;
    }
    if (name == "plans") {  // P6-08 22: kept by the model, not a marker option of the library
        return plans_shown_;
    }
    if (name == "veil") {  // P6-08c 11: the veil rings of the plans
        return veil_shown_;
    }
    if (name == "great_matter") {  // P6-09b 18: the rings of the great matter's places
        return matter_shown_;
    }
    worldgen::inspect::MarkerOptions options = history_.marker_options();
    bool* value = nullptr;
    return option_ref(options, name, value) && *value;
}

bool ViewerModel::set_marker_option(const godot::String& name, bool on) {
    if (!history_.markers_available()) {
        return false;
    }
    if (name == "plans") {  // P6-08 22
        plans_shown_ = on;
        return true;
    }
    if (name == "veil") {  // P6-08c 11
        veil_shown_ = on;
        return true;
    }
    if (name == "great_matter") {  // P6-09b 18
        matter_shown_ = on;
        return true;
    }
    worldgen::inspect::MarkerOptions options = history_.marker_options();
    bool* value = nullptr;
    if (!option_ref(options, name, value)) {
        return false;
    }
    if (*value != on) {
        *value = on;
        history_.set_marker_options(options);
        update_markers();
    }
    return true;
}

void ViewerModel::update_markers() {
    bool changed = false;
    try {
        changed = history_.update_markers();
    } catch (const std::exception& e) {
        godot::UtilityFunctions::push_error(godot::String("ViewerModel: cannot compute the markers: ") + e.what());
        return;
    }
    // P6-03 18: the route overlay of the year and options (its own signal,
    // so a year whose glyphs stay the same does not emit markers_changed).
    bool routes_changed = false;
    try {
        routes_changed = history_.update_routes();
    } catch (const std::exception& e) {
        godot::UtilityFunctions::push_error(godot::String("ViewerModel: cannot draw the routes: ") + e.what());
    }
    if (routes_changed) {
        emit_signal("routes_changed");
    }
    // P6-05 16: the land-mark overlay likewise.
    bool marks_changed = false;
    try {
        marks_changed = history_.update_land_marks();
        marks_changed = history_.update_land_moods() || marks_changed;  // P6-08a 19: the same signal
    } catch (const std::exception& e) {
        godot::UtilityFunctions::push_error(godot::String("ViewerModel: cannot draw the land marks: ") + e.what());
    }
    if (marks_changed) {
        emit_signal("land_marks_changed");
    }
    const int64_t took = history_.last_marker_step_nsec();
    ++marker_timings_.steps;
    marker_timings_.total_nsec += took;
    marker_timings_.slowest_nsec = std::max(marker_timings_.slowest_nsec, took);
    year_steps_.markers = took;
    if (changed) {
        const int64_t order_start = now_nsec();
        rebuild_marker_order();
        const int64_t ordered = now_nsec();
        year_steps_.markers += ordered - order_start;
        ++marker_timings_.changes;
        emit_signal("markers_changed");
        year_steps_.markers_signal = now_nsec() - ordered;
        // A toggle or option outside a year change: the frames follow the
        // marker set (5.4). A year change refreshes the browser itself.
        if (!in_year_change_) {
            refresh_browser(false);
        }
    }
}

void ViewerModel::rebuild_marker_order() {
    const worldgen::inspect::YearMarkers& m = history_.markers();
    marker_order_.clear();
    // P6-04 16.2: the derived sites first, ascending id (draw_site_markers
    // before draw_markers), so every history glyph lies above them and is
    // hit before them.
    // P6-05 15.1: the groups before them, in ascending seed (draw_site_markers
    // draws the groups first); a group is drawn below SITE_GROUP_ZOOM only,
    // its members at or above it only.
    for (std::size_t i = 0; i < history_.site_groups().size(); ++i) {
        MarkerRef ref;
        ref.group = true;
        ref.index = i;
        marker_order_.push_back(ref);
    }
    for (std::size_t i = 0; i < history_.derived_sites().size(); ++i) {
        MarkerRef ref;
        ref.derived = true;
        ref.index = i;
        marker_order_.push_back(ref);
    }
    // P6-08a 18: the fae foci, then the creature places, between the derived
    // sites and the history glyphs (draw_creature_glyphs's place).
    for (const std::int64_t id : history_.focus_markers()) {
        MarkerRef ref;
        ref.focus = true;
        ref.mood_or_place = id;
        marker_order_.push_back(ref);
    }
    for (const std::int64_t id : history_.creature_markers()) {
        MarkerRef ref;
        ref.creature = true;
        ref.mood_or_place = id;
        marker_order_.push_back(ref);
    }
    for (std::size_t i = 0; i < m.passes.size(); ++i) {
        marker_order_.push_back(MarkerRef{MarkerType::pass, i});
    }
    for (std::size_t i = 0; i < m.places.size(); ++i) {
        marker_order_.push_back(MarkerRef{MarkerType::place, i});
    }
    for (int pass = 3; pass <= 6; ++pass) {
        if (pass == 5) {  // P5-04 11.3: sites, between ruins and standing settlements
            // P6-02 14.4: harbours just above mines (the order of draw_markers;
            // the other sites draw in layers of their own).
            for (const bool harbours : {false, true}) {
                for (std::size_t i = 0; i < m.sites.size(); ++i) {
                    if ((m.sites[i].kind == 10) == harbours) {
                        marker_order_.push_back(MarkerRef{MarkerType::site, i});
                    }
                }
            }
        }
        for (std::size_t i = 0; i < m.settlements.size(); ++i) {
            if (settlement_pass(m.settlements[i]) != pass) {
                continue;
            }
            const MarkerType type = pass == 3 ? MarkerType::faded : pass == 4 ? MarkerType::ruin : MarkerType::standing;
            marker_order_.push_back(MarkerRef{type, i});
        }
    }
    // (7) P5-11 11.1: the artifacts, above everything else.
    for (std::size_t i = 0; i < m.artifacts.size(); ++i) {
        marker_order_.push_back(MarkerRef{MarkerType::artifact, i});
    }
    markers_array_ = godot::Array();
    for (const MarkerRef& ref : marker_order_) {
        markers_array_.push_back(marker_dictionary(ref));
    }
}

godot::Dictionary ViewerModel::marker_dictionary(const MarkerRef& ref) const {
    const worldgen::inspect::YearMarkers& m = history_.markers();
    godot::Dictionary out;
    if (ref.group) {  // P6-05 15.1
        const worldgen::inspect::SiteGroup& g = history_.site_groups()[ref.index];
        out["type"] = "group";
        out["id"] = g.seed;
        out["x"] = g.x;
        out["y"] = g.y;
        out["glyph"] = "site group";
        out["fill"] = rgb_of(g.battlefield ? worldgen::inspect::MARKER_BATTLE : worldgen::inspect::MARKER_BARROW);
        out["capital"] = false;
        out["small"] = true;
        out["form"] = int64_t{1};  // drawn and hit below SITE_GROUP_ZOOM only
        out["count"] = static_cast<int64_t>(g.members.size());
        return out;
    }
    if (ref.focus) {  // P6-08a 18: glyph 35 at the focus cell
        const worldgen::inspect::LandMoodRow* row = history_.land_mood_index()->row(ref.mood_or_place);
        out["type"] = "focus";
        out["id"] = ref.mood_or_place;
        out["x"] = row->x;
        out["y"] = row->y;
        out["glyph"] = "focus";
        out["fill"] = rgb_of(worldgen::inspect::MOOD_COLOUR_ENCHANTED);
        out["capital"] = false;
        out["small"] = true;
        return out;
    }
    if (ref.creature) {  // P6-08a 18: glyph 34, a place at a site at its cell + (6, 6)
        const worldgen::inspect::CreatureIndex& index = *history_.creature_index();
        const worldgen::inspect::CreaturePlaceRow* row = index.place(ref.mood_or_place);
        const worldgen::inspect::CreatureKindRow* kind = index.kind(row->kind);
        const int temper = kind != nullptr ? kind->temper : 1;
        const int64_t off = row->site != 0 ? worldgen::inspect::CREATURE_SITE_OFFSET : 0;
        out["type"] = "creature";
        out["id"] = ref.mood_or_place;
        out["x"] = row->x + off;
        out["y"] = row->y + off;
        out["cell_x"] = row->x;
        out["cell_y"] = row->y;
        // r2 18: the glyph by temper (34 hostile, 36 wary, 37 friendly).
        out["glyph"] = temper == 3 ? "friendly creature" : temper == 2 ? "wary creature" : "creature";
        out["fill"] = rgb_of(temper == 3   ? worldgen::inspect::CREATURE_FRIENDLY
                             : temper == 2 ? worldgen::inspect::CREATURE_WARY
                                           : worldgen::inspect::CREATURE_HOSTILE);
        out["capital"] = false;
        out["small"] = true;
        return out;
    }
    if (ref.derived) {  // P6-04 16.1, 17
        const int64_t id = history_.derived_sites()[ref.index];
        const worldgen::inspect::SiteRow* row = history_.site_index()->row(id);
        out["type"] = "derived";
        out["id"] = id;
        // P6-05 15.2: a burial ground's headstone clear of its town.
        const std::array<std::int64_t, 2> at = history_.derived_glyph_cell(id);
        out["x"] = at[0];
        out["y"] = at[1];
        out["cell_x"] = row->x;
        out["cell_y"] = row->y;
        if (history_.grouped(id)) {
            out["form"] = int64_t{2};  // P6-05 15.1: drawn and hit at or above SITE_GROUP_ZOOM only
        }
        out["glyph"] = to_godot(std::string(worldgen::inspect::site_kind_word(static_cast<int>(row->kind))));
        out["fill"] = row->kind == 11   ? rgb_of(worldgen::inspect::MARKER_BATTLE)
                      : row->kind == 12 ? rgb_of(worldgen::inspect::MARKER_BARROW)
                      : row->kind == 16 ? rgb_of(worldgen::inspect::MARKER_DEN)  // P6-04a 16
                                        : rgb_of(worldgen::inspect::MARKER_TOMB);  // (r3, L-S12) tomb and grave
        out["capital"] = false;
        out["small"] = true;  // minor marks, hidden with the hamlets when zoomed out (P4-04 8.4)
        out["site_kind"] = row->kind;
        return out;
    }
    out["type"] = marker_type_word(ref.type);
    if (ref.type == MarkerType::pass) {
        const auto& p = m.passes[ref.index];
        out["id"] = p.pass;
        out["x"] = p.x;
        out["y"] = p.y;
        out["glyph"] = "pass";
        out["fill"] = int64_t{-1};
        out["capital"] = false;
        out["small"] = false;
        return out;
    }
    if (ref.type == MarkerType::site) {
        const auto& site = m.sites[ref.index];
        out["id"] = site.site;
        out["x"] = site.x;
        out["y"] = site.y;
        const std::uint8_t base = worldgen::inspect::site_glyph_base(site);
        out["glyph"] = to_godot(marker_glyph_name(worldgen::inspect::GlyphKey{base, false, false}));
        out["fill"] = rgb_of(site_fill(base));
        out["capital"] = false;
        out["small"] = true;  // a minor mark, hidden with the hamlets when zoomed out (8.4)
        out["site_kind"] = site.kind;
        // P5-06 11.4: a mine one glyph to the upper right of its cell, a
        // library to the upper left of its settlement, a wild tower on it.
        const std::array<std::int64_t, 2> offset = worldgen::inspect::site_glyph_offset(site);
        out["offset_x"] = offset[0];
        out["offset_y"] = offset[1];
        return out;
    }
    if (ref.type == MarkerType::artifact) {  // P5-11 11.1
        const auto& a = m.artifacts[ref.index];
        out["id"] = a.artifact;
        out["x"] = a.x;
        out["y"] = a.y;
        out["glyph"] = "artifact";
        out["fill"] = rgb_of(worldgen::inspect::MARKER_ARTIFACT);
        out["capital"] = false;
        out["small"] = false;  // rare, and shown at every zoom
        out["state"] = a.state;
        // One glyph cell above its cell when the place has a settlement.
        const std::array<std::int64_t, 2> offset = worldgen::inspect::artifact_glyph_offset(a);
        out["offset_x"] = offset[0];
        out["offset_y"] = offset[1];
        return out;
    }
    if (ref.type == MarkerType::place) {
        const auto& p = m.places[ref.index];
        out["id"] = p.events.empty() ? int64_t{0} : p.events.front();
        out["x"] = p.x;
        out["y"] = p.y;
        out["glyph"] = "ring";
        out["fill"] = rgb_of(worldgen::inspect::event_symbol_colour(p.symbol));
        out["capital"] = false;
        out["small"] = false;
        godot::PackedInt64Array events;
        for (const int64_t e : p.events) {
            events.push_back(e);
        }
        out["events"] = events;
        return out;
    }
    const auto& s = m.settlements[ref.index];
    out["id"] = s.settlement;
    out["x"] = s.x;
    out["y"] = s.y;
    out["glyph"] = to_godot(marker_glyph_name(worldgen::inspect::glyph_of(s)));
    int64_t fill = -1;
    if (ref.type == MarkerType::faded) {
        fill = FADED_FILL;
    } else if (ref.type == MarkerType::standing) {
        fill = s.owner == 0 ? NO_OWNER_FILL : history_.colour_of(s.owner);
    }
    out["fill"] = fill;
    out["capital"] = s.capital;
    // 8.1 and 8.4: hamlets and villages that are not capitals, ruins and
    // faded ruins; a capital is never small.
    out["small"] = ref.type != MarkerType::standing || (!s.capital && (s.kind == 1 || s.kind == 2));
    return out;
}

godot::Array ViewerModel::get_markers() const {
    return markers_array_;
}

godot::Dictionary ViewerModel::get_marker_glyph(const godot::String& name) {
    godot::Dictionary out;
    const std::string key_name = to_utf8(name);
    auto it = glyphs_.find(key_name);
    if (it == glyphs_.end() && (key_name == "land mark" || key_name == "old mark")) {
        // P6-05 16: the key list's swatch of a land mark: a filled square,
        // or for an old mark (half strength) every other cell.
        worldgen::inspect::Glyph swatch;
        swatch.radius = 3;
        swatch.cells.assign(49, worldgen::inspect::GLYPH_NONE);
        for (std::size_t c = 0; c < 49; ++c) {
            const bool on = key_name == "land mark" || (c % 7 + c / 7) % 2 == 0;
            swatch.cells[c] = on ? worldgen::inspect::GLYPH_FILL : worldgen::inspect::GLYPH_NONE;
        }
        it = glyphs_.emplace(key_name, std::move(swatch)).first;
    }
    if (it == glyphs_.end() && (key_name == "road" || key_name == "trail" || key_name == "sea route" ||
                                key_name == "old road" || key_name == "ferry")) {
        // P6-03 18: the key list's icons of a route (no marker glyph): a level
        // line across a radius 3 grid, as the route is drawn on the map: a
        // road a fill line between two ink lines (the key list draws ink in
        // the row's second colour, the casing), a trail every other cell, a
        // sea route dashes of four cells and gaps of two, an old road a plain
        // line.
        worldgen::inspect::Glyph line;
        line.radius = 3;
        line.cells.assign(49, worldgen::inspect::GLYPH_NONE);
        for (std::size_t x = 0; x < 7; ++x) {
                    // P6-06a r2 15.2: a ferry two dashes (the key list draws its own
            // icon; this glyph only sizes it).
            const bool on = key_name == "trail"       ? x % 2 == 0
                            : key_name == "sea route" ? x % 6 < 4
                            : key_name == "ferry"     ? x != 3
                                                      : true;
            line.cells[21 + x] = on ? worldgen::inspect::GLYPH_FILL : worldgen::inspect::GLYPH_NONE;
            if (key_name == "road") {
                line.cells[14 + x] = worldgen::inspect::GLYPH_INK;
                line.cells[28 + x] = worldgen::inspect::GLYPH_INK;
            }
        }
        it = glyphs_.emplace(key_name, std::move(line)).first;
    }
    if (it == glyphs_.end()) {
        const auto key = marker_glyph_key(key_name);
        if (!key) {
            return out;
        }
        try {
            it = glyphs_.emplace(key_name, worldgen::inspect::marker_glyph(*key)).first;
        } catch (const std::exception& e) {
            godot::UtilityFunctions::push_error(godot::String("ViewerModel: no glyph ") + name + ": " + e.what());
            return out;
        }
    }
    godot::PackedByteArray cells;
    cells.resize(static_cast<int64_t>(it->second.cells.size()));
    std::copy(it->second.cells.begin(), it->second.cells.end(), cells.ptrw());
    out["radius"] = int64_t{it->second.radius};
    out["cells"] = cells;
    return out;
}

godot::String ViewerModel::describe_land_marks(int64_t x, int64_t y) const {
    return to_godot(history_.land_mark_text(x, y));
}

godot::String ViewerModel::describe_land_moods(int64_t x, int64_t y) const {
    return to_godot(history_.land_mood_text(x, y));
}

godot::String ViewerModel::describe_rock(int64_t x, int64_t y) const {
    if (!rock_ || x < 0 || y < 0 || x >= rock_->map_size() || y >= rock_->map_size()) {
        return {};
    }
    const worldgen::inspect::RockDistrict* d = rock_->at_cell(static_cast<std::int32_t>(x), static_cast<std::int32_t>(y));
    return d != nullptr ? to_godot("; rock: " + worldgen::inspect::rock_district_text(*d)) : godot::String();
}

godot::String ViewerModel::describe_plans(int64_t x, int64_t y) const {
    namespace wi = worldgen::inspect;
    if (!plans_ || !history_.loaded() || x < 0 || y < 0 || x >= plans_->map_size() || y >= plans_->map_size()) {
        return {};
    }
    const worldgen::history::HistoryTables& t = history_.history().tables;
    std::string text;
    const std::int64_t mx = 16 * x + 8, my = 16 * y + 8;
    for (const std::int64_t id : plans_->at_cell(static_cast<std::int32_t>(x), static_cast<std::int32_t>(y))) {
        const wi::PlanRow* row = plans_->row(id);
        text += "; plan: " + wi::plan_text(*row, *plans_);
        if (row->decay >= 1) {
            text += ", " + std::string(wi::decay_word(row->decay));
            const std::string_view ending = wi::plan_ruin_word(row->ruin);
            if (!ending.empty()) {
                text += ", " + std::string(ending);
            }
        }
        const std::int64_t u = mx - (16 * std::int64_t{row->anchor_x} + 8);
        const std::int64_t v = my - (16 * std::int64_t{row->anchor_y} + 8);
        for (const wi::PlanPart& p : plans_->parts(id)) {
            namespace d = worldgen::derive;
            // A plot is named when it covers some point of the hovered cell
            // (2 m steps): the hover has cell resolution, and a small plot
            // need not hold the cell's centre.
            // P6-08b 20: lot rows (four corners) are named the same way;
            // P6-08c 20: towers too, and trunk rings, galleries and arcs when
            // a point of the cell lies within half their width (+2 m).
            const bool lot_row = p.kind == d::PART_LOT_ROW;
            const bool quad = p.kind == d::PART_PLOT || lot_row || p.kind == d::PART_TOWER;
            const bool trunk = p.kind == d::PART_TRUNK;
            const bool gallery = p.kind == d::PART_TUNNEL && p.use == d::TUNNEL_GALLERY;
            const bool arc = p.kind == d::PART_STREET && p.use == d::STREET_ARC;
            const bool link_street = p.kind == d::PART_STREET && p.use == d::STREET_LINK;  // P6-08c r5
            if (!quad && !trunk && !gallery && !arc && !link_street) {
                continue;
            }
            const std::int64_t reach = std::max<std::int64_t>(1, p.width / 2) + 2;
            const auto near_point = [&](std::int64_t pu, std::int64_t pv) {
                for (const wi::PlanPoint& q : p.points) {
                    if ((pu - q.u) * (pu - q.u) + (pv - q.v) * (pv - q.v) <= reach * reach) {
                        return true;
                    }
                }
                return false;
            };
            const auto near_line = [&](std::int64_t pu, std::int64_t pv) {
                for (std::size_t i = 0; i + 1 < p.points.size(); ++i) {
                    const double ax = p.points[i].u, ay = p.points[i].v;
                    const double bx = p.points[i + 1].u, by = p.points[i + 1].v;
                    const double dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
                    double f = l2 > 0.0 ? ((static_cast<double>(pu) - ax) * dx + (static_cast<double>(pv) - ay) * dy) / l2 : 0.0;
                    f = std::clamp(f, 0.0, 1.0);
                    const double ex = ax + f * dx - static_cast<double>(pu), ey = ay + f * dy - static_cast<double>(pv);
                    if (ex * ex + ey * ey <= static_cast<double>(reach * reach)) {
                        return true;
                    }
                }
                return false;
            };
            bool covers = false;
            for (std::int64_t dv = -7; dv <= 7 && !covers; dv += 2) {
                for (std::int64_t du = -7; du <= 7 && !covers; du += 2) {
                    covers = quad ? wi::plan_plot_holds(p, u + du, v + dv)
                                  : (trunk ? near_point(u + du, v + dv) : near_line(u + du, v + dv));
                }
            }
            if (!covers) {
                continue;
            }
            const std::string race = " (" + std::string(plans_->race_key(p.race)) + ")";
            if (lot_row) {
                // P6-08b 20: "; lots: <n> (<race key>)"; P6-08c 20: below lot
                // rows "; lots below:", r4 shop rows "; shops:" / "; shops below:".
                const bool under = plans_->below_lot(p.plan, p.seq);
                const bool shop = plans_->shop_row(p.plan, p.seq);
                text += std::string(shop ? "; shops" : "; lots") + (under ? " below: " : ": ") + std::to_string(p.use) + race;
                continue;
            }
            if (p.kind == d::PART_TOWER) {
                text += "; tower";
                continue;
            }
            if (trunk) {
                text += "; trunks: " + std::to_string(p.points.size());
                continue;
            }
            if (gallery) {
                text += "; gallery";
                continue;
            }
            if (arc) {
                text += "; arc";
                continue;
            }
            if (link_street) {
                text += "; link";
                continue;
            }
            // Plots: the use word, or the word of the building, and a name.
            std::string word(wi::plan_use_word(p.kind, p.use));
            std::string name;
            if (p.use == d::PLOT_SEAT || p.use == d::PLOT_OLD_SEAT) {  // ref: a civilization
                const auto c = std::find_if(t.civilizations.begin(), t.civilizations.end(),
                                            [&p](const worldgen::db::CivilizationRow& r) { return r.id == p.ref; });
                name = c != t.civilizations.end() ? c->name : std::string();
            } else if (p.use == d::PLOT_CHAPTER) {  // ref: a faction
                const auto f = std::find_if(t.factions.begin(), t.factions.end(),
                                            [&p](const worldgen::db::FactionRow& r) { return r.id == p.ref; });
                name = f != t.factions.end() ? f->name : std::string();
            } else if (p.use == d::PLOT_GREAT) {  // 10.7.4: the word of its code
                word = std::string(wi::plan_great_word(static_cast<int>(p.ref)));
            } else if (p.use == d::PLOT_GOV) {  // r4 10.7.5
                word = std::string(wi::plan_gov_word(static_cast<int>(p.ref)));
            } else if (p.use == d::PLOT_GUILD_HALL || (p.use >= d::PLOT_MARKET && p.use <= d::PLOT_WAYSHRINE)) {
                // no name: civic plots and guild halls (ref 0 or an ordinal)
            } else if (p.use != d::PLOT_SQUARE && p.use != d::PLOT_BURIAL) {  // ref: a site
                const auto st = std::find_if(t.sites.begin(), t.sites.end(),
                                             [&p](const worldgen::db::SiteRow& r) { return r.id == p.ref; });
                name = st != t.sites.end() ? st->name : std::string();
            }
            text += "; " + word;
            if (!name.empty()) {
                text += ": " + name;
            }
            if (plans_->below(p)) {  // P6-08b 20: "; <use word> (below)"
                text += " (below)";
            }
        }
    }
    // P6-08c r5: the link of a moved plan runs outside its footprint, from a
    // gate to the settlement's marker cell: a cell near it names the plan
    // and "; link" ("; plan: <plan text>; link").
    const std::vector<std::int64_t> inside = plans_->at_cell(static_cast<std::int32_t>(x), static_cast<std::int32_t>(y));
    for (const wi::PlanRow& row : plans_->rows()) {
        if (std::abs(std::int64_t{row.anchor_x} - x) > 32 || std::abs(std::int64_t{row.anchor_y} - y) > 32 ||
            std::binary_search(inside.begin(), inside.end(), row.id)) {
            continue;
        }
        const wi::PlanPart* lk = plans_->link_of(row.id);
        if (lk == nullptr) {
            continue;
        }
        const double u = static_cast<double>(mx - (16 * std::int64_t{row.anchor_x} + 8));
        const double v = static_cast<double>(my - (16 * std::int64_t{row.anchor_y} + 8));
        const double reach = static_cast<double>(std::max<std::int64_t>(1, lk->width / 2) + 2) + 8.0;  // + half a cell
        bool close_by = false;
        for (std::size_t i = 0; i + 1 < lk->points.size() && !close_by; ++i) {
            const double ax = lk->points[i].u, ay = lk->points[i].v;
            const double dx = lk->points[i + 1].u - ax, dy = lk->points[i + 1].v - ay, l2 = dx * dx + dy * dy;
            const double f = l2 > 0.0 ? std::clamp(((u - ax) * dx + (v - ay) * dy) / l2, 0.0, 1.0) : 0.0;
            const double ex = ax + f * dx - u, ey = ay + f * dy - v;
            close_by = ex * ex + ey * ey <= reach * reach;
        }
        if (close_by) {
            text += "; plan: " + wi::plan_text(row, *plans_) + "; link";
        }
    }
    return to_godot(text);
}

godot::String ViewerModel::describe_marker(int64_t index) const {
    if (index < 0 || static_cast<std::size_t>(index) >= marker_order_.size() || !history_.loaded()) {
        return {};
    }
    const MarkerRef& ref = marker_order_[static_cast<std::size_t>(index)];
    const worldgen::inspect::YearMarkers& m = history_.markers();
    const worldgen::history::HistoryView& view = history_.history().view;
    using worldgen::history::EntityType;
    const auto sentence = [&view](int64_t event) -> std::string {
        try {
            return worldgen::history::render_event(view, event);
        } catch (const std::exception& e) {
            return std::string("(") + e.what() + ")";
        }
    };
    std::string text;
    if (ref.group) {  // P6-05 16
        return to_godot(history_.site_group_text(ref.index));
    }
    if (ref.derived) {  // P6-04 17
        return to_godot(history_.derived_site_text(history_.derived_sites()[ref.index]));
    }
    if (ref.focus) {  // P6-08a 19
        return to_godot(history_.focus_text(ref.mood_or_place));
    }
    if (ref.creature) {  // P6-08a 19
        return to_godot(history_.creature_text(ref.mood_or_place, true));
    }
    if (ref.type == MarkerType::pass) {
        const auto& p = m.passes[ref.index];
        const worldgen::inspect::MarkerIndex* index_ptr = history_.marker_index();
        int64_t col_dm = 0;
        int64_t kind = p.kind;
        if (index_ptr != nullptr) {
            for (const auto& row : index_ptr->passes()) {
                if (row.id == p.pass) {
                    col_dm = row.col_dm;
                    kind = row.kind;
                }
            }
        }
        // P1-07 4.3: a col height is a stored height (4 cm units above sea level).
        text = "pass " + std::to_string(p.pass) + ": " + (kind == 1 ? "lowered pass" : "natural gap") + ", col " +
               worldgen::inspect::height_text(col_dm) + " m";
    } else if (ref.type == MarkerType::site) {
        text = site_marker_text(history_, m.sites[ref.index]);
        text += history_.books_text(m.sites[ref.index].site);  // P6-06 12
        text += history_.quest_site_text(m.sites[ref.index].site);  // P6-07 14
    } else if (ref.type == MarkerType::artifact) {
        text = history_.artifact_text(m.artifacts[ref.index].artifact);  // P5-11 11.2 item 2
        text += history_.fallen_temple_text(m.artifacts[ref.index].artifact);  // P6-04a 16
    } else if (ref.type == MarkerType::place) {
        const auto& p = m.places[ref.index];
        text = "In " + std::to_string(history_.year()) + ":";
        for (const int64_t e : p.events) {
            text += " " + sentence(e);
        }
    } else {
        const auto& s = m.settlements[ref.index];
        const std::string* name = view.name(EntityType::settlement, s.settlement);
        text = name != nullptr ? *name : "settlement " + std::to_string(s.settlement);
        const std::string kind(worldgen::history::settlement_kind_word(s.kind));
        if (ref.type == MarkerType::standing) {
            text += ", " + kind + (s.capital ? " (capital)" : "");
            if (s.owner != 0) {
                const std::string* owner = view.name(EntityType::civilization, s.owner);
                text += " of " + (owner != nullptr ? *owner : "civilization " + std::to_string(s.owner));
            }
            text += ", " + std::string(worldgen::history::settlement_status_word(s.status)) + ", population " +
                    std::to_string(s.population) + " recorded in " + std::to_string(s.since) + ", founded in " +
                    std::to_string(s.founded);
            text += history_.warren_text(s.settlement);  // P5-07 11.2 item 4
            text += history_.hidden_cult_text(s.settlement);  // FA-02 13.4
            text += history_.guilds_text(s.settlement);       // FA-03 13.4
            text += history_.orders_text(s.settlement);       // FA-04 14.4
            text += history_.roads_text(s.settlement);        // P6-02 14.4
            text += history_.settlement_faith_text(s.settlement);  // P5-08: its shrines and temples
            text += history_.plundered_books_text(s.settlement);  // P6-06 12
            text += history_.quest_settlement_text(s.settlement);  // P6-07 14
        } else {
            // P5-06 25.1 (e): a status 3 entry of type faded is an old ruin.
            const char* word = ref.type != MarkerType::faded ? ", ruin of a "
                               : s.status == 4               ? ", faded ruin of a "
                                                             : ", old ruin of a ";
            text += std::string(word) + kind +
                    ", ruined in " + std::to_string(s.ruined_year);
            // P4-05 12.1 F6: a ruin with no ruin event says so.
            text += ": " + (s.ruin_event != 0 ? sentence(s.ruin_event) : std::string("cause not recorded"));
            // P6-04 17: the ruin's dungeon; P6-06a 4.1: books left in the ruin.
            // Both start with "; ", so the cause sentence loses its full stop
            // before them ("were lost; books: ...", not "were lost.; books").
            const std::string tail = history_.ruin_dungeon_text(s.settlement) + history_.left_books_text(s.settlement) +
                                     history_.quest_settlement_text(s.settlement);  // P6-07 14
            if (!tail.empty() && !text.empty() && text.back() == '.') {
                text.pop_back();
            }
            text += tail;
        }
    }
    return to_godot(text);
}

godot::Array ViewerModel::get_marker_legend() const {
    godot::Array out;
    if (!history_.markers_available() || !history_.markers_enabled()) {
        return out;
    }
    const auto row = [&out](const char* label, const char* glyph, int64_t colour) {
        godot::Dictionary r;
        r["label"] = label;
        r["glyph"] = glyph;
        godot::PackedInt32Array colours;
        if (colour >= 0) {
            colours.push_back(static_cast<int32_t>(colour));
        }
        r["colours"] = colours;
        out.push_back(r);
    };
    // P6-06a: the ground a route or land mark is drawn on in the map (the
    // map composite's lake water, or the water layer's land), which the key
    // list puts behind a swatch too dark to read on its panel.
    const auto ground = [&out](worldgen::inspect::Rgb colour) {
        godot::Dictionary last = out[out.size() - 1];
        last["ground"] = rgb_of(colour);
    };
    const worldgen::inspect::Rgb water = worldgen::inspect::water_colour(2);
    const worldgen::inspect::Rgb land = worldgen::inspect::water_colour(0);
    for (int64_t kind = 1; kind <= 5; ++kind) {
        const std::string word(worldgen::history::settlement_kind_word(kind));
        row(word.c_str(), word.c_str(), -1);
    }
    row("capital", "town capital", -1);
    row("declining", "village declining", -1);
    row("ruin", "ruin", -1);
    const worldgen::inspect::MarkerOptions& options = history_.marker_options();
    if (options.faded) {
        row("old ruin", "faded", -1);
    }
    if (options.events) {
        using worldgen::inspect::EventSymbol;
        using worldgen::inspect::event_symbol_colour;
        row("sack or capture", "ring", rgb_of(event_symbol_colour(EventSymbol::sack)));
        row("siege", "ring", rgb_of(event_symbol_colour(EventSymbol::siege)));
        row("battle", "ring", rgb_of(event_symbol_colour(EventSymbol::battle)));
        row("plague", "ring", rgb_of(event_symbol_colour(EventSymbol::plague)));
        row("any other event", "ring", rgb_of(event_symbol_colour(EventSymbol::plain)));
    }
    if (options.passes) {
        row("pass", "pass", -1);
    }
    if (options.sites) {
        row("mine", "mine", rgb_of(worldgen::inspect::MARKER_MINE));
        row("tower", "tower", rgb_of(worldgen::inspect::MARKER_TOWER));  // P5-06 11.4
        if (options.shrines) {  // P5-08 11.1
            row("shrine", "shrine", rgb_of(worldgen::inspect::MARKER_SHRINE));
        }
        if (options.temples) {
            row("temple", "temple", rgb_of(worldgen::inspect::MARKER_TEMPLE));
            row("hidden sanctum", "sanctum", rgb_of(worldgen::inspect::MARKER_SANCTUM));
        }
        if (options.guild_houses) {  // FA-03 13.4
            row("guild house", "guild house", rgb_of(worldgen::inspect::MARKER_GUILD_HOUSE));
        }
        if (options.order_seats) {  // FA-04 14.4
            row("order seat", "order seat", rgb_of(worldgen::inspect::MARKER_ORDER_SEAT));
        }
        if (options.harbours) {  // P6-02 14.4
            row("harbour", "harbour", rgb_of(worldgen::inspect::MARKER_HARBOUR));
            ground(water);  // P6-06a: drawn at its quay (contrast 2.0 or more on the panel: no ground shown)
        }
    }
    // P6-03 18: one row per route class whose box is on (a road's second
    // colour is its casing, drawn as the icon's ink).
    if (options.roads) {
        row("road", "road", rgb_of(worldgen::inspect::ROUTE_ROAD_CORE));
        godot::Dictionary last = out[out.size() - 1];
        godot::PackedInt32Array colours = last["colours"];
        colours.push_back(static_cast<int32_t>(rgb_of(worldgen::inspect::ROUTE_ROAD_EDGE)));
        last["colours"] = colours;
        ground(land);
    }
    if (options.roads && history_.has_ferry()) {  // P6-06a 2.9
        // r2 15.2: two cased road dashes on the lake (the key list draws its
        // own icon for this row; the casing is the second colour).
        row("ferry", "ferry", rgb_of(worldgen::inspect::ROUTE_ROAD_CORE));
        godot::Dictionary last = out[out.size() - 1];
        godot::PackedInt32Array colours = last["colours"];
        colours.push_back(static_cast<int32_t>(rgb_of(worldgen::inspect::ROUTE_BRIDGE_EDGE)));
        last["colours"] = colours;
        last["ground_always"] = true;
        ground(water);
    }
    if (options.trails) {
        row("trail", "trail", rgb_of(worldgen::inspect::ROUTE_TRAIL));
        ground(land);
    }
    if (options.sea_routes) {
        row("sea route", "sea route", rgb_of(worldgen::inspect::ROUTE_SEA));
        ground(water);
    }
    if (options.old_roads) {
        row("old road", "old road", rgb_of(worldgen::inspect::ROUTE_OLD_ROAD));
        ground(land);
    }
    // P6-04 17: the derived sites, each row while its box is on.
    if (options.battlefields) {
        row("battlefield", "battlefield", rgb_of(worldgen::inspect::MARKER_BATTLE));
    }
    if (options.tombs) {
        row("barrow", "barrow", rgb_of(worldgen::inspect::MARKER_BARROW));
        row("tomb", "tomb", rgb_of(worldgen::inspect::MARKER_TOMB));
        row("grave", "grave", rgb_of(worldgen::inspect::MARKER_TOMB));
    }
    if (options.dens) {  // P6-04a 16
        row("den", "den", rgb_of(worldgen::inspect::MARKER_DEN));
    }
    // P6-05 16: the land marks, a swatch of each kind's colour, and the old
    // mark (drawn at half strength) as a hatched swatch.
    if (options.land_marks && history_.land_mark_index() != nullptr && history_.land_mark_index()->has_marks()) {
        for (int kind = 1; kind <= 8; ++kind) {
            // P6-06a 15.1: the fill at its weight on the map's land, no ring.
            const std::string word(worldgen::inspect::land_mark_word(kind));
            const std::string label = word + " mark";
            row(label.c_str(), "land mark", rgb_of(worldgen::inspect::land_mark_pixel(land, kind, false, false)));
            ground(land);
        }
        row("old mark (1500 years or more)", "old mark",
            rgb_of(worldgen::inspect::land_mark_pixel(land, 5, true, false)));
        ground(land);
    }
    // P6-08a 19: the three moods (an edge tint on the map's land), the
    // blighted waste, the fae focus and the three tempers.
    if (options.moods && history_.land_mood_index() != nullptr && history_.land_mood_index()->has_moods()) {
        for (int mood = 1; mood <= 3; ++mood) {
            const std::string label = std::string(worldgen::inspect::mood_word(mood)) + " ground";
            row(label.c_str(), "land mark", rgb_of(mood_pixel(land, static_cast<std::uint8_t>(3 * mood))));  // r2: the edge ring
            ground(land);
        }
        row("blighted waste", "land mark", rgb_of(mood_pixel(land, 0x10U)));
        ground(land);
        row("fae focus", "focus", rgb_of(worldgen::inspect::MOOD_COLOUR_ENCHANTED));
    }
    if (options.creatures && history_.creature_index() != nullptr && history_.creature_index()->has_creatures()) {
        row("hostile creature", "creature", rgb_of(worldgen::inspect::CREATURE_HOSTILE));
        row("wary creature", "wary creature", rgb_of(worldgen::inspect::CREATURE_WARY));
        row("friendly creature", "friendly creature", rgb_of(worldgen::inspect::CREATURE_FRIENDLY));
        // r2 18: the star's outline is white (the key list draws ink in the
        // row's second colour).
        godot::Dictionary last = out[out.size() - 1];
        godot::PackedInt32Array colours = last["colours"];
        colours.push_back(static_cast<int32_t>(rgb_of(worldgen::inspect::CREATURE_FRIENDLY_OUTLINE)));
        last["colours"] = colours;
    }
    // P6-08 21 (L-P20): the plot fills of the plans, while the Plans box is
    // on and the world has plans.
    if (plans_shown_ && plans_ && plans_->has_plans()) {
        // P6-08b 8.2: the new part rows, then the plot rows (civic plots last).
        for (const worldgen::inspect::PlanLegendRow& r : worldgen::inspect::plan_legend()) {
            if (r.label == "lot row" || r.label == "access lane" || r.label == "tunnel" || r.label == "hall below" ||
                r.label == "below" || r.label == "arc" || r.label == "gallery" || r.label == "lots below" ||
                r.label == "terrace" || r.label == "trunk" || r.label == "tower" || r.label == "shop row" ||
                r.label == "link" || r.label == "steep ground" || r.label == "hill hold" || r.label == "mountain hold") {
                row(r.label.c_str(), "land mark", rgb_of(r.colour));
                ground(land);
            }
        }
        for (const worldgen::inspect::PlanLegendRow& r : worldgen::inspect::plan_plot_legend()) {
            // P6-08c: the plot `shrine` (24) would share its label with the
            // Shrines box's marker row, which M16 removes with that box; the
            // key names it `shrine plot` like `seat plot` and `temple plot`.
            const std::string label = r.label == "shrine" ? std::string("shrine plot") : r.label;
            row(label.c_str(), "land mark", rgb_of(r.colour));
            ground(land);
        }
    }
    if (options.artifacts) {  // P5-11 11.2 item 1
        row("artifact", "artifact", rgb_of(worldgen::inspect::MARKER_ARTIFACT));
    }
    return out;
}

int64_t ViewerModel::marker_legend_grey() {
    return LEGEND_GREY;
}

void ViewerModel::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::MethodInfo;
    using godot::PropertyInfo;
    using godot::Variant;

    ClassDB::bind_method(D_METHOD("open_world", "path"), &ViewerModel::open_world);
    ClassDB::bind_method(D_METHOD("close_world"), &ViewerModel::close_world);
    ClassDB::bind_method(D_METHOD("has_world"), &ViewerModel::has_world);
    ClassDB::bind_method(D_METHOD("get_world_path"), &ViewerModel::get_world_path);
    ClassDB::bind_method(D_METHOD("get_error_code"), &ViewerModel::get_error_code);
    ClassDB::bind_method(D_METHOD("get_error_message"), &ViewerModel::get_error_message);
    ClassDB::bind_method(D_METHOD("get_meta_entries"), &ViewerModel::get_meta_entries);
    ClassDB::bind_method(D_METHOD("get_layer_count"), &ViewerModel::get_layer_count);
    ClassDB::bind_method(D_METHOD("get_composite_count"), &ViewerModel::get_composite_count);
    ClassDB::bind_method(D_METHOD("get_view_count"), &ViewerModel::get_view_count);
    ClassDB::bind_method(D_METHOD("get_view_info", "index"), &ViewerModel::get_view_info);
    ClassDB::bind_method(D_METHOD("select_view", "index"), &ViewerModel::select_view);
    ClassDB::bind_method(D_METHOD("get_selected_view"), &ViewerModel::get_selected_view);
    ClassDB::bind_method(D_METHOD("get_view_image", "index"), &ViewerModel::get_view_image);
    ClassDB::bind_method(D_METHOD("get_layer", "index"), &ViewerModel::get_layer);
    ClassDB::bind_method(D_METHOD("get_cell_text", "x", "y"), &ViewerModel::get_cell_text);
    ClassDB::bind_method(D_METHOD("describe_cell", "x", "y"), &ViewerModel::describe_cell);
    ClassDB::bind_method(D_METHOD("get_legend"), &ViewerModel::get_legend);
    ClassDB::bind_method(D_METHOD("get_legend_title"), &ViewerModel::get_legend_title);
    ClassDB::bind_method(D_METHOD("get_world"), &ViewerModel::get_world);
    ClassDB::bind_method(D_METHOD("get_history_status"), &ViewerModel::get_history_status);
    ClassDB::bind_method(D_METHOD("has_history"), &ViewerModel::has_history);
    ClassDB::bind_method(D_METHOD("get_history_error_code"), &ViewerModel::get_history_error_code);
    ClassDB::bind_method(D_METHOD("get_history_error_message"), &ViewerModel::get_history_error_message);
    ClassDB::bind_method(D_METHOD("get_end_year"), &ViewerModel::get_end_year);
    ClassDB::bind_method(D_METHOD("get_year"), &ViewerModel::get_year);
    ClassDB::bind_method(D_METHOD("set_year", "year"), &ViewerModel::set_year);
    ClassDB::bind_method(D_METHOD("step_year", "delta"), &ViewerModel::step_year);
    ClassDB::bind_method(D_METHOD("step_event", "direction"), &ViewerModel::step_event);
    ClassDB::bind_method(D_METHOD("step_holder_change", "direction"), &ViewerModel::step_holder_change);
    ClassDB::bind_method(D_METHOD("has_previous_event"), &ViewerModel::has_previous_event);
    ClassDB::bind_method(D_METHOD("has_next_event"), &ViewerModel::has_next_event);
    ClassDB::bind_method(D_METHOD("has_previous_change"), &ViewerModel::has_previous_change);
    ClassDB::bind_method(D_METHOD("has_next_change"), &ViewerModel::has_next_change);
    ClassDB::bind_method(D_METHOD("get_year_info"), &ViewerModel::get_year_info);
    ClassDB::bind_method(D_METHOD("get_year_marks"), &ViewerModel::get_year_marks);
    ClassDB::bind_method(D_METHOD("get_region_holding", "region"), &ViewerModel::get_region_holding);
    ClassDB::bind_method(D_METHOD("get_civilization_info", "civilization"), &ViewerModel::get_civilization_info);
    ClassDB::bind_method(D_METHOD("get_civilizations_alive"), &ViewerModel::get_civilizations_alive);
    ClassDB::bind_method(D_METHOD("get_territory_view"), &ViewerModel::get_territory_view);
    ClassDB::bind_method(D_METHOD("get_markers_available"), &ViewerModel::get_markers_available);
    ClassDB::bind_method(D_METHOD("get_markers_error_code"), &ViewerModel::get_markers_error_code);
    ClassDB::bind_method(D_METHOD("get_markers_error_message"), &ViewerModel::get_markers_error_message);
    ClassDB::bind_method(D_METHOD("get_markers_enabled"), &ViewerModel::get_markers_enabled);
    ClassDB::bind_method(D_METHOD("set_markers_enabled", "on"), &ViewerModel::set_markers_enabled);
    ClassDB::bind_method(D_METHOD("get_marker_option", "name"), &ViewerModel::get_marker_option);
    ClassDB::bind_method(D_METHOD("set_marker_option", "name", "on"), &ViewerModel::set_marker_option);
    ClassDB::bind_method(D_METHOD("get_markers"), &ViewerModel::get_markers);
    ClassDB::bind_method(D_METHOD("get_marker_glyph", "name"), &ViewerModel::get_marker_glyph);
    ClassDB::bind_method(D_METHOD("describe_marker", "index"), &ViewerModel::describe_marker);
    ClassDB::bind_method(D_METHOD("describe_land_marks", "x", "y"), &ViewerModel::describe_land_marks);
    ClassDB::bind_method(D_METHOD("describe_land_moods", "x", "y"), &ViewerModel::describe_land_moods);
    ClassDB::bind_method(D_METHOD("describe_rock", "x", "y"), &ViewerModel::describe_rock);
    ClassDB::bind_method(D_METHOD("describe_plans", "x", "y"), &ViewerModel::describe_plans);
    ClassDB::bind_method(D_METHOD("get_marker_legend"), &ViewerModel::get_marker_legend);

    ADD_SIGNAL(MethodInfo("world_opened", PropertyInfo(Variant::STRING, "path")));
    ADD_SIGNAL(MethodInfo("world_open_failed", PropertyInfo(Variant::STRING, "path"),
                          PropertyInfo(Variant::STRING, "code"), PropertyInfo(Variant::STRING, "message")));
    ADD_SIGNAL(MethodInfo("world_closed"));
    ADD_SIGNAL(MethodInfo("view_selected", PropertyInfo(Variant::INT, "index")));
    ADD_SIGNAL(MethodInfo("view_failed", PropertyInfo(Variant::INT, "index"), PropertyInfo(Variant::STRING, "code"),
                          PropertyInfo(Variant::STRING, "message")));
    ADD_SIGNAL(MethodInfo("year_changed", PropertyInfo(Variant::INT, "year")));
    ADD_SIGNAL(MethodInfo("view_image_changed", PropertyInfo(Variant::INT, "index")));
    ADD_SIGNAL(MethodInfo("markers_changed"));
    ADD_SIGNAL(MethodInfo("matter_lines_changed"));  // P6-09b 18: a lesser matter's block shown or folded
    ADD_SIGNAL(MethodInfo("land_marks_changed"));  // P6-05 16: history_state().mark_cells() changed
    ADD_SIGNAL(MethodInfo("routes_changed"));  // P6-03 18: history_state().route_cells() changed
    bind_browser_methods();
    bind_playback_methods();
}

}  // namespace unmapped
