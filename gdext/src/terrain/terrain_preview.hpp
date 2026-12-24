#pragma once

// TerrainPreview: the 3D terrain preview (spec V3D-01 sections 4, 7, 8, 10).
//
// The root Node3D of game/viewer3d/terrain_preview.tscn. The scene holds the
// layout (environment, sun, camera, sea plane, HUD, status, Open button and
// dialog); this class finds them by unique name (%Camera, %Sea, %Hud,
// %Status, %OpenButton, %OpenDialog) and does the rest in code:
//
//   - opens world.db read-only through WorldFile and reads the layers
//     elevation, water_depth, biome and region (no SQL here);
//   - builds the height, control and colour buffers with terrain_data.hpp
//     (plain C++, no Godot types) and copies them into Godot Images;
//   - creates the Terrain3D node through Godot's ClassDB (this library does
//     not link Terrain3D; the class exists only when the plug-in is in the
//     run copy) and imports the images into it;
//   - flies the camera with fly_state.hpp (plain C++), and writes the HUD.
//
// The data (TerrainScene below) is kept apart from the Godot nodes, so a
// later view (VR, the in-game map) can reuse it.
//
// Command line (arguments after `--`, 4):
//   <world.db>              absolute path; the first argument not starting
//                           with --
//   --at <x> <y>            start above cell (x, y)
//   --alt <m>               start altitude in metres
//   --heading <deg>         0 north, 90 east
//   --pitch <deg>           -89 to 89
//   --speed <v>             10, 20, 50, 100, 200, 500, 1000 or 2000
//   --size <w> <h>          window size
//   --screenshot <file.png> save the window 2.0 s after the terrain is added,
//                           then quit
//   --bench                 print the timings of 10, then quit
//   --check <dir>           the terrain check (terrain_check.hpp), then quit;
//                           --expect-terrain3d present|absent
//   --no-terrain3d          behave as if class Terrain3D did not exist
//   --flat-colours          V3D-01's ground: one white texture, control 0,
//                           biome colours (spec V3D-02 10.1)
//   --no-trees              no vegetation
//   --instance-cap <n>      the far budget, 0 to 4000000 (default 1000000;
//                           with --veg-whole-map V3D-02's cap, default 2000000)
//   --above <m>             start m metres above the ground at the start cell
//   --veg-radius <m>        near tier radius R: 0 or 1536 to 8192 (default 2048)
//   --veg-whole-map         V3D-02's whole-map placement, no tiers
//   --veg-threads <n>       worker tasks in flight, 0 to 8 (default 4)
//   --tier-colours          near-tier instances tinted red
//   --at-forest             start at the bench's forest path, 60 m up (at least 60 m above the sea)
//   --look-v3d03 <list>     the named items of V3D-04 (rock, light, snow,
//                           shrubs, sea, or all) drawn as in V3D-03
//   --at-peak               start 2,000 m south of the highest land cell,
//                           200 m above the peak, looking north (V3D-04 9.1)
//   --year <Y>              the markers of year Y (default the history's end)
//   --no-markers            the history is not read; no markers (V3D-05 8.1)
//   --at-marker <v>         start at the jump view of a marker: settlement:<id>,
//                           site:<id>, rank:<k> or a name
//   --ground-detail <v>     V3D-06: off, 8, 4 or 2 (default 4) m vertex spacing
//   --no-boulders           no boulders
//   --detail-threads <n>    0 to 16 (default 8) tasks building the field
//   --textures <v>          V3D-07: real (default) or generated (V3D-06's)
//   --texture-size <S>      2048 (default) or 1024
//   --texture-compress <c>  bc3 (default), bc7 or none
//   --look-v3d06 <list>     the named V3D-07 items (light, shadows, ao, macro,
//                           projection, or all) drawn as in V3D-06
//   --texture-root <dir>    read the texture files from <dir> (absolute)
//   --models <v>            V3D-08: real (default) or placeholder (V3D-07's)
//   --ground-cover <v>      on (default) or off
//   --cover-radius <m>      64 to 256, a multiple of 32 (default 128)
//   --cover-density <pm>    0 to 2000 (default 1000)
//   --veg-shadows <v>       on (default) or off
//   --look-v3d07 <list>     the named V3D-08 items (models, cover,
//                           veg-shadows, or all) drawn as in V3D-07
//   --model-root <dir>      read the model files from <dir> (absolute)
//
// V3D-10 (terrain_preview_perf.cpp): --perf <paths> (the uncapped bench on
// the fixed camera paths of perf.hpp), --stereo-proxy [<w>x<h>] (two eye
// views through StereoProxyInterface), --quality flat|vr and the items of
// 8.2 (--shadow-distance, --shadow-splits, --veg-shadows on|cards|off,
// --ssao, --far-end, --lod-scale, --render-scale, --alpha-edge), key P,
// --look-v3d09 all, --perf-frames <n> (checks), --perf-display real|virtual
// (the script) and --picture-diff <a.png> <b.png> ... (9.2, no world).
//
// Keys of V3D-02 10.2: T vegetation on or off, G ground textured or flat.
// V3D-05 8.2: M markers on or off, N and Shift+N the next and previous
// settlement of the jump order (terrain_preview_markers.cpp). V3D-06: J
// ground detail on or off (reopens the world as G does). V3D-07: K textures
// real or generated (reopens), L the lighting pass on or off (no reopen).
// V3D-08: V models real or placeholder (reopens), C ground cover on or off.
//
// Vegetation in tiers (spec V3D-03): the far tier (trees and snags thinned
// to the budget) goes to Terrain3D's instancer once at load; the near tier
// fills 256 m cells around the camera with the instances the far tier left
// out, computed on WorkerThreadPool tasks (terrain_preview_near.cpp) and
// drawn with the preview's own MultiMeshInstance3D nodes under the child
// NearVegetation.

#include <array>
#include <atomic>
#include <cstdint>
#include <deque>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/directional_light3d.hpp>
#include <godot_cpp/classes/geometry_instance3d.hpp>
#include <godot_cpp/classes/file_dialog.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/label3d.hpp>
#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/sub_viewport.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/multi_mesh.hpp>
#include <godot_cpp/classes/multi_mesh_instance3d.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/packed_scene.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/ref.hpp>
#include <godot_cpp/classes/xr_camera3d.hpp>
#include <godot_cpp/classes/xr_controller3d.hpp>
#include <godot_cpp/classes/xr_interface.hpp>
#include <godot_cpp/classes/xr_origin3d.hpp>
#include <godot_cpp/variant/aabb.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>

#include "terrain/alpine.hpp"
#include "terrain/atmosphere.hpp"
#include "terrain/boulders.hpp"
#include "terrain/rock_footprint.hpp"
#include "terrain/corruption.hpp"
#include "terrain/cover.hpp"
#include "terrain/species.hpp"
#include "terrain/detail.hpp"
#include "terrain/rock_relief.hpp"
#include "terrain/rock_shader.hpp"
#include "terrain/crags.hpp"
#include "terrain/flat_walk.hpp"
#include "terrain/fly_state.hpp"
#include "terrain/frame_cost.hpp"
#include "terrain/frame_trace.hpp"
#include "terrain/ground.hpp"
#include "terrain/look.hpp"
#include "terrain/markers3d.hpp"
#include "terrain/moods.hpp"
#include "terrain/motes.hpp"
#include "terrain/near_cells.hpp"
#include "terrain/perf.hpp"
#include "terrain/pick.hpp"
#include "terrain/stereo_proxy_interface.hpp"
#include "terrain/water.hpp"
#include "terrain/terrain_check.hpp"
#include "terrain/terrain_data.hpp"
#include "terrain/texture_set.hpp"
#include "terrain/vegetation.hpp"
#include "terrain/vr_move.hpp"
#include "terrain/vr_walk.hpp"
#include "terrain/vr_session.hpp"
#include "terrain/wind.hpp"
#include "terrain/weather.hpp"
#include "world_file.hpp"

namespace unmapped {

// What the preview holds of one opened world (no Godot nodes).
struct TerrainScene {
    std::optional<terrain::Layout> layout;
    std::vector<std::int16_t> elevation;
    std::vector<std::uint16_t> water_depth;  // empty when absent
    std::vector<std::uint8_t> biome;         // empty when absent
    std::vector<std::uint16_t> region;       // empty when absent
    std::vector<std::uint8_t> water;         // empty when absent (V3D-02 2)
    std::vector<std::uint8_t> river;         // empty when absent
    std::vector<std::uint8_t> flow_dir;      // empty when absent
    std::vector<std::uint8_t> timber;        // empty when absent
    std::vector<std::int16_t> temperature;   // empty when absent
    std::vector<std::uint16_t> rainfall;     // empty when absent (V3D-14 8.1, mm a year)
    std::vector<std::uint32_t> flow_accum;   // empty when absent (V3D-12 3.1)
    std::vector<std::uint32_t> lake;         // empty when absent (V3D-12 3.1)
    std::optional<std::int64_t> wind_toward; // the climate row's code (V3D-12 3.1, W77)
    std::uint64_t seed = 0;                  // meta seed, 0 when absent
    bool seed_known = false;
    std::vector<float> heights;              // as drawn: with the relief applied
    // The relief reading (terrain_data.hpp), read by the rules that classify
    // by slope (vegetation); empty at relief k 1 (--relief 2.5), where
    // heights are them.
    std::vector<float> world_heights;
    [[nodiscard]] std::span<const float> class_heights() const noexcept {
        return world_heights.empty() ? std::span<const float>(heights) : std::span<const float>(world_heights);
    }
    std::vector<std::uint8_t> colours;       // RGBA, 4 n n bytes, as imported
    bool textured = false;                   // the ground of V3D-02 (else V3D-01's flat colours)
    terrain::GroundCells ground;             // empty without a biome layer
    std::vector<std::uint32_t> control;      // control bits, as imported
    bool vegetation = false;                 // a placement was made
    bool tiers = false;                      // V3D-03 tiers (else V3D-02's whole-map placement)
    terrain::Placement placement;            // given to Terrain3D: the far tier in tier mode
    std::uint64_t far_threshold = 0;         // T (tiers)
    std::uint64_t far_candidates = 0;        // S_far (tiers)
    int forest_column = 0;                   // x* of V3D-03 12.1
    terrain::ForestStart forest;             // the forest path's start cell and direction (12.1, lead's ruling)
    terrain::PeakView peak;                  // V3D-04 8: the start of --at-peak
    float h_min = 0.0f;
    float h_max = 0.0f;
    std::uint32_t sea_rgb = 0x183878;
    // V3D-06: the ground Terrain3D draws (the coarse heights when detail is
    // off), its plan (null when off) and the pads' places.
    terrain::GroundField field;
    int detail_spacing = 0;   // 0: off
    bool detail_limited = false;  // --ground-detail 2 on a 2048 map
    std::unique_ptr<terrain::DetailPlan> plan;
    // V3D-13 (part 13a): the rock relief layer's plan (null when off), its
    // statistics and coverage.
    std::unique_ptr<terrain::RockPlan> rock;
    terrain::RockReliefStats rock_stats;
    terrain::RockCover rock_cover;
    int detail_threads = 0;   // as run
    std::uint64_t far_instancer_cells = 0;  // instancer cells holding far instances
    // V3D-07: the real textures drawn (textured, --textures real and the set loaded).
    bool real_textures = false;
    // V3D-08: the real models drawn (tiers, --models real, the set loaded).
    bool models_real = false;
    // V3D-09: species by place, variants, far classes and the tile cap
    // (models_real, --look-v3d08 neither species nor far, the set usable).
    bool v9 = false;
    std::vector<std::uint16_t> coast;        // 5.1's coast distance (cells), with v9
    terrain::TileCapTable caps;              // 8.2 D3, with v9
    std::uint64_t caps_usec = 0;
    // 7: the corruption sources at the shown year and the grid (empty: none).
    bool corruption = false;                 // the grid is in use (on, a history, sources)
    terrain::CorruptionLoad corruption_load;
    terrain::CorruptionGrid corruption_grid;
    std::uint64_t grid_usec = 0;
};

// V3D-09: the far classes of 8.1 and, as built, a fifth for the near tier's
// shrub impostors.
inline constexpr int IMPOSTOR_CLASSES = 5;
// V3D-13 r17 (the 2048 headset run): each class card's brightness against
// its models under the same light (the class shader's crown_shade). A card
// is lit whole, its normals bent up (up_bend), while a model's crown and
// branches face every way and shade each other; measured on the switching
// trees of one view rendered with every tree as a model and as a card
// (stereo proxy light, quality vr, seed 42 at 2048 and 1024), the cards
// drew 1.34 (conifers) and 1.43 (dead trees, after their tint fix) times
// as bright at the old 0.94, broadleaf 0.99 (kept); after a first step
// (0.70, 0.66) 1.02 and 1.11, so dead trees take 0.60. Snags follow the dead
// trees (bark only, not measured apart). Classes: broadleaf, conifer, dead
// tree, snag, shrub (CLASS_SLOT in terrain_preview_species.cpp).
inline constexpr std::array<float, IMPOSTOR_CLASSES> IMPOSTOR_CLASS_SHADE = {0.94f, 0.70f, 0.60f, 0.60f, 0.94f};
inline constexpr int IMPOSTOR_ATLAS_COLS = 8;
inline constexpr int IMPOSTOR_ATLAS_ROWS = 4;
inline constexpr int IMPOSTOR_CELL_PX = 512;
// V3D-09: one (slot, variant) as loaded.
// Headset feedback 2: a distribution of heights above the drawn ground (m).
struct FootSummary {
    std::size_t n = 0;
    float max = 0.0f;
    float p95 = 0.0f;
    double above5 = 0.0;  // share above 5 cm
    [[nodiscard]] static FootSummary of(std::vector<float> v);
    [[nodiscard]] std::string text() const;
};
struct FootStats {
    FootSummary origin_old, origin_new;  // trees and snags: origin - drawn, before (ground_height) and now
    FootSummary foot0_old, foot0_new;    // the LOD 0 foot's highest point above the drawn ground
    FootSummary foot1_new;               // LOD 1
    FootSummary sink;                    // drawn - origin now
    FootSummary shrub_old, shrub_new;
    FootSummary cover, rocks;            // origin - drawn
    std::array<float, 5> radius_p50{}, radius_p90{};  // needed sink / (scale slope) by V3D-02 kind
    // Headset feedback 3 (L): models with a ground line: the ring's highest
    // point above the drawn ground (the trunk must not hover), and the
    // ground line's height above the drawn ground at the origin (scaled
    // lift - sink: 0 or less when the roots are buried to the line).
    FootSummary ring_new, line_new;
    // Headset feedback 3 (N, O): cover and trees left inside a boulder's
    // footprint (should be 0), and boulders seen.
    std::uint64_t cover_in_rock = 0;
    std::uint64_t trees_in_rock = 0;
    std::uint64_t rocks_seen = 0;
    std::uint64_t rooted_models = 0;  // variants with a ground line
};
inline constexpr float FOOT_REPORT_RADIUS_M = 300.0f;
// Headset feedback 2 (K): the near tier's LOD 0 casters round a point
// (count_casters). 10 m is inside every LOD 0 switch's nearest per-instance
// distance (15 m x 0.8 x 0.94 = 11.3 m), so every model there casts.
inline constexpr float K_CASTER_RADIUS_M = 10.0f;
struct CasterCount {
    std::uint64_t nodes = 0, nodes_in_range = 0;
    std::uint64_t near_in_range = 0, near_out_of_range = 0;
};

struct VariantModel {
    int slot = -1;
    int variant = 0;
    std::size_t asset = 0;                               // index into the manifest's assets
    std::vector<godot::Ref<godot::ArrayMesh>> lods;      // with their switches (LOD 0 and 1 drawn near; all for variant 0)
    int cls = -1;                                        // impostor class
    int cell = -1;                                       // cell in its class's atlas
    std::array<float, 3> tint = {1.0f, 1.0f, 1.0f};      // the manifest's bark tint (instance colour)
    std::array<float, 4> dims = {};                      // impostor: side half width, height, top card height, top half size
    std::array<float, 3> impostor_tint = {1.0f, 1.0f, 1.0f};
    std::array<float, 3> impostor_bark = {1.0f, 1.0f, 1.0f};  // the trunk's texels (headset feedback 1)
    // Headset feedback 2: the foot of LOD 0 and 1 (model_foot of their bark,
    // scaled), for --foot-report and T111.
    std::array<std::vector<std::array<float, 3>>, 2> foot;
    float foot_radius = 0.0f;  // the farthest foot point of LOD 0 and 1 from the axis (instance_floats' foot_r)
    // Headset feedback 3 (L): the ground line of a model with a root flare
    // (model_ground_line of LOD 0's bark, or the manifest's ground_line_cm):
    // its lift above the lowest point and the trunk's ring there; lift 0 and
    // no ring for a model without roots (and every shrub and rock).
    float lift = 0.0f;
    std::vector<std::array<float, 3>> ring;
    float root_base_r = 0.0f;  // diagnosis (--foot-report)
    float trunk_r = 0.0f;
    // Headset feedback 3 (N, O): a rock's sample points (rock_samples of
    // LOD 0) for the boulder footprints.
    std::vector<std::array<float, 3>> rock_samples;
    // V3D-13 13x: the low branches of a tree, snag or dead tree (branch_profile
    // of LOD 0's bark; empty for shrubs, stumps and rocks).
    terrain::BranchProfile branches;
    // V3D-13 r19: the feet of every stem of a tree, snag or dead tree
    // (stem_feet of LOD 0's bark; also in foot[0]); empty for shrubs and rocks.
    std::vector<std::array<float, 3>> stems;
    int stem_count = 0;
    // V3D-15 6.4: the stems' circles for the flat walk's collision.
    terrain::TrunkCircles circles;
    // V3D-15 r3: the bark's slabs (trees, snags, dead trees) and a rock's
    // points (rocks) for the walk's shapes; the triangles they come from,
    // kept for the walk checks only (--walk-check).
    terrain::TreeProfile walk_profile;
    std::vector<std::array<float, 3>> walk_points;
    std::vector<std::array<float, 3>> walk_tris;
    // V3D-15 r5 (16.1): low wood (stumps, logs, any tree-like model low
    // enough as placed) as a solid: LOD 0's bark vertices decimated to
    // WOOD_POINT_CELL_M and its triangles (vertices in threes); kept for
    // stumps, snags and models whose bark is at most LOW_WOOD_MAX_M high.
    std::vector<std::array<float, 3>> wood_points;
    std::vector<std::array<float, 3>> wood_tris;
    std::vector<float> walk_tri_diam;  // r5: bark_diameters of walk_tris (trees; --walk-check only)
};
struct ImpostorClass {
    int cells = 0;
    godot::Ref<godot::ArrayMesh> near_mesh;   // the unit 3-card mesh, the near switch
    godot::Ref<godot::ArrayMesh> far_mesh;    // the same, the far switch (Terrain3D)
    godot::Ref<godot::ArrayMesh> shadow_mesh; // the same, LOD 1's range: the shadow of trees past LOD 0 (shadows only)
    godot::Ref<godot::PackedScene> scene;     // Terrain3D's scene (classes 0 to 3)
    std::array<float, 2> near_switch = {};    // lod_in, lod_out of the near tier
    float far_end = 0.0f;                     // Terrain3D's range end
};

// V3D-07 5.4: the real texture set as built, once per process.
struct RealTextureSet {
    bool tried = false;
    bool ok = false;
    std::string problem;  // the first problem when not ok
    int size = 0;
    terrain::TextureCompress compress = terrain::TextureCompress::bc3;
    std::vector<godot::Ref<godot::ImageTexture>> albedo;  // by id
    std::vector<godot::Ref<godot::ImageTexture>> normal;
    std::vector<std::array<double, 3>> mean_lin;          // m of 6 per id (ids 0, 13: unused)
    // The images as built, before upload (W42; kept only for the check).
    std::vector<godot::Ref<godot::Image>> albedo_images;
    std::vector<godot::Ref<godot::Image>> normal_images;
    // The packed RGBA8 images before compression (the check only).
    std::vector<godot::Ref<godot::Image>> albedo_raw;
    std::vector<godot::Ref<godot::Image>> normal_raw;
    // The decoded maps per id (colour, height, normal, roughness, AO), kept
    // for the check with --texture-compress none only (T55).
    std::vector<std::array<std::vector<std::uint8_t>, 5>> decoded;
    int assets = 0;
    std::uint64_t file_bytes = 0;
    std::uint64_t read_usec = 0;
    std::uint64_t decode_usec = 0;
    int resized = 0;
    std::uint64_t pack_usec = 0;
    int threads = 0;
    std::uint64_t compress_usec = 0;
    std::uint64_t assets_usec = 0;
    std::uint64_t video_bytes = 0;
    std::uint64_t total_usec = 0;
    std::uint64_t resident_peak = 0;
    std::vector<int> clamped;  // ids whose tint rho was clamped (6)
};

// Times of the last open, in microseconds (10).
struct TerrainTimings {
    std::uint64_t open = 0;
    std::uint64_t layers = 0;
    std::uint64_t buffers = 0;
    std::uint64_t images = 0;
    std::uint64_t import = 0;
    std::uint64_t ground_textures = 0;  // V3D-02 12
    std::uint64_t cells = 0;
    std::uint64_t control = 0;
    std::uint64_t placement = 0;
    std::uint64_t transfer = 0;
    // V3D-06 13.3.
    std::uint64_t factors = 0;
    std::uint64_t field = 0;  // field, control and colour bands together
    std::uint64_t places = 0;
};

// The near tier's work in the last frame (V3D-03 7.1), read by the check
// and the bench.
struct NearFrameStats {
    std::vector<int> attached;
    std::vector<int> dropped;
    std::uint64_t in_flight = 0;    // tasks running after step 6
    std::uint64_t attach_usec = 0;  // step 5
};

// One worker task's slot: what it reads (set by the main thread before the
// task starts, unchanged while it runs) and what it writes (read by the main
// thread only after the task has completed).
// V3D-15 6.4: the near tier's per-candidate choice (V3D-09: species_pick_capped,
// the variant, instance_floats, RealModelSet::clear_branches), shared by
// compute_slot_v9 and the flat walk's collision cells so they cannot drift.
// none: not drawn; placeholder: no model for the pick (the kind's
// placeholder where the cell draws it); model: vm drawn with f (16 floats).
struct RealModelSet;
struct NearPick {
    enum class Out { none, placeholder, model };
    Out out = Out::none;
    const VariantModel* vm = nullptr;
    int slot = -1;
};
[[nodiscard]] NearPick near_pick(const terrain::VegetationInputs& inputs, const terrain::SpeciesWorld& world, const terrain::TileCapTable& caps,
                                 const RealModelSet& models, std::uint8_t tint_mode, const terrain::Candidate& c, float* f);

struct NearSlot {
    bool busy = false;
    std::int64_t task = -1;
    int cell = -1;
    std::uint64_t generation = 0;
    std::uint64_t threshold = 0;
    const terrain::VegetationInputs* inputs = nullptr;
    int m = 0;
    std::uint8_t tint_mode = 0;
    // V3D-09: species_pick_capped into (slot, variant) sets and the class
    // impostors (the near tier draws model LOD 0 and 1 of far instances too).
    bool v9 = false;
    const terrain::SpeciesWorld* world = nullptr;
    const terrain::TileCapTable* caps = nullptr;
    const struct RealModelSet* models = nullptr;
    std::vector<std::pair<int, std::vector<float>>> v9_sets;  // (variant model, buffer)
    std::array<std::vector<float>, 5> imp;                     // per impostor class
    std::array<std::vector<float>, 4> shadow;                  // per far class: every tree's shadow card
    // V3D-08 6.2: with real models the instances go to their species slot
    // (sets 0 to 15) or, without a mesh for the slot, to their kind's
    // placeholder (set 16 + kind); with placeholders to 16 + kind.
    bool real = false;
    std::uint32_t mask = 0;
    const std::array<std::array<float, 3>, 17>* rock_tints = nullptr;
    const terrain::BoulderTone* boulder_tone = nullptr;  // V3D-13 13x: the rock models' tone on any ground
    // The drawn ground: boulders on rock ground take its tone (boulder_drawn_tone).
    std::shared_ptr<const terrain::DrawnGroundMaps> ground;
    std::array<std::vector<float>, terrain::DRAW_SETS> buffers;
    std::array<std::uint32_t, terrain::DRAW_SETS> counts{};
    std::uint64_t usec = 0;
    // V3D-06 11: the cell's boulders per shape and their placement inputs;
    // V3D-08: sets 3 to 5 are the rock slots 10 to 12.
    const terrain::BoulderInputs* boulders = nullptr;
    std::array<std::vector<float>, terrain::BOULDER_SETS> boulder_buffers;
    std::array<std::uint32_t, terrain::BOULDER_SETS> boulder_counts{};
    std::uint64_t boulder_usec = 0;
};

// A computed cell's result, held until it is attached or released.
struct NearResult {
    std::vector<std::pair<int, std::vector<float>>> v9_sets;  // V3D-09
    std::array<std::vector<float>, 5> imp;
    std::array<std::vector<float>, 4> shadow;
    std::array<std::vector<float>, terrain::DRAW_SETS> buffers;
    std::array<std::uint32_t, terrain::DRAW_SETS> counts{};
    std::array<std::vector<float>, terrain::BOULDER_SETS> boulder_buffers;
    std::array<std::uint32_t, terrain::BOULDER_SETS> boulder_counts{};
};

// V3D-08 5.1: one cover task's slot, as NearSlot.
struct CoverSlot {
    bool busy = false;
    std::int64_t task = -1;
    int cell = -1;
    std::uint64_t generation = 0;
    const terrain::CoverInputs* inputs = nullptr;
    const std::array<terrain::CoverTints, terrain::COVER_KIND_COUNT_V9>* tints = nullptr;
    int m = 0;
    bool v9 = false;                // V3D-09 3.4: kinds c6, c7 and corruption
    terrain::CoverV9 cover9;
    std::array<std::vector<float>, terrain::COVER_KIND_COUNT_V9> buffers;
    std::array<std::uint32_t, terrain::COVER_KIND_COUNT_V9> counts{};
    std::uint64_t usec = 0;
};

struct CoverResult {
    std::array<std::vector<float>, terrain::COVER_KIND_COUNT_V9> buffers;
    std::array<std::uint32_t, terrain::COVER_KIND_COUNT_V9> counts{};
};

// V3D-08 7.4: the real models as built, once per process.
// The leaf (false) and impostor (true) shader of the real models
// (terrain_preview_models.cpp).
// V3D-14 7.3 (r11): sway adds the sway block (the leaves' flutter too).
[[nodiscard]] std::string foliage_shader_code(bool impostor, bool sway = false);
// The per-instance LOD dither (second tuning round): its declarations, its
// vertex part and its fragment part, used by both model shaders.
enum class Part { declarations, vertex, fragment };
[[nodiscard]] std::string lod_fade_glsl(Part part);
// Bark, rocks and hulls with the LOD dither. two_sided (V3D-09, the dead
// trees' mirrored instances): no culling, the normal turned to the viewer.
// V3D-14 7.2 (r11): sway, the bark of trees, shrubs and dead trees.
[[nodiscard]] std::string model_shader_code(bool two_sided = false, bool snow = false, bool sway = false);
// V3D-14 7.3 (r11): the ground cover's shader, with or without the sway block.
[[nodiscard]] std::string cover_shader_code(bool sway);
// V3D-09 8.1: the impostor of a class: one unit 3-card mesh, the instance's
// atlas cell in COLOR.a (cell / 31), cell sizes and tints in uniform arrays.
[[nodiscard]] std::string impostor_class_shader_code();
// The global shader parameter holding the main camera's position.
inline constexpr const char* CAMERA_GLOBAL = "unmapped_camera";

struct RealModelSet {
    bool tried = false;
    bool ok = false;
    std::string problem;
    terrain::ModelManifest manifest;
    std::uint32_t mask = 0;  // slots with a mesh
    int species = 0;
    std::array<std::vector<godot::Ref<godot::ArrayMesh>>, terrain::SPECIES_SLOTS> slot_lods;
    std::array<godot::Ref<godot::PackedScene>, terrain::SPECIES_SLOTS> slot_scenes;  // the far tier's
    // The far tier's two meshes per slot (copies whose materials carry the
    // far tier's switch: LOD 1 to 150 m, then the impostor).
    std::array<std::array<godot::Ref<godot::ArrayMesh>, 2>, terrain::SPECIES_SLOTS> far_meshes;
    std::array<std::array<double, 3>, terrain::SPECIES_SLOTS> rock_mean{};          // rock colour means (linear)
    // Headset feedback 5 (T): each rock slot's maps, and the boulder slot the
    // stones (c5) are drawn with (-1: stone_01 as loaded), their triangles
    // per LOD and the mesh's largest half width at scale 1000.
    std::array<godot::Ref<godot::Texture2D>, terrain::SPECIES_SLOTS> rock_albedo;
    std::array<godot::Ref<godot::Texture2D>, terrain::SPECIES_SLOTS> rock_normal;
    int stone_slot = -1;
    std::array<std::uint64_t, 2> stone_tris{};
    float stone_half_width = 0.0f;
    std::array<std::vector<godot::Ref<godot::ArrayMesh>>, terrain::COVER_KIND_COUNT_V9> cover_lods;
    std::array<godot::Ref<godot::Texture2D>, terrain::COVER_KIND_COUNT_V9> cover_albedo;
    std::array<godot::Ref<godot::Texture2D>, terrain::COVER_KIND_COUNT_V9> cover_normal;
    std::array<std::array<double, 3>, terrain::COVER_KIND_COUNT_V9> cover_mean{};      // linear, alpha-weighted
    std::array<double, 8> c6_cell_luma{};  // V3D-09 tune 2: linear luminance of c6's atlas cells (4 x 2)
    // V3D-09: every (slot, variant), the stand draw's table, the classes.
    std::vector<VariantModel> variants;
    terrain::VariantTable vtable;
    // Every entry starts at -1 (no model), so variant() finds nothing in a
    // set the loader never filled; zero would name variants[0] of an empty list.
    using VariantIndex = std::array<std::array<std::int16_t, terrain::MAX_VARIANTS>, terrain::SPECIES_SLOTS>;
    static constexpr VariantIndex no_variants() noexcept {
        VariantIndex t{};
        for (auto& row : t) {
            for (auto& e : row) {
                e = -1;
            }
        }
        return t;
    }
    VariantIndex variant_index = no_variants();
    std::array<ImpostorClass, IMPOSTOR_CLASSES> classes;
    int packs = 0;
    std::string v9_problem;  // why the V3D-09 set cannot be drawn (empty: it can)
    // V3D-13 13x (Paul, 2026-12-10: a branch through the slope): the model an
    // instance of (slot, variant) is drawn with, f its 16 floats from
    // instance_floats; sets f[7] (settle_foot) and returns the model. When
    // its low branches would pass into the ground (branch_burial above
    // BRANCH_TOUCH_M), the slot's other variants that the instance's 64 m
    // tile already draws (caps.holds: the tile cap of V3D-09 8.2 D3 stays
    // met) are tried in turn from the next one up, and the first that clears
    // is drawn; none: nullptr (the
    // tree is not drawn; a conifer in its place was tried and cleared almost
    // none: their lowest whorls are as low). outcome: 0 as drawn, 1 another variant, 2 dropped.
    // With branch_check off, or without a ground, the pick as it is.
    bool branch_check = true;
    [[nodiscard]] const VariantModel* clear_branches(const terrain::VegetationInputs& veg, const terrain::TileCapTable& caps, const terrain::Instance& in,
                                                     int slot, int variant, float* f, int& outcome) const noexcept;
    [[nodiscard]] const VariantModel* variant(int slot, int v) const noexcept {
        if (slot < 0 || slot >= terrain::SPECIES_SLOTS || v < 0 || v >= terrain::MAX_VARIANTS) {
            return nullptr;
        }
        const int i = variant_index[static_cast<std::size_t>(slot)][static_cast<std::size_t>(v)];
        return i >= 0 ? &variants[static_cast<std::size_t>(i)] : nullptr;
    }
    std::uint64_t file_bytes = 0;
    std::uint64_t read_usec = 0;
    std::uint64_t gltf_usec = 0;
    std::uint64_t images_usec = 0;
    std::uint64_t pack_usec = 0;
    std::uint64_t compress_usec = 0;
    std::uint64_t assets_usec = 0;
    std::uint64_t total_usec = 0;
    std::uint64_t video_bytes = 0;
    std::array<std::uint64_t, terrain::MAX_MODEL_LODS> tris_per_lod{};
};

// V3D-07 5.4 step 2: one texture file decoded to S x S bytes of 1 or 3
// channels (Godot's decoder, Lanczos resize where the size differs).
bool decode_texture_map(const godot::String& path, int S, int channels, std::vector<std::uint8_t>& out);

// V3D-13 part 13b: placed rock's scene state (terrain_preview_crags.cpp).
struct CragScene;
struct CragSceneDeleter {
    void operator()(CragScene* s) const noexcept;
};

class TerrainPreview : public godot::Node3D {
    GDCLASS(TerrainPreview, godot::Node3D)

public:
    TerrainPreview() = default;

    ~TerrainPreview() override;

    void _ready() override;
    void _exit_tree() override;
    void _process(double delta) override;
    void _unhandled_input(const godot::Ref<godot::InputEvent>& event) override;

    // Opens a world and replaces the one shown. False when nothing could be
    // shown (the status says why).
    bool open_world(const godot::String& path);

    // --- Read by the check (terrain_check.cpp) --------------------------------
    [[nodiscard]] const TerrainScene& scene() const noexcept { return scene_; }
    [[nodiscard]] const godot::Ref<WorldFile>& world() const noexcept { return world_; }
    [[nodiscard]] godot::Ref<godot::Image> height_image() const { return height_image_; }
    [[nodiscard]] godot::Ref<godot::Image> control_image() const { return control_image_; }
    [[nodiscard]] godot::Ref<godot::Image> colour_image() const { return colour_image_; }
    // V3D-13 4.10.6: the mountain trees the floor was drawn from (the terrain check redraws it, T142).
    [[nodiscard]] const std::vector<terrain::LitterTree>& litter_trees() const { return litter_trees_; }
    // V3D-09: the colour map Terrain3D imported (with corruption, else colour_image).
    [[nodiscard]] godot::Ref<godot::Image> imported_colour_image() const { return colour_corrupted_.is_valid() ? colour_corrupted_ : colour_image_; }
    // The Terrain3D node, or null.
    [[nodiscard]] godot::Node3D* terrain_node() const noexcept { return terrain_; }
    [[nodiscard]] godot::Camera3D* camera() const noexcept { return camera_; }
    [[nodiscard]] godot::MeshInstance3D* sea() const noexcept { return sea_; }
    [[nodiscard]] godot::String status_text() const;
    [[nodiscard]] const terrain::FlyState& start_state() const noexcept { return start_; }
    [[nodiscard]] const terrain::FlyState& fly_state() const noexcept { return fly_; }
    // The first HUD line for a camera at (X, Y, Z), at the current speed and
    // the given frame rate.
    // ", relief 1.5" when --relief is not 1, else empty (the HUD's first line).
    [[nodiscard]] godot::String relief_hud() const;
    [[nodiscard]] std::string hud_at(float X, float Y, float Z, int fps) const;
    [[nodiscard]] bool terrain3d_wanted() const noexcept { return !no_terrain3d_; }
    [[nodiscard]] bool flat_colours_option() const noexcept { return flat_colours_; }
    [[nodiscard]] bool no_trees_option() const noexcept { return no_trees_; }
    [[nodiscard]] std::uint64_t instance_cap() const noexcept { return instance_cap_; }
    [[nodiscard]] bool trees_visible() const noexcept { return trees_visible_; }
    // V3D-03.
    [[nodiscard]] bool whole_map_option() const noexcept { return veg_whole_map_; }
    [[nodiscard]] double veg_radius() const noexcept { return veg_radius_; }
    [[nodiscard]] int veg_threads() const noexcept { return veg_threads_; }
    [[nodiscard]] bool tier_colours_option() const noexcept { return tier_colours_; }
    [[nodiscard]] const terrain::NearCells* near_cells() const noexcept { return near_.get(); }
    [[nodiscard]] godot::Node3D* near_root() const noexcept { return near_root_; }
    [[nodiscard]] const NearFrameStats& near_stats() const noexcept { return near_stats_; }
    // The near tier (or the cover) has every wanted cell filled and no node
    // left to make (V3D-10 reduction round 1).
    [[nodiscard]] bool near_settled() const;
    [[nodiscard]] bool cover_settled() const;
    [[nodiscard]] const terrain::VegetationInputs& vegetation_inputs() const noexcept { return veg_inputs_; }
    // V3D-04.
    [[nodiscard]] const terrain::Look& look() const noexcept { return look_; }
    [[nodiscard]] bool at_peak_option() const noexcept { return at_peak_; }
    // V3D-12: the water model (empty with --look-v3d11 water) and whether
    // this stage's water is drawn.
    [[nodiscard]] const terrain::WaterModel& water_model() const noexcept { return water_; }
    [[nodiscard]] bool water_new() const noexcept { return water_new_; }
    // 3.7's water_level on the drawn field (none without the new water).
    [[nodiscard]] std::optional<float> water_level_at(float X, float Z) const;
    // V3D-15 r3 (engineer's aid): the highest drawn water surface at (X, Z):
    // water_level_at, or a stream ribbon's surface where (X, Z) is on one.
    [[nodiscard]] std::optional<float> drawn_water_surface_at(float X, float Z) const;
    // V3D-12 part 2: the water's nodes and material (null with the v3d11 look).
    [[nodiscard]] godot::Node3D* inland_water_node() const noexcept { return inland_water_; }
    [[nodiscard]] godot::MeshInstance3D* sea_node() const noexcept { return sea_; }
    [[nodiscard]] godot::Ref<godot::Material> water_material() const { return water_mat_; }
    [[nodiscard]] godot::Ref<godot::Material> sea_water_material() const { return sea_mat_; }
    [[nodiscard]] bool look_v3d11_water() const noexcept { return look_v3d11_water_; }
    // V3D-13: the rock relief is drawn (on, not --look-v3d12 mountains, ground detail on).
    [[nodiscard]] bool rock_relief_on() const noexcept { return scene_.rock != nullptr; }
    [[nodiscard]] bool look_v3d12_mountains() const noexcept { return look_v3d12_mountains_; }
    [[nodiscard]] const std::string& rock_shading_status() const noexcept { return rock_shading_status_; }
    [[nodiscard]] bool rock_shading_wanted() const noexcept { return rock_shading_; }
    [[nodiscard]] bool rock_fissures_wanted() const noexcept { return rock_fissures_; }
    // V3D-13 r13 4.9: --ground-relief, and whether the run draws it (real textures, not --look-v3d12 mountains).
    [[nodiscard]] bool ground_relief_on() const noexcept { return ground_relief_ && !look_v3d12_mountains_ && scene_.real_textures; }
    [[nodiscard]] bool rock_shader_rock_on() const noexcept { return rock_shading_ && rock_relief_ && !look_v3d12_mountains_ && scene_.real_textures; }
    [[nodiscard]] const std::string& ground_relief_status() const noexcept { return ground_relief_status_; }
    // V3D-13 r20 (20): the steep path patched in; crest rounding drawn (its texture set).
    [[nodiscard]] bool steep_projection_on() const noexcept { return steep_on_; }
    [[nodiscard]] bool crest_rounding_on() const noexcept { return crest_tex_.is_valid() && steep_on_crest_; }
    [[nodiscard]] const terrain::CrestStats& crest_stats() const noexcept { return crest_stats_; }
    [[nodiscard]] bool ground_kinds_wanted() const noexcept { return ground_kinds_; }
    // T139: FNV-1a 64 over the water's meshes (inland, ribbons, sheet, sea), stones and sea texture.
    [[nodiscard]] std::uint64_t water_bytes_hash() const;
    [[nodiscard]] const terrain::WaterInputs& water_inputs() const noexcept { return water_inputs_; }
    // Inland tiles (LOD 0 and 1) and ribbon tiles drawn; vertices and triangles.
    struct WaterCounts {
        std::uint64_t inland_nodes = 0, ribbon_nodes = 0, vertices = 0, triangles = 0, ribbon_vertices = 0;
        std::uint64_t sea_triangles = 0, spring_stones = 0, spring_nodes = 0, atlas_tiles = 0;
        // r6.4: the stones along water (placed, before the cap, their nodes) and per kind.
        std::uint64_t stones = 0, stones_wanted = 0, stone_nodes = 0, stone_cap = 0;
        std::array<std::uint64_t, 5> stone_kinds{};  // r9: bank, stream, pool, spring, scatter
        std::uint64_t stones_tinted = 0;  // r9: stones given the ground's colour
        double stone_tint_mean = 0.0;
        std::uint64_t mesh_usec = 0, ribbon_usec = 0;
        // r9: the white sheet (vertices, triangles, nodes, white sections handed to it).
        std::uint64_t sheet_vertices = 0, sheet_triangles = 0, sheet_nodes = 0, sheet_sections = 0;
        std::uint64_t stones_filled = 0;  // r11: stream stones raised with the white water's fill
    };
    [[nodiscard]] const WaterCounts& water_counts() const noexcept { return water_counts_; }
    // r6.4: the stones along water as placed (after the cap) and the cap's scale.
    [[nodiscard]] const std::vector<terrain::WaterStone>& water_stones() const noexcept { return water_stones_; }
    [[nodiscard]] float water_stone_scale() const noexcept { return stone_scale_; }
    // r9: the white sections the LOD 0 strips handed to the sheet (checks).
    [[nodiscard]] const std::vector<terrain::WhiteSec>& water_white_secs() const noexcept { return white_secs_; }
    // Key O: this stage's water or --look-v3d11 water, reopening the world.
    bool toggle_water();
    [[nodiscard]] std::string water_bench_line() const;
    // Ribbon vertices drawn from (X, Z) at the level in force (6.3).
    [[nodiscard]] std::uint64_t ribbon_vertices_drawn(float X, float Z) const;
    [[nodiscard]] godot::DirectionalLight3D* sun() const noexcept { return sun_; }
    // The mesh of a vegetation kind and LOD as built (shared by Terrain3D's
    // mesh asset and the near tier's nodes); null before it is built.
    [[nodiscard]] godot::Ref<godot::ArrayMesh> vegetation_mesh(int kind, int lod) const;
    // V3D-04 9.2: the bench's look line (without the UNMAPPED-TERRAIN-BENCH
    // prefix); empty without ground cells.
    [[nodiscard]] std::string look_bench_line() const;
    // The HUD's vegetation line (9.2).
    [[nodiscard]] std::string vegetation_hud_line() const;
    // Places the camera (the check's path).
    void set_fly_state(const terrain::FlyState& state);
    // The start of the forest path of 12.1 (60 m above the ground and at
    // least 60 m above the sea, heading 0 or 180).
    [[nodiscard]] terrain::FlyState forest_start() const;
    // The world shown, as opened.
    [[nodiscard]] const godot::String& current_path() const noexcept { return current_path_; }

    // V3D-05 (terrain_preview_markers.cpp).
    [[nodiscard]] const terrain::MarkerLoad& marker_load() const noexcept { return marker_load_; }
    [[nodiscard]] const std::vector<terrain::Marker3D>& markers() const noexcept { return markers_; }
    [[nodiscard]] const std::vector<std::size_t>& marker_jump_order() const noexcept { return jump_order_; }
    [[nodiscard]] const std::vector<std::size_t>& shown_labels() const noexcept { return shown_labels_; }
    // Per shown label: drawn, or hidden by the declutter (markers3d.hpp).
    [[nodiscard]] const std::vector<bool>& labels_drawn() const noexcept { return labels_drawn_; }
    [[nodiscard]] godot::Node3D* markers_root() const noexcept { return markers_root_; }
    [[nodiscard]] bool no_markers_option() const noexcept { return no_markers_; }
    [[nodiscard]] std::optional<std::int64_t> year_option() const noexcept { return opt_year_; }
    [[nodiscard]] const godot::String& at_marker_option() const noexcept { return at_marker_; }
    [[nodiscard]] int jump_position() const noexcept { return jump_pos_; }
    // The viewport height the beacons and labels are computed for.
    [[nodiscard]] int marker_viewport_height() const;
    // Beacons and labels for a camera at (X, Y, Z) (10), and the HUD's
    // marker line; nothing while Markers is hidden.
    void markers_frame(float X, float Y, float Z);
    // HUD line 3 (8.2).
    [[nodiscard]] std::string markers_hud_text() const;
    // Key M: Markers visible or not; false when nothing is loaded.
    bool toggle_markers();
    // Keys N (+1) and Shift+N (-1): the camera to the next or previous entry
    // of the jump order; false when there is none.
    bool jump_marker(int direction);
    // The label pixel size (W26) and the beacon quad's draw box.
    static constexpr float LABEL_PIXEL_SIZE = 0.0017f;
    static constexpr int LABEL_FONT_SIZE = 20;
    static constexpr int LABEL_OUTLINE_SIZE = 6;
    static constexpr float LABEL_OFFSET_PX = 24.0f;
    static constexpr float BEACON_TOP = 30000.0f;

    // V3D-06.
    [[nodiscard]] int ground_detail_option() const noexcept { return ground_detail_; }
    [[nodiscard]] const terrain::Relief& relief_option() const noexcept { return relief_; }
    // V3D-13 4.10: the mountain frame when the tree line is on, else null.
    [[nodiscard]] const terrain::AlpineFrame* alpine_frame() const noexcept { return alpine_.on() ? &alpine_ : nullptr; }
    [[nodiscard]] bool no_boulders_option() const noexcept { return no_boulders_; }
    [[nodiscard]] std::array<std::uint64_t, 3> branch_counts() const noexcept {
        return {branch_counts_.trees, branch_counts_.changed, branch_counts_.dropped};
    }
    [[nodiscard]] int detail_threads_option() const noexcept { return detail_threads_; }
    [[nodiscard]] bool boulders_on() const noexcept { return boulders_on_; }
    [[nodiscard]] godot::Node3D* boulders_root() const noexcept { return boulders_root_; }
    [[nodiscard]] const terrain::BoulderInputs& boulder_inputs() const noexcept { return boulder_inputs_; }
    [[nodiscard]] const std::shared_ptr<const terrain::DrawnGroundMaps>& ground_maps() const noexcept { return ground_maps_; }
    [[nodiscard]] godot::Ref<godot::ArrayMesh> boulder_mesh(int shape, int lod) const;
    // V3D-13 part 13b: placed rock (terrain_preview_crags.cpp).
    [[nodiscard]] const CragScene* crag_scene() const noexcept { return crags_.get(); }
    [[nodiscard]] bool no_crags_option() const noexcept { return no_crags_; }
    void crags_build();
    void crags_open();
    void crags_close();
    void crags_frame();
    bool crags_option(const godot::String& arg, const godot::PackedStringArray& args, int64_t& i, bool has_one);
    void crags_status(std::vector<godot::String>& lines) const;
    void crags_bench() const;
    [[nodiscard]] const terrain::CragSet* crag_set() const noexcept;
    [[nodiscard]] const terrain::CragInputs* crag_inputs() const noexcept;
    // T140: every live node against the list (counts, LOD settings); false with a problem.
    [[nodiscard]] bool crags_nodes_check(std::string& problem, std::uint64_t& nodes) const;
    godot::MultiMeshInstance3D* crags_node(std::vector<float>& instances, std::uint32_t n, const godot::Ref<godot::ArrayMesh>& mesh,
                                           int lod, float far_end, bool cast, std::vector<float>* reaches);
    // Every requested chunk back from the worker and its nodes made (near_settled reads it).
    [[nodiscard]] bool crags_settled() const;
    // Copies the imported colour map and the fine control map for the rock's tone (before they are released).
    void crags_keep_maps();
    // The drawn control and colour maps after the import (placed rock and boulders).
    void keep_ground_maps();
    // The bench's detail lines (without the prefix); empty when off.
    [[nodiscard]] std::string detail_bench_line() const;
    void build_rock_plan(const terrain::Layout& layout, int s);
    [[nodiscard]] std::string detail_stats_line() const;
    // Key J: ground detail on or off, reopening the world as key G does.
    bool toggle_detail();

    // V3D-07.
    [[nodiscard]] bool textures_real_option() const noexcept { return textures_real_; }
    [[nodiscard]] int texture_size_option() const noexcept { return texture_size_; }
    [[nodiscard]] terrain::TextureCompress texture_compress_option() const noexcept { return texture_compress_; }
    [[nodiscard]] const godot::String& texture_root() const noexcept { return texture_root_; }
    [[nodiscard]] const terrain::Look7& look7_option() const noexcept { return look7_; }
    // The V3D-07 items in force: --look-v3d03 light turns off light, shadows
    // and ao; generated textures turn off macro and projection.
    [[nodiscard]] terrain::Look7 look7() const noexcept;
    [[nodiscard]] const RealTextureSet& real_textures() const noexcept { return real_; }
    [[nodiscard]] int real_texture_builds() const noexcept { return real_builds_; }
    // The bench's texture and rock lines (10.3, without the prefix).
    [[nodiscard]] std::string textures_bench_line() const;
    [[nodiscard]] std::string rock_bench_line() const;
    // Key K: textures real or generated, reopening the world; false when it
    // does not apply (no biome layer, --flat-colours).
    bool toggle_textures();
    // Key L: light, shadows and ao together between V3D-07's and V3D-06's.
    bool toggle_light();

    // V3D-08 (terrain_preview_models.cpp, terrain_preview_cover.cpp).
    [[nodiscard]] const terrain::Look8& look8_option() const noexcept { return look8_; }
    // The items in force: --models placeholder and --ground-cover off and
    // --veg-shadows off turn their item off too.
    [[nodiscard]] bool models_real() const noexcept { return scene_.models_real; }
    [[nodiscard]] bool cover_on() const noexcept { return cover_ != nullptr; }
    [[nodiscard]] bool veg_shadows_on() const noexcept { return look8_.veg_shadows && veg_shadows_; }
    [[nodiscard]] const RealModelSet& real_models() const noexcept { return models_; }
    [[nodiscard]] int real_model_builds() const noexcept { return model_builds_; }
    [[nodiscard]] double cover_radius() const noexcept { return cover_radius_; }
    [[nodiscard]] int cover_density() const noexcept { return cover_density_; }
    [[nodiscard]] const terrain::NearCells* cover_cells() const noexcept { return cover_.get(); }
    [[nodiscard]] godot::Node3D* cover_root() const noexcept { return cover_root_; }
    [[nodiscard]] const terrain::CoverInputs& cover_inputs() const noexcept { return cover_inputs_; }
    [[nodiscard]] bool cover_v9() const noexcept { return cover_v9_; }
    [[nodiscard]] const terrain::CoverV9& cover9() const noexcept { return cover9_; }
    [[nodiscard]] const std::array<terrain::CoverTints, terrain::COVER_KIND_COUNT_V9>& cover_tints() const noexcept { return cover_tints_; }
    // V3D-14 r10 (T230): a cover kind's LOD 0 material and its atlas mean (linear).
    [[nodiscard]] godot::Ref<godot::Material> cover_material(int kind) const { return cover_materials_[static_cast<std::size_t>(kind)]; }
    [[nodiscard]] std::array<double, 3> cover_mean(int kind) const { return models_.cover_mean[static_cast<std::size_t>(kind)]; }
    [[nodiscard]] const std::array<std::array<float, 3>, 17>& rock_tints() const noexcept { return rock_tints_; }
    [[nodiscard]] const godot::String& model_root() const noexcept { return model_root_; }
    // The bench's model and cover lines (9.3, without the prefix).
    [[nodiscard]] std::string models_bench_line() const;
    [[nodiscard]] std::string cover_bench_line() const;
    // Key V: models real or placeholder, reopening the world. Key C: the
    // ground cover's node shown or hidden (bookkeeping runs on).
    bool toggle_models();
    bool toggle_cover();
    // V3D-08 second tuning round: key F, the distance fog (the option
    // --fog on|off; --look-v3d07 fog or all: none). Returns whether it is on.
    bool toggle_fog();
    // V3D-09 (terrain_preview_species.cpp, terrain_preview_corruption.cpp).
    [[nodiscard]] const terrain::Look9& look9() const noexcept { return look9_; }
    [[nodiscard]] bool v9_on() const noexcept { return scene_.v9; }
    [[nodiscard]] bool corruption_option() const noexcept { return corruption_opt_; }
    [[nodiscard]] const terrain::SpeciesWorld& species_world() const noexcept { return species_world_; }
    [[nodiscard]] std::uint32_t species_mask() const noexcept;  // the slots drawn (V3D-08's 16 in the old look)
    [[nodiscard]] std::string species_status_line() const;
    [[nodiscard]] std::string corruption_status() const;
    [[nodiscard]] std::string species_bench_line() const;
    // The pick of a candidate as both tiers draw it (v9).
    [[nodiscard]] terrain::SpeciesPick v9_pick(const terrain::Candidate& c) const;
    // Headset feedback 2 (H): what stands on the ground round (cx, cz).
    [[nodiscard]] FootStats foot_stats(float cx, float cz, float radius) const;
    void print_foot_report();
    [[nodiscard]] CasterCount count_casters(float X, float Y, float Z, float radius) const;
    void print_caster_report() const;
    [[nodiscard]] bool foot_report_option() const noexcept { return foot_report_; }
    // Key X: corruption on or off, reopening the world (as keys G and V).
    bool toggle_corruption();
    // Controls (Paul, 2026-11-29; terrain_preview_pick.cpp). Interactive:
    // not a screenshot, bench or check run, with a display.
    [[nodiscard]] bool interactive() const;
    [[nodiscard]] terrain::MouseState mouse_state() const noexcept { return mouse_; }
    // What a ray meets first: markers (1), tree, shrub, snag and rock
    // models (2), the ground (4), as one HUD line starting "pick: ".
    static constexpr unsigned PICK_MARKERS = 1;
    static constexpr unsigned PICK_MODELS = 2;
    static constexpr unsigned PICK_GROUND = 4;
    [[nodiscard]] std::string pick_text(const terrain::PickRay& ray, unsigned what = 7) const;
    // The ray of a screen point (the camera's), picked into the HUD.
    void pick_at_screen(const godot::Vector2& position);
    [[nodiscard]] const std::string& pick_line() const noexcept { return pick_line_; }
    [[nodiscard]] bool fog_on() const noexcept { return look8_.fog && fog_on_; }
    [[nodiscard]] bool grade_on() const noexcept { return look8_.grade; }

    // V3D-14 part 1 (terrain_preview_atmosphere.cpp): the sky state and day
    // and night.
    [[nodiscard]] const terrain::LookV3d13& look_v3d13() const noexcept { return look13_; }
    [[nodiscard]] int time_minutes() const noexcept { return time_minutes_; }
    // The state drawn now (V3D-13's afternoon with --look-v3d13 time).
    [[nodiscard]] terrain::SkyState sky_state_now() const;
    // The time moves the sun: not with --look-v3d13 time, nor with key L at V3D-06's light.
    [[nodiscard]] bool time_moves_sun() const;
    [[nodiscard]] std::string atmosphere_status() const;
    [[nodiscard]] godot::DirectionalLight3D* moon_light() const noexcept { return moon_; }
    [[nodiscard]] godot::DirectionalLight3D* sun_light() const noexcept { return sun_; }
    [[nodiscard]] const godot::Ref<godot::ShaderMaterial>& atmosphere_sky_material() const noexcept { return sky_mat_; }
    [[nodiscard]] godot::Color sky_ground_colour() const noexcept { return sky_ground_; }
    // Key Y / Shift+Y and the left X: the next (dir > 0) or previous preset;
    // prints the status line (R8).
    void step_time(int dir);
    // The check's T180 to T182: set the time at once, as --time does.
    void set_time_minutes(int minutes);
    static constexpr const char* MOON_NODE = "Moon";
    // V3D-14 part 2 (terrain_preview_atmosphere.cpp): place moods.
    // The moods taken into account: none with --look-v3d13 moods, --moods
    // off or key I off; else every mood not listed in --moods.
    [[nodiscard]] unsigned moods_off_mask() const noexcept;
    [[nodiscard]] bool moods_wanted() const noexcept;
    [[nodiscard]] const terrain::MoodField& mood_field() const noexcept { return mood_field_; }
    [[nodiscard]] int mood_radius() const noexcept { return mood_radius_; }
    [[nodiscard]] terrain::FogMode fog_mode() const noexcept { return fog_mode_; }
    // W' at the head as last computed, and the weights the environment shows
    // (applied when any weight moved by MOOD_APPLY_STEP, or reached 0 or 1000).
    [[nodiscard]] const terrain::MoodValues& mood_weights_head() const noexcept { return mood_w_; }
    [[nodiscard]] const terrain::MoodValues& mood_weights_applied() const noexcept { return mood_applied_; }
    [[nodiscard]] const terrain::FairyFacts& fairy_facts() const noexcept { return fairy_; }
    // The base of 6.5 now (time, light and fog) and its combination with the applied weights.
    [[nodiscard]] terrain::MoodBase mood_base_now() const;
    [[nodiscard]] terrain::MoodLook mood_look_now() const;
    // The head centre (R5) moved: W' there; force applies it at once. The
    // check calls it with its own positions.
    void mood_update(const godot::Vector3& head, bool force);
    // The check's T186: the moods turned off as --moods does.
    void set_moods_off(unsigned off);
    // Key I.
    void toggle_moods();
    [[nodiscard]] float mood_fog_height() const noexcept { return mood_fog_height_; }
    [[nodiscard]] std::size_t fog_volume_count() const noexcept { return fog_boxes_.size(); }
    static constexpr int MOOD_APPLY_STEP = 4;  // per mille
    [[nodiscard]] bool option_given(const char* option) const {
        for (const std::string& o : given_options_) {
            if (o == option) {
                return true;
            }
        }
        return false;
    }

    // V3D-10 (terrain_preview_perf.cpp).
    [[nodiscard]] terrain::Quality quality_level() const noexcept { return quality_; }
    [[nodiscard]] bool look_v3d09_option() const noexcept { return look_v3d09_; }
    // V3D-10 reduction rounds 1 and 2: tile nodes made only near their cell
    // (every level but --look-v3d09 all).
    [[nodiscard]] bool lazy_tiles_on() const noexcept { return lazy_tiles_; }
    // Whether filled cell q's tile nodes are made (or queued): always without lazy tiles.
    [[nodiscard]] bool near_tiles_present(int q) const {
        const auto t = near_tiles_.find(q);
        return !lazy_tiles_ || t == near_tiles_.end() || t->second.present;
    }
    // The items of 8.2 as they are in force now (the far budget and far end
    // as set for the next open).
    [[nodiscard]] terrain::QualitySettings quality_in_force() const;
    [[nodiscard]] std::string quality_status_line() const;
    // Key P: flat and vr in turn; false with --look-v3d09 all or no world.
    bool cycle_quality();
    [[nodiscard]] bool veg_shadow_cards() const noexcept { return veg_cards_; }
    [[nodiscard]] float lod_scale() const noexcept { return static_cast<float>(lod_scale_pm_) / 1000.0f; }
    [[nodiscard]] float impostor_scale() const noexcept { return static_cast<float>(impostor_scale_pm_) / 1000.0f; }
    [[nodiscard]] int far_end() const noexcept { return far_end_; }
    [[nodiscard]] const godot::Ref<StereoProxyInterface>& stereo_interface() const noexcept { return stereo_; }
    // A proxy interface of the given eye size, initialised and added to the
    // XR server (the preview's, and the check's T102); null on failure.
    static godot::Ref<StereoProxyInterface> make_stereo_interface(int eye_w, int eye_h);
    static void drop_stereo_interface(const godot::Ref<StereoProxyInterface>& iface);
    static constexpr const char* LOD_SCALE_GLOBAL = "unmapped_lod_scale";
    static constexpr const char* IMPOSTOR_SCALE_GLOBAL = "unmapped_impostor_scale";  // headset feedback 3 (M)
    static constexpr const char* LOD1_SHADE_GLOBAL = "unmapped_lod1_shade";  // V3D-16 part 9: 1 where lod1_shade is in force
    static constexpr const char* SUN_TOWARD_GLOBAL = "unmapped_sun_toward";  // V3D-13 13x: toward the sun (world, unit)
    static constexpr const char* SNOW_GLOBAL = "unmapped_snow_colour";  // V3D-13 13x: snow on the rock models (linear)
    static constexpr const char* WIND_TIME_GLOBAL = "unmapped_wind_time";  // V3D-14 R4: the stage clock (s)
    // V3D-14 7.1 (r11): the wind's globals.
    static constexpr const char* WIND_DIR_GLOBAL = "unmapped_wind_dir";
    static constexpr const char* WIND_STRENGTH_GLOBAL = "unmapped_wind_strength";
    static constexpr const char* WIND_RADIUS_GLOBAL = "unmapped_wind_radius";
    static constexpr const char* WIND_SHADOWS_GLOBAL = "unmapped_wind_shadows";
    static constexpr const char* CLOUD_OFF_GLOBAL = "unmapped_cloud_off";  // V3D-14 5.11 (r19): the clouds' drift (km)
    [[nodiscard]] const terrain::BoulderTone& boulder_tone() const noexcept { return boulder_tone_; }

    // Key T: vegetation on or off (enabled on every mesh asset). Key G:
    // reopen the world with the other ground, keeping the camera. Both do
    // nothing when they do not apply (V3D-02 10.2); they return whether
    // something changed.
    bool toggle_trees();
    bool toggle_ground();

    // --- V3D-15 the flat walk (terrain_preview_walk.cpp) -------------------------------------
    // The interactive flat run's walk and fly (not --vr, scripted, --perf or --replay runs).
    [[nodiscard]] bool walk_active() const noexcept { return walk_active_; }
    [[nodiscard]] const terrain::WalkState& walk_state() const noexcept { return walk_; }
    [[nodiscard]] const terrain::WalkOptions& walk_options() const noexcept { return walk_opts_; }
    // The scene's walk world: support, drawn ground, collision (cells built
    // on demand on the main thread when missing: counted late).
    [[nodiscard]] terrain::WalkWorld walk_world();
    // One collision cell's shapes as the builder makes them (6.4), on the
    // calling thread; trees as drawn when trees are shown.
    [[nodiscard]] std::vector<terrain::Shape> walk_build_cell(int cx, int cy, bool trees, bool markers = true) const;
    // r3: the cells cx0..cx1 x cy0..cy1 (inclusive) from one placement pass
    // over their neighbours, by key cy n + cx.
    [[nodiscard]] std::map<int, std::vector<terrain::Shape>> walk_build_block(int cx0, int cy0, int cx1, int cy1, bool trees, bool markers = true) const;
    // r3 (checks): the drawn triangles (world) of what blocks within
    // `radius` of (X, Z): the bark of trees (LOD 0, the profiled height),
    // boulders and crag pieces, each with its owner's origin. Needs --walk-check.
    struct WalkTri {
        std::array<double, 3> a, b, c;
        double ox = 0.0, oz = 0.0;
        terrain::ObstacleWhat what = terrain::ObstacleWhat::tree;
    };
    // r5 (16.2): a tree's triangles only where its bark blocks (thick enough
    // as placed, or the whole of a low wood), unless all_wood.
    [[nodiscard]] std::vector<WalkTri> walk_mesh_triangles(double X, double Z, double radius, bool trees = true, bool all_wood = false) const;
    // Check only (point 8 of r3): every vegetation candidate within radius m
    // of (X, Z), with its kind, species, variant, bearing and LOD distances.
    [[nodiscard]] std::vector<std::string> walk_check_near_list(double X, double Z, double heading_deg, double radius) const;
    // r3: the body's radius (walk_clearance of the camera) and the camera's near plane.
    [[nodiscard]] double walk_radius() const;
    static constexpr float WALK_NEAR_M = 0.05f;  // r3: the flat walk's near plane (VR's)
    // r3: the tour text of the flat view (item 5): shown, and its text.
    [[nodiscard]] bool tour_text_shown() const;
    [[nodiscard]] std::string tour_text_now() const;
    // r3 check hooks: a tour (B's steps through tour_step_flat), the tour
    // text as if shown `seconds` ago, F1's hidden texts.
    void walk_check_tour(const std::vector<terrain::TourPlace>& places);
    bool walk_check_tour_step(int direction);
    void walk_check_tour_age(double seconds);
    void walk_check_hide_texts(bool hidden);
    [[nodiscard]] godot::Label* tour_label() const noexcept { return tour_label_; }
    [[nodiscard]] float camera_near() const;
    // Check hooks (T250 to T253): a walk placement at (x, z) with its line
    // printed (3 x 3 cells built on the main thread first), and one step.
    terrain::FreeResult walk_check_place(double x, double z, double heading_deg);
    terrain::WalkEvents walk_check_step(const terrain::WalkInput& in, double dt, std::uint64_t& query_usec);
    void walk_check_fly(double x, double camera_y, double z);
    // r5: the r4 rules (no low wood, every piece of bark blocks) or r5's; empties the cell cache.
    void walk_check_rules(bool low_wood, double min_thick);
    // r4 (T287): the walker standing at (x, z) with its feet at f, on the ground, still.
    void walk_check_stand(double x, double z, double f, double heading_deg);
    // r13: moods, wind and mist brought to the view's place at once (a tour jump).
    void atmosphere_after_jump();
    // r4 diagnosis: every crag piece (any class) and boulder within r m of (x, z), with the drawn top over the point.
    [[nodiscard]] std::vector<std::string> walk_check_rocks_at(double x, double z, double r) const;
    // r4: --walk-probe X Z (world metres; T287 walks the rock there first).
    [[nodiscard]] const std::optional<std::array<double, 2>>& walk_probe() const noexcept { return walk_probe_; }
    // A tour stop's placement (5): walk or fly.
    void walk_tour_place(const terrain::TourPlace& p);
    // The 3 x 3 main-thread builds of placements: count and the last's time.
    [[nodiscard]] std::uint64_t walk_place_build_usec() const noexcept { return walk_place_build_usec_; }
    [[nodiscard]] std::size_t walk_cells_cached() const noexcept { return walk_cells_.size(); }
    // The near tier's V3D-09 sets of near cell q, computed on the calling thread (T251).
    [[nodiscard]] std::vector<std::pair<int, std::vector<float>>> near_v9_sets_now(int q) const;
    [[nodiscard]] int near_grid_side() const;
    // The terrain cell of a point (6.2: the 16 m cell centred on its vertex).
    [[nodiscard]] std::array<int, 2> walk_cell_of(double X, double Z) const;

    // Sea of V3D-02 7.
    static constexpr float SEA_SIDE = 800000.0f;
    static constexpr float CAMERA_FAR = 450000.0f;
    static constexpr float FOG_BEGIN = 200000.0f;
    static constexpr float FOG_END = 400000.0f;

    // Texts of section 7.
    static constexpr const char* NO_TERRAIN3D_TEXT =
        "Terrain3D is not in this build (configure with -DUNMAPPED_BUILD_TERRAIN3D=ON): showing the sea plane only.";
    static constexpr const char* NO_ELEVATION_TEXT =
        "This world has no elevation layer, so there is no terrain to show.";
    static constexpr const char* NO_WORLD_TEXT =
        "No world given: pass an absolute path after --, or use Open world...";

protected:
    static void _bind_methods();

private:
    void parse_options(const godot::PackedStringArray& args);
    void refuse(const godot::String& text);
    void clear_world();
    void read_optional_layer(const char* name, const char* type, std::vector<godot::String>& notes);
    void build_ground_assets();
    // V3D-07 (terrain_preview_textures.cpp).
    bool build_real_textures();
    void set_real_texture_assets(godot::Object* assets_object);
    void apply_material_features();
    void count_rock_overlays(std::span<const std::uint32_t> control);
    bool make_terrain();
    void add_vegetation();
    void place_sea();
    void apply_shadow_filter();  // V3D-14 r5
    float shadow_split1_now();  // V3D-14 r7 aid
    bool shadow_fit_read_ = false;
    float shadow_fit_split1_ = 0.0f;
    void apply_light();
    void place_start();
    void apply_camera();
    void show_status();
    void update_hud();
    void after_load();

    // Markers (terrain_preview_markers.cpp).
    void markers_load();
    void markers_open();
    void markers_close();
    // V3D-06 (terrain_preview.cpp): the field, control and colour images.
    void build_detail();
    void build_boulder_meshes();
    void markers_build_nodes();
    void print_markers_bench_line();
    void print_markers_frame_line();

    void on_open_pressed();
    void on_file_selected(const godot::String& path);
    void take_screenshot();
    // V3D-12 headset feedback 2: --sway <n>, n consecutive frames with a small
    // head sway (and, with --water-time, the water's clock at 90 Hz).
    void sway_frame();
    // V3D-16 part 9: the LOD study (terrain_preview_study.cpp, UNMAPPED_LOD_STUDY).
    struct LodStudyState;
    std::shared_ptr<LodStudyState> lod_study_;
    [[nodiscard]] bool lod_study_begin();
    void lod_study_pose();
    void lod_study_frame();
    godot::Ref<godot::Image> capture_image();
    void finish_screenshot(const godot::Ref<godot::Image>& image);
    void gpu_view_frame();  // V3D-08 9.3
    void run_check_deferred();
    void bench_first_frame();
    void bench_view_frame();
    void bench_flight_frame();
    void start_flight();
    void on_first_drawn_frame();
    void finish_bench();
    void start_effect();
    void bench_effect_frame();
    // V3D-10 (terrain_preview_perf.cpp).
    void perf_start();
    void perf_begin_path();
    void perf_process();
    void perf_drawn();
    void perf_frame_begin();
    void perf_pre_draw();
    void perf_record(std::uint64_t frame_us);
    void perf_finish_path();
    void perf_apply_pose(int k);
    [[nodiscard]] terrain::PerfWorld perf_world() const;
    [[nodiscard]] std::uint64_t late_total() const;
    void apply_quality_settings(const terrain::QualitySettings& q);
    void apply_quality_runtime();
    void stereo_open();
    void stereo_close();
    int run_picture_diff();

    // Near tier (terrain_preview_near.cpp).
    void near_open();
    // V3D-10 reduction round 2: every near model and cover material drawn
    // once, in front of the camera, for PREWARM_FRAMES frames after an open,
    // so their pipelines (multiview and shadow variants included) are
    // compiled before the camera meets them; gone before anything settles.
    void prewarm_open();
    void prewarm_close();
    godot::Node3D* prewarm_root_ = nullptr;
    int prewarm_frames_ = 0;
    static constexpr int PREWARM_FRAMES = 3;
    void near_close();
    void near_frame();
    // V3D-08.
    bool build_real_models();
    // V3D-09.
    void build_impostor_classes(const std::vector<std::array<godot::Ref<godot::Image>, 2>>& impostors);
    void species_open();
    void corruption_open();
    void corruption_colours();
    void add_vegetation_v9(godot::Object* instancer);
    terrain::Look9 look9_;
    bool corruption_opt_ = true;
    bool hud_off_ = false;  // --hud off
    std::optional<terrain::PlaceClass> at_wood_;
    bool at_corruption_ = false;
    terrain::SpeciesWorld species_world_;
    // V3D-13: --rock-relief, --look-v3d12 mountains (rock relief off).
    bool rock_relief_ = true;
    // V3D-13 part 13b.
    bool no_crags_ = false;
    int crag_density_pm_ = -1;  // -1: the quality's default
    int crag_far_end_m_ = 0;    // 0: the quality's default
    std::unique_ptr<CragScene, CragSceneDeleter> crags_;
    std::shared_ptr<const terrain::DrawnGroundMaps> ground_maps_;
    bool look_v3d12_mountains_ = false;
    // V3D-13 r5: --rock-shading, --ground-kinds (4.7, 4.8).
    bool rock_shading_ = true;
    bool rock_fissures_ = true;  // V3D-13 r11 4.8: --rock-fissures
    godot::Ref<godot::ImageTexture> fissure_noise_;
    bool ground_relief_ = true;  // V3D-13 r13 4.9: --ground-relief
    godot::Ref<godot::ImageTexture> ground_relief_tex_;
    // V3D-13 r20 (20): the steep path in the override, and the crest texture (made at load).
    bool steep_on_ = false;
    bool steep_on_crest_ = false;
    godot::Ref<godot::ImageTexture> crest_tex_;
    terrain::CrestStats crest_stats_;
    std::string ground_relief_status_ = "ground relief: off";
    bool ground_kinds_ = true;
    // V3D-13 4.10: --tree-line on|off (trees up the mountains, the lowered snow line).
    bool tree_line_ = true;
    terrain::AlpineFrame alpine_;
    godot::PackedByteArray veg_control_;  // the fine control the placement reads (shared with control_image_)
    std::string alpine_status_;
    void mountain_litter(std::span<const terrain::LitterTree> trees);  // V3D-13 4.10.3 r15
    std::vector<terrain::LitterTree> litter_trees_;
    std::string rock_shading_status_ = "rock shading: off";
    std::array<std::uint64_t, terrain::GROUND_KIND_COUNT> kind_counts_{};
    void install_rock_shader();
    // V3D-12 (terrain_preview_water.cpp).
    bool look_v3d11_water_ = false;
    std::optional<terrain::AtWater> at_water_;
    std::optional<float> water_time_;
    std::optional<float> water_fade_;
    std::optional<bool> water_glint_soft_;
    bool water_new_ = false;
    terrain::WaterInputs water_inputs_;
    terrain::WaterModel water_;
    terrain::WaterFilter water_filter_;
    std::uint64_t water_usec_ = 0;
    godot::Node3D* inland_water_ = nullptr;
    int water_fade_q_ = 1500;       // 6.2 in force
    bool water_glint_q_ = false;
    godot::Ref<godot::ShaderMaterial> water_mat_;
    godot::Ref<godot::ShaderMaterial> sea_mat_;
    godot::Ref<godot::ImageTexture> water_normal_;
    godot::Ref<godot::ImageTexture> sea_tex_;  // V3D-12 r3 A: the sea's thickness and weight
    godot::Ref<godot::ImageTexture> gnd_index_tex_;  // V3D-12 r4: the ground atlas
    godot::Ref<godot::ImageTexture> gnd_atlas_tex_;
    void water_place_stones(std::vector<terrain::WaterStone> stones);
    std::vector<terrain::WaterStone> water_stones_;
    terrain::StoneIndex stone_index_;
    float stone_scale_ = 1.0f;
    struct StoneNode {
        godot::MultiMeshInstance3D* node = nullptr;
        float reach = 0.0f;  // V3D-16 r5: farthest instance origin from the box centre (m)
    };
    std::vector<StoneNode> stone_nodes_;
    std::vector<godot::Ref<godot::ShaderMaterial>> stone_mats_;  // lod_out = the range in force
    godot::Ref<godot::ImageTexture> water_foam_;
    struct RibbonNode {
        godot::MeshInstance3D* node = nullptr;
        int band = 0;
    };
    std::vector<RibbonNode> ribbon_nodes_;
    // Per ribbon piece drawn: anchor x, z, band, LOD 0 and LOD 1 vertex counts, tile centre x, z.
    struct RibbonDraw {
        float x = 0.0f, z = 0.0f;
        int band = 0;
        std::uint32_t v0 = 0, v1 = 0;
        float cx = 0.0f, cz = 0.0f;
    };
    std::vector<RibbonDraw> ribbon_draws_;
    WaterCounts water_counts_;
    std::vector<terrain::WhiteSec> white_secs_;  // r9
    std::atomic<std::uint64_t> carve_usec_{0};
    void water_make_materials();
    void water_apply_quality();
    // Parses one V3D-12 option at args[i]; true when it was one (i advanced).
    bool parse_water_option(const godot::PackedStringArray& args, int64_t& i);
    void water_read_wind();
    void water_build(const terrain::Layout& layout, int s);
    void water_surface_open();
    void water_surface_close();
    void water_place_start(float& x, float& z, float& heading, bool& found);
    [[nodiscard]] float floor_ground(float X, float Z) const;
    [[nodiscard]] double wade_ground(double X, double Z) const;
    void cover_open();
    void cover_close();
    void cover_frame();
    void cover_attach(int q, CoverResult& result);
    void cover_free_nodes(int q);
    void compute_cover_slot(int slot);
    void finish_cover_slot(CoverSlot& slot);
    void compute_open_tints();
    void use_boulder_for_stones();  // headset feedback 5 (T)
    void near_attach(int q, NearResult& result);
    void near_free_nodes(int q);
    void compute_near_slot(int slot);
    void finish_slot(NearSlot& slot);
    // V3D-10 reduction round 1: nodes made and freed under a per-frame
    // budget (terrain_preview_near.cpp).
    struct NodeOp {
        int owner = 0;  // 0 the near tier (vegetation and boulders), 1 the cover
        int q = 0;
        std::function<void()> make;
    };
    static constexpr std::size_t NODE_OPS_PER_FRAME = 128;
    static constexpr std::size_t NODE_OPS_MAX = 384;
    // V3D-14 4.4 lever 3: the cap on node making after a jump.
    bool jump_cap_on_ = true;  // UNMAPPED_JUMP_CAP=off: false
    int jump_cap_left_ = 0;
    float ops_last_x_ = std::numeric_limits<float>::quiet_NaN();  // no jump on the first frame
    float ops_last_z_ = std::numeric_limits<float>::quiet_NaN();
    static constexpr std::size_t NODE_OPS_MIN_FREE = 16;
    static constexpr std::size_t NODE_OPS_FREE_STREAM = 64;  // round 2: frees a frame once settled
    static constexpr std::uint64_t NODE_OPS_STREAM_USEC = 2500;
    bool node_ops_streaming_ = false;
    // A MultiMesh node to make: its parent, name, mesh, buffer, ranges,
    // shadow casting (0 off, 1 on, 2 shadows only) and box.
    struct NodeSpec {
        godot::Node3D* parent = nullptr;
        godot::String name;
        godot::Ref<godot::ArrayMesh> mesh;
        godot::PackedFloat32Array buffer;
        std::uint32_t n = 0;
        // The range as given, before the LOD scales (node_range makes the
        // node's from it when the node is made, and again when --vr-lean
        // switches: V3D-16 r13).
        float nb = 0.0f;
        float ne = 0.0f;
        bool imp_in = false;   // nb, ne is the model-to-impostor switch (--impostor-scale)
        bool imp_out = false;
        int mode = 0;          // 0 the range as it is, 1 widened for the dither, 2 the same for a tile
        float margin = 0.0f;
        bool fade = false;
        int cast = 0;
        bool small = false;    // V3D-16 r13: a small plant's LOD 0 tile (--small-plant-shadows)
        godot::AABB bbox;
    };
    // V3D-16 r13: what a live near node needs for its range to be set again
    // and (small) its shadow casting switched, without a rebuild.
    struct NodeLive {
        float nb = 0.0f, ne = 0.0f;
        bool imp_in = false, imp_out = false;
        int mode = 0;
        godot::AABB bbox;
        float begin = 0.0f, end = 0.0f;  // as set on the node
        std::uint32_t epoch = 0;
        bool small = false;
        bool casting = true;
    };
    std::unordered_map<godot::MultiMeshInstance3D*, NodeLive> node_live_;
    std::unordered_set<godot::MultiMeshInstance3D*> small_nodes_;
    [[nodiscard]] std::array<float, 2> node_range(float nb, float ne, bool imp_in, bool imp_out, int mode, const godot::AABB& bbox) const;
    void node_live_drop(godot::MultiMeshInstance3D* node);
    // --small-plant-shadows <m> (0 off) and its per-frame switch.
    int small_shadows_m_ = 0;
    bool small_dirty_ = false;
    std::uint64_t small_switches_ = 0;
    bool small_log_ = false;  // UNMAPPED_SMALL_SHADOWS_LOG=1 (an aid)
    void small_shadows_frame();
    void small_cast_set(godot::MultiMeshInstance3D* node, bool on);
    // --vr-lean and its toggle: the two sets, the re-range sweep (at most
    // RERANGE_PER_FRAME changed nodes a frame; the shaders' scales move after
    // it when a scale grows, before it otherwise).
    bool lean_ = false;
    bool lean_seen_ = false;
    bool lean_given_ = false;          // r17: --vr-lean [on|off] was given
    bool lean_auto_ = false;           // r17: on at start without the option (quality vr, headset or stereo proxy)
    bool lean_parked_ = false;         // r17: the default set put aside while the quality is flat (F3)
    bool small_shadows_given_ = false;
    terrain::LeanSet lean_on_set_;
    terrain::LeanSet lean_off_set_;
    std::uint32_t rerange_epoch_ = 0;
    bool rerange_pending_ = false;
    bool rerange_globals_ = false;
    std::uint64_t rerange_set_ = 0;
    static constexpr int RERANGE_PER_FRAME = 256;
    static constexpr int RERANGE_CELLS_PER_FRAME = 4;
    void rerange_frame();
    void cover_rerange();
    [[nodiscard]] std::array<float, 3> cover_node_ranges(int q) const;
    void apply_shadow_range();
    std::vector<int> vr_test_vrlean_frames_;  // UNMAPPED_VR_TEST_VRLEAN (test only): frames the right trigger is pulled
    // --vr-lean-at <frame>[,<frame>...] (a measuring aid): a toggle at the
    // first settled frame from each number on; the run is not settled before.
    std::vector<int> lean_at_;
    std::size_t lean_at_next_ = 0;
    int lean_frames_ = 0;
    void lean_at_frame();

  public:
    void lean_set(bool on);
    [[nodiscard]] bool lean_on() const noexcept { return lean_; }
    [[nodiscard]] int small_shadows_m() const noexcept { return small_shadows_m_; }
    // Small-plant tiles alive and casting now (checks).
    [[nodiscard]] std::array<int, 2> small_tiles_now() const;

  private:
    void enqueue_node(int owner, int q, NodeSpec spec, std::vector<godot::MultiMeshInstance3D*>* out);
    // vr: the tile nodes (LOD 0 and 1) of a filled cell, made only near it
    // (owner 2 of the node ops).
    struct CellTiles {
        std::vector<NodeSpec> specs;
        double need = 0.0;  // the largest range end of its tiles
        std::uint32_t epoch = 0;  // V3D-16 r13: the re-range epoch `need` was taken at
        bool present = false;
        std::vector<godot::MultiMeshInstance3D*> nodes;
    };
    float near_box_above_ = 0.0f;  // the near cells' box top above the ground (tile_box)
    static constexpr double TILES_AHEAD = 192.0;
    static constexpr double TILES_HYSTERESIS = 128.0;
    bool lazy_tiles_ = false;
    std::map<int, CellTiles> near_tiles_;
    void near_tiles_frame();
    [[nodiscard]] godot::AABB tile_box(double x0, double z0, double side, float y0, float y1) const;

  public:
    // Headset feedback 2 (K): the farthest an instance origin of a tile node
    // can be from its box's centre (T65 recomputes the node's range with it).
    [[nodiscard]] float tile_slack(const godot::AABB& box) const;

  private:
    std::deque<NodeOp> node_ops_;
    std::vector<godot::Node*> free_ops_;
    void node_ops_frame();
    void node_ops_cancel(int owner, int q);
    void node_ops_flush(int owner);
    // V3D-11 the VR viewer (terrain_preview_vr.cpp). --vr: OpenXR through
    // the root viewport with an XROrigin3D rig, or the flat window when
    // OpenXR cannot start (3.4).
public:
    [[nodiscard]] bool vr_option() const noexcept { return vr_.vr; }
    [[nodiscard]] bool vr_active() const noexcept { return vr_active_; }
    // The node the view is drawn from: the XR head while OpenXR runs, else
    // the preview's camera.
    [[nodiscard]] godot::Node3D* view_node() const;

private:
    // The arguments after `--` with the --vr options applied (6.1, 6.2);
    // prints their lines. Unchanged without --vr.
    godot::PackedStringArray vr_parse(const godot::PackedStringArray& args);
    void vr_start();                 // 3.3 steps 1 to 7, or the fallback
    void vr_fallback(const char* reason);
    void vr_build_rig();
    void vr_place_start();           // 5.3 step 7 (from place_start)
    void vr_process(float dt);       // a frame of movement
    void vr_quit();                  // Escape, session stopping: the summary, uninitialise, quit
    void start_failed();             // R: a start-up refusal or failure: quit with status 1
    void vr_print_summary();
    void vr_measure_open();          // 10: the frame measures
    void vr_measure_close();
    void vr_drawn();
    void vr_test_frame();            // --vr-test-frames: the check's lines and quit
    bool foot_report_ = false;       // --foot-report (test only): print foot_stats at the start and quit
    void vr_on_focussed();
    void vr_on_loss();      // session_loss_pending
    void vr_on_exiting();   // instance_exiting
    void vr_on_visible();
    void vr_on_stopping();
    terrain::VrOptions vr_;
    terrain::VrState vr_state_;
    terrain::VrStart vr_start_;
    bool vr_active_ = false;
    bool vr_focused_ = false;
    bool vr_was_focused_ = false;
    bool vr_summary_printed_ = false;
    bool vr_measuring_ = false;
    bool vr_settled_ = false;
    bool vr_quitting_ = false;
    std::uint64_t vr_last_draw_ = 0;
    int vr_test_seen_ = 0;
    terrain::VrFrameLog vr_log_;                          // the frames (shared with the watchdog)
    terrain::VrSummary vr_fields_;                          // the summary's fields but the frames, set at the start
    std::atomic<bool> vr_summary_done_{false};
    int vr_exit_code_ = 0;
    std::atomic<int> vr_map_n_{0};  // the summary's map for the watchdog's thread
    int vr_stall_after_ = 0;  // UNMAPPED_VR_TEST_STALL (T112, test only)
    int vr_stall_seen_ = 0;
    // V3D-11a 5.5: the interface, the rig and the watchdog (shared with PropRoom).
    VrSession vr_session_{"TerrainPreview"};
    int vr_process_seen_ = 0;                  // S: headless, the second process marks the first frame rendered
    // The tour (--tour <file>): right B steps through its places in VR, keys
    // B and Shift+B in the flat viewer (and in VR from the laptop).
    std::vector<terrain::TourPlace> tour_;
    godot::String tour_path_;
    int tour_pos_ = -1;                  // the place shown last, -1 before the first
    terrain::TourGate tour_gate_;
    int tour_key_pending_ = 0;           // VR: +1 or -1 from the keys, taken by the next frame
    std::vector<int> vr_test_tour_frames_;  // UNMAPPED_VR_TEST_TOUR (test only): frames B is held
    godot::Label3D* tour_panel_ = nullptr;
    // V3D-15 r10 (16.10): the position readout (--readout, the left thumbstick's click).
    bool readout_on_ = false;
    godot::Label3D* readout_label_ = nullptr;
    std::uint64_t readout_next_us_ = 0;
    bool readout_click_was_ = false;
    std::vector<int> vr_test_readout_frames_;  // UNMAPPED_VR_TEST_READOUT (test only): frames the click is held
    void vr_readout_frame(bool click_held);
    [[nodiscard]] std::string readout_line(double x, double eye_y, double z, double heading_deg) const;
    std::uint64_t tour_panel_until_us_ = 0;
    void tour_load();                    // at the options: read and parse the file (refusals)
    void tour_check_cells();             // at the world's opening: every place on the map
    bool tour_step_flat(int direction);  // keys B / Shift+B without VR
    // r3 --walk-script: the steps, the current one and its frames left.
    std::vector<terrain::WalkScriptStep> walk_script_;
    std::size_t walk_script_at_ = 0;
    int walk_script_left_ = -1;
    bool walk_script_on_ = false;
    std::array<double, 2> walk_script_target_{};  // aim and press: the target's point
    std::array<double, 2> walk_script_last_{};
    int walk_script_still_ = 0;
    void walk_script_load();
    bool walk_script_frame(terrain::WalkInput& in);  // false: the script is not running
    void vr_tour_step(terrain::TourStep step, const terrain::VrPose& head);
    void vr_tour_panel(const std::string& text);
    void vr_mark_first_rendered();
    // Headset feedback 4 (Q): the screenshot button (left Y). A press puts a
    // 1280-wide SubViewport camera at the head and renders it once; the next
    // frame asks for its pixels without a stall (texture_get_data_async);
    // when they arrive the PNG is written on a worker thread and the frame
    // loop prints the line and pulses the controller.
    void vr_shot_button(bool held);
    void vr_shot_frame();
    void vr_shot_data(const godot::PackedByteArray& data);  // the async readback's callback
    void vr_shot_finish(const std::string& error, godot::Ref<godot::Image> image);
    void vr_shot_drain(bool wait);
    terrain::VrShotGate vr_shot_gate_;
    std::atomic<int> vr_shots_{0};      // saved
    int vr_shot_seq_ = 0;               // asked for (the file's nn)
    std::vector<int> vr_test_time_frames_;  // UNMAPPED_VR_TEST_TIME (test only): frames the left X is held
    std::vector<int> vr_test_shot_frames_;  // UNMAPPED_VR_TEST_SHOT (test only): frames the button is held
    godot::SubViewport* vr_shot_vp_ = nullptr;
    godot::Camera3D* vr_shot_cam_ = nullptr;
    int vr_shot_stage_ = 0;             // 0 idle, 1 rendering, 2 reading back
    int vr_shot_wait_ = 0;              // frames in the current stage
    std::string vr_shot_path_;          // the pending shot's file
    std::string vr_shot_text_;          // and its line
    std::uint64_t vr_shot_t0_ = 0;
    std::uint64_t vr_shot_main_us_ = 0; // main-thread time spent on the pending shot
    std::mutex vr_shot_m_;
    bool vr_shot_arrived_ = false;      // under vr_shot_m_
    godot::PackedByteArray vr_shot_bytes_;  // under vr_shot_m_
    std::vector<std::thread> vr_shot_workers_;
    std::size_t vr_shot_drained_ = 0;   // results collected from vr_shot_workers_
    std::vector<std::pair<std::string, std::string>> vr_shot_done_;  // under vr_shot_m_: (line, error)

    // The frame trace and its replay (terrain_preview_trace.cpp,
    // frame_trace.hpp). --trace <file>: one record per drawn frame (headless:
    // per process frame), buffered and written by a worker thread; at the
    // end its summary after the UNMAPPED-VR line. --replay <trace>: the
    // camera along the recorded poses, then what was drawn near the bad
    // moments.
    std::string trace_path_;
    std::unique_ptr<terrain::TraceWriter> trace_;
    std::uint64_t trace_t0_ = 0;
    std::uint64_t trace_last_process_ = 0;
    std::uint32_t trace_frame_ = 0;
    bool trace_finished_ = false;
    std::uint64_t trace_cost_ns_ = 0;      // the recording's own time in the frame path, summed
    std::uint64_t trace_cost_max_ns_ = 0;  // and its largest frame
    void trace_open();
    void trace_frame(const terrain::VrFrame& f, bool drawn);
    void trace_finish();
    // V3D-14 r17 (10.5): the state lines (at the start, each tour arrival,
    // time or weather step) and the sample 90 frames after each.
    std::vector<terrain::TraceState> trace_states_;
    std::uint16_t trace_state_ = 0;
    terrain::TraceSampleSum trace_sample_;
    std::string trace_sample_why_;
    bool trace_sampling_ = false;
    std::uint32_t trace_sample_state_ = 0;
    void trace_state_event(const std::string& why);
    // UNMAPPED_VR_TEST_LOOK=<amplitude deg>,<deg per s> (test only, the
    // stereo proxy has no tracked head): the view swings left and right
    // about the origin's yaw as a turning head would.
    double vr_test_look_amp_ = 0.0;
    double vr_test_head_yaw_ = 0.0;  // V3D-16 r12, test only: UNMAPPED_VR_TEST_HEAD_YAW
    double vr_test_look_rate_ = 0.0;
    double vr_test_look_t_ = 0.0;
    std::string replay_path_;
    double replay_speed_ = 1.0;  // 0: one record a frame
    std::optional<std::array<double, 2>> replay_window_;
    std::string replay_log_path_;
    enum class ReplayPhase { off, settle, warm, run, done };
    ReplayPhase replay_phase_ = ReplayPhase::off;
    terrain::TraceFile replay_file_;
    terrain::ReplayRun replay_run_;
    std::vector<terrain::TraceRecord> replay_recs_;  // the window's records
    std::vector<double> replay_census_at_;           // trace times to take a census at, ascending
    std::size_t replay_census_next_ = 0;
    std::size_t replay_index_ = 0;  // speed 0: the next record; else the pose search's hint
    std::uint64_t replay_start_us_ = 0;
    std::uint64_t replay_last_us_ = 0;
    int replay_count_ = 0;
    double replay_t_ = 0.0;  // the trace time of the pose applied this frame
    int replay_pending_census_ = -1;
    bool replay_drawn_pending_ = false;  // a run frame's pose applied, its draw not yet sampled
    std::uint64_t replay_pipelines_last_ = 0;
    void replay_start();
    void replay_process();
    void replay_apply(const terrain::TraceRecord& r);
    void replay_sample(std::uint64_t interval_us);
    [[nodiscard]] terrain::ReplayCensus replay_census() const;
    void replay_finish();

    // --- V3D-16 part 0: measurement and attribution (terrain_preview_cost.cpp) -----------------
    // --hide <classes>: the classes hidden after they are built (layer mask
    // 0, or casting off for casters-*), so streaming and node work stay as
    // they are. cost_hidden_ is what is hidden now (--hide's, plus the class
    // --attribute hides in its step).
    terrain::CostMask hide_opt_ = 0;
    terrain::CostMask cost_hidden_ = 0;
    bool hide_given_ = false;
    std::unordered_map<std::uint64_t, std::uint32_t> cost_masks_;  // instance id -> layer mask before hiding
    std::unordered_map<std::uint64_t, int> cost_casts_;            // instance id -> cast setting before
    std::optional<std::int64_t> cost_terrain_layers_, cost_terrain_cast_, cost_instancer_mode_;
    struct CostSky {
        bool saved = false;
        int background = 0, ambient = 0, reflection = 0;
    } cost_sky_;
    int cost_sweep_frames_ = 0;
    [[nodiscard]] bool cost_hides(terrain::CostClass c) const noexcept { return terrain::cost_has(cost_hidden_, c); }
    void cost_set_hidden(terrain::CostMask mask);       // apply a new hidden set (a full sweep)
    void cost_hide_node(godot::GeometryInstance3D* node, terrain::CostRoot root);  // a node just made
    void cost_sweep(godot::Node* root, terrain::CostRoot kind, bool recurse);
    void cost_apply_node(godot::GeometryInstance3D* node, const terrain::CostNodeClass& k, bool name_hidden = false);
    // r12: --attribute-names. cost_name_hidden_ is the name class whose nodes are hidden now (-1: none).
    std::vector<terrain::NameClass> attrib_names_;
    int cost_name_hidden_ = -1;
    [[nodiscard]] bool cost_name_hides(terrain::CostRoot root, const godot::StringName& name) const;
    void attrib_kinds_census() const;
    void cost_frame();  // end of near_frame: newly placed rocks while a hide is on
    // One class's census: nodes drawn (in the tree, visible and on a layer),
    // instances in them, and nodes casting; for the classes without nodes
    // (shadows, sky, sway, ...) 1 when the class is on.
    struct CostCensus {
        std::uint64_t nodes = 0, instances = 0, casting = 0;
        friend bool operator==(const CostCensus&, const CostCensus&) = default;
    };
    [[nodiscard]] CostCensus cost_census(terrain::CostClass c) const;
    [[nodiscard]] std::string cost_census_text(const CostCensus& c) const;
    // --attribute <label> (5.3): settle at the start pose, then the plan.
    godot::String attrib_label_;
    std::vector<terrain::CostClass> attrib_classes_;
    std::vector<terrain::AttribStep> attrib_plan_;
    std::vector<terrain::AttribClassResult> attrib_results_;
    std::vector<terrain::AttribFrame> attrib_frames_;
    std::array<CostCensus, terrain::COST_CLASS_COUNT> attrib_census_base_{};
    std::size_t attrib_step_ = 0;
    int attrib_count_ = 0;
    int attrib_phase_ = 0;  // 0 none, 1 settle, 2 run, 3 done
    std::uint64_t attrib_t0_ = 0;
    std::uint64_t attrib_nodes_made_ = 0, attrib_nodes_freed_ = 0;
    terrain::CostMask attrib_only_ = 0;  // r5: --attribute-only
    bool attrib_only_given_ = false;
    terrain::PassTally attrib_passes_;   // r5: every pass Godot names, base frames
    // r6 (part 1b): --cost-ground and --attribute-ground, the ground's shading taken apart.
    terrain::GroundMask cost_ground_ = 0;               // --cost-ground: parts off for the whole run
    std::vector<terrain::GroundPart> attrib_ground_;    // --attribute-ground: parts measured one at a time
    bool attrib_ground_given_ = false;
    // r7 (part 2a): --ground-blend-far (0 off; 80 m by default since r11) and --attribute-ground-far.
    float ground_blend_far_ = terrain::GROUND_BLEND_FAR_DEFAULT_M;  // r11: on at 80 m by default
    terrain::GroundFarPick ground_far_pick_ = terrain::GroundFarPick::dither;  // --ground-blend-far-pick (dither by default)
    float ground_far_applied_ = 0.0f;                    // the far blend in the code now set
    std::vector<float> attrib_ground_far_;              // distances measured as classes ground:far<D>
    // r8 (part 2b): --ground-equal-cells (off by default; on: the four-cell result read once where the cells are equal).
    terrain::GroundEqualMode ground_equal_ = terrain::GROUND_EQUAL_CELLS_DEFAULT;
    terrain::GroundEqualMode ground_equal_applied_ = terrain::GROUND_EQUAL_CELLS_DEFAULT;  // the mode in the code now set
    bool attrib_ground_equal_ = false;                  // --attribute-ground-equal: the shortcut flipped as a class
    // The shortcut on code (unchanged when off or an anchor is missing).
    [[nodiscard]] std::string ground_equal_apply(std::string code, terrain::GroundEqualMode mode) const;
    godot::Ref<godot::Shader> ground_shader_;           // the ground's override (install_rock_shader)
    std::string ground_code_;                           // its code before any part is turned off
    terrain::GroundMask ground_applied_ = 0;            // the parts off in the code now set
    std::int64_t ground_mesh_size_ = 0;                 // Terrain3D's mesh_size before `mesh`
    void cost_ground_apply(terrain::GroundMask m, float far_m = -1.0f, bool equal_flip = false);  // far_m < 0: --ground-blend-far's; equal_flip: the shortcut against the run's
    void attrib_start();
    void attrib_process();
    void attrib_drawn();
    void attrib_sample();
    void attrib_finish();
    // The renderer's pass stamps of the last frame, summed by kind (us).
    void gpu_pass_sums(std::uint64_t& opaque, std::uint64_t& transparent, std::uint64_t& shadow,
                       std::vector<std::pair<std::string, std::uint64_t>>* stamps = nullptr) const;
    // 5.4: the main thread's spans of the frame in progress (on with a trace,
    // a tour run or --attribute only).
    terrain::MainSpans spans_;
    bool spans_on_ = false;
    std::uint64_t span_trace_us_ = 0;  // the last record's own time, added to the next frame's spans
    struct CostSpan {
        TerrainPreview* self;
        terrain::Span span;
        CostSpan(TerrainPreview* s, terrain::Span sp);
        ~CostSpan();
        CostSpan(const CostSpan&) = delete;
        CostSpan& operator=(const CostSpan&) = delete;
    };
    std::uint64_t cost_pipelines_last_ = 0;
    std::uint64_t cost_cells_main_last_ = 0;
    // --tour-run <file> (5.5).
    bool tour_run_ = false;
    terrain::TourRunPlan tour_plan_;
    std::vector<std::array<std::string, 2>> tour_pitch_opts_;
    std::vector<std::array<std::string, 4>> tour_fly_opts_;
    std::vector<std::array<std::string, 2>> tour_step_opts_;
    int tour_run_place_ = -1;
    terrain::TourPhase tour_run_phase_ = terrain::TourPhase::done;
    int tour_run_k_ = 0;          // frame within the phase
    int tour_run_since_jump_ = 0;  // frames since the jump to the place
    bool tour_run_counted_ = false;
    std::uint8_t tour_run_flags_ = 0;
    // r7: the tour waits while no frame is drawn (a window that cannot draw:
    // Godot then runs its loop every 6.9 ms without drawing, and a place's
    // dwell would pass unseen, as at stop 9 of the desktop run of 2026-12-20).
    std::uint64_t vr_draws_ = 0;                          // frames drawn (vr_drawn)
    std::uint64_t tour_run_draws_seen_ = UINT64_MAX;      // vr_draws_ at the last tour step (MAX: none yet)
    int tour_run_held_ = 0;                               // process frames held without a draw
    std::uint64_t tour_run_held_us_ = 0;                  // when the hold began
    bool tour_run_finished_ = false;
    bool tour_run_vsync_ = true;
    void tour_run_options_done();
    void tour_run_start();
    void tour_run_process();
    void tour_run_jump(int place);
    void tour_run_finish();
    void tour_run_finish_lines(const terrain::TraceFile& file);
    // --debug-draw overdraw with --screenshot (5.3): the overdraw picture and
    // the share of pixels drawn four times or more (an estimate from the
    // overdraw shader's additive colour).
    bool debug_overdraw_ = false;
    void overdraw_report(const godot::Ref<godot::Image>& image) const;

    // Bench additions (12).
    void bench_phases(float dt);
    void start_forest_flight(int index);
    void print_tiers_line();
    void finish_forest_flight();
    godot::Camera3D* camera_ = nullptr;
    godot::MeshInstance3D* sea_ = nullptr;
    godot::Label* hud_ = nullptr;
    godot::Label* status_ = nullptr;
    godot::Button* open_button_ = nullptr;
    godot::FileDialog* open_dialog_ = nullptr;
    godot::Node3D* terrain_ = nullptr;
    godot::DirectionalLight3D* sun_ = nullptr;

    godot::Ref<WorldFile> world_;
    TerrainScene scene_;
    godot::Ref<godot::Image> height_image_;
    godot::Ref<godot::Image> control_image_;
    godot::Ref<godot::Image> colour_image_;
    godot::Ref<godot::Image> colour_corrupted_;  // V3D-09: the colour map as imported with corruption
    // Built once per process (they do not depend on the world).
    std::vector<godot::Ref<godot::ImageTexture>> albedo_textures_;
    std::vector<godot::Ref<godot::ImageTexture>> normal_textures_;
    std::vector<double> mean_grey_;
    std::array<godot::Ref<godot::PackedScene>, terrain::VEGETATION_KINDS> mesh_scenes_;
    std::array<std::array<godot::Ref<godot::ArrayMesh>, 2>, terrain::VEGETATION_KINDS> veg_meshes_;
    std::vector<godot::String> status_lines_;
    TerrainTimings timings_;

    terrain::FlyState fly_;
    terrain::FlyState start_;
    // --- V3D-15 -------------------------------------------------------------------------------
    terrain::WalkState walk_;
    terrain::WalkOptions walk_opts_;
    bool walk_active_ = false;         // the interactive flat run's walk and fly
    bool start_walks_ = false;         // the start's mode (Alt+R returns to it)
    std::optional<int> opt_fly_index_; // --speed in FLY_SPEEDS
    bool hud_details_ = false;         // F3
    bool text_hidden_ = false;         // F1 or H
    godot::String flash_text_;         // a timed status line
    std::uint64_t flash_until_us_ = 0;
    struct WalkCell {
        std::vector<terrain::Shape> shapes;
        std::uint64_t used = 0;
    };
    std::map<int, WalkCell> walk_cells_;  // key cy n + cx
    struct WalkBuild {
        bool busy = false;
        std::int64_t task = -1;
        int cell = -1;
        int cx = 0, cy = 0;
        bool trees = true;
        bool markers = true;  // r3: the marker models are solids (markers_on_)
        std::uint64_t generation = 0;
        std::vector<terrain::Shape> out;
        std::uint64_t usec = 0;
    };
    std::array<WalkBuild, 2> walk_builds_;
    // r3: the rock points of each boulder draw set and crag prototype (and
    // their triangles for the checks), made when the world opens.
    std::array<std::array<std::vector<std::array<float, 3>>, 3>, terrain::BOULDER_SETS> walk_rock_points_;  // by rock_point_level
    std::array<std::vector<std::array<float, 3>>, terrain::BOULDER_SETS> walk_rock_tris_;
    std::vector<std::vector<std::array<float, 3>>> walk_crag_points_;
    std::vector<std::vector<std::array<float, 3>>> walk_crag_tris_;
    bool walk_keep_tris_ = false;  // --walk-check
    // r5 (16.1, 16.2): low wood as solids, and the least thickness of blocking
    // wood (the checks set the r4 rules for their "before" figures).
    bool walk_low_wood_ = true;
    double walk_min_thick_ = terrain::THICK_WOOD_M;
    // V3D-15 r5 (16.3): collision in VR (vr_walk.hpp): on in a --vr run
    // without --no-collide; the walk's cells built round the head.
    bool vr_collide_ = false;
    terrain::VrWalk vr_walk_;
    struct VrTestStick {
        int from = 0, to = 0;
        double x = 0.0, y = 0.0;
    };
    std::vector<VrTestStick> vr_test_stick_;  // UNMAPPED_VR_TEST_STICK (test only)
    std::vector<VrTestStick> vr_test_right_;  // r6: UNMAPPED_VR_TEST_RIGHT, the right stick (test only)
    std::vector<VrTestStick> vr_test_lean_;   // r6: UNMAPPED_VR_TEST_LEAN, the head's room offset x, z ramped in (test only)
    int vr_place_pending_ = 0;  // V3D-15 r11: a tour's placement waits for its cells (frames waited + 1; 0 none)
    static constexpr int VR_PLACE_WAIT_FRAMES = 45;
    std::vector<VrTestStick> vr_test_a_;      // V3D-15 r11: UNMAPPED_VR_TEST_A=<from>,<to>,1,0 (test only: right A held, fly mode)
    std::vector<VrTestStick> vr_test_grip_;   // V3D-15 r11: UNMAPPED_VR_TEST_GRIP=<from>,<to>,<grip>,0 (test only: run)
    // r9 (16.8), test only: the drawn rock triangles round the first test
    // frame's head, and the feet's depth under a drawn rock surface.
    std::vector<WalkTri> vr_test_rock_tris_;
    bool vr_test_rock_tris_made_ = false;
    std::uint64_t vr_test_feet_under_ = 0;
    double vr_test_feet_under_max_ = 0.0;
    int vr_test_air_after_ = 0;  // r7 (16.6), test only: frames after a landing still traced
    std::uint64_t vr_col_pushed_ = 0, vr_col_jumps_ = 0, vr_col_landed_ = 0;  // r6
    double vr_col_push_max_ = 0.0, vr_col_rise_max_ = 0.0;                    // r6
    bool vr_test_inside_ = false;             // with it: each frame, is the head inside a solid
    std::uint64_t vr_col_frames_ = 0, vr_col_usec_ = 0, vr_col_max_usec_ = 0, vr_col_blocked_ = 0, vr_col_inside_ = 0, vr_col_holds_ = 0;
    std::uint64_t vr_col_head_inside_ = 0, vr_col_main_moving_ = 0;
    double vr_col_moved_ = 0.0, vr_col_lift_max_ = 0.0;
    std::array<bool, 3> walk_built_with_{true, true, true};  // trees, markers, boulders the cells were built with
    [[nodiscard]] terrain::CollideWorld vr_collide_world();
    void vr_collide_place(bool fresh);  // fresh: the state has no lift yet
    void vr_collide_summary();
    std::optional<std::array<double, 2>> walk_probe_;  // --walk-probe
    bool walk_sync_ = false;       // checks: a missing cell is built on the main thread
    std::uint64_t walk_holds_ = 0; // frames held for a cell not yet built
    godot::Label* tour_label_ = nullptr;
    std::uint64_t tour_label_since_us_ = 0;
    void walk_rock_points_open();
    void flat_tour_text(const std::string& text);
    void flat_tour_text_frame();
    std::uint64_t walk_generation_ = 0;
    std::uint64_t walk_use_ = 0;
    // 8.1's exit figures.
    std::uint64_t walk_cells_built_ = 0, walk_cells_main_ = 0, walk_cells_late_ = 0;
    std::vector<std::uint64_t> walk_build_usec_;
    std::uint64_t walk_query_count_ = 0, walk_query_usec_ = 0, walk_query_max_usec_ = 0;
    // r3 (engineer's aid): the eye's least height over the drawn water while
    // walking (drawn_water_surface_at), and where; printed by walk_print_summary.
    double walk_water_clear_min_ = 1.0e30;
    double walk_water_clear_x_ = 0.0, walk_water_clear_z_ = 0.0;
    std::uint64_t walk_late_usec_ = 0;  // this frame's late builds (excluded from the query time)
    std::uint64_t walk_place_build_usec_ = 0;
    double flat_shot_last_s_ = -1.0e9;
    bool flat_shot_pending_ = false;
    std::string flat_shot_path_;
    std::string flat_shot_text_;
    void walk_options_done(const godot::PackedStringArray& args);
    void walk_start();
    void walk_process(double delta);
    void walk_apply();   // fly_ (the camera) from walk_
    void walk_key(const godot::InputEventKey& key);
    void walk_view_key(char letter);
    void walk_mode_line();
    void walk_flash(const godot::String& text, double seconds);
    void walk_cells_frame(double X, double Z, double feet, bool flying);  // r5: also VR's head
    void walk_cells_clear();
    void walk_close();
    void walk_build_task(int index);
    const std::vector<terrain::Shape>* walk_cell(int cx, int cy, bool late);
    void walk_build_around(double X, double Z);
    terrain::FreeResult walk_place_here(double x, double z);
    void walk_print_summary();
    void flat_shot();
    void flat_shot_capture();
    void view_key(char letter);  // the view keys' actions (bare in VR and scripted runs, Alt in the flat walk)
    float pending_yaw_ = 0.0f;
    float pending_pitch_ = 0.0f;
    terrain::MouseState mouse_;  // Paul, 2026-11-29: mouse look by default
    bool focused_ = false;
    std::string pick_line_;      // the last pick, shown in the HUD until the next
    void set_mouse(terrain::MouseState state);
    bool boost_ = false;

    // Options.
    godot::String world_path_;
    std::optional<std::pair<int, int>> opt_at_;
    std::optional<float> opt_alt_;
    std::optional<float> opt_heading_;
    std::optional<float> opt_pitch_;
    std::optional<int> opt_speed_index_;
    godot::String screenshot_path_;
    int shot_count_ = 0;  // --shot-sequence
    int sway_count_ = 0;  // --sway
    int sway_index_ = 0;
    terrain::FlyState sway_base_{};
    std::vector<terrain::TraceRecord> sway_trace_;  // UNMAPPED_SWAY_TRACE (engineer's aid, V3D-14 6.13)
    void sway_trace_pose(std::size_t k);
    std::optional<std::array<float, 2>> opt_at_m_;  // --at-m X Z (metres)
    int shot_index_ = 0;
    bool shot_times_read_ = false;          // UNMAPPED_SHOT_TIMES (engineer's aid)
    godot::PackedStringArray shot_times_;
    godot::String shot_base_;
    float shot_step_ = 0.0f;
    bool bench_ = false;
    godot::String check_dir_;
    godot::String expect_terrain3d_;
    bool no_terrain3d_ = false;
    bool flat_colours_ = false;
    bool no_trees_ = false;
    std::uint64_t instance_cap_ = terrain::DEFAULT_INSTANCE_CAP;
    std::optional<float> opt_above_;
    // --relief (V3D-11 feedback; P1-07): k = 0.4 x the option, so the default
    // --relief 1 draws the true surface (terrain_data.hpp).
    terrain::Relief relief_ = terrain::true_relief();
    bool instance_cap_given_ = false;
    bool veg_whole_map_ = false;
    bool veg_radius_given_ = false;
    double veg_radius_ = terrain::NEAR_RADIUS_DEFAULT;
    int veg_threads_ = 4;
    bool tier_colours_ = false;
    bool at_forest_ = false;
    bool at_peak_ = false;
    terrain::Look look_;
    // V3D-07.
    bool textures_real_ = true;
    int texture_size_ = terrain::DEFAULT_TEXTURE_SIZE;
    terrain::TextureCompress texture_compress_ = terrain::DEFAULT_TEXTURE_COMPRESS;
    godot::String texture_root_;
    terrain::Look7 look7_;
    RealTextureSet real_;
    int real_builds_ = 0;
    // V3D-08.
    bool models_opt_real_ = true;
    bool ground_cover_opt_ = true;
    bool veg_shadows_ = true;
    bool fog_on_ = true;
    bool sea_dimmed_ = false;  // V3D-14: the far sea's colour was dimmed for the light
    void apply_fog();
    // V3D-14 part 1.
    terrain::LookV3d13 look13_;
    unsigned look15_ = 0;  // V3D-16 r5: --look-v3d15 (terrain::LOOK15_*)
    int time_minutes_ = terrain::TIME_DEFAULT_MINUTES;
    bool stars_opt_ = true;
    bool clouds_opt_ = true;
    bool bog_plants_ = true;  // V3D-14 6.12: --bog-plants on|off
    terrain::ShadowFilter shadow_filter_opt_ = terrain::ShadowFilter::automatic;  // V3D-14 r5
    int shadow_filter_set_ = -1;  // V3D-14 r7: the quality last given to the server (-1 none; 1 hard, 0 soft)
    godot::DirectionalLight3D* moon_ = nullptr;
    godot::Ref<godot::ShaderMaterial> sky_mat_;          // the atmosphere's sky shader (5.4)
    godot::Ref<godot::Material> procedural_sky_;          // the scene's ProceduralSkyMaterial (V3D-13)
    godot::Color sky_ground_;
    godot::Color far_sea_;  // V3D-14 r4: the sea as lit, for the sky shader's horizon
    bool sky_ground_pushed_ = false;  // V3D-14 part 2: sky parameters set only on change
    bool far_sea_pushed_ = false;
    godot::Color far_sea_last_;
    float far_blend_last_ = 0.0f;
    std::vector<std::uint64_t> atmo_means_;               // the bench's atmosphere line
    std::vector<std::uint64_t> atmo_maxes_;
    terrain::LookV3d13 atmo_bench_saved_;
    std::array<bool, 3> atmo_bench_keys_{true, true, true};  // moods, wind, mist keys (r11)
    std::optional<int> atmo_bench_strength_;
    terrain::Weather atmo_bench_weather_ = terrain::Weather::clear;  // r17
    void atmosphere_ready();
    void apply_atmosphere();  // the sky material and its uniforms; the lights are apply_light's
    void set_sky_ground(const godot::Color& c);
    void set_sky_far_sea(const godot::Color& sea);
    void print_atmosphere_status();
    // V3D-14 part 2.
    unsigned moods_off_opt_ = 0;  // --moods
    bool moods_key_on_ = true;    // key I
    int mood_radius_ = terrain::MOOD_RADIUS_DEFAULT;
    terrain::FogMode fog_mode_ = terrain::FogMode::depth;
    terrain::FairyFacts fairy_;
    terrain::MoodField mood_field_;
    terrain::MoodKernelCache mood_cache_;
    terrain::MoodValues mood_w_{};
    terrain::MoodValues mood_applied_{};
    std::array<int, terrain::MOOD_COUNT> mood_quarters_{};
    float mood_ground_ = 0.0f;      // the drawn ground under the head
    float mood_fog_height_ = 0.0f;  // 6.6: fog_height as set
    double sky_cloud_cover_ = -1.0; // the cover the sky material holds
    std::vector<terrain::FogBox> fog_boxes_;
    std::vector<godot::Node3D*> fog_volumes_;
    int fog_cell_x_ = -1;
    int fog_cell_y_ = -1;
    void moods_open();
    void mood_probe();
    void mood_frame();
    void apply_mood_light();
    void place_fog_volumes(int cx, int cy);
    // V3D-14 r7 (6.11): the low-lying fog and sky haze pass, the low ground
    // round the head, the murky water under corruption.
    [[nodiscard]] double low_ground_at(float x, float z);
    void water_set_corruption();
    godot::MeshInstance3D* low_fog_ = nullptr;
    godot::Ref<godot::ShaderMaterial> low_fog_mat_;
    // V3D-16 r10 (part 4): the pass's text without the march, drawn instead of low_fog_ while no mist is in reach.
    godot::MeshInstance3D* low_fog_lite_ = nullptr;
    godot::Ref<godot::ShaderMaterial> low_fog_lite_mat_;
    struct LowGroundCell {
        int x = 0, y = 0;
        double level = 0.0;
    };
    std::vector<LowGroundCell> low_ground_cache_;  // at most 16, oldest first
    godot::Ref<godot::ImageTexture> murk_tex_;
    int murk_on_set_ = -1;
    bool sun_tinted_ = false;
    int shadow_filter_sets_ = 0;
    // V3D-14 6.13: the casting light's roll (shadow_fit.hpp).
    bool shadow_roll_on_ = true;  // --shadow-roll
    bool rock_detail_on_ = true;  // --rock-detail (V3D-14 6.13)
    int shadow_split1_pm_ = 100;  // V3D-14 6.13: the quality's first split
    int shadow_atlas_set_ = 0;    // the directional atlas set, 0 Godot's own
    bool shadow_roll_valid_ = false;
    double shadow_roll_ = 0.0;
    int shadow_rolls_ = 0;
public:
    void shadow_roll_frame();
    [[nodiscard]] bool shadow_roll_on() const noexcept { return shadow_roll_on_; }
    [[nodiscard]] int shadow_rolls() const noexcept { return shadow_rolls_; }
    [[nodiscard]] bool low_fog_visible() const;
    [[nodiscard]] double low_fog_top() const noexcept { return low_fog_top_; }
    [[nodiscard]] bool water_murk_on() const noexcept { return murk_on_set_ == 1; }
    [[nodiscard]] const godot::Ref<godot::ShaderMaterial>& low_fog_material() const noexcept { return low_fog_mat_; }
    [[nodiscard]] int shadow_filter_sets() const noexcept { return shadow_filter_sets_; }
    void low_fog_update(const godot::Vector3& head, bool jump = false);
    // V3D-16 r9 (part 3): --sky-haze; the sky shader draws the haze (sky mode, and the atmosphere's sky in use).
    [[nodiscard]] bool sky_haze_in_sky() const noexcept { return sky_haze_applied_ == terrain::SkyHazeMode::sky && sky_haze_patched_ && !look13_.sky; }
    // Sets both shaders for a mode (the option's, or --attribute-sky-haze's flip); a change compiles in the background.
    void sky_haze_apply(terrain::SkyHazeMode mode);
    [[nodiscard]] std::string low_fog_code() const;  // the pass's shader text before --sky-haze
    // The text with --sky-haze's patch in sky mode (patched: it applied).
    [[nodiscard]] std::string low_fog_pass_code(std::string code, bool& patched) const;
    [[nodiscard]] bool low_fog_lite_allowed() const;  // V3D-16 r10: the lite material is made
    [[nodiscard]] terrain::SkyHazeMode sky_haze_mode() const noexcept { return sky_haze_mode_; }
    // V3D-16 r10 (part 4): the lite material drawn now, and the switches between the two so far.
    [[nodiscard]] bool low_fog_lite_visible() const { return low_fog_lite_ != nullptr && low_fog_lite_->is_visible(); }
    [[nodiscard]] int low_fog_switches() const noexcept { return low_fog_switches_; }
    // Sets the lite option (the run's, or --attribute-low-fog-lite's flip); the next update draws by it.
    void low_fog_lite_apply(terrain::LowFogLite opt) noexcept { low_fog_lite_applied_ = opt; }
    [[nodiscard]] double sky_haze_fade() const noexcept { return sky_haze_fade_; }
    // V3D-14 6.14 (r9): fairy motes (terrain_preview_motes.cpp). The check
    // calls motes_update with its own head positions.
    void motes_update(const godot::Vector3& head, bool force);
    void set_fairy_motes(bool on);
    [[nodiscard]] bool fairy_motes_on() const noexcept { return fairy_motes_on_; }
    [[nodiscard]] bool motes_visible() const;
    [[nodiscard]] int mote_count(terrain::MoteKind k) const noexcept { return mote_counts_[static_cast<std::size_t>(k)]; }
    [[nodiscard]] const godot::Ref<godot::ShaderMaterial>& motes_material() const noexcept { return motes_mat_; }
    // V3D-14 part 3 (r11, 7): wind and the swirling low mist
    // (terrain_preview_wind.cpp). The check reads them.
    [[nodiscard]] bool wind_built() const noexcept { return !look13_.wind && wind_opt_; }  // shaders hold the sway block
    [[nodiscard]] bool mist_built() const noexcept { return !look13_.mist && mist_opt_; }  // the low-fog pass holds the march
    [[nodiscard]] bool wind_on() const noexcept { return wind_built() && wind_key_on_; }
    [[nodiscard]] bool mist_on() const noexcept { return mist_built() && mist_key_on_; }
    [[nodiscard]] int wind_strength_pm() const noexcept { return wind_strength_now_; }
    [[nodiscard]] const terrain::WindDirection& wind_dir() const noexcept { return wind_dir_; }
    [[nodiscard]] int wind_radius() const noexcept { return wind_radius_; }
    [[nodiscard]] bool wind_shadows() const noexcept { return wind_shadows_; }
    [[nodiscard]] const terrain::MistWindow& mist_window() const noexcept { return mist_window_; }
    [[nodiscard]] int mist_builds() const noexcept { return mist_builds_; }
    [[nodiscard]] terrain::MistWeight mist_head_value() const noexcept { return mist_head_; }
    [[nodiscard]] int mist_near_value() const noexcept { return mist_near_; }
    [[nodiscard]] terrain::MistTime mist_time_now() const;
    [[nodiscard]] std::string wind_mist_status() const;
    // The head's wind and mist: the strength from the moods, the globals,
    // the mist window (rebuilt on a worker when the head moves 32 cells),
    // the head's value and the pass's uniforms. `wait` builds a due window
    // at once (checks).
    void wind_update(const godot::Vector3& head, bool wait = false);
    [[nodiscard]] const std::array<float, 5>& wind_globals() const noexcept { return wind_globals_; }
    [[nodiscard]] godot::Vector3 view_position() const;
    void toggle_wind();
    void toggle_mist();
private:
    bool wind_opt_ = true;                     // --wind
    bool wind_key_on_ = true;                  // Alt+Z
    bool wind_shadows_ = true;                 // --wind-shadows
    std::optional<int> wind_strength_opt_;     // --wind-strength (nullopt: auto)
    int wind_radius_ = terrain::WIND_RADIUS_DEFAULT;  // --wind-radius
    bool mist_opt_ = true;                     // --mist
    bool mist_key_on_ = true;                  // Alt+N
    int wind_base_pm_ = terrain::WIND_BASE_PM; // part 4 sets it (8.2)
    int mist_weather_pm_ = 1000;               // part 4 sets it (8.2)
    terrain::WindDirection wind_dir_;
    int wind_strength_now_ = terrain::WIND_BASE_PM;
    std::array<float, 5> wind_globals_{-1.0f, -1.0f, -1.0f, -1.0f, -1.0f};  // strength, radius, shadows, dir x, dir z as set
    terrain::MistWindow mist_window_;
    double mist_base_y_ = 0.0;
    bool mist_dirty_ = true;
    int mist_builds_ = 0;
    struct MistBuild {
        bool busy = false;
        int64_t task = 0;
        int cx = 0, cy = 0;
        unsigned off = 0;
        terrain::MistWindow result;
        godot::Ref<godot::Image> image;
        double base_y = 0.0;
    } mist_build_;
    godot::Ref<godot::ImageTexture> mist_tex_;
    godot::Ref<godot::ImageTexture> mist_noise_tex_;
    terrain::MistWeight mist_head_{};
    int mist_near_ = 0;
    double mist_ceiling_ = -1.0e5;
    int mist_quarter_ = -1;
    void wind_open();
    void wind_set_globals();
    void mist_close();
    void mist_start_build(int cx, int cy, bool wait);
    void mist_build_task();
    void mist_take_build();
    void mist_set_uniforms();
    [[nodiscard]] bool mist_clear_now(const godot::Vector3& head) const;  // V3D-16 r10: terrain::mist_clear round the head
    double low_fog_top_ = 0.0;
    terrain::SkyHazeMode sky_haze_mode_ = terrain::SKY_HAZE_DEFAULT;  // --sky-haze (V3D-16 r9)
    terrain::SkyHazeMode sky_haze_applied_ = terrain::SKY_HAZE_DEFAULT;  // the mode the shaders hold now
    bool attrib_sky_haze_ = false;  // --attribute-sky-haze: the mode flipped as a class
    terrain::LowFogLite low_fog_lite_opt_ = terrain::LOW_FOG_LITE_DEFAULT;  // --low-fog-lite (V3D-16 r10)
    terrain::LowFogLite low_fog_lite_applied_ = terrain::LOW_FOG_LITE_DEFAULT;  // what the pass draws by now
    bool attrib_low_fog_lite_ = false;  // --attribute-low-fog-lite: the option flipped as a class
    int low_fog_switches_ = 0;
    int low_fog_lite_last_ = -1;  // 1: lite drawn at the last update, 0: full, -1: none yet
    bool sky_haze_patched_ = false;  // the sky shader holds the haze
    bool sky_haze_pass_patched_ = false;  // the low-fog pass holds pass_fade
    double sky_haze_fade_ = 1.0;
    godot::Color sky_haze_global_{0.0f, 0.0f, 0.0f, -1.0f};  // the last value set (a -1: none yet)
    bool fairy_motes_on_ = true;               // --fairy-motes
    std::optional<double> wind_time_opt_;      // --wind-time (R4)
    // r13: the mist's drift summed per frame (mist_set_uniforms).
    bool mist_drift_set_ = false;
    double mist_drift_t_ = 0.0;
    std::array<double, 2> mist_off_{0.0, 0.0};
    std::array<double, 2> mist_off_w_{0.0, 0.0};
    double clock_since_open_ = 0.0;
    bool clock_set_ = false;
    float clock_value_ = 0.0f;
    void stage_clock_frame(double delta);
    [[nodiscard]] std::array<double, 2> cloud_offset() const noexcept { return cloud_drift_.off; }  // r19 (5.11)
    void motes_frame();
    void motes_hide();
    void motes_rebuild(terrain::AnchorCell cell, const terrain::MoteCaps& caps);
    godot::MultiMeshInstance3D* motes_ = nullptr;
    godot::Ref<godot::MultiMesh> motes_mm_;
    godot::Ref<godot::ShaderMaterial> motes_mat_;
    terrain::FairyKernelCache mote_kernels_;
    terrain::AnchorCell motes_cell_{-1, -1};
    terrain::MoteCaps motes_caps_{-1, -1};
    int motes_radius_ = 0;
    std::array<int, 2> mote_counts_{0, 0};
    std::array<float, 2> motes_fog_{-1.0f, 0.0f};
public:
    // V3D-14 part 4 (8, r17): weather (terrain_preview_weather.cpp). The
    // check reads these.
    [[nodiscard]] const terrain::WeatherRow* weather_now() const noexcept;  // nullptr with --look-v3d13 weather
    [[nodiscard]] terrain::Weather weather_kind() const noexcept { return weather_; }
    [[nodiscard]] bool weather_from_auto() const noexcept { return weather_auto_; }
    [[nodiscard]] const terrain::WeatherAuto& weather_auto_info() const noexcept { return weather_auto_info_; }
    [[nodiscard]] const terrain::PrecipAmounts& precip_now() const noexcept { return precip_now_; }
    [[nodiscard]] godot::MultiMeshInstance3D* rain_node() const noexcept { return precip_[0].node; }
    [[nodiscard]] godot::MultiMeshInstance3D* snow_node() const noexcept { return precip_[1].node; }
    [[nodiscard]] terrain::AnchorCell precip_cell() const noexcept { return precip_cell_; }
    [[nodiscard]] int precip_drops_in_reach() const noexcept;
    [[nodiscard]] double lightning_now() const noexcept { return flash_; }
    [[nodiscard]] bool precip_option() const noexcept { return precip_opt_; }
    [[nodiscard]] int wind_base() const noexcept { return wind_base_pm_; }
    [[nodiscard]] std::string weather_status() const;
    void step_weather(int dir);
    void set_weather(terrain::Weather w);
    void precip_update(const godot::Vector3& head, bool force);
private:
    int weather_opt_ = -1;           // --weather: -1 auto
    bool precip_opt_ = true;         // --precip
    bool lightning_opt_ = true;      // --lightning
    terrain::Weather weather_ = terrain::Weather::clear;
    bool weather_auto_ = true;       // the kind came from auto (until a step)
    bool weather_chosen_ = false;
    terrain::WeatherAuto weather_auto_info_;
    terrain::WeatherRegionSums weather_sums_;  // r19: per region, made at the first auto choice
    bool weather_sums_made_ = false;
    // r19 (5.11): the clouds' drift and the offset last given to the global.
    terrain::CloudDrift cloud_drift_;
    std::array<float, 2> cloud_off_set_{0.0f, 0.0f};
    bool cloud_off_sent_ = false;
    void cloud_drift_frame();
    // r19 (8.1): auto at the head's area; true when the kind changed.
    bool weather_choose_auto(const godot::Vector3& at);
    // r19 (10.5): the tour text's time on screen for its label.
    double tour_text_seconds_ = 8.0;
    terrain::PrecipAmounts precip_now_;
    int precip_quarter_ = -1;
    double flash_ = 0.0;
    struct PrecipSystem {
        godot::MultiMeshInstance3D* node = nullptr;
        godot::Ref<godot::MultiMesh> mm;
        godot::Ref<godot::ShaderMaterial> mat;
        int per_cell = 0;
        std::array<float, 12> uniforms{};  // amount, drift a x z, colour r g b, min angle, speed, width (r19), drift b x z, t_switch (r21)
        terrain::PrecipDrift drift;        // r21 (8.4): the drift a life takes is the one in force when it began
        bool drift_reset = true;
    };
    std::array<PrecipSystem, 2> precip_{};  // rain, snow
    terrain::AnchorCell precip_cell_{-1, -1};
    struct PrecipCellCache {
        terrain::AnchorCell cell;
        int kind = 0;  // 0 rain, 1 snow
        int per_cell = 0;
        std::vector<float> data;  // 16 floats a drop, as the MultiMesh buffer
        float lo_y = 0.0f, hi_y = 0.0f;
    };
    std::vector<PrecipCellCache> precip_cache_;  // at most 64, oldest first
    // V3D-14 r21 (8.4): the height map under the drops (terrain::PrecipMap:
    // the ground, and the drawn rocks' tops), 1 m a texel over the drops'
    // cells and the drift's margin, built on a worker thread when the head
    // enters another anchor cell (r20 built it on the main thread from the
    // walk's collision cells: 2 ms at each weather step and jump, and no rock
    // tops where no cells were built). The drop set follows the map: it moves
    // to a new cell when that cell's map is in (until then the old cell's set
    // and map stay; after a jump, no drops until it is in).
    godot::Ref<godot::ImageTexture> precip_hmap_;
    std::array<float, 4> precip_hmap_rect_{0.0f, 0.0f, 1.0f, 1.0f};  // x0, z0, step, texels a side
    float precip_hmap_lo_ = 0.0f, precip_hmap_hi_ = 0.0f;
    terrain::AnchorCell precip_hmap_cell_{-1, -1};
    std::uint64_t precip_hmap_usec_ = 0;
    struct PrecipMapJob {
        bool busy = false;
        std::int64_t task = -1;
        terrain::AnchorCell cell{-1, -1};
        bool vr = false;
        terrain::PrecipMap map;
        // r22 (8.4): the drops of the map's cells, both kinds, at the most a
        // cell of either kind holds (a kind's set for a smaller count is the
        // first drops of it: the drops are keyed by their number), built on
        // the worker with the map; before, a rebuild laid them out and read
        // the ground under each on the main thread (22 ms at the first rain).
        std::vector<PrecipCellCache> cells;
        std::uint64_t usec = 0;
        std::size_t tris = 0;
    };
    PrecipMapJob precip_job_;
    void precip_map_task();
    void precip_map_start(terrain::AnchorCell cell);
    bool precip_map_collect(bool wait);
    void precip_close();  // waits for the map's task (with mist_close: before the field changes)
    // r21 (by hand: UNMAPPED_SECTION_TIMES=1): a main-thread section's time
    // printed when over 0.3 ms (finding a hitch's cause).
    struct SectionTime {
        const char* name;
        std::uint64_t t0;
        bool on;
        explicit SectionTime(const char* n);
        ~SectionTime();
        SectionTime(const SectionTime&) = delete;
        SectionTime& operator=(const SectionTime&) = delete;
    };
    void weather_open();
    void weather_apply_values();
    void weather_frame();
    void precip_hide();
    void precip_rebuild(int kind, terrain::AnchorCell cell, int per_cell);
    // r22 (8.4): one drop shader for both systems, made with the nodes when
    // the world opens and drawn (one drop, amount 0) for the first
    // PRECIP_WARM_FRAMES frames, so the first rain neither compiles a shader
    // nor builds a pipeline (Paul's run: a render-thread frame of 112 ms).
    void precip_make_systems();
    void low_fog_make();
    void vr_tour_panel_warm();  // r22 (C): the tour panel's glyphs at the start  // r22 (C): the low-fog pass made at the world's opening
    int low_fog_warm_frames_ = 0;
    std::int64_t water_open_edges_ = -1;  // V3D-12 r22: the measure of the last build
    int precip_warm_frames_ = 0;
    // The drops of cell c of a kind (count of them) with the ground under each (any thread).
    void precip_cell_data(terrain::AnchorCell c, int kind, int count, PrecipCellCache& out) const;
    [[nodiscard]] static int precip_max_per_cell(int kind, bool vr) noexcept;
    // r22 (10.5): the trace writes a state line when the drops in reach
    // change by themselves (a new place's map in, the amount moving).
    int trace_drops_last_ = -1;
    std::uint64_t trace_drops_us_ = 0;
    void precip_set_uniforms(int kind);
    [[nodiscard]] double weather_sun_factor() const noexcept;
    [[nodiscard]] double weather_shadow_factor() const noexcept;
    std::vector<int> vr_test_weather_frames_;  // UNMAPPED_VR_TEST_WEATHER (test only): frames the left trigger is pulled
    [[nodiscard]] float sun_energy_base() const;
    void publish_camera();
    // Terrain3D's largest fade margin: the far tier's two LOD ranges overlap
    // by it, and each instance's shader picks its LOD (second tuning round).
    static constexpr float FAR_LOD_MARGIN = 64.0f;
    double cover_radius_ = terrain::COVER_RADIUS_DEFAULT;
    int cover_density_ = 1000;
    terrain::Look8 look8_;
    godot::String model_root_;
    RealModelSet models_;
    int model_builds_ = 0;
    godot::String gpu_label_;  // --gpu-view: the view gpu line instead of a screenshot
    int gpu_frames_ = 0;
    std::vector<double> gpu_ms_;
    std::uint64_t gpu_tris_ = 0;
    std::uint64_t gpu_calls_ = 0;
    bool gpu_passes_on_ = false;                              // UNMAPPED_GPU_PASSES=1 (V3D-14 4)
    std::map<std::string, std::vector<double>> gpu_passes_;  // timestamp name: GPU ms to the next
    std::array<std::array<float, 3>, 17> rock_tints_{};
    terrain::BoulderTone boulder_tone_;  // V3D-13 13x (compute_open_tints)
    std::unique_ptr<terrain::NearCells> cover_;
    godot::Node3D* cover_root_ = nullptr;
    bool cover_visible_ = true;
    terrain::CoverInputs cover_inputs_;
    bool cover_v9_ = false;      // V3D-09 3.4: kinds c6, c7, atlas cells, corruption
    terrain::CoverV9 cover9_;
    godot::PackedByteArray cover_control_;  // the fine control, shared with control_image_ (copy on write, never written)
    std::array<terrain::CoverTints, terrain::COVER_KIND_COUNT_V9> cover_tints_{};
    // r9: each ground type's tinted texture mean (linear; compute_open_tints), for the stones along water.
    std::array<std::array<float, 3>, terrain::GROUND_TYPE_COUNT> ground_lin_{};
    std::array<float, 8> c6_cell_gain_{1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    std::array<godot::Ref<godot::Material>, terrain::COVER_KIND_COUNT_V9> cover_materials_;
    std::array<godot::Ref<godot::Material>, terrain::COVER_KIND_COUNT_V9> cover_materials_far_;  // r11: LOD 1, switched per instance
    std::array<CoverSlot, 8> cover_slots_;
    std::uint64_t cover_generation_ = 0;
    std::map<int, CoverResult> cover_results_;
    std::map<int, std::vector<godot::MultiMeshInstance3D*>> cover_nodes_;
    std::uint64_t cover_usec_sum_ = 0;
    std::uint64_t cover_usec_max_ = 0;
    std::uint64_t cover_cells_done_ = 0;
    std::uint64_t cover_attach_max_ = 0;
    std::array<std::uint64_t, terrain::COVER_KIND_COUNT_V9> cover_held_{};
    std::array<std::uint64_t, 3> rock_counts_{};  // overlays 11, 15, 16 (bench)
    terrain::Look7 effects_saved_;
    int effect_index_ = 0;
    int effect_frames_ = 0;
    std::vector<std::uint64_t> effect_means_;
    std::vector<std::uint64_t> effect_maxes_;
    bool trees_visible_ = true;
    godot::String current_path_;
    bool refused_ = false;
    bool scripted_ = false;  // --screenshot, --bench or --check

    // V3D-10: quality levels, the stereo proxy and the bench.
    terrain::Quality quality_ = terrain::Quality::flat;
    bool look_v3d09_ = false;
    bool look_v3d09_reeds_ = false;  // V3D-10 round 2: --look-v3d09 reeds, V3D-09's reed rule alone
    terrain::QualityOverrides qover_;
    std::vector<std::string> qover_names_;
    terrain::QualitySettings drawn_;  // the far budget and far end of the open world
    int shadow_distance_ = 1500;
    int shadow_splits_ = 4;
    bool ssao_q_ = true;
    bool veg_cards_ = true;
    int far_end_ = 6000;
    int lod_scale_pm_ = 1000;
    int impostor_scale_pm_ = 1000;  // headset feedback 3 (M): --impostor-scale
    int render_scale_pm_ = 1000;
    std::optional<std::array<int, 2>> stereo_size_;
    godot::Ref<StereoProxyInterface> stereo_;
    std::vector<std::string> given_options_;
    std::vector<godot::String> picture_pairs_;
    bool perf_ = false;
    std::vector<terrain::PerfPath> perf_paths_;
    int perf_frames_cap_ = 0;
    bool perf_virtual_ = false;
    enum class PerfPhase { none, settle, warm, run, done };
    PerfPhase perf_phase_ = PerfPhase::none;
    int perf_index_ = -1;
    int perf_count_ = 0;
    int perf_k_ = 0;
    terrain::PerfPlan perf_plan_;
    std::vector<terrain::PerfSample> perf_samples_;
    std::vector<terrain::PerfResult> perf_results_;
    std::uint64_t perf_t0_ = 0;
    std::uint64_t perf_last_ = 0;
    std::uint64_t perf_late0_ = 0;
    std::uint64_t perf_attach_max_ = 0;
    std::uint64_t perf_frame_t0_ = 0;   // process_frame of the current frame
    std::uint64_t perf_main_us_ = 0;    // process_frame to frame_pre_draw of the last drawn frame
    // V3D-10 reduction round 1: where a frame's main-thread time goes
    // (printed as "TerrainPreview: perf diag" lines after each path).
    struct PerfDiag {
        std::uint32_t head = 0;  // process_frame to this node's process
        std::uint32_t ours = 0;  // this node's process
        std::uint32_t tail = 0;  // the rest to frame_pre_draw (other nodes, deletions)
        std::uint32_t near_attach = 0;
        std::uint32_t near_drop = 0;
        std::uint32_t cover_attach = 0;
        std::uint32_t cover_drop = 0;
        std::uint32_t setup = 0;   // RenderingServer frame setup
        std::uint32_t vp_cpu = 0;  // the viewport's render cpu
        std::uint32_t added = 0;   // nodes added
        std::uint32_t freed = 0;   // nodes freed
        std::uint32_t mm = 0;      // making the MultiMeshes (buffer included)
        std::uint32_t node = 0;    // making and adding the nodes
        std::uint32_t free = 0;    // freeing nodes
        std::uint32_t free_base = 0;  // of which taking the MultiMesh off the node
        std::uint32_t free_mm = 0;    // of which freeing the MultiMesh
        std::uint32_t pipelines = 0;  // round 2: pipeline compilations seen this frame (mesh, surface, draw, specialization)
        std::uint32_t pipe_draw = 0;  // of which at draw time
        std::uint32_t cells_attached = 0;  // V3D-16 5.4: near and cover cells attached
    };
    std::uint64_t perf_pipelines_last_ = 0;
    std::uint64_t perf_pipe_draw_last_ = 0;
    PerfDiag perf_diag_cur_;
    std::vector<PerfDiag> perf_diag_;
    std::uint64_t perf_process_end_ = 0;
    void perf_print_diag() const;
    void perf_split_frame(int k);
    bool perf_split_ = false;
    std::array<std::size_t, 2> perf_late_from_{};
    std::vector<bool> perf_split_visible_;
    // The bench's watchdog (perf.hpp): ends a run whose frames stop.
    std::unique_ptr<terrain::PerfWatchdog> perf_watchdog_;
    void perf_watch_state();

    // Bench.
    std::uint64_t import_end_usec_ = 0;
    std::uint64_t first_frame_usec_ = 0;
    bool flying_ = false;
    float flight_time_ = 0.0f;
    float flight_length_ = 0.0f;
    std::uint64_t last_frame_usec_ = 0;
    std::vector<std::uint64_t> frame_usec_;
    int view_frames_ = 0;

    // Near tier.
    terrain::VegetationInputs veg_inputs_;
    std::unique_ptr<terrain::NearCells> near_;
    godot::Node3D* near_root_ = nullptr;
    std::array<NearSlot, 8> near_slots_;
    std::uint64_t near_generation_ = 0;
    bool exiting_ = false;  // in _exit_tree: the near nodes go with the tree
    std::map<int, NearResult> near_results_;
    std::map<int, std::vector<godot::MultiMeshInstance3D*>> near_nodes_;
    NearFrameStats near_stats_;
    std::uint64_t compute_usec_sum_ = 0;
    std::uint64_t compute_usec_max_ = 0;
    std::uint64_t compute_cells_ = 0;
    std::uint64_t attach_usec_max_ = 0;

    // Ground detail (V3D-06).
    int ground_detail_ = terrain::DETAIL_DEFAULT_SPACING;  // 0: off
    int detail_off_saved_ = terrain::DETAIL_DEFAULT_SPACING;  // key J's spacing to return to
    bool no_boulders_ = false;
    // V3D-13 13x: the whole map's trees through RealModelSet::clear_branches
    // (the far pass; the near cells draw the same).
    struct BranchCounts {
        std::uint64_t trees = 0;
        std::uint64_t changed = 0;
        std::uint64_t dropped = 0;
        std::uint64_t floating = 0;  // V3D-13 r19: drawn with a stem's foot above the ground
        float worst_float = 0.0f;
    };
    BranchCounts branch_counts_;
    bool branch_check_opt_ = true;  // --branch-check
    int detail_threads_ = terrain::DETAIL_DEFAULT_THREADS;
    bool boulders_on_ = false;
    terrain::BoulderInputs boulder_inputs_;
    // Headset feedback 3 (N, O): the boulder draw sets' sample points and the
    // exclusion read by veg_inputs_ and cover_inputs_ (when boulders are on).
    terrain::RockShapes rock_shapes_;
    terrain::RockExclusion rock_exclusion_;
    void rock_shapes_open();
    godot::Node3D* boulders_root_ = nullptr;
    std::map<int, std::vector<godot::MultiMeshInstance3D*>> boulder_nodes_;
    std::array<std::array<godot::Ref<godot::ArrayMesh>, 2>, terrain::BOULDER_SHAPES> boulder_meshes_;
    std::uint64_t boulder_usec_sum_ = 0;
    std::uint64_t boulder_cells_ = 0;
    std::uint64_t boulder_count_ = 0;
    std::uint64_t boulder_cell_max_ = 0;

    // Markers (V3D-05).
    std::optional<std::int64_t> opt_year_;
    bool no_markers_ = false;
    godot::String at_marker_;
    terrain::MarkerLoad marker_load_;
    std::vector<terrain::Marker3D> markers_;
    std::vector<std::size_t> jump_order_;
    std::optional<std::size_t> at_marker_index_;
    std::vector<godot::String> marker_status_;
    int jump_pos_ = -1;
    bool markers_on_ = true;  // key M; kept across key G
    godot::Node3D* markers_root_ = nullptr;
    godot::MultiMeshInstance3D* beacons_ = nullptr;
    std::array<godot::Label3D*, terrain::LABEL_KEEP> labels_{};
    std::vector<std::size_t> shown_labels_;
    std::vector<bool> labels_drawn_;
    std::vector<std::size_t> beacon_index_;  // record index of each beacon instance
    std::string marker_hud_;                 // the line of the last markers_frame
    godot::Ref<godot::StandardMaterial3D> marker_material_;
    godot::Ref<godot::StandardMaterial3D> beacon_material_;
    std::uint64_t marker_mesh_usec_ = 0;
    std::uint64_t marker_node_usec_ = 0;
    std::uint64_t marker_place_usec_ = 0;
    std::uint64_t marker_triangles_ = 0;
    bool marker_bench_view_ = false;
    std::vector<std::uint64_t> marker_frame_usec_;

    // The check's path (terrain_check_near.cpp), driven frame by frame.
    std::unique_ptr<TerrainCheckRun> check_run_;

    // Screenshot and bench phases of V3D-03.
    enum class Phase { none, screenshot_settle, headless_settle, view_settle, forest_settle, forest_fly };
    Phase phase_ = Phase::none;
    // Near frames run since the phase began: a settle test counts only after
    // the near tier has seen the camera where the phase put it.
    int phase_frames_ = 0;
    std::uint64_t phase_start_usec_ = 0;
    std::uint64_t view_start_usec_ = 0;
    std::uint64_t settled_usec_ = 0;  // from the first frame at the view point; 0 until settled
    bool settled_seen_ = false;
    int forest_index_ = 0;            // 0: 200 m/s, 1: 800 m/s
    float forest_speed_ = 0.0f;
    float forest_length_ = 0.0f;
    float forest_done_ = 0.0f;
    std::uint64_t forest_filled_ = 0;
    std::uint64_t forest_dropped_ = 0;
    std::uint64_t forest_late0_ = 0;
    std::uint64_t forest_pending_max_ = 0;
    std::uint64_t forest_t0_ = 0;
    bool forest_recording_ = false;
};

}  // namespace unmapped
