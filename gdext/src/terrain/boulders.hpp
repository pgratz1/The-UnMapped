#pragma once

// Boulders of the 3D terrain preview (spec V3D-06 section 11).
//
// Plain C++, no Godot types: the density per 16 m cell, the keyed placement
// of the near tier (slot 5 of V3D-02 6.4's keys, so no draw is shared with
// the vegetation), the three placeholder meshes and the instance buffer.
// TerrainPreview (terrain_preview_near.cpp) computes a near cell's boulders
// on the same worker task as its vegetation; the unit tests
// (gdext/tests/boulders_test.cpp) use this file without Godot.

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "terrain/detail.hpp"
#include "terrain/ground.hpp"
#include "terrain/placeholder_meshes.hpp"
#include "terrain/terrain_data.hpp"

namespace unmapped::terrain {

inline constexpr int BOULDER_SHAPES = 3;
inline constexpr std::uint64_t BOULDER_SLOT = 5;
inline constexpr std::uint32_t ROCK_MESH_KEY = 0x524F434Bu;
// q (Q8 boulders per 16 m cell), retuned after Paul's flight of 2026-11-28:
//   q = min(Q_MAX, (Q_PATCH R + Q_MOUNT mb) / 1000 * K / 1000 + rock 64 / 255) * N_pad / 1000
// with R the rough weight of the patch field, mb = clamp((mw - MB0) 1000 /
// (1000 - MB0)) of the mountain weight and K the cluster factor
// clamp(1000 + K_GAIN n / 32768, 0, K_MAX) of a value-noise octave of
// CLUSTER_LAMBDA m (V3D-06 r1: q from the amplitude above 200 cm, at most 256).
inline constexpr std::int64_t BOULDER_Q_PATCH = 1024;  // first retune: 384
inline constexpr std::int64_t BOULDER_Q_MOUNT = 1024;
inline constexpr std::int64_t BOULDER_Q_MAX = 1024;  // 4 per cell, 156 per hectare
inline constexpr std::int64_t BOULDER_MB0 = 100;
inline constexpr std::int32_t CLUSTER_LAMBDA = 128;
inline constexpr std::int64_t CLUSTER_GAIN = 2500;
inline constexpr std::int64_t CLUSTER_MAX = 2000;
// Diameters: 0.3 + 3.7 u^3 m, and one in BOULDER_BIG_ONE 4 + 4 u m.
inline constexpr std::uint64_t BOULDER_BIG_ONE = 32;
inline constexpr float BOULDER_LOD0_END = 250.0f;
inline constexpr float BOULDER_LOD1_END = 1200.0f;
inline constexpr float BOULDER_FADE = 100.0f;

// What placement reads. Pointers and spans must outlive every use; the
// scene keeps them unchanged while a worker task reads them.
struct RockShapes;

struct BoulderInputs {
    const Layout* layout = nullptr;          // coarse
    std::span<const std::int16_t> elevation;
    std::span<const std::uint8_t> water;     // empty when absent
    const GroundCells* cells = nullptr;
    const DetailPlan* plan = nullptr;        // factors (A_cell) and pads
    const GroundField* field = nullptr;      // the ground boulders stand on
    std::uint64_t seed = 0;
    bool rock_look = true;                   // look.rock: the cell's rock variant, else 11
    // V3D-14 r9 (6.13): the draw sets' sample points (rock_footprint.hpp);
    // with them a boulder is settled for its tilt (settle_boulder). Null: as
    // before r9 (the unit fixtures, the placeholder look).
    const RockShapes* shapes = nullptr;
};

// q(c) of 11 (Q8 per cell); 0 on an excluded cell.
[[nodiscard]] std::uint32_t boulder_density(const BoulderInputs& in, int x, int y);
// K of the cell (per mille, 0 to CLUSTER_MAX).
[[nodiscard]] std::int64_t boulder_cluster(std::uint64_t seed, int x, int y) noexcept;

struct Boulder {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float d = 0.0f;  // diameter, m
    std::uint8_t shape = 0;
    std::uint16_t yaw1024 = 0;
    float tilt_x = 0.0f;  // degrees
    float tilt_z = 0.0f;
    std::uint8_t tint = 0;
    std::uint8_t rock_id = 11;
    // V3D-08 6.2: the boulder's hash and its cell's ground type (the species choice).
    std::uint8_t ground = 0;
    std::uint64_t hash = 0;
};

// 11's boulders of terrain cells x0 <= x < x1, y0 <= y < y1 (clamped), in
// placement order (y, x, k).
[[nodiscard]] std::vector<Boulder> place_boulders(const BoulderInputs& in, int x0, int y0, int x1, int y1);
// V3D-14 r9 (6.13, Paul's headset review of 2026-12-16): the dark loose
// triangles at a boulder's foot are its model's underside (downward faces in
// its lowest BOULDER_UNDERSIDE_SHARE of the height) lifted into view by the
// tilt on a slope. settle_boulder lowers b.y until every sample point in that
// band lies BOULDER_UNDERSIDE_BURY_M under the drawn ground at its own place
// (the tilted, yawed, scaled model; the samples of its draw set). When that
// needs more than BOULDER_TILT_SINK_MAX x d below the placed height, the
// tilt is reduced to BOULDER_TILT_STEPS of itself in turn (the first that
// fits); at no tilt the extra sink is capped at that bound. b.y never rises.
// Placement, footprints, collision and picking all read the settled boulder.
inline constexpr float BOULDER_UNDERSIDE_SHARE = 0.15f;
inline constexpr float BOULDER_UNDERSIDE_BURY_M = 0.02f;
inline constexpr float BOULDER_TILT_SINK_MAX = 0.12f;
inline constexpr std::array<int, 4> BOULDER_TILT_STEPS = {1000, 700, 400, 0};  // per mille
void settle_boulder(Boulder& b, std::span<const std::array<float, 3>> samples, const GroundField& field);
// Those of near cell (i, j) (terrain cells 16 i to 16 i + 15), per shape.
[[nodiscard]] std::array<std::vector<Boulder>, BOULDER_SHAPES> near_boulders(const BoulderInputs& in, int i, int j);

// 11's mesh table.
[[nodiscard]] float boulder_height(int shape) noexcept;
[[nodiscard]] MeshData build_boulder_mesh(int shape, int lod);
// The instance colour (linear factors, 0 to 1) of a boulder.
[[nodiscard]] std::array<float, 3> boulder_colour(const Boulder& b) noexcept;
// V3D-03 7.2's buffer layout, 16 floats per boulder.
[[nodiscard]] std::vector<float> boulder_buffer(std::span<const Boulder> boulders);
// V3D-08 6.4: the same transforms with the colour the rock patch's tint
// (linear, by rock id 0 to 16) times the boulder's own brightness.
[[nodiscard]] std::vector<float> boulder_buffer_tinted(std::span<const Boulder> boulders,
                                                       const std::array<std::array<float, 3>, 17>& tints);

// V3D-13 (after 13b round 3): the ground as Terrain3D draws it, copied after
// the import (the control map's bits and the colour map, RGBA8 sRGB, both
// v x v at `spacing` metres from `origin`). Shared, read-only once filled, by
// placed rock (crags) and the near task's boulders.
struct DrawnGroundMaps {
    std::vector<std::uint32_t> control;
    int cv = 0;
    std::vector<std::uint8_t> colour;
    int cw = 0;
    float spacing = 8.0f;
    float origin = 0.0f;
};
// The rock texture weights drawn around (x, z) at nine points r apart: ids 11
// (and scree 17, tinted to the rock around it), 15 and 16 by the control's
// base and overlay blend; w[3] is the total over every id (9 x 255).
[[nodiscard]] std::array<float, 4> drawn_rock_weights(const DrawnGroundMaps& g, float x, float z, float r) noexcept;
// The colour map at (x, z), linear (1, 1, 1 without a colour map).
[[nodiscard]] std::array<float, 3> drawn_colour_linear(const DrawnGroundMaps& g, float x, float z) noexcept;
// A boulder's tone from the drawn ground: on rock ground (rock ids at least
// half of the drawn weight around it) the rock tints by the drawn ids times
// the colour map, times the boulder's own brightness; nothing elsewhere.
[[nodiscard]] bool boulder_drawn_tone(const Boulder& b, const DrawnGroundMaps& g, const std::array<std::array<float, 3>, 17>& tints,
                                      std::array<float, 3>& out) noexcept;
// boulder_buffer_tinted, with boulder_drawn_tone where it applies.
[[nodiscard]] std::vector<float> boulder_buffer_toned(std::span<const Boulder> boulders, const std::array<std::array<float, 3>, 17>& tints,
                                                      const DrawnGroundMaps& g);

// V3D-13 13x (Paul's headset run of 2026-12-10: pink and pale pieces "too
// far from the texture of the underlying rock to read well"; "ok if the
// rocks are not exactly the same texture"): the rock models' tone from the
// drawn ground around them, on any ground. Read over the nine points of
// drawn_rock_weights (every texture slot by the control's base and overlay
// blend) and the colour map at the centre:
//   R  the rock tone: the rock slots' (11, 15, 16, scree 17) tinted means by
//      weight, or slot 11's where none is drawn, times the colour map;
//   G  the ground's tone: every slot but snow (12) and water (13) by weight,
//      or R where they hold under a tenth of the weight, times the colour map;
//   s  the snow share: slot 12's weight over the total.
// The piece's mean albedo is R's hue with BOULDER_OWN_HUE of the model's own
// (luminance-normalised), at a luminance BOULDER_GROUND_PULL of the way from
// R's to G's, times the boulder's own brightness 0.88 to 1.12 (its tint
// byte); the instance colour is that over the model's texture mean (linear,
// clamped 0.02 to 10). The snow share rides in the colour's alpha as 1 - s:
// the rock material lays snow on up-facing parts by it (alpha 1: none).
// V3D-14 6.13: the rock models' near detail (terrain_preview_models.cpp):
// a tileable rock map, ROCK_DETAIL_PER_M tiles a metre, triplanar in world
// space, its luminance ratio mixed in at ROCK_DETAIL_STRENGTH within
// ROCK_DETAIL_NEAR_M and fading out by ROCK_DETAIL_FAR_M.
inline constexpr float ROCK_DETAIL_PER_M = 1.25f;
inline constexpr float ROCK_DETAIL_STRENGTH = 0.65f;
inline constexpr float ROCK_DETAIL_NEAR_M = 6.0f;
inline constexpr float ROCK_DETAIL_FAR_M = 18.0f;
inline constexpr float BOULDER_OWN_HUE = 0.25f;
inline constexpr float BOULDER_GROUND_PULL = 0.6f;
struct BoulderTone {
    std::array<std::array<float, 3>, 18> slot_lin{};   // each texture slot's tinted mean, linear
    std::array<std::array<float, 3>, 3> model_mean{};  // the rock model sets' (slots 10 to 12) texture means, linear
    bool ok = false;
};
struct BoulderGroundTone {
    std::array<float, 3> rock{};    // R
    std::array<float, 3> ground{};  // G
    std::array<float, 3> piece{};   // the piece's mean albedo (instance colour times the model mean)
    std::array<float, 3> colour{};  // the instance colour
    float snow = 0.0f;              // s
};
[[nodiscard]] BoulderGroundTone boulder_ground_tone(const Boulder& b, int model, const DrawnGroundMaps& g, const BoulderTone& t) noexcept;
// boulder_buffer with boulder_ground_tone for model set `model` (0 to 2).
[[nodiscard]] std::vector<float> boulder_buffer_ground(std::span<const Boulder> boulders, int model, const DrawnGroundMaps& g,
                                                       const BoulderTone& t);

}  // namespace unmapped::terrain
