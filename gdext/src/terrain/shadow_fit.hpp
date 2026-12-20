#pragma once

// Spec V3D-14 6.13: the directional shadow's grid far from the origin. Plain
// C++ (no Godot types), so the unit tests (gdext-terrain-tests) link it
// without Godot. The scene side is TerrainPreview::shadow_roll_frame
// (terrain_preview_atmosphere.cpp).
//
// Godot 4.7 fits each split of a directional shadow in world-space float32
// (RendererSceneCull::_light_instance_setup_directional_shadow): the split's
// radius r comes from frustum corners about 10 km from the origin, so its
// last bits change with every sub-millimetre head move, and the map's origin
// is snapped to unit = 4 r / size measured from the world origin along the
// light's x and y axes. A world point at distance a along an axis lies at
// a / unit grid units; a relative change e of unit moves the grid under it by
// a e / unit, which at a = 10 km is a random fraction of a texel every frame.
// The light's roll about its own axis is free: rolled so that its y axis (the
// coarse one: two splits share the atlas height) is square to the head's
// position, that axis's grid stays still; the x axis cannot be helped this
// way (only a floating origin or an engine patch can), so its texel is made
// small instead (the vr quality's atlas, perf.cpp).

#include <array>

namespace unmapped::terrain {

using Vec3d = std::array<double, 3>;

// Hold the roll while the head stays within this distance (m) of the plane
// through the origin square to the rolled y axis; past it the light is rolled
// again (one picture of re-drawn shadows, every SHADOW_ROLL_HOLD_M or more of
// sideways walking; at 64 m and 10 km out the y grid moves at most 0.006 of a
// texel a frame against a random 0 to 0.5 without the roll).
inline constexpr double SHADOW_ROLL_HOLD_M = 64.0;

// The roll (radians, about the light's own z axis: x' = cos x + sin y,
// y' = -sin x + cos y) that puts the head on the plane square to y'. x and y
// are the unrolled light's axes (orthonormal, square to its direction).
[[nodiscard]] double shadow_roll_for(const Vec3d& x_axis, const Vec3d& y_axis, const Vec3d& head) noexcept;

// The roll to use this frame: `current` while |y' . head| <= hold_m, else
// shadow_roll_for. A changed light direction (a time step) is a new basis,
// so the caller passes has_current false and the roll is computed afresh.
[[nodiscard]] double shadow_roll_next(const Vec3d& x_axis, const Vec3d& y_axis, const Vec3d& head, bool has_current, double current,
                                      double hold_m = SHADOW_ROLL_HOLD_M) noexcept;

// Godot 4.7's fit of one split in float32 (for the tests and the
// measurements of 6.13): the camera at `eye` looking along heading/pitch
// (degrees; heading 0 north (-Z), 90 east), a symmetric perspective of
// `fov_deg` (both ways), the split from near_m to far_m, the light's x and y
// axes, an atlas of `atlas` texels with two splits (a split is atlas by
// atlas/2). Returns the snapped map origin and the texel size along x and y.
struct ShadowGrid {
    float x_min = 0.0f, y_min = 0.0f;
    float texel_x = 0.0f, texel_y = 0.0f;
};
[[nodiscard]] ShadowGrid godot_split_fit(const Vec3d& eye, double heading_deg, double pitch_deg, double fov_deg, double near_m, double far_m,
                                         const Vec3d& x_axis, const Vec3d& y_axis, int atlas) noexcept;

// How far the grid moved under the world point p between two fits, in
// texels along x (index 0) and y (index 1), each wrapped to [0, 0.5].
[[nodiscard]] std::array<double, 2> shadow_grid_move(const ShadowGrid& a, const ShadowGrid& b, const Vec3d& x_axis, const Vec3d& y_axis,
                                                     const Vec3d& p) noexcept;

// The light's unrolled axes for a light shining along `dir` (toward the
// ground), as Godot's Basis::looking_at(dir, up +Y) gives them.
struct LightAxes {
    Vec3d x{}, y{}, z{};
};
[[nodiscard]] LightAxes light_axes(const Vec3d& dir) noexcept;

// The axes rolled by `roll` radians about z.
[[nodiscard]] LightAxes rolled(const LightAxes& a, double roll) noexcept;

}  // namespace unmapped::terrain
