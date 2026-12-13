#pragma once

// Headset feedback 3 (items N and O): the ground a boulder's body covers.
//
// Plain C++, no Godot types. A boulder's footprint is the horizontal outline
// of the part of its mesh that stands above the drawn ground, as placed
// (boulder_buffer's transform: yaw, tilt and diameter): the mesh's sample
// points (rock_samples) are transformed, those at or above the drawn ground
// at their own place are kept, and per direction about the boulder's origin
// the farthest gives the outline's radius. Cover (cover_candidates and
// cover_candidates_v9) leaves out every instance inside a footprint, and
// trees, snags and shrubs (place_candidates and the tiers built on it)
// every candidate whose trunk would stand inside one, widened by the
// trunk's radius: the boulder stays and the plant gives way, so placement
// stays keyed (each candidate's draws are its own; only whether it is kept
// changes) and the result is the same on every run. The unit tests
// (gdext/tests/rock_footprint_test.cpp) use this file without Godot.

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "terrain/boulders.hpp"
#include "terrain/crags.hpp"
#include "terrain/species.hpp"
#include "terrain/vegetation.hpp"

namespace unmapped::terrain {

using RockPoint = std::array<float, 3>;

inline constexpr int FOOTPRINT_DIRS = 16;
inline constexpr int FOOTPRINT_LAYERS = 8;
// A sample point counts as above the ground from this far under it (the
// ground's triangles between two field vertices against the mesh's own).
inline constexpr float FOOTPRINT_BURIED_M = 0.02f;
// The cover margin: a cover instance's base within this of a footprint is
// left out too (the outline runs between sample points).
inline constexpr float COVER_ROCK_MARGIN_M = 0.10f;
// The tree and shrub margin per vegetation kind at scale 1000, about the
// trunk's (stem's) radius at the ground; reeds (kind 3) are not tested.
inline constexpr std::array<float, VEGETATION_KINDS> TREE_ROCK_MARGIN_M = {0.45f, 0.40f, 0.25f, -1.0f, 0.35f};

// The sample points of a rock mesh (model space, unit diameter, Y up): of
// its vertices, the farthest from the vertical axis in each of
// FOOTPRINT_DIRS directions and FOOTPRINT_LAYERS bands of its height (empty
// pairs left out), in (layer, direction) order.
[[nodiscard]] std::vector<RockPoint> rock_samples(std::span<const RockPoint> vertices);

// The sample points of every boulder draw set (0 to 2 the placeholder
// shapes, 3 to 5 the real rocks of slots 10 to 12) and how a boulder picks
// its set (as the near tier draws it: with real models the species draw of
// ROCK_KIND under `mask`, else the shape).
struct RockShapes {
    std::array<std::vector<RockPoint>, BOULDER_SETS> samples;
    bool real = false;
    std::uint32_t mask = 0;
};
[[nodiscard]] int boulder_set(const Boulder& b, const RockShapes& shapes);

struct BoulderFootprint {
    float x = 0.0f;
    float z = 0.0f;
    float reach = 0.0f;  // the largest radius
    std::array<float, FOOTPRINT_DIRS> r{};
};
// The footprint of b with its set's samples on the drawn ground of field.
// A direction with no sample above the ground takes the smaller radius of
// its two neighbours.
[[nodiscard]] BoulderFootprint boulder_footprint(const Boulder& b, std::span<const RockPoint> samples, const GroundField& field);
// (X, Z) lies within the outline widened by margin. Between two direction
// centres the radius is interpolated linearly.
[[nodiscard]] bool footprint_covers(const BoulderFootprint& f, float X, float Z, float margin) noexcept;

// What the exclusion reads; null pointers: nothing is excluded.
struct RockExclusion {
    const BoulderInputs* boulders = nullptr;
    const RockShapes* shapes = nullptr;
    // V3D-13 5.3 (part 13b): placed rock; the small pieces are made per region from crag_small.
    const CragSet* crags = nullptr;
    const CragInputs* crag_small = nullptr;
    [[nodiscard]] bool boulders_on() const noexcept { return boulders != nullptr && shapes != nullptr && boulders->field != nullptr; }
    [[nodiscard]] bool on() const noexcept { return boulders_on() || crags != nullptr; }
};

// The boulders of terrain cells x0 <= x < x1, y0 <= y < y1 (clamped to the
// map) with their footprints, computed the first time a point comes within
// a boulder's conservative reach. A boulder reaches at most one cell beyond
// its own (jitter 8 m, radius at most 8 m x the mesh's reach), so a point
// of cell (x, y) is answered fully by an index holding cells x - 1 to x + 1
// and y - 1 to y + 1.
class RockIndex {
public:
    RockIndex() = default;
    RockIndex(const RockExclusion& ex, int x0, int y0, int x1, int y1);
    [[nodiscard]] bool covers(float X, float Z, float margin) const;
    [[nodiscard]] std::size_t size() const noexcept { return entries_.size() + crag_.size(); }

private:
    [[nodiscard]] bool cover_range(std::uint32_t a, std::uint32_t b, float X, float Z, float margin) const;
    struct Entry {
        Boulder b;
        int set = 0;
        float reach = 0.0f;  // conservative, before the footprint
        mutable bool done = false;
        mutable BoulderFootprint f;
    };
    const RockExclusion* ex_ = nullptr;
    int n_ = 0;
    int x0_ = 0;
    int y0_ = 0;
    int w_ = 0;
    int h_ = 0;
    std::vector<Entry> entries_;      // in placement order (y, x, k), so by cell
    std::vector<std::uint32_t> first_; // per cell (y - y0) w + (x - x0), then one past the end
    CragIndex crag_;                   // V3D-13 5.3: placed rock near the cells
};

}  // namespace unmapped::terrain
