#pragma once

// Water and bog plants beside still and slow water (spec V3D-14 6.12).
//
// Plain C++, no Godot types. Reed beds (cover kind c10) and sedge tussocks
// (c7, the tall grass) thicken beside lakes, pools and slow stream and
// channel sections, in clumps with gaps, with a few reeds in the shallows;
// none beside fast or white water, on rock or snow. Fen, marsh and moor
// water gets the most. Beside corrupted water they stand sparse, stunted
// and browned. The extra instances are draws of their own (keys below), so
// with the option off cover is exactly as before. cover_candidates_v9
// (cover.cpp) appends them with append_bog_plants; the unit tests
// (gdext/tests/cover_test.cpp) use this file without Godot.

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

namespace unmapped::terrain {

struct CoverInputs;
struct CoverInstance;
struct CoverV9;

// What the rule reads at one point.
struct BogPoint {
    bool land = false;
    bool painted = false;   // the coarse cell is painted (a settlement, a road)
    bool rocky = false;     // WaterModel::rocky_at: rock, scree or alpine ground
    std::uint8_t base = 0;  // ground id 0 to 16
    std::uint8_t overlay = 0;
    std::uint8_t blend = 0;
    float slope = 0.0f;  // drawn slope, m per m
    std::int32_t rock_mm = 0;  // the rock relief at the nearest field vertex (GroundField::rock), mm
    // The distance (m) past the edge of the nearest lake, pool or other level
    // water (0 in it); nullopt: none within the reach.
    std::optional<float> still;
    // The nearest stream (ribbon) and the nearest channel: the distance past
    // its wet edge (m, 0 or less in it), its white share q and its wet half
    // width (m) (WaterFilter::piece_edge).
    std::optional<std::array<float, 3>> ribbon;
    std::optional<std::array<float, 3>> channel;
    // Level water over the drawn ground here (m; a lake, pool or channel);
    // nullopt or <= 0: none.
    std::optional<float> depth;
    // r9: how far into level water (m): the distance to the nearest level
    // grid vertex without water over its drawn ground; nullopt: not in level
    // water, or no dry vertex within the reach (read as far out).
    std::optional<float> inward;
    int wet_pm = 0;  // marsh, fen and moor share of the 5 x 5 coarse cells around, per mille
    // r9: the ground whose colour the plants take (cover_buffer's tint): the
    // base, but on water (13), which has no ground colour of its own (its
    // tint row is white, luminance 1.0, so reeds standing in water were lit
    // up 1.66 times and sedges more), the most common land ground of the
    // 5 x 5 coarse cells around (ties: the lower id; none: shore, 14).
    std::uint8_t tint = 0;
    // r10: how far the belt reaches here, per mille (500 to 1600; 1000: as
    // r9): a keyed patch field (BOG_STRETCH_KEY, BOG_STRETCH_M) stretches
    // the line's, the bank's and the shallows' distances, so the belt's
    // landward and outer limits wander instead of following the waterline.
    int stretch_pm = 1000;
};

// The weights (per mille) of the reed and sedge draws at a point.
struct BogWeight {
    int reed = 0;
    int sedge = 0;
    bool margin = false;  // the waterline's margin (in shallow water or just above it)
    // r9: closeness to the waterline per kind (per mille): 1000 on the line,
    // falling to 0 at the outer limit (out into the water and back onto the
    // bank). It sets the clump contrast, the patch size and the plant size.
    int reed_near = 0;
    int sedge_near = 0;
};

// Paul's headset review (2026-12-15): plants growing out of the water come
// first. The margin of still and slow water (in water up to the shallow
// depths below, or on dry ground within BOG_MARGIN_DRY_M of the edge) takes
// BOG_MARGIN_PM; the bank behind it BOG_BANK_PM, full to BOG_FULL_M and
// gone at the reach.
inline constexpr float BOG_SLOW_Q = 0.25f;    // q under this is slow water (riffles on a calm strip reach 0.2)
inline constexpr float BOG_FAST_Q = 0.45f;    // q from this: nothing extra within the reach
inline constexpr float BOG_MARGIN_DRY_M = 1.0f;
inline constexpr int BOG_MARGIN_PM = 3000;
inline constexpr int BOG_ROCK_BLEND = 64;  // a rock overlay from this blend: none
inline constexpr std::int32_t BOG_ROCK_RELIEF_MM = 100;  // rock relief from this height: none (bare rock banks)
inline constexpr int BOG_BANK_PM = 700;
// In the margin the bank's ground decides less (the bed is often painted
// as water or shore, and the water's edge has light under trees): ground
// factors of at least these (reeds, sedges) in the water and on its dry edge.
inline constexpr int BOG_WET_FLOOR_REED = 800;
inline constexpr int BOG_WET_FLOOR_SEDGE = 700;
inline constexpr int BOG_EDGE_FLOOR_REED = 500;
inline constexpr int BOG_EDGE_FLOOR_SEDGE = 700;
// A margin draw is placed on the waterline: up to BOG_LINE_TRIES jittered
// places are tried and the first on the line is taken (in level water no
// deeper than its kind's maximum, in a stream within its kind's margin, or
// dry within BOG_LINE_DRY_M of the water); none on the line: no draw.
inline constexpr int BOG_LINE_TRIES = 4;
inline constexpr float BOG_LINE_DRY_M = 0.7f;
inline constexpr float BOG_FULL_M = 1.5f;     // the bank's full weight to this far past the edge
inline constexpr float BOG_REACH_M = 6.0f;    // gone by this far (dry ground)...
inline constexpr float BOG_REACH_WET_M = 8.0f;  // ... plus this times the wet share
inline constexpr float BOG_PIECE_REACH_M = 8.0f;  // a stream's or channel's own reach (nearest() sees about 8 m)
// In level water: reeds at full weight to BOG_REED_FULL_M deep, none from
// BOG_REED_MAX_M; sedges and rushes to BOG_SEDGE_FULL_M, none from BOG_SEDGE_MAX_M.
inline constexpr float BOG_REED_FULL_M = 0.15f;
inline constexpr float BOG_REED_MAX_M = 0.40f;
inline constexpr float BOG_SEDGE_FULL_M = 0.05f;
inline constexpr float BOG_SEDGE_MAX_M = 0.15f;
// In a slow stream (a ribbon, whose depth is not a level): reeds up to
// BOG_RIBBON_IN_M into it, and at most BOG_RIBBON_IN_SHARE of its wet half
// width (full to half of that); sedges to 0.6 of that.
inline constexpr float BOG_RIBBON_IN_M = 1.2f;
inline constexpr float BOG_RIBBON_IN_SHARE = 0.4f;
inline constexpr float BOG_SEDGE_IN_SHARE = 0.6f;
[[nodiscard]] float bog_ribbon_margin(float wet_half_m) noexcept;
inline constexpr float BOG_SLOPE_FULL = 0.12f;
inline constexpr float BOG_SLOPE_END = 0.30f;
// The margin's banks may be steeper (a stream's cut bank).
inline constexpr float BOG_MARGIN_SLOPE_FULL = 0.25f;
inline constexpr float BOG_MARGIN_SLOPE_END = 0.45f;
inline constexpr int BOG_WET_BOOST_PM = 500;  // x (1 + this x wet share)
// r9 (Paul's headset review of 2026-12-16: "a bit clumpy ... more sparse as
// they get further from the shore"): density falls with distance from the
// waterline in both directions. On the dry side the margin's weight falls
// from BOG_MARGIN_PM at BOG_LINE_FULL_M to the bank's at BOG_LINE_END_M
// (before: a step from 3.0 to 0.7 at BOG_MARGIN_DRY_M); in level water it
// falls with the distance in from the edge, full to BOG_IN_FULL_M, gone at
// BOG_IN_END_M (before: by depth only, so a flat shallow bed grew lone tufts
// far out).
inline constexpr float BOG_LINE_FULL_M = 0.25f;
inline constexpr float BOG_LINE_END_M = 3.0f;  // r10: 1.8 in r9 (the belt ended in a line of reeds)
inline constexpr float BOG_IN_FULL_M = 0.8f;
inline constexpr float BOG_IN_END_M = 6.0f;

// Ground factors (per mille) by ground id: reeds want open wet ground (none
// on forest floor or carr, as the reed rule); sedges also grow under trees.
// Scree, rock, snow and the rock bands give none.
extern const std::array<int, 17> BOG_REED_GROUND;
extern const std::array<int, 17> BOG_SEDGE_GROUND;

// r10 (Paul's flat-screen review of 2026-12-17 at 611 253: "looks like they
// were cleared from that space"): the belt's stretch, from a patch value
// (0 to 1000): BOG_STRETCH_MIN_PM at 0 to BOG_STRETCH_MAX_PM at 1000. The
// stretched reach is capped at the reach the distances are computed to.
inline constexpr std::uint64_t BOG_STRETCH_KEY = 0x7633642D62737472ull;  // "v3d-bstr"
inline constexpr float BOG_STRETCH_M = 13.0f;
inline constexpr int BOG_STRETCH_MIN_PM = 600;
inline constexpr int BOG_STRETCH_MAX_PM = 1500;
[[nodiscard]] int bog_stretch_pm(int patch) noexcept;
// r10: the ground factor of a dry tile in a water cell (id 13: land the
// coarse grid calls lake) is that of the land around (tint) where that is
// larger, so a marsh lake's belt does not thin at the coarse cell's edge.
[[nodiscard]] BogWeight bog_weight(const BogPoint& p) noexcept;

// Draw densities at weight 1000 and patch factor 1000 (Q8 per 2 m tile).
inline constexpr std::uint32_t BOG_REED_Q8 = 300;
inline constexpr std::uint32_t BOG_SEDGE_Q8 = 260;
// Clumps: seeded patch fields (cover_patch_keyed) and their count factor.
// r9: soft clumps (250 below 300, 1000 at 520, 1800 from 850; before 0 below
// 380 and 2200 from 850), applied in full on the waterline and fading to an
// even 1000 at the outer limit by the closeness (bog_clump_factor); the patch
// value mixes the coarse lattice (on the line) with a fine one (far out), so
// the groups get smaller and looser away from the line.
inline constexpr std::uint64_t BOG_KEY = 0x7633642D626F6770ull;              // "v3d-bogp"
inline constexpr std::uint64_t BOG_REED_PATCH_KEY = 0x7633642D626F6772ull;   // "v3d-bogr"
inline constexpr std::uint64_t BOG_SEDGE_PATCH_KEY = 0x7633642D626F6773ull;  // "v3d-bogs"
inline constexpr float BOG_REED_PATCH_M = 9.0f;
inline constexpr float BOG_SEDGE_PATCH_M = 6.0f;
inline constexpr std::uint64_t BOG_REED_FINE_KEY = 0x7633642D62666E72ull;   // "v3d-bfnr"
inline constexpr std::uint64_t BOG_SEDGE_FINE_KEY = 0x7633642D62666E73ull;  // "v3d-bfns"
inline constexpr float BOG_REED_FINE_M = 3.5f;
inline constexpr float BOG_SEDGE_FINE_M = 2.5f;
[[nodiscard]] int bog_patch_factor(int patch) noexcept;
// The count factor (per mille) of patch values coarse and fine (0 to 1000)
// at closeness near (0 to 1000).
[[nodiscard]] int bog_clump_factor(int coarse, int fine, int near) noexcept;
// r9: plants at the outer limit are drawn at this share of their size,
// growing to full size on the line (by the closeness).
inline constexpr int BOG_FAR_SIZE_PM = 700;
// Sedges are drawn at this share of the tall grass's size.
inline constexpr int BOG_SEDGE_SIZE_PM = 850;
// Corruption: a draw is dropped with the dry share x this / 1000 (ordinary
// reeds 700; enough stay to hide the edge), browned by the dry share plus
// BOG_CORRUPT_DULL (out of 1000) and shrunk by a quarter of the dry share.
inline constexpr int BOG_CORRUPT_THIN_PM = 300;
inline constexpr int BOG_CORRUPT_DULL = 250;

// The BogPoint of every 2 m tile of cover cell (i, j) (16 x 16, row by row),
// from the water filter's model and field and the cover inputs' ground.
// Empty when the inputs have no water filter.
[[nodiscard]] std::vector<BogPoint> bog_points(const CoverInputs& in, int i, int j);

// Appends the reed (out[10]) and sedge (out[7]) draws of cover cell (i, j),
// in tile order; under_canopy(X, Z): a tree stands within REED_CANOPY_M
// (no reeds there, but on the waterline). Each instance stands on ground_height - 0.05 m (the
// drawn ground or bed) and is checked at its own place: in level water no
// deeper than its kind's maximum, in a stream no further in than its
// kind's margin, never in fast water. The water filter's cover and reed
// rules are not applied to these draws (they keep plants out of water);
// the caller drops those under boulders and stones.
void append_bog_plants(const CoverInputs& in, int i, int j, const CoverV9& v9, const std::function<bool(float, float)>& under_canopy,
                       std::array<std::vector<CoverInstance>, 12>& out);

}  // namespace unmapped::terrain
