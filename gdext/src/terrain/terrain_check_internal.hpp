#pragma once

// Shared by the terrain check's files: terrain_check.cpp (V3D-01 T1 to
// T8), terrain_check_ground.cpp (V3D-02 T3 default mode, T9 to T16) and
// terrain_check_near.cpp (V3D-03 T17 to T24).

#include <memory>

#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

namespace unmapped {

class TerrainPreview;
struct TerrainCheckOptions;
class TerrainCheckRun;

struct TerrainChecker {
    bool all = true;
    void check(bool ok, const godot::String& what) {
        all = all && ok;
        godot::UtilityFunctions::print(godot::String(ok ? "  ok    " : "  FAIL  ") + what);
    }
    static void info(const godot::String& text) { godot::UtilityFunctions::print("UNMAPPED-TERRAIN-CHECK: " + text); }
};

// V3D-02: the default mode's colours (T3), textures (T9), control (T10),
// mesh assets (T11), instances (T12), placement (T13), sea (T14) and
// status (T15). Run before T16, which reopens the world.
void run_ground_checks(TerrainPreview& preview, const TerrainCheckOptions& options, TerrainChecker& c);

// V3D-02 T16: keys G and T. Reopens the world (twice, ending in the mode it
// started in).
void run_key_checks(TerrainPreview& preview, const TerrainCheckOptions& options, TerrainChecker& c);

// V3D-03: T17 at once, and for a run with vegetation in a Terrain3D node
// the path of 11.2 (T18 to T24) as a run over frames that takes over c's
// result; null when there is no path to fly.
std::unique_ptr<TerrainCheckRun> start_near_check(TerrainPreview& preview, const TerrainCheckOptions& options,
                                                  TerrainChecker& c);

// V3D-05: T31 to T37 and T39 (terrain_check_markers.cpp).
void run_marker_checks(TerrainPreview& preview, const TerrainCheckOptions& options, TerrainChecker& c);

// V3D-06 (terrain_check_detail.cpp): a run without --ground-detail off
// --no-boulders checks T41 to T53 in place of V3D-01 T1 to T8 and V3D-02's
// checks, which pin the 16 m ground.
bool detail_run(const TerrainPreview& preview);
void run_detail_checks(TerrainPreview& preview, const TerrainCheckOptions& options, TerrainChecker& c);
// V3D-07 (terrain_check_textures.cpp): T54 to T59, T61, T62 in every detail
// run; T60 (keys K and L, two reopens) in the default run only.
void run_texture_checks(TerrainPreview& preview, const TerrainCheckOptions& options, TerrainChecker& c);
void run_texture_key_checks(TerrainPreview& preview, const TerrainCheckOptions& options, TerrainChecker& c);
// V3D-08 (terrain_check_models.cpp): a detail run with real models or
// ground cover checks T63 to T74 over frames in place of the near path.
bool models_run(const TerrainPreview& preview);
std::unique_ptr<TerrainCheckRun> start_model_check(TerrainPreview& preview, const TerrainCheckOptions& options,
                                                   TerrainChecker& c);
// V3D-09 T92 (terrain_check_species.cpp): key X, one synchronous reopen.
void run_corruption_key_check(TerrainPreview& preview, TerrainChecker& c);
// V3D-15 r4: T287, walking across the tops of large rocks (terrain_check_walk_rocks.cpp).
void run_walk_rock_check(TerrainPreview& preview, TerrainChecker& c, double x0, double z0);
// V3D-15 r5: T288 stumps and logs to stand on, T289 thin wood that does not block (terrain_check_walk_wood.cpp).
void run_walk_wood_check(TerrainPreview& preview, TerrainChecker& c, double x0, double z0);
// A run that checks the markers alone (--year or --at-marker): the checks of
// V3D-01 to V3D-04 are left to the other runs.
bool markers_only_run(const TerrainPreview& preview);
// V3D-11 relief preview (terrain_check_relief.cpp): a run with --relief other
// than 1 checks T110 alone; the other checks pin the k = 1 heights.
bool relief_run(const TerrainPreview& preview);
// V3D-13 13a (terrain_check_relief.cpp): in every water run, the water and
// field hashes (T139, T143); with the rock relief on T138, T142, T143, T144.
void run_rock_checks(TerrainPreview& preview, const TerrainCheckOptions& options, TerrainChecker& c);
void run_relief_check(TerrainPreview& preview, const TerrainCheckOptions& options, TerrainChecker& c);
// V3D-13 13b (terrain_check_crags.cpp): in every water run, placed rock's T140 to T143.
void run_crag_checks(TerrainPreview& preview, const TerrainCheckOptions& options, TerrainChecker& c);
// V3D-13 4.10 (terrain_check_alpine.cpp): in every water run, T160.
void run_alpine_checks(TerrainPreview& preview, TerrainChecker& c);
// V3D-12 part 2 (terrain_check_water.cpp): a run with this stage's water and
// ground detail checks T115 to T118 and T121 to T123 alone (the other checks
// pin V3D-11's uncarved ground); every --look-v3d11 water run checks T120.
bool water_run(const TerrainPreview& preview);
void run_water_checks(TerrainPreview& preview, const TerrainCheckOptions& options, TerrainChecker& c);
void run_water_v3d11_check(TerrainPreview& preview, TerrainChecker& c);
// V3D-15 (terrain_check_walk.cpp): a run with --walk-check checks T250 to T253 alone.
bool walk_check_run(const TerrainPreview& preview);
void run_walk_checks(TerrainPreview& preview, TerrainChecker& c);
void run_water_edge_check(TerrainPreview& preview, const TerrainCheckOptions& options, TerrainChecker& c);  // T135

// V3D-14 part 1 (terrain_check_atmosphere.cpp): a run with --time or
// --look-v3d13 checks T179 (with --look-v3d13 all) or T180, T181 and T195.
bool atmosphere_run(const TerrainPreview& preview);
void run_atmosphere_checks(TerrainPreview& preview, TerrainChecker& c);
// V3D-14 part 3 (terrain_check_wind.cpp): T190, T260, T262 to T264, T266 in
// every atmosphere run; T188 in the real-model run.
void run_wind_checks(TerrainPreview& preview, TerrainChecker& c);
void run_wind_model_checks(TerrainPreview& preview, TerrainChecker& c);

}  // namespace unmapped
