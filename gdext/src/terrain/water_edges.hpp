#pragma once

// V3D-12 r10 (headset feedback 6): no water mesh boundary edge is visible.
//
// Every boundary edge of the drawn LOD 0 water (an edge with one triangle
// only, over all the meshes together, so the seams between tiles do not
// count) must, at every sample along it, either lie under the drawn ground,
// or have alpha 0 (COLOR.a, at most EDGE_ALPHA_ZERO), or coincide with
// another water surface (a triangle not touching the edge, just outside it,
// within EDGE_MEET_M in height and with some alpha). Plain C++: the terrain
// check (T135) feeds it the meshes the scene drew; the unit tests feed it
// small meshes.

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

namespace unmapped::terrain {

inline constexpr float EDGE_ALPHA_ZERO = 0.02f;
inline constexpr float EDGE_UNDER_M = 0.01f;   // under the ground: at most this above it
inline constexpr float EDGE_MEET_M = 0.03f;    // another surface within this height
inline constexpr float EDGE_OUT_M = 0.05f;     // how far outside the edge the other surface is looked for

enum class EdgeMeshKind : std::uint8_t { inland = 0, pool = 1, ribbon = 2, sheet = 3 };
inline constexpr int EDGE_MESH_KINDS = 4;

struct EdgeMesh {
    EdgeMeshKind kind = EdgeMeshKind::inland;
    std::vector<float> positions;  // x, y, z
    std::vector<float> alpha;
    std::vector<std::uint32_t> indices;
};

struct EdgeViolation {
    EdgeMeshKind kind = EdgeMeshKind::inland;
    float x = 0.0f;  // the worst sample
    float z = 0.0f;
    float y = 0.0f;
    float alpha = 0.0f;
    float above = 0.0f;  // over the ground there, m
    float length = 0.0f;
    std::array<float, 2> end_alpha{};  // at the edge's two ends
    std::array<float, 2> end_above{};  // over the ground at its two ends
};

struct EdgeReport {
    std::int64_t boundary = 0;  // boundary edges in all
    std::int64_t triangles = 0;
    std::vector<EdgeViolation> bad;
};

using EdgeGroundFn = std::function<float(float, float)>;
[[nodiscard]] EdgeReport water_edge_report(std::span<const EdgeMesh> meshes, const EdgeGroundFn& ground);
[[nodiscard]] const char* edge_mesh_kind_word(EdgeMeshKind k) noexcept;

}  // namespace unmapped::terrain
