// V3D-16 part 9 (spec docs/specs/v3d-16-frame-cost.md 6.9): the LOD study,
// a measuring aid. One model stands alone in front of the camera at the
// distance of a LOD switch and is drawn as LOD 0, LOD 1 and its impostor
// card in turn; each picture is compared with the same view without the
// model, which gives the model's pixels exactly. Plain C++: the distances,
// the scales that force a state, the pixel measure and the table's lines.
// The engine side is terrain_preview_study.cpp (UNMAPPED_LOD_STUDY).

#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>

namespace unmapped::terrain {

// A pixel rectangle, both ends inclusive; empty when x1 < x0.
struct StudyRect {
    int x0 = 0, y0 = 0, x1 = -1, y1 = -1;
    [[nodiscard]] bool empty() const noexcept { return x1 < x0 || y1 < y0; }
    [[nodiscard]] std::uint64_t pixels() const noexcept {
        return empty() ? 0 : static_cast<std::uint64_t>(x1 - x0 + 1) * static_cast<std::uint64_t>(y1 - y0 + 1);
    }
    [[nodiscard]] bool operator==(const StudyRect&) const noexcept = default;
};

// What one picture holds of the model: `box` is the box of every pixel that
// differs from the reference, `total` their count; `covered` those inside
// the rectangle asked for, with the sums of their linear luminance (Rec. 709
// of the sRGB-decoded bytes) and linear red, green and blue.
struct StudyMeasure {
    StudyRect box;
    std::uint64_t total = 0;
    std::uint64_t covered = 0;
    double luma = 0.0;
    std::array<double, 3> rgb{};
};

// A pixel is the model's when any of its red, green and blue bytes differs
// from the reference's by more than `threshold`. Both pictures are RGBA8,
// w x h; `rect` (clipped to the picture) limits `covered` and the sums, a
// null rect means the whole picture. A size that does not fit gives an
// empty measure.
[[nodiscard]] StudyMeasure study_measure(std::span<const std::uint8_t> reference, std::span<const std::uint8_t> shot, int w, int h,
                                         const StudyRect* rect, int threshold = 3);

// The crown's rectangle: LOD 0's box less its lower part, the upper
// `upper_per_mille` of its rows (the trunk below the crown is left out).
[[nodiscard]] StudyRect study_crown_rect(const StudyRect& lod0_box, int upper_per_mille) noexcept;
inline constexpr int STUDY_CROWN_PER_MILLE = 700;

// States: 0 LOD 0, 1 LOD 1, 2 the impostor card.
inline constexpr int STUDY_STATES = 3;
// The values of the two global scales (unmapped_lod_scale and
// unmapped_impostor_scale) under which the shaders draw one state whole at
// `distance_m`, whatever the instance's spread: LOD 0 with both far out,
// LOD 1 with the first switch at the viewer and the second far out, the
// card with its own switch (`impostor_in_m`, at scale 1) at half the distance
// and its far side, which goes by the LOD scale, far out. The study shows
// one state's node at a time, so a state's scales need not hide the others.
struct StudyScales {
    float lod = 1.0f;
    float impostor = 1.0f;
};
[[nodiscard]] StudyScales study_scales(int state, float distance_m, float impostor_in_m) noexcept;

// The four distances a slot's model is measured at: the LOD 0 to LOD 1
// switch and the LOD 1 to impostor switch of quality `vr` (--lod-scale 500,
// --impostor-scale 800) and of --vr-lean (350, 600), in this order:
// near vr, near lean, far vr, far lean.
struct StudyStop {
    float distance_m = 0.0f;
    bool far = false;   // the impostor's switch
    bool lean = false;  // --vr-lean's scales
};
[[nodiscard]] std::array<StudyStop, 4> study_stops(int slot) noexcept;

// The table: one line per picture.
struct StudyRow {
    std::string asset;
    int slot = 0, variant = 0;
    int heading_deg = 0;
    StudyStop stop;
    int state = 0;
    StudyRect rect;  // the crown's rectangle (LOD 0's at this view)
    StudyMeasure m;
};
[[nodiscard]] std::string study_header();
[[nodiscard]] std::string study_line(const StudyRow& row);

}  // namespace unmapped::terrain
