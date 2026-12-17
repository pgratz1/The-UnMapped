#pragma once

// V3D-15 6: collision of the flat walk (docs/specs/v3d-15-flat-walk.md).
//
// Plain C++, no Godot types. Obstacles are shapes in the horizontal plane:
// a circle per tree stem, a boulder's footprint (16 radii, as
// rock_footprint.hpp) and a crag piece's base rectangle. They are kept per
// collision cell (the 16 m terrain cell); a query at a point reads only that
// point's cell list (6.2). resolve moves the player's feet from p towards q
// without ending inside a shape or climbing more than STEP_UP_M (6.3);
// nearest_free finds a free place near a start inside a shape. The scene
// (terrain_preview_walk.cpp) builds the cell lists from the placement data
// (6.4); the unit tests (gdext/tests/walk_collide_test.cpp) use this file
// alone. Every quantity is a viewer-side double; nothing reaches a world file.

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <vector>

namespace unmapped::terrain {

inline constexpr double PLAYER_R = 0.3;          // the player's radius, m
inline constexpr double STEP_UP_M = 0.6;         // the largest rise of one substep on foot
inline constexpr double CELL_LIST_MARGIN_M = 0.5; // a cell's list reaches this beyond PLAYER_R (6.2)
inline constexpr double PUSH_EPS_M = 0.001;      // a push ends this far outside the widened outline
inline constexpr int FREE_RINGS = 80;            // nearest_free: 0.25 m rings to 20 m
inline constexpr double FREE_RING_M = 0.25;
inline constexpr int FREE_DIRS = 16;
// 6.1's blocking rules.
inline constexpr double BOULDER_BLOCK_D_M = 0.8;  // settled boulders of this diameter or more
// The tree circle radius (6.4): trunk_r, else this share of the stem's
// median foot distance; both clamped.
inline constexpr double STEM_MEDIAN_SHARE = 0.6;
inline constexpr double STEM_R_MIN_M = 0.08;
inline constexpr double STEM_R_MAX_M = 0.6;

struct WalkVec2 {
    double x = 0.0f;
    double z = 0.0f;
};

// What a shape stands for (the "moved out of a <what>" line).
enum class ObstacleWhat : std::uint8_t { tree, boulder, rock };
[[nodiscard]] const char* obstacle_word(ObstacleWhat what) noexcept;

struct Shape {
    enum class Kind : std::uint8_t { circle, footprint, rect };
    Kind kind = Kind::circle;
    ObstacleWhat what = ObstacleWhat::tree;
    double x = 0.0f;   // circle and footprint centre; rectangle centre
    double z = 0.0f;
    double r = 0.0f;   // circle radius; footprint: the largest radius; rectangle: unused
    std::array<double, 16> fr{};  // footprint radii, direction centres at -pi + (k + 0.5) 2 pi / 16 (footprint_covers)
    double ux = 1.0f, uz = 0.0f;  // rectangle: first axis (unit); the second is (-uz, ux)
    double hu = 0.0f, hv = 0.0f;  // rectangle half extents
    double ox = 0.0f, oz = 0.0f;  // the owner's origin (a tree's instance, a boulder's or piece's centre)
    [[nodiscard]] static Shape circle(double x, double z, double r, ObstacleWhat what = ObstacleWhat::tree);
    [[nodiscard]] static Shape footprint(double x, double z, const std::array<double, 16>& radii, ObstacleWhat what = ObstacleWhat::boulder);
    [[nodiscard]] static Shape rect(double x, double z, double ux, double uz, double hu, double hv, ObstacleWhat what = ObstacleWhat::rock);
    // The radius of a circle about (x, z) that holds the shape.
    [[nodiscard]] double bound_r() const noexcept;
};

// 6.2: q within the shape widened by PLAYER_R (strictly inside the widened
// outline less a hair, so a pushed point is never inside again).
[[nodiscard]] bool inside(const Shape& s, WalkVec2 q) noexcept;
// 6.2: q moved out of the widened shape (radially for circles and
// footprints, q at the centre towards -Z; rectangles along the axis of least
// penetration), PUSH_EPS_M beyond the outline.
[[nodiscard]] WalkVec2 push_out(const Shape& s, WalkVec2 q) noexcept;
// The distance from q to the shape's outline (negative inside; for the tests).
[[nodiscard]] double outline_distance(const Shape& s, WalkVec2 q) noexcept;

// 6.2: the shape's bounding circle, widened by PLAYER_R + CELL_LIST_MARGIN_M,
// meets the square [x0, x0 + side) x [z0, z0 + side).
[[nodiscard]] bool shape_meets_square(const Shape& s, double x0, double z0, double side) noexcept;
// The shapes (in their order) that belong to that square's list.
[[nodiscard]] std::vector<Shape> cell_list(std::span<const Shape> shapes, double x0, double z0, double side);

// 6.1's blocking rules.
[[nodiscard]] bool tree_kind_blocks(int kind) noexcept;                          // kinds 0, 1, 4
[[nodiscard]] bool boulder_blocks(double diameter) noexcept;                       // d >= 0.8 m
[[nodiscard]] bool crag_blocks(int cls, double top, double ground) noexcept;       // large or medium, top >= ground + STEP_UP_M

// What resolve and nearest_free read: the feet's support height (5) and the
// cell list at a point (null or empty: no shapes there).
struct CollideWorld {
    std::function<double(double, double)> support;
    std::function<const std::vector<Shape>*(double, double)> shapes_at;
};

// No shape of the point's cell list holds q (6.2).
[[nodiscard]] bool free_at(const CollideWorld& w, WalkVec2 q);
// The first shape of q's list that holds it, or null.
[[nodiscard]] const Shape* shape_holding(const CollideWorld& w, WalkVec2 q);

// 6.3: one substep from p (feet at height f) towards q.
struct ResolveResult {
    WalkVec2 p;
    bool shortened = false;  // ended less than half way (the sprint latch ends)
    bool escaped = false;    // the start was inside: nearest_free was used
};
[[nodiscard]] ResolveResult resolve(const CollideWorld& w, WalkVec2 p, WalkVec2 q, double f);

// 6.3: the first free point in rings of FREE_RING_M (k = 1 to FREE_RINGS)
// and FREE_DIRS directions from north (-Z) clockwise, whose support is at
// most STEP_UP_M above p's. p itself when it is free (moved 0).
struct FreeResult {
    WalkVec2 p;
    bool found = true;   // false: none within 20 m; p unchanged
    double moved = 0.0f;  // m
    ObstacleWhat from = ObstacleWhat::tree;  // what held the start (moved > 0)
};
[[nodiscard]] FreeResult nearest_free(const CollideWorld& w, WalkVec2 p);
// The direction k (0 to FREE_DIRS - 1) of nearest_free's order: from north clockwise.
[[nodiscard]] WalkVec2 free_direction(int k) noexcept;

// 6.4: a model's stem circles in model space at scale 1, made once per
// variant from stem_feet's points and per-stem counts.
struct TrunkCircle {
    double x = 0.0f;
    double y = 0.0f;  // the mean foot height (model space; for the transform)
    double z = 0.0f;
    double r = 0.0f;
};
using TrunkCircles = std::vector<TrunkCircle>;
// Per stem: centre = mean of its foot points; radius = trunk_r when above 0,
// else STEM_MEDIAN_SHARE x the median distance of its feet from the centre;
// clamped to [STEM_R_MIN_M, STEM_R_MAX_M].
[[nodiscard]] TrunkCircles trunk_circles(std::span<const std::array<float, 3>> feet, std::span<const int> counts, float trunk_r);
// The circles placed by an instance's 16 doubles (instance_doubles: rows of
// the 3 x 4 transform); Y ignored, the radius scaled by the larger
// horizontal column length.
void place_trunk_circles(const TrunkCircles& circles, const float* f16, double ox, double oz, std::vector<Shape>& out);

}  // namespace unmapped::terrain
