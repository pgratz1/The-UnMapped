#pragma once

// V3D-16 part 0, measurement and attribution (spec docs/specs/v3d-16-frame-cost.md
// section 5): the plain-C++ core, no Godot types.
//
//   - the classes of 5.3 for --hide and --attribute, a node's class by its
//     root and name, the option's parser and refusal;
//   - --attribute's plan (four alternating rounds) and its UNMAPPED-ATTRIB
//     lines (p10, median of the rounds);
//   - the main thread's spans of 5.4 (nesting refused, `other` the rest);
//   - the flat tour run of 5.5 (--tour-run): the phases of each place, the
//     pose by frame index, the counted frames, the per-place options and the
//     UNMAPPED-FLAT v1 line.

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "terrain/perf.hpp"

namespace unmapped::terrain {

// --- 5.3 Classes -------------------------------------------------------------------------------

enum class CostClass : int {
    terrain = 0,
    water,
    whitewater,
    rocks,
    near,
    cover,
    bog,
    impostors,
    markers,
    casters_near,
    casters_rocks,
    casters_terrain,
    shadows,
    lowfog,
    sky,
    precip,
    motes,
    sway
};
inline constexpr int COST_CLASS_COUNT = 18;
inline constexpr std::array<const char*, COST_CLASS_COUNT> COST_CLASS_NAMES = {
    "terrain", "water",           "whitewater",    "rocks",           "near",    "cover",  "bog",   "impostors", "markers",
    "casters-near", "casters-rocks", "casters-terrain", "shadows", "lowfog", "sky", "precip", "motes", "sway"};
using CostMask = std::uint32_t;
[[nodiscard]] constexpr CostMask cost_bit(CostClass c) noexcept { return CostMask{1} << static_cast<int>(c); }
[[nodiscard]] constexpr bool cost_has(CostMask m, CostClass c) noexcept { return (m & cost_bit(c)) != 0; }
[[nodiscard]] const char* cost_class_name(CostClass c) noexcept;

// A comma list of the class names; the classes in the table's order; nullopt
// for an empty item, an unknown or a repeated name.
[[nodiscard]] std::optional<std::vector<CostClass>> parse_hide(const std::string& text);
// "--hide <v>" + this.
inline constexpr const char* HIDE_REFUSAL =
    ": a comma list of terrain, water, whitewater, rocks, near, cover, bog, impostors, markers, casters-near, casters-rocks, "
    "casters-terrain, shadows, lowfog, sky, precip, motes, sway";
[[nodiscard]] CostMask cost_mask_of(std::span<const CostClass> classes) noexcept;
// The options --hide refuses (it is accepted with --stereo-proxy, --gpu-view,
// --attribute, --tour-run and --vr): "" or "--hide cannot be combined with <option>".
inline constexpr std::array<const char*, 4> HIDE_CONFLICTS = {"--check", "--bench", "--perf", "--replay"};
[[nodiscard]] std::string hide_conflict_refusal(std::span<const std::string> given);

// The roots under which the preview keeps the streamed and placed nodes.
enum class CostRoot { near, boulders, cover, water, crags, markers };
// What a node is, by its root and name (the names of terrain_preview_near.cpp,
// _cover.cpp and _water.cpp): `cls` the class its visibility belongs to,
// `caster` the casters-* class whose shadow switch applies to it (or
// nullopt), `shadow_only` a node drawn only into the shadow map (the near
// tier's shadow cards: --hide casters-near hides it whole).
struct CostNodeClass {
    CostClass cls = CostClass::near;
    std::optional<CostClass> caster;
    bool shadow_only = false;
};
[[nodiscard]] CostNodeClass cost_node_class(CostRoot root, std::string_view name, bool shadow_only_setting) noexcept;
// The node's layer mask while hidden: 0 when its class (or, for a shadow-only
// node, its caster class) is in the mask, else nullopt (keep it).
[[nodiscard]] bool cost_node_hidden(const CostNodeClass& k, CostMask hidden) noexcept;
[[nodiscard]] bool cost_node_uncast(const CostNodeClass& k, CostMask hidden) noexcept;

// --- r12 (part 6): --attribute-names, nodes hidden by name -------------------------------------
// A measuring tool: "<label>=<root>:<glob>[+<root>:<glob>...][,<label>=...]",
// roots near, boulders, cover, water; each label is measured by --attribute as
// a class "name:<label>" whose hidden steps take the matching nodes off every
// render layer (so also out of the shadow pass). In a glob `*` is any run of
// characters, `#` one or more digits, anything else itself: near:n#s3v#l0*
// is species slot 3's LOD 0 in every near cell, water:Sheet_* the white sheet.
struct NameGlob {
    CostRoot root = CostRoot::near;
    std::string glob;
};
struct NameClass {
    std::string label;
    std::vector<NameGlob> globs;
};
[[nodiscard]] bool name_glob_match(std::string_view glob, std::string_view name) noexcept;
[[nodiscard]] std::optional<std::vector<NameClass>> parse_attribute_names(const std::string& text);
inline constexpr const char* ATTRIBUTE_NAMES_REFUSAL =
    ": a comma list of <label>=<root>:<glob>[+<root>:<glob>...], roots near, boulders, cover or water (in a glob * is any run, # digits)";
[[nodiscard]] bool name_class_matches(const NameClass& c, CostRoot root, std::string_view name) noexcept;
// A node's kind for the census: its name without the cell's number after the
// first letter and without a tile's "t<k>" at the end (n12s3v1l0t4 -> ns3v1l0),
// a water node's up to its first "_" (Ribbons_12_0 -> Ribbons).
[[nodiscard]] std::string name_kind_key(CostRoot root, std::string_view name);

// --- r5 (part 1): --look-v3d15, the off switches of the parts -----------------------------------
// Each item draws as before its part (spec 6: the before picture one option
// away; part 1's fix changes no pixel, so the item gives its before cost).
inline constexpr unsigned LOOK15_WHITEWATER = 1u;  // the stream stones in 512 m tiles
inline constexpr unsigned LOOK15_ALL = LOOK15_WHITEWATER;
// "all" or a comma list of whitewater; nullopt for an empty item, an unknown
// or a repeated name.
[[nodiscard]] std::optional<unsigned> parse_look_v3d15(const std::string& text);
inline constexpr const char* LOOK_V3D15_REFUSAL = ": all, or a comma list of whitewater";

// --- r6 (part 1b): --cost-ground and --attribute-ground, the ground's shading taken apart ---------
// Measuring only: each part turns one piece of the ground's fragment work off
// (or, `flat`, the whole of it; `mesh`, half the clipmap's mesh size) by a text
// substitution in the ground shader's override (Terrain3D's generated shader
// with the V3D-13 insertions). With no part given the shader is unchanged.
enum class GroundPart : int {
    flat = 0,       // the fragment shading replaced by a flat colour (vertex and raster cost left)
    steep,          // top-down projection only (no side projections of V3D-13 r20)
    steep_next,     // at most one side direction (no blend into the next one)
    bilerp,         // one control cell instead of four (no bilinear blend, no smooth normals)
    second,         // one texture a control cell: its first always, its second never
    normal_tex,     // no normal-texture reads
    aniso,          // the texture arrays filtered without anisotropy
    detile,         // no detiling rotation
    sharpness,      // the height blend's exp2/log2 replaced by a plain weight
    colormap,       // no colour map (albedo tint, wetness)
    colormap_once,  // the colour map's mip read skipped where the bilinear reads replace it
    rock,           // no rock shading (seams, joints, fissures)
    seams,          // no bedding seams (rock shading otherwise kept)
    fissures,       // no fissures (rock shading otherwise kept)
    relief,         // no ground relief (V3D-13 4.9)
    crest,          // no crest rounding (V3D-13 r20)
    mesh            // Terrain3D's mesh_size halved (not a shader part)
};
inline constexpr int GROUND_PART_COUNT = 17;
inline constexpr std::array<const char*, GROUND_PART_COUNT> GROUND_PART_NAMES = {
    "flat", "steep", "steep-next", "bilerp", "second", "normal-tex", "aniso", "detile", "sharpness",
    "colormap", "colormap-once", "rock", "seams", "fissures", "relief", "crest", "mesh"};
using GroundMask = std::uint32_t;
[[nodiscard]] constexpr GroundMask ground_bit(GroundPart p) noexcept { return GroundMask{1} << static_cast<int>(p); }
[[nodiscard]] const char* ground_part_name(GroundPart p) noexcept;
// "all" (every part but flat and mesh, in the table's order, then flat and
// mesh) or a comma list of the names (the given order); nullopt for an empty
// item, an unknown or a repeated name.
[[nodiscard]] std::optional<std::vector<GroundPart>> parse_cost_ground(const std::string& text);
inline constexpr const char* COST_GROUND_REFUSAL =
    ": all, or a comma list of flat, steep, steep-next, bilerp, second, normal-tex, aniso, detile, sharpness, colormap, "
    "colormap-once, rock, seams, fissures, relief, crest, mesh";
[[nodiscard]] GroundMask ground_mask_of(std::span<const GroundPart> parts) noexcept;
// A part's substitutions in the shader text: every occurrence of `from` becomes `to`.
struct GroundSub {
    std::string_view from;
    std::string_view to;
};
[[nodiscard]] std::span<const GroundSub> ground_part_subs(GroundPart p) noexcept;
struct GroundPatch {
    std::string code;
    std::string missing;  // the parts with an anchor not found, comma separated ("" when every one was)
    int replaced = 0;     // occurrences replaced
};
// The shader with the mask's parts off (mesh has no text and is ignored);
// flat opens a block that never runs at the head of fragment() and closes it
// at the shader's last brace, so fragment() must be the last function.
[[nodiscard]] GroundPatch patch_cost_ground(std::string code, GroundMask mask);
// --attribute-ground: the wait after a shader change (the pipelines compile
// in the background while Godot draws with its ubershader).
inline constexpr int ATTRIB_GROUND_WAIT = 120;

// --- r7 (part 2a): --ground-blend-far, one control cell past a distance -------------------------
// A real option (off by default at every quality level): past D metres from
// the eye the ground takes Terrain3D's one-cell path (the control cell at the
// floor of the pixel's position: one texture set instead of four, no control
// blend), its existing branch, so pixels past D really skip the three other
// cells' texture reads. Smooth normals and the bilinear colour map are kept
// (five height reads and three colour reads, cheap). In the band from
// GROUND_BLEND_FAR_BAND_START * D to D the four cells' weights fade into
// that one cell's (the four-cell path still runs there), so at D the two
// paths give the same material and no line shows. 0 = off: the shader text
// is untouched. On by default at GROUND_BLEND_FAR_DEFAULT_M with the dither
// pick in every quality level and view (r11, Paul 2026-12-22).
inline constexpr float GROUND_BLEND_FAR_MIN_M = 10.0f;
inline constexpr float GROUND_BLEND_FAR_MAX_M = 2000.0f;
inline constexpr float GROUND_BLEND_FAR_BAND_START = 0.75f;
inline constexpr float GROUND_BLEND_FAR_DEFAULT_M = 80.0f;  // r11: the default (--ground-blend-far 0 turns it off)
// "0" (off) or metres from GROUND_BLEND_FAR_MIN_M to GROUND_BLEND_FAR_MAX_M; nullopt otherwise.
[[nodiscard]] std::optional<float> parse_ground_blend_far(const std::string& text);
inline constexpr const char* GROUND_BLEND_FAR_REFUSAL = ": 0 (off) or a distance in metres from 10 to 2000";
// The marker of the insertion (and of each line it changes).
inline constexpr std::string_view GROUND_BLEND_FAR_MARK = "// UNMAPPED V3D-16 r7 ground blend far";
struct GroundFarPatch {
    std::string code;
    std::string missing;  // the anchors not found, comma separated ("" when every one was; the code is then unchanged)
};
// The ground shader with the far blend at `metres` (0: unchanged). Applied
// before patch_cost_ground (its text keeps every --cost-ground anchor). All
// or nothing: when an anchor is missing the code is returned unchanged.
// Which one cell past D: `floor` the cell at the floor of the position
// (Terrain3D's own one-cell path: texture edges follow the cell grid in
// steps), `dither` one of the four drawn by a hash of the world position on a
// GROUND_BLEND_FAR_DITHER_M lattice with the bilinear weights as chances (edges
// keep their course as a fine speckle; the hash is fixed to the ground, so it
// does not crawl with the eye).
enum class GroundFarPick : int { floor = 0, dither = 1 };
inline constexpr float GROUND_BLEND_FAR_DITHER_M = 0.25f;
[[nodiscard]] std::optional<GroundFarPick> parse_ground_far_pick(const std::string& text);
inline constexpr const char* GROUND_FAR_PICK_REFUSAL = ": floor or dither";
[[nodiscard]] GroundFarPatch patch_ground_blend_far(std::string code, float metres, GroundFarPick pick = GroundFarPick::floor);
// --attribute-ground-far <list>: comma list of distances (each as for
// --ground-blend-far; at most 8, no repeats), measured as classes
// "ground:far<D>" beside --attribute-ground's parts. 0 (r11) is the far blend
// off, the class "ground:far-off": with the default on, it measures the
// default against off.
[[nodiscard]] std::optional<std::vector<float>> parse_attribute_ground_far(const std::string& text);
inline constexpr const char* ATTRIBUTE_GROUND_FAR_REFUSAL = ": a comma list of up to 8 distances in metres from 10 to 2000, or 0 (off)";

// --- r8 (part 2b): --ground-equal-cells, four equal control cells shaded once -------------------
// Where the four control cells a ground pixel blends hold the same packed
// value (texture ids, blend, angle, scale, hole and every other bit) AND
// every texture they draw has the same detiling centre in all four cells
// (Terrain3D detiles per control cell: uv_center comes from the cell's
// index, and on side projections from its height, so four equal cells
// usually draw four differently rotated and shifted copies of one texture),
// the texture set is read once and the four bilinear weights are applied to
// that one read in Terrain3D's own order (cells 3, 2, 1, 0; first texture
// then second), with the same height-blend expression per weight. The
// result is the four-cell result, arithmetic for arithmetic; only the
// texture reads of cells 2, 1 and 0 are skipped. The reads use explicit
// gradients (textureGrad from base_ddx and base_ddy, computed before any
// branch), so the branch can flip between neighbouring pixels without a mip
// seam. Applied after --ground-blend-far (then the far blend's branch and
// weights are used) and before --cost-ground (whose substitutions also
// reach the copy).
enum class GroundEqualMode : int { off = 0, on = 1, show = 2 };
// on, off or show (on, and the ground drawn in key colours: magenta where
// every projection took the shortcut, yellow where the four cells were equal
// but their detiling centres were not, green where the four cells differ,
// blue where Terrain3D's one-cell path ran).
[[nodiscard]] std::optional<GroundEqualMode> parse_ground_equal_cells(const std::string& text);
inline constexpr const char* GROUND_EQUAL_CELLS_REFUSAL = ": on, off or show";
// Off by default: pixel-identical (r8), but it fires on at most about 1 % of
// ground pixels (the blend byte of the control word differs between
// neighbouring cells almost everywhere, and the detiling centres differ
// between cells for every texture repeating under about 16 m) and saved
// nothing measurable (-0.10 to +0.01 ms at stops 2, 6, 7, 8, 9).
inline constexpr GroundEqualMode GROUND_EQUAL_CELLS_DEFAULT = GroundEqualMode::off;
inline constexpr std::string_view GROUND_EQUAL_MARK = "// UNMAPPED V3D-16 r8 ground equal cells";
struct GroundEqualPatch {
    std::string code;
    std::string missing;  // the anchors not found, comma separated ("" when every one was; the code is then unchanged)
};
// The ground shader with the shortcut (off: unchanged). All or nothing.
[[nodiscard]] GroundEqualPatch patch_ground_equal_cells(std::string code, GroundEqualMode mode);

// r5 (part 1): the stones along water in tiles of STONE_TILE_M (they were in
// the 512 m water tiles, whose nodes drew every stone of the tile out to
// 512 m with each stone beyond the range collapsed by its shader: about a
// million triangles drawn for nothing at the ridge forest). A node's range
// end covers the farthest distance at which the rock shader still draws a
// stone (lod_out scaled by the LOD scale, the per-instance spread and the
// soft edge) plus `reach`, the farthest instance origin from the node's
// box centre (Godot measures the range to that centre), plus the margin, so
// that every stone drawn before is drawn now.
inline constexpr float STONE_TILE_M = 64.0f;
inline constexpr float STONE_RANGE_MARGIN_M = 50.0f;
// range: the level's stone range (m); lod_scale: the LOD scale in force
// (the shader's lod_out is range / max(0.05, lod_scale), times the global
// LOD scale); spread and soft: the rock shader's LOD_SPREAD and LOD_SOFT.
[[nodiscard]] float stone_node_range(float range, float lod_scale, float spread, float soft, float reach) noexcept;

// --- 5.3 --attribute --------------------------------------------------------------------------

inline constexpr int ATTRIB_ROUNDS = 4;
inline constexpr int ATTRIB_FRAMES = 300;
inline constexpr int ATTRIB_WAIT = 30;
// One step of the run: wait (frames not kept) or measure, with the class
// shown or hidden.
struct AttribStep {
    int round = 0;
    int slot = 0;  // index into the measured classes
    bool hidden = false;
    bool measure = false;
    int frames = 0;
};
// For each round (reversed class order in every second round, so that drift
// is shared) and each class: wait shown, measure shown (base), wait hidden,
// measure hidden. The classes are measured in the given order in round 0.
[[nodiscard]] std::vector<AttribStep> attribute_plan(int classes, int frames = ATTRIB_FRAMES, int rounds = ATTRIB_ROUNDS, int wait = ATTRIB_WAIT);
// The classes --attribute measures: every class of the table but those --hide keeps hidden.
[[nodiscard]] std::vector<CostClass> attribute_classes(CostMask kept_hidden);
// r5 (part 1): --attribute-only <list> measures only the listed classes (a
// mask of 0: every class), less those --hide keeps hidden; same order.
[[nodiscard]] std::vector<CostClass> attribute_classes(CostMask kept_hidden, CostMask only);
// "--attribute-only <v>" + HIDE_REFUSAL's list; "--attribute-only needs --attribute".

// r5 (part 1): every render pass Godot names (--gpu-profile's timestamps),
// summed over the frames of the base measures: the floor split by pass.
// Each captured stamp's time runs to the next stamp; names in the order they
// first appear; a name seen twice in a frame is summed.
class PassTally {
public:
    void add_frame(std::span<const std::pair<std::string, std::uint64_t>> stamps);  // (name, us)
    [[nodiscard]] std::uint64_t frames() const noexcept { return frames_; }
    // "UNMAPPED-ATTRIB v1: <label> passes (mean of <n> base frames, ms): <name> <ms>; ...; sum <ms>"
    [[nodiscard]] std::string line(const std::string& label) const;

private:
    std::vector<std::pair<std::string, std::uint64_t>> sums_;
    std::uint64_t frames_ = 0;
};

// The frames of one measure.
struct AttribFrame {
    std::uint64_t gpu_us = 0;
    std::uint64_t calls = 0;
    std::uint64_t primitives = 0;
    std::uint64_t opaque_us = 0, transparent_us = 0, shadow_us = 0;  // the renderer's pass stamps (0 when not captured)
};
struct AttribMeasure {
    std::uint64_t p10_us = 0;
    std::uint64_t mean_us = 0;
    std::uint64_t calls = 0;       // median
    std::uint64_t primitives = 0;  // median
    std::uint64_t opaque_us = 0, transparent_us = 0, shadow_us = 0;  // medians
};
[[nodiscard]] AttribMeasure attrib_measure(std::span<const AttribFrame> frames);
// The rounds of a class: one base and one hidden measure per round.
struct AttribClassResult {
    CostClass cls = CostClass::terrain;
    std::string name;  // r6: when not empty, printed instead of the class's name (ground:<part>)
    std::vector<AttribMeasure> base;
    std::vector<AttribMeasure> without;
};
struct AttribFigures {
    std::uint64_t base_us = 0, without_us = 0;        // median over rounds of the p10s
    std::int64_t saves_us = 0;                        // base - without
    std::uint64_t base_mean_us = 0, without_mean_us = 0;  // mean over rounds of the means
    std::uint64_t calls_base = 0, calls_without = 0;  // median over rounds
    std::uint64_t prims_base = 0, prims_without = 0;
    std::uint64_t opaque_base = 0, opaque_without = 0, transparent_base = 0, transparent_without = 0, shadow_base = 0, shadow_without = 0;
};
[[nodiscard]] AttribFigures attrib_figures(const AttribClassResult& r);
inline constexpr const char* ATTRIB_PREFIX = "UNMAPPED-ATTRIB v1: ";
// "UNMAPPED-ATTRIB v1: <label> class <c>: gpu base <a>, without <b>, saves <a-b> ms (p10, median of 4 rounds; means <m1>, <m2>);
//  calls <n1> -> <n2>, primitives <p1> -> <p2> M; passes opaque <o1> -> <o2>, transparent <t1> -> <t2>, shadow <s1> -> <s2> ms"
[[nodiscard]] std::string attrib_line(const std::string& label, const AttribClassResult& r);
// "UNMAPPED-ATTRIB v1: <label> total: base <b> ms (median of every base measure), sum of savings <s> ms over <n> classes (classes overlap)"
[[nodiscard]] std::string attrib_close_line(const std::string& label, std::span<const AttribClassResult> results);
// Milliseconds with two decimals, signed ("-0.05").
[[nodiscard]] std::string ms2(std::int64_t usec);

// --- 5.4 Main-thread spans ----------------------------------------------------------------------

enum class Span : std::uint8_t { near = 0, cover, rocks, collision, precip, mist, moods, water, trace, other };
inline constexpr int SPAN_COUNT = 10;
inline constexpr std::array<const char*, SPAN_COUNT> SPAN_NAMES = {"near", "cover", "rocks", "collision", "precip", "mist window", "moods", "water", "trace", "other"};
// The two-word name "mist window" is written "mist-window" in the trace's
// worst lines so that the line splits on blanks.
[[nodiscard]] const char* span_token(Span s) noexcept;

// One frame's spans. begin/end in microseconds of one clock; a span begun
// while another is open is refused (counted, not timed), as is an end that
// does not match the open span. finish(total) sets `other` to what the
// named spans leave of the total (never below 0), so every microsecond of
// the total is in exactly one span when the spans fit in it.
class MainSpans {
public:
    void reset() noexcept;
    bool begin(Span s, std::uint64_t t_us) noexcept;
    bool end(Span s, std::uint64_t t_us) noexcept;
    void add(Span s, std::uint64_t us) noexcept;  // a span timed elsewhere (the trace's record)
    void finish(std::uint64_t total_us) noexcept;
    [[nodiscard]] std::uint64_t us(Span s) const noexcept { return us_[static_cast<std::size_t>(s)]; }
    [[nodiscard]] int refused() const noexcept { return refused_; }
    [[nodiscard]] bool open() const noexcept { return open_ >= 0; }
    // The two largest spans (ties: the earlier span of the fixed order); a
    // span of 0 us is still named (the first by order).
    [[nodiscard]] std::array<std::pair<Span, std::uint64_t>, 2> top2() const noexcept;

private:
    std::array<std::uint64_t, SPAN_COUNT> us_{};
    int open_ = -1;
    std::uint64_t t0_ = 0;
    int refused_ = 0;
};

// --- 5.5 The flat tour run ---------------------------------------------------------------------

enum class TourPhase : int { settle = 0, still = 1, look = 2, fly = 3, done = 4 };
inline constexpr int TOUR_SETTLE_MAX_FRAMES = 900;   // 10 s at the nominal step
inline constexpr int TOUR_STILL_FRAMES = 2700;       // 30 s
inline constexpr int TOUR_LOOK_FRAMES = 2700;        // 30 s
inline constexpr int TOUR_EXCLUDE_FRAMES = 90;       // the 1 s after an arrival
inline constexpr double TOUR_LOOK_YAW_DEG = 60.0, TOUR_LOOK_YAW_S = 10.0;
inline constexpr double TOUR_LOOK_PITCH_DEG = 15.0, TOUR_LOOK_PITCH_S = 6.0;
inline constexpr double TOUR_EYE_M = 1.7;            // a place without --above

struct TourFly {
    double heading_deg = 0.0;
    double speed = 0.0;   // m/s
    double seconds = 0.0;
};
struct TourRunPlace {
    double x = 0.0, z = 0.0;  // the cell's centre (m)
    double above = TOUR_EYE_M;
    double heading_deg = 0.0;
    double pitch_deg = 0.0;   // --tour-pitch
    std::optional<TourFly> fly;     // --tour-fly
    std::optional<int> step_weather;  // --tour-step (a Weather value)
};
struct TourRunPlan {
    std::vector<TourRunPlace> places;
    int cap = 0;  // --perf-frames: each still, look and fly phase at most this many frames (0: none)
    [[nodiscard]] int frames(int place, TourPhase phase) const noexcept;
    // The still frame at which --tour-step steps the weather (20 s of 30: two thirds).
    [[nodiscard]] int step_frame() const noexcept;
};
// The pose at frame k of a place's phase (settle and still: the still pose).
// Heading 0 north (-Z), 90 east (+X); pitch up positive; y = ground + above
// (the fly: along the heading at that height over the ground under it).
[[nodiscard]] PerfPose tour_run_pose(const TourRunPlan& plan, int place, TourPhase phase, int k, const std::function<double(double, double)>& ground);
// The next phase after `phase` at a place (fly only with --tour-fly).
[[nodiscard]] TourPhase tour_next_phase(const TourRunPlan& plan, int place, TourPhase phase) noexcept;
// A frame is counted by the summary when it is past the settle and at least
// TOUR_EXCLUDE_FRAMES after the jump to the place (frames counted from the jump).
[[nodiscard]] constexpr bool tour_run_counted(TourPhase phase, int frames_since_jump) noexcept {
    return phase != TourPhase::settle && phase != TourPhase::done && frames_since_jump >= TOUR_EXCLUDE_FRAMES;
}

// The per-place options (place from 1). nullopt: refused with
// "<option> <values>" + the refusal constant (n: the tour's places).
[[nodiscard]] std::optional<std::pair<int, double>> parse_tour_pitch(const std::string& place, const std::string& deg, int places);
inline constexpr const char* TOUR_PITCH_REFUSAL = ": a place of the tour (from 1) and degrees from -89 to 89";
[[nodiscard]] std::optional<std::pair<int, TourFly>> parse_tour_fly(const std::string& place, const std::string& heading, const std::string& speed,
                                                                    const std::string& seconds, int places);
inline constexpr const char* TOUR_FLY_REFUSAL = ": a place of the tour (from 1), a heading from 0 to 360, a speed from 1 to 200 m/s and 1 to 120 s";
[[nodiscard]] std::optional<std::pair<int, int>> parse_tour_step(const std::string& place, const std::string& weather, int places);
inline constexpr const char* TOUR_STEP_REFUSAL = ": a place of the tour (from 1) and a weather (clear, light-clouds, overcast, rain, storm, snow, snowstorm)";
// The options --tour-run refuses, in this order: "" or "--tour-run cannot be combined with <option>".
inline constexpr std::array<const char*, 12> TOUR_RUN_CONFLICTS = {
    "--at", "--at-forest", "--at-peak", "--at-marker", "--at-wood", "--at-corruption", "--perf", "--screenshot", "--gpu-view", "--attribute", "--check", "--vr"};
[[nodiscard]] std::string tour_run_conflict_refusal(std::span<const std::string> given);
// --tour-pitch, --tour-fly and --tour-step without --tour-run: "<option> needs --tour-run".

// --- 5.5 The UNMAPPED-FLAT v1 line -----------------------------------------------------------

// B = 1000 / refresh (one decimal truncated in the text); the thresholds of
// 1.5 B and 2 B from the true period, rounded to one decimal in the text.
// Under the stereo proxy B is VR's 11.1; the interval thresholds are VR's
// 16.7 and 22.2 at 90 Hz or an unknown refresh, else 1.5 and 2 periods of the
// run's own refresh (r4).
struct FlatBudget {
    std::uint64_t b_us = 0, b15_us = 0, b2_us = 0;
    std::string b_text, b15_text, b2_text;
};
[[nodiscard]] FlatBudget flat_budget(int refresh_hz, bool proxy);
struct FlatSummary {
    int map = 0;
    std::string quality;
    int width = 0, height = 0;
    int eye_width = 0, eye_height = 0;  // 0: no stereo proxy
    int refresh_hz = 0;
    bool vsync = true;
    std::string adapter;
    bool virtual_display = false;
    std::vector<VrFrame> frames;  // the counted ones are used (settled and focussed)
};
inline constexpr const char* FLAT_PREFIX = "UNMAPPED-FLAT v1: ";
[[nodiscard]] std::string flat_summary_line(const FlatSummary& s);
// Excused at budget B: an interval over 2 B whose own times are each under B.
[[nodiscard]] constexpr bool flat_excused(const VrFrame& f, const FlatBudget& b) noexcept {
    return f.interval_us > b.b2_us && f.main_us + f.render_cpu_us < b.b_us && f.gpu_us < b.b_us;
}


// --- r9 (part 3): --sky-haze, the sky's haze drawn by the sky shader -------------------------------
// The canopy mood's sky haze (MoodLook::sky_haze, V3D-14 r7 6.11) is drawn
// by the low-fog pass on the sky pixels (`pass`: the look before r11, to
// the pixel). `sky` (the default since r11, Paul 2026-12-22): the sky shader draws it (outside the
// radiance cubemap pass, from the global SKY_HAZE_GLOBAL: linear fog colour
// in rgb, the haze in a, so a change redraws no radiance), and the low-fog
// pass is drawn only while the layer has density or the mist is near, its
// alpha faded in from 0 over SKY_HAZE_FADE_S each time it comes back.
enum class SkyHazeMode : int { pass = 0, sky = 1 };
[[nodiscard]] std::optional<SkyHazeMode> parse_sky_haze(const std::string& text);
inline constexpr const char* SKY_HAZE_REFUSAL = ": pass or sky";
inline constexpr SkyHazeMode SKY_HAZE_DEFAULT = SkyHazeMode::sky;  // r11
inline constexpr const char* SKY_HAZE_GLOBAL = "unmapped_sky_haze";
inline constexpr double SKY_HAZE_FADE_S = 1.5;
inline constexpr std::string_view SKY_HAZE_MARK = "// UNMAPPED V3D-16 r9 sky haze";
struct ShaderPatch {
    std::string code;
    bool ok = false;  // every anchor found (else the code is unchanged)
};
// The sky shader of atmosphere_sky_shader_code() with the haze applied last
// in sky(), on the view only: h = a * mix(SKY_HAZE_TOP, 1, exp(-max(EYEDIR.y, 0) / 0.25)),
// at most LOW_FOG_MAX_ALPHA, COLOR = mix(COLOR, rgb, h) (the pass's blend).
[[nodiscard]] ShaderPatch patch_sky_haze_sky(std::string code);
// The low-fog pass's shader (with or without the march) in sky mode: a
// uniform `pass_fade` (0 to 1) multiplies its alpha. Its sky_haze uniform is
// set to 0 by the caller.
[[nodiscard]] ShaderPatch patch_sky_haze_pass(std::string code);
// The pass's fade after dt seconds: toward 1 while the pass is wanted, at
// once 0 while it is not (it then holds nothing visible).
[[nodiscard]] double sky_haze_fade_step(double fade, double dt, bool wanted) noexcept;

// --- r10 (part 4): --low-fog-lite, the pass without the march while no mist is near --------------
// The low-fog pass's shader holds the mist's march (V3D-14 7.5), which costs
// the full-view pass most of its time even while it runs no step. `on` (the
// default): a second material with the pass's text without the march
// (low_fog_shader_code()) is drawn instead while the march would add nothing
// (its mist_on false, or mist_clear() round the head), the full one as soon
// as mist comes within reach; both are made and drawn (as no-ops) at start-up,
// so the switch compiles nothing. The two give the same pixels: with no mist
// the march's text leaves the colour and alpha as the plain text's.
// `off`: the full text always (the pass as in part 3).
enum class LowFogLite : int { off = 0, on = 1 };
[[nodiscard]] std::optional<LowFogLite> parse_low_fog_lite(const std::string& text);
inline constexpr const char* LOW_FOG_LITE_REFUSAL = ": on or off";
inline constexpr LowFogLite LOW_FOG_LITE_DEFAULT = LowFogLite::on;
// Whether the lite material is the one drawn: the option on, the march built
// into the full text (else that text is already the plain one), and the march
// either off (its uniform) or clear of mist round the head.
[[nodiscard]] constexpr bool low_fog_lite_drawn(LowFogLite opt, bool mist_built, bool mist_uniform_on, bool mist_clear) noexcept {
    return opt == LowFogLite::on && mist_built && (!mist_uniform_on || mist_clear);
}

// --- r13 (part 7): --small-plant-shadows, --vr-lean and its toggle -------------------------------
// --small-plant-shadows <m>: the small plants of the near tier (small_plant_slot,
// species.hpp: shrubs and stumps under SMALL_PLANT_MAX_HEIGHT_M) cast the
// sun's shadow only near the viewer. Their only casting nodes are the LOD 0
// tiles (a near cell's 8 x 8 tiles of 32 m), so the switch is per tile, by the
// node's cast setting (no rebuild): a tile casts while the viewer's distance
// in plan to the nearest point of the tile's square is at most <m>, and stops
// beyond <m> + SMALL_SHADOW_HYSTERESIS_M. Every small plant within <m> casts
// (while its LOD 0 is drawn, as before); none beyond <m> + 2 + 45.3 m (the
// tile's diagonal). 0: as before (every tile casts).
inline constexpr float SMALL_PLANT_MAX_HEIGHT_M = 2.0f;
inline constexpr double SMALL_SHADOW_HYSTERESIS_M = 2.0;
[[nodiscard]] std::optional<int> parse_small_plant_shadows(const std::string& text);
inline constexpr const char* SMALL_PLANT_SHADOWS_REFUSAL = ": a whole number of metres from 0 to 500 (0: as before)";
// The distance in plan from (x, z) to the square [x0, x1] x [z0, z1] (0 inside).
[[nodiscard]] double plan_distance_to_box(double x, double z, double x0, double z0, double x1, double z1) noexcept;
// Whether a small-plant tile casts now: `casting` its state so far.
[[nodiscard]] constexpr bool small_plant_tile_casts(bool casting, double distance, int range_m) noexcept {
    return range_m <= 0 || distance <= static_cast<double>(range_m) + (casting ? SMALL_SHADOW_HYSTERESIS_M : 0.0);
}

// --vr-lean: a set of four values for a trial in the headset, each of which a
// later option overrides: plants by distance (--lod-scale, --impostor-scale),
// small plants' shadows near only, and shadows ending nearer with the first
// split kept at the level's metres (QualityOverrides::keep_split1_m).
struct LeanSet {
    std::optional<int> lod_scale;       // nullopt: the level's
    std::optional<int> impostor_scale;
    std::optional<int> shadow_distance;
    int small_plant_shadows = 0;
    friend bool operator==(const LeanSet&, const LeanSet&) = default;
};
inline constexpr int LEAN_LOD_SCALE = 350;
inline constexpr int LEAN_IMPOSTOR_SCALE = 600;
inline constexpr int LEAN_SMALL_PLANT_SHADOWS_M = 20;
inline constexpr int LEAN_SHADOW_DISTANCE_M = 250;
[[nodiscard]] LeanSet lean_default() noexcept;
// The four values of `q` and `small` as a set, and a set written into `q`.
[[nodiscard]] LeanSet lean_of(const QualityOverrides& q, int small) noexcept;
void lean_into(QualityOverrides& q, int& small, const LeanSet& set, bool lean) noexcept;
// Whether a scale grows from `before` to `now` (per mille): node ranges are
// then widened before the shaders' scale moves, else after.
[[nodiscard]] constexpr bool lean_scale_grows(int before_lod, int before_imp, int now_lod, int now_imp) noexcept {
    return now_lod > before_lod || now_imp > before_imp;
}

}  // namespace unmapped::terrain
