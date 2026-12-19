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
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace unmapped::terrain {

inline constexpr double PLAYER_R = 0.3;          // the player's radius, m
inline constexpr double STEP_UP_M = 0.6;         // the largest rise of one substep on foot
inline constexpr double CELL_LIST_MARGIN_M = 0.5; // a cell's list reaches this beyond the body's radius (6.2)
inline constexpr double BODY_R_MAX_M = 0.5;      // r3: the largest body radius (walk_clearance's bound)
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
enum class ObstacleWhat : std::uint8_t { tree, boulder, rock, marker, wood };  // marker: a marker model's part (r3, the walk through a ruin); wood: a stump or log (r5)
[[nodiscard]] const char* obstacle_word(ObstacleWhat what) noexcept;

// --- r3 (Paul's run of 2026-12-17): shapes that follow the drawn mesh over the body's height ---
//
// The body is a vertical cylinder of radius r about the feet, from the feet
// f to `head` (the camera plus BODY_TOP_M). A tree is a stack of slabs: per
// SLAB_MODEL_M of its model's height, the outline of the bark cut by that
// slab, per piece of it (stems, a fork, a low branch), so a lean, a fork and
// a root flare are followed at every height; slabs lower than KNEE_M above
// the feet do not block (roots are stepped over). A rock (boulder or crag
// piece) is a solid from the ground to its drawn top: what of it stands
// higher than f + climb blocks (climb: STEP_UP_M on the ground, AIR_CLIMB_M
// in the air), and its top (a height grid of the drawn mesh) is ground to
// stand on. Outlines are convex polygons that hold every sampled point of the
// mesh (6.2 r3).
inline constexpr double KNEE_M = 0.5;            // tree slabs lower than this above the feet do not block
inline constexpr double BODY_HEAD_M = 2.0;       // the body's top above the feet when no camera is given (eye 1.7 + 0.3)
inline constexpr double BODY_TOP_M = 0.3;        // the body reaches this above the camera
inline constexpr double ROCK_SLOPE_MAX = 1.0;    // on foot, a rock surface higher than a step is walked up only this steep (45 degrees)
inline constexpr double AIR_CLIMB_M = 0.25;      // airborne, the feet rise onto a surface at most this far above them
inline constexpr double OUTLINE_TOL_M = 0.02;    // added to every outline radius (the sampling between points)
inline constexpr double CLEAR_MIN_M = 0.30;      // walk_clearance's least value
inline constexpr double CLEAR_MARGIN_M = 0.20;   // a visible margin beyond the near plane's corners
inline constexpr double SLAB_MODEL_M = 0.25;     // tree slab height, model space
inline constexpr double SLAB_SAMPLE_M = 0.03;    // point spacing along the cut triangles' edges
inline constexpr double SLAB_CLUSTER_M = 0.15;   // the grid of the 2D grouping of a slab's points into pieces
inline constexpr double TREE_PROFILE_M = 9.0;    // model height profiled above the bark's lowest point
inline constexpr double TREE_BODY_BELOW_M = 1.0; // slabs kept from this far below the ground at the tree's origin
inline constexpr double TREE_BODY_ABOVE_M = 5.5; // ... to this far above it
inline constexpr double ROCK_LEVEL_M = 0.1;      // a rock's outline levels
inline constexpr double ROCK_MIN_RISE_M = 0.10;  // a rock whose top is lower than this above the ground is left out
inline constexpr double ROCK_BURIED_M = 0.02;
inline constexpr double ROCK_POINT_CELL = 1.0 / 12.0;  // decimate_points' cell for a boulder model (unit diameter)
// A boulder's points are about ROCK_POINT_SPACING_M apart as placed: the
// model's points at ROCK_POINT_CELL, 1/8 or 1/5 by its diameter (the
// coarsest that is still this fine); boulders under BOULDER_WALK_MIN_D_M
// are not built (ankle high: walked through, as cover).
inline constexpr double ROCK_POINT_SPACING_M = 0.16;
inline constexpr std::array<double, 3> ROCK_POINT_CELLS = {1.0 / 12.0, 1.0 / 8.0, 1.0 / 5.0};
inline constexpr double BOULDER_WALK_MIN_D_M = 0.35;
// The level of ROCK_POINT_CELLS for a boulder of diameter d.
[[nodiscard]] int rock_point_level(double d) noexcept;
// r5 (16.1, 16.2; Paul's run of 2026-12-18): a tree-like model whose bark
// stands at most LOW_WOOD_MAX_M high as placed is low wood, a solid to stand
// on (its bark vertices decimated to WOOD_POINT_CELL_M, model space, and its
// triangles); in taller ones only bark at least THICK_WOOD_M thick as placed
// blocks. The thickness of the bark at a triangle is the median of five rays
// cast from it into the wood (bark_diameters): a branch's or trunk's
// diameter where it is. Profiles keep the slabs of bark at least
// thick_level_m(k) thick for THICK_LEVELS levels (THICK_LEVELS_PER_OCTAVE a
// doubling, from THICK_LEVEL0_M), and a placed tree takes the level nearest
// THICK_WOOD_M over its horizontal scale (within 12 %).
inline constexpr double LOW_WOOD_MAX_M = 2.5;
inline constexpr double WOOD_POINT_CELL_M = 0.04;
inline constexpr double THICK_WOOD_M = 0.25;
inline constexpr double THICK_LEVEL0_M = 0.03;
inline constexpr double THICK_LEVELS_PER_OCTAVE = 3.0;
inline constexpr int THICK_LEVELS = 18;           // to about 1.7 m
inline constexpr double BARK_RAY_CELL_M = 0.1;    // the rays' grid
inline constexpr double BARK_RAY_MAX_M = 2.0;     // a ray that meets no bark within this: no hit
// r6 (16.6): a tree's stems block whatever their thickness; a stem is
// followed up from the lowest slab through the bark within this of the
// stem's outline in the slab below (model space).
inline constexpr double STEM_FOLLOW_M = 0.12;
// ... starting from all bark within this of the bark's lowest point (model space).
inline constexpr double STEM_SEED_M = 1.0;
inline constexpr double CRAG_POINT_CELL = 1.0e-4;  // r4: a crag prototype keeps every vertex (unit box; was 1/10)

// What the body is at one moment: feet f, how far the feet may rise in one
// substep (climb), the body's top (head) and radius r.
struct Body {
    double f = 0.0;
    double climb = STEP_UP_M;
    double head = BODY_HEAD_M;
    double r = PLAYER_R;
};
// f, STEP_UP_M, f + BODY_HEAD_M, r.
[[nodiscard]] Body body_at(double f, double r = PLAYER_R) noexcept;
// A body over every height (the 2-argument inside: anywhere in the shape).
[[nodiscard]] Body body_everywhere(double r = PLAYER_R) noexcept;

// A convex polygon (counter-clockwise in (x, z)) that holds every sampled
// point of the mesh it stands for, padded by `pad` (the body keeps r + pad
// from it). One or two vertices: a point or a segment.
struct Outline {
    double cx = 0.0, cz = 0.0;  // a point inside (pushes from a degenerate outline go away from it)
    double reach = 0.0;         // the farthest vertex's distance from (cx, cz), pad included
    double pad = 0.0;
    std::vector<WalkVec2> v;
};
// The convex hull of pts (Andrew's monotone chain), centre (cx, cz), padded.
[[nodiscard]] Outline convex_outline(std::vector<WalkVec2> pts, double cx, double cz, double pad);
// q inside the polygon (no pad, no margin).
[[nodiscard]] bool outline_holds(const Outline& o, WalkVec2 q) noexcept;
// The distance from q to the polygon's boundary (0 on it; not signed).
[[nodiscard]] double outline_edge_distance(const Outline& o, WalkVec2 q) noexcept;
// q inside the polygon widened by r + pad.
[[nodiscard]] bool outline_inside(const Outline& o, WalkVec2 q, double r) noexcept;
// q moved to PUSH_EPS_M beyond the polygon widened by r + pad, from the nearest boundary point.
[[nodiscard]] WalkVec2 outline_push(const Outline& o, WalkVec2 q, double r) noexcept;

// A slab of a tree: the outline of its bark between heights y0 and y1.
struct Slab {
    double y0 = 0.0, y1 = 0.0;
    Outline o;
};
// A tree model's slabs in model space (scale 1), made once per variant from
// LOD 0's bark (triangles; indices in threes, empty: the vertices in
// threes): every triangle reaching below base + height is cut into slabs of
// SLAB_MODEL_M, its cut edges sampled every SLAB_SAMPLE_M, and each slab's
// points grouped into pieces (8-connected cells of SLAB_CLUSTER_M), one
// convex outline per piece, padded by OUTLINE_TOL_M. base: the bark's lowest point.
struct TreeProfile {
    double base = 0.0;
    double top = 0.0;  // r5: the bark's highest point (model space)
    std::vector<Slab> slabs;
    // r5 (16.2): thick[k]: the slabs of the bark at least thick_level_m(k)
    // thick; r6 (16.6): and every slab's stem pieces, whatever their thickness.
    std::vector<std::vector<Slab>> thick;
};
// r5 (16.2): per triangle (indices in threes; empty: the vertices in
// threes), the bark's thickness there: the median of five rays (against the
// winding's normal and 19 degrees round it; when fewer than three meet bark
// within max_d, the same with the normal) to the nearest other triangle; 0
// when neither gives three hits (a card, an open shell).
[[nodiscard]] std::vector<float> bark_diameters(std::span<const std::array<float, 3>> vertices, std::span<const std::int32_t> indices,
                                                double max_d = BARK_RAY_MAX_M);
[[nodiscard]] double thick_level_m(int k) noexcept;
// The level nearest a model thickness (clamped to the levels; -1 for 0 or less).
[[nodiscard]] int thick_level(double model_thickness) noexcept;
[[nodiscard]] TreeProfile tree_profile(std::span<const std::array<float, 3>> vertices, std::span<const std::int32_t> indices,
                                       double height = TREE_PROFILE_M);

// A rock as a solid (r3): the outline of what of it stands above each level
// (ROCK_LEVEL_M apart from base), and its top as a height grid.
struct RockBody {
    double cx = 0.0, cz = 0.0;
    double base = 0.0;  // the lowest kept point
    double top = 0.0;   // the highest point
    std::vector<Outline> above;  // above[k]: the points at or above base + k ROCK_LEVEL_M
    double gx0 = 0.0, gz0 = 0.0, g = 0.1;  // the height grid: bin (i, j) centred at (gx0 + (i + 0.5) g, gz0 + (j + 0.5) g)
    int gw = 0, gh = 0;
    std::vector<float> h;  // the highest point in each bin; NaN for none
    // r4: built from triangles, the top is exact: the triangles that are
    // not vertical (local to (cx, base, cz)) in buckets of tb m (tn x tn from tx0, both
    // axes), CSR lists tstart / tidx; the bin grid is then empty.
    std::vector<std::array<float, 9>> up;
    double top_reach = 0.0;  // the farthest triangle vertex from (cx, cz): rock_top reads no hull then
    double tx0 = 0.0, tb = 1.0;
    int tn = 0;
    std::vector<std::uint32_t> tstart, tidx;
};
// The rock of world points (the mesh's vertices, as drawn), centred at
// (cx, cz): points more than ROCK_BURIED_M under ground(x, z) are left out;
// null when what is left rises less than ROCK_MIN_RISE_M above the ground.
// r4 (Paul's fall through a crag, 2026-12-17): with `tris` (the drawn
// mesh's world triangles, vertices in threes) the top is the drawn mesh's
// triangles (rock_top exact), not a grid of the vertices: a crag's
// vertices lie metres apart, so the grid's interpolation cut through ridges
// (the feet up to 2.8 m inside the drawn rock) and floated off edges.
[[nodiscard]] std::shared_ptr<const RockBody> rock_body(std::span<const std::array<double, 3>> points, double cx, double cz,
                                                        const std::function<double(double, double)>& ground,
                                                        std::span<const std::array<double, 3>> tris = {}, bool crossings = true);
// r9 (V3D-15 16.8): with `tris` and `crossings` the outlines also hold the
// points where the triangles cross each level (large crag pieces); a stump
// or log passes false (its vertices are dense, r5's outlines stand).
// The height where the vertical line through (x, z) meets the triangle (-infinity: it does not).
[[nodiscard]] double triangle_vertical_hit(const std::array<double, 3>& a, const std::array<double, 3>& b, const std::array<double, 3>& c, double x,
                                           double z) noexcept;
// The rock's drawn top at (x, z): -infinity off the rock (outside above[0];
// r4: with triangles, where no triangle stands over the point).
[[nodiscard]] double rock_top(const RockBody& b, double x, double z) noexcept;
// The points of a mesh kept for rock_body: one per cube of side `cell`
// (the first met), in input order.
[[nodiscard]] std::vector<std::array<float, 3>> decimate_points(std::span<const std::array<float, 3>> points, double cell);
// Model points through 12 floats (the rows of a 3 x 4 transform).
void transform_points(std::span<const std::array<float, 3>> model, const float* m12, std::vector<std::array<double, 3>>& out);

struct Shape {
    enum class Kind : std::uint8_t { circle, footprint, rect, tree, rock };
    Kind kind = Kind::circle;
    ObstacleWhat what = ObstacleWhat::tree;
    double x = 0.0f;   // circle and footprint centre; rectangle centre
    double z = 0.0f;
    double r = 0.0f;   // circle radius; footprint: the largest radius; rectangle: unused
    std::array<double, 16> fr{};  // footprint radii, direction centres at -pi + (k + 0.5) 2 pi / 16 (footprint_covers)
    double ux = 1.0f, uz = 0.0f;  // rectangle: first axis (unit); the second is (-uz, ux)
    double hu = 0.0f, hv = 0.0f;  // rectangle half extents
    double ox = 0.0f, oz = 0.0f;  // the owner's origin (a tree's instance, a boulder's or piece's centre)
    // r3: tree slabs (world) and rocks; for both, (x, z, r) is a bounding circle.
    std::shared_ptr<const std::vector<Slab>> slabs;
    std::shared_ptr<const RockBody> rock;
    double y_lo = -std::numeric_limits<double>::infinity();  // the heights the shape spans
    double y_hi = std::numeric_limits<double>::infinity();
    int slot = -1;  // r5: the species slot of a tree or low wood (checks)
    [[nodiscard]] static Shape circle(double x, double z, double r, ObstacleWhat what = ObstacleWhat::tree);
    [[nodiscard]] static Shape footprint(double x, double z, const std::array<double, 16>& radii, ObstacleWhat what = ObstacleWhat::boulder);
    [[nodiscard]] static Shape rect(double x, double z, double ux, double uz, double hu, double hv, ObstacleWhat what = ObstacleWhat::rock);
    // A tree of world slabs (bounding circle about (ox, oz)); empty slabs: none.
    [[nodiscard]] static Shape tree(std::vector<Slab> slabs, double ox, double oz);
    [[nodiscard]] static Shape rock_solid(std::shared_ptr<const RockBody> body, ObstacleWhat what = ObstacleWhat::boulder);
    // The radius of a circle about (x, z) that holds the shape.
    [[nodiscard]] double bound_r() const noexcept;
};

// 6.2: q within the shape widened by PLAYER_R (strictly inside the widened
// outline less a hair, so a pushed point is never inside again).
[[nodiscard]] bool inside(const Shape& s, WalkVec2 q) noexcept;
// r3: q within the shape for this body: circles, footprints and rectangles
// as above with radius b.r; a tree where a slab between f + KNEE_M and head
// holds q widened by b.r; a rock where what stands above f + climb does.
[[nodiscard]] bool inside(const Shape& s, WalkVec2 q, const Body& b) noexcept;
// r3: out of the shape for this body (repeated pushes from the nearest
// boundary of each holding slab or level, at most 8).
[[nodiscard]] WalkVec2 push_out(const Shape& s, WalkVec2 q, const Body& b) noexcept;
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
    double radius = PLAYER_R;  // r3: the body's radius (walk_clearance)
};
// r3: what the feet stand on: the support, or a rock's drawn top where it is higher.
[[nodiscard]] double feet_support(const CollideWorld& w, double x, double z);
// r5 (16.3): the support, or the highest rock top at (x, z) that is at most `limit`.
[[nodiscard]] double feet_support_below(const CollideWorld& w, double x, double z, double limit);
// r5 (16.3): how far q must be pushed to leave every shape that holds it for
// this body (0: free).
[[nodiscard]] double penetration(const CollideWorld& w, WalkVec2 q, const Body& b);
// r3: the body's clearance from the camera's near plane: the distance from
// the eye to a corner of the near plane (near, vertical field of view,
// width / height) plus CLEAR_MARGIN_M, at least CLEAR_MIN_M.
[[nodiscard]] double walk_clearance(double near_m, double vfov_deg, double aspect) noexcept;
// The distance from p to the triangle (a, b, c) (for the checks).
[[nodiscard]] double point_triangle_distance(const std::array<double, 3>& p, const std::array<double, 3>& a, const std::array<double, 3>& b,
                                             const std::array<double, 3>& c) noexcept;

// No shape of the point's cell list holds q (6.2).
[[nodiscard]] bool free_at(const CollideWorld& w, WalkVec2 q);
[[nodiscard]] bool free_at(const CollideWorld& w, WalkVec2 q, const Body& b);
// The first shape of q's list that holds it, or null.
[[nodiscard]] const Shape* shape_holding(const CollideWorld& w, WalkVec2 q);
[[nodiscard]] const Shape* shape_holding(const CollideWorld& w, WalkVec2 q, const Body& b);

// 6.3: one substep from p (feet at height f) towards q.
struct ResolveResult {
    WalkVec2 p;
    bool shortened = false;  // ended less than half way (the sprint latch ends)
    bool escaped = false;    // the start was inside: nearest_free was used
};
[[nodiscard]] ResolveResult resolve(const CollideWorld& w, WalkVec2 p, WalkVec2 q, double f);
// r3: with the body (its feet, climb, head and radius); the rise test reads feet_support.
[[nodiscard]] ResolveResult resolve(const CollideWorld& w, WalkVec2 p, WalkVec2 q, const Body& b);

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
// r3: a tree's slabs placed by its 16 floats (the full 3 x 4 transform: a
// lean, a mirror and a scale per axis are followed): each model slab's
// outline is carried through the transform (an affine map keeps it convex),
// padded by the slab's lean across its height; slabs
// outside ground - TREE_BODY_BELOW_M to ground + TREE_BODY_ABOVE_M are left
// out. Appends one tree shape (none when no slab is left).
// r5 (16.2): the profile's slabs of the bark at least min_thick thick as
// placed by these 16 floats (0: all the bark).
[[nodiscard]] const std::vector<Slab>& tree_slabs_for(const TreeProfile& profile, const float* f16, double min_thick) noexcept;
// r5 (16.2): only bark at least min_thick thick as placed blocks (0: all of it).
void place_tree_body(const TreeProfile& profile, const float* f16, double ground, double ox, double oz, std::vector<Shape>& out,
                     double min_thick = THICK_WOOD_M);
// r5 (16.1): the bark's height as placed by the 16 floats (the model height
// times the vertical column's length); low wood when at most LOW_WOOD_MAX_M.
[[nodiscard]] double placed_bark_height(const TreeProfile& profile, const float* f16) noexcept;
[[nodiscard]] bool is_low_wood(const TreeProfile& profile, const float* f16) noexcept;

}  // namespace unmapped::terrain
