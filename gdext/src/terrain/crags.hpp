#pragma once

// Placed rock of the 3D terrain preview (spec V3D-13 section 5, part 13b,
// r5's 5.0: coverage, not accents).
//
// Plain C++, no Godot types. Three size classes on three keyed grids:
// crags (clusters of jointed blocks on steep rock, stepped up the slope along
// the world's bedding), boulders (tumbled blocks at riser feet, on benches,
// in gully floors and below faces) and small pieces (slabs and broken blocks,
// near the viewer only, made per region on demand). Each piece is one
// instance of a prototype mesh (generated here: convex parts cut from a box,
// with clefts, seams and chamfers, ambient occlusion baked per vertex) under
// an affine transform. Placement reads the rock relief plan (w, the cells'
// drawn slope and aspect, rock_at's parts) and the drawn ground; it never
// changes either. The unit tests (gdext/tests/crags_test.cpp) use this file
// without Godot.

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "terrain/ground.hpp"
#include "terrain/terrain_data.hpp"

namespace unmapped::terrain {

struct RockPlan;    // rock_relief.hpp
struct DetailPlan;  // detail.hpp
struct WaterGap;    // rock_relief.hpp

// --- Prototypes (5.0 item 3, 5.1) -------------------------------------------------------

inline constexpr int CRAG_LARGE = 0;
inline constexpr int CRAG_MEDIUM = 1;
inline constexpr int CRAG_SMALL = 2;
inline constexpr int CRAG_CLASSES = 3;
inline constexpr std::array<int, CRAG_CLASSES> CRAG_CLASS_PROTOS = {6, 4, 4};
inline constexpr std::array<int, CRAG_CLASSES> CRAG_CLASS_FIRST = {0, 6, 10};
inline constexpr int CRAG_PROTOS = 14;
inline constexpr int CRAG_LODS = 3;  // 0 fractured, 1 plain parts, 2 one hull (far)
inline constexpr std::uint64_t CRAG_KEY = 0x6372616773313362ull;  // "crags13b"
// Triangle caps per LOD (U206).
inline constexpr std::array<std::size_t, CRAG_LODS> CRAG_TRI_CAP = {1400, 420, 36};

[[nodiscard]] constexpr int crag_proto_class(int p) noexcept {
    return p < CRAG_CLASS_FIRST[1] ? CRAG_LARGE : p < CRAG_CLASS_FIRST[2] ? CRAG_MEDIUM : CRAG_SMALL;
}

// A prototype mesh in unit space: the box [-0.5, 0.5] x [0, 1] x [-0.5, 0.5],
// Y up, front (-Z) downslope. Flat faces; per vertex the baked ambient
// occlusion (0 dark to 1 open) and the height in the box (0 to 1).
struct CragMesh {
    std::vector<float> positions;  // x, y, z per vertex
    std::vector<float> normals;
    std::vector<float> ao;
    [[nodiscard]] std::size_t vertices() const noexcept { return ao.size(); }
    [[nodiscard]] std::size_t triangles() const noexcept { return ao.size() / 3; }
};
// The prototype p (0 to CRAG_PROTOS - 1) at a LOD, from the world's seed.
// LOD 2 is the same hull for every prototype of a class (the far tiles draw
// one mesh per class).
[[nodiscard]] CragMesh build_crag_mesh(std::uint64_t seed, int p, int lod);
// The number of convex parts of prototype p (its joints and seams).
[[nodiscard]] int crag_mesh_parts(std::uint64_t seed, int p);

// --- Placement (5.0 items 1, 2 and 4; 5.2) -----------------------------------------------

inline constexpr std::int64_t CRAG_GRID_MM = 11000;
inline constexpr std::int64_t BOULDER_GRID_MM = 20000;
inline constexpr std::int64_t SMALL_GRID_MM = 6000;
// The slopes below are drawn slopes at the target relief (k 0.4 on today's
// worlds, spec 3): world slope g x CRAG_TARGET_KQ / the height calibration,
// so that placement is the same at every --relief (invariant 5).
inline constexpr std::int64_t CRAG_TARGET_KQ = 400;
// Acceptance per mille at full w: crags on steep ground (gd >= CRAG_GD_STEEP,
// 30 deg drawn), a ramp from CRAG_P_MID at CRAG_GD_MID (20 deg) up to it,
// CRAG_P_LOW below.
inline constexpr std::int64_t CRAG_GD_STEEP = 185;
inline constexpr std::int64_t CRAG_GD_MID = 116;
inline constexpr std::int64_t CRAG_P_STEEP = 960;
inline constexpr std::int64_t CRAG_P_MID = 220;
inline constexpr std::int64_t CRAG_P_LOW = 25;
inline constexpr std::int64_t CRAG_P_RIDGE = 800;  // on ridges and summits whatever the slope
inline constexpr std::int64_t SNOW_P_PM = 250;   // on snow-covered ground below 30 deg
inline constexpr std::int64_t CRAG_W_MIN = 150;   // w at the centre
inline constexpr std::int64_t CRAG_W_FULL = 550;  // w from which the acceptance is full
inline constexpr std::int64_t BOULDER_P_SITE = 520;  // riser foot, bench, gully floor
inline constexpr std::int64_t BOULDER_P_SLOPE = 110;
inline constexpr std::int64_t BOULDER_W_MIN = 60;
inline constexpr std::int64_t SMALL_P = 620;
inline constexpr std::int64_t SMALL_W_MIN = 80;
// Ridges and summits: the ground (at the target relief) above the mean of
// its four neighbours RIDGE_STEP_M away by more than RIDGE_RISE_M.
inline constexpr float RIDGE_STEP_M = 48.0f;
inline constexpr float RIDGE_RISE_M = 1.5f;
// Ranges (metres; 5.4 and 5.0 item 5).
inline constexpr float CRAG_LOD0_END = 200.0f;
inline constexpr float CRAG_LOD1_END = 600.0f;
inline constexpr float SMALL_END = 110.0f;
inline constexpr float CRAG_FAR_END_FLAT = 6000.0f;
inline constexpr float CRAG_FAR_END_VR = 4000.0f;
// Chunks: LOD 0 nodes per 256 m, LOD 1 per 512 m, LOD 2 per 1,024 m.
inline constexpr int CRAG_CHUNK_M = 256;
inline constexpr int CRAG_MID_CHUNK_M = 512;
inline constexpr int CRAG_FAR_TILE_M = 1024;
// The far tiles hold the large class and medium pieces at least this wide.
inline constexpr float CRAG_FAR_MIN_M = 6.0f;

// What placement reads. Pointers and spans must outlive every use.
struct CragInputs {
    const RockPlan* rock = nullptr;
    const DetailPlan* plan = nullptr;
    const GroundField* field = nullptr;   // the drawn ground (R included)
    const GroundCells* cells = nullptr;   // rock_variant and snow_line (may be null)
    // The water gap for boulders and small pieces: the rock plan's with every
    // reach at GAP_MM (ribbons included; their 98.6 m guards Terrain3D's LOD
    // surfaces, which a piece does not touch). Null: the rock plan's own.
    const WaterGap* gap = nullptr;
    std::uint64_t seed = 0;
    int density_pm = 1000;        // scales the crag and boulder acceptance
    int small_density_pm = 1000;  // scales the small pieces'
    int threads = 1;
    [[nodiscard]] bool on() const noexcept { return rock != nullptr && plan != nullptr && field != nullptr; }
};

// One piece: prototype `proto` under the affine map world = origin + B unit,
// B's columns the piece's local X, Y and Z axes times its width, height and
// depth (metres).
struct CragPiece {
    std::array<float, 3> origin{};
    std::array<float, 9> basis{};  // column-major: X axis (3), Y axis (3), Z axis (3)
    float ground = 0.0f;           // the drawn ground at the seat (the contact shading's base)
    float size = 0.0f;             // the largest of width and depth
    std::uint8_t proto = 0;
    std::uint8_t cls = 0;
    std::uint8_t rock_id = 11;     // the centre cell's rock overlay id
    std::uint8_t snow = 0;         // the centre cell's snow_line
    std::uint32_t key = 0;         // the square's hash (32 bits) and the piece's index in it
    // The footprint: the box's base rectangle in XZ, centre and half extents
    // along two axes (unit).
    float fx = 0.0f, fz = 0.0f;
    float ux = 1.0f, uz = 0.0f;    // first axis (unit, XZ)
    float hu = 0.0f, hv = 0.0f;    // half extents along (ux, uz) and (-uz, ux)
};

// The pieces of the crag and boulder grids, whole map, sorted by
// (chunk row, chunk column) of CRAG_CHUNK_M, then by class, square row,
// square column and index within the square.
struct CragSet {
    int n = 0;                    // coarse cells per side
    float origin = 0.0f;          // -8 n
    std::vector<CragPiece> pieces;
    int chunks = 0;               // per side
    std::vector<std::uint32_t> chunk_first;  // chunks * chunks + 1
    // Counts.
    std::uint64_t crags = 0;      // accepted crag squares
    std::uint64_t boulders = 0;   // accepted boulder squares
    std::array<std::uint64_t, CRAG_CLASSES> by_class{};
    double place_ms = 0.0;
    [[nodiscard]] std::size_t bytes() const noexcept {
        return pieces.size() * sizeof(CragPiece) + chunk_first.size() * 4;
    }
};

[[nodiscard]] CragSet place_crags(const CragInputs& in);
// Rock ground in the wider sense at (X, Z) (per mille): the larger of rk and the
// ground's rock share, times the pad factor and the water gap of w. Every
// piece's centre and base corners have it above 0.
[[nodiscard]] std::int64_t crag_ground_w(const CragInputs& in, float X, float Z);
// The same squares, only rows z0 <= gz < z1 of the given grid (the unit tests'
// order-free check): crags (kind 0), boulders (1), small (2).
[[nodiscard]] std::vector<CragPiece> place_grid_rows(const CragInputs& in, int kind, std::int64_t gz0, std::int64_t gz1);
// The small pieces whose squares' centres lie in [x0, x1) x [z0, z1) (world m).
[[nodiscard]] std::vector<CragPiece> place_small(const CragInputs& in, float x0, float z0, float x1, float z1);

// A footprint test: (X, Z) inside the piece's base rectangle widened by margin.
[[nodiscard]] bool crag_piece_covers(const CragPiece& p, float X, float Z, float margin) noexcept;

// The pieces near a region with the small pieces of that region, for the
// give-way tests of 5.3 (trees, snags, shrubs and cover).
class CragIndex {
public:
    CragIndex() = default;
    // Terrain cells x0 <= x < x1, y0 <= y < y1 (16 m); pieces reaching them.
    CragIndex(const CragSet& set, const CragInputs* small, int x0, int y0, int x1, int y1);
    [[nodiscard]] bool covers(float X, float Z, float margin) const noexcept;
    [[nodiscard]] std::size_t size() const noexcept { return pieces_.size(); }

private:
    std::vector<CragPiece> pieces_;
    float x0_ = 0.0f, z0_ = 0.0f;
    int w_ = 0, h_ = 0;  // 16 m bins
    std::vector<std::uint32_t> first_;
    std::vector<std::uint32_t> ids_;
};

// --- Instances ------------------------------------------------------------------------------

// 20 floats per piece: the 3 x 4 transform by rows (V3D-03 7.2), the colour
// (rgb linear tint, a the snow weight), custom (ground, size, 0, 0).
inline constexpr int CRAG_FLOATS = 20;
// tints: linear factors by rock id (0 to 16), as boulder_buffer_tinted.
void crag_instance(const CragPiece& p, const std::array<std::array<float, 3>, 17>& tints, float* out) noexcept;

// --- Coverage (5.0 item 1) -----------------------------------------------------------------

struct CragCoverage {
    std::uint64_t points = 0;      // steep rock sample points (gd >= 185, rk >= 500, w > 0)
    std::uint64_t covered = 0;     // under a crag or boulder footprint
    std::uint64_t mid_points = 0;  // gd 116 to 184
    std::uint64_t mid_covered = 0;
    [[nodiscard]] std::int64_t steep_pm() const noexcept { return points == 0 ? 0 : static_cast<std::int64_t>(covered * 1000 / points); }
    [[nodiscard]] std::int64_t mid_pm() const noexcept { return mid_points == 0 ? 0 : static_cast<std::int64_t>(mid_covered * 1000 / mid_points); }
};
// Sample points on an 8 m lattice over the map (small pieces not counted).
[[nodiscard]] CragCoverage crag_coverage(const CragInputs& in, const CragSet& set);

// --- Options, status, bench (6) --------------------------------------------------------------

[[nodiscard]] std::optional<int> parse_crag_density(std::string_view v) noexcept;
[[nodiscard]] std::string crag_density_refusal(std::string_view v);
[[nodiscard]] std::optional<int> parse_crag_far_end(std::string_view v) noexcept;
[[nodiscard]] std::string crag_far_end_refusal(std::string_view v);
inline constexpr const char* CRAGS_OFF_STATUS = "rock: off";
// "rock: <c> crags, <b> boulder clusters; <l> large, <m> medium pieces, small near only; <t> far tiles; placed in <ms> ms".
[[nodiscard]] std::string crag_status_text(const CragSet& s, int far_tiles);
// "rock coverage: steep <a> permille, 20 to 30 deg <b> permille of <n> points".
[[nodiscard]] std::string crag_coverage_text(const CragCoverage& c);

}  // namespace unmapped::terrain
