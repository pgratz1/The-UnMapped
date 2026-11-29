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

namespace unmapped::terrain {

// --- 6.1 Species -------------------------------------------------------------------------

inline constexpr int SPECIES_SLOTS = 16;
// The kind of a slot: V3D-02's mesh ids 0 broadleaf, 1 conifer, 2 shrub,
// 4 snag, and ROCK_KIND for V3D-06's boulders.
inline constexpr int ROCK_KIND = 5;
inline constexpr int MAX_MODEL_LODS = 4;

struct LodRange {
    float begin = 0.0f;
    float end = 0.0f;
};

struct SpeciesInfo {
    int slot;
    int kind;                // 0, 1, 2, 4 or ROCK_KIND
    const char* name;        // what it is
    const char* asset;       // the first choice's asset name in the manifest
    const char* fallback;    // the Poly Haven fallback or second choice ("" none)
    bool woodland;           // the first choice is one of WOODLAND's seven sets
    float height_m;          // 6.1's target at scale 1000 (rocks: diameter)
    int lods;                // 4 trees and snags, 3 shrubs and rocks
    std::array<LodRange, MAX_MODEL_LODS> near;  // near-tier ranges per LOD
    float far_last_end;      // the far tier's last range end (trees 6000, snags 3000; 0: not far)
    std::array<int, MAX_MODEL_LODS> max_tris;  // 6.3's budgets
};

extern const std::array<SpeciesInfo, SPECIES_SLOTS> SPECIES;

// 6.3 far tier: the Terrain3D mesh id of each far slot, in id order: slots
// 0 to 4, 13, 8, 9 (eight ids).
inline constexpr std::array<int, 8> FAR_SLOTS = {0, 1, 2, 3, 4, 13, 8, 9};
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
// over the species used (spruce: 18 x 1.40 + 2 = 27.2 m).
[[nodiscard]] double species_box_top() noexcept;

// The near tier's draw sets: 0 to 15 the slots, 16 + kind the placeholder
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

// --- 7.6 WOODLAND ------------------------------------------------------------------------

inline constexpr std::array<const char*, 7> WOODLAND_SETS = {"Spruces", "Small spruces", "Pine shrubs", "Small pines",
                                                             "Aspen", "Juniper", "Snowberry"};
inline constexpr const char* WOODLAND_STATEMENT =
    "Completely open permissions here, folks! Feel free to use any of the tree/shrub models in any project you like. "
    "Those models are: Spruces, Small spruces, Pine shrubs, Small pines, Aspen, Juniper, Snowberry";
inline constexpr const char* WOODLAND_SOURCE = "WOODLAND - Flora Overhaul (Nexus 48926)";
inline constexpr const char* WOODLAND_PAGE = "https://www.nexusmods.com/skyrimspecialedition/mods/48926";

// --- 7.2 Manifest ------------------------------------------------------------------------

inline constexpr const char* MODEL_ROOT = "res://assets/vegetation/";
inline constexpr const char* MODEL_MANIFEST_FILE = "manifest.toml";
inline constexpr std::uint64_t MODEL_BUDGET_BYTES = 160ull * 1000ull * 1000ull;  // Q-V3D-08-1 (a)
inline constexpr int COVER_KINDS = 6;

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

struct ModelAsset {
    std::string name;
    int slot = -1;           // or
    int cover = -1;          // c0 to c5
    std::string kind;
    std::string source;
    std::string page;
    std::string licence;     // CC0-1.0 or author-statement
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
    [[nodiscard]] const ModelFile* file(ModelRole role) const noexcept;
    [[nodiscard]] bool is_woodland() const noexcept { return licence == "author-statement"; }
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
    std::string licence_file;
    std::string licence_sha256;
    std::vector<ModelAsset> assets;
    std::vector<ModelSubstitution> substitutions;
    [[nodiscard]] const ModelAsset* find(std::string_view name) const noexcept;
    [[nodiscard]] const ModelAsset* slot_asset(int slot) const noexcept;
    [[nodiscard]] const ModelAsset* cover_asset(int cover) const noexcept;
    [[nodiscard]] std::uint64_t total_bytes() const noexcept;
};

// 7.2: unknown keys, a missing key and a duplicate asset are refused.
[[nodiscard]] std::optional<ModelManifest> parse_model_manifest(std::string_view toml, std::string* error);

// The checks that need no file (licences, WOODLAND fields, triangle budgets,
// sizes, total within budget). First problem, or empty.
[[nodiscard]] std::string model_manifest_structure_problem(const ModelManifest& manifest);
// The structure checks, then every file under root/<asset>/ with its bytes
// and (with hashes) SHA-256, the licence file, and no file with extension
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

}  // namespace unmapped::terrain
