// V3D-16 part 9: the LOD study's plain C++ (lod_study.hpp).

#include "terrain/lod_study.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "terrain/frame_cost.hpp"
#include "terrain/perf.hpp"
#include "terrain/species.hpp"

namespace unmapped::terrain {

namespace {

// sRGB byte to linear, as a table.
const std::array<double, 256>& linear_table() {
    static const std::array<double, 256> table = [] {
        std::array<double, 256> t{};
        for (std::size_t i = 0; i < t.size(); ++i) {
            const double c = static_cast<double>(i) / 255.0;
            t[i] = c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
        }
        return t;
    }();
    return table;
}

}  // namespace

StudyMeasure study_measure(std::span<const std::uint8_t> reference, std::span<const std::uint8_t> shot, int w, int h,
                           const StudyRect* rect, int threshold) {
    StudyMeasure m;
    if (w <= 0 || h <= 0) {
        return m;
    }
    const std::size_t n = 4 * static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
    if (reference.size() != n || shot.size() != n) {
        return m;
    }
    StudyRect r{0, 0, w - 1, h - 1};
    if (rect != nullptr) {
        r = StudyRect{std::max(rect->x0, 0), std::max(rect->y0, 0), std::min(rect->x1, w - 1), std::min(rect->y1, h - 1)};
    }
    const std::array<double, 256>& lin = linear_table();
    int bx0 = w, by0 = h, bx1 = -1, by1 = -1;
    for (int y = 0; y < h; ++y) {
        const std::size_t row = 4 * static_cast<std::size_t>(y) * static_cast<std::size_t>(w);
        const bool in_rows = y >= r.y0 && y <= r.y1;
        for (int x = 0; x < w; ++x) {
            const std::size_t i = row + 4 * static_cast<std::size_t>(x);
            const int d = std::max({std::abs(static_cast<int>(shot[i]) - static_cast<int>(reference[i])),
                                    std::abs(static_cast<int>(shot[i + 1]) - static_cast<int>(reference[i + 1])),
                                    std::abs(static_cast<int>(shot[i + 2]) - static_cast<int>(reference[i + 2]))});
            if (d <= threshold) {
                continue;
            }
            ++m.total;
            bx0 = std::min(bx0, x);
            bx1 = std::max(bx1, x);
            by0 = std::min(by0, y);
            by1 = std::max(by1, y);
            if (in_rows && x >= r.x0 && x <= r.x1) {
                ++m.covered;
                const double cr = lin[shot[i]];
                const double cg = lin[shot[i + 1]];
                const double cb = lin[shot[i + 2]];
                m.rgb[0] += cr;
                m.rgb[1] += cg;
                m.rgb[2] += cb;
                m.luma += 0.2126 * cr + 0.7152 * cg + 0.0722 * cb;
            }
        }
    }
    if (m.total > 0) {
        m.box = StudyRect{bx0, by0, bx1, by1};
    }
    return m;
}

StudyRect study_crown_rect(const StudyRect& lod0_box, int upper_per_mille) noexcept {
    if (lod0_box.empty()) {
        return lod0_box;
    }
    const int rows = lod0_box.y1 - lod0_box.y0 + 1;
    const int keep = std::clamp(static_cast<int>((static_cast<std::int64_t>(rows) * upper_per_mille + 500) / 1000), 1, rows);
    return StudyRect{lod0_box.x0, lod0_box.y0, lod0_box.x1, lod0_box.y0 + keep - 1};  // row 0 is the picture's top
}

StudyScales study_scales(int state, float distance_m, float impostor_in_m) noexcept {
    // The shaders fade over lod_soft about a switch scaled by the instance's
    // spread (both well under a factor of two), so a factor of 1,000 either
    // way and a card switch at half the distance leave every state whole.
    switch (state) {
        case 0:
            return StudyScales{1000.0f, 1000.0f};
        case 1:
            return StudyScales{0.001f, 1000.0f};
        default:
            // The card's far side goes by the LOD scale (its switch to the last LOD).
            return StudyScales{1000.0f, impostor_in_m > 0.0f ? 0.5f * distance_m / impostor_in_m : 0.001f};
    }
}

std::array<StudyStop, 4> study_stops(int slot) noexcept {
    const float near_m = lod_switch(slot, 0)[1];
    const float far_m = lod_switch(slot, 1)[1];
    const QualitySettings vr = quality_settings(Quality::vr);
    const auto pm = [](int v) { return static_cast<float>(v) / 1000.0f; };
    return {StudyStop{near_m * pm(vr.lod_scale), false, false}, StudyStop{near_m * pm(LEAN_LOD_SCALE), false, true},
            StudyStop{far_m * pm(vr.impostor_scale), true, false}, StudyStop{far_m * pm(LEAN_IMPOSTOR_SCALE), true, true}};
}

std::string study_header() {
    return "asset\tslot\tvariant\theading\tdistance_m\tset\tswitch\tstate\tbox_x0\tbox_y0\tbox_x1\tbox_y1\ttotal_px\trect_px\tcrown_px\t"
           "coverage\tluma\tred\tgreen\tblue\n";
}

std::string study_line(const StudyRow& row) {
    static constexpr std::array<const char*, STUDY_STATES> NAMES = {"lod0", "lod1", "impostor"};
    const double n = row.m.covered > 0 ? static_cast<double>(row.m.covered) : 1.0;
    const std::uint64_t rect_px = row.rect.pixels();
    char buf[512];
    std::snprintf(buf, sizeof buf, "%s\t%d\t%d\t%d\t%.2f\t%s\t%s\t%s\t%d\t%d\t%d\t%d\t%llu\t%llu\t%llu\t%.5f\t%.5f\t%.5f\t%.5f\t%.5f\n",
                  row.asset.c_str(), row.slot, row.variant, row.heading_deg, static_cast<double>(row.stop.distance_m),
                  row.stop.lean ? "lean" : "vr", row.stop.far ? "far" : "near", NAMES[static_cast<std::size_t>(std::clamp(row.state, 0, 2))],
                  row.m.box.x0, row.m.box.y0, row.m.box.x1, row.m.box.y1, static_cast<unsigned long long>(row.m.total),
                  static_cast<unsigned long long>(rect_px), static_cast<unsigned long long>(row.m.covered),
                  rect_px > 0 ? static_cast<double>(row.m.covered) / static_cast<double>(rect_px) : 0.0, row.m.luma / n, row.m.rgb[0] / n,
                  row.m.rgb[1] / n, row.m.rgb[2] / n);
    return buf;
}

}  // namespace unmapped::terrain
