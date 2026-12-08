#pragma once

// V3D-11a the prop room (spec docs/specs/v3d-11a-prop-room.md): the plain-C++
// core, no Godot types, so gdext-terrain-tests can test it.
//
//   - the class rule of 2.4 and the layout of 3.2 (tables and the furniture row);
//   - the grab choice of 4.3 (nearest box within reach, else the aim ray);
//   - the LOD cycle of 4.6, the mass rule of 4.2, the release velocity of 4.5;
//   - the label text of 3.3, the options of 5.1 and the summary line of 5.4.
//
// Units are metres; x along the room's long side, z across it, y up (Godot's
// axes). Nothing here reaches a world file.

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "terrain/vr_move.hpp"

namespace unmapped::props {

using terrain::VrVec3;

// --- 3. The room --------------------------------------------------------------------------
inline constexpr double ROOM_X = 16.0;          // the long side
inline constexpr double ROOM_Z = 12.0;
inline constexpr double TABLE_HEIGHT = 0.9;
inline constexpr double TABLE_DEPTH = 0.8;
inline constexpr double TABLE_MAX_LENGTH = 2.4; // a table holds props up to this length
inline constexpr double TABLE_END = 0.25;       // from a table's end to its first prop's box
inline constexpr double TABLE_GAP = 0.3;        // between tables in a row
inline constexpr double TABLE_ROW_Z = -4.8;     // the first row's centre line (the tables' side, -Z)
inline constexpr double TABLE_ROW_STEP = 1.6;   // a further row towards the centre
inline constexpr double TABLE_PITCH = 0.5;      // 3.2: centre to centre on a table
inline constexpr double TABLE_CLEAR = 0.1;      // at least this between two boxes on a table
inline constexpr double FLOOR_PITCH = 1.5;      // 3.2: centre to centre along the furniture row
inline constexpr double FLOOR_CLEAR = 0.5;      // at least this between two furniture boxes
inline constexpr double FLOOR_ROW_Z = 4.4;      // the furniture row's centre line (+Z)
inline constexpr double FLOOR_ROW_STEP = 2.2;   // a further row towards the centre
inline constexpr double ROW_X_MIN = -7.6;       // rows run from here ...
inline constexpr double ROW_X_MAX = 7.6;        // ... to here
inline constexpr double SMALL_LONGEST = 0.6;    // 2.4: longest side under this is small

enum class PropClass { small, held, furniture };

[[nodiscard]] const char* class_name(PropClass c) noexcept;
[[nodiscard]] std::optional<PropClass> parse_class(const std::string& text) noexcept;
// 2.4: the file's class when given, else small below SMALL_LONGEST, else furniture.
[[nodiscard]] PropClass class_of(const std::optional<PropClass>& given, double longest_side) noexcept;

struct PropSpec {
    std::string name;
    double width = 0.1;   // the box along x
    double depth = 0.1;   // along z
    PropClass cls = PropClass::small;
    bool held = false;
    bool reference = false;
};

// Whether a prop stands on a table (3.2: small or held; deviation of the
// as-built reading: a reference of class furniture stands at the end of the
// furniture row, so it is compared with the props of its size).
[[nodiscard]] bool on_table(const PropSpec& p) noexcept;

struct Place {
    double x = 0.0;           // the box's centre
    double z = 0.0;
    double surface = 0.0;     // the height the box's bottom rests on (0 floor, TABLE_HEIGHT table)
    int table = -1;           // index into Layout::tables, -1 on the floor
};
struct Table {
    double x0 = 0.0;
    double x1 = 0.0;
    double z = 0.0;           // centre line; depth TABLE_DEPTH
    bool reference = false;
};
struct Layout {
    std::vector<Place> places;   // in the input's order
    std::vector<Table> tables;
};
// 3.2: table props in name order on tables along -Z, references on tables
// of their own after them; furniture in name order along +Z, references
// last. Rows wrap towards the centre when longer than the room.
[[nodiscard]] Layout layout_room(const std::vector<PropSpec>& props);

// --- 4.3 The grab choice --------------------------------------------------------------------
inline constexpr double GRAB_REACH = 0.12;
inline constexpr double GRAB_RAY = 6.0;

struct Box {
    VrVec3 min;
    VrVec3 max;
};
// The distance from p to the box (0 inside).
[[nodiscard]] double box_distance(const Box& b, const VrVec3& p) noexcept;
// The ray's entry distance into the box (0 when it starts inside), or
// nullopt when it misses. dir need not be normalised; t is in its units.
[[nodiscard]] std::optional<double> ray_box(const Box& b, const VrVec3& origin, const VrVec3& dir) noexcept;

struct GrabChoice {
    int index = -1;           // into the candidates, -1 none
    bool far = false;         // taken along the ray
    double distance = 0.0;    // to the hand, or along the ray
};
// The nearest box within reach of hand (ties, such as the hand inside two
// boxes, by the distance to the box's centre); else the nearest box the
// ray hits within ray_max (dir normalised).
[[nodiscard]] GrabChoice choose_grab(const std::vector<Box>& boxes, const VrVec3& hand, const VrVec3& ray_origin, const VrVec3& ray_dir,
                                     double reach = GRAB_REACH, double ray_max = GRAB_RAY);

// --- 4.6, 4.2, 4.5 ---------------------------------------------------------------------------
// LOD0, LOD1, LOD2, LOD0 (levels: how many the prop has, at least 1).
[[nodiscard]] int next_lod(int current, int levels) noexcept;

inline constexpr double DENSITY = 400.0;  // kg/m3
inline constexpr double MASS_MIN = 0.1;
inline constexpr double MASS_MAX = 80.0;
[[nodiscard]] double prop_mass(double x, double y, double z) noexcept;

// The hand's velocities of the last frames; the release uses their mean.
inline constexpr std::size_t VELOCITY_FRAMES = 5;
class VelocityWindow {
public:
    void push(const VrVec3& linear, const VrVec3& angular);
    void clear() noexcept { count_ = 0; next_ = 0; }
    [[nodiscard]] std::size_t size() const noexcept { return count_; }
    [[nodiscard]] VrVec3 linear() const noexcept;   // (0,0,0) when empty
    [[nodiscard]] VrVec3 angular() const noexcept;

private:
    std::array<VrVec3, VELOCITY_FRAMES> lin_{};
    std::array<VrVec3, VELOCITY_FRAMES> ang_{};
    std::size_t count_ = 0;
    std::size_t next_ = 0;
};

// B or Y held this long puts every prop back (4.6).
inline constexpr double RESET_HOLD_S = 1.0;

// --- 3.3 The label ---------------------------------------------------------------------------
// "<name>\n<triangles> triangles LOD<k>[\nreference]"; triangles < 0: "? triangles".
[[nodiscard]] std::string label_text(const std::string& name, long triangles, int lod, bool reference);

// --- 5.1 Options -----------------------------------------------------------------------------
struct PropRoomOptions {
    std::string folder;               // the prop folder (absolute)
    std::vector<std::string> refs;    // --refs <dir>, repeatable
    bool vr = false;
    std::string screenshot;           // --screenshot <png>
    std::optional<std::array<double, 3>> at;       // --at x y z
    std::optional<std::array<double, 3>> look_at;  // --look-at x y z
    bool check = false;               // --check (the folder is the check's scratch folder)
    std::vector<std::string> errors;  // refusals, each a line; the run stops (exit 2)
};
[[nodiscard]] PropRoomOptions parse_prop_room_options(const std::vector<std::string>& args);

// --- 5.4 The summary line --------------------------------------------------------------------
struct PropsSummary {
    int props = 0;
    int refs = 0;
    int failed = 0;
    int grabs = 0;
    std::vector<double> frame_s;   // frame intervals in seconds
    std::string runtime;
};
// fps_avg: frames over their total time; fps_p1: the 1 % low (1 / the 99th
// percentile interval). One decimal each; 0.0 with no frames.
[[nodiscard]] std::string props_summary_line(const PropsSummary& s);

}  // namespace unmapped::props
