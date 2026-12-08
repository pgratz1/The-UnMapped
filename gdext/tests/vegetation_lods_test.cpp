// U230 (V3D-13 part 2, Paul 2026-12-08: a dead tree "heavily distorted in the
// midfield"): every shipped vegetation model's LOD 1 against its LOD 0. The
// Quadra3D dead trees' LOD 1, collapsed from 40,000 to 99,000 triangles to
// 1,500, had merged their twig tubes into large flat sheets: 1.24 to 1.58
// times LOD 0's surface area (every sound model 1.07 or less). The bounds
// also catch a level with a stray transform or the wrong model.
//
// Reads the glb files directly (JSON chunk and binary chunk), no Godot.

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace {

// A minimal JSON value and parser (enough for glTF's JSON chunk).
struct Json {
    enum class Kind { null, boolean, number, string, array, object } kind = Kind::null;
    double num = 0.0;
    std::string str;
    std::vector<Json> arr;
    std::map<std::string, Json> obj;
    [[nodiscard]] const Json* get(const std::string& k) const {
        const auto it = obj.find(k);
        return it == obj.end() ? nullptr : &it->second;
    }
};

class Parser {
public:
    explicit Parser(const std::string& s) : s_(s) {}
    bool parse(Json& out) {
        const bool ok = value(out);
        ws();
        return ok && i_ == s_.size();
    }

private:
    const std::string& s_;
    std::size_t i_ = 0;
    void ws() {
        while (i_ < s_.size() && (s_[i_] == ' ' || s_[i_] == '\n' || s_[i_] == '\r' || s_[i_] == '\t')) {
            ++i_;
        }
    }
    bool string(std::string& out) {
        if (i_ >= s_.size() || s_[i_] != '"') {
            return false;
        }
        ++i_;
        while (i_ < s_.size() && s_[i_] != '"') {
            if (s_[i_] == '\\') {
                ++i_;
                if (i_ >= s_.size()) {
                    return false;
                }
                if (s_[i_] == 'u') {
                    i_ += 4;  // names here are ASCII; an escaped code point is kept as '?'
                    out += '?';
                    ++i_;
                    continue;
                }
            }
            out += s_[i_++];
        }
        if (i_ >= s_.size()) {
            return false;
        }
        ++i_;
        return true;
    }
    bool value(Json& v) {
        ws();
        if (i_ >= s_.size()) {
            return false;
        }
        const char c = s_[i_];
        if (c == '{') {
            v.kind = Json::Kind::object;
            ++i_;
            ws();
            if (i_ < s_.size() && s_[i_] == '}') {
                ++i_;
                return true;
            }
            for (;;) {
                ws();
                std::string k;
                if (!string(k)) {
                    return false;
                }
                ws();
                if (i_ >= s_.size() || s_[i_] != ':') {
                    return false;
                }
                ++i_;
                if (!value(v.obj[k])) {
                    return false;
                }
                ws();
                if (i_ < s_.size() && s_[i_] == ',') {
                    ++i_;
                    continue;
                }
                if (i_ < s_.size() && s_[i_] == '}') {
                    ++i_;
                    return true;
                }
                return false;
            }
        }
        if (c == '[') {
            v.kind = Json::Kind::array;
            ++i_;
            ws();
            if (i_ < s_.size() && s_[i_] == ']') {
                ++i_;
                return true;
            }
            for (;;) {
                v.arr.emplace_back();
                if (!value(v.arr.back())) {
                    return false;
                }
                ws();
                if (i_ < s_.size() && s_[i_] == ',') {
                    ++i_;
                    continue;
                }
                if (i_ < s_.size() && s_[i_] == ']') {
                    ++i_;
                    return true;
                }
                return false;
            }
        }
        if (c == '"') {
            v.kind = Json::Kind::string;
            return string(v.str);
        }
        for (const char* w : {"true", "false", "null"}) {
            if (s_.compare(i_, std::strlen(w), w) == 0) {
                v.kind = w[0] == 'n' ? Json::Kind::null : Json::Kind::boolean;
                v.num = w[0] == 't' ? 1.0 : 0.0;
                i_ += std::strlen(w);
                return true;
            }
        }
        const std::size_t b = i_;
        while (i_ < s_.size() && (std::strchr("+-.eE0123456789", s_[i_]) != nullptr)) {
            ++i_;
        }
        if (i_ == b) {
            return false;
        }
        v.kind = Json::Kind::number;
        v.num = std::stod(s_.substr(b, i_ - b));
        return true;
    }
};

std::uint32_t u32(const std::vector<char>& b, std::size_t at) {
    std::uint32_t v = 0;
    std::memcpy(&v, b.data() + at, 4);
    return v;
}

struct LodStats {
    bool found = false;
    bool transformed = false;
    double area = 0.0;
    std::array<double, 3> lo{1e30, 1e30, 1e30};
    std::array<double, 3> hi{-1e30, -1e30, -1e30};
};

// LOD stats of the nodes named lod0 and lod1; empty string on success, else the problem.
std::string read_lods(const std::filesystem::path& file, std::array<LodStats, 2>& out) {
    std::ifstream in(file, std::ios::binary);
    const std::vector<char> b((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (b.size() < 28 || std::memcmp(b.data(), "glTF", 4) != 0) {
        return "not a glb";
    }
    const std::uint32_t jl = u32(b, 12);
    const std::string js(b.data() + 20, jl);
    const std::size_t bo = 20 + jl;
    if (bo + 8 > b.size()) {
        return "no binary chunk";
    }
    const std::uint32_t bl = u32(b, bo);
    const char* bin = b.data() + bo + 8;
    if (bo + 8 + bl > b.size()) {
        return "binary chunk cut short";
    }
    Json j;
    if (!Parser(js).parse(j)) {
        return "JSON does not parse";
    }
    const Json* nodes = j.get("nodes");
    const Json* meshes = j.get("meshes");
    const Json* accs = j.get("accessors");
    const Json* views = j.get("bufferViews");
    if (nodes == nullptr || meshes == nullptr || accs == nullptr || views == nullptr) {
        return "no nodes, meshes, accessors or buffer views";
    }
    // An accessor's element k, component c, as a double.
    auto element = [&](const Json& a, std::size_t k, std::size_t c, std::size_t n) -> double {
        const Json& v = views->arr.at(static_cast<std::size_t>(a.get("bufferView")->num));
        const std::size_t ct = static_cast<std::size_t>(a.get("componentType")->num);
        const std::size_t cs = ct == 5126 || ct == 5125 ? 4 : ct == 5123 ? 2 : 1;
        const Json* st = v.get("byteStride");
        const std::size_t stride = st != nullptr ? static_cast<std::size_t>(st->num) : cs * n;
        const std::size_t at = (v.get("byteOffset") != nullptr ? static_cast<std::size_t>(v.get("byteOffset")->num) : 0) +
                               (a.get("byteOffset") != nullptr ? static_cast<std::size_t>(a.get("byteOffset")->num) : 0) + k * stride + c * cs;
        if (at + cs > bl) {
            return std::nan("");
        }
        if (ct == 5126) {
            float f = 0.0f;
            std::memcpy(&f, bin + at, 4);
            return static_cast<double>(f);
        }
        if (ct == 5125) {
            std::uint32_t x = 0;
            std::memcpy(&x, bin + at, 4);
            return static_cast<double>(x);
        }
        if (ct == 5123) {
            std::uint16_t x = 0;
            std::memcpy(&x, bin + at, 2);
            return static_cast<double>(x);
        }
        return static_cast<double>(static_cast<unsigned char>(bin[at]));
    };
    for (const Json& node : nodes->arr) {
        const Json* name = node.get("name");
        if (name == nullptr || node.get("mesh") == nullptr || (name->str != "lod0" && name->str != "lod1")) {
            continue;
        }
        LodStats& s = out[name->str == "lod0" ? 0 : 1];
        s.found = true;
        s.transformed = node.get("matrix") != nullptr || node.get("rotation") != nullptr || node.get("scale") != nullptr ||
                        node.get("translation") != nullptr;
        const Json& mesh = meshes->arr.at(static_cast<std::size_t>(node.get("mesh")->num));
        for (const Json& prim : mesh.get("primitives")->arr) {
            const Json& pa = accs->arr.at(static_cast<std::size_t>(prim.get("attributes")->get("POSITION")->num));
            const auto np = static_cast<std::size_t>(pa.get("count")->num);
            std::vector<std::array<double, 3>> p(np);
            for (std::size_t k = 0; k < np; ++k) {
                for (std::size_t c = 0; c < 3; ++c) {
                    p[k][c] = element(pa, k, c, 3);
                    s.lo[c] = std::min(s.lo[c], p[k][c]);
                    s.hi[c] = std::max(s.hi[c], p[k][c]);
                }
            }
            std::vector<std::size_t> idx;
            if (const Json* ia = prim.get("indices")) {
                const Json& a = accs->arr.at(static_cast<std::size_t>(ia->num));
                const auto ni = static_cast<std::size_t>(a.get("count")->num);
                for (std::size_t k = 0; k < ni; ++k) {
                    idx.push_back(static_cast<std::size_t>(element(a, k, 0, 1)));
                }
            } else {
                for (std::size_t k = 0; k < np; ++k) {
                    idx.push_back(k);
                }
            }
            for (std::size_t t = 0; t + 2 < idx.size(); t += 3) {
                if (idx[t] >= np || idx[t + 1] >= np || idx[t + 2] >= np) {
                    return "an index out of range";
                }
                const auto& a = p[idx[t]];
                const auto& q = p[idx[t + 1]];
                const auto& r = p[idx[t + 2]];
                const double ux = q[0] - a[0], uy = q[1] - a[1], uz = q[2] - a[2];
                const double vx = r[0] - a[0], vy = r[1] - a[1], vz = r[2] - a[2];
                const double cx = uy * vz - uz * vy, cy = uz * vx - ux * vz, cz = ux * vy - uy * vx;
                s.area += 0.5 * std::sqrt(cx * cx + cy * cy + cz * cz);
            }
        }
    }
    return {};
}

}  // namespace

TEST_CASE("U230 (V3D-13 part 2) every vegetation model's LOD 1 against its LOD 0: area and bounds") {
    const std::filesystem::path root = std::filesystem::path(UNMAPPED_SOURCE_DIR) / "game" / "assets" / "vegetation";
    REQUIRE(std::filesystem::is_directory(root));
    std::vector<std::filesystem::path> files;
    for (const auto& d : std::filesystem::directory_iterator(root)) {
        const std::filesystem::path f = d.path() / (d.path().filename().string() + ".glb");
        if (d.is_directory() && std::filesystem::exists(f)) {
            files.push_back(f);
        }
    }
    std::sort(files.begin(), files.end());
    CHECK(files.size() >= 70);
    int pairs = 0;
    double worst_area = 0.0;
    for (const auto& f : files) {
        std::array<LodStats, 2> s{};
        const std::string problem = read_lods(f, s);
        INFO(f.filename().string());
        REQUIRE(problem.empty());
        REQUIRE(s[0].found);
        if (!s[1].found) {
            continue;
        }
        ++pairs;
        CHECK_FALSE(s[0].transformed);
        CHECK_FALSE(s[1].transformed);
        // No sheets: a reduced level does not gain surface (sound models 1.07 at most, the broken 1.24 and more).
        const double ratio = s[1].area / std::max(s[0].area, 1e-9);
        worst_area = std::max(worst_area, ratio);
        INFO("LOD 1 area / LOD 0 area " << ratio);
        CHECK(ratio <= 1.15);
        // Bounds: LOD 1's box within LOD 0's, widened by 0.3 of its height (thinned cards are scaled up: 0.26 at most).
        const double h = s[0].hi[1] - s[0].lo[1];
        REQUIRE(h > 0.0);
        for (std::size_t c = 0; c < 3; ++c) {
            INFO("axis " << c << ": LOD 0 " << s[0].lo[c] << " to " << s[0].hi[c] << ", LOD 1 " << s[1].lo[c] << " to " << s[1].hi[c]);
            CHECK(s[1].lo[c] >= s[0].lo[c] - 0.3 * h);
            CHECK(s[1].hi[c] <= s[0].hi[c] + 0.3 * h);
        }
    }
    CHECK(pairs >= 70);
    MESSAGE("U230: " << pairs << " models with LOD 0 and 1, largest LOD 1 / LOD 0 area " << worst_area);
}
