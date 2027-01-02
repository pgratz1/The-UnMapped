#include "terrain/texture_set.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <set>
#include <system_error>
#include <utility>

#include <toml.hpp>

#include "terrain/detail.hpp"
#include "worldgen/core/sha256.hpp"

namespace unmapped::terrain {

// 3.1 as built. uv: the source's stated width rounded to 0.5 m (rock at 8 m
// where the scan is under 4 m wide; Rock030 states none: the default 8).
// Headset feedback 1: uv_m is now the drawn repeat. Terrain3D multiplies
// world metres by its control map's UV scale before uv_scale, and our
// control's scale bits 0 decode to 0.5 (main.glsl DECODE_SCALE), so every
// texture was drawn at twice its uv_m: leaf litter and grass twice life
// size at eye height. The ground textures keep their uv_m, now true; the
// rock faces (11, 15, 16) and the generated tiles (0, 13) take twice their
// former value so that they look as before.
const std::array<TextureSlot, TEXTURE_SLOT_COUNT> TEXTURE_SLOTS = {{
    {0, nullptr, 32.0f, 0.0f, 0.0f},
    {1, "Grass004", 1.5f, 0.5f, 0.5f},
    {2, "forest_leaves_03", 2.5f, 0.5f, 0.5f},
    {3, "mud_forest", 2.5f, 0.5f, 0.5f},
    {4, "brown_mud_03", 1.5f, 0.5f, 0.5f},
    {5, "brown_mud_02", 1.5f, 0.5f, 0.5f},
    {6, "grass_ground", 2.5f, 0.5f, 0.5f},
    {7, "coast_land_rocks_01", 20.0f, 0.5f, 0.5f},
    {8, "coast_sand_rocks_02", 15.0f, 0.5f, 0.5f},
    {9, "gray_rocks", 2.0f, 0.5f, 0.5f},
    {10, "dry_ground_01", 4.0f, 0.5f, 0.5f},
    {11, "Rock030", 16.0f, 0.15f, 0.5f},
    {12, "Snow006", 2.5f, 0.5f, 0.5f},
    {13, nullptr, 16.0f, 0.0f, 0.0f},
    {14, "coast_sand_01", 15.0f, 0.5f, 0.5f},
    {15, "rock_08", 16.0f, 0.15f, 0.5f},
    {16, "rock_face", 16.0f, 0.15f, 0.5f},
    {17, "rocks_ground_01", 2.5f, 0.5f, 0.5f},  // V3D-13 r7: scree (no ground type)
}};

const char* map_name(MapKind kind) noexcept {
    switch (kind) {
        case MapKind::colour:
            return "colour";
        case MapKind::height:
            return "height";
        case MapKind::normal_gl:
            return "normal_gl";
        case MapKind::roughness:
            return "roughness";
        case MapKind::ao:
            return "ao";
    }
    return "";
}

const ManifestFile* ManifestAsset::file(MapKind kind) const noexcept {
    for (const ManifestFile& f : files) {
        if (f.map == kind) {
            return &f;
        }
    }
    return nullptr;
}

const ManifestAsset* Manifest::find(std::string_view name) const noexcept {
    for (const ManifestAsset& a : assets) {
        if (a.name == name) {
            return &a;
        }
    }
    return nullptr;
}

std::uint64_t Manifest::total_bytes() const noexcept {
    std::uint64_t sum = 0;
    for (const ManifestAsset& a : assets) {
        for (const ManifestFile& f : a.files) {
            sum += f.bytes;
        }
    }
    return sum;
}

// --- Parsing -------------------------------------------------------------------------------

namespace {

struct Reader {
    std::string error;

    bool fail(const std::string& text) {
        if (error.empty()) {
            error = text;
        }
        return false;
    }

    bool keys_only(const toml::table& t, std::initializer_list<std::string_view> allowed, const std::string& where) {
        for (auto&& [k, v] : t) {
            (void)v;
            if (std::find(allowed.begin(), allowed.end(), k.str()) == allowed.end()) {
                return fail(where + ": unknown key '" + std::string(k.str()) + "'");
            }
        }
        return true;
    }

    bool str(const toml::table& t, std::string_view key, std::string& out, const std::string& where) {
        const toml::node* n = t.get(key);
        if (n == nullptr || !n->is_string()) {
            return fail(where + ": missing or not a string: " + std::string(key));
        }
        out = n->as_string()->get();
        return true;
    }

    bool integer(const toml::table& t, std::string_view key, std::int64_t& out, const std::string& where) {
        const toml::node* n = t.get(key);
        if (n == nullptr || !n->is_integer()) {
            return fail(where + ": missing or not an integer: " + std::string(key));
        }
        out = n->as_integer()->get();
        return true;
    }

    bool number(const toml::table& t, std::string_view key, double& out, const std::string& where) {
        const toml::node* n = t.get(key);
        if (n != nullptr && n->is_integer()) {
            out = static_cast<double>(n->as_integer()->get());
            return true;
        }
        if (n == nullptr || !n->is_floating_point()) {
            return fail(where + ": missing or not a number: " + std::string(key));
        }
        out = n->as_floating_point()->get();
        return true;
    }
};

std::optional<MapKind> map_of(std::string_view s) {
    for (int k = 0; k < MAP_KINDS; ++k) {
        if (s == map_name(static_cast<MapKind>(k))) {
            return static_cast<MapKind>(k);
        }
    }
    return std::nullopt;
}

bool is_hex64(const std::string& s) {
    return s.size() == 64 && std::all_of(s.begin(), s.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

bool power_of_two(int v) { return v > 0 && (v & (v - 1)) == 0; }

}  // namespace

std::optional<Manifest> parse_manifest(std::string_view text, std::string* error) {
    Reader r;
    Manifest m;
    toml::table root;
    try {
        root = toml::parse(text);
    } catch (const toml::parse_error& e) {
        if (error != nullptr) {
            *error = std::string("manifest: ") + std::string(e.description());
        }
        return std::nullopt;
    }
    std::int64_t version = 0;
    std::int64_t budget = 0;
    bool ok = r.keys_only(root, {"version", "budget_bytes", "asset", "licence", "substitution"}, "manifest") &&
              r.integer(root, "version", version, "manifest") && r.integer(root, "budget_bytes", budget, "manifest");
    if (ok && (version != 1 || budget <= 0)) {
        ok = r.fail("manifest: version must be 1 and budget_bytes positive");
    }
    m.version = static_cast<int>(version);
    m.budget_bytes = static_cast<std::uint64_t>(std::max<std::int64_t>(budget, 0));
    const toml::array* assets = ok ? root["asset"].as_array() : nullptr;
    if (ok && assets == nullptr) {
        ok = r.fail("manifest: no [[asset]]");
    }
    std::set<std::string> names;
    if (ok) {
        for (const toml::node& node : *assets) {
            const toml::table* t = node.as_table();
            if (t == nullptr) {
                ok = r.fail("manifest: an asset is not a table");
                break;
            }
            ManifestAsset a;
            const std::string w = "asset";
            ok = r.keys_only(*t, {"name", "source", "page", "licence", "licence_url", "fetched", "size_m", "processing", "file"}, w) &&
                 r.str(*t, "name", a.name, w) && r.str(*t, "source", a.source, w) && r.str(*t, "page", a.page, w) &&
                 r.str(*t, "licence", a.licence, w) && r.str(*t, "licence_url", a.licence_url, w) &&
                 r.str(*t, "fetched", a.fetched, w) && r.number(*t, "size_m", a.size_m, w) &&
                 r.str(*t, "processing", a.processing, w);
            if (!ok) {
                break;
            }
            const std::string wa = "asset " + a.name;
            if (!names.insert(a.name).second) {
                ok = r.fail(wa + ": duplicate asset");
                break;
            }
            const toml::array* files = (*t)["file"].as_array();
            if (files == nullptr) {
                ok = r.fail(wa + ": no [[asset.file]]");
                break;
            }
            for (const toml::node& fn : *files) {
                const toml::table* ft = fn.as_table();
                if (ft == nullptr) {
                    ok = r.fail(wa + ": a file is not a table");
                    break;
                }
                ManifestFile f;
                std::string map;
                std::int64_t bytes = 0;
                std::int64_t width = 0;
                std::int64_t height = 0;
                ok = r.keys_only(*ft, {"map", "file", "url", "bytes", "sha256", "width", "height"}, wa) &&
                     r.str(*ft, "map", map, wa) && r.str(*ft, "file", f.file, wa) && r.str(*ft, "url", f.url, wa) &&
                     r.integer(*ft, "bytes", bytes, wa) && r.str(*ft, "sha256", f.sha256, wa) &&
                     r.integer(*ft, "width", width, wa) && r.integer(*ft, "height", height, wa);
                if (!ok) {
                    break;
                }
                const std::optional<MapKind> kind = map_of(map);
                if (!kind) {
                    ok = r.fail(wa + ": unknown map '" + map + "'");
                    break;
                }
                if (!is_hex64(f.sha256) || bytes <= 0 || width <= 0 || height <= 0 || width > 65536 || height > 65536) {
                    ok = r.fail(wa + ": " + f.file + ": bad sha256, bytes or size");
                    break;
                }
                if (a.file(*kind) != nullptr) {
                    ok = r.fail(wa + ": map '" + map + "' twice");
                    break;
                }
                f.map = *kind;
                f.bytes = static_cast<std::uint64_t>(bytes);
                f.width = static_cast<int>(width);
                f.height = static_cast<int>(height);
                a.files.push_back(std::move(f));
            }
            if (!ok) {
                break;
            }
            m.assets.push_back(std::move(a));
        }
    }
    if (ok) {
        const toml::table* lic = root["licence"].as_table();
        if (lic == nullptr) {
            ok = r.fail("manifest: no [licence]");
        } else {
            ok = r.keys_only(*lic, {"file", "url", "sha256"}, "licence") && r.str(*lic, "file", m.licence_file, "licence") &&
                 r.str(*lic, "url", m.licence_url, "licence") && r.str(*lic, "sha256", m.licence_sha256, "licence");
            if (ok && !is_hex64(m.licence_sha256)) {
                ok = r.fail("licence: bad sha256");
            }
        }
    }
    if (ok) {
        if (const toml::array* subs = root["substitution"].as_array(); subs != nullptr) {
            for (const toml::node& node : *subs) {
                const toml::table* t = node.as_table();
                Substitution s;
                std::int64_t id = 0;
                ok = t != nullptr && r.keys_only(*t, {"id", "planned", "used", "reason"}, "substitution") &&
                     r.integer(*t, "id", id, "substitution") && r.str(*t, "planned", s.planned, "substitution") &&
                     r.str(*t, "used", s.used, "substitution") && r.str(*t, "reason", s.reason, "substitution");
                if (!ok) {
                    r.fail("substitution: not a table");
                    break;
                }
                s.id = static_cast<int>(id);
                m.substitutions.push_back(std::move(s));
            }
        } else if (root.contains("substitution")) {
            ok = r.fail("manifest: substitution is not an array of tables");
        }
    }
    if (!ok) {
        if (error != nullptr) {
            *error = r.error;
        }
        return std::nullopt;
    }
    return m;
}

std::string manifest_structure_problem(const Manifest& m) {
    for (std::size_t i = 1; i < m.assets.size(); ++i) {
        if (!(m.assets[i - 1].name < m.assets[i].name)) {
            return "assets not in ascending name order at " + m.assets[i].name;
        }
    }
    for (const TextureSlot& slot : TEXTURE_SLOTS) {
        if (slot.asset != nullptr && m.find(slot.asset) == nullptr) {
            return std::string("slot ") + std::to_string(slot.id) + "'s asset " + slot.asset + " is not in the manifest";
        }
    }
    for (const ManifestAsset& a : m.assets) {
        if (a.licence != "CC0-1.0") {
            return a.name + ": licence " + a.licence + ", not CC0-1.0";
        }
        if (a.source != "Poly Haven" && a.source != "ambientCG") {
            return a.name + ": source " + a.source + " is neither Poly Haven nor ambientCG";
        }
        for (int k = 0; k < 4; ++k) {
            if (a.file(static_cast<MapKind>(k)) == nullptr) {
                return a.name + ": no " + map_name(static_cast<MapKind>(k)) + " map";
            }
        }
        for (std::size_t i = 1; i < a.files.size(); ++i) {
            if (static_cast<int>(a.files[i - 1].map) >= static_cast<int>(a.files[i].map)) {
                return a.name + ": files not in map order";
            }
        }
        for (const ManifestFile& f : a.files) {
            if (f.width != f.height || !power_of_two(f.width)) {
                return a.name + "/" + f.file + ": " + std::to_string(f.width) + " x " + std::to_string(f.height) +
                       " is not a square power of 2";
            }
            if (f.width != a.files.front().width) {
                return a.name + "/" + f.file + ": a size unlike the asset's other files";
            }
            if (f.bytes > MAX_FILE_BYTES) {
                return a.name + "/" + f.file + ": over 50 MiB";
            }
        }
    }
    if (m.total_bytes() > m.budget_bytes) {
        return "the files' " + std::to_string(m.total_bytes()) + " bytes exceed budget_bytes " + std::to_string(m.budget_bytes);
    }
    return {};
}

namespace {

bool read_file(const std::filesystem::path& p, std::vector<std::uint8_t>& out) {
    std::ifstream in(p, std::ios::binary);
    if (!in) {
        return false;
    }
    out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return true;
}

}  // namespace

std::string manifest_problem(const Manifest& m, const std::filesystem::path& root, bool hashes) {
    if (std::string p = manifest_structure_problem(m); !p.empty()) {
        return p;
    }
    for (const ManifestAsset& a : m.assets) {
        for (const ManifestFile& f : a.files) {
            const std::filesystem::path path = root / a.name / f.file;
            std::error_code ec;
            const std::uintmax_t size = std::filesystem::file_size(path, ec);
            if (ec) {
                return a.name + "/" + f.file + ": missing";
            }
            if (size != f.bytes) {
                return a.name + "/" + f.file + ": " + std::to_string(size) + " bytes, the manifest says " + std::to_string(f.bytes);
            }
            if (hashes) {
                std::vector<std::uint8_t> bytes;
                if (!read_file(path, bytes) || worldgen::sha256_hex(bytes) != f.sha256) {
                    return a.name + "/" + f.file + ": SHA-256 differs from the manifest";
                }
            }
        }
    }
    if (hashes) {
        std::vector<std::uint8_t> bytes;
        if (!read_file(root / m.licence_file, bytes)) {
            return m.licence_file + ": missing";
        }
        if (worldgen::sha256_hex(bytes) != m.licence_sha256) {
            return m.licence_file + ": SHA-256 differs from the manifest";
        }
    }
    return {};
}

// --- Headers ---------------------------------------------------------------------------------

std::optional<ImageHeader> read_image_header(std::span<const std::uint8_t> b) {
    static constexpr std::uint8_t PNG_SIG[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    auto be16 = [&b](std::size_t i) { return static_cast<int>((b[i] << 8) | b[i + 1]); };
    auto be32 = [&b](std::size_t i) {
        return (static_cast<std::uint32_t>(b[i]) << 24) | (static_cast<std::uint32_t>(b[i + 1]) << 16) |
               (static_cast<std::uint32_t>(b[i + 2]) << 8) | static_cast<std::uint32_t>(b[i + 3]);
    };
    if (b.size() >= 26 && std::equal(std::begin(PNG_SIG), std::end(PNG_SIG), b.begin()) && b[12] == 'I' && b[13] == 'H' &&
        b[14] == 'D' && b[15] == 'R') {
        ImageHeader h;
        const std::uint32_t w = be32(16);
        const std::uint32_t hh = be32(20);
        if (w == 0 || hh == 0 || w > 65536 || hh > 65536) {
            return std::nullopt;
        }
        h.w = static_cast<int>(w);
        h.h = static_cast<int>(hh);
        switch (b[25]) {
            case 0:
            case 3:
                h.channels = 1;
                break;
            case 2:
                h.channels = 3;
                break;
            case 4:
                h.channels = 2;
                break;
            case 6:
                h.channels = 4;
                break;
            default:
                return std::nullopt;
        }
        return h;
    }
    if (b.size() < 4 || b[0] != 0xFF || b[1] != 0xD8) {
        return std::nullopt;
    }
    std::size_t i = 2;
    while (i + 4 <= b.size()) {
        if (b[i] != 0xFF) {
            return std::nullopt;
        }
        std::uint8_t marker = b[i + 1];
        if (marker == 0xFF) {  // fill byte
            ++i;
            continue;
        }
        if (marker == 0xD8 || (marker >= 0xD0 && marker <= 0xD7) || marker == 0x01) {
            i += 2;  // no length
            continue;
        }
        if (marker == 0xDA || marker == 0xD9) {
            return std::nullopt;  // scan data before a frame header
        }
        const int len = be16(i + 2);
        if (len < 2 || i + 2 + static_cast<std::size_t>(len) > b.size()) {
            return std::nullopt;
        }
        if (marker == 0xC0 || marker == 0xC2) {
            if (len < 8) {
                return std::nullopt;
            }
            ImageHeader h;
            h.jpeg = true;
            h.h = be16(i + 5);
            h.w = be16(i + 7);
            h.channels = b[i + 9];
            if (h.w == 0 || h.h == 0) {
                return std::nullopt;
            }
            return h;
        }
        i += 2 + static_cast<std::size_t>(len);
    }
    return std::nullopt;
}

// --- Packing ---------------------------------------------------------------------------------

int mip_levels(int S) noexcept {
    int k = 1;
    while ((S >> (k - 1)) > 1) {
        ++k;
    }
    return k;
}

std::size_t mip_offset(int S, int k) noexcept {
    std::size_t off = 0;
    for (int j = 0; j < k; ++j) {
        const std::size_t s = static_cast<std::size_t>(std::max(1, S >> j));
        off += 4 * s * s;
    }
    return off;
}

std::vector<std::uint8_t> pack_albedo(int S, std::span<const std::uint8_t> colour_rgb, std::span<const std::uint8_t> height) {
    const int L = mip_levels(S);
    std::vector<std::uint8_t> out(mip_offset(S, L));
    const std::size_t n0 = static_cast<std::size_t>(S) * static_cast<std::size_t>(S);
    for (std::size_t i = 0; i < n0; ++i) {
        out[4 * i + 0] = colour_rgb[3 * i + 0];
        out[4 * i + 1] = colour_rgb[3 * i + 1];
        out[4 * i + 2] = colour_rgb[3 * i + 2];
        out[4 * i + 3] = height[i];
    }
    for (int k = 1; k < L; ++k) {
        const std::size_t s = static_cast<std::size_t>(std::max(1, S >> k));
        const std::size_t p = static_cast<std::size_t>(std::max(1, S >> (k - 1)));
        const std::uint8_t* src = out.data() + mip_offset(S, k - 1);
        std::uint8_t* dst = out.data() + mip_offset(S, k);
        for (std::size_t y = 0; y < s; ++y) {
            for (std::size_t x = 0; x < s; ++x) {
                const std::size_t a = 4 * ((2 * y) * p + 2 * x);
                const std::size_t b = a + 4;
                const std::size_t c = a + 4 * p;
                const std::size_t d = c + 4;
                for (std::size_t ch = 0; ch < 4; ++ch) {
                    dst[4 * (y * s + x) + ch] =
                        static_cast<std::uint8_t>((src[a + ch] + src[b + ch] + src[c + ch] + src[d + ch] + 2) >> 2);
                }
            }
        }
    }
    return out;
}

std::array<std::int64_t, 3> unit4096(std::int64_t x, std::int64_t y, std::int64_t z) noexcept {
    const std::int64_t d = isqrt64(x * x + y * y + z * z);
    if (d == 0) {
        return {0, 0, 4096};
    }
    // n 4096 / d rounded half up: floor((2 n 4096 + d) / (2 d)).
    return {fdiv(2 * x * 4096 + d, 2 * d), fdiv(2 * y * 4096 + d, 2 * d), fdiv(2 * z * 4096 + d, 2 * d)};
}

std::uint8_t fold_byte(std::int64_t c, int ao) noexcept {
    const std::int64_t q = (255 + static_cast<std::int64_t>(ao)) / 2;
    return static_cast<std::uint8_t>(std::clamp<std::int64_t>(fdiv(255 * 4096 + c * q + 4096, 2 * 4096), 0, 255));
}

std::vector<std::uint8_t> pack_normal(int S, std::span<const std::uint8_t> normal_rgb, std::span<const std::uint8_t> rough,
                                      std::span<const std::uint8_t> ao) {
    const int L = mip_levels(S);
    std::vector<std::uint8_t> out(mip_offset(S, L));
    const std::size_t n0 = static_cast<std::size_t>(S) * static_cast<std::size_t>(S);
    std::vector<std::int32_t> u(3 * n0);
    std::vector<std::uint8_t> a(n0);
    std::vector<std::uint8_t> r(rough.begin(), rough.begin() + static_cast<std::ptrdiff_t>(n0));
    for (std::size_t i = 0; i < n0; ++i) {
        const auto v = unit4096(2 * static_cast<std::int64_t>(normal_rgb[3 * i]) - 255,
                                2 * static_cast<std::int64_t>(normal_rgb[3 * i + 1]) - 255,
                                2 * static_cast<std::int64_t>(normal_rgb[3 * i + 2]) - 255);
        u[3 * i + 0] = static_cast<std::int32_t>(v[0]);
        u[3 * i + 1] = static_cast<std::int32_t>(v[1]);
        u[3 * i + 2] = static_cast<std::int32_t>(v[2]);
        a[i] = ao.empty() ? std::uint8_t{255} : ao[i];
    }
    for (int k = 0; k < L; ++k) {
        const std::size_t s = static_cast<std::size_t>(std::max(1, S >> k));
        if (k > 0) {
            const std::size_t p = 2 * s;
            std::vector<std::int32_t> nu(3 * s * s);
            std::vector<std::uint8_t> na(s * s);
            std::vector<std::uint8_t> nr(s * s);
            for (std::size_t y = 0; y < s; ++y) {
                for (std::size_t x = 0; x < s; ++x) {
                    const std::size_t i00 = (2 * y) * p + 2 * x;
                    const std::size_t idx[4] = {i00, i00 + 1, i00 + p, i00 + p + 1};
                    std::int64_t sum[3] = {0, 0, 0};
                    int sa = 0;
                    int sr = 0;
                    for (const std::size_t j : idx) {
                        sum[0] += u[3 * j];
                        sum[1] += u[3 * j + 1];
                        sum[2] += u[3 * j + 2];
                        sa += a[j];
                        sr += r[j];
                    }
                    const auto v = unit4096(sum[0], sum[1], sum[2]);
                    const std::size_t o = y * s + x;
                    nu[3 * o + 0] = static_cast<std::int32_t>(v[0]);
                    nu[3 * o + 1] = static_cast<std::int32_t>(v[1]);
                    nu[3 * o + 2] = static_cast<std::int32_t>(v[2]);
                    na[o] = static_cast<std::uint8_t>((sa + 2) >> 2);
                    nr[o] = static_cast<std::uint8_t>((sr + 2) >> 2);
                }
            }
            u = std::move(nu);
            a = std::move(na);
            r = std::move(nr);
        }
        std::uint8_t* dst = out.data() + mip_offset(S, k);
        for (std::size_t i = 0; i < s * s; ++i) {
            dst[4 * i + 0] = fold_byte(u[3 * i + 0], a[i]);
            dst[4 * i + 1] = fold_byte(u[3 * i + 1], a[i]);
            dst[4 * i + 2] = fold_byte(u[3 * i + 2], a[i]);
            dst[4 * i + 3] = r[i];
        }
    }
    return out;
}

std::vector<std::uint8_t> upscale_tile(std::span<const std::uint8_t> t, int S) {
    constexpr int T = GROUND_TEXTURE_SIZE;
    std::vector<std::uint8_t> out(4 * static_cast<std::size_t>(S) * static_cast<std::size_t>(S));
    auto px = [&t](int x, int y, int ch) -> std::int64_t {
        return t[4 * (static_cast<std::size_t>(y) * T + static_cast<std::size_t>(x)) + static_cast<std::size_t>(ch)];
    };
    for (int j = 0; j < S; ++j) {
        const std::int64_t py = static_cast<std::int64_t>(j) * 65536 / S;
        const int y0 = static_cast<int>(py >> 8);
        const int y1 = (y0 + 1) & (T - 1);
        const std::int64_t fy = py & 255;
        for (int i = 0; i < S; ++i) {
            const std::int64_t pxx = static_cast<std::int64_t>(i) * 65536 / S;
            const int x0 = static_cast<int>(pxx >> 8);
            const int x1 = (x0 + 1) & (T - 1);
            const std::int64_t fx = pxx & 255;
            for (int ch = 0; ch < 4; ++ch) {
                const std::int64_t v = px(x0, y0, ch) * (256 - fx) * (256 - fy) + px(x1, y0, ch) * fx * (256 - fy) +
                                       px(x0, y1, ch) * (256 - fx) * fy + px(x1, y1, ch) * fx * fy;
                out[4 * (static_cast<std::size_t>(j) * static_cast<std::size_t>(S) + static_cast<std::size_t>(i)) +
                    static_cast<std::size_t>(ch)] = static_cast<std::uint8_t>((v + 32768) >> 16);
            }
        }
    }
    return out;
}

void split_rgba(std::span<const std::uint8_t> rgba, std::vector<std::uint8_t>& rgb, std::vector<std::uint8_t>& a) {
    const std::size_t n = rgba.size() / 4;
    rgb.resize(3 * n);
    a.resize(n);
    for (std::size_t i = 0; i < n; ++i) {
        rgb[3 * i + 0] = rgba[4 * i + 0];
        rgb[3 * i + 1] = rgba[4 * i + 1];
        rgb[3 * i + 2] = rgba[4 * i + 2];
        a[i] = rgba[4 * i + 3];
    }
}

// --- Tint ------------------------------------------------------------------------------------

namespace {

double lin(double u) { return u <= 0.04045 ? u / 12.92 : std::pow((u + 0.055) / 1.055, 2.4); }

const std::array<double, 256>& lin_table() {
    static const std::array<double, 256> table = [] {
        std::array<double, 256> t{};
        for (std::size_t i = 0; i < 256; ++i) {
            t[i] = lin(static_cast<double>(i) / 255.0);
        }
        return t;
    }();
    return table;
}

double luma(const std::array<double, 3>& v) { return 0.2126 * v[0] + 0.7152 * v[1] + 0.0722 * v[2]; }

std::array<double, 3> lin_rgb(std::uint32_t rgb) {
    return {lin_byte(static_cast<std::uint8_t>((rgb >> 16) & 0xFF)), lin_byte(static_cast<std::uint8_t>((rgb >> 8) & 0xFF)),
            lin_byte(static_cast<std::uint8_t>(rgb & 0xFF))};
}

double rho_raw(const std::array<double, 3>& m, std::uint32_t target_rgb, double gain) {
    const double ym = luma(m);
    return ym > 0.0 ? gain * luma(lin_rgb(target_rgb)) / ym : static_cast<double>(TINT_RHO_MAX);
}

std::size_t id_index(int id) { return static_cast<std::size_t>(std::clamp(id, 0, GROUND_TYPE_COUNT - 1)); }

}  // namespace

double lin_byte(std::uint8_t b) noexcept { return lin_table()[b]; }

std::array<double, 3> mean_linear(std::span<const std::uint8_t> rgb) {
    const auto& t = lin_table();
    std::array<double, 3> sum{0.0, 0.0, 0.0};
    const std::size_t n = rgb.size() / 3;
    for (std::size_t i = 0; i < n; ++i) {
        sum[0] += t[rgb[3 * i]];
        sum[1] += t[rgb[3 * i + 1]];
        sum[2] += t[rgb[3 * i + 2]];
    }
    const double d = n > 0 ? static_cast<double>(n) : 1.0;
    return {sum[0] / d, sum[1] / d, sum[2] / d};
}

std::optional<RockCombined> combine_rock_maps(const RockMap& diffuse, const RockMap& rough, const RockMap& normal,
                                              int side) {
    if (side < 1) {
        return std::nullopt;
    }
    const std::uint64_t texels = static_cast<std::uint64_t>(side) * static_cast<std::uint64_t>(side);
    const auto fits = [side, texels](const RockMap& m, std::uint64_t channels) {
        return m.width == side && m.height == side && static_cast<std::uint64_t>(m.bytes.size()) == channels * texels;
    };
    if (!fits(diffuse, 4) || !fits(rough, 1) || !fits(normal, 4)) {
        return std::nullopt;
    }
    RockCombined out;
    out.albedo_rough.assign(diffuse.bytes.begin(), diffuse.bytes.end());
    const std::size_t n = rough.bytes.size();
    std::vector<std::uint8_t> rgb;
    rgb.reserve(3 * n);
    for (std::size_t i = 0; i < n; ++i) {
        rgb.push_back(diffuse.bytes[4 * i]);
        rgb.push_back(diffuse.bytes[4 * i + 1]);
        rgb.push_back(diffuse.bytes[4 * i + 2]);
        out.albedo_rough[4 * i + 3] = rough.bytes[i];
    }
    out.mean = mean_linear(rgb);
    return out;
}

std::uint32_t tint_target(int id, std::uint32_t biome_rgb) noexcept {
    const std::uint32_t t = TINT_TARGET_BY_ID[id_index(id)];
    return t != 0 ? t : biome_rgb;
}

std::array<float, 3> tint_colour(const std::array<double, 3>& m, std::uint32_t biome_rgb, int id, bool macro) {
    const std::size_t i = id_index(id);
    const std::uint32_t target = tint_target(id, biome_rgb);
    const double gain = static_cast<double>(TINT_GAIN_BY_ID[i]);
    const std::array<double, 3> c = lin_rgb(target);
    const double rho = std::clamp(rho_raw(m, target, gain), static_cast<double>(TINT_RHO_MIN), static_cast<double>(TINT_RHO_MAX));
    const double k = static_cast<double>(TINT_K_BY_ID[i]);
    const double mac = macro ? macro_mean_lin(id) : 1.0;
    std::array<float, 3> out{};
    for (std::size_t ch = 0; ch < 3; ++ch) {
        const double mm = std::max(m[ch], 1e-6);
        const double t = (1.0 - k) * mm * rho + k * gain * c[ch];
        out[ch] = static_cast<float>(t / mm / mac);
    }
    return out;
}

bool tint_clamped(const std::array<double, 3>& m, std::uint32_t biome_rgb, int id) {
    const double rho = rho_raw(m, tint_target(id, biome_rgb), static_cast<double>(TINT_GAIN_BY_ID[id_index(id)]));
    return rho < static_cast<double>(TINT_RHO_MIN) || rho > static_cast<double>(TINT_RHO_MAX);
}

// --- Macro and rock patches ------------------------------------------------------------------

namespace {

// patch_key indices of the macro colour (V3D-06 uses 1 to 4, rock patches 5
// and 6; 7 and 8 were the first macro byte's).
enum MacroKey : int {
    K_GROUND_LARGE = 9,
    K_GROUND_MID = 10,
    K_GROUND_SMALL = 11,
    K_GROUND_SHORT = 12,
    K_GROUND_HUE = 13,
    K_ROCK_MASS = 14,
    K_ROCK_MASS_SMALL = 15,
    K_STRATA = 16,
    K_STRATA_FINE = 17,
    K_STRATA_TILT = 18,
    K_ROCK_HUE = 19,
    K_ROCK_SHORT = 20,
};

std::int64_t noise(std::uint64_t seed, int k, std::int32_t lambda, std::int64_t xm, std::int64_t zm) noexcept {
    return noise_octave(patch_key(seed, k), lambda, xm, zm);
}

// 0 at z = 32767, span at z = -32767.
std::int64_t span_drop(std::int64_t span, std::int64_t z) noexcept {
    return (span * (32767 - std::clamp<std::int64_t>(z, -32767, 32767))) >> 16;
}

std::int64_t lean(std::int64_t span, std::int64_t z, int shift) noexcept {
    return z > 0 ? (span * z) >> shift : 0;
}

std::uint8_t byte_of(std::int64_t v) noexcept { return static_cast<std::uint8_t>(std::clamp<std::int64_t>(v, 0, 255)); }

}  // namespace

std::uint32_t rock_share(std::uint32_t control) noexcept {
    const std::uint32_t base = control >> 27;
    const std::uint32_t overlay = (control >> 22) & 0x1Fu;
    const std::uint32_t blend = (control >> 14) & 0xFFu;
    auto rock = [](std::uint32_t id) { return id == 11 || id == 15 || id == 16; };
    if (rock(base)) {
        return rock(overlay) ? 255u : 255u - blend;
    }
    return rock(overlay) ? blend : 0u;
}

std::uint32_t macro_rock_weight(std::uint32_t control, std::int64_t slope) noexcept {
    const std::uint32_t base = control >> 27;
    std::int64_t up = 0;
    if (base == 9) {
        up = UPLAND_SCREE;
    } else if (base == 7 || base == 8 || base == 10) {
        up = std::clamp<std::int64_t>((slope - UPLAND_SLOPE_LO) * 255 / (UPLAND_SLOPE_HI - UPLAND_SLOPE_LO), 0, 255);
    }
    return std::max(rock_share(control), static_cast<std::uint32_t>(up));
}

std::int64_t slope_pm(std::int64_t hl, std::int64_t hr, std::int64_t hu, std::int64_t hd, int s) noexcept {
    const std::int64_t dx = hr - hl;
    const std::int64_t dz = hd - hu;
    return isqrt64(dx * dx + dz * dz) / (2 * static_cast<std::int64_t>(std::max(1, s)));
}

std::array<std::uint8_t, 3> macro_rgb(std::uint64_t seed, const MacroPoint& p) noexcept {
    if (!macro_base(p.control >> 27)) {
        return {255, 255, 255};
    }
    const std::int64_t x = p.xm;
    const std::int64_t z = p.zm;
    // Ground.
    const std::int64_t zl = fdiv(900 * noise(seed, K_GROUND_LARGE, 2048, x, z) + 600 * noise(seed, K_GROUND_MID, 512, x, z) +
                                     400 * noise(seed, K_GROUND_SMALL, 128, x, z),
                                 1000);
    const std::int64_t g = 255 - span_drop(MACRO_GROUND_SPAN, zl) - span_drop(MACRO_SHORT_SPAN, fdiv(1600 * noise(seed, K_GROUND_SHORT, 24, x, z), 1000));
    const std::int64_t gh = noise(seed, K_GROUND_HUE, 1024, x, z);
    const std::int64_t ground[3] = {g - lean(MACRO_HUE, -gh, 15), g, g - lean(MACRO_HUE, gh, 15)};
    const std::int64_t w = macro_rock_weight(p.control, p.slope_pm);
    if (w == 0) {
        return {byte_of(ground[0]), byte_of(ground[1]), byte_of(ground[2])};
    }
    // Rock.
    const std::int64_t mass =
        fdiv(1000 * noise(seed, K_ROCK_MASS, 768, x, z) + 700 * noise(seed, K_ROCK_MASS_SMALL, 128, x, z), 1000);
    const std::int64_t grain = noise(seed, K_ROCK_SHORT, 28, x, z);
    const std::int64_t hq = 100000 + fdiv(p.h_mm, 1000) + fdiv(ROCK_STRATA_TILT_M * noise(seed, K_STRATA_TILT, 1536, x, z), 32767);
    const std::int64_t along = fdiv(x + z, 8);
    const std::int64_t strata = fdiv(900 * noise(seed, K_STRATA, ROCK_STRATA_M, hq, along) +
                                         500 * noise(seed, K_STRATA_FINE, ROCK_STRATA_FINE_M, hq, 2 * along),
                                     1000);
    const std::int64_t slope = std::clamp<std::int64_t>(ROCK_SLOPE_KNEE - p.slope_pm, -1000, 600);
    const std::int64_t t = fdiv(600 * mass + 700 * strata + 400 * grain, 1000) + 10 * slope;
    const std::int64_t r = 255 - span_drop(ROCK_SPAN, t);
    const std::int64_t rh = noise(seed, K_ROCK_HUE, 768, x, z);
    const std::int64_t rock[3] = {r - lean(ROCK_HUE, -rh, 15), r - lean(ROCK_HUE, rh, 16), r - lean(ROCK_HUE, rh, 15)};
    std::array<std::uint8_t, 3> out{};
    for (std::size_t ch = 0; ch < 3; ++ch) {
        out[ch] = byte_of(fdiv(std::clamp<std::int64_t>(ground[ch], 0, 255) * (255 - w) +
                                   std::clamp<std::int64_t>(rock[ch], 0, 255) * w + 127,
                               255));
    }
    return out;
}

double macro_mean_lin(int id) noexcept {
    if (id == 9 || id == 11 || id == 15 || id == 16) {
        return lin_byte(static_cast<std::uint8_t>(ROCK_MID));
    }
    return macro_base(static_cast<std::uint32_t>(id)) ? lin_byte(static_cast<std::uint8_t>(MACRO_MID)) : 1.0;
}

std::uint8_t rock_patch(std::uint64_t seed, std::int64_t xm, std::int64_t zm) noexcept {
    const std::int64_t z = fdiv(700 * static_cast<std::int64_t>(noise_octave(patch_key(seed, 5), 2048, xm, zm)) +
                                    300 * static_cast<std::int64_t>(noise_octave(patch_key(seed, 6), 512, xm, zm)),
                                1000);
    return z < -ROCK_PATCH_T ? 15 : z > ROCK_PATCH_T ? 16 : 11;
}

std::uint8_t macro_scale(std::uint8_t c, std::uint8_t mb) noexcept {
    return static_cast<std::uint8_t>((static_cast<int>(c) * mb + 127) / 255);
}

void apply_rock_patches(const Layout& layout, GroundCells& cells, std::uint64_t seed) {
    const int n = layout.n;
    if (cells.type.size() != static_cast<std::size_t>(n) * static_cast<std::size_t>(n) || cells.rock_variant.size() != cells.type.size()) {
        return;
    }
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            const std::size_t k = static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x);
            if (is_land_type(cells.type[k])) {
                cells.rock_variant[k] = rock_patch(seed, 16 * static_cast<std::int64_t>(x), 16 * static_cast<std::int64_t>(y));
            }
        }
    }
}

void apply_macro_coarse(const Layout& layout, std::span<const std::uint32_t> control, std::span<const std::int16_t> elevation,
                        std::span<std::uint8_t> colours, std::uint64_t seed) {
    const int n = layout.n;
    const std::size_t total = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    if (control.size() != total || colours.size() != 4 * total || elevation.size() != total) {
        return;
    }
    auto h = [&](int x, int y) -> std::int64_t {
        x = std::clamp(x, 0, n - 1);
        y = std::clamp(y, 0, n - 1);
        return relief_mm(elevation[static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x)]);
    };
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            const std::size_t k = static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x);
            if (!macro_base(control[k] >> 27)) {
                continue;
            }
            MacroPoint p;
            p.xm = 16 * static_cast<std::int64_t>(x);
            p.zm = 16 * static_cast<std::int64_t>(y);
            p.h_mm = h(x, y);
            p.slope_pm = slope_pm(h(x - 1, y), h(x + 1, y), h(x, y - 1), h(x, y + 1), 16);
            p.control = control[k];
            const auto m = macro_rgb(seed, p);
            for (std::size_t ch = 0; ch < 3; ++ch) {
                colours[4 * k + ch] = macro_scale(colours[4 * k + ch], m[ch]);
            }
        }
    }
}

// --- Options ---------------------------------------------------------------------------------

std::optional<bool> parse_textures(std::string_view v) {
    if (v == "real") {
        return true;
    }
    if (v == "generated") {
        return false;
    }
    return std::nullopt;
}

std::optional<int> parse_texture_size(std::string_view v) {
    if (v == "2048") {
        return 2048;
    }
    if (v == "1024") {
        return 1024;
    }
    return std::nullopt;
}

std::optional<TextureCompress> parse_texture_compress(std::string_view v) {
    if (v == "bc3") {
        return TextureCompress::bc3;
    }
    if (v == "bc7") {
        return TextureCompress::bc7;
    }
    if (v == "none") {
        return TextureCompress::none;
    }
    return std::nullopt;
}

const char* compress_name(TextureCompress c) noexcept {
    switch (c) {
        case TextureCompress::bc3:
            return "bc3";
        case TextureCompress::bc7:
            return "bc7";
        case TextureCompress::none:
            return "none";
    }
    return "";
}

}  // namespace unmapped::terrain
