#pragma once

// Corrupted woods of the 3D terrain preview (spec V3D-09 section 7).
//
// Plain C++, no Godot types: what the history records at a year Y that
// counts as evil, read through worldgen's public history and marker API as
// V3D-05 does (7.2, `corruption_facts`), the sources and their strengths
// (`corruption_sources`, a pure function of the facts), the per-cell grid
// with the nearest source (7.3), the per-instance c_eff and the effects with
// their keyed draws (7.4), the colour-map multiply, and the texts of the
// status line and the info click (9). TerrainPreview
// (terrain_preview_corruption.cpp) runs the load and the grid on a worker;
// the unit tests (gdext/tests/corruption_test.cpp) use this file without
// Godot.
//
// Integer arithmetic only, on V3D-02's mix64; nothing reaches a world file
// (the preview opens world.db read-only).

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "terrain/markers3d.hpp"
#include "terrain/moods.hpp"
#include "terrain/species.hpp"
#include "terrain/terrain_data.hpp"
#include "terrain/vegetation.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/markers.hpp"

namespace unmapped::terrain {

// --- 7.4 Effects --------------------------------------------------------------------

// The effects' row numbers e of 7.4, the keys of their draws.
inline constexpr int CORRUPT_DEAD = 1;        // living tree becomes dead
inline constexpr int CORRUPT_DEAD_MODEL = 2;  // which dead model
inline constexpr int CORRUPT_SHRUB = 3;       // shrub drawn
inline constexpr int CORRUPT_DRY = 4;         // grass c0 drawn as dry c1
inline constexpr int CORRUPT_BARE = 5;        // bare patches (no draw: a threshold)
inline constexpr int CORRUPT_FLOWER = 6;      // flowers c6 kept
inline constexpr int CORRUPT_COLOUR = 7;      // ground colour map (no draw)
inline constexpr std::uint64_t CORRUPT_KEY = 0x636F727275707421ull;  // "corrupt!"

// 7.4: r = (uint32(mix64(h ^ CORRUPT_KEY ^ e)) * 1000) >> 32, per mille
// (the low 32 bits of the mix, as the spec writes it); a yes/no effect is
// true when r is below its share.
[[nodiscard]] std::uint32_t corruption_draw(std::uint64_t h, int e) noexcept;
// Row 1: 0 below 100, else min(950, (c - 100) * 950 / 420) (spec 7.4: / 700;
// V3D-09 tuning round, so that a 0.5 source kills 60 % at its core, A8).
[[nodiscard]] int corruption_dead_share(int c) noexcept;
// Row 3: 1000 - c * 7 / 10.
[[nodiscard]] int corruption_shrub_keep(int c) noexcept;
// Row 4: min(1000, c * 3 / 2).
[[nodiscard]] int corruption_dry_share(int c) noexcept;
// Row 5: min(750, c * 3 / 4), added to cover_patch's bare threshold (c / 4
// before tune 2: bare patches did not show at a blight's core).
[[nodiscard]] int corruption_bare_raise(int c) noexcept;
// Row 6: max(0, 1000 - c * 5).
[[nodiscard]] int corruption_flower_keep(int c) noexcept;
// Row 7: per mille factors (1000 - 420s/1000, 1000 - 420s/1000, 1000 -
// 300s/1000) with s = min(1000, 2c): darker and a little cooler (greyer),
// full from c 500 (a strong source's core). Tune 2 (Paul: corrupted
// ground barely differed); was (180, 220, 240) x c / 1000. Also multiplies
// the colour of ground cover at its tile (cover_buffer).
[[nodiscard]] std::array<int, 3> corruption_colour_factor(int c) noexcept;

// 7.3: c_eff = clamp(c + (int((S >> 40) & 0xFF) - 128) * 150 / 128, 0, 1000)
// for c > 0, else 0. S is the stand's 64-bit site hash, of which V3D-08's
// Instance::stand keeps the upper 32 bits (S >> 32), so (S >> 40) & 0xFF is
// (stand >> 8) & 0xFF.
[[nodiscard]] int corruption_c_eff(int c, std::uint32_t stand) noexcept;

// --- 7.2 Sources --------------------------------------------------------------------

// What the history records at year Y, read through the public API (one
// pass; corruption_sources turns it into sources). Every list ascending by
// its id.
struct CorruptionFacts {
    std::int64_t year = 0;
    struct Lair {  // an open lair (site kind 1) at Y
        std::int64_t site = 0, x = 0, y = 0;
        std::int64_t monster = 0;  // 0: none
        bool alive = false, awake = false;
        std::int64_t wake = 1;     // the monster kind's wake (1 wild, 2 dead, 3 deep)
        std::string site_name, monster_name, kind_name;
    };
    struct Roamer {  // a living monster with no open lair, at its born event's place
        std::int64_t monster = 0, x = 0, y = 0;
        std::string name;
    };
    struct Blight {  // an event blight of year <= Y
        std::int64_t event = 0, year = 0, x = 0, y = 0;
    };
    struct HoldLost {  // an event hold_lost of year <= Y
        std::int64_t event = 0, year = 0, x = 0, y = 0;
        std::int64_t monster = 0;  // its monster participant, 0 none
        bool alive = false;        // that monster alive at Y
        std::int64_t died = -1;    // its death year, -1 unknown
    };
    struct Ruin {  // a settlement ruined at Y with ending 2 (overrun) or 3 (plague)
        std::int64_t settlement = 0, ending = 0, ruined_year = 0, x = 0, y = 0;
        std::string name;
    };
    struct EvilLand {  // a region held at Y by a civilization of a race of camp 2
        std::int64_t region = 0, civ = 0;
        std::string civ_name, race_plural;
    };
    std::vector<Lair> lairs;
    std::vector<Roamer> roamers;
    std::vector<Blight> blights;
    std::vector<HoldLost> holds;
    std::vector<Ruin> ruins;
    std::vector<EvilLand> lands;
};

// 7.2 at year Y (0 <= Y <= E; FatalError from the timeline otherwise). An
// event without a place (MarkerIndex::event_place) is left out.
[[nodiscard]] CorruptionFacts corruption_facts(const worldgen::history::LoadedHistory& history,
                                               const worldgen::inspect::MarkerIndex& index, std::int64_t year);

struct CorruptionSource {
    int row = 0;           // 1 to 10, the row of 7.2
    std::int64_t id = 0;   // site, monster, event, settlement or region id
    int x = 0;             // cell (rows 1 to 9)
    int y = 0;
    int s = 0;             // strength at Y, per mille (> 0)
    int r0 = 0;            // full radius, m (0 for row 10)
    int r1 = 0;            // end radius, m
    std::string text;      // the info click's source text (9)
};
// The radii of 7.2 by row (index row - 1).
inline constexpr std::array<std::array<int, 2>, 10> SOURCE_RADII = {
    {{200, 1200}, {150, 800}, {300, 1600}, {100, 400}, {150, 800}, {400, 2000}, {300, 1500}, {150, 600}, {100, 400}, {0, 0}}};
// 7.2: the sources with s(Y) > 0, in table order, then ascending id (the
// visiting order of 7.3).
[[nodiscard]] std::vector<CorruptionSource> corruption_sources(const CorruptionFacts& facts);

// Load the history and the marker index and the sources at the shown year
// (min(year, E), or E). Never throws for a bad file; no history:
// status none. With first_year, also the first year with any source
// (first_year_out, -1 when none in 0 to E).
struct CorruptionLoad {
    MarkerStatus status = MarkerStatus::none;
    std::string code;
    std::string message;
    std::int64_t end_year = -1;
    std::int64_t year = -1;
    std::vector<CorruptionSource> sources;
    std::int64_t first_year = -1;
    std::uint64_t usec = 0;
};
// V3D-14 6.1: with fairy, also the fairy stand-in's facts at the same year
// from the same load (left empty when the load fails).
[[nodiscard]] CorruptionLoad load_corruption(const worldgen::db::WorldReader& reader, std::optional<std::int64_t> year,
                                             bool first_year = false, FairyFacts* fairy = nullptr);
// The first year in 0 to E with any source, -1 when none.
[[nodiscard]] std::int64_t first_corruption_year(const worldgen::history::LoadedHistory& history,
                                                 const worldgen::inspect::MarkerIndex& index);

// --- 7.3 The grid --------------------------------------------------------------------

struct CorruptionGrid {
    int n = 0;
    std::vector<std::uint16_t> c;        // per mille, n * n
    std::vector<std::int32_t> nearest;   // index into the sources of the maximum, -1 where c is 0
};
// (The distance uses ground.hpp's isqrt64.)
// fall(d) of 7.3, per mille.
[[nodiscard]] int corruption_fall(std::int64_t d, int r0, int r1) noexcept;
// 7.3 over n x n cells of 16 m. region: the region layer (n * n, empty:
// row 10 gives nothing). Sources in the order given (corruption_sources'
// order); only cells within r1 of a point source are visited; ties to the
// earlier source.
[[nodiscard]] CorruptionGrid corruption_grid(int n, std::span<const CorruptionSource> sources,
                                             std::span<const std::uint16_t> region);

struct CorruptionStats {
    std::uint64_t above_300 = 0;  // cells with c > 300
    int largest = 0;
    std::int64_t largest_cell = -1;  // ties the lowest index; -1 when all 0
};
[[nodiscard]] CorruptionStats corruption_stats(const CorruptionGrid& grid);
// --at-corruption: the cell of largest c (ties the lowest index), nullopt
// when all 0.
[[nodiscard]] std::optional<std::array<int, 2>> corruption_peak(const CorruptionGrid& grid);
// --at-corruption (V3D-09 tuning round): the strongest point source sits
// often on bare rock (seed 42 at 1024: a lair on an alpine peak), where no
// tree shows what corruption does. So the start is the point source (rows 1
// to 9) with s >= AT_CORRUPTION_MIN_S whose disc of radius r0 holds the most
// tree candidates (V3D-02 kinds 0 and 1; ties the earlier source in 7.3's
// order); nullopt when no such source has a tree (the caller falls back to
// corruption_peak).
inline constexpr int AT_CORRUPTION_MIN_S = 300;
struct WoodedSource {
    std::size_t index = 0;  // into the sources
    int trees = 0;          // tree candidates within r0
};
[[nodiscard]] std::optional<WoodedSource> corruption_wooded_source(const VegetationInputs& in,
                                                                   std::span<const CorruptionSource> sources);
// "0.62": c per mille as a fraction, two decimals (truncated).
[[nodiscard]] std::string corruption_fraction(int c);
// 9: "corruption: <k> sources at year <Y>, <a> km2 above 0.3, largest <c>
// at <name>" (a to one decimal; name the source text of the largest cell's
// nearest source); "corruption: off"; "corruption: none (no history)".
[[nodiscard]] std::string corruption_status_line(std::span<const CorruptionSource> sources, std::int64_t year,
                                                 const CorruptionGrid& grid);
inline constexpr const char* CORRUPTION_OFF_STATUS = "corruption: off";
inline constexpr const char* CORRUPTION_NONE_STATUS = "corruption: none (no history)";

// 7.4 row 7: multiply the colour map at its land cells (pixel i is cell i;
// `channels` bytes per pixel, the first three RGB; land non-zero where the
// map is land, empty: every cell), rounded: (v f + 500) / 1000. Lakes,
// rivers and sea are left to the caller's mask.
void corrupt_colours(std::span<std::uint8_t> pixels, int channels, std::span<const std::uint16_t> c,
                     std::span<const std::uint8_t> land);

// --- 9 The info click ------------------------------------------------------------------

struct ModelInfo {
    int slot = -1;
    int variant = 0;
    const ModelAsset* asset = nullptr;  // the variant's asset, null: a placeholder
    int c_eff = 0;
    const CorruptionSource* source = nullptr;  // the instance cell's nearest source
    float X = 0.0f;  // the instance
    float Z = 0.0f;
    bool corrupted = false;  // dead by corruption (SpeciesPick::corrupted)
};
// `<species> (<variant name>), asset <name>; "<title>" by <author>, <licence
// id>` (CC0: `<source>, CC0-1.0`; WOODLAND: `WOODLAND shape, author's
// statement; CC0 textures`), then `; corruption 0.62 from <source text>,
// <D> m <bearing>` (a row 10 source: no distance) or `; corruption 0`, then
// for a dead tree or stump `; natural dead` or `; dead by corruption`.
[[nodiscard]] std::string model_info_text(const ModelInfo& info, const Layout& layout);

}  // namespace unmapped::terrain
