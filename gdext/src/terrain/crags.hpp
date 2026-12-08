#pragma once

// Placed rock of the 3D terrain preview (spec V3D-13 section 5, part 13b;
// r6's 5.0a: bursty, varied rock).
//
// Plain C++, no Godot types. A keyed geology field (districts of 300 to
// 1,200 m and pockets of 40 to 150 m, crag_geology) picks for each place a
// character, a density and the weights of five rock families: A jointed
// outcrops, B rounded boulders and tors, C large masses (buttresses, walls,
// slabs), D low slabs and pavement, E block fields; what no family takes is
// bare ground. Each family has its own keyed grid; a sixth grid of small
// pieces is made per region on demand (near only). Each piece is one
// instance of a prototype mesh (generated here, ambient occlusion baked per
// vertex) under an affine transform. Placement reads the rock relief plan
// (w, the cells' drawn slope and aspect, rock_at's parts) and the drawn
// ground; it never changes either. The unit tests (gdext/tests/crags_test.cpp)
// use this file without Godot.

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

// --- Families and prototypes (5.0a items 2 and 7) ----------------------------------------------

inline constexpr int FAM_A = 0;  // jointed outcrop
inline constexpr int FAM_B = 1;  // rounded boulders and tors
inline constexpr int FAM_C = 2;  // large masses
inline constexpr int FAM_D = 3;  // low slabs and pavement
inline constexpr int FAM_E = 4;  // block fields
inline constexpr int CRAG_FAMILIES = 5;
inline constexpr std::array<const char*, CRAG_FAMILIES> CRAG_FAMILY_NAMES = {"A", "B", "C", "D", "E"};
// 16 base prototypes; every instance is varied further in the shader (5.0b item 3: a keyed
// displacement of its own), so no two pieces share a shape. Few prototypes keep the node count
// (draw calls) of 5.0a item 6.
inline constexpr std::array<int, CRAG_FAMILIES + 1> CRAG_FAMILY_FIRST = {0, 4, 7, 10, 13, 16};
inline constexpr int CRAG_PROTOS = 16;
inline constexpr int CRAG_LODS = 3;  // icosphere levels 3, 2 and (one hull per family, far) 1
inline constexpr std::uint64_t CRAG_KEY = 0x6372616773313362ull;  // "crags13b"
// Triangle caps per LOD (U206).
inline constexpr std::array<std::size_t, CRAG_LODS> CRAG_TRI_CAP = {1280, 80, 20};

[[nodiscard]] constexpr int crag_proto_family(int p) noexcept {
    int f = 0;
    while (f + 1 < CRAG_FAMILIES && p >= CRAG_FAMILY_FIRST[static_cast<std::size_t>(f + 1)]) {
        ++f;
    }
    return f;
}

// Size classes of the streaming (by the piece's size, not its family).
inline constexpr int CRAG_LARGE = 0;   // size >= CRAG_FAR_MIN_M: drawn to the far end as its family's hull
inline constexpr int CRAG_MEDIUM = 1;  // in the near and mid chunks of the list
inline constexpr int CRAG_SMALL = 2;   // the small grid, made per region on demand
inline constexpr int CRAG_CLASSES = 3;

// A prototype mesh in unit space: the box [-0.5, 0.5] x [0, 1] x [-0.5, 0.5],
// Y up (5.0b item 3: a noise-deformed icosphere with cut facets and terraces).
// Per vertex the baked occlusion from concavity (0 dark to 1 open).
struct CragMesh {
    std::vector<float> positions;  // x, y, z per vertex
    std::vector<float> normals;
    std::vector<float> ao;
    [[nodiscard]] std::size_t vertices() const noexcept { return ao.size(); }
    [[nodiscard]] std::size_t triangles() const noexcept { return ao.size() / 3; }
};
// The prototype p (0 to CRAG_PROTOS - 1) at a LOD, from the world's seed.
// LOD 2 is the same hull for every prototype of a family.
[[nodiscard]] CragMesh build_crag_mesh(std::uint64_t seed, int p, int lod);

// --- The geology field (5.0a item 1) -------------------------------------------------------------

inline constexpr int GEO_BARE = 0;
inline constexpr int GEO_BOULDER = 1;
inline constexpr int GEO_BUTTRESS = 2;
inline constexpr int GEO_PAVEMENT = 3;
inline constexpr int GEO_JOINTED = 4;
inline constexpr int GEO_SCREE = 5;
inline constexpr int GEO_CHARACTERS = 6;
inline constexpr std::array<const char*, GEO_CHARACTERS> GEO_CHARACTER_NAMES = {"bare", "boulder", "buttress", "pavement", "jointed", "scree"};
inline constexpr std::array<int, GEO_CHARACTERS> GEO_CHARACTER_PCT = {18, 18, 22, 12, 13, 17};
// Family weights per character (A, B, C, D, E), per mille.
inline constexpr std::array<std::array<int, CRAG_FAMILIES>, GEO_CHARACTERS> GEO_WEIGHTS = {{
    {0, 120, 0, 120, 40},     // bare
    {0, 1000, 150, 250, 200}, // boulder
    {0, 120, 1000, 80, 450},  // buttress
    {0, 300, 100, 1000, 120}, // pavement
    {0, 80, 700, 150, 450},   // jointed (A in its blobs)
    {0, 250, 400, 100, 1000}, // scree
}};
// A blob chance per character (per mille).
inline constexpr std::array<int, GEO_CHARACTERS> GEO_A_BLOB_PM = {0, 40, 120, 40, 500, 100};
inline constexpr float GEO_DISTRICT_M = 640.0f;
inline constexpr float GEO_WARP_M = 120.0f;
inline constexpr float GEO_WARP_WAVE_M = 400.0f;
inline constexpr float GEO_POCKET_M = 96.0f;

struct Geology {
    std::uint32_t district = 0;  // the district's id (its site's square)
    std::uint32_t pocket = 0;
    int character = GEO_BARE;    // the district's
    int local = GEO_BARE;        // the pocket's (the district's, or another for 22 % of pockets)
    float density = 0.0f;        // district density times the pocket's factor
    bool blob = false;           // inside an A blob
    std::array<float, CRAG_FAMILIES> w{};  // family weights (0 to 1)
};
[[nodiscard]] Geology crag_geology(std::uint64_t seed, float X, float Z) noexcept;

// --- Placement (5.0a item 2) ---------------------------------------------------------------------

// Grids by kind: the families A to E, then the small pieces (kind 5).
inline constexpr int CRAG_KIND_SMALL = 5;
inline constexpr int CRAG_KINDS = 6;
inline constexpr std::array<std::int64_t, CRAG_KINDS> CRAG_GRID_MM = {8000, 15000, 12000, 12000, 14000, 6000};
// Acceptance at full weight and density, per mille.
inline constexpr std::array<std::int64_t, CRAG_KINDS> CRAG_P = {1000, 600, 1000, 1000, 900, 450};
// The slopes below are drawn slopes at the target relief (k 0.4 on today's
// worlds, spec 3): world slope g x CRAG_TARGET_KQ / the height calibration,
// so that placement is the same at every --relief (invariant 5).
inline constexpr std::int64_t CRAG_TARGET_KQ = 400;
inline constexpr std::int64_t CRAG_GD_STEEP = 185;  // 30 deg drawn
inline constexpr std::int64_t CRAG_GD_MID = 116;    // 20 deg
inline constexpr std::int64_t CRAG_GD_A = 86;       // 15 deg: A from here
inline constexpr std::int64_t CRAG_GD_C = 149;      // 25 deg: C from here (else risers and ridges)
inline constexpr std::int64_t CRAG_GD_D = 260;      // 39 deg: D x 0.3 above
inline constexpr std::int64_t SNOW_P_PM = 250;      // on snow-held ground below 30 deg
inline constexpr std::int64_t CRAG_W_MIN = 150;     // w at the centre for A, C (and E on rk rock)
inline constexpr std::int64_t CRAG_W_FULL = 550;    // w from which the acceptance is full
inline constexpr std::int64_t CRAG_GROUND_W_MIN = 60;
// Ridges and summits: the ground (at the target relief) above the mean of
// its four neighbours RIDGE_STEP_M away by more than RIDGE_RISE_M.
inline constexpr float RIDGE_STEP_M = 48.0f;
inline constexpr float RIDGE_RISE_M = 1.5f;
// Ranges (metres; 5.0a item 4).
inline constexpr float CRAG_LOD0_END = 100.0f;
inline constexpr float CRAG_LOD1_END = 600.0f;
inline constexpr float CRAG_END_PER_M = 55.0f;  // a piece's own end: 55 x its size
inline constexpr float SMALL_END = 132.0f;      // the largest small piece's end
inline constexpr float CRAG_FAR_END_FLAT = 6000.0f;
inline constexpr float CRAG_FAR_END_VR = 4000.0f;
// Chunks: LOD 0 nodes per 256 m, LOD 1 per 512 m, LOD 2 per 2,048 m tile.
inline constexpr int CRAG_CHUNK_M = 256;
inline constexpr int CRAG_MID_CHUNK_M = 512;
inline constexpr int CRAG_FAR_TILE_M = 2048;
// The far tiles hold the pieces at least this wide.
inline constexpr float CRAG_FAR_MIN_M = 12.0f;
// The largest reach of a footprint (half diagonal; C: 60 x 24 m).
inline constexpr float CRAG_REACH_MAX_M = 33.0f;

// A piece's own end (metres, before the LOD scale).
// Pieces below CRAG_FAR_MIN_M end with LOD 1 at the latest (they sink out by then, 5.0b item 6).
[[nodiscard]] constexpr float crag_end(float size) noexcept {
    return size >= CRAG_FAR_MIN_M ? 1.0e6f : CRAG_END_PER_M * size < CRAG_LOD1_END ? CRAG_END_PER_M * size : CRAG_LOD1_END;
}

// What placement reads. Pointers and spans must outlive every use.
struct CragInputs {
    const RockPlan* rock = nullptr;
    const DetailPlan* plan = nullptr;
    const GroundField* field = nullptr;   // the drawn ground (R included)
    const GroundCells* cells = nullptr;   // rock_variant, rock and snow_line (may be null)
    // The water gap for every piece but on rk rock: the rock plan's with
    // every reach at GAP_MM. Null: the rock plan's own.
    const WaterGap* gap = nullptr;
    std::uint64_t seed = 0;
    int density_pm = 1000;        // scales the families' acceptance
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
    std::uint8_t cls = 0;          // CRAG_LARGE, CRAG_MEDIUM or CRAG_SMALL
    std::uint8_t family = 0;
    std::uint8_t snow = 0;         // snow_line times the drawn-slope hold
    std::uint8_t t15 = 0;          // texture weights of ids 15 and 16 (of 255; 11 takes the rest)
    std::uint8_t t16 = 0;
    std::uint8_t rock_id = 11;     // the centre cell's rock overlay id
    std::uint8_t material = 0;     // the rock material (0 to CRAG_MATERIALS - 1, 5.0b item 5)
    std::uint32_t key = 0;         // the square's hash (28 bits) and the piece's index in it
    // The footprint: the box's base rectangle in XZ, centre and half extents
    // along two axes (unit).
    float fx = 0.0f, fz = 0.0f;
    float ux = 1.0f, uz = 0.0f;    // first axis (unit, XZ)
    float hu = 0.0f, hv = 0.0f;    // half extents along (ux, uz) and (-uz, ux)
};

// The pieces of the five family grids, whole map, sorted by (chunk row,
// chunk column) of CRAG_CHUNK_M, then by family, square row, square column
// and index within the square.
struct CragSet {
    int n = 0;                    // coarse cells per side
    float origin = 0.0f;          // -8 n
    std::vector<CragPiece> pieces;
    int chunks = 0;               // per side
    std::vector<std::uint32_t> chunk_first;  // chunks * chunks + 1
    std::array<std::uint64_t, CRAG_FAMILIES> squares{};  // accepted squares per family
    std::array<std::uint64_t, CRAG_FAMILIES> by_family{};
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
// The same squares, only rows z0 <= gz < z1 of the given grid (kind 0 to 5;
// the unit tests' order-free check).
[[nodiscard]] std::vector<CragPiece> place_grid_rows(const CragInputs& in, int kind, std::int64_t gz0, std::int64_t gz1);
// The small pieces whose squares' centres lie in [x0, x1) x [z0, z1) (world m).
[[nodiscard]] std::vector<CragPiece> place_small(const CragInputs& in, float x0, float z0, float x1, float z1);

// A footprint test: (X, Z) inside the piece's base rectangle widened by margin.
[[nodiscard]] bool crag_piece_covers(const CragPiece& p, float X, float Z, float margin) noexcept;

// The pieces near a region with the small pieces of that region, for the
// give-way tests of 5.3 (trees, snags, shrubs and cover) and the coverage.
class CragIndex {
public:
    CragIndex() = default;
    // Terrain cells x0 <= x < x1, y0 <= y < y1 (16 m); pieces reaching them.
    CragIndex(const CragSet& set, const CragInputs* small, int x0, int y0, int x1, int y1);
    [[nodiscard]] bool covers(float X, float Z, float margin) const noexcept;
    // The first covering piece (or null).
    [[nodiscard]] const CragPiece* cover(float X, float Z, float margin) const noexcept;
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
// (rgb a linear brightness, a the snow weight), custom (the ground's height in
// unit Y at the centre, the material plus its weathering (0 to 0.99), the
// ground's texture weights of 15 and 16 packed as 256 w15 + w16 (each 0 to
// 255), the piece's own end).
inline constexpr int CRAG_FLOATS = 20;
// The rock materials (5.0b item 5): dark_rock, dark_rock_02, lichen_rock, rock_boulder_dry.
inline constexpr int CRAG_MATERIALS = 4;
inline constexpr std::array<const char*, CRAG_MATERIALS> CRAG_MATERIAL_NAMES = {"dark_rock", "dark_rock_02", "lichen_rock", "rock_boulder_dry"};
// Their brightness against the ground's rock tone.
inline constexpr std::array<float, CRAG_MATERIALS> CRAG_MATERIAL_TONE = {0.82f, 0.92f, 1.0f, 1.15f};
void crag_instance(const CragPiece& p, float* out) noexcept;
// The distance at which a piece switches from LOD 0 to LOD 1 (5.0b item 6): its own end
// when that comes first, else 6 x its size within CRAG_SWITCH_MIN to CRAG_LOD0_END.
inline constexpr float CRAG_SWITCH_MIN = 30.0f;
inline constexpr float CRAG_SWITCH_PER_END = 6.0f / CRAG_END_PER_M;
[[nodiscard]] constexpr float crag_switch(float size) noexcept {
    const float e = crag_end(size);
    if (e <= CRAG_LOD0_END) {
        return CRAG_LOD0_END;
    }
    const float s = e * CRAG_SWITCH_PER_END;
    return s < CRAG_SWITCH_MIN ? CRAG_SWITCH_MIN : s > CRAG_LOD0_END ? CRAG_LOD0_END : s;
}
// Whether a piece is drawn by a LOD's nodes: LOD 0 all, LOD 1 those whose
// end passes CRAG_LOD0_END, LOD 2 the large class.
[[nodiscard]] constexpr bool crag_in_lod(const CragPiece& p, int lod) noexcept {
    return lod == 0 ? true : lod == 1 ? crag_end(p.size) > CRAG_LOD0_END : p.cls == CRAG_LARGE;
}

// --- Coverage (5.0a item 3) -----------------------------------------------------------------

struct CragCoverage {
    std::uint64_t points = 0;      // steep rock sample points (gd >= 185, rk >= 500, w > 0)
    std::uint64_t covered = 0;     // under a footprint of the list (small pieces not counted)
    std::array<std::uint64_t, CRAG_FAMILIES> by_family{};  // steep points covered, by the first covering piece's family
    std::uint64_t mid_points = 0;  // gd 116 to 184
    std::uint64_t mid_covered = 0;
    std::uint64_t off_points = 0;  // the wider rock ground off rk rock (rk < 500), any slope
    std::uint64_t off_covered = 0;
    // The spread over districts with at least COVER_DISTRICT_MIN steep points (per mille).
    int districts = 0;
    std::array<int, 4> district_pm{};  // p10, p50, p90, max
    // The spread over 200 m tiles with at least 100 steep points: the standard deviation (per mille).
    int tiles = 0;
    int tile_sd_pm = 0;
    // Per character: its largest district (most steep points): the centroid cell, points, coverage (per mille).
    struct Example {
        int cx = -1, cy = -1;
        std::uint64_t points = 0;
        int pm = 0;
    };
    std::array<Example, GEO_CHARACTERS> examples{};
    [[nodiscard]] std::int64_t steep_pm() const noexcept { return points == 0 ? 0 : static_cast<std::int64_t>(covered * 1000 / points); }
    [[nodiscard]] std::int64_t mid_pm() const noexcept { return mid_points == 0 ? 0 : static_cast<std::int64_t>(mid_covered * 1000 / mid_points); }
    [[nodiscard]] std::int64_t off_pm() const noexcept { return off_points == 0 ? 0 : static_cast<std::int64_t>(off_covered * 1000 / off_points); }
};
inline constexpr std::uint64_t COVER_DISTRICT_MIN = 200;
// Sample points on an 8 m lattice over the map (small pieces not counted).
[[nodiscard]] CragCoverage crag_coverage(const CragInputs& in, const CragSet& set);

// --- Options, status, bench (6) --------------------------------------------------------------

[[nodiscard]] std::optional<int> parse_crag_density(std::string_view v) noexcept;
[[nodiscard]] std::string crag_density_refusal(std::string_view v);
[[nodiscard]] std::optional<int> parse_crag_far_end(std::string_view v) noexcept;
[[nodiscard]] std::string crag_far_end_refusal(std::string_view v);
inline constexpr const char* CRAGS_OFF_STATUS = "rock: off";
// "rock: <n> pieces (A <a>, B <b>, C <c>, D <d>, E <e>); <l> large, <m> medium, small near only; <t> far tiles; placed in <ms> ms".
[[nodiscard]] std::string crag_status_text(const CragSet& s, int far_tiles);
// "rock coverage: steep <a> permille of <n> points (A <a> B <b> C <c> D <d> E <e>), 20 to 30 deg <b> permille,
//  off rk <o> permille; <k> districts p10 <..> p50 <..> p90 <..> max <..>; 200 m tiles sd <s> permille".
[[nodiscard]] std::string crag_coverage_text(const CragCoverage& c);
// "rock districts: bare <cx> <cy> <pm> permille of <n>, boulder ..." (the largest district of each character).
[[nodiscard]] std::string crag_district_text(const CragCoverage& c);

// --- Pattern and heights (5.0b items 1, 2 and 8; test U216) ------------------------------------

// Within each district, over the pieces of PATTERN_MIN_M or more (small pieces not counted):
// the nearest neighbour's direction against the local contour, the X axes against the contour,
// the spread of the nearest-neighbour spacing, neighbours with the same prototype, and twins
// (the same prototype, size within 10 %, up axes within 5 deg). Per mille.
inline constexpr float PATTERN_MIN_M = 3.0f;
struct CragPattern {
    std::uint64_t pieces = 0;
    int nn_contour_pm = 0;   // nearest neighbour within 15 deg of the contour (uniform: 167)
    int yaw_contour_pm = 0;  // X axis within 15 deg of the contour (uniform: 167)
    int nn_cv_pm = 0;        // median over districts (30 pieces or more) of the spacing's coefficient of variation
    int same_proto_pm = 0;
    int twin_pm = 0;      // also X axes within 10 deg
    int collinear_pm = 0;  // the two nearest neighbours on opposite sides within 20 deg of a line (uniform: 111)
};
[[nodiscard]] CragPattern crag_pattern(const CragInputs& in, const CragSet& set);
// The rise of a piece: its top (unit (0, 1, 0)) above the drawn ground at its centre (metres).
[[nodiscard]] float crag_rise(const CragInputs& in, const CragPiece& p);
struct CragHeights {
    std::uint64_t pieces = 0;
    float p50 = 0.0f, p90 = 0.0f, max = 0.0f;
    std::uint64_t wide = 0;       // pieces 8 m or wider
    std::uint64_t wide_tall = 0;  // of them, rise above a quarter of the width
};
[[nodiscard]] CragHeights crag_heights(const CragInputs& in, const CragSet& set);
// "rock heights: rise p50 <a> m p90 <b> m max <c> m; <t> of <w> pieces 8 m or wider rise above a quarter of their width"
[[nodiscard]] std::string crag_heights_text(const CragHeights& h);
[[nodiscard]] std::string crag_pattern_text(const CragPattern& p);

}  // namespace unmapped::terrain
