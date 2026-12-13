#include "terrain/look.hpp"

#include <algorithm>
#include <cmath>

#include "terrain/ground.hpp"

namespace unmapped::terrain {

std::optional<Look> parse_look_v3d03(std::string_view list) {
    if (list == "all") {
        return Look{false, false, false, false, false};
    }
    Look look;
    std::size_t start = 0;
    while (true) {
        const std::size_t comma = list.find(',', start);
        const std::string_view item = list.substr(start, comma == std::string_view::npos ? std::string_view::npos : comma - start);
        if (item == "rock") {
            look.rock = false;
        } else if (item == "light") {
            look.light = false;
        } else if (item == "snow") {
            look.snow = false;
        } else if (item == "shrubs") {
            look.shrubs = false;
        } else if (item == "sea") {
            look.sea = false;
        } else {
            return std::nullopt;  // empty, unknown, or a trailing comma
        }
        if (comma == std::string_view::npos) {
            return look;
        }
        start = comma + 1;
    }
}

std::string restored_items(const Look& look) {
    std::string out;
    auto add = [&out](bool restored, const char* name) {
        if (restored) {
            out += out.empty() ? "" : ", ";
            out += name;
        }
    };
    add(!look.rock, "rock");
    add(!look.light, "light");
    add(!look.snow, "snow");
    add(!look.shrubs, "shrubs");
    add(!look.sea, "sea");
    return out;
}

std::optional<Look7> parse_look_v3d06(std::string_view list) {
    if (list == "all") {
        return Look7{false, false, false, false, false};
    }
    Look7 look;
    std::size_t start = 0;
    while (true) {
        const std::size_t comma = list.find(',', start);
        const std::string_view item = list.substr(start, comma == std::string_view::npos ? std::string_view::npos : comma - start);
        if (item == "light") {
            look.light = false;
        } else if (item == "shadows") {
            look.shadows = false;
        } else if (item == "ao") {
            look.ao = false;
        } else if (item == "macro") {
            look.macro = false;
        } else if (item == "projection") {
            look.projection = false;
        } else {
            return std::nullopt;  // empty, unknown, or a trailing comma
        }
        if (comma == std::string_view::npos) {
            return look;
        }
        start = comma + 1;
    }
}

std::optional<Look8> parse_look_v3d07(std::string_view list) {
    if (list == "all") {
        return Look8{false, false, false, false, false};
    }
    Look8 look;
    std::size_t start = 0;
    while (true) {
        const std::size_t comma = list.find(',', start);
        const std::string_view item = list.substr(start, comma == std::string_view::npos ? std::string_view::npos : comma - start);
        if (item == "models") {
            look.models = false;
        } else if (item == "cover") {
            look.cover = false;
        } else if (item == "veg-shadows") {
            look.veg_shadows = false;
        } else if (item == "fog") {
            look.fog = false;
        } else if (item == "grade") {
            look.grade = false;
        } else {
            return std::nullopt;
        }
        if (comma == std::string_view::npos) {
            return look;
        }
        start = comma + 1;
    }
}

std::string restored_items_v3d07(const Look8& look) {
    std::string out;
    auto add = [&out](bool restored, const char* name) {
        if (restored) {
            out += out.empty() ? "" : ", ";
            out += name;
        }
    };
    add(!look.models, "models");
    add(!look.cover, "cover");
    add(!look.veg_shadows, "veg-shadows");
    add(!look.fog, "fog");
    add(!look.grade, "grade");
    return out;
}

std::string restored_items_v3d06(const Look7& look) {
    std::string out;
    auto add = [&out](bool restored, const char* name) {
        if (restored) {
            out += out.empty() ? "" : ", ";
            out += name;
        }
    };
    add(!look.light, "light");
    add(!look.shadows, "shadows");
    add(!look.ao, "ao");
    add(!look.macro, "macro");
    add(!look.projection, "projection");
    return out;
}

std::array<float, 3> sun_direction(float azimuth_deg, float elevation_deg) {
    constexpr double DEG = 3.14159265358979323846 / 180.0;
    const double a = static_cast<double>(azimuth_deg) * DEG;
    const double e = static_cast<double>(elevation_deg) * DEG;
    return {static_cast<float>(-std::cos(e) * std::sin(a)), static_cast<float>(-std::sin(e)),
            static_cast<float>(std::cos(e) * std::cos(a))};
}

float card_backlit_factor(float dx, float dz, const std::array<float, 3>& sun_toward) noexcept {
    const float lt = std::sqrt(dx * dx + dz * dz);
    const float ls = std::sqrt(sun_toward[0] * sun_toward[0] + sun_toward[2] * sun_toward[2]);
    if (lt <= 0.01f || ls <= 0.01f) {
        return 1.0f;
    }
    return 1.0f - IMPOSTOR_BACKLIT_DIM * std::max(0.0f, (dx * sun_toward[0] + dz * sun_toward[2]) / (lt * ls));
}

PeakView peak_view(const Layout& layout, std::span<const std::int16_t> elevation, const GroundCells& cells) {
    const int n = layout.n;
    const std::size_t total = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    PeakView view;
    view.x = n / 2;
    view.y = n / 2;
    view.cam_x = n / 2;
    view.cam_y = n / 2;
    if (elevation.size() != total || cells.type.size() != total || cells.painted.size() != total) {
        return view;
    }
    int best = 0;
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            const std::size_t k = static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x);
            const std::uint8_t t = cells.type[k];
            if (t < 1 || t > 10 || cells.painted[k] > 0) {
                continue;
            }
            // Row-major order: a strictly larger value wins, so ties go to the
            // smaller row, then the smaller column.
            if (!view.found || elevation[k] > best) {
                best = elevation[k];
                view.x = x;
                view.y = y;
                view.found = true;
            }
        }
    }
    if (view.found) {
        view.cam_x = view.x;
        view.cam_y = std::min(n - 1, view.y + PEAK_VIEW_ROWS);
    }
    return view;
}


std::optional<Look9> parse_look_v3d08(std::string_view list) {
    if (list == "all") {
        return Look9{false, false, false, false};
    }
    Look9 look;
    std::size_t start = 0;
    while (true) {
        const std::size_t comma = list.find(',', start);
        const std::string_view item = list.substr(start, comma == std::string_view::npos ? std::string_view::npos : comma - start);
        if (item == "species") {
            look.species = false;
        } else if (item == "cover") {
            look.cover = false;
        } else if (item == "corruption") {
            look.corruption = false;
        } else if (item == "far") {
            look.far = false;
        } else {
            return std::nullopt;
        }
        if (comma == std::string_view::npos) {
            return look;
        }
        start = comma + 1;
    }
}

std::string restored_items_v3d08(const Look9& look) {
    std::string out;
    const auto add = [&out](bool restored, const char* name) {
        if (restored) {
            out += out.empty() ? "" : ", ";
            out += name;
        }
    };
    add(!look.species, "species");
    add(!look.cover, "cover");
    add(!look.corruption, "corruption");
    add(!look.far, "far");
    return out;
}

Look9 look9_after(const Look9& look9, const Look8& look8) noexcept {
    const bool v3d07_all = !look8.models && !look8.cover && !look8.veg_shadows && !look8.fog && !look8.grade;
    return v3d07_all ? Look9{false, false, false, false} : look9;
}

std::optional<bool> parse_corruption(std::string_view v) {
    if (v == "on") {
        return true;
    }
    if (v == "off") {
        return false;
    }
    return std::nullopt;
}

std::string start_options_refusal(bool at, bool at_forest, bool at_marker, bool at_wood, bool at_corruption) {
    if (at_wood && at_corruption) {
        return "--at-wood cannot be combined with --at-corruption";
    }
    const char* which = at_wood ? "--at-wood" : at_corruption ? "--at-corruption" : nullptr;
    if (which != nullptr && (at || at_forest || at_marker)) {
        return std::string(which) + " cannot be combined with --at, --at-forest or --at-marker";
    }
    return {};
}

}  // namespace unmapped::terrain
