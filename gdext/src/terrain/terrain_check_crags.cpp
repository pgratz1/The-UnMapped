// V3D-13 part 13b: placed rock in the terrain check (spec
// docs/specs/v3d-13-mountains.md 8.2, as r5's 5.0 builds it). In every water
// run with the rock relief: T140 (the list equals the check's own, every
// piece on rock ground and below its corners' ground, the live nodes hold
// the list's pieces with 5.0 item 5's LOD settings), T141 (with trees: no
// trunk inside a footprint), T142 (the crag list's hash, which the CMake
// check compares between relief 0.4 and 0.6) and T143 (the status lines).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include <godot_cpp/variant/utility_functions.hpp>

#include "terrain/crags.hpp"
#include "terrain/detail.hpp"
#include "terrain/rock_footprint.hpp"
#include "terrain/rock_relief.hpp"
#include "terrain/terrain_check.hpp"
#include "terrain/terrain_check_internal.hpp"
#include "terrain/terrain_data.hpp"
#include "terrain/terrain_preview.hpp"
#include "terrain/vegetation.hpp"

namespace unmapped {

namespace {

godot::String hex16(std::uint64_t v) {
    char buffer[24];
    std::snprintf(buffer, sizeof buffer, "%016llx", static_cast<unsigned long long>(v));
    return godot::String(buffer);
}
std::uint64_t fnv(const void* p, std::size_t n, std::uint64_t h) {
    const auto* b = static_cast<const unsigned char*>(p);
    for (std::size_t i = 0; i < n; ++i) {
        h = (h ^ b[i]) * 1099511628211ull;
    }
    return h;
}
godot::String num(std::uint64_t v) { return godot::String::num_int64(static_cast<int64_t>(v)); }
godot::String text(const std::string& t) { return godot::String::utf8(t.c_str(), static_cast<int64_t>(t.size())); }

}  // namespace

void run_crag_checks(TerrainPreview& preview, const TerrainCheckOptions& options, TerrainChecker& c) {
    (void)options;
    const TerrainScene& scene = preview.scene();
    const godot::String status = preview.status_text();
    const terrain::CragSet* set = preview.crag_set();
    if (set == nullptr) {
        c.check(status.find(terrain::CRAGS_OFF_STATUS) >= 0, "T143 placed rock off: the status says 'rock: off'");
        return;
    }
    const terrain::CragInputs& in = *preview.crag_inputs();
    // T143: the status lines.
    c.check(status.find("rock: " + num(set->pieces.size()) + " pieces (A " + num(set->by_family[0]) + ", B ") >= 0 &&
                status.find("rock coverage: steep ") >= 0,
            "T143 the status holds the placed rock's count and coverage lines");
    // T140: the list against the check's own, on one thread.
    terrain::CragInputs one = in;
    one.threads = 1;
    const terrain::CragSet own = terrain::place_crags(one);
    const bool same = own.pieces.size() == set->pieces.size() && own.chunk_first == set->chunk_first &&
                      std::memcmp(own.pieces.data(), set->pieces.data(), own.pieces.size() * sizeof(terrain::CragPiece)) == 0;
    c.check(same, "T140 the placed rock list (" + num(set->pieces.size()) + " pieces) equals the check's own on one thread");
    c.check(!set->pieces.empty(), "T140 the world has placed rock");
    // Every crag piece's centre and corners on rock ground (w > 0, which holds the water gap and the pad factor);
    // every piece's base corners below the drawn ground (a tor's upper block excepted).
    const float origin = set->origin;
    std::uint64_t off_rock = 0, floating = 0, checked = 0;
    for (std::size_t i = 0; i < set->pieces.size(); i += 7) {
        const terrain::CragPiece& p = set->pieces[i];
        ++checked;
        for (const float sx : {-0.5f, 0.0f, 0.5f}) {
            for (const float sz : {-0.5f, 0.0f, 0.5f}) {
                if ((sx == 0.0f) != (sz == 0.0f)) {
                    continue;
                }
                const float X = p.origin[0] + p.basis[0] * sx + p.basis[6] * sz;
                const float Y = p.origin[1] + p.basis[1] * sx + p.basis[7] * sz;
                const float Z = p.origin[2] + p.basis[2] * sx + p.basis[8] * sz;
                if (terrain::crag_ground_w(in, X, Z) <= 0) {
                    ++off_rock;
                }
                if (p.spare != 1 && Y > terrain::ground_drawn(scene.field, X, Z) - 0.02f) {  // a tor's top stands on its base
                    ++floating;
                }
            }
        }
    }
    c.check(off_rock == 0, "T140 every piece stands on rock ground (crag_ground_w > 0 at its centre and corners; " + num(checked) +
                               " pieces, " + num(off_rock) + " points off)");
    c.check(floating == 0, "T140 no piece's base shows above the drawn ground (" + num(floating) + " corners above)");
    std::string problem;
    std::uint64_t nodes = 0;
    const bool nodes_ok = preview.crags_nodes_check(problem, nodes);
    c.check(nodes_ok, "T140 the live rock nodes hold the list's pieces with 5.0's LOD and shadow settings (" + num(nodes) + " nodes)" +
                          (nodes_ok ? godot::String() : ": " + text(problem)));
    // T142: the crag list's hash (XZ, prototype, width, depth), compared by the CMake check across reliefs.
    std::uint64_t h = 1469598103934665603ull;
    for (const terrain::CragPiece& p : set->pieces) {
        if (p.cls != terrain::CRAG_LARGE) {
            continue;
        }
        const float f[4] = {p.fx, p.fz, p.hu, p.hv};
        h = fnv(f, sizeof f, h);
        h = fnv(&p.proto, 1, h);
    }
    TerrainChecker::info("crag list hash " + hex16(h));
    // T141: trees, snags and shrubs give way (the far tier, placed on the same rule as the near one).
    std::uint64_t trees = 0, near_rock = 0, inside = 0;
    if (scene.tiers) {
        const terrain::CragIndex index(*set, nullptr, 0, 0, scene.layout->n, scene.layout->n);
        for (std::size_t kind = 0; kind < scene.placement.kinds.size(); ++kind) {
            if (terrain::TREE_ROCK_MARGIN_M[kind] < 0.0f) {
                continue;
            }
            for (const terrain::Instance& t : scene.placement.kinds[kind]) {
                ++trees;
                if (!index.covers(t.x, t.z, 20.0f)) {
                    continue;
                }
                if (near_rock >= 5000) {
                    continue;
                }
                ++near_rock;
                const int cx = static_cast<int>(std::floor((t.x - origin) / 16.0f));
                const int cy = static_cast<int>(std::floor((t.z - origin) / 16.0f));
                const terrain::CragIndex local(*set, &in, cx - 1, cy - 1, cx + 2, cy + 2);
                inside += local.covers(t.x, t.z, 0.0f) ? 1u : 0u;
            }
        }
        c.check(near_rock > 0 && inside == 0, "T141 of " + num(near_rock) + " trunks within 20 m of placed rock (" + num(trees) +
                                                  " far-tier trees), none inside a footprint (" + num(inside) + ")");
    }
}

}  // namespace unmapped
