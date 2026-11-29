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
extern const std::array<TextureSlot, GROUND_TYPE_COUNT> TEXTURE_SLOTS;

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

inline constexpr float TINT_K = 0.25f;
inline constexpr float TINT_RHO_MIN = 0.5f;
// Spec 2.0; built 3.0: the scans' mean luminance is 2 to 5 times below the
// map's colours (rho 2.5 for grassland, 2.9 for scree, 5.3 for steppe), so at
// 2.0 eleven of fifteen types were clamped and the far view lost the map's
// brightness (Q-V3D-07-2); at 3.0 only marsh, fen and steppe are.
inline constexpr float TINT_RHO_MAX = 3.0f;

// lin of V3D-02 3.3 for a byte.
[[nodiscard]] double lin_byte(std::uint8_t b) noexcept;
// m of 6: the mean of lin(byte) per channel over an RGB buffer.
[[nodiscard]] std::array<double, 3> mean_linear(std::span<const std::uint8_t> rgb);
// 6: the linear multiplier t / m / macro (the caller sRGB-encodes it).
[[nodiscard]] std::array<float, 3> tint_colour(const std::array<double, 3>& mean_lin, std::uint32_t biome_rgb, bool macro);
// Whether rho was clamped.
[[nodiscard]] bool tint_clamped(const std::array<double, 3>& mean_lin, std::uint32_t biome_rgb);

// --- 7.3 Macro brightness, 8 rock patches -------------------------------------------------

inline constexpr std::int32_t MACRO_SPAN = 20;
inline constexpr std::int32_t MACRO_MID = 245;
// Spec 6000; tuned to 8000 (U75): at 6000 rock 11 covered 35 to 41 per cent
// of a 16 km square on seeds 42 and 7, at 8000 48 and 53.
inline constexpr std::int32_t ROCK_PATCH_T = 8000;

[[nodiscard]] std::uint8_t macro_byte(std::uint64_t seed, std::int64_t xm, std::int64_t zm) noexcept;
[[nodiscard]] std::uint8_t rock_patch(std::uint64_t seed, std::int64_t xm, std::int64_t zm) noexcept;
// Ids whose vertices take the macro (0 to 10, 14).
[[nodiscard]] constexpr bool macro_base(std::uint32_t base) noexcept { return base <= 10 || base == 14; }
// (rgb * mb + 127) / 255 per channel, alpha unchanged.
[[nodiscard]] std::uint8_t macro_scale(std::uint8_t c, std::uint8_t mb) noexcept;

// 8 at coarse cells: every land cell's rock_variant becomes
// rock_patch(seed, 16 x, 16 y).
void apply_rock_patches(const Layout& layout, GroundCells& cells, std::uint64_t seed);
// 7.3 on a coarse colour map (RGBA, n n) by the control's base.
void apply_macro_coarse(const Layout& layout, std::span<const std::uint32_t> control, std::span<std::uint8_t> colours,
                        std::uint64_t seed);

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
