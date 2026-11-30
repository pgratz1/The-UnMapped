#pragma once

// Pointing at things in the 3D terrain preview (V3D-08 controls, Paul
// 2026-11-29): while the right mouse button is held the cursor is free, and a
// left click shows what is under it in the HUD. Plain C++, no Godot types:
// the ray's ground hit from the height data, the first upright cylinder a ray
// enters (markers and model instances, from the deterministic placement; no
// physics bodies), and the mouse state of the fly camera. TerrainPreview
// (terrain_preview_pick.cpp) builds the candidates and the text; the unit
// tests (gdext/tests/pick_test.cpp) use this file without Godot.

#include <array>
#include <cstddef>
#include <functional>
#include <optional>
#include <span>
#include <string>

namespace unmapped::terrain {

struct PickRay {
    std::array<double, 3> origin{};
    std::array<double, 3> dir{0.0, -1.0, 0.0};  // unit length
};

// The first t >= 0 at which the ray is at or below ground(X, Z): marched in
// steps of PICK_STEP_M to max_t, then bisected to 1 cm. nullopt: no hit.
inline constexpr double PICK_STEP_M = 1.0;
[[nodiscard]] std::optional<double> pick_ground(const PickRay& ray, const std::function<double(double, double)>& ground,
                                                double max_t);

// An upright cylinder from y0 to y1 around (x, z).
struct PickCylinder {
    double x = 0.0;
    double z = 0.0;
    double y0 = 0.0;
    double y1 = 0.0;
    double radius = 0.0;
};
// The t at which the ray first meets the cylinder (its side or a cap; 0 when
// the origin is inside), or nullopt.
[[nodiscard]] std::optional<double> ray_cylinder(const PickRay& ray, const PickCylinder& c);
// The cylinder met first within max_t (ties the smaller index), and its t.
struct PickHit {
    std::size_t index = 0;
    double t = 0.0;
};
[[nodiscard]] std::optional<PickHit> pick_first(const PickRay& ray, std::span<const PickCylinder> items, double max_t);

// The words of ground ids 0 to 16 (ground.hpp's GroundType).
[[nodiscard]] const char* ground_type_word(int id) noexcept;

// --- Mouse (Paul, 2026-11-29) --------------------------------------------------------------

// Mouse look is the default: the cursor is captured while the preview has
// focus and moving the mouse turns the view. Escape frees it (UI such as
// "Open world..." can then be used), a left click in the view captures it
// again. Holding the right button frees it for pointing; a left click then
// picks. Releasing the right button captures it again.
struct MouseState {
    bool captured = false;
    bool pointing = false;
};
enum class MouseEvent { focus_in, focus_out, escape, left_click, right_down, right_up };
// The state at start: captured when the preview is interactive (not a
// screenshot, bench or check run) and has focus.
[[nodiscard]] MouseState mouse_start(bool interactive, bool focused) noexcept;
[[nodiscard]] MouseState mouse_next(MouseState state, MouseEvent event, bool interactive) noexcept;
// Whether a left click picks (true) rather than captures.
[[nodiscard]] bool click_picks(MouseState state) noexcept;

}  // namespace unmapped::terrain
