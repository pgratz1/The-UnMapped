#include "terrain/moods.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>

#include "terrain/corruption.hpp"
#include "terrain/ground.hpp"
#include "terrain/look.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/db/result.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/history/timeline.hpp"

namespace unmapped::terrain {

namespace history = worldgen::history;

// --- 6.1 ------------------------------------------------------------------------------------

MoodValues biome_mood_indicators(std::string_view key) noexcept {
    MoodValues v{};
    if (key == "blighted_waste") {
        v[mi(Mood::corrupt)] = BLIGHTED_WASTE_CORRUPT;
    } else if (key == "marsh" || key == "fen") {
        v[mi(Mood::mist)] = 1000;
    } else if (key == "wet_woodland") {
        v[mi(Mood::mist)] = 700;
        v[mi(Mood::canopy)] = 1000;
    } else if (key == "highland_moor") {
        v[mi(Mood::moor)] = 1000;
    } else if (key == "steppe") {
        v[mi(Mood::steppe)] = 1000;
    } else if (key == "temperate_forest") {
        v[mi(Mood::canopy)] = 1000;
    } else if (key == "alpine") {
        v[mi(Mood::high)] = 1000;
    }
    return v;
}

void MoodField::set_biome_key(std::int64_t id, std::string_view key) noexcept {
    if (id >= 0 && id < 256) {
        by_biome[static_cast<std::size_t>(id)] = biome_mood_indicators(key);
    }
}

void MoodField::set_fairy(const FairyFacts& f) {
    faeries = f.faeries;
    fairy_region.clear();
    for (const std::int64_t r : f.regions) {
        if (r >= 0 && r < 65536) {
            if (fairy_region.size() <= static_cast<std::size_t>(r)) {
                fairy_region.resize(static_cast<std::size_t>(r) + 1, 0);
            }
            fairy_region[static_cast<std::size_t>(r)] = 1;
        }
    }
    fairy_places = f.settlements;
}

MoodValues mood_indicators(const MoodField& f, int x, int y) noexcept {
    MoodValues v{};
    if (x < 0 || y < 0 || x >= f.n || y >= f.n) {
        return v;
    }
    const std::size_t c = static_cast<std::size_t>(y) * static_cast<std::size_t>(f.n) + static_cast<std::size_t>(x);
    if (c < f.biome.size()) {
        v = f.by_biome[f.biome[c]];
    }
    if (c < f.corruption.size()) {
        v[mi(Mood::corrupt)] = std::max(v[mi(Mood::corrupt)], static_cast<int>(f.corruption[c]));
    }
    int fairy = 0;
    if (c < f.region.size()) {
        const std::uint16_t r = f.region[c];
        if (r < f.fairy_region.size() && f.fairy_region[r] != 0) {
            fairy = FAIRY_REGION_INDICATOR;
        }
    }
    for (const FairyFacts::Place& p : f.fairy_places) {
        const std::int64_t dx = 16 * static_cast<std::int64_t>(x - p.x);
        const std::int64_t dy = 16 * static_cast<std::int64_t>(y - p.y);
        if (std::abs(dx) >= FAIRY_FALL_R1 || std::abs(dy) >= FAIRY_FALL_R1) {
            continue;
        }
        const std::int64_t d = isqrt64(dx * dx + dy * dy);
        fairy = std::max(fairy, corruption_fall(d, FAIRY_FALL_R0, FAIRY_FALL_R1));
    }
    v[mi(Mood::fairy_standin)] = fairy;
    return v;
}

FairyFacts fairy_facts(const history::LoadedHistory& h, std::int64_t year) {
    FairyFacts out;
    std::int64_t faerie = -1;
    for (const worldgen::db::RaceRow& r : h.tables.races) {
        if (r.key == "faerie") {
            faerie = r.id;
        }
    }
    if (faerie < 0) {
        return out;
    }
    const history::HistoryView& view = h.view;
    const history::Timeline& tl = h.timeline;
    const auto civ_is_faerie = [&view, faerie](std::int64_t civ) {
        if (civ == 0) {
            return false;
        }
        const auto info = view.civilization_info(civ);
        return info && info->race == faerie;
    };
    for (const std::int64_t region : tl.region_ids()) {
        if (civ_is_faerie(tl.region_holder(region, year).civ)) {
            out.regions.push_back(region);
        }
    }
    std::sort(out.regions.begin(), out.regions.end());
    for (const worldgen::db::SettlementRow& s : h.tables.settlements) {
        const history::SettlementState st = tl.settlement_state(s.id, year);
        if (!st.exists || st.ending != 0) {
            continue;
        }
        bool fae = civ_is_faerie(st.owner);
        if (!fae) {
            for (const history::RaceShare& share : tl.settlement_races(s.id, year)) {
                if (share.race == faerie && share.share >= FAIRY_SHARE_MIN) {
                    fae = true;
                }
            }
        }
        if (fae) {
            out.settlements.push_back(FairyFacts::Place{static_cast<int>(s.x), static_cast<int>(s.y), s.id});
        }
    }
    out.faeries = !out.regions.empty() || !out.settlements.empty();
    return out;
}

FairyFacts load_fairy_facts(const worldgen::db::WorldReader& reader, std::optional<std::int64_t> year) {
    try {
        worldgen::db::Result<history::LoadedHistory> loaded = history::load_history(reader);
        if (!loaded.ok()) {
            return {};
        }
        const history::LoadedHistory& h = loaded.value();
        const std::int64_t end = h.timeline.end_year();
        return fairy_facts(h, year ? std::clamp<std::int64_t>(*year, 0, end) : end);
    } catch (const std::exception&) {
        return {};
    }
}

// --- 6.2 ------------------------------------------------------------------------------------

MoodValues mood_kernel(const MoodField& f, int x, int y, int radius_m) {
    const int reach = (radius_m - 1) / 16;
    std::array<std::int64_t, MOOD_COUNT> sum{};
    std::int64_t wsum = 0;
    for (int qy = y - reach; qy <= y + reach; ++qy) {
        if (qy < 0 || qy >= f.n) {
            continue;
        }
        for (int qx = x - reach; qx <= x + reach; ++qx) {
            if (qx < 0 || qx >= f.n) {
                continue;
            }
            const std::int64_t dx = 16 * static_cast<std::int64_t>(qx - x);
            const std::int64_t dy = 16 * static_cast<std::int64_t>(qy - y);
            const std::int64_t d = isqrt64(dx * dx + dy * dy);
            if (d >= radius_m) {
                continue;
            }
            const std::int64_t w = radius_m - d;
            const MoodValues i = mood_indicators(f, qx, qy);
            for (std::size_t m = 0; m < MOOD_COUNT; ++m) {
                sum[m] += w * i[m];
            }
            wsum += w;
        }
    }
    MoodValues k{};
    if (wsum > 0) {
        for (std::size_t m = 0; m < MOOD_COUNT; ++m) {
            k[m] = static_cast<int>(sum[m] / wsum);
        }
    }
    return k;
}

// --- 6.3 ------------------------------------------------------------------------------------

namespace {

std::int64_t floor_div(std::int64_t a, std::int64_t b) noexcept {
    std::int64_t q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0))) {
        --q;
    }
    return q;
}

}  // namespace

MoodCell mood_cell(std::int64_t x_mm, std::int64_t z_mm, int n) noexcept {
    const std::int64_t N = n;
    const std::int64_t hi = std::max<std::int64_t>(0, N - 2);
    MoodCell c;
    const std::int64_t i0 = std::clamp<std::int64_t>(floor_div(x_mm + 8000 * N, 16000), 0, hi);
    const std::int64_t j0 = std::clamp<std::int64_t>(floor_div(z_mm + 8000 * N, 16000), 0, hi);
    c.i0 = static_cast<int>(i0);
    c.j0 = static_cast<int>(j0);
    c.fx = std::clamp<std::int64_t>(x_mm - (16000 * i0 - 8000 * N), 0, 16000);
    c.fz = std::clamp<std::int64_t>(z_mm - (16000 * j0 - 8000 * N), 0, 16000);
    return c;
}

MoodValues mood_bilinear(const std::array<MoodValues, 4>& k, std::int64_t fx, std::int64_t fz) noexcept {
    constexpr std::int64_t S = 16000;
    MoodValues w{};
    for (std::size_t m = 0; m < MOOD_COUNT; ++m) {
        const std::int64_t v = static_cast<std::int64_t>(k[0][m]) * (S - fx) * (S - fz) + static_cast<std::int64_t>(k[1][m]) * fx * (S - fz) +
                               static_cast<std::int64_t>(k[2][m]) * (S - fx) * fz + static_cast<std::int64_t>(k[3][m]) * fx * fz;
        w[m] = static_cast<int>(v / (S * S));
    }
    return w;
}

int mood_ground_factor(std::int64_t above_mm) noexcept {
    if (above_mm <= 40000) {
        return 1000;
    }
    if (above_mm >= 300000) {
        return 0;
    }
    return static_cast<int>((300000 - above_mm) * 1000 / 260000);
}

int mood_canopy_factor(std::int64_t above_mm) noexcept {
    if (above_mm <= 12000) {
        return 1000;
    }
    if (above_mm >= 35000) {
        return 0;
    }
    return static_cast<int>((35000 - above_mm) * 1000 / 23000);
}

MoodValues mood_altitude(const MoodValues& w, std::int64_t above_mm) noexcept {
    const int g = mood_ground_factor(above_mm);
    const int h = mood_canopy_factor(above_mm);
    MoodValues out = w;
    for (const Mood m : {Mood::corrupt, Mood::mist, Mood::moor, Mood::steppe, Mood::fairy_standin}) {
        out[mi(m)] = w[mi(m)] * g / 1000;
    }
    out[mi(Mood::canopy)] = w[mi(Mood::canopy)] * h / 1000;
    out[mi(Mood::high)] = std::max(w[mi(Mood::high)], 1000 - g);
    return out;
}

const MoodValues& MoodKernelCache::get(const MoodField& f, int x, int y, int radius_m) {
    for (const Entry& e : entries_) {
        if (e.x == x && e.y == y && e.r == radius_m) {
            return e.k;
        }
    }
    if (entries_.size() >= CAPACITY) {
        entries_.erase(entries_.begin());
    }
    entries_.push_back(Entry{x, y, radius_m, mood_kernel(f, x, y, radius_m)});
    ++computed_;
    return entries_.back().k;
}

MoodValues mood_weights(const MoodField& f, MoodKernelCache& cache, std::int64_t x_mm, std::int64_t z_mm, std::int64_t above_mm,
                        int radius_m, unsigned off) {
    if (f.n < 2 || (off & MOODS_ALL) == MOODS_ALL) {
        return MoodValues{};
    }
    const MoodCell c = mood_cell(x_mm, z_mm, f.n);
    const std::array<MoodValues, 4> k = {cache.get(f, c.i0, c.j0, radius_m), cache.get(f, c.i0 + 1, c.j0, radius_m),
                                         cache.get(f, c.i0, c.j0 + 1, radius_m), cache.get(f, c.i0 + 1, c.j0 + 1, radius_m)};
    MoodValues w = mood_altitude(mood_bilinear(k, c.fx, c.fz), above_mm);
    for (std::size_t m = 0; m < MOOD_COUNT; ++m) {
        if ((off & (1u << m)) != 0) {
            w[m] = 0;
        }
    }
    return w;
}

// --- 6.4, 6.5 ---------------------------------------------------------------------------------

// Columns: fog end (m, or factor for steppe and high), fog begin, sun x,
// ambient x, saturation delta, wind delta. As tuned in r6 (6.10).
const std::array<MoodTarget, MOOD_COUNT> MOOD_TARGETS = {{
    {700.0, 25.0, 0.50, 0.62, -0.26, -105},    // corrupt (r13 wind -150 -> -105: with the canopy about 0.03 in the evil wood) (r7: fog end 1,100 -> 700, begin 40 -> 25, saturation -0.18 -> -0.26)
    {900.0, 20.0, 0.85, 1.00, -0.05, -100},    // mist
    {2500.0, 150.0, 0.75, 1.00, -0.06, 100},   // moor
    {1.6, 1.6, 1.00, 1.00, 0.0, 300},          // steppe (extends)
    {1800.0, 60.0, 0.80, 0.85, -0.03, -115},   // canopy (r13 wind -200 -> -115: a closed wood 0.135, alive)
    {1.5, 1.5, 1.05, 1.00, 0.04, 200},         // high (extends)
    {7000.0, 250.0, 1.00, 1.06, 0.06, 0},      // fairy_standin (r9 6.14: lighter; r6 fog end 3,000, begin 100, ambient 1.10, saturation +0.10)
}};

namespace {

double lerp(double a, double b, double t) noexcept { return a + (b - a) * t; }
Rgb lerp3(const Rgb& a, const Rgb& b, double t) noexcept { return {lerp(a[0], b[0], t), lerp(a[1], b[1], t), lerp(a[2], b[2], t)}; }
Rgb scale3(const Rgb& a, double k) noexcept { return {a[0] * k, a[1] * k, a[2] * k}; }
double luma(const Rgb& c) noexcept { return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]; }

}  // namespace

double mood_light_level(const LightRow& row) noexcept {
    const Rgb day = light_at(39.0).horizon;
    return std::clamp(std::min(luma(row.horizon) / luma(day), sea_light_factor(row)), 0.0, 1.0);
}

MoodLook mood_combine(const MoodBase& b, const MoodValues& wpm) {
    std::array<double, MOOD_COUNT> w{};
    for (std::size_t m = 0; m < MOOD_COUNT; ++m) {
        w[m] = static_cast<double>(std::clamp(wpm[m], 0, 1000)) / 1000.0;
    }
    MoodLook out;
    // Reducing moods: the nearest fog any of them asks for (order-independent).
    double v = b.fog_end;
    double bg = b.fog_begin;
    for (const Mood m : {Mood::corrupt, Mood::mist, Mood::moor, Mood::canopy, Mood::fairy_standin}) {
        const MoodTarget& t = MOOD_TARGETS[mi(m)];
        v = std::min(v, lerp(b.fog_end, t.fog_end, w[mi(m)]));
        bg = std::min(bg, lerp(b.fog_begin, t.fog_begin, w[mi(m)]));
    }
    // Extending moods: the largest extension.
    double ext_end = 0.0;
    double ext_begin = 0.0;
    for (const Mood m : {Mood::steppe, Mood::high}) {
        const MoodTarget& t = MOOD_TARGETS[mi(m)];
        ext_end = std::max(ext_end, w[mi(m)] * (t.fog_end - 1.0));
        ext_begin = std::max(ext_begin, w[mi(m)] * (t.fog_begin - 1.0));
    }
    out.fog_end = v * (1.0 + ext_end);
    out.fog_begin = bg * (1.0 + ext_begin);
    // Factors: products (order-independent).
    double sun = 1.0;
    double amb = 1.0;
    double sat = b.saturation;
    for (std::size_t m = 0; m < MOOD_COUNT; ++m) {
        sun *= lerp(1.0, MOOD_TARGETS[m].sun, w[m]);
        amb *= lerp(1.0, MOOD_TARGETS[m].ambient, w[m]);
        sat += w[m] * MOOD_TARGETS[m].saturation;
    }
    out.sun_factor = sun;
    out.sun_energy = b.sun_energy * sun;
    out.ambient_energy = std::max(AMBIENT_FLOOR, b.ambient_energy * amb);
    out.saturation = std::clamp(sat, SATURATION_MIN, SATURATION_MAX);
    // Colours in the fixed order mist, moor, canopy, fairy, high, corrupt (r7: corrupt last).
    // The absolute colours of 6.4 are day colours: scaled by the light level,
    // so a mood never lightens the night's fog.
    Rgb c = b.fog;
    c = lerp3(c, scale3(b.fog, MOOD_MIST_LIGHTER), w[mi(Mood::mist)]);
    c = lerp3(c, scale3(MOOD_MOOR_GREY, b.light), w[mi(Mood::moor)]);
    c = lerp3(c, scale3(MOOD_CANOPY_FOG, b.light), w[mi(Mood::canopy)]);
    c = lerp3(c, scale3(MOOD_FAIRY_FOG, b.light), w[mi(Mood::fairy_standin)]);
    c = lerp3(c, lerp3(c, b.zenith, MOOD_HIGH_ZENITH), w[mi(Mood::high)]);
    // r7: corrupt last, so a canopy over corrupted ground no longer hides it.
    c = lerp3(c, scale3(MOOD_CORRUPT_FOG, b.light), w[mi(Mood::corrupt)]);
    for (double& ch : c) {
        ch = std::clamp(ch, 0.0, 1.0);
    }
    out.fog = c;
    Rgb a = b.ambient_colour;
    a = lerp3(a, MOOD_CORRUPT_AMBIENT, w[mi(Mood::corrupt)]);
    a = lerp3(a, MOOD_CANOPY_AMBIENT, w[mi(Mood::canopy)]);
    a = lerp3(a, MOOD_FAIRY_AMBIENT, w[mi(Mood::fairy_standin)]);
    out.ambient_colour = a;
    out.height_fog_density = MOOD_MIST_HEIGHT_DENSITY * w[mi(Mood::mist)];
    out.sun_scatter = MOOD_FAIRY_SCATTER * w[mi(Mood::fairy_standin)];
    out.cloud_cover = b.cloud_cover > 0.0 ? std::min(1.0, b.cloud_cover + MOOD_MOOR_CLOUD * w[mi(Mood::moor)]) : 0.0;
    // r7 6.11: the corrupt light's colour, the low fog, the sky's haze.
    out.sun_tint = lerp3(Rgb{1.0, 1.0, 1.0}, MOOD_CORRUPT_SUN_TINT, w[mi(Mood::corrupt)]);
    double low = 0.0;
    for (std::size_t m = 0; m < MOOD_COUNT; ++m) {
        low = std::max(low, w[m] * MOOD_LOW_FOG[m]);
    }
    out.low_fog = low;
    const double base_share = depth_fog_share(SKY_HAZE_REF_M, b.fog_begin, b.fog_end);
    const double share = depth_fog_share(SKY_HAZE_REF_M, out.fog_begin, out.fog_end);
    out.sky_haze = share > base_share ? std::clamp(SKY_HAZE_GAIN * (share - base_share) / (1.0 - base_share), 0.0, 1.0) : 0.0;
    return out;
}

double depth_fog_share(double d, double begin, double end) noexcept {
    if (end <= begin) {
        return d >= end ? static_cast<double>(FOG8_DENSITY) : 0.0;
    }
    const double t = std::clamp((d - begin) / (end - begin), 0.0, 1.0);
    return static_cast<double>(FOG8_DENSITY) * std::pow(t, static_cast<double>(FOG8_CURVE));
}

double low_ground_level(std::vector<float> heights) {
    if (heights.empty()) {
        return 0.0;
    }
    const std::size_t k = heights.size() * static_cast<std::size_t>(LOW_GROUND_PERMILLE) / 1000u;
    std::nth_element(heights.begin(), heights.begin() + static_cast<std::ptrdiff_t>(k), heights.end());
    return static_cast<double>(heights[k]);
}

// --- 10.1 -----------------------------------------------------------------------------------

std::optional<unsigned> parse_moods(std::string_view text) {
    if (text == "on") {
        return 0u;
    }
    if (text == "off") {
        return MOODS_ALL;
    }
    if (text.empty()) {
        return std::nullopt;
    }
    unsigned off = 0;
    std::size_t pos = 0;
    while (true) {
        const std::size_t comma = text.find(',', pos);
        const std::string_view item = text.substr(pos, comma == std::string_view::npos ? std::string_view::npos : comma - pos);
        bool found = false;
        for (std::size_t m = 0; m < MOOD_COUNT; ++m) {
            if (item == MOOD_IDS[m]) {
                off |= 1u << m;
                found = true;
            }
        }
        if (!found) {
            return std::nullopt;
        }
        if (comma == std::string_view::npos) {
            break;
        }
        pos = comma + 1;
    }
    return off;
}

std::optional<int> parse_mood_radius(std::string_view text) {
    if (text.empty() || text.size() > 4) {
        return std::nullopt;
    }
    int v = 0;
    for (const char ch : text) {
        if (ch < '0' || ch > '9') {
            return std::nullopt;
        }
        v = v * 10 + (ch - '0');
    }
    if (v < MOOD_RADIUS_MIN || v > MOOD_RADIUS_MAX) {
        return std::nullopt;
    }
    return v;
}

std::optional<FogMode> parse_fog_mode(std::string_view text) noexcept {
    if (text == "depth") {
        return FogMode::depth;
    }
    if (text == "volumetric") {
        return FogMode::volumetric;
    }
    return std::nullopt;
}

// --- 6.7 ------------------------------------------------------------------------------------

std::vector<FogBox> fog_boxes(const MoodField& f, int head_x, int head_y, int radius_m, unsigned off) {
    std::vector<FogBox> out;
    const bool mist = (off & (1u << mi(Mood::mist))) == 0;
    const bool corrupt = (off & (1u << mi(Mood::corrupt))) == 0;
    if (f.n < VOLUME_BLOCK_CELLS || (!mist && !corrupt)) {
        return out;
    }
    const int blocks = f.n / VOLUME_BLOCK_CELLS;
    const int reach = VOLUME_REACH_M / (16 * VOLUME_BLOCK_CELLS) + 1;
    const int hbx = head_x / VOLUME_BLOCK_CELLS;
    const int hby = head_y / VOLUME_BLOCK_CELLS;
    for (int by = std::max(0, hby - reach); by <= std::min(blocks - 1, hby + reach); ++by) {
        for (int bx = std::max(0, hbx - reach); bx <= std::min(blocks - 1, hbx + reach); ++bx) {
            const int cx = bx * VOLUME_BLOCK_CELLS + VOLUME_BLOCK_CELLS / 2;
            const int cy = by * VOLUME_BLOCK_CELLS + VOLUME_BLOCK_CELLS / 2;
            const std::int64_t dx = 16 * static_cast<std::int64_t>(cx - head_x);
            const std::int64_t dy = 16 * static_cast<std::int64_t>(cy - head_y);
            if (dx * dx + dy * dy > static_cast<std::int64_t>(VOLUME_REACH_M) * VOLUME_REACH_M) {
                continue;
            }
            const MoodValues k = mood_kernel(f, cx, cy, radius_m);
            const int km = mist ? k[mi(Mood::mist)] : 0;
            const int kc = corrupt ? k[mi(Mood::corrupt)] : 0;
            if (km >= VOLUME_K_MIN || kc >= VOLUME_K_MIN) {
                out.push_back(FogBox{bx, by, km, kc});
            }
        }
    }
    return out;
}

// --- 10.4 -----------------------------------------------------------------------------------

std::string mood_status_text(const MoodStatus& s) {
    if (s.as_v3d13) {
        return "moods as V3D-13";
    }
    if (s.off) {
        return "moods off";
    }
    static constexpr std::array<const char*, MOOD_COUNT> LABEL = {"corrupt", "mist", "moor", "steppe", "canopy", "high", "fairy (stand-in)"};
    std::string out = "moods";
    for (std::size_t m = 0; m < MOOD_COUNT; ++m) {
        out += m == 0 ? " " : ", ";
        out += LABEL[m];
        if (m == mi(Mood::fairy_standin) && !s.faeries) {
            out += " none";
        } else {
            out += " " + corruption_fraction(std::clamp(s.w[m], 0, 1000));
        }
    }
    return out;
}

}  // namespace unmapped::terrain
