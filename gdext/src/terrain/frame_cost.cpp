#include "terrain/frame_cost.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "terrain/moods.hpp"
#include "terrain/weather.hpp"

namespace unmapped::terrain {

namespace {

std::string num(std::uint64_t v) { return std::to_string(v); }

std::vector<std::string> split_commas(const std::string& text) {
    std::vector<std::string> out;
    std::size_t a = 0;
    for (;;) {
        const std::size_t e = text.find(',', a);
        out.push_back(text.substr(a, e == std::string::npos ? std::string::npos : e - a));
        if (e == std::string::npos) {
            break;
        }
        a = e + 1;
    }
    return out;
}

// A whole number in [lo, hi] (no sign for lo >= 0, no blanks, nothing after it).
std::optional<int> whole(const std::string& s, int lo, int hi) {
    if (s.empty() || s.size() > 9) {
        return std::nullopt;
    }
    std::size_t i = 0;
    const bool neg = s[0] == '-';
    if (neg) {
        i = 1;
    }
    if (i >= s.size()) {
        return std::nullopt;
    }
    int v = 0;
    for (; i < s.size(); ++i) {
        if (s[i] < '0' || s[i] > '9') {
            return std::nullopt;
        }
        v = v * 10 + (s[i] - '0');
    }
    v = neg ? -v : v;
    if (v < lo || v > hi) {
        return std::nullopt;
    }
    return v;
}

// A decimal number (digits, at most one point, an optional leading minus) in [lo, hi].
std::optional<double> decimal(const std::string& s, double lo, double hi) {
    if (s.empty() || s.size() > 16) {
        return std::nullopt;
    }
    int points = 0;
    int digits = 0;
    for (std::size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (c == '-' && i == 0) {
            continue;
        }
        if (c == '.') {
            ++points;
            continue;
        }
        if (c < '0' || c > '9') {
            return std::nullopt;
        }
        ++digits;
    }
    if (points > 1 || digits == 0) {
        return std::nullopt;
    }
    const double v = std::strtod(s.c_str(), nullptr);
    if (!(v >= lo && v <= hi)) {
        return std::nullopt;
    }
    return v;
}

std::string conflict(const char* what, std::span<const char* const> conflicts, std::span<const std::string> given) {
    for (const char* c : conflicts) {
        for (const std::string& g : given) {
            if (g == c) {
                return std::string(what) + " cannot be combined with " + c;
            }
        }
    }
    return {};
}

template <typename T>
T median_of(std::vector<T> v) {
    if (v.empty()) {
        return T{};
    }
    std::sort(v.begin(), v.end());
    return v[(v.size() - 1) / 2];  // the lower median: a value that was measured
}

// Reads `c<q>k<kind>l<lod>` (cover) and returns the kind, or -1.
int cover_kind(std::string_view name) {
    if (name.empty() || name[0] != 'c') {
        return -1;
    }
    std::size_t i = 1;
    while (i < name.size() && name[i] >= '0' && name[i] <= '9') {
        ++i;
    }
    if (i == 1 || i >= name.size() || name[i] != 'k') {
        return -1;
    }
    ++i;
    int kind = 0;
    const std::size_t d0 = i;
    while (i < name.size() && name[i] >= '0' && name[i] <= '9') {
        kind = kind * 10 + (name[i] - '0');
        ++i;
    }
    return i == d0 ? -1 : kind;
}

}  // namespace

// --- 5.3 Classes -------------------------------------------------------------------------------

const char* cost_class_name(CostClass c) noexcept {
    const auto i = static_cast<std::size_t>(c);
    return i < COST_CLASS_NAMES.size() ? COST_CLASS_NAMES[i] : "?";
}

std::optional<std::vector<CostClass>> parse_hide(const std::string& text) {
    std::array<bool, COST_CLASS_COUNT> seen{};
    for (const std::string& item : split_commas(text)) {
        int found = -1;
        for (int k = 0; k < COST_CLASS_COUNT; ++k) {
            if (item == COST_CLASS_NAMES[static_cast<std::size_t>(k)]) {
                found = k;
            }
        }
        if (found < 0 || seen[static_cast<std::size_t>(found)]) {
            return std::nullopt;
        }
        seen[static_cast<std::size_t>(found)] = true;
    }
    std::vector<CostClass> out;
    for (int k = 0; k < COST_CLASS_COUNT; ++k) {
        if (seen[static_cast<std::size_t>(k)]) {
            out.push_back(static_cast<CostClass>(k));
        }
    }
    return out;
}

CostMask cost_mask_of(std::span<const CostClass> classes) noexcept {
    CostMask m = 0;
    for (const CostClass c : classes) {
        m |= cost_bit(c);
    }
    return m;
}

std::string hide_conflict_refusal(std::span<const std::string> given) { return conflict("--hide", HIDE_CONFLICTS, given); }

bool name_glob_match(std::string_view glob, std::string_view name) noexcept {
    if (glob.empty()) {
        return name.empty();
    }
    const char g = glob[0];
    if (g == '*') {
        for (std::size_t k = 0; k <= name.size(); ++k) {
            if (name_glob_match(glob.substr(1), name.substr(k))) {
                return true;
            }
        }
        return false;
    }
    if (g == '#') {
        std::size_t k = 0;
        while (k < name.size() && name[k] >= '0' && name[k] <= '9') {
            ++k;
            if (name_glob_match(glob.substr(1), name.substr(k))) {
                return true;
            }
        }
        return false;
    }
    return !name.empty() && name[0] == g && name_glob_match(glob.substr(1), name.substr(1));
}

std::optional<std::vector<NameClass>> parse_attribute_names(const std::string& text) {
    std::vector<NameClass> out;
    std::size_t at = 0;
    while (at <= text.size()) {
        const std::size_t comma = std::min(text.find(',', at), text.size());
        const std::string item = text.substr(at, comma - at);
        at = comma + 1;
        const std::size_t eq = item.find('=');
        if (eq == std::string::npos || eq == 0) {
            return std::nullopt;
        }
        NameClass c;
        c.label = item.substr(0, eq);
        for (const char ch : c.label) {
            if (!((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '-')) {
                return std::nullopt;
            }
        }
        std::size_t g = eq + 1;
        while (g <= item.size()) {
            const std::size_t plus = std::min(item.find('+', g), item.size());
            const std::string one = item.substr(g, plus - g);
            g = plus + 1;
            const std::size_t colon = one.find(':');
            if (colon == std::string::npos || colon + 1 >= one.size()) {
                return std::nullopt;
            }
            const std::string root = one.substr(0, colon);
            NameGlob ng;
            if (root == "near") {
                ng.root = CostRoot::near;
            } else if (root == "boulders") {
                ng.root = CostRoot::boulders;
            } else if (root == "cover") {
                ng.root = CostRoot::cover;
            } else if (root == "water") {
                ng.root = CostRoot::water;
            } else {
                return std::nullopt;
            }
            ng.glob = one.substr(colon + 1);
            c.globs.push_back(std::move(ng));
        }
        for (const NameClass& o : out) {
            if (o.label == c.label) {
                return std::nullopt;
            }
        }
        out.push_back(std::move(c));
    }
    if (out.empty() || out.size() > 32) {
        return std::nullopt;
    }
    return out;
}

bool name_class_matches(const NameClass& c, CostRoot root, std::string_view name) noexcept {
    for (const NameGlob& g : c.globs) {
        if (g.root == root && name_glob_match(g.glob, name)) {
            return true;
        }
    }
    return false;
}

std::string name_kind_key(CostRoot root, std::string_view name) {
    if (root == CostRoot::water) {
        return std::string(name.substr(0, name.find('_')));
    }
    std::string out;
    std::size_t i = 0;
    if (!name.empty()) {
        out += name[0];
        i = 1;
        while (i < name.size() && name[i] >= '0' && name[i] <= '9') {
            ++i;
        }
    }
    std::size_t end = name.size();
    while (end > i && name[end - 1] >= '0' && name[end - 1] <= '9') {
        --end;
    }
    if (end > i && end < name.size() && name[end - 1] == 't') {
        --end;
    } else {
        end = name.size();
    }
    out += name.substr(i, end - i);
    return out;
}

CostNodeClass cost_node_class(CostRoot root, std::string_view name, bool shadow_only_setting) noexcept {
    CostNodeClass k;
    switch (root) {
        case CostRoot::boulders:
        case CostRoot::crags:
            k.cls = CostClass::rocks;
            k.caster = CostClass::casters_rocks;
            break;
        case CostRoot::markers:
            k.cls = CostClass::markers;
            break;
        case CostRoot::water:
            // The white sheet, the stream ribbons and the stream stones with
            // their wakes are the white water; the lake, pool and channel
            // tiles (Inland0_, Inland1_) the water.
            k.cls = name.rfind("Ribbons_", 0) == 0 || name.rfind("Sheet_", 0) == 0 || name.rfind("Stones_", 0) == 0 || name.rfind("Springs_", 0) == 0
                        ? CostClass::whitewater
                        : CostClass::water;
            break;
        case CostRoot::cover: {
            // Reed beds (c10) and the sedge tussocks (c7, the tall grass the
            // bog rule thickens; also where it is plain tall grass) are bog.
            const int kind = cover_kind(name);
            k.cls = kind == 10 || kind == 7 ? CostClass::bog : CostClass::cover;
            break;
        }
        case CostRoot::near: {
            // n<q>i<class> are the class impostors, n<q>h<class> the shadow
            // cards; every other near node is a model LOD (trees, shrubs,
            // dead wood, near rocks of the tier are boulders' root).
            std::size_t i = 1;
            while (i < name.size() && name[i] >= '0' && name[i] <= '9') {
                ++i;
            }
            const char tag = !name.empty() && name[0] == 'n' && i < name.size() ? name[i] : '\0';
            if (tag == 'i') {
                k.cls = CostClass::impostors;
            } else {
                k.cls = CostClass::near;
                k.caster = CostClass::casters_near;
            }
            break;
        }
    }
    // A shadow-only node (the near tier's shadow cards) draws nothing but its
    // shadow: it belongs to its caster class, not to what it stands for.
    k.shadow_only = shadow_only_setting;
    if (k.shadow_only && k.caster) {
        k.cls = *k.caster;
    }
    return k;
}

bool cost_node_hidden(const CostNodeClass& k, CostMask hidden) noexcept {
    return cost_has(hidden, k.cls);
}

bool cost_node_uncast(const CostNodeClass& k, CostMask hidden) noexcept { return !k.shadow_only && k.caster && cost_has(hidden, *k.caster); }

// --- 5.3 --attribute --------------------------------------------------------------------------

std::vector<AttribStep> attribute_plan(int classes, int frames, int rounds, int wait) {
    std::vector<AttribStep> out;
    for (int r = 0; r < rounds; ++r) {
        for (int j = 0; j < classes; ++j) {
            const int slot = r % 2 == 0 ? j : classes - 1 - j;
            out.push_back({r, slot, false, false, wait});
            out.push_back({r, slot, false, true, frames});
            out.push_back({r, slot, true, false, wait});
            out.push_back({r, slot, true, true, frames});
        }
    }
    return out;
}

std::vector<CostClass> attribute_classes(CostMask kept_hidden) {
    std::vector<CostClass> out;
    for (int k = 0; k < COST_CLASS_COUNT; ++k) {
        const auto c = static_cast<CostClass>(k);
        if (!cost_has(kept_hidden, c)) {
            out.push_back(c);
        }
    }
    return out;
}

std::optional<unsigned> parse_look_v3d15(const std::string& text) {
    if (text == "all") {
        return LOOK15_ALL;
    }
    unsigned m = 0;
    std::size_t at = 0;
    while (true) {
        const std::size_t comma = text.find(',', at);
        const std::string item = text.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
        const unsigned bit = item == "whitewater" ? LOOK15_WHITEWATER : 0u;
        if (bit == 0 || (m & bit) != 0) {
            return std::nullopt;
        }
        m |= bit;
        if (comma == std::string::npos) {
            return m;
        }
        at = comma + 1;
    }
}

// --- r6 (part 1b): --cost-ground -------------------------------------------------------------

namespace {

constexpr std::string_view NRM_READ = "vec4 nrm = textureGrad(_texture_array_normal, vec3(id_uv, float(id)), id_dd.xy, id_dd.zw);";
constexpr std::string_view COLOR_LOD =
    "vec4 color_map = region_uv.z > -1.0 ? textureLod(_color_maps, region_uv, region_mip) : COLOR_MAP_DEF;";

constexpr std::array<GroundSub, 1> SUB_FLAT = {{{"void fragment() {",
                                                 "void fragment() {\n\tALBEDO = vec3(0.18, 0.2, 0.12);\n\tROUGHNESS = 1.0;\n\tif (false) { // UNMAPPED --cost-ground flat (Godot refuses a return in fragment())"}}};
constexpr std::array<GroundSub, 1> SUB_STEEP = {{{"vec4 unm_p = unm_projections(unm_pn, v_vertex, length(VERTEX));", "vec4 unm_p = vec4(0.0);"}}};
constexpr std::array<GroundSub, 1> SUB_STEEP_NEXT = {{{"float d = 0.5 * smoothstep(c_lim, UNM_SNAP_COS, c_far);", "float d = 0.0;"}}};
constexpr std::array<GroundSub, 1> SUB_BILERP = {{{"bool bilerp = region_mip < 4.0 &&", "bool bilerp = false &&"}}};
// The first texture of every cell drawn, the second never (a cell all of its second texture shows its first).
constexpr std::array<GroundSub, 2> SUB_SECOND = {
    {{"if (blend < 1.0", "if (true"}, {"if (blend > 0.0 && texture_id[1] != texture_id[0]", "if (false && texture_id[1] != texture_id[0]"}}};
constexpr std::array<GroundSub, 1> SUB_NORMAL_TEX = {{{NRM_READ, "vec4 nrm = vec4(0.5, 0.5, 1.0, 0.7);"}}};
constexpr std::array<GroundSub, 1> SUB_ANISO = {{{"#define FILTER_METHOD filter_linear_mipmap_anisotropic", "#define FILTER_METHOD filter_linear_mipmap"}}};
constexpr std::array<GroundSub, 1> SUB_DETILE = {
    {{"vec2 id_detile = fma(random(uv_center), 2.0, -1.0) * _texture_detile_array[id] * TAU;", "vec2 id_detile = vec2(0.0);"}}};
constexpr std::array<GroundSub, 2> SUB_SHARPNESS = {{{"exp2(sharpness * log2(weight + id_w + alb.a * clamp(world_normal, 0., 1.)))", "(weight + id_w)"},
                                                     {"exp2(sharpness * log2(weight + id_w + alb.a))", "(weight + id_w)"}}};
constexpr std::array<GroundSub, 2> SUB_COLORMAP = {
    {{"ALBEDO = mat.albedo_height.rgb * color_map.rgb;", "ALBEDO = mat.albedo_height.rgb;"}, {"float wetness = fma(color_map.a, -2., 1.);", "float wetness = 0.0;"}}};
constexpr std::array<GroundSub, 1> SUB_COLORMAP_ONCE = {
    {{COLOR_LOD, "vec4 color_map = (!bilerp && region_uv.z > -1.0) ? textureLod(_color_maps, region_uv, region_mip) : COLOR_MAP_DEF;"}}};
constexpr std::array<GroundSub, 1> SUB_ROCK = {{{"unm_rock = clamp(unm_rock, 0.0, 1.0);", "unm_rock = 0.0;"}}};
constexpr std::array<GroundSub, 1> SUB_SEAMS = {
    {{"vec2 seam = unm_line(d_seam, w_seam, unm_sig_px) * (keep * brk * f_seam * seam_ang * unm_fis_view);", "vec2 seam = vec2(0.0);"}}};
constexpr std::array<GroundSub, 1> SUB_FISSURES = {{{"if (fis_w > 0.0 && unm_dist < unm_fis_end) {", "if (false) {"}}};
constexpr std::array<GroundSub, 1> SUB_RELIEF = {{{"if (ugr_fa + ugr_fb > 0.0) {", "if (false) {"}}};
constexpr std::array<GroundSub, 1> SUB_CREST = {{{"if (unm_crest_map.z > 0.0) {", "if (false) {"}}};

}  // namespace

const char* ground_part_name(GroundPart p) noexcept {
    const auto i = static_cast<std::size_t>(p);
    return i < GROUND_PART_NAMES.size() ? GROUND_PART_NAMES[i] : "?";
}

std::optional<std::vector<GroundPart>> parse_cost_ground(const std::string& text) {
    std::vector<GroundPart> out;
    if (text == "all") {
        for (int k = 1; k < GROUND_PART_COUNT - 1; ++k) {
            out.push_back(static_cast<GroundPart>(k));
        }
        out.push_back(GroundPart::flat);
        out.push_back(GroundPart::mesh);
        return out;
    }
    GroundMask m = 0;
    std::size_t at = 0;
    while (true) {
        const std::size_t comma = text.find(',', at);
        const std::string item = text.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
        int found = -1;
        for (int k = 0; k < GROUND_PART_COUNT; ++k) {
            if (item == GROUND_PART_NAMES[static_cast<std::size_t>(k)]) {
                found = k;
            }
        }
        if (found < 0 || (m & ground_bit(static_cast<GroundPart>(found))) != 0) {
            return std::nullopt;
        }
        m |= ground_bit(static_cast<GroundPart>(found));
        out.push_back(static_cast<GroundPart>(found));
        if (comma == std::string::npos) {
            return out;
        }
        at = comma + 1;
    }
}

GroundMask ground_mask_of(std::span<const GroundPart> parts) noexcept {
    GroundMask m = 0;
    for (const GroundPart p : parts) {
        m |= ground_bit(p);
    }
    return m;
}

std::span<const GroundSub> ground_part_subs(GroundPart p) noexcept {
    switch (p) {
    case GroundPart::flat: return SUB_FLAT;
    case GroundPart::steep: return SUB_STEEP;
    case GroundPart::steep_next: return SUB_STEEP_NEXT;
    case GroundPart::bilerp: return SUB_BILERP;
    case GroundPart::second: return SUB_SECOND;
    case GroundPart::normal_tex: return SUB_NORMAL_TEX;
    case GroundPart::aniso: return SUB_ANISO;
    case GroundPart::detile: return SUB_DETILE;
    case GroundPart::sharpness: return SUB_SHARPNESS;
    case GroundPart::colormap: return SUB_COLORMAP;
    case GroundPart::colormap_once: return SUB_COLORMAP_ONCE;
    case GroundPart::rock: return SUB_ROCK;
    case GroundPart::seams: return SUB_SEAMS;
    case GroundPart::fissures: return SUB_FISSURES;
    case GroundPart::relief: return SUB_RELIEF;
    case GroundPart::crest: return SUB_CREST;
    case GroundPart::mesh: return {};
    }
    return {};
}

GroundPatch patch_cost_ground(std::string code, GroundMask mask) {
    GroundPatch out;
    for (int k = 0; k < GROUND_PART_COUNT; ++k) {
        const auto p = static_cast<GroundPart>(k);
        if ((mask & ground_bit(p)) == 0) {
            continue;
        }
        bool all_found = true;
        for (const GroundSub& s : ground_part_subs(p)) {
            int n = 0;
            for (std::size_t at = code.find(s.from); at != std::string::npos; at = code.find(s.from, at + s.to.size())) {
                code.replace(at, s.from.size(), s.to);
                ++n;
            }
            out.replaced += n;
            all_found = all_found && n > 0;
        }
        if (p == GroundPart::flat && all_found) {
            // The block opened in fragment() closes at its end, the shader's last brace.
            if (const std::size_t last = code.rfind('}'); last != std::string::npos) {
                code.insert(last, "} // UNMAPPED --cost-ground flat\n");
            }
        }
        if (!all_found) {
            out.missing += std::string(out.missing.empty() ? "" : ", ") + ground_part_name(p);
        }
    }
    out.code = std::move(code);
    return out;
}

// --- r7 (part 2a): --ground-blend-far ----------------------------------------------------------

std::optional<float> parse_ground_blend_far(const std::string& text) {
    if (text == "0") {
        return 0.0f;
    }
    const std::optional<double> v = decimal(text, static_cast<double>(GROUND_BLEND_FAR_MIN_M), static_cast<double>(GROUND_BLEND_FAR_MAX_M));
    if (!v) {
        return std::nullopt;
    }
    return static_cast<float>(*v);
}

std::optional<std::vector<float>> parse_attribute_ground_far(const std::string& text) {
    std::vector<float> out;
    std::size_t at = 0;
    while (true) {
        const std::size_t comma = text.find(',', at);
        const std::string item = text.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
        const std::optional<float> v = parse_ground_blend_far(item);
        if (!v || *v < 0.0f || std::find(out.begin(), out.end(), *v) != out.end() || out.size() >= 8) {
            return std::nullopt;
        }
        out.push_back(*v);
        if (comma == std::string::npos) {
            return out;
        }
        at = comma + 1;
    }
}

std::optional<GroundFarPick> parse_ground_far_pick(const std::string& text) {
    if (text == "floor") {
        return GroundFarPick::floor;
    }
    if (text == "dither") {
        return GroundFarPick::dither;
    }
    return std::nullopt;
}

GroundFarPatch patch_ground_blend_far(std::string code, float metres, GroundFarPick pick) {
    GroundFarPatch out;
    if (!(metres > 0.0f)) {
        out.code = std::move(code);
        return out;
    }
    const std::string mark(GROUND_BLEND_FAR_MARK);
    char d[32];
    std::snprintf(d, sizeof d, "%.1f", static_cast<double>(metres));
    char b[32];
    std::snprintf(b, sizeof b, "%.2f", static_cast<double>(GROUND_BLEND_FAR_BAND_START));
    // Terrain3D's choice of the four-cell path, then the far blend: unm_bf is 0
    // before the band and 1 past D (and 0 wherever Terrain3D takes its one-cell
    // path itself, which is left as it is); unm_bt the four-cell branch; unm_tw
    // the four cells' weights faded into cell 3 (the floor cell, the one-cell
    // path's own) across the band.
    char dm[32];
    std::snprintf(dm, sizeof dm, "%.2f", static_cast<double>(GROUND_BLEND_FAR_DITHER_M));
    char dq[32];
    std::snprintf(dq, sizeof dq, "%.1f", 1.0 / static_cast<double>(GROUND_BLEND_FAR_DITHER_M));
    const std::string insert = std::string("\n\t") + mark + ": past UNM_BLEND_FAR m one control cell (spec V3D-16 r7)\n" +
                               "\tconst float UNM_BLEND_FAR = " + d + ";\n" + "\tfloat unm_bf = bilerp ? smoothstep(" + b +
                               " * UNM_BLEND_FAR, UNM_BLEND_FAR, length(VERTEX)) : 0.0;\n" + "\tbool unm_bt = bilerp && unm_bf < 1.0;\n" +
                               (pick == GroundFarPick::dither
                                    ? std::string("\t// dither: the cell drawn by a hash of the position (lattice ") + dm +
                                          " m), the bilinear weights its chances\n" + "\tint unm_fc = 3;\n" + "\tif (unm_bf > 0.0) {\n" +
                                          "\t\tuvec2 unm_q = uvec2(ivec2(floor(v_vertex.xz * " + dq + ")) + ivec2(1 << 20));\n" +
                                          "\t\tuint unm_h = (unm_q.x * 1664525u) ^ (unm_q.y * 1013904223u);\n" +
                                          "\t\tunm_h ^= unm_h >> 16u; unm_h *= 0x7feb352du; unm_h ^= unm_h >> 15u; unm_h *= 0x846ca68bu; unm_h ^= unm_h >> 16u;\n" +
                                          "\t\tfloat unm_r = float(unm_h & 0xFFFFFFu) * (1.0 / 16777216.0);\n" +
                                          "\t\tunm_fc = unm_r < weights[0] ? 0 : (unm_r < weights[0] + weights[1] ? 1 : (unm_r < weights[0] + weights[1] + weights[2] ? 2 : 3));\n" +
                                          "\t}\n" + "\tvec4 unm_tw = mix(weights, vec4(equal(ivec4(0, 1, 2, 3), ivec4(unm_fc))), unm_bf);"
                                    : std::string("\tvec4 unm_tw = mix(weights, vec4(0.0, 0.0, 0.0, 1.0), unm_bf);"));
    struct Edit {
        std::string_view from;
        std::string to;
        bool all;
    };
    const std::string ctl = "uvec4 control = uvec4(floatBitsToUint(texelFetch(_control_maps, index[3], 0).r));";
    const std::string swap = pick == GroundFarPick::dither
                                 ? "if (!unm_bt && unm_fc != 3) { " + mark + ": the drawn cell takes slot 3\n\t\tindex[3] = index[unm_fc];\n\t\th[3] = h[unm_fc];\n" +
                                       "\t\tunm_tw = vec4(0.0, 0.0, 0.0, 1.0);\n\t}\n\t" + ctl
                                 : ctl;
    const std::array<Edit, 7> edits = {{
        {"uvec4 control = uvec4(floatBitsToUint(texelFetch(_control_maps, index[3], 0).r));", swap, false},
        {"bool bilerp = region_mip < 4.0 && any(greaterThan(ivec4(index[0].z, index[1].z, index[2].z, index[3].z), ivec4(-1)));",
         "bool bilerp = region_mip < 4.0 && any(greaterThan(ivec4(index[0].z, index[1].z, index[2].z, index[3].z), ivec4(-1)));" + insert, false},
        {"if (bilerp) {\n\t\tcontrol = uvec4(", "if (unm_bt) { " + mark + "\n\t\tcontrol = uvec4(", false},
        {"if (bilerp) {\n\t\tt_weights = {vec2(0), vec2(0), vec2(0), vec2(0)};\n\t\tweights_id_0 *= weights;\n\t\tweights_id_1 *= weights;",
         "if (unm_bt) { " + mark + "\n\t\tt_weights = {vec2(0), vec2(0), vec2(0), vec2(0)};\n\t\tweights_id_0 *= unm_tw;\n\t\tweights_id_1 *= unm_tw;", false},
        {"if (bilerp) {\n\t\taccumulate_material(", "if (unm_bt) { " + mark + "\n\t\taccumulate_material(", false},
        {"TNB, weights[", "TNB, unm_tw[", true},
        {"(control, weights)", "(control, unm_tw)", true},
    }};
    // All or nothing: every anchor must be there (once, or at least once for the `all` ones).
    for (const Edit& e : edits) {
        const std::size_t first = code.find(e.from);
        const bool ok = first != std::string::npos && (e.all || code.find(e.from, first + 1) == std::string::npos);
        if (!ok) {
            out.missing += std::string(out.missing.empty() ? "" : ", ") + std::string(e.from.substr(0, std::min<std::size_t>(e.from.size(), 24)));
        }
    }
    if (!out.missing.empty()) {
        out.code = std::move(code);
        return out;
    }
    for (const Edit& e : edits) {
        for (std::size_t at = code.find(e.from); at != std::string::npos; at = code.find(e.from, at + e.to.size())) {
            code.replace(at, e.from.size(), e.to);
            if (!e.all) {
                break;
            }
        }
    }
    out.code = std::move(code);
    return out;
}

// --- r8 (part 2b): --ground-equal-cells ----------------------------------------------------------

std::optional<GroundEqualMode> parse_ground_equal_cells(const std::string& text) {
    if (text == "on") {
        return GroundEqualMode::on;
    }
    if (text == "off") {
        return GroundEqualMode::off;
    }
    if (text == "show") {
        return GroundEqualMode::show;
    }
    return std::nullopt;
}

namespace {

// Replace the one occurrence of `from` in `s` (false, s unchanged, when it is not there exactly once).
bool replace_once(std::string& s, std::string_view from, std::string_view to) {
    const std::size_t at = s.find(from);
    if (at == std::string::npos || s.find(from, at + 1) != std::string::npos) {
        return false;
    }
    s.replace(at, from.size(), to);
    return true;
}

// unm_accumulate_projected's texture weight lines (first and second
// texture) and the accumulation that follows each.
constexpr std::string_view EQ_W0 = "\t\tfloat id_weight = exp2(sharpness * log2(weight + id_w + alb.a)) * weight * unm_pw;\n";
constexpr std::string_view EQ_W1 = "\t\tfloat id_weight = exp2(sharpness * log2(weight + id_w + alb.a * clamp(world_normal, 0., 1.))) * weight * unm_pw;\n";
constexpr std::string_view EQ_ACC =
    "\t\tmat.albedo_height = fma(alb, vec4(id_weight), mat.albedo_height);\n"
    "\t\tmat.normal_rough = fma(nrm, vec4(id_weight), mat.normal_rough);\n"
    "\t\tmat.normal_map_depth = fma(_texture_normal_depth_array[id], id_weight, mat.normal_map_depth);\n"
    "\t\tmat.ao = fma(ao, id_weight, mat.ao);\n"
    "\t\tmat.ao_affect = fma(_texture_ao_affect_array[id], id_weight, mat.ao_affect);\n"
    "\t\tmat.total_weight += id_weight;\n";
// The lines of unm_accumulate_projected that place a cell's detiling centre;
// unm_cell_centres repeats them, so each must be there as written.
constexpr std::array<std::string_view, 12> EQ_CENTRE_LINES = {{
    "\tfloat control_scale = DECODE_SCALE(control);\n",
    "\th *= control_scale;\n",
    "\tvec2 i_pos = fma(_region_locations[index.z], vec2(_region_size), vec2(index.xy));\n",
    "\ti_pos *= _vertex_spacing * control_scale;\n",
    "\tif (unm_side) {",
    "\t\tvec2 xz = round(normalize(-i_normal.xz) * 1.3065629648763765); // sqrt(1.0 + sqrt(0.5))\n",
    "\t\txz *= abs(xz.x) + abs(xz.y) > 1.5 ? 0.7071067811865475 : 1.0; // sqrt(0.5)\n",
    "\t\txz = vec2(-xz.y, xz.x);\n",
    "\t\ti_pos = floor(vec2(dot(i_pos, xz), -h));\n",
    "\tfloat c_angle = DECODE_ANGLE(control);\n\tvec2 c_cs_angle = vec2(cos(c_angle), sin(c_angle));\n",
    "\ti_pos = rotate_vec2(i_pos, c_cs_angle);\n",
    "\t\tvec2 uv_center = floor(fma(i_pos, vec2(id_scale), vec2(0.5)));\n",
}};

}  // namespace

GroundEqualPatch patch_ground_equal_cells(std::string code, GroundEqualMode mode) {
    GroundEqualPatch out;
    if (mode == GroundEqualMode::off) {
        out.code = std::move(code);
        return out;
    }
    const std::string mark(GROUND_EQUAL_MARK);
    auto miss = [&out](std::string_view what) { out.missing += std::string(out.missing.empty() ? "" : ", ") + std::string(what); };
    // 1. unm_accumulate_projected, the function the four accumulate_material calls end in.
    const std::string_view fn_head = "void unm_accumulate_projected(";
    const std::size_t f0 = code.find(fn_head);
    const std::size_t f1 = f0 == std::string::npos ? std::string::npos : code.find("\n}\n", f0);
    std::string fn = f1 == std::string::npos ? std::string() : code.substr(f0, f1 + 3 - f0);
    if (fn.empty()) {
        miss("unm_accumulate_projected");
    }
    for (const std::string_view line : EQ_CENTRE_LINES) {
        if (!fn.empty() && fn.find(line) == std::string::npos) {
            miss(line.substr(line.find_first_not_of('\t'), 24));
        }
    }
    // 2. Its copy for four equal cells: the weight is a vec4 of the four
    // cells' weights (3, 2, 1, 0); each texture block keeps its reads and
    // stores the result; a loop over the four weights then accumulates them
    // with the original lines, in the original order.
    std::string eq = fn;
    const std::string w0 = std::string(EQ_W0) + std::string(EQ_ACC);
    const std::string w1 = std::string(EQ_W1) + std::string(EQ_ACC);
    const std::string_view sharp = "\tfloat sharpness = mat.unm_sharp; // UNMAPPED V3D-13 r7 kind sharpness\n";
    if (!fn.empty()) {
        if (!replace_once(eq, fn_head, "void unm_accumulate_equal4(")) {
            miss("unm_accumulate_projected(");
        }
        if (!replace_once(eq, "const float weight,", "const vec4 unm_w4,")) {
            miss("const float weight,");
        }
        if (!replace_once(eq, sharp,
                          std::string(sharp) + "\t" + mark +
                              ": the two texture reads kept for the four weights\n"
                              "\tbool unm_e0 = false; int unm_ei0 = 0; float unm_ew0 = 0.0; vec4 unm_ea0 = vec4(0.0); vec4 unm_en0 = vec4(0.0); float unm_eo0 = 0.0;\n"
                              "\tbool unm_e1 = false; int unm_ei1 = 0; float unm_ew1 = 0.0; vec4 unm_ea1 = vec4(0.0); vec4 unm_en1 = vec4(0.0); float unm_eo1 = 0.0;\n")) {
            miss("float sharpness = mat.unm_sharp;");
        }
        if (!replace_once(eq, w0, "\t\tunm_e0 = true; unm_ei0 = id; unm_ew0 = id_w; unm_ea0 = alb; unm_en0 = nrm; unm_eo0 = ao; " + mark + "\n")) {
            miss("float id_weight (first texture)");
        }
        if (!replace_once(eq, w1, "\t\tunm_e1 = true; unm_ei1 = id; unm_ew1 = id_w; unm_ea1 = alb; unm_en1 = nrm; unm_eo1 = ao; " + mark + "\n")) {
            miss("float id_weight (second texture)");
        }
        const std::string loop = "\tfor (int unm_j = 0; unm_j < 4; unm_j++) { " + mark +
                                 ": cells 3, 2, 1, 0 as Terrain3D calls them\n"
                                 "\t\tfloat weight = unm_w4[unm_j];\n"
                                 "\t\tif (unm_e0) {\n"
                                 "\t\tint id = unm_ei0; float id_w = unm_ew0; vec4 alb = unm_ea0; vec4 nrm = unm_en0; float ao = unm_eo0;\n" +
                                 w0 +
                                 "\t\t}\n"
                                 "\t\tif (unm_e1) {\n"
                                 "\t\tint id = unm_ei1; float id_w = unm_ew1; vec4 alb = unm_ea1; vec4 nrm = unm_en1; float ao = unm_eo1;\n" +
                                 w1 + "\t\t}\n\t}\n";
        eq.insert(eq.size() - 2, loop);  // before the closing "}\n"
        // A #define inside the original (FAST_WORLD_NORMAL) stays in force for
        // the copy; defined twice, Godot's preprocessor refuses the shader.
        for (std::size_t at = eq.find("#define "); at != std::string::npos; at = eq.find("#define ", at)) {
            const std::size_t bol = eq.rfind('\n', at) + 1;
            const std::size_t eol = eq.find('\n', at);
            eq.erase(bol, eol == std::string::npos ? std::string::npos : eol + 1 - bol);
            at = bol;
        }
    }
    // 3. A cell's detiling centres, as unm_accumulate_projected places them
    // (xy: the first texture's, zw: the second's when it is drawn).
    const std::string centres =
        "\n" + mark +
        ": a cell's detiling centres, as unm_accumulate_projected places them\n"
        "vec4 unm_cell_centres(const ivec3 index, const uint control, const ivec2 texture_id, const vec3 i_normal, float h, const bool unm_side) {\n"
        "\tfloat control_scale = DECODE_SCALE(control);\n"
        "\th *= control_scale;\n"
        "\tvec2 i_pos = fma(_region_locations[index.z], vec2(_region_size), vec2(index.xy));\n"
        "\ti_pos *= _vertex_spacing * control_scale;\n"
        "\tif (unm_side) {\n"
        "\t\tvec2 xz = round(normalize(-i_normal.xz) * 1.3065629648763765);\n"
        "\t\txz *= abs(xz.x) + abs(xz.y) > 1.5 ? 0.7071067811865475 : 1.0;\n"
        "\t\txz = vec2(-xz.y, xz.x);\n"
        "\t\ti_pos = floor(vec2(dot(i_pos, xz), -h));\n"
        "\t}\n"
        "\tfloat c_angle = DECODE_ANGLE(control);\n"
        "\tvec2 c_cs_angle = vec2(cos(c_angle), sin(c_angle));\n"
        "\ti_pos = rotate_vec2(i_pos, c_cs_angle);\n"
        "\tfloat blend = DECODE_BLEND(control);\n"
        "\tvec2 c0 = floor(fma(i_pos, vec2(_texture_uv_scale_array[texture_id[0]]), vec2(0.5)));\n"
        "\tvec2 c1 = (blend > 0.0 && texture_id[1] != texture_id[0]) ? floor(fma(i_pos, vec2(_texture_uv_scale_array[texture_id[1]]), vec2(0.5))) : vec2(0.0);\n"
        "\treturn vec4(c0, c1);\n"
        "}\n";
    // 4. fragment(): the test before the projection loop, and the branch round
    // Terrain3D's four calls (after --ground-blend-far its branch and weights).
    const bool far = code.find(GROUND_BLEND_FAR_MARK) != std::string::npos;
    const std::string bt = far ? "unm_bt" : "bilerp";
    const std::string w = far ? "unm_tw" : "weights";
    const bool show = mode == GroundEqualMode::show;
    const std::string_view proj = "\tvec4 unm_p = unm_projections(unm_pn, v_vertex, length(VERTEX));\n";
    const std::string_view calls = "\t// 2 - 4 lookups, 2 - 6 if dual scale texture\n\taccumulate_material(base_ddx, base_ddy, TNB, ";
    const std::string_view calls_end = "texture_ids[0], unm_v, h[0], mat, unm_k > 0, unm_w); // UNMAPPED V3D-13 r20 steep projection\n\t}\n";
    std::string c = code;
    if (!replace_once(c, proj,
                      "\tbool unm_eq4 = " + bt + " && all(equal(control.xyz, control.www)); " + mark + "\n" +
                          (show ? "\tint unm_eq_n = 0; int unm_eq_m = 0; int unm_eq_y = 0; " + mark + " (show)\n" : std::string()) + std::string(proj))) {
        miss("vec4 unm_p = unm_projections");
    }
    const std::string open = "\t" + mark +
                             ": one read of the texture set where the four cells and their detiling centres are equal\n"
                             "\tbool unm_one = unm_eq4;\n"
                             "\tif (unm_one) {\n"
                             "\t\tvec4 unm_c3 = unm_cell_centres(index[3], control[3], texture_ids[3], unm_v, h[3], unm_k > 0);\n"
                             "\t\tunm_one = all(equal(unm_cell_centres(index[2], control[2], texture_ids[2], unm_v, h[2], unm_k > 0), unm_c3)) &&\n"
                             "\t\t\tall(equal(unm_cell_centres(index[1], control[1], texture_ids[1], unm_v, h[1], unm_k > 0), unm_c3)) &&\n"
                             "\t\t\tall(equal(unm_cell_centres(index[0], control[0], texture_ids[0], unm_v, h[0], unm_k > 0), unm_c3));\n"
                             "\t}\n"
                             "\tif (unm_one) {\n" +
                             (show ? std::string("\t\tunm_eq_n++;\n") : std::string()) + "\t\tunm_accumulate_equal4(base_ddx, base_ddy, TNB, vec4(" + w + "[3], " + w +
                             "[2], " + w + "[1], " + w +
                             "[0]), index[3], control[3], t_weights[3],\n"
                             "\t\t\ttexture_ids[3], unm_v, h[3], mat, unm_k > 0, unm_w);\n"
                             "\t} else {\n" +
                             (show ? "\tif (unm_eq4) { unm_eq_y++; } else if (" + bt + ") { unm_eq_m++; }\n" : std::string()) + std::string(calls);
    if (!replace_once(c, calls, open)) {
        miss("// 2 - 4 lookups");
    }
    if (!replace_once(c, calls_end, std::string(calls_end) + "\t} " + mark + "\n")) {
        miss("texture_ids[0], unm_v, h[0]");
    }
    if (!out.missing.empty()) {
        out.code = std::move(code);
        return out;
    }
    // The copy and the centres straight after the original (whose helpers they use).
    c.insert(c.find(fn) + fn.size(), eq + centres);
    if (show) {
        if (const std::size_t last = c.rfind('}'); last != std::string::npos) {
            c.insert(last, "\t" + mark +
                               " (show): magenta every projection one read, yellow four equal cells with different detiling centres, green four different cells, blue Terrain3D's one cell\n"
                               "\tALBEDO = vec3(0.0);\n"
                               "\tEMISSION = unm_eq_m > 0 ? vec3(0.0, 4.0, 0.0) : (unm_eq_y > 0 ? vec3(4.0, 4.0, 0.0) : (unm_eq_n > 0 ? vec3(4.0, 0.0, 4.0) : vec3(0.0, 0.0, 4.0)));\n");
        }
    }
    out.code = std::move(c);
    return out;
}

float stone_node_range(float range, float lod_scale, float spread, float soft, float reach) noexcept {
    const float out = range / std::max(0.05f, lod_scale) * lod_scale * (1.0f + 0.5f * spread) * (1.0f + soft);
    return out + reach + STONE_RANGE_MARGIN_M;
}

std::vector<CostClass> attribute_classes(CostMask kept_hidden, CostMask only) {
    std::vector<CostClass> out;
    for (const CostClass c : attribute_classes(kept_hidden)) {
        if (only == 0 || cost_has(only, c)) {
            out.push_back(c);
        }
    }
    return out;
}

void PassTally::add_frame(std::span<const std::pair<std::string, std::uint64_t>> stamps) {
    if (stamps.empty()) {
        return;
    }
    ++frames_;
    for (const auto& [name, us] : stamps) {
        auto it = std::find_if(sums_.begin(), sums_.end(), [&name](const auto& p) { return p.first == name; });
        if (it == sums_.end()) {
            sums_.emplace_back(name, us);
        } else {
            it->second += us;
        }
    }
}

std::string PassTally::line(const std::string& label) const {
    std::string out = std::string(ATTRIB_PREFIX) + label + " passes (mean of " + std::to_string(frames_) + " base frames, ms):";
    std::uint64_t sum = 0;
    for (std::size_t i = 0; i < sums_.size(); ++i) {
        const std::uint64_t mean = frames_ > 0 ? (sums_[i].second + frames_ / 2) / frames_ : 0;
        sum += mean;
        out += (i == 0 ? " " : "; ") + sums_[i].first + " " + ms2(static_cast<std::int64_t>(mean));
    }
    out += (sums_.empty() ? " none;" : ";") + std::string(" sum ") + ms2(static_cast<std::int64_t>(sum));
    return out;
}

AttribMeasure attrib_measure(std::span<const AttribFrame> frames) {
    AttribMeasure m;
    if (frames.empty()) {
        return m;
    }
    std::vector<std::uint64_t> gpu, calls, prims, op, tr, sh;
    std::uint64_t sum = 0;
    for (const AttribFrame& f : frames) {
        gpu.push_back(f.gpu_us);
        calls.push_back(f.calls);
        prims.push_back(f.primitives);
        op.push_back(f.opaque_us);
        tr.push_back(f.transparent_us);
        sh.push_back(f.shadow_us);
        sum += f.gpu_us;
    }
    m.p10_us = percentile(gpu, 10);
    m.mean_us = sum / frames.size();
    m.calls = median_of(calls);
    m.primitives = median_of(prims);
    m.opaque_us = median_of(op);
    m.transparent_us = median_of(tr);
    m.shadow_us = median_of(sh);
    return m;
}

AttribFigures attrib_figures(const AttribClassResult& r) {
    AttribFigures f;
    auto med = [](const std::vector<AttribMeasure>& v, std::uint64_t AttribMeasure::*field) {
        std::vector<std::uint64_t> x;
        for (const AttribMeasure& m : v) {
            x.push_back(m.*field);
        }
        return median_of(x);
    };
    auto mean = [](const std::vector<AttribMeasure>& v) {
        std::uint64_t s = 0;
        for (const AttribMeasure& m : v) {
            s += m.mean_us;
        }
        return v.empty() ? std::uint64_t{0} : s / v.size();
    };
    f.base_us = med(r.base, &AttribMeasure::p10_us);
    f.without_us = med(r.without, &AttribMeasure::p10_us);
    f.saves_us = static_cast<std::int64_t>(f.base_us) - static_cast<std::int64_t>(f.without_us);
    f.base_mean_us = mean(r.base);
    f.without_mean_us = mean(r.without);
    f.calls_base = med(r.base, &AttribMeasure::calls);
    f.calls_without = med(r.without, &AttribMeasure::calls);
    f.prims_base = med(r.base, &AttribMeasure::primitives);
    f.prims_without = med(r.without, &AttribMeasure::primitives);
    f.opaque_base = med(r.base, &AttribMeasure::opaque_us);
    f.opaque_without = med(r.without, &AttribMeasure::opaque_us);
    f.transparent_base = med(r.base, &AttribMeasure::transparent_us);
    f.transparent_without = med(r.without, &AttribMeasure::transparent_us);
    f.shadow_base = med(r.base, &AttribMeasure::shadow_us);
    f.shadow_without = med(r.without, &AttribMeasure::shadow_us);
    return f;
}

std::string ms2(std::int64_t usec) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.2f", static_cast<double>(usec) / 1000.0);
    return buf;
}

namespace {
std::string mu(std::uint64_t us) { return ms2(static_cast<std::int64_t>(us)); }
std::string mprims(std::uint64_t p) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.2f", static_cast<double>(p) / 1.0e6);
    return buf;
}
}  // namespace

std::string attrib_line(const std::string& label, const AttribClassResult& r) {
    const AttribFigures f = attrib_figures(r);
    std::string s = ATTRIB_PREFIX;
    s += label + " class " + (r.name.empty() ? std::string(cost_class_name(r.cls)) : r.name) + ": gpu base " + mu(f.base_us) + ", without " + mu(f.without_us) + ", saves " +
         ms2(f.saves_us) + " ms (p10, median of " + std::to_string(std::max(r.base.size(), r.without.size())) + " rounds; means " +
         mu(f.base_mean_us) + ", " + mu(f.without_mean_us) + "); calls " + num(f.calls_base) + " -> " + num(f.calls_without) +
         ", primitives " + mprims(f.prims_base) + " -> " + mprims(f.prims_without) + " M; passes opaque " + mu(f.opaque_base) + " -> " +
         mu(f.opaque_without) + ", transparent " + mu(f.transparent_base) + " -> " + mu(f.transparent_without) + ", shadow " +
         mu(f.shadow_base) + " -> " + mu(f.shadow_without) + " ms";
    return s;
}

std::string attrib_close_line(const std::string& label, std::span<const AttribClassResult> results) {
    std::vector<std::uint64_t> bases;
    std::int64_t sum = 0;
    for (const AttribClassResult& r : results) {
        for (const AttribMeasure& m : r.base) {
            bases.push_back(m.p10_us);
        }
        sum += attrib_figures(r).saves_us;
    }
    return std::string(ATTRIB_PREFIX) + label + " total: base " + mu(median_of(bases)) + " ms (median of every base measure), sum of savings " +
           ms2(sum) + " ms over " + std::to_string(results.size()) + " classes (classes overlap)";
}

// --- 5.4 Main-thread spans ----------------------------------------------------------------------

const char* span_token(Span s) noexcept {
    const auto i = static_cast<std::size_t>(s);
    if (s == Span::mist) {
        return "mist-window";
    }
    return i < SPAN_NAMES.size() ? SPAN_NAMES[i] : "?";
}

void MainSpans::reset() noexcept {
    us_.fill(0);
    open_ = -1;
    t0_ = 0;
    refused_ = 0;
}

bool MainSpans::begin(Span s, std::uint64_t t_us) noexcept {
    if (open_ >= 0 || s == Span::other) {
        ++refused_;
        return false;
    }
    open_ = static_cast<int>(s);
    t0_ = t_us;
    return true;
}

bool MainSpans::end(Span s, std::uint64_t t_us) noexcept {
    if (open_ != static_cast<int>(s)) {
        ++refused_;
        return false;
    }
    us_[static_cast<std::size_t>(s)] += t_us >= t0_ ? t_us - t0_ : 0;
    open_ = -1;
    return true;
}

void MainSpans::add(Span s, std::uint64_t us) noexcept {
    if (s != Span::other) {
        us_[static_cast<std::size_t>(s)] += us;
    }
}

void MainSpans::finish(std::uint64_t total_us) noexcept {
    std::uint64_t named = 0;
    for (int k = 0; k < SPAN_COUNT; ++k) {
        if (k != static_cast<int>(Span::other)) {
            named += us_[static_cast<std::size_t>(k)];
        }
    }
    us_[static_cast<std::size_t>(Span::other)] = total_us > named ? total_us - named : 0;
    open_ = -1;
}

std::array<std::pair<Span, std::uint64_t>, 2> MainSpans::top2() const noexcept {
    int a = 0;
    for (int k = 1; k < SPAN_COUNT; ++k) {
        if (us_[static_cast<std::size_t>(k)] > us_[static_cast<std::size_t>(a)]) {
            a = k;
        }
    }
    int b = a == 0 ? 1 : 0;
    for (int k = 0; k < SPAN_COUNT; ++k) {
        if (k != a && us_[static_cast<std::size_t>(k)] > us_[static_cast<std::size_t>(b)]) {
            b = k;
        }
    }
    return {std::pair{static_cast<Span>(a), us_[static_cast<std::size_t>(a)]}, std::pair{static_cast<Span>(b), us_[static_cast<std::size_t>(b)]}};
}

// --- 5.5 The flat tour run ---------------------------------------------------------------------

int TourRunPlan::frames(int place, TourPhase phase) const noexcept {
    if (place < 0 || place >= static_cast<int>(places.size())) {
        return 0;
    }
    const auto capped = [this](int f) { return cap > 0 ? std::min(f, cap) : f; };
    switch (phase) {
        case TourPhase::settle:
            return TOUR_SETTLE_MAX_FRAMES;
        case TourPhase::still:
            return capped(TOUR_STILL_FRAMES);
        case TourPhase::look:
            return capped(TOUR_LOOK_FRAMES);
        case TourPhase::fly: {
            const auto& f = places[static_cast<std::size_t>(place)].fly;
            return f ? capped(static_cast<int>(std::lround(f->seconds * PERF_STEPS_PER_S))) : 0;
        }
        case TourPhase::done:
            return 0;
    }
    return 0;
}

int TourRunPlan::step_frame() const noexcept {
    const int still = cap > 0 ? std::min(TOUR_STILL_FRAMES, cap) : TOUR_STILL_FRAMES;
    return still * 2 / 3;
}

TourPhase tour_next_phase(const TourRunPlan& plan, int place, TourPhase phase) noexcept {
    switch (phase) {
        case TourPhase::settle:
            return TourPhase::still;
        case TourPhase::still:
            return TourPhase::look;
        case TourPhase::look:
            return plan.frames(place, TourPhase::fly) > 0 ? TourPhase::fly : TourPhase::done;
        case TourPhase::fly:
        case TourPhase::done:
            return TourPhase::done;
    }
    return TourPhase::done;
}

PerfPose tour_run_pose(const TourRunPlan& plan, int place, TourPhase phase, int k, const std::function<double(double, double)>& ground) {
    PerfPose p;
    if (place < 0 || place >= static_cast<int>(plan.places.size())) {
        return p;
    }
    constexpr double PI = 3.14159265358979323846;
    const TourRunPlace& tp = plan.places[static_cast<std::size_t>(place)];
    double x = tp.x;
    double z = tp.z;
    double heading = tp.heading_deg;
    double pitch = tp.pitch_deg;
    const double t = static_cast<double>(k) / PERF_STEPS_PER_S;
    if (phase == TourPhase::look) {
        heading += TOUR_LOOK_YAW_DEG * std::sin(2.0 * PI * t / TOUR_LOOK_YAW_S);
        pitch += TOUR_LOOK_PITCH_DEG * std::sin(2.0 * PI * t / TOUR_LOOK_PITCH_S);
    } else if (phase == TourPhase::fly && tp.fly) {
        heading = tp.fly->heading_deg;
        pitch = tp.pitch_deg;
        const double d = tp.fly->speed * t;
        const double h = tp.fly->heading_deg * PI / 180.0;
        x += std::sin(h) * d;
        z -= std::cos(h) * d;
    }
    heading = std::fmod(heading, 360.0);
    if (heading < 0.0) {
        heading += 360.0;
    }
    p.x = static_cast<float>(x);
    p.z = static_cast<float>(z);
    p.y = static_cast<float>((ground ? ground(x, z) : 0.0) + tp.above);
    p.heading_deg = static_cast<float>(heading);
    p.pitch_deg = static_cast<float>(std::clamp(pitch, -89.0, 89.0));
    return p;
}

std::optional<std::pair<int, double>> parse_tour_pitch(const std::string& place, const std::string& deg, int places) {
    const std::optional<int> p = whole(place, 1, std::max(places, 1));
    const std::optional<double> d = decimal(deg, -89.0, 89.0);
    if (!p || !d || places < 1) {
        return std::nullopt;
    }
    return std::pair{*p, *d};
}

std::optional<std::pair<int, TourFly>> parse_tour_fly(const std::string& place, const std::string& heading, const std::string& speed,
                                                      const std::string& seconds, int places) {
    const std::optional<int> p = whole(place, 1, std::max(places, 1));
    const std::optional<double> h = decimal(heading, 0.0, 360.0);
    const std::optional<double> v = decimal(speed, 1.0, 200.0);
    const std::optional<double> s = decimal(seconds, 1.0, 120.0);
    if (!p || !h || !v || !s || places < 1) {
        return std::nullopt;
    }
    return std::pair{*p, TourFly{*h, *v, *s}};
}

std::optional<std::pair<int, int>> parse_tour_step(const std::string& place, const std::string& weather, int places) {
    const std::optional<int> p = whole(place, 1, std::max(places, 1));
    const std::optional<int> w = parse_weather(weather);
    if (!p || !w || *w < 0 || places < 1) {
        return std::nullopt;
    }
    return std::pair{*p, *w};
}

std::string tour_run_conflict_refusal(std::span<const std::string> given) { return conflict("--tour-run", TOUR_RUN_CONFLICTS, given); }

// --- 5.5 The UNMAPPED-FLAT v1 line -----------------------------------------------------------

FlatBudget flat_budget(int refresh_hz, bool proxy) {
    FlatBudget b;
    if (proxy && (refresh_hz <= 0 || refresh_hz == 90)) {
        b.b_us = 11100;
        b.b15_us = 16700;
        b.b2_us = 22200;
    } else if (proxy) {
        // r4: own work against the headset's 11.1 ms; the intervals against
        // the run's own refresh (at 60 Hz every frame is over 16.7 ms).
        b.b_us = 11100;
        b.b15_us = static_cast<std::uint64_t>(std::llround(1.5e6 / refresh_hz));
        b.b2_us = static_cast<std::uint64_t>(std::llround(2.0e6 / refresh_hz));
    } else {
        const int hz = refresh_hz > 0 ? refresh_hz : 60;
        b.b_us = static_cast<std::uint64_t>(std::llround(1.0e6 / hz));
        b.b15_us = static_cast<std::uint64_t>(std::llround(1.5e6 / hz));
        b.b2_us = static_cast<std::uint64_t>(std::llround(2.0e6 / hz));
    }
    char buf[32];
    b.b_text = ms_truncated(b.b_us);
    std::snprintf(buf, sizeof buf, "%.1f", static_cast<double>(b.b15_us) / 1000.0);
    b.b15_text = buf;
    std::snprintf(buf, sizeof buf, "%.1f", static_cast<double>(b.b2_us) / 1000.0);
    b.b2_text = buf;
    return b;
}

std::string flat_summary_line(const FlatSummary& v) {
    const FlatBudget b = flat_budget(v.refresh_hz, v.eye_width > 0);
    std::vector<std::uint64_t> interval, own, gpu, main, render;
    std::uint64_t total_us = 0, interval_max = 0, own_over = 0, over15 = 0, over2 = 0, excused = 0;
    for (const VrFrame& f : v.frames) {
        if (!f.settled || !f.focused) {
            continue;
        }
        const std::uint64_t o = vr_own_us(f);
        interval.push_back(f.interval_us);
        own.push_back(o);
        gpu.push_back(f.gpu_us);
        main.push_back(f.main_us);
        render.push_back(f.render_cpu_us);
        total_us += f.interval_us;
        interval_max = std::max(interval_max, f.interval_us);
        own_over += o > b.b_us ? 1u : 0u;
        over15 += f.interval_us > b.b15_us ? 1u : 0u;
        over2 += f.interval_us > b.b2_us ? 1u : 0u;
        excused += flat_excused(f, b) ? 1u : 0u;
    }
    const auto m = [](std::uint64_t us) { return ms_truncated(us); };
    std::string s = FLAT_PREFIX;
    s += "map " + std::to_string(v.map) + " quality " + v.quality + " view " + std::to_string(v.width) + "x" + std::to_string(v.height);
    if (v.eye_width > 0) {
        s += " stereo " + std::to_string(v.eye_width) + "x" + std::to_string(v.eye_height);
    }
    s += " refresh " + std::to_string(v.refresh_hz) + " vsync " + (v.vsync ? "on" : "off") + " gpu \"" + v.adapter + "\" display " +
         (v.virtual_display ? "virtual" : "real");
    s += ": frames " + num(interval.size()) + ", seconds " + ms_truncated(total_us / 1000);
    s += "; interval median " + m(percentile(interval, 50)) + ", p95 " + m(percentile(interval, 95)) + ", p99 " + m(percentile(interval, 99)) +
         ", max " + m(interval_max) + " ms";
    s += "; own median " + m(percentile(own, 50)) + ", p95 " + m(percentile(own, 95)) + ", p99 " + m(percentile(own, 99)) + " ms";
    s += "; gpu median " + m(percentile(gpu, 50)) + ", p95 " + m(percentile(gpu, 95)) + " ms";
    s += "; main median " + m(percentile(main, 50)) + ", p95 " + m(percentile(main, 95)) + " ms";
    s += "; render cpu median " + m(percentile(render, 50)) + ", p95 " + m(percentile(render, 95)) + " ms";
    s += "; own over " + b.b_text + " " + num(own_over) + "; interval over " + b.b15_text + " " + num(over15) + ", over " + b.b2_text + " " +
         num(over2) + " (excused " + num(excused) + ")";
    return s;
}


// --- r9 (part 3): --sky-haze -------------------------------------------------------------------

std::optional<SkyHazeMode> parse_sky_haze(const std::string& text) {
    if (text == "pass") {
        return SkyHazeMode::pass;
    }
    if (text == "sky") {
        return SkyHazeMode::sky;
    }
    return std::nullopt;
}

namespace {

std::string glsl_num(double v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.4f", v);
    return buf;
}

}  // namespace

ShaderPatch patch_sky_haze_sky(std::string code) {
    ShaderPatch out;
    const std::string u_anchor = "uniform float atm_horizon_blend = 0.0;\n";
    // The end of sky(): the clouds' mix, the view-only block's and the function's braces.
    const std::string end_anchor = "\t\t\tCOLOR = mix(COLOR, cl.rgb * exposure, atm_cloud);\n\t\t}\n\t}\n}\n";
    const std::size_t u = code.find(u_anchor);
    const std::size_t e = code.find(end_anchor);
    if (u == std::string::npos || e == std::string::npos || code.find(u_anchor, u + 1) != std::string::npos ||
        code.find(end_anchor, e + 1) != std::string::npos || code.find(SKY_HAZE_MARK) != std::string::npos) {
        out.code = std::move(code);
        return out;
    }
    const std::string block = std::string("\t") + std::string(SKY_HAZE_MARK) +
                              ": the canopy's haze, as the low-fog pass drew it on the sky pixels.\n"
                              "\tif (!AT_CUBEMAP_PASS && " + SKY_HAZE_GLOBAL + ".a > 0.0) {\n"
                              "\t\tfloat hz = " + SKY_HAZE_GLOBAL + ".a * mix(" + glsl_num(SKY_HAZE_TOP) + ", 1.0, exp(-max(EYEDIR.y, 0.0) / 0.25));\n"
                              "\t\tCOLOR = mix(COLOR, " + SKY_HAZE_GLOBAL + ".rgb, min(hz, " + glsl_num(LOW_FOG_MAX_ALPHA) + "));\n"
                              "\t}\n";
    // Insert before the function's closing brace (the last line of the anchor).
    code.insert(e + end_anchor.size() - 2, block);
    code.insert(u + u_anchor.size(), std::string("global uniform vec4 ") + SKY_HAZE_GLOBAL + ";\n");
    out.code = std::move(code);
    out.ok = true;
    return out;
}

ShaderPatch patch_sky_haze_pass(std::string code) {
    ShaderPatch out;
    const std::string u_anchor = "uniform float sky_haze_top = 0.4;\n";
    const std::string a_anchor = "\tALPHA = min(a, max_alpha);\n";
    const std::size_t u = code.find(u_anchor);
    const std::size_t a = code.find(a_anchor);
    if (u == std::string::npos || a == std::string::npos || code.find(a_anchor, a + 1) != std::string::npos ||
        code.find(SKY_HAZE_MARK) != std::string::npos) {
        out.code = std::move(code);
        return out;
    }
    code.replace(a, a_anchor.size(), "\tALPHA = min(a, max_alpha) * pass_fade;\n");
    code.insert(u + u_anchor.size(), std::string(SKY_HAZE_MARK) + "\nuniform float pass_fade = 1.0;\n");
    out.code = std::move(code);
    out.ok = true;
    return out;
}

// --- r10 (part 4): --low-fog-lite --------------------------------------------------------------

std::optional<LowFogLite> parse_low_fog_lite(const std::string& text) {
    if (text == "on") {
        return LowFogLite::on;
    }
    if (text == "off") {
        return LowFogLite::off;
    }
    return std::nullopt;
}

double sky_haze_fade_step(double fade, double dt, bool wanted) noexcept {
    if (!wanted) {
        return 0.0;
    }
    return std::clamp(fade + std::max(dt, 0.0) / SKY_HAZE_FADE_S, 0.0, 1.0);
}

// --- r13 (part 7) ----------------------------------------------------------------------------------

std::optional<int> parse_small_plant_shadows(const std::string& text) { return parse_int_range(text, 0, 500); }

double plan_distance_to_box(double x, double z, double x0, double z0, double x1, double z1) noexcept {
    const double dx = x < x0 ? x0 - x : x > x1 ? x - x1 : 0.0;
    const double dz = z < z0 ? z0 - z : z > z1 ? z - z1 : 0.0;
    return std::sqrt(dx * dx + dz * dz);
}

LeanSet lean_default() noexcept {
    LeanSet s;
    s.lod_scale = LEAN_LOD_SCALE;
    s.impostor_scale = LEAN_IMPOSTOR_SCALE;
    s.shadow_distance = LEAN_SHADOW_DISTANCE_M;
    s.small_plant_shadows = LEAN_SMALL_PLANT_SHADOWS_M;
    return s;
}

LeanSet lean_of(const QualityOverrides& q, int small) noexcept {
    LeanSet s;
    s.lod_scale = q.lod_scale;
    s.impostor_scale = q.impostor_scale;
    s.shadow_distance = q.shadow_distance;
    s.small_plant_shadows = small;
    return s;
}

void lean_into(QualityOverrides& q, int& small, const LeanSet& set, bool lean) noexcept {
    q.lod_scale = set.lod_scale;
    q.impostor_scale = set.impostor_scale;
    q.shadow_distance = set.shadow_distance;
    q.keep_split1_m = lean;
    small = set.small_plant_shadows;
}

}  // namespace unmapped::terrain
