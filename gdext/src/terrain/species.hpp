#pragma once

// Real vegetation and rock models of the 3D terrain preview (spec V3D-08 6, 7).
//
// Plain C++, no Godot types: the species table and the keyed species
// choice (6.1 to 6.3), the model manifest of game/assets/vegetation/ and
// its checks (7.2, 7.6), and the foliage packing with coverage-kept
// mipmaps (7.4). The unit tests (gdext/tests/species_test.cpp) use this
// file without Godot; TerrainPreview (terrain_preview_models.cpp) loads the
// files and builds the meshes and materials.

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "terrain/terrain_data.hpp"

namespace worldgen::inspect {
struct BiomeRecord;
}

namespace unmapped::terrain {

// --- 6.1 Species -------------------------------------------------------------------------

// V3D-09 3.1: 24 slots (V3D-08 had 16; slots 16 to 23 are new), and as
// built slots 24 to 28, the dead oak, maple, birch, pine and fir made from
// the living LOLIPOP trees (Paul, 2026-11-29: more dead-tree variety).
inline constexpr int SPECIES_SLOTS = 29;
inline constexpr int V3D09_SPECIES_SLOTS = 24;
inline constexpr int V3D08_SPECIES_SLOTS = 16;
// The kind of a slot: V3D-02's mesh ids 0 broadleaf, 1 conifer, 2 shrub,
// 4 snag, ROCK_KIND for V3D-06's boulders, and (V3D-09) DEAD_KIND for
// standing dead trees (slots 19 to 21) and STUMP_KIND for stumps (22).
// Dead trees and stumps are drawn at tree instances (V3D-02 kinds 0, 1).
inline constexpr int ROCK_KIND = 5;
inline constexpr int DEAD_KIND = 6;
inline constexpr int STUMP_KIND = 7;
inline constexpr int MAX_MODEL_LODS = 4;

struct LodRange {
    float begin = 0.0f;
    float end = 0.0f;
};

struct SpeciesInfo {
    int slot;
    int kind;                // 0, 1, 2, 4, ROCK_KIND, DEAD_KIND or STUMP_KIND
    const char* name;        // what it is
    const char* asset;       // the first choice's asset name in the manifest
    const char* fallback;    // the Poly Haven fallback or second choice ("" none)
    bool woodland;           // the first choice is one of WOODLAND's seven sets
    float height_m;          // 6.1's target at scale 1000 (rocks: diameter); V3D-09: the largest variant's
    int lods;                // 4 trees, dead trees, stumps and snags, 3 shrubs and rocks
    std::array<LodRange, MAX_MODEL_LODS> near;  // near-tier ranges per LOD
    float far_last_end;      // the far tier's last range end (trees 6000, snags 3000; 0: not far)
    std::array<int, MAX_MODEL_LODS> max_tris;  // 6.3's budgets
};

extern const std::array<SpeciesInfo, SPECIES_SLOTS> SPECIES;

// 6.3 far tier: the Terrain3D mesh id of each far slot, in id order: slots
// 0 to 4, 13, 8, 9 (eight ids).
inline constexpr std::array<int, 8> FAR_SLOTS = {0, 1, 2, 3, 4, 13, 8, 9};
// V3D-16 r13 (--small-plant-shadows): a small plant is a shrub or a stump
// whose target height is under `max_height_m`: juniper (6), low shrub (7),
// dwarf pine (14), snowberry (15) and the stump (22) under 2 m; the broadleaf
// bush (5, 2.5 m) and the lilac (23, 3 m) are large bushes. Trees (the young
// spruce and the small pine too), dead trees, snags and rocks never are.
[[nodiscard]] bool small_plant_slot(int slot, float max_height_m) noexcept;
// The far id of a slot, or -1.
[[nodiscard]] int far_id_of_slot(int slot) noexcept;

// 6.2: the weights (per mille) of a kind's slots on ground type `ground`.
struct SlotWeight {
    int slot;
    int pm;
};
[[nodiscard]] std::vector<SlotWeight> species_weights(int kind, int ground);
inline constexpr std::uint64_t SPECIES_KEY = 0x5350454349455321ull;  // "SPECIES!"
// 6.2: the slot of an instance of `kind` on ground `ground` with V3D-02's
// hash h (V3D-06's boulder hash for rocks); -1 for a kind without slots
// (the reed clump).
[[nodiscard]] int species_of(int kind, int ground, std::uint64_t h);
// The same with a mask of the slots that have a mesh: a slot without one
// is drawn by another slot of its kind that has one (weights renormalised,
// the same draw; as built), and only a kind with none by its placeholder
// (6.2), returned as -1 - kind.
[[nodiscard]] int species_draw(int kind, int ground, std::uint64_t h, std::uint32_t available_mask);

// V3D-08 second tuning round (Paul, 2026-11-29: different trees in
// different places): the species of a tree or shrub instance from its place
// as well as its ground, positions and counts unchanged. Trees (kinds 0 and
// 1) draw from every tree slot with a mesh (aspen, spruce, young spruce,
// small pine): a conifer share from the instance's kind (300 broadleaf, 700
// conifer per mille) that grows with altitude above 200 m and on north
// slopes and falls near fresh water (aspen along rivers); within the
// conifers the ground's weights of 6.2, small pine gaining on poor or steep
// ground. Shrubs (kind 2) take 6.2's weights with the juniper gaining on poor
// or steep ground and the dwarf pine with altitude and steepness. Then the
// instance's stand (a seeded site every 288 m) draws one dominant slot with
// those weights, which is multiplied by STAND_DOMINANCE, so one species
// holds most of a stand; the instance's own draw (6.2's r) picks among the
// weights of the slots with a mesh. Snags, reeds and rocks: species_draw.
inline constexpr int STAND_DOMINANCE = 8;
inline constexpr std::array<int, 4> TREE_SLOTS = {1, 2, 4, 13};
struct Instance;
[[nodiscard]] int species_draw_at(int kind, const Instance& in, std::uint32_t available_mask);

// 6.1: the near box's top margin: the largest target x max scale + 2 m
// over V3D-08's 16 slots at V3D-08's heights (spruce: 18 x 1.40 + 2 =
// 27.2 m), unchanged for --look-v3d08 species; species_box_top_v9 over the
// 24 slots of V3D-09 (fir: 22 x 1.40 + 2 = 32.8 m).
[[nodiscard]] double species_box_top() noexcept;
[[nodiscard]] double species_box_top_v9() noexcept;

// The near tier's draw sets: 0 to 23 the slots, 24 + kind the placeholder
// of V3D-02 kind 0 to 4; boulders: 0 to 2 V3D-06's shapes, 3 to 5 rock
// slots 10 to 12.
inline constexpr int DRAW_SETS = SPECIES_SLOTS + 5;
inline constexpr int PLACEHOLDER_SET = SPECIES_SLOTS;
inline constexpr int BOULDER_SETS = 6;

// 6.4: the tint (linear factors) that takes a texture of linear mean
// `mean_lin` towards the map colour `map_rgb` (0xRRGGBB, sRGB) with hue
// weight k, at the map colour's luminance (ratio clamped to 1/3 .. 3).
[[nodiscard]] std::array<float, 3> model_tint(const std::array<double, 3>& mean_lin, std::uint32_t map_rgb, double k);

// --- Second tuning round: per-instance LOD switch with a dither crossfade ----------------

// Each model instance switches LOD at its own distance: the nominal switch
// times 1 + LOD_SPREAD (h - 0.5), h in [0, 1) a hash of its origin, crossing
// over +-LOD_SOFT of that distance. The shaders hold the same formula
// (terrain_preview_models.cpp, lod_fade_glsl).
inline constexpr float LOD_SPREAD = 0.4f;
inline constexpr float LOD_SOFT = 0.06f;
// Switches nearer than this stay hard per node (as before): there the
// models' LODs differ little (WOODLAND's LOD 0 and 1 are one mesh), and a
// band around them would draw the costly LOD 0 over 2 to 3 times the area.
inline constexpr float LOD_DITHER_MIN = 60.0f;
// The fractions (in, out) of an instance at distance d drawn by a LOD whose
// nominal range is [in_m, out_m] (0: no switch at that end). A LOD keeps a
// pixel with dither value t where 1 - in <= t < out, so LOD k and LOD k + 1
// (out_m of k = in_m of k + 1) cover each pixel exactly once.
[[nodiscard]] std::array<float, 2> lod_fade(float in_m, float out_m, float d, float h) noexcept;
// The visibility range a node needs so that every instance of it at most
// `slack` metres from the node's own distance is drawn wherever its dither
// keeps any pixel: [in_m (1 - S/2)(1 - soft) - slack, out_m (1 + S/2)(1 + soft) + slack]
// (begin 0 for in_m 0, end 0 for out_m 0); a side below LOD_DITHER_MIN is
// its nominal distance (a hard switch).
[[nodiscard]] std::array<float, 2> lod_node_range(float in_m, float out_m, float slack) noexcept;
// The nominal switch (in, out) of a slot's LOD in the near tier: 6.3's
// ranges, the last LOD of trees and snags ending at the middle of V3D-03's
// fade (1,250 m) and of rocks at the middle of V3D-06's (650 m).
[[nodiscard]] std::array<float, 2> lod_switch(int slot, int lod) noexcept;
// The switch the shader dithers: lod_switch with each side below
// LOD_DITHER_MIN set to 0 (the node's range switches there).
[[nodiscard]] std::array<float, 2> lod_dither_switch(int slot, int lod) noexcept;
// Headset feedback 2 (K): Godot measures a node's visibility range from the
// camera to the centre of the node's box, not to the box, so a hard switch
// per 64 m tile drew a tile's LOD 0 (in vr the only tree shadow casters)
// only once the camera came within 15 to 20 m of the tile's centre: tree
// shadows came on and off a tile at a time. LOD 0 and 1 of a model slot are
// drawn in tiles and switch per instance in the shader at every distance:
// lod_tile_switch is lod_switch for LOD 0 and 1 (lod_dither_switch above),
// and a tile node's range is lod_tile_node_range (lod_node_range widened on
// both sides at every distance).
inline constexpr int LOD_TILES = 2;
[[nodiscard]] std::array<float, 2> lod_tile_switch(int slot, int lod) noexcept;
[[nodiscard]] std::array<float, 2> lod_tile_node_range(float in_m, float out_m, float slack) noexcept;
// The tiles per side of a near cell for LOD `lod` (< LOD_TILES): LOD 0 in
// 32 m tiles, so that its widened range draws LOD 0 over about twice the
// area its instances need; LOD 1 in 64 m tiles as before.
[[nodiscard]] constexpr int lod_tiles_per_side(int lod) noexcept { return lod == 0 ? 8 : 4; }

// Headset feedback 3 (P): an impostor's cards chosen by view angle. e is the
// elevation of the line from the camera (unmapped_camera, the head centre,
// so both eyes agree) down to the instance's centre: 0 at the horizon, 90
// looking straight down. The top (horizontal) card is drawn on a fraction
// top of its pixels, 0 at or below TOP_HIDE and 1 at or above TOP_FULL; the
// side (vertical) cards on a fraction side, 1 at or below SIDE_FULL and 0 at
// or above SIDE_HIDE; linear between, by a screen-door dither. The two bands
// do not overlap, so top + side >= 1 at every angle: the top card keeps a
// pixel where t < top, the sides where t >= 1 - side, and every t is kept by
// one. The shadow pass draws the side cards only, at every angle. The
// class shader holds the same rule (impostor_class_shader_code).
inline constexpr float IMPOSTOR_TOP_HIDE_DEG = 12.0f;
inline constexpr float IMPOSTOR_TOP_FULL_DEG = 30.0f;
inline constexpr float IMPOSTOR_SIDE_FULL_DEG = 55.0f;
inline constexpr float IMPOSTOR_SIDE_HIDE_DEG = 75.0f;
struct ImpostorCardWeights {
    float top = 0.0f;
    float side = 1.0f;
};
[[nodiscard]] constexpr ImpostorCardWeights impostor_card_weights(float elevation_deg) noexcept {
    const auto ramp = [](float a, float b, float x) {
        const float t = (x - a) / (b - a);
        return t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    };
    return {ramp(IMPOSTOR_TOP_HIDE_DEG, IMPOSTOR_TOP_FULL_DEG, elevation_deg),
            1.0f - ramp(IMPOSTOR_SIDE_FULL_DEG, IMPOSTOR_SIDE_HIDE_DEG, elevation_deg)};
}

// --- 7.6 WOODLAND ------------------------------------------------------------------------

inline constexpr std::array<const char*, 7> WOODLAND_SETS = {"Spruces", "Small spruces", "Pine shrubs", "Small pines",
                                                             "Aspen", "Juniper", "Snowberry"};
inline constexpr const char* WOODLAND_STATEMENT =
    "Completely open permissions here, folks! Feel free to use any of the tree/shrub models in any project you like. "
    "Those models are: Spruces, Small spruces, Pine shrubs, Small pines, Aspen, Juniper, Snowberry";
inline constexpr const char* WOODLAND_SOURCE = "WOODLAND - Flora Overhaul (Nexus 48926)";
inline constexpr const char* WOODLAND_PAGE = "https://www.nexusmods.com/skyrimspecialedition/mods/48926";
// The author's written confirmation (proposals, "WOODLAND: the author's
// confirmation, and its textures allowed", Paul, 2026-12-17): the sets are
// CC0, credited to the author by the only name he goes by.
inline constexpr const char* WOODLAND_AUTHOR = "Outobugi";
inline constexpr const char* WOODLAND_CONFIRMED = "2026-12-17";

// --- 7.2 Manifest ------------------------------------------------------------------------

inline constexpr const char* MODEL_ROOT = "res://assets/vegetation/";
inline constexpr const char* MODEL_MANIFEST_FILE = "manifest.toml";
inline constexpr std::uint64_t MODEL_BUDGET_BYTES = 160ull * 1000ull * 1000ull;  // Q-V3D-08-1 (a)
inline constexpr int COVER_KINDS = 12;  // V3D-09 3.4: c0 to c7 (V3D-08: c0 to c5); the fern pass c8 to c11

// The roles of an asset's files (7.2).
enum class ModelRole : std::uint8_t {
    model,
    bark_colour,
    bark_normal_gl,
    bark_rough,
    leaf_colour,
    leaf_opacity,
    leaf_normal_gl,
    impostor_colour,
    impostor_opacity,
    rock_colour,
    rock_normal_gl,
    rock_rough,
};
inline constexpr int MODEL_ROLES = 12;
[[nodiscard]] const char* role_name(ModelRole role) noexcept;
[[nodiscard]] std::optional<ModelRole> role_from_name(std::string_view name) noexcept;

struct ModelFile {
    ModelRole role = ModelRole::model;
    std::string file;
    std::uint64_t bytes = 0;
    std::string sha256;
    int width = 0;   // images only
    int height = 0;
};

struct SourceFile {
    std::string url;
    std::uint64_t bytes = 0;
    std::string sha256;
};

struct TextureSource {
    std::string role;
    std::string asset;
    std::string page;
    std::string licence;
};

inline constexpr int MODEL_SHADE_MIN_PM = 300;
inline constexpr int MODEL_SHADE_MAX_PM = 3000;
struct ModelAsset {
    std::string name;
    int slot = -1;           // or
    int cover = -1;          // c0 to c11
    std::string kind;
    std::string source;
    std::string page;
    std::string licence;     // V3D-09 6.1: CC0-1.0, CC-BY-3.0, CC-BY-4.0, CC-BY-SA-3.0 or CC-BY-SA-4.0 (WOODLAND: CC0-1.0)
    std::string fetched;
    double height_m = 0.0;   // the model's own height (rocks: mean extent) as prepared
    std::vector<int> tris;   // per LOD
    int prep_version = 0;
    std::array<double, 3> crown_rgb{};  // the leaf colour's mean (linear), the hull's colour
    std::array<double, 3> bark_rgb{};   // the bark or rock colour's mean (linear)
    // WOODLAND (7.6).
    std::string set;
    std::string statement;
    std::string statement_date;
    std::string statement_note;
    std::string textures;  // "author" or "cc0"
    std::vector<SourceFile> source_files;
    std::vector<ModelFile> files;
    std::vector<TextureSource> texture_sources;
    // V3D-09 (manifest version 2; a version 1 slot asset reads as variant
    // "1", weight 1000).
    std::string variant;          // the variant's display name
    int weight = 0;               // per mille within its slot
    std::string materials;        // another asset of the same slot whose maps this one uses (D1), or empty
    std::string group;            // slots 19 and 20: "natural" or "blighted"
    int cells = 1;                // cover: atlas cells in the leaf map
    std::string title;            // CC BY and BY-SA (6.1)
    std::string author;
    std::string author_url;
    std::string attribution;
    std::string changes;
    std::string licence_source;
    std::string licence_confirmed;  // CC0 with an author: the date the author confirmed the licence
    std::optional<bool> modified;
    std::optional<bool> ai_generated;
    // As built (dead derivatives): a linear per-channel bark tint, 1 by default.
    std::array<double, 3> tint = {1.0, 1.0, 1.0};
    // Headset feedback 3 (L): the ground line in cm above the lowest bark
    // point at the slot's size, overriding model_ground_line; 0 no roots,
    // -1 (absent) derived from the mesh.
    int ground_line_cm = -1;
    // V3D-16 part 9 (6.9): what the prepared model was measured to need, per
    // mille, 1000 (absent) none. lod1_shade: LOD 1's leaves times this where
    // LOD 1 casts no shadow and LOD 0 does (its crown is not shaded by itself
    // as LOD 0's is). card_shade: the impostor card's colour times this.
    int lod1_shade_pm = 1000;
    int card_shade_pm = 1000;
    [[nodiscard]] const ModelFile* file(ModelRole role) const noexcept;
    // As built (licence note of 2026-12-17): WOODLAND is the source, not the
    // licence; the sets are CC0 since the author's confirmation.
    [[nodiscard]] bool is_woodland() const noexcept { return source == WOODLAND_SOURCE; }
    [[nodiscard]] bool is_by() const noexcept { return licence.starts_with("CC-BY-"); }
    [[nodiscard]] bool is_by_sa() const noexcept { return licence.starts_with("CC-BY-SA-"); }
};

// V3D-09 6.2: one licence text beside the assets.
struct LicenceFile {
    std::string id;
    std::string file;
    std::string sha256;
};

struct ModelSubstitution {
    std::string slot;  // a slot number or a cover kind
    std::string planned;
    std::string used;
    std::string reason;
};

struct ModelManifest {
    int version = 0;
    std::uint64_t budget_bytes = 0;
    // Version 2: the [[licence]] rows; version 1's licence_file and
    // licence_sha256 read as one row of id CC0-1.0.
    std::vector<LicenceFile> licences;
    std::vector<ModelAsset> assets;
    std::vector<ModelSubstitution> substitutions;
    [[nodiscard]] const ModelAsset* find(std::string_view name) const noexcept;
    [[nodiscard]] const ModelAsset* slot_asset(int slot) const noexcept;
    [[nodiscard]] const ModelAsset* cover_asset(int cover) const noexcept;
    [[nodiscard]] std::uint64_t total_bytes() const noexcept;
    // V3D-09: the assets of a slot (its variants), in manifest order; the
    // variant's index is its position in this list.
    [[nodiscard]] std::vector<const ModelAsset*> slot_assets(int slot) const;
    [[nodiscard]] const ModelAsset* variant_asset(int slot, int variant) const noexcept;
    [[nodiscard]] const LicenceFile* licence(std::string_view id) const noexcept;
};

// 7.2: unknown keys, a missing key and a duplicate asset are refused.
// V3D-09: versions 1 (V3D-08's) and 2 (the interface's keys) are read.
[[nodiscard]] std::optional<ModelManifest> parse_model_manifest(std::string_view toml, std::string* error);

// The checks that need no file (licences, WOODLAND fields, triangle budgets,
// sizes, total within budget). First problem, or empty. Version 2 adds
// V3D-09 6.1 and 4.2: the licence ids, the CC BY fields, ai_generated
// false on every asset, modified true on CC BY, the license.txt source row
// and its hash in licence_source, BY-SA only under by-sa/, variants (at
// most 6 per slot, weights summing to 1000), materials, group, cells, the
// per-slot triangle budgets and the map sizes.
[[nodiscard]] std::string model_manifest_structure_problem(const ModelManifest& manifest);
// The structure checks, then every file under root/<asset>/ with its bytes
// and (with hashes) SHA-256, the licence files, and no file with extension
// .nif, .dds, .esp, .bsa or .blend anywhere under root.
[[nodiscard]] std::string model_manifest_problem(const ModelManifest& manifest, const std::filesystem::path& root,
                                                 bool hashes);
// The triangle budget of LOD `lod` of a slot (6.3) or a cover kind (5.4).
[[nodiscard]] int slot_tri_budget(int slot, int lod) noexcept;
[[nodiscard]] int cover_tri_budget(int cover, int lod) noexcept;

// --- 7.4 Foliage ---------------------------------------------------------------------------

// The levels of a w x h mip chain to 1 x 1: sizes and byte offsets at
// `channels` bytes per texel.
struct MipLevel {
    int w = 0;
    int h = 0;
    std::size_t offset = 0;
};
[[nodiscard]] std::vector<MipLevel> mip_levels(int w, int h, int channels);
// The factor (per mille, 0 to 4000) that makes the count of texels with
// min(255, a x factor / 1000) >= 128 closest to `target`; ties the smaller.
[[nodiscard]] std::uint32_t coverage_factor(std::span<const std::uint8_t> alpha, std::uint64_t target);
// RGB (3 w h bytes) and opacity (w h bytes) to RGBA8 with the whole mip
// chain: RGB box-averaged per level, alpha box-averaged then scaled by its
// coverage factor so the share of alpha >= 128 stays level 0's.
[[nodiscard]] std::vector<std::uint8_t> pack_foliage(std::span<const std::uint8_t> rgb, std::span<const std::uint8_t> opacity,
                                                     int w, int h);

// V3D-08 tuning round: broadleaf foliage in summer green. WOODLAND's aspen
// atlas is autumn gold; every saturated warm texel (hue within 0.22 of 0.08,
// orange) has its hue moved to 0.25 (green) and its saturation scaled by
// 0.85, weighted by saturation (grey bark and twigs keep their colour).
// In place on sRGB RGB bytes (3 per texel); value (the HSV maximum, in
// linear light) is kept.
void summer_foliage(std::span<std::uint8_t> rgb);


// --- V3D-09 species by place, variants, tile cap ------------------------------------------

// 8.1: the far classes (Terrain3D mesh ids of V3D-09): 0 broadleaf, 1
// conifer, 2 dead standing, 3 fallen and stumps.
inline constexpr int FAR_CLASSES = 4;
// The far class of a slot: kind 0 -> 0, kind 1 -> 1, DEAD_KIND -> 2, snags
// and stumps -> 3; -1 for shrubs, rocks and anything else.
[[nodiscard]] int far_class_of_slot(int slot) noexcept;

// 5.1: the place classes, in the table's row order of 5.2 (W first). The
// first row of 5.1 that holds wins, in the order X, W, A, C, M, H, L.
enum class PlaceClass : std::uint8_t { W = 0, A = 1, C = 2, M = 3, H = 4, L = 5, X = 6 };
inline constexpr int PLACE_CLASSES = 7;
inline constexpr std::array<char, PLACE_CLASSES> PLACE_CLASS_LETTERS = {'W', 'A', 'C', 'M', 'H', 'L', 'X'};
[[nodiscard]] char place_class_letter(PlaceClass c) noexcept;
// "W", "A", "C", "M", "H", "L" or "X" (--at-wood); anything else nullopt.
[[nodiscard]] std::optional<PlaceClass> parse_at_wood(std::string_view v);
inline constexpr const char* AT_WOOD_REFUSAL = ": one of W, A, C, M, H, L, X";  // "--at-wood <v>" + this
// The thresholds of 5.1 on the fields of V3D-08's Instance (as built: the
// "north-facing", "steep" and "poor timber" flags are these bytes at or
// above 128, i.e. an uphill gradient towards +Z of 0.2, a gradient of 0.4,
// timber below 128).
// The *_DM heights are relief decimetres, the stored height unit (true 0.4 x
// above sea level since P1-07; terrain_data.hpp, relief_mm).
inline constexpr std::int32_t PLACE_ALPINE_DM = 10000;
inline constexpr std::int32_t PLACE_MONTANE_DM = 5000;
inline constexpr std::int32_t PLACE_MONTANE_NORTH_DM = 3000;
inline constexpr std::int32_t PLACE_COAST_MAX_DM = 3000;
inline constexpr int PLACE_COAST_CELLS = 60;
inline constexpr std::uint8_t PLACE_FLAG_MIN = 128;
// 5.1 at an instance (its ground, elevation, north, steep, river, poor) with
// the coast distance of its cell (cells, 255: none within 255).
[[nodiscard]] PlaceClass place_class(const Instance& in, int coast_cells) noexcept;
// 5.1's coast distance: an 8-neighbour BFS in cells from every cell whose
// biome key is "ocean", seeds in row-major order, capped at 255 (cells not
// reached are 255). biome n * n codes; records the biome table. Empty biome
// or no ocean record: all 255.
inline constexpr std::uint16_t COAST_NONE = 255;
[[nodiscard]] std::vector<std::uint16_t> coast_distance(int n, std::span<const std::uint8_t> biome,
                                                        std::span<const worldgen::inspect::BiomeRecord> records);
// The same from a mask (non-zero = ocean), n * n.
[[nodiscard]] std::vector<std::uint16_t> coast_distance_mask(int n, std::span<const std::uint8_t> ocean);

// V3D-14 r14 (7.10, Paul's run of 2026-12-18: a dark dwarf pine alone in a
// lakeside meadow among birches "seems maybe out of place in this biome"):
// a shrub on open lowland grassland (ground 1, no mountain rule, class C or
// H, which grassland reaches by its poor-timber flag or the coast) takes the
// shrubs of class L (bush, lilac) instead of its class's row, so the conifer
// shrubs (dwarf pine, juniper) stay on heath, moor, steppe, mountains, the
// coast's other grounds and wood edges. Positions, counts, trees and the
// province and stand draws' keys are unchanged; only these shrubs' species.
[[nodiscard]] bool meadow_shrub(const Instance& in, PlaceClass cls) noexcept;

// 5.2: the communities, per mille, [class][slot]; each non-empty row sums
// to 1000 (shrubs of class X: none drawn, all 0).
struct Community {
    std::array<std::array<std::uint16_t, SPECIES_SLOTS>, PLACE_CLASSES> trees;
    std::array<std::array<std::uint16_t, SPECIES_SLOTS>, PLACE_CLASSES> shrubs;
};
extern const Community COMMUNITY;

// 3.2: the variants of every slot, from the manifest at run time (a plain
// table the scene fills). A slot with count 0 has one implied variant of
// weight 1000.
inline constexpr int MAX_VARIANTS = 6;
struct VariantTable {
    std::array<std::array<std::uint16_t, MAX_VARIANTS>, SPECIES_SLOTS> weight{};  // per mille
    std::array<std::uint8_t, SPECIES_SLOTS> count{};
};
// Each slot's assets in manifest order with their weights (at most
// MAX_VARIANTS are taken).
[[nodiscard]] VariantTable variant_table(const ModelManifest& manifest);

// 5.3's keys.
inline constexpr std::uint64_t PROVINCE_KEY = 0x70726F76696E6365ull;  // "province"
inline constexpr std::uint64_t VARIANT_KEY = 0x76617269616E7421ull;   // "variant!"
inline constexpr std::uint64_t NATDEAD_KEY = 0x6E61746465616421ull;   // "natdead!"
inline constexpr int PROVINCE_FAVOUR = 3;
inline constexpr int KIND_FAVOUR = 2;
inline constexpr int STAND_VARIANTS = 3;
inline constexpr int NATURAL_DEAD_PM = 20;
inline constexpr int NATURAL_STUMP_PM = 10;
inline constexpr int SLOT_NATURAL_DEAD = 19;
inline constexpr int SLOT_STUMP = 22;
// As built (Paul, 2026-11-29): the dead slot made from a living slot (0 oak
// 24, 16 maple 25, 17 birch 26, 3 pine 27, 18 fir 28), -1 for the others. A
// natural dead tree and a tree killed by weak corruption (c < 500) take the
// dead slot of the living tree drawn there when it has a mesh, else slot 19
// (natural) or 20 (corruption); strong corruption keeps 7.4's gnarled
// Quadra3D and Yag1z trees.
[[nodiscard]] int dead_slot_of(int living) noexcept;

// As built (Paul, 2026-11-29): per-instance keyed variation of dead trees
// (DEAD_KIND), stumps and snags: an extra yaw, a lean of at most
// DEAD_LEAN_DEG towards a keyed direction, a scale per axis within
// +-DEAD_SCALE_PM per mille, a mirror (x negated) for half of them, and a
// bark tint jitter within +-DEAD_TINT_PM per mille per channel. Other slots:
// V3D-02's transform and grey, as instance_buffer.
inline constexpr std::uint64_t DEAD_VARIATION_KEY = 0x6465616476617221ull;  // "deadvar!"
inline constexpr float DEAD_LEAN_DEG = 4.0f;
inline constexpr int DEAD_SCALE_PM = 150;
inline constexpr int DEAD_TINT_PM = 100;
[[nodiscard]] bool varied_slot(int slot) noexcept;
// 16 floats (the 3 x 4 rows, then RGBA with A = alpha) for an instance drawn
// as `slot`; tint_mode as instance_buffer.
// foot_r >= 0 (headset feedback 2): the model's foot radius at scale 1 (root
// flare included); Y is then the drawn ground less foot_sink_r of it at the
// instance's horizontal scale, instead of Instance::y.
void instance_floats(const Instance& in, int slot, std::uint8_t tint_mode, float alpha, float* out16, float foot_r = -1.0f) noexcept;
// Headset feedback 2: Y for the 16 floats f of an instance whose model's foot
// points (model space, the lowest of each direction; LOD 0 and 1) are feet:
// the drawn ground at the origin less the least sink that puts every foot
// point at or under the drawn ground at its own place, at most the sink of
// foot_radius (model space) on a 35 degree slope plus FOOT_CURVE_M (ground
// bent under the foot); f[7] is not read.
inline constexpr float FOOT_CURVE_M = 0.25f;
// Headset feedback 3 (L): a model with a root flare (model_ground_line)
// also puts every point of its ground line's ring at or under the drawn
// ground, so on level ground the roots are buried to the line; the cap grows
// by the line's lift times the instance's vertical scale. With no ring and
// lift 0 the result is as before.
[[nodiscard]] float settle_foot(const GroundField& field, const float* f, std::span<const std::array<float, 3>> foot0,
                                std::span<const std::array<float, 3>> foot1, float foot_radius, float drawn,
                                std::span<const std::array<float, 3>> ring = {}, float lift = 0.0f) noexcept;

// V3D-13 13x: how deep the ground rises over a tree's low branches (m, at
// most 0 when no branch is under the ground) for the 16 floats f of an
// instance standing at Y = y (settle_foot's): every profile point under the
// instance's transform against ground_drawn at its own place, less its
// position. With `quick`, BRANCH_QUICK_DIRS points at the profile's reach and
// half of it are read first, and when the ground there stays more than
// BRANCH_TOUCH_M under the lowest branch the result is that margin (negative)
// without reading the profile. A tree is placed when the result is at most
// BRANCH_TOUCH_M: a branch may touch the ground, not pass into it.
struct BranchProfile;
inline constexpr float BRANCH_TOUCH_M = 0.12f;
inline constexpr int BRANCH_QUICK_DIRS = 8;
[[nodiscard]] float branch_burial(const GroundField& field, const float* f, float y, const BranchProfile& profile, bool quick = true) noexcept;
// V3D-13 r19: how far the highest stem foot point (stem_feet, model space) of
// an instance standing at Y = y stands above ground_drawn at its own place
// (m; at most 0 when every stem is at or under the ground; -inf with no
// points). A tree is placed when the result is at most STEM_FLOAT_M.
inline constexpr float STEM_FLOAT_M = 0.05f;
[[nodiscard]] float stem_float(const GroundField& field, const float* f, float y, std::span<const std::array<float, 3>> stems) noexcept;

// One weighted draw of 5.3: the first entry whose running sum exceeds
// (r x total) >> 32, entries in the given order; -1 when the total is 0.
[[nodiscard]] int weighted_draw_u64(std::span<const std::uint64_t> w, std::uint32_t r) noexcept;

// 5.3: the variants a stand draws for a slot: min(3, n) of its n variants,
// without replacement by weight (key k: mix64(mix64(stand ^ VARIANT_KEY ^
// slot) + k)), returned ascending; n_out their number.
[[nodiscard]] std::array<std::uint8_t, STAND_VARIANTS> stand_variants(std::uint32_t stand, int slot, const VariantTable& v,
                                                                      int& n_out) noexcept;
// The instance's variant: a weighted draw among its stand's with
// uint32(mix64(h ^ VARIANT_KEY) >> 32).
[[nodiscard]] int variant_draw(std::uint32_t stand, std::uint64_t h, int slot, const VariantTable& v) noexcept;

// The result of species_draw_v9 for one instance.
struct SpeciesPick {
    int slot = -1;             // a slot, or -1 - kind for the kind's placeholder (as species_draw)
    int variant = 0;           // index among the slot's variants
    bool drawn = true;         // false: not drawn (shrubs of class X; a shrub dropped by corruption)
    bool natural_dead = false; // 5.2 (slot 19 or 22)
    bool corrupted = false;    // 7.4: a living tree turned dead
    friend bool operator==(const SpeciesPick&, const SpeciesPick&) = default;
};

struct SpeciesContext {
    std::uint64_t seed = 0;
    std::uint32_t mask = 0;                // slots with a mesh
    const VariantTable* variants = nullptr;  // null: one variant per slot
};

// 5.3 with 5.2's natural dead and 7.4's corruption (c_eff, 0 = none) for an
// instance of V3D-02 kind `kind` of class `cls` in region `region` (the
// region layer at its cell). Trees (kinds 0, 1) and shrubs (2) take the
// communities; a class with no slot of the row with a mesh falls back to
// species_draw_at (V3D-08). Snags, reeds and rocks: species_draw (V3D-08).
[[nodiscard]] SpeciesPick species_draw_v9(int kind, const Instance& in, PlaceClass cls, std::int64_t region,
                                          const SpeciesContext& ctx, int c_eff = 0);

// --- 8.2 D3 the tile cap ------------------------------------------------------------------

inline constexpr int TILE_CELLS = 4;  // 64 m tiles of the world grid
inline constexpr int TILE_TREE_SETS = 8;
inline constexpr int TILE_SHRUB_SETS = 4;
// The cap group of a slot: 0 living broadleaf, 1 living conifer, 2 dead
// (dead trees and stumps), 3 shrub; -1 not capped (snags, rocks, reeds,
// placeholders).
[[nodiscard]] int cap_group(int slot) noexcept;
// D3 over one tile's picks (every candidate of the tile, any order): sets
// (slot, variant) of groups 0 to 2 beyond the 8 most numerous, and of group
// 3 beyond the 4 most numerous, are remapped in place (ranked by count
// descending, ties by slot then variant ascending): to the kept set of the
// same slot with the most instances, else the kept set of the same group
// with the most instances, else (as built, living trees only) the most
// numerous kept living tree set (V3D-10: never a dead set), else left as
// they are, over the cap (dead sets, and living sets with no kept living set). Picks not drawn and of
// no group are not counted. Returns the number of picks remapped.
struct TileCapStats {
    std::uint32_t remapped = 0;
    std::uint32_t sets = 0;      // distinct capped sets before the cap
    std::uint32_t instances = 0; // capped picks
};
TileCapStats tile_cap(std::span<SpeciesPick> tile);

// The world a pick reads, for whole maps and near cells alike. Spans n * n,
// row-major; empty: coast 255, region 0, corruption 0.
struct VegetationInputs;
struct Candidate;
struct SpeciesWorld {
    const VegetationInputs* veg = nullptr;
    SpeciesContext ctx;
    std::span<const std::uint16_t> coast;
    std::span<const std::uint16_t> region;
    std::span<const std::uint16_t> corruption;  // c per mille (the grid of 7.3); empty: off
};
// The terrain cell of an instance (its vertex: round((x - origin) / 16)).
[[nodiscard]] std::array<int, 2> instance_cell(const Layout& layout, const Instance& in) noexcept;
// species_draw_v9 for a candidate, with its cell's class, region and c_eff.
[[nodiscard]] SpeciesPick species_pick(const SpeciesWorld& world, const Candidate& c);

// The remaps of every 64 m tile of a map: built once from the whole map's
// candidates (place_candidates by rows of tiles), so that the near cells
// and the far tier apply the same remap.
struct TileRemap {
    std::uint8_t from_slot, from_variant, to_slot, to_variant;
};
struct TileCapTable {
    int tiles = 0;  // per side, n / 4
    std::vector<std::uint32_t> offsets;  // tiles^2 + 1
    std::vector<TileRemap> remaps;
    std::uint64_t remapped = 0;
    std::uint64_t instances = 0;
    std::uint64_t sets_sum = 0;   // over tiles with any capped pick
    std::uint64_t sets_tiles = 0;
    std::uint32_t sets_max = 0;
    // The pick after the cap of tile (tx, ty).
    [[nodiscard]] SpeciesPick apply(int tx, int ty, SpeciesPick p) const noexcept;
    // V3D-13 13x: the (slot, variant) sets each tile draws after the cap, for
    // a tree that changes variant (RealModelSet::clear_branches) to stay
    // within them.
    std::vector<std::uint32_t> kept_offsets;  // tiles^2 + 1
    std::vector<std::array<std::uint8_t, 2>> kept;
    [[nodiscard]] bool holds(int tx, int ty, int slot, int variant) const noexcept;
};
[[nodiscard]] TileCapTable build_tile_caps(const SpeciesWorld& world);
// The tile of an instance.
[[nodiscard]] std::array<int, 2> instance_tile(const Layout& layout, const Instance& in) noexcept;
// species_pick then the table's remap: what the near and far tiers draw.
[[nodiscard]] SpeciesPick species_pick_capped(const SpeciesWorld& world, const TileCapTable& caps, const Candidate& c);

// --- 9 --at-wood ------------------------------------------------------------------------

// The stand site nearest the map centre (cell n/2, n/2; ties the smaller
// row-major index) whose class (at the site's cell) is `cls` and that has
// at least AT_WOOD_MIN_TREES tree candidates (V3D-02 kinds 0 and 1) within
// AT_WOOD_RADIUS_M; its cell, or nullopt.
inline constexpr int AT_WOOD_MIN_TREES = 60;
inline constexpr double AT_WOOD_RADIUS_M = 150.0;
[[nodiscard]] std::optional<std::array<int, 2>> at_wood_site(const VegetationInputs& in, std::span<const std::uint16_t> coast,
                                                             PlaceClass cls);
// The stand sites of a map (cells inside it), one per 18 x 18 block, as
// instance_place finds them.
struct StandSite {
    int x = 0;
    int y = 0;
    std::uint32_t stand = 0;
};
[[nodiscard]] std::vector<StandSite> stand_sites(int n, std::uint64_t seed);

}  // namespace unmapped::terrain
