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

// --- Families, forms and prototypes (5.0a item 2, 5.0c item 3) -----------------------------------

inline constexpr int FAM_A = 0;  // jointed outcrop
inline constexpr int FAM_B = 1;  // rounded boulders and tors
inline constexpr int FAM_C = 2;  // large masses
inline constexpr int FAM_D = 3;  // low slabs and pavement
inline constexpr int FAM_E = 4;  // block fields
inline constexpr int CRAG_FAMILIES = 5;
inline constexpr std::array<const char*, CRAG_FAMILIES> CRAG_FAMILY_NAMES = {"A", "B", "C", "D", "E"};
// Forms (5.0c item 3): the shape of a piece, drawn per piece from its family's table.
inline constexpr int FORM_TOR = 0;
inline constexpr int FORM_WHALEBACK = 1;
inline constexpr int FORM_BLOCK = 2;
inline constexpr int FORM_SLAB = 3;
inline constexpr int FORM_WEDGE = 4;
inline constexpr int FORM_FIN = 5;
inline constexpr int FORM_SPLIT = 6;
inline constexpr int FORM_STACK = 7;
inline constexpr int FORM_MASS = 8;
inline constexpr int FORM_PAVEMENT = 9;
inline constexpr int CRAG_FORMS = 10;
inline constexpr std::array<const char*, CRAG_FORMS> CRAG_FORM_NAMES = {"tor", "whaleback", "block", "slab", "wedge",
                                                                      "fin", "split", "stack", "mass", "pavement"};
// Angular or slabby forms (the rest are rounded).
[[nodiscard]] constexpr bool crag_form_angular(int f) noexcept {
    return f == FORM_BLOCK || f == FORM_SLAB || f == FORM_WEDGE || f == FORM_FIN || f == FORM_MASS || f == FORM_PAVEMENT;
}
// Forms of two parts (two closed shells in one mesh).
[[nodiscard]] constexpr bool crag_form_two_part(int f) noexcept { return f == FORM_SPLIT || f == FORM_STACK; }
// 16 prototypes, each of one form; every instance is varied further in the shader (5.0b item 3).
// Few prototypes keep the node count (draw calls) of 5.0a item 6.
inline constexpr int CRAG_PROTOS = 16;
inline constexpr std::array<int, CRAG_PROTOS> CRAG_PROTO_FORM = {FORM_TOR,   FORM_TOR,   FORM_WHALEBACK, FORM_WHALEBACK, FORM_BLOCK, FORM_BLOCK,
                                                                 FORM_SLAB,  FORM_SLAB,  FORM_WEDGE,     FORM_WEDGE,     FORM_FIN,   FORM_SPLIT,
                                                                 FORM_STACK, FORM_MASS,  FORM_MASS,      FORM_PAVEMENT};
inline constexpr int CRAG_LODS = 3;  // icosphere levels 2 (3 for masses), 1 and 0 (the far hull)
inline constexpr std::uint64_t CRAG_KEY = 0x6372616773313362ull;  // "crags13b"
// Triangle caps per LOD (U206; two-part forms double a level's 320, 80 and 20).
inline constexpr std::array<std::size_t, CRAG_LODS> CRAG_TRI_CAP = {1280, 160, 40};

// Size classes of the streaming (by the piece's size, not its family).
inline constexpr int CRAG_LARGE = 0;   // size >= CRAG_FAR_MIN_M: drawn to the far end as its own far hull
inline constexpr int CRAG_MEDIUM = 1;  // in the near and mid chunks of the list
inline constexpr int CRAG_SMALL = 2;   // the small grid, made per region on demand (LOD 0 only)
inline constexpr int CRAG_CLASSES = 3;

// A prototype mesh in unit space: the box [-0.5, 0.5] x [0, 1] x [-0.5, 0.5],
// Y up (5.0b item 3: a noise-deformed icosphere with cut facets and terraces).
// Per vertex the baked occlusion from concavity (0 dark to 1 open).
struct CragMesh {
    std::vector<float> positions;  // x, y, z per vertex
    std::vector<float> normals;
    std::vector<float> ao;
    std::uint8_t parts = 1;        // closed shells (two for split and stack)
    [[nodiscard]] std::size_t vertices() const noexcept { return ao.size(); }
    [[nodiscard]] std::size_t triangles() const noexcept { return ao.size() / 3; }
};
// The prototype p (0 to CRAG_PROTOS - 1) at a LOD, from the world's seed:
// the same shape at icosphere levels 2 (3 for masses), 1 and 0.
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
// The slopes below are drawn slopes at the target relief, the true surface
// (relief k 0.4 of the relief reading, --relief 1 since P1-07; spec 3 and
// 16): relief slope g x CRAG_TARGET_KQ / the height calibration, so that
// placement is the same at every --relief (invariant 5).
inline constexpr std::int64_t CRAG_TARGET_KQ = TRUE_KQ;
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
// Ranges (metres at every quality; 5.0c item 2). A piece's own end E, its LOD 0 to 1 switch S01 and,
// for the large class, LOD 1 to the far hull at CRAG_S12; every distance times the piece's spread.
inline constexpr float CRAG_S12 = 600.0f;
inline constexpr float CRAG_LOD1_END = CRAG_S12;
inline constexpr float CRAG_END_PER_M = 55.0f;   // medium: 55 x its size,
inline constexpr float CRAG_MEDIUM_END_MIN = 250.0f;  // within 250
inline constexpr float CRAG_MEDIUM_END_MAX = 600.0f;  // and 600 m
inline constexpr float SMALL_END_BASE = 30.0f;   // small: 30 + 60 x its size,
inline constexpr float SMALL_END_PER_M = 60.0f;
inline constexpr float SMALL_END_MIN = 50.0f;    // within 50
inline constexpr float SMALL_END = 150.0f;       // and 150 m
inline constexpr float CRAG_S01_PER_M = 16.0f;   // S01: 16 x the size,
inline constexpr float CRAG_S01_MIN = 10.0f;     // within 10
inline constexpr float CRAG_S01_MAX = 120.0f;    // and 120 m
inline constexpr float CRAG_FADE = 0.2f;         // the end fade: 0.8 E to E
inline constexpr float CRAG_X01 = 0.1f;          // the cross-fade at S01: +-10 %
inline constexpr float CRAG_X12 = 0.08f;         // at S12: +-8 %
inline constexpr float CRAG_END_LARGE = 1.0e6f;  // a large piece's end in its instance (the far end rules)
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
// The largest displacement of the shader's per-instance variation, in unit space (5.0b item 3).
inline constexpr float CRAG_DISPLACE_MAX = 0.16f;

[[nodiscard]] constexpr float crag_clamp(float v, float lo, float hi) noexcept { return v < lo ? lo : v > hi ? hi : v; }
// A piece's own end (metres, before its spread; CRAG_END_LARGE for the large class).
[[nodiscard]] constexpr float crag_end(float size, int cls) noexcept {
    return cls == CRAG_LARGE   ? CRAG_END_LARGE
           : cls == CRAG_SMALL ? crag_clamp(SMALL_END_BASE + SMALL_END_PER_M * size, SMALL_END_MIN, SMALL_END)
                               : crag_clamp(CRAG_END_PER_M * size, CRAG_MEDIUM_END_MIN, CRAG_MEDIUM_END_MAX);
}
// The LOD 0 to 1 switch (metres, before the spread); a small piece keeps LOD 0 to its end.
[[nodiscard]] constexpr float crag_switch(float size) noexcept { return crag_clamp(CRAG_S01_PER_M * size, CRAG_S01_MIN, CRAG_S01_MAX); }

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
    std::uint8_t form = 0;         // FORM_* (5.0c item 3)
    std::uint8_t rock_type = 0;    // ROCK_* (5.0c item 4)
    std::uint16_t spare = 0;       // (no padding: T140 compares lists bytewise)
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
    // V3D-15 6.4: the pieces held (the walk's collision cells).
    [[nodiscard]] const std::vector<CragPiece>& pieces() const noexcept { return pieces_; }

private:
    std::vector<CragPiece> pieces_;
    float x0_ = 0.0f, z0_ = 0.0f;
    int w_ = 0, h_ = 0;  // 16 m bins
    std::vector<std::uint32_t> first_;
    std::vector<std::uint32_t> ids_;
};

// --- Instances ------------------------------------------------------------------------------

// 20 floats per piece: the 3 x 4 transform by rows (V3D-03 7.2), the colour
// (rgb the colour map's factor, a the snow weight), custom (the ground's height in
// unit Y at the centre; the material layer plus 4 x the rock type plus the
// weathering (0 to 0.99); the ground's texture weights of 15 and 16 packed as
// 256 w15 + w16 (each 0 to 255); the piece's own end, crag_end).
inline constexpr int CRAG_FLOATS = 20;
// The rock materials (5.0b item 5): dark_rock, dark_rock_02, lichen_rock, rock_boulder_dry.
inline constexpr int CRAG_MATERIALS = 4;
inline constexpr std::array<const char*, CRAG_MATERIALS> CRAG_MATERIAL_NAMES = {"dark_rock", "dark_rock_02", "lichen_rock", "rock_boulder_dry"};
inline constexpr int MAT_DARK = 0, MAT_DARK2 = 1, MAT_LICHEN = 2, MAT_DRY = 3;
// The district's rock type (5.0c item 4): its material, its tone against the ground's rock
// (luminance), its hue target (rgb, chroma at luminance 1) and the share of that hue.
inline constexpr int ROCK_GRANITE = 0, ROCK_BASALT = 1, ROCK_BANDED = 2, ROCK_LIMESTONE = 3;
inline constexpr int CRAG_ROCK_TYPES = 4;
inline constexpr std::array<const char*, CRAG_ROCK_TYPES> CRAG_ROCK_TYPE_NAMES = {"granite", "basalt", "banded", "limestone"};
inline constexpr std::array<int, CRAG_ROCK_TYPES> CRAG_ROCK_MATERIAL = {MAT_DRY, MAT_DARK, MAT_DARK2, MAT_DRY};
inline constexpr std::array<float, CRAG_ROCK_TYPES> CRAG_ROCK_TONE = {1.0f, 0.84f, 0.95f, 1.1f};
inline constexpr std::array<std::array<float, 4>, CRAG_ROCK_TYPES> CRAG_ROCK_HUE = {{
    {1.0f, 1.0f, 1.0f, 0.4f},     // granite: toward grey
    {0.94f, 0.99f, 1.1f, 0.25f},  // basalt: a little cool
    {1.0f, 1.0f, 1.0f, 0.0f},     // banded: the ground's hue (and the material's, below)
    {1.08f, 1.0f, 0.88f, 0.3f},   // limestone: a little warm
}};
// The material's own hue share (all types) and the bound of the tone against the ground's luminance.
inline constexpr float CRAG_MATERIAL_HUE = 0.25f;
inline constexpr float CRAG_TONE_MIN = 0.8f;
inline constexpr float CRAG_TONE_MAX = 1.15f;
// Rock types per character (per mille: granite, basalt, banded, limestone).
inline constexpr std::array<std::array<int, CRAG_ROCK_TYPES>, 6> CRAG_ROCK_WEIGHTS = {{
    {400, 300, 300, 0}, {500, 150, 150, 200}, {250, 350, 300, 100}, {200, 0, 300, 500}, {250, 300, 350, 100}, {300, 300, 250, 150},
}};
void crag_instance(const CragPiece& p, float* out) noexcept;

// --- Representations (5.0c items 1 and 2) -----------------------------------------------------

// The per-instance spread of every distance: 1 + LOD_SPREAD (h - 0.5), h the shader's hash of
// the instance origin (the same integer hash as the shader's).
[[nodiscard]] float crag_spread(float ox, float oz) noexcept;
// The shader's per-instance hash of the origin (quarter metres; crag_spread's lh).
[[nodiscard]] std::uint32_t crag_hash(float ox, float oz) noexcept;
// V3D-15 r4: the crag shader's per-instance displacement (5.0b item 3,
// `var_amp` 0.07, `var_freq` 2.2) of a unit-space vertex, as the vertex
// shader computes it (float arithmetic): radial from (0, 0.35, 0), two
// octaves of value noise. The walk's rock solids follow the drawn crag only
// with it: in unit space it reaches about 0.13, so about 1 m on a 10 m piece.
inline constexpr float CRAG_VAR_AMP = 0.07f;
inline constexpr float CRAG_VAR_FREQ = 2.2f;
[[nodiscard]] std::array<float, 3> crag_displace(const std::array<float, 3>& v, std::uint32_t lh) noexcept;
// The threshold interval [lo, hi) that LOD `lod` draws at camera distance d (from the instance's
// origin): the dither of 5.0c item 2. Empty (hi <= lo) where the LOD does not draw. far_end in metres.
struct CragKeep {
    float lo = 0.0f, hi = 0.0f;
    [[nodiscard]] bool draws() const noexcept { return hi > lo; }
};
[[nodiscard]] CragKeep crag_keep(float size, float end, int lod, float d, float spread, float far_end) noexcept;
// Whether a piece is drawn by a LOD's nodes: LOD 0 all, LOD 1 all but the small class, LOD 2 the large class.
[[nodiscard]] constexpr bool crag_in_lod(const CragPiece& p, int lod) noexcept {
    return lod == 0 ? true : lod == 1 ? p.cls != CRAG_SMALL : p.cls == CRAG_LARGE;
}
// The widest distance band (metres) in which a LOD draws any piece (spread included).
[[nodiscard]] std::array<float, 2> crag_lod_band(int lod, float far_end) noexcept;
// The streaming reach of the near (LOD 0) and mid (LOD 1) chunks: a chunk whose square lies
// within it of the camera (in plan) is made.
[[nodiscard]] float crag_stream_reach(int lod, float step) noexcept;
// A node's box (min x, y, z, max x, y, z) from its instance buffer: every instance's unit box,
// grown by CRAG_DISPLACE_MAX, under its transform; and its visibility range: the widest band of
// its instances widened by the box's half diagonal (Godot measures to the box's centre).
struct CragNodeRange {
    std::array<float, 6> box{};
    float begin = 0.0f, end = 0.0f;
};
[[nodiscard]] CragNodeRange crag_node_range(int lod, const float* instances, std::size_t n, float far_end) noexcept;
// One instance's band in a LOD (metres; [in, out] at the widest spread), from its 20 floats.
[[nodiscard]] std::array<float, 2> crag_instance_band(int lod, const float* instance, float far_end) noexcept;
// 5.0c item 5: a node's instances ordered by their reach, so that the node draws only the first
// ones a camera can see (MultiMesh::set_visible_instance_count). An instance's reach is its band's
// outer end plus its origin's distance from the node's box centre: a camera farther than that from
// the centre is farther than the band's end from the instance, whose shader keeps nothing there.
// Reorders the n instances (20 floats each) by reach, largest first, and returns the reaches.
[[nodiscard]] std::vector<float> crag_order_by_reach(int lod, std::vector<float>& instances, std::size_t n, float far_end,
                                                     const std::array<float, 6>& box);
// How many of the instances (reaches largest first) a camera at distance d from the box centre may
// see: those whose reach is at least d.
[[nodiscard]] std::uint32_t crag_reach_count(const std::vector<float>& reaches, float d) noexcept;
// The margin the viewer keeps on d (metres): the camera may move CRAG_REACH_STEP between updates
// and the head may stand off the camera by up to 2 m.
inline constexpr float CRAG_REACH_STEP = 2.0f;
inline constexpr float CRAG_REACH_MARGIN = CRAG_REACH_STEP + 2.0f;
// r13 (cost, 5.0c item 5 restated): ordered by reach, a camera near a big chunk's box centre still
// drew nearly every instance, most of them past their band's end (their triangles collapsed in the
// vertex shader, shadows included). Now each node keeps its instances ordered by their camera key,
// the distance from where the camera stood at the last sort to the instance's origin less the band's
// outer end, smallest first, and draws those whose key is at most the distance the camera has moved
// since plus CRAG_HEAD_MARGIN: a key can fall by no more than the camera's movement, so nothing in
// sight is left out however far the camera has gone; a node is sorted again once the camera is
// CRAG_SORT_STEP from its sort position (nearest nodes first, within CRAG_SORT_BUDGET_US a frame).
[[nodiscard]] std::vector<float> crag_order_by_camera(int lod, std::vector<float>& instances, std::size_t n, float far_end,
                                                      const std::array<float, 3>& cam);
[[nodiscard]] std::uint32_t crag_camera_count(const std::vector<float>& keys, float moved) noexcept;
inline constexpr float CRAG_HEAD_MARGIN = 2.0f;
inline constexpr float CRAG_SORT_STEP = 4.0f;
inline constexpr std::int64_t CRAG_SORT_BUDGET_US = 1500;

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

// --- Pattern and heights (5.0b items 1, 2 and 8; test U221) ------------------------------------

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
// The rise of a piece (5.0c item 3): the highest of its prototype's level-0 vertices above the
// drawn ground beneath each (metres).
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

// --- Forms (5.0c item 3; test U223) ----------------------------------------------------------

inline constexpr float FORMS_MIN_M = 3.0f;  // the shares count pieces wider than this
struct CragForms {
    std::uint64_t pieces = 0;                    // wider than FORMS_MIN_M (small pieces not counted)
    std::array<std::uint64_t, CRAG_FORMS> by_form{};
    std::uint64_t angular = 0;
    std::uint64_t discs = 0;                     // thin, flat-lying and raised (none allowed), every piece
    std::array<std::uint64_t, CRAG_ROCK_TYPES> by_type{};  // every piece
    [[nodiscard]] int form_pm(int f) const noexcept { return pieces == 0 ? 0 : static_cast<int>(by_form[static_cast<std::size_t>(f)] * 1000 / pieces); }
    [[nodiscard]] int angular_pm() const noexcept { return pieces == 0 ? 0 : static_cast<int>(angular * 1000 / pieces); }
};
// A disc: height under 0.15 of the size, tilted less than 12 deg off the drawn ground's normal, rise above 0.25 m.
[[nodiscard]] bool crag_is_disc(const CragInputs& in, const CragPiece& p);
[[nodiscard]] CragForms crag_forms(const CragInputs& in, const CragSet& set);
// "rock forms: <n> pieces over 3 m: tor <a> whaleback <b> ... permille, angular <x> permille; discs <d>; rock types granite <g> ..."
[[nodiscard]] std::string crag_forms_text(const CragForms& f);

}  // namespace unmapped::terrain
