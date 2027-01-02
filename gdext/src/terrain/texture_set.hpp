#pragma once

// The real ground textures of the 3D terrain preview (spec V3D-07 sections
// 3 to 8, 11).
//
// Plain C++, no Godot types: the slot table (which committed asset draws
// which ground id), the manifest of game/assets/terrain/ and its checks,
// JPEG and PNG header reading, the packing of the decoded maps into
// Terrain3D's two RGBA8 layers with full mipmap chains, the upscaling of
// the generated tiles, the tint, the macro brightness of the colour map and
// the rock patches. TerrainPreview (terrain_preview_textures.cpp) decodes
// the files through Godot's Image and hands the bytes here; the unit tests
// (gdext/tests/texture_set_test.cpp) use this file without Godot.
//
// Packing, upscaling, macro bytes and rock patches are integer arithmetic
// (spec 14); the tint (tint_colour, mean_linear) is floating point,
// rendering only, compared with a tolerance and never hashed.

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "terrain/ground.hpp"
#include "terrain/terrain_data.hpp"

namespace unmapped::terrain {

// --- 3.1 Slots -------------------------------------------------------------------------

struct TextureSlot {
    int id;
    const char* asset;  // the manifest's asset name; nullptr: the generated tile (ids 0, 13)
    float uv_m;         // metres per repeat
    float detile_rot;
    float detile_shift;
};

// 3.1 as built (with the substitutions recorded in the manifest), by id.
// V3D-13 r7 (4.7): slot 17 is scree, a texture of the rock ground kinds with
// no ground type of its own; it takes rock 11's map colour and tint.
inline constexpr int TEXTURE_SLOT_COUNT = GROUND_TYPE_COUNT + 1;
extern const std::array<TextureSlot, TEXTURE_SLOT_COUNT> TEXTURE_SLOTS;
// The ground type whose map colour and tint texture slot id takes.
[[nodiscard]] constexpr int slot_ground_id(int id) noexcept { return id >= GROUND_TYPE_COUNT ? 11 : id; }

// Terrain3D's UV scale of control-map scale bits 0 (main.glsl DECODE_SCALE).
inline constexpr float TERRAIN3D_CONTROL_UV = 0.5f;
// The texture asset's uv_scale that repeats the slot every uv_m metres.
[[nodiscard]] constexpr float slot_uv_scale(const TextureSlot& slot) noexcept { return 1.0f / (slot.uv_m * TERRAIN3D_CONTROL_UV); }

// --- 4.2 Manifest -----------------------------------------------------------------------

inline constexpr std::uint64_t MAX_FILE_BYTES = 50ull * 1024ull * 1024ull;  // 50 MiB
inline constexpr const char* TEXTURE_ROOT = "res://assets/terrain/";
inline constexpr const char* MANIFEST_FILE = "manifest.toml";

// The maps of 3.3 in the manifest's order.
enum class MapKind : std::uint8_t { colour = 0, height = 1, normal_gl = 2, roughness = 3, ao = 4 };
inline constexpr int MAP_KINDS = 5;
[[nodiscard]] const char* map_name(MapKind kind) noexcept;

struct ManifestFile {
    MapKind map = MapKind::colour;
    std::string file;
    std::string url;
    std::uint64_t bytes = 0;
    std::string sha256;
    int width = 0;
    int height = 0;
};

struct ManifestAsset {
    std::string name;
    std::string source;
    std::string page;
    std::string licence;
    std::string licence_url;
    std::string fetched;
    double size_m = 0.0;
    std::string processing;
    std::vector<ManifestFile> files;
    // The file of a map, or nullptr.
    [[nodiscard]] const ManifestFile* file(MapKind kind) const noexcept;
};

struct Substitution {
    int id = 0;
    std::string planned;
    std::string used;
    std::string reason;
};

struct Manifest {
    int version = 0;
    std::uint64_t budget_bytes = 0;
    std::vector<ManifestAsset> assets;
    std::string licence_file;
    std::string licence_url;
    std::string licence_sha256;
    std::vector<Substitution> substitutions;
    [[nodiscard]] const ManifestAsset* find(std::string_view name) const noexcept;
    // The sum of every file's bytes.
    [[nodiscard]] std::uint64_t total_bytes() const noexcept;
};

// 4.2; unknown keys and maps, a missing key and a duplicate asset are
// refused (std::nullopt, *error says why).
[[nodiscard]] std::optional<Manifest> parse_manifest(std::string_view toml, std::string* error);

// The checks that need no file: every slot's asset present with colour,
// height, normal and roughness; assets in ascending name order; files in
// map order; sizes square, a power of 2 and equal within an asset; licence
// CC0-1.0; source Poly Haven or ambientCG; no file over 50 MiB; the total
// within budget_bytes. First problem, or empty.
[[nodiscard]] std::string manifest_structure_problem(const Manifest& manifest);

// manifest_structure_problem, then every slot asset's file present under
// root/<asset>/ with its byte count and (with `hashes`) its SHA-256, and the
// licence file's SHA-256 (with `hashes`). First problem, or empty.
[[nodiscard]] std::string manifest_problem(const Manifest& manifest, const std::filesystem::path& root, bool hashes);

// --- Image headers ----------------------------------------------------------------------

struct ImageHeader {
    int w = 0;
    int h = 0;
    int channels = 0;
    bool jpeg = false;
};
// JPEG (SOF0 or SOF2) or PNG (IHDR); anything else std::nullopt.
[[nodiscard]] std::optional<ImageHeader> read_image_header(std::span<const std::uint8_t> bytes);

// --- 5.3 Packing ------------------------------------------------------------------------

inline constexpr int DEFAULT_TEXTURE_SIZE = 2048;

// log2(S) + 1 levels.
[[nodiscard]] int mip_levels(int S) noexcept;
// The byte offset of level k in an RGBA8 chain of S x S (Godot's layout:
// levels of max(1, S >> j) concatenated); mip_offset(S, mip_levels(S)) is
// the chain's size.
[[nodiscard]] std::size_t mip_offset(int S, int k) noexcept;

// The albedo layer: level 0 (r, g, b, height), box mipmaps. colour_rgb is
// 3 S S bytes, height S S.
[[nodiscard]] std::vector<std::uint8_t> pack_albedo(int S, std::span<const std::uint8_t> colour_rgb,
                                                    std::span<const std::uint8_t> height);
// The normal layer: unit normals renormalised per level, AO folded into the
// length, roughness in alpha. normal_rgb is 3 S S, rough S S, ao S S or
// empty (all 255).
[[nodiscard]] std::vector<std::uint8_t> pack_normal(int S, std::span<const std::uint8_t> normal_rgb,
                                                    std::span<const std::uint8_t> rough,
                                                    std::span<const std::uint8_t> ao);
// One texel of 5.3's fold: the byte of component c (-4096..4096) at AO a.
[[nodiscard]] std::uint8_t fold_byte(std::int64_t c, int ao) noexcept;
// 5.3's unit vector of n (rounded half up), (0, 0, 4096) for n = 0.
[[nodiscard]] std::array<std::int64_t, 3> unit4096(std::int64_t x, std::int64_t y, std::int64_t z) noexcept;

// Wrap-around bilinear upscaling of a 256 x 256 RGBA tile to S x S (S a
// multiple of 256), level 0 only.
[[nodiscard]] std::vector<std::uint8_t> upscale_tile(std::span<const std::uint8_t> rgba256, int S);

// Splits an RGBA buffer into RGB and A.
void split_rgba(std::span<const std::uint8_t> rgba, std::vector<std::uint8_t>& rgb, std::vector<std::uint8_t>& a);

// --- 6 Tint ------------------------------------------------------------------------------

// The default hue weight towards the map's colour (spec 6).
inline constexpr float TINT_K = 0.25f;
inline constexpr float TINT_RHO_MIN = 0.5f;
// Spec 2.0; built 3.0, then 6.0 in the tuning round of 2026-11-28: the scans'
// mean luminance is 2 to 5 times below the map's colours (rho 2.5 for
// grassland, 2.9 for scree, 5.3 for steppe); at 3.0 steppe, marsh and fen
// were clamped and read drab and dark from afar (Paul). At 6.0 none is
// clamped high.
inline constexpr float TINT_RHO_MAX = 6.0f;
// Tuning round (Paul, 2026-11-28: "forest brown from afar, steppe and marsh
// drab grey-brown"): per id hue weight k (TINT_K where not named), ...
// Tune 2 (Paul, 2026-11-29: "make each biome's bias colour less important
// versus the colour of the textures so they blend a bit better"): every k
// halved (was 0.25 default, grassland 0.30, forest 0.55, carr 0.40, marsh
// 0.50, fen and steppe 0.45); the luminance match (rho) and the colour
// map's large-scale variation are unchanged.
inline constexpr std::array<float, GROUND_TYPE_COUNT> TINT_K_BY_ID = {
    0.125f,  // 0 unknown (generated)
    0.15f,   // 1 grassland
    0.275f,  // 2 forest floor
    0.20f,   // 3 carr
    0.25f,   // 4 marsh
    0.225f,  // 5 fen
    0.225f,  // 6 steppe
    0.125f,  // 7 heath
    0.125f,  // 8 moor
    0.125f,  // 9 scree
    0.125f,  // 10 waste
    0.125f,  // 11 rock
    0.125f,  // 12 snow
    0.125f,  // 13 water (generated)
    0.125f,  // 14 shore
    0.125f,  // 15 pale rock
    0.125f,  // 16 brown rock
};
// ... a target colour in place of the map's (0: the map's colour; marsh's
// teal 6AA396 on brown mud reads grey, so a reed green of the same luminance;
// fen's grey-brown 8A8070 a sedge olive 868456 of the same luminance),
// ...
inline constexpr std::array<std::uint32_t, GROUND_TYPE_COUNT> TINT_TARGET_BY_ID = {
    0, 0, 0, 0, 0x86A060, 0x868456, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
// ... and a luminance gain over the target (1: the map's brightness; heath,
// moor, carr and scree (alpine) read 8 to 10 % darker than the map from 22 km under their
// shrubs, trees, shading and the macro's rock part on slopes).
inline constexpr std::array<float, GROUND_TYPE_COUNT> TINT_GAIN_BY_ID = {
    1.0f, 1.0f, 1.0f, 1.08f, 1.0f, 1.0f, 1.0f, 1.25f, 1.20f, 1.08f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
};

// lin of V3D-02 3.3 for a byte.
[[nodiscard]] double lin_byte(std::uint8_t b) noexcept;
// m of 6: the mean of lin(byte) per channel over an RGB buffer.
[[nodiscard]] std::array<double, 3> mean_linear(std::span<const std::uint8_t> rgb);

// --- The placed rock's materials (spec P6-09f 8) ------------------------------------------

// A decoded map after conversion: diffuse and normal RGBA8, rough L8.
struct RockMap {
    int width = 0;
    int height = 0;
    std::span<const std::uint8_t> bytes;
};
struct RockCombined {
    std::vector<std::uint8_t> albedo_rough;  // RGBA8: the diffuse's RGB, the roughness in A
    std::array<double, 3> mean{};            // mean_linear of the diffuse's RGB
};
// std::nullopt when side < 1, a map is not side x side, or a byte count is
// not exactly 4, 1 and 4 x side^2 (diffuse, rough, normal).
[[nodiscard]] std::optional<RockCombined> combine_rock_maps(const RockMap& diffuse, const RockMap& rough,
                                                            const RockMap& normal, int side);

// The colour a real texture of ground id `id` is tinted towards: the target
// of TINT_TARGET_BY_ID, or the map's colour.
[[nodiscard]] std::uint32_t tint_target(int id, std::uint32_t biome_rgb) noexcept;
// 6 with the per id k, target and gain: the linear multiplier
// t / m / macro (the caller sRGB-encodes it); macro: the colour map's mean
// for that id is divided out (macro_mean_lin).
[[nodiscard]] std::array<float, 3> tint_colour(const std::array<double, 3>& mean_lin, std::uint32_t biome_rgb, int id, bool macro);
// Whether rho was clamped.
[[nodiscard]] bool tint_clamped(const std::array<double, 3>& mean_lin, std::uint32_t biome_rgb, int id);

// --- 7.3 Macro colour, 8 rock patches -----------------------------------------------------

// Tuning round of 2026-11-28 (Paul: "from a distance the repetition becomes
// obvious; mountains either show the repeats or blend into one constant
// colour"). 7.3's brightness byte becomes an RGB multiplier in the colour
// map with two parts, mixed by the vertex's rock share:
//  ground: brightness from octaves of 2048, 512 and 128 m (MACRO_GROUND_SPAN)
//          and 24 m (MACRO_SHORT_SPAN, against the texture's repeat grid),
//          and a warm or cool lean over 1 km (MACRO_HUE);
//  rock:   lighter and darker masses (768 m, 128 m) and grain (28 m, against
//          the repeat grid), strata that follow the
//          height (ROCK_STRATA_M and ROCK_STRATA_FINE_M of height, tilted by
//          up to ROCK_STRATA_TILT_M over 1.5 km), lighter talus below
//          ROCK_SLOPE_KNEE and darker steep faces (ROCK_SPAN), and a rust or
//          grey lean over 768 m (ROCK_HUE).
inline constexpr std::int32_t MACRO_GROUND_SPAN = 40;
inline constexpr std::int32_t MACRO_SHORT_SPAN = 14;
inline constexpr std::int32_t MACRO_HUE = 18;
inline constexpr std::int32_t ROCK_SPAN = 110;
inline constexpr std::int32_t ROCK_HUE = 40;
inline constexpr std::int32_t ROCK_STRATA_M = 36;
inline constexpr std::int32_t ROCK_STRATA_FINE_M = 11;
inline constexpr std::int32_t ROCK_STRATA_TILT_M = 40;
inline constexpr std::int32_t ROCK_SLOPE_KNEE = 1100;  // tan per mille (48 degrees)
// The means of the ground and rock bytes (green channel), divided out of the
// tints so a type keeps its mean (6); U76 measures them.
inline constexpr std::int32_t MACRO_MID = 228;
inline constexpr std::int32_t ROCK_MID = 189;
// Spec 6000; tuned to 8000 (U75): at 6000 rock 11 covered 35 to 41 per cent
// of a 16 km square on seeds 42 and 7, at 8000 48 and 53.
inline constexpr std::int32_t ROCK_PATCH_T = 8000;

// One vertex of the colour map: position (m from the map's corner), height
// (mm), slope (tan per mille) and its control word.
struct MacroPoint {
    std::int64_t xm = 0;
    std::int64_t zm = 0;
    std::int64_t h_mm = 0;
    std::int64_t slope_pm = 0;
    std::uint32_t control = 0;
};

// Ids whose vertices take the macro colour: every land and shore id but snow
// (12) and water (13), as base.
[[nodiscard]] constexpr bool macro_base(std::uint32_t base) noexcept { return base <= 16 && base != 12 && base != 13; }
// The rock share of a control word, 0 to 255: the base's (255 less a non-rock
// overlay's blend) when the base is rock (11, 15, 16), else a rock overlay's
// blend.
[[nodiscard]] std::uint32_t rock_share(std::uint32_t control) noexcept;
// The weight of the rock part of the macro colour, 0 to 255: the larger of
// the rock share and, on upland bases (heath 7, moor 8, scree 9, waste 10),
// UPLAND_SCREE on scree and a ramp from UPLAND_SLOPE_LO to UPLAND_SLOPE_HI
// (tan per mille) elsewhere, so mountain flanks show masses and strata too.
[[nodiscard]] std::uint32_t macro_rock_weight(std::uint32_t control, std::int64_t slope_pm) noexcept;
inline constexpr std::int64_t UPLAND_SCREE = 200;
inline constexpr std::int64_t UPLAND_SLOPE_LO = 100;
inline constexpr std::int64_t UPLAND_SLOPE_HI = 600;
// The slope (tan per mille) from the heights (mm) of the four neighbours at
// spacing s (m).
[[nodiscard]] std::int64_t slope_pm(std::int64_t hl, std::int64_t hr, std::int64_t hu, std::int64_t hd, int s) noexcept;
// The macro multiplier (R, G, B) of a vertex; (255, 255, 255) when its base
// is not macro_base.
[[nodiscard]] std::array<std::uint8_t, 3> macro_rgb(std::uint64_t seed, const MacroPoint& p) noexcept;
// The linear mean that tint_colour divides out for id: lin(MACRO_MID) on the
// ground ids, lin(ROCK_MID) on the rock ids, 1 on snow and water.
[[nodiscard]] double macro_mean_lin(int id) noexcept;
[[nodiscard]] std::uint8_t rock_patch(std::uint64_t seed, std::int64_t xm, std::int64_t zm) noexcept;
// (rgb * mb + 127) / 255 per channel, alpha unchanged.
[[nodiscard]] std::uint8_t macro_scale(std::uint8_t c, std::uint8_t mb) noexcept;

// 8 at coarse cells: every land cell's rock_variant becomes
// rock_patch(seed, 16 x, 16 y).
void apply_rock_patches(const Layout& layout, GroundCells& cells, std::uint64_t seed);
// 7.3 on a coarse colour map (RGBA, n n) by the control's base, heights from
// the elevation (dm) at 16 m spacing.
void apply_macro_coarse(const Layout& layout, std::span<const std::uint32_t> control, std::span<const std::int16_t> elevation,
                        std::span<std::uint8_t> colours, std::uint64_t seed);

// --- Options (10.1) ----------------------------------------------------------------------

enum class TextureCompress : std::uint8_t { bc3, bc7, none };
[[nodiscard]] std::optional<bool> parse_textures(std::string_view v);  // real: true
[[nodiscard]] std::optional<int> parse_texture_size(std::string_view v);
[[nodiscard]] std::optional<TextureCompress> parse_texture_compress(std::string_view v);
[[nodiscard]] const char* compress_name(TextureCompress c) noexcept;
inline constexpr const char* TEXTURES_REFUSAL = ": real or generated";
inline constexpr const char* TEXTURE_SIZE_REFUSAL = ": 2048 or 1024";
inline constexpr const char* TEXTURE_COMPRESS_REFUSAL = ": bc3, bc7 or none";
// The default of --texture-compress (5.4).
inline constexpr TextureCompress DEFAULT_TEXTURE_COMPRESS = TextureCompress::bc3;

}  // namespace unmapped::terrain
