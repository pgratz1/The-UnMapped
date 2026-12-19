// Spec V3D-14 part 4 (8, r17): the weather's plain parts. See weather.hpp.

#include "terrain/weather.hpp"
#include "terrain/walk_collide.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

#include "terrain/moods.hpp"
#include "terrain/vegetation.hpp"

namespace unmapped::terrain {

namespace {

std::int64_t isqrt_i64(std::int64_t v) noexcept {
    if (v <= 0) {
        return 0;
    }
    auto r = static_cast<std::int64_t>(std::sqrt(static_cast<double>(v)));
    while (r * r > v) {
        --r;
    }
    while ((r + 1) * (r + 1) <= v) {
        ++r;
    }
    return r;
}

template <typename T>
std::optional<std::int64_t> kernel_mean(std::span<const T> layer, int n, int x, int y, int radius_m) {
    if (n <= 0 || layer.size() != static_cast<std::size_t>(n) * static_cast<std::size_t>(n) || radius_m <= 0) {
        return std::nullopt;
    }
    const int reach = radius_m / 16 + 1;
    std::int64_t sw = 0;
    std::int64_t sv = 0;
    for (int qy = y - reach; qy <= y + reach; ++qy) {
        for (int qx = x - reach; qx <= x + reach; ++qx) {
            if (qx < 0 || qy < 0 || qx >= n || qy >= n) {
                continue;
            }
            const std::int64_t dx = 16 * static_cast<std::int64_t>(qx - x);
            const std::int64_t dy = 16 * static_cast<std::int64_t>(qy - y);
            const std::int64_t d = isqrt_i64(dx * dx + dy * dy);
            if (d >= radius_m) {
                continue;
            }
            const std::int64_t w = radius_m - d;
            sw += w;
            sv += w * static_cast<std::int64_t>(layer[static_cast<std::size_t>(qy) * static_cast<std::size_t>(n) + static_cast<std::size_t>(qx)]);
        }
    }
    if (sw == 0) {
        return std::nullopt;
    }
    return sv / sw;
}

double frac01(std::uint64_t bits16) noexcept { return static_cast<double>(bits16 & 0xFFFFu) / 65536.0; }

double smooth(double e0, double e1, double x) noexcept {
    const double t = std::clamp((x - e0) / (e1 - e0), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

}  // namespace

// --- 8.2 ----------------------------------------------------------------------------------------

// Starting points of 8.2 (r17 columns: grey, sky, saturation drop); tuned
// on pictures, the revision note records changes.
const std::array<WeatherRow, WEATHER_COUNT> WEATHER_TABLE = {{
    {"clear", "clear", 1.00, 1.00, 1.00, 0.15, 16000, 400, 250, 1000, Precip::none, 0.0, 1.00, 0.00},
    {"light-clouds", "light clouds", 0.95, 1.00, 0.90, 0.50, 14000, 400, 300, 1000, Precip::none, 0.0, 1.00, 0.00},
    {"overcast", "overcast", 0.30, 1.15, 0.35, 0.95, 9000, 300, 400, 900, Precip::none, 1.0, 0.90, 0.10},
    {"rain", "rain", 0.20, 1.00, 0.25, 1.00, 5000, 200, 600, 600, Precip::rain, 1.0, 0.75, 0.14},
    {"storm", "storm", 0.12, 0.85, 0.20, 1.00, 3000, 100, 1000, 250, Precip::heavy, 1.0, 0.55, 0.18},
    {"snow", "snow", 0.25, 1.10, 0.30, 1.00, 2500, 100, 350, 500, Precip::snow, 1.0, 0.95, 0.12},
    // r19: a storm that falls as snow; the storm's wind, a closer haze.
    {"snowstorm", "snowstorm", 0.15, 1.00, 0.22, 1.00, 1500, 60, 1000, 250, Precip::blizzard, 1.0, 0.75, 0.15},
}};

const WeatherRow& weather_row(Weather w) noexcept {
    const int i = std::clamp(static_cast<int>(w), 0, WEATHER_COUNT - 1);
    return WEATHER_TABLE[static_cast<std::size_t>(i)];
}

const char* weather_name(Weather w) noexcept { return weather_row(w).name; }
const char* weather_word(Weather w) noexcept { return weather_row(w).word; }

std::optional<int> parse_weather(std::string_view text) noexcept {
    if (text == "auto") {
        return -1;
    }
    for (int i = 0; i < WEATHER_COUNT; ++i) {
        if (text == WEATHER_TABLE[static_cast<std::size_t>(i)].name) {
            return i;
        }
    }
    return std::nullopt;
}

Weather weather_step(Weather w, int dir) noexcept {
    const int i = static_cast<int>(w);
    const int next = ((i + (dir < 0 ? -1 : 1)) % WEATHER_COUNT + WEATHER_COUNT) % WEATHER_COUNT;
    return static_cast<Weather>(next);
}

// --- 8.1 ----------------------------------------------------------------------------------------

int weather_u(std::uint64_t seed, int x, int y) noexcept {
    const std::uint64_t xy = (static_cast<std::uint64_t>(static_cast<std::uint32_t>(x)) << 16) | static_cast<std::uint32_t>(y);
    const auto h = static_cast<std::uint32_t>(mix64(seed ^ WEATHER_KEY ^ xy));
    return static_cast<int>((static_cast<std::uint64_t>(h) * 1000u) >> 32);
}

int rainfall_band(std::int64_t rain_mm) noexcept {
    if (rain_mm < 500) {
        return 0;
    }
    if (rain_mm < 900) {
        return 1;
    }
    if (rain_mm < 1500) {
        return 2;
    }
    return 3;
}

Weather weather_from_climate(int u, std::int64_t rain_mm, std::int64_t temp_tenths) noexcept {
    const auto& shares = WEATHER_SHARES[static_cast<std::size_t>(rainfall_band(rain_mm))];
    static constexpr std::array<Weather, 5> KINDS = {Weather::clear, Weather::light_clouds, Weather::overcast, Weather::rain, Weather::storm};
    int cum = 0;
    Weather k = Weather::storm;
    for (std::size_t i = 0; i < shares.size(); ++i) {
        cum += shares[i];
        if (cum > u) {
            k = KINDS[i];
            break;
        }
    }
    if (temp_tenths <= 0) {
        if (k == Weather::rain) {
            k = Weather::snow;
        } else if (k == Weather::storm) {
            k = Weather::snowstorm;  // r19
        }
    }
    return k;
}

std::optional<std::int64_t> layer_kernel_mean(std::span<const std::uint16_t> layer, int n, int x, int y, int radius_m) {
    return kernel_mean(layer, n, x, y, radius_m);
}

std::optional<std::int64_t> layer_kernel_mean(std::span<const std::int16_t> layer, int n, int x, int y, int radius_m) {
    return kernel_mean(layer, n, x, y, radius_m);
}

WeatherArea weather_area(std::span<const std::uint16_t> region, int n, int x, int y) noexcept {
    WeatherArea a;
    const bool have = n > 0 && region.size() == static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    if (have && x >= 0 && y >= 0 && x < n && y < n) {
        const int id = region[static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x)];
        if (id > 0) {
            a.region = true;
            a.id = id;
            return a;
        }
    }
    a.bx = std::max(x, 0) / WEATHER_BLOCK_CELLS;
    a.by = std::max(y, 0) / WEATHER_BLOCK_CELLS;
    return a;
}

int weather_area_u(std::uint64_t seed, const WeatherArea& a) noexcept {
    if (!a.region) {
        return weather_u(seed, a.bx, a.by);
    }
    const auto h = static_cast<std::uint32_t>(mix64(seed ^ WEATHER_KEY ^ WEATHER_REGION_TAG ^ static_cast<std::uint64_t>(a.id)));
    return static_cast<int>((static_cast<std::uint64_t>(h) * 1000u) >> 32);
}

WeatherRegionSums weather_region_sums(std::span<const std::uint16_t> region, std::span<const std::uint16_t> rainfall,
                                      std::span<const std::int16_t> temperature) {
    WeatherRegionSums s;
    if (region.empty() || region.size() != rainfall.size() || region.size() != temperature.size()) {
        return s;
    }
    std::uint16_t top = 0;
    for (const std::uint16_t r : region) {
        top = std::max(top, r);
    }
    const std::size_t m = static_cast<std::size_t>(top) + 1;
    s.rain.assign(m, 0);
    s.temp.assign(m, 0);
    s.cells.assign(m, 0);
    for (std::size_t i = 0; i < region.size(); ++i) {
        const std::size_t r = region[i];
        s.rain[r] += rainfall[i];
        s.temp[r] += temperature[i];
        s.cells[r] += 1;
    }
    return s;
}

WeatherAuto weather_auto(std::uint64_t seed, int n, int x, int y, std::span<const std::uint16_t> rainfall, std::span<const std::int16_t> temperature,
                         std::span<const std::uint16_t> region, const WeatherRegionSums& sums) {
    WeatherAuto a;
    a.area = weather_area(region, n, x, y);
    a.u = weather_area_u(seed, a.area);
    const std::size_t nn = n > 0 ? static_cast<std::size_t>(n) * static_cast<std::size_t>(n) : 0;
    if (nn == 0 || rainfall.size() != nn || temperature.size() != nn) {
        return a;  // clear, and the status says so
    }
    std::int64_t sr = 0;
    std::int64_t st = 0;
    std::int64_t c = 0;
    const auto id = static_cast<std::size_t>(a.area.id);
    if (a.area.region && id < sums.cells.size() && sums.cells[id] > 0) {
        sr = sums.rain[id];
        st = sums.temp[id];
        c = sums.cells[id];
    } else {
        if (a.area.region) {
            a.area = WeatherArea{false, 0, x / WEATHER_BLOCK_CELLS, y / WEATHER_BLOCK_CELLS};  // no sums: the block
            a.u = weather_area_u(seed, a.area);
        }
        const int x0 = a.area.bx * WEATHER_BLOCK_CELLS;
        const int y0 = a.area.by * WEATHER_BLOCK_CELLS;
        for (int qy = y0; qy < std::min(y0 + WEATHER_BLOCK_CELLS, n); ++qy) {
            for (int qx = x0; qx < std::min(x0 + WEATHER_BLOCK_CELLS, n); ++qx) {
                const std::size_t i = static_cast<std::size_t>(qy) * static_cast<std::size_t>(n) + static_cast<std::size_t>(qx);
                sr += rainfall[i];
                st += temperature[i];
                ++c;
            }
        }
    }
    if (c == 0) {
        return a;
    }
    a.layers = true;
    a.rain_mm = sr / c;
    a.temp_tenths = st / c;
    a.kind = weather_from_climate(a.u, a.rain_mm, a.temp_tenths);
    return a;
}

std::string weather_area_text(const WeatherArea& a) {
    return a.region ? "region " + std::to_string(a.id) : "block " + std::to_string(a.bx) + " " + std::to_string(a.by);
}

// --- 8.2 applied -----------------------------------------------------------------------------------

double luma(const Rgb& c) noexcept { return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]; }

Rgb grey_toward(const Rgb& c, double L, double g) noexcept {
    Rgb out{};
    for (std::size_t i = 0; i < 3; ++i) {
        out[i] = std::clamp(c[i] + (L - c[i]) * g, 0.0, 1.0);
    }
    return out;
}

void weather_apply_base(MoodBase& b, const WeatherRow& w, bool clouds_on) {
    b.fog_end = static_cast<double>(w.fog_end);
    b.fog_begin = static_cast<double>(w.fog_begin);
    b.sun_energy *= w.sun;
    b.ambient_energy *= w.ambient;
    b.cloud_cover = clouds_on ? w.cloud_cover : 0.0;
    if (w.grey > 0.0) {
        const double L = luma(b.fog) * w.sky;
        b.fog = grey_toward(b.fog, L, w.grey);
        b.zenith = grey_toward(b.zenith, L * 0.92, w.grey);
    }
    b.saturation = std::max(0.0, b.saturation - w.saturation_drop);
}

void weather_apply_sky(SkyUniforms& u, const WeatherRow& w, bool clouds_on) {
    u.cloud_cover = clouds_on ? w.cloud_cover : 0.0;
    u.cloud_threshold = cloud_threshold(u.cloud_cover);
    if (w.grey <= 0.0) {
        return;
    }
    const double g = w.grey;
    u.atm_on = true;  // the gradient branch: V3D-13's procedural formula has no grey
    const double L = luma(u.horizon) * w.sky;
    u.top = grey_toward(u.top, L * 0.92, g);
    u.horizon = grey_toward(u.horizon, L, g);
    u.sun_disc *= 1.0 - g;
    u.glow *= 1.0 - g;
    u.moon *= 1.0 - g;
    u.stars *= 1.0 - g;
    u.sun_sky *= 1.0 - 0.8 * g;
    u.cloud_lit = grey_toward(u.cloud_lit, std::min(1.0, L * 1.10), g);
    u.cloud_shade = grey_toward(u.cloud_shade, L * 0.70, g);
    u.cloud_haze = u.horizon;
}

// --- 8.3 --------------------------------------------------------------------------------------------

std::optional<std::int64_t> temperature_at(std::span<const std::int16_t> layer, int n, std::int64_t x_mm, std::int64_t z_mm) {
    if (n < 2 || layer.size() != static_cast<std::size_t>(n) * static_cast<std::size_t>(n)) {
        return std::nullopt;
    }
    const MoodCell c = mood_cell(x_mm, z_mm, n);
    const auto at = [&](int i, int j) {
        return static_cast<std::int64_t>(layer[static_cast<std::size_t>(j) * static_cast<std::size_t>(n) + static_cast<std::size_t>(i)]);
    };
    constexpr std::int64_t S = 16000;
    const std::int64_t v = at(c.i0, c.j0) * (S - c.fx) * (S - c.fz) + at(c.i0 + 1, c.j0) * c.fx * (S - c.fz) +
                           at(c.i0, c.j0 + 1) * (S - c.fx) * c.fz + at(c.i0 + 1, c.j0 + 1) * c.fx * c.fz;
    return v / (S * S);
}

int snow_share_pm(std::int64_t temp_tenths, std::int64_t above_mm) noexcept {
    const std::int64_t th = temp_tenths - std::max<std::int64_t>(0, above_mm) * 65 / 1000000;
    return static_cast<int>(std::clamp<std::int64_t>((10 - th) * 50, 0, 1000));
}

// --- 8.4 --------------------------------------------------------------------------------------------

int precip_per_cell(Precip p, bool vr) noexcept {
    int n = 0;
    switch (p) {
        case Precip::rain:
            n = RAIN_PER_CELL;
            break;
        case Precip::heavy:
            n = STORM_PER_CELL;
            break;
        case Precip::snow:
            n = SNOW_PER_CELL;
            break;
        case Precip::blizzard:
            n = BLIZZARD_PER_CELL;
            break;
        case Precip::none:
            break;
    }
    return vr ? n / 2 : n;
}

int precip_canopy_pm(int canopy_w) noexcept { return 1000 - CANOPY_CUT_PM * std::clamp(canopy_w, 0, 1000) / 1000; }

PrecipAmounts precip_amounts(const WeatherRow& w, int sigma_pm, int canopy_w, std::int64_t above_mm, bool on) noexcept {
    PrecipAmounts a;
    if (w.precip == Precip::none) {
        return a;
    }
    const bool all_snow = w.precip == Precip::snow || w.precip == Precip::blizzard;
    const int sigma = all_snow ? 1000 : std::clamp(sigma_pm, 0, 1000);
    a.sigma_pm = sigma;
    a.rain_kind = all_snow ? Precip::none : w.precip;
    a.snow_heavy = w.precip == Precip::heavy || w.precip == Precip::blizzard;  // r19
    if (!on || above_mm > static_cast<std::int64_t>(PRECIP_HIDE_ABOVE_M * 1000.0)) {
        return a;
    }
    const int canopy = precip_canopy_pm(canopy_w);
    if (a.rain_kind != Precip::none) {
        a.rain_pm = (1000 - sigma) * canopy / 1000;
    }
    a.snow_pm = sigma * canopy / 1000;
    return a;
}

void cell_drops(AnchorCell c, int n, std::uint64_t key, int per_cell, std::vector<Drop>& out) {
    const std::int64_t x0 = anchor_corner_mm(c.x, n);
    const std::int64_t z0 = anchor_corner_mm(c.y, n);
    for (int id = 0; id < per_cell; ++id) {
        const std::uint64_t k = anchor_key(key, c, static_cast<std::uint32_t>(id));
        const std::array<std::int64_t, 2> off = anchor_offset_mm(k);
        Drop d;
        d.x_mm = x0 + off[0];
        d.z_mm = z0 + off[1];
        d.phase = static_cast<float>(frac01(k >> 32));
        d.threshold = static_cast<float>(frac01(k >> 48));
        const std::uint64_t k2 = mix64(k ^ 0x776F62626C655F31ull);  // "wobble_1"
        d.wob_a = static_cast<float>(frac01(k2));
        d.wob_b = static_cast<float>(frac01(k2 >> 16));
        out.push_back(d);
    }
}

std::vector<AnchorCell> precip_cells(AnchorCell head, int n) { return anchor_cells(head, PRECIP_REACH_CELLS, n); }

namespace {

// A snow drop's wobble and flutter at clock t (the shader's custom data: z =
// wob_a, w = wob_b, y = threshold).
std::array<double, 2> drop_wobble(const Drop& d, double t) noexcept {
    constexpr double TAU = 6.283185307179586;
    const double a = static_cast<double>(d.wob_a), b = static_cast<double>(d.wob_b), th = static_cast<double>(d.threshold);
    return {SNOW_WOBBLE_M * std::sin(TAU * (t / (3.0 + 2.0 * a) + a)) + SNOW_FLUTTER_M * std::sin(TAU * (t * (1.1 + 0.8 * b) + th)),
            SNOW_WOBBLE_M * std::cos(TAU * (t / (3.7 + 2.0 * b) + b)) + SNOW_FLUTTER_M * std::cos(TAU * (t * (1.3 + 0.7 * a) + th))};
}

}  // namespace

void precip_drift_update(PrecipDrift& d, std::array<double, 2> target, double t, double life_s, bool reset) noexcept {
    if (reset) {
        d.a = target;
        d.b = target;
        d.t_switch = -1.0e30;
        return;
    }
    if (target == d.b || t < d.t_switch + life_s) {
        return;
    }
    d.a = d.b;
    d.b = target;
    d.t_switch = t;
}

DropPlace drop_place(const Drop& d, const std::function<double(double, double)>& surface, double t, double speed, const PrecipDrift& drift, bool snow) {
    DropPlace p;
    const double life = PRECIP_COLUMN_M / speed;
    const double v = static_cast<double>(d.phase) + t / life;
    const double f = v - std::floor(v);
    p.fall = f;
    const std::array<double, 2> dr = drift.at(t - f * life);
    const double bx = static_cast<double>(d.x_mm) / 1000.0, bz = static_cast<double>(d.z_mm) / 1000.0;
    // The place at s of the life (the clock then t - (f - s) life).
    const auto at = [&](double s) {
        std::array<double, 2> q = {bx + dr[0] * life * (s - 1.0), bz + dr[1] * life * (s - 1.0)};
        if (snow) {
            const std::array<double, 2> w = drop_wobble(d, t - (f - s) * life);
            q[0] += w[0];
            q[1] += w[1];
        }
        return q;
    };
    const auto surf = [&](const std::array<double, 2>& q) { return surface ? surface(q[0], q[1]) : 0.0; };
    const double end = surf(at(1.0));
    double top = end + PRECIP_COLUMN_M;
    std::array<double, DROP_PATH_SAMPLES> sk{};
    for (int k = 0; k < DROP_PATH_SAMPLES; ++k) {
        sk[static_cast<std::size_t>(k)] = surf(at(static_cast<double>(k) / DROP_PATH_SAMPLES));
        top = std::max(top, sk[static_cast<std::size_t>(k)] + DROP_TOP_CLEAR_M);
    }
    const auto height = [&](double s) { return top - (top - end) * s; };
    const std::array<double, 2> q = at(f);
    p.x = q[0];
    p.z = q[1];
    p.y = height(f);
    p.top = top;
    p.end = end;
    p.shown = true;
    for (int k = 0; k < DROP_PATH_SAMPLES; ++k) {
        const double s = static_cast<double>(k) / DROP_PATH_SAMPLES;
        if (s <= f && height(s) < sk[static_cast<std::size_t>(k)] - DROP_SURFACE_EPS_M) {
            p.shown = false;
        }
    }
    return p;
}

DropPlace drop_place(const Drop& d, const std::function<double(double, double)>& surface, double t, double speed, std::array<double, 2> drift, bool snow) {
    PrecipDrift pd;
    pd.a = drift;
    pd.b = drift;
    return drop_place(d, surface, t, speed, pd, snow);
}

DropPlace drop_place(const Drop& d, double ground_y, double t, double speed, std::array<double, 2> drift, bool snow) noexcept {
    return drop_place(d, [ground_y](double, double) { return ground_y; }, t, speed, drift, snow);
}

PrecipMap build_precip_map(double x0, double z0, double step, int n, const std::function<double(double, double)>& ground, std::span<const PrecipTri> tris) {
    PrecipMap m;
    m.x0 = x0;
    m.z0 = z0;
    m.step = step;
    m.n = n;
    const auto N = static_cast<std::size_t>(n);
    m.rg.assign(2 * N * N, 0.0f);
    // The rock tops at the half-step points: point (u, w) at (x0 + (u - 1) step / 2, ...), u = 0 .. 2n.
    const std::size_t M = 2 * N + 1;
    std::vector<float> top(M * M, PRECIP_NO_ROCK);
    const double h = 0.5 * step;
    const double px0 = x0 - h, pz0 = z0 - h;
    for (const PrecipTri& t : tris) {
        const double xa = std::min({t.a[0], t.b[0], t.c[0]}), xb = std::max({t.a[0], t.b[0], t.c[0]});
        const double za = std::min({t.a[2], t.b[2], t.c[2]}), zb = std::max({t.a[2], t.b[2], t.c[2]});
        const auto u0 = static_cast<long>(std::ceil((xa - px0) / h)), u1 = static_cast<long>(std::floor((xb - px0) / h));
        const auto w0 = static_cast<long>(std::ceil((za - pz0) / h)), w1 = static_cast<long>(std::floor((zb - pz0) / h));
        for (long w = std::max(0L, w0); w <= std::min(static_cast<long>(M) - 1, w1); ++w) {
            for (long u = std::max(0L, u0); u <= std::min(static_cast<long>(M) - 1, u1); ++u) {
                const double y = triangle_vertical_hit(t.a, t.b, t.c, px0 + static_cast<double>(u) * h, pz0 + static_cast<double>(w) * h);
                if (std::isfinite(y)) {
                    float& o = top[static_cast<std::size_t>(w) * M + static_cast<std::size_t>(u)];
                    o = std::max(o, static_cast<float>(y));
                }
            }
        }
    }
    m.lo = std::numeric_limits<float>::max();
    m.hi = -std::numeric_limits<float>::max();
    for (std::size_t j = 0; j < N; ++j) {
        for (std::size_t i = 0; i < N; ++i) {
            const auto g = static_cast<float>(ground(x0 + static_cast<double>(i) * step, z0 + static_cast<double>(j) * step));
            float r = std::numeric_limits<float>::max();
            for (std::size_t dw = 0; dw < 3; ++dw) {
                for (std::size_t du = 0; du < 3; ++du) {
                    r = std::min(r, top[(2 * j + dw) * M + 2 * i + du]);
                }
            }
            if (r <= g) {
                r = PRECIP_NO_ROCK;
            }
            m.rg[2 * (j * N + i)] = g;
            m.rg[2 * (j * N + i) + 1] = r;
            m.lo = std::min(m.lo, g);
            m.hi = std::max(m.hi, std::max(g, r));
        }
    }
    return m;
}

double precip_map_surface(const PrecipMap& m, double x, double z) noexcept {
    if (m.n <= 0) {
        return 0.0;
    }
    // As the shader: uv = ((p - x0) / step + 0.5) / n, clamped to [0, 1];
    // linear: the texel centres round it, edge-clamped; nearest: the texel holding it.
    const double fx = std::clamp((x - m.x0) / m.step, -0.5, static_cast<double>(m.n) - 0.5);
    const double fz = std::clamp((z - m.z0) / m.step, -0.5, static_cast<double>(m.n) - 0.5);
    const auto cl = [&](long i) { return static_cast<std::size_t>(std::clamp(i, 0L, static_cast<long>(m.n) - 1)); };
    const auto i0 = static_cast<long>(std::floor(fx)), j0 = static_cast<long>(std::floor(fz));
    const double ax = fx - static_cast<double>(i0), az = fz - static_cast<double>(j0);
    const auto N = static_cast<std::size_t>(m.n);
    const auto G = [&](long i, long j) { return static_cast<double>(m.rg[2 * (cl(j) * N + cl(i))]); };
    const double g = (1.0 - az) * ((1.0 - ax) * G(i0, j0) + ax * G(i0 + 1, j0)) + az * ((1.0 - ax) * G(i0, j0 + 1) + ax * G(i0 + 1, j0 + 1));
    const auto ni = static_cast<long>(std::floor(fx + 0.5)), nj = static_cast<long>(std::floor(fz + 0.5));
    const double r = static_cast<double>(m.rg[2 * (cl(nj) * N + cl(ni)) + 1]);
    return std::max(g, r);
}

std::array<double, 2> precip_drift(std::array<double, 2> dir, int strength_pm, bool snow, bool heavy) noexcept {
    const double m = snow ? (heavy ? BLIZZARD_DRIFT_MPS : SNOW_DRIFT_MPS) : RAIN_SLANT_MPS;
    const double k = static_cast<double>(std::clamp(strength_pm, 0, 1000)) / 1000.0 * m;
    return {dir[0] * k, dir[1] * k};
}

int snow_per_cell(bool heavy, bool vr) noexcept { return precip_per_cell(heavy ? Precip::blizzard : Precip::snow, vr); }

double snow_speed(bool heavy) noexcept { return heavy ? BLIZZARD_SPEED_MPS : SNOW_SPEED_MPS; }

// --- 5.11 (r19) ---------------------------------------------------------------------------------------

double cloud_speed_mps(int strength_pm, bool wind_on) noexcept {
    if (!wind_on) {
        return 0.0;
    }
    return CLOUD_SPEED_BASE_MPS + CLOUD_SPEED_WIND_MPS * static_cast<double>(std::clamp(strength_pm, 0, 1000)) / 1000.0;
}

void cloud_drift_step(CloudDrift& d, double t, std::array<double, 2> dir, double speed_mps) noexcept {
    const double k = speed_mps / 1000.0;
    if (!d.set || t <= d.t) {
        if (!d.set || t != d.t) {
            d.off = {dir[0] * k * t, dir[1] * k * t};
        }
    } else {
        const double dt = t - d.t;
        d.off[0] += dir[0] * k * dt;
        d.off[1] += dir[1] * k * dt;
    }
    d.set = true;
    d.t = t;
}

namespace {

// Rain streaks and snow flakes. Each instance is a drop's column (its
// transform's origin: x, the drawn ground or water, z); its place on the
// column is a function of the stage clock and its phase (custom data: phase,
// threshold, two wobble phases), so it is world-anchored and the same in both
// eyes (8.4 r17, mirrored by drop_place). Streaks face each eye about the
// fall direction; flakes face each eye.
constexpr const char* PRECIP_SHADER = R"(shader_type spatial;
render_mode unshaded, blend_mix, depth_draw_never, cull_disabled, shadows_disabled, skip_vertex_transform;

global uniform float unmapped_wind_time;
global uniform vec3 unmapped_camera;
uniform bool snow = false;
uniform float amount = 1.0;
uniform float speed = 7.0;
uniform float column = 16.0;
// r21 (8.4): a life takes the drift in force when it began (drift_a before t_switch).
uniform vec2 drift_a = vec2(0.0);
uniform vec2 drift_b = vec2(0.0);
uniform float t_switch = -1.0e30;
uniform float wobble = 0.3;
uniform float radius = 40.0;
uniform float fade = 12.0;
uniform float near_cut = 0.3;
uniform float min_angle = 0.00066;
uniform float width = 0.012;
uniform float streak = 0.5;
uniform vec3 colour : source_color = vec3(0.7);
uniform float alpha = 0.25;
// r21: the ground (r, read linearly) and a drawn rock's top where one covers
// a whole texel (g, read nearest) under the drops (precip_map_surface).
uniform bool use_hmap = false;
uniform sampler2D hmap : filter_linear, repeat_disable;
uniform sampler2D hmap_near : filter_nearest, repeat_disable;
uniform vec4 hmap_rect = vec4(0.0, 0.0, 1.0, 1.0);

varying float v_a;
varying vec2 quad;
varying float v_detail;
varying float v_seed;

float surface(vec2 p, float fallback) {
	if (!use_hmap) {
		return fallback;
	}
	vec2 uv = clamp(((p - hmap_rect.xy) / hmap_rect.z + 0.5) / hmap_rect.w, vec2(0.0), vec2(1.0));
	return max(textureLod(hmap, uv, 0.0).r, textureLod(hmap_near, uv, 0.0).g);
}

vec2 wob(vec4 cd, float t) {
	float tau = 6.2831853;
	return vec2(wobble * sin(tau * (t / (3.0 + 2.0 * cd.z) + cd.z)) + 0.04 * sin(tau * (t * (1.1 + 0.8 * cd.w) + cd.y)),
	            wobble * cos(tau * (t / (3.7 + 2.0 * cd.w) + cd.w)) + 0.04 * cos(tau * (t * (1.3 + 0.7 * cd.z) + cd.y)));
}

void vertex() {
	vec4 cd = INSTANCE_CUSTOM;
	vec3 base = MODEL_MATRIX[3].xyz;
	float t = unmapped_wind_time;
	float tau = 6.2831853;
	// r21 (8.4, drop_place): a life of T seconds ends at the drop's own place
	// and starts upwind of it; its height falls in a straight line from its
	// top to the surface at its end, never rising; it is hidden from the first
	// passed path sample under the surface to the life's end.
	float life = column / speed;
	float f = fract(cd.x + t / life);
	vec2 dr = (t - f * life) < t_switch ? drift_a : drift_b;
	vec2 b2 = base.xz - dr * life;
	vec2 pe = base.xz + (snow ? wob(cd, t + (1.0 - f) * life) : vec2(0.0));
	float s_end = surface(pe, base.y);
	float top = s_end + column;
	float sk[8];
	for (int k = 0; k < 8; k++) {
		float s = float(k) / 8.0;
		vec2 pk = b2 + dr * life * s + (snow ? wob(cd, t - (f - s) * life) : vec2(0.0));
		sk[k] = surface(pk, base.y);
		top = max(top, sk[k] + 0.5);
	}
	vec2 pf = b2 + dr * life * f + (snow ? wob(cd, t) : vec2(0.0));
	float y = top - (top - s_end) * f;
	float shown = 1.0;
	for (int k = 0; k < 8; k++) {
		float s = float(k) / 8.0;
		if (s <= f && top - (top - s_end) * s < sk[k] - 0.02) {
			shown = 0.0;
		}
	}
	vec3 c = vec3(pf.x, y, pf.y);
	float d = distance(c, unmapped_camera);
	float a = (1.0 - smoothstep(radius - fade, radius, d)) * smoothstep(near_cut, near_cut + 0.4, d);
	a *= smoothstep(0.0, 0.06, f);              // born at the column's top
	a *= cd.y < amount ? 1.0 : 0.0;             // the amount: a keyed subset
	a *= shown;                                  // r21: met the surface: ended
	vec3 vc = (VIEW_MATRIX * vec4(c, 1.0)).xyz;
	quad = VERTEX.xy * 2.0;
	v_seed = fract(cd.y * 7.31 + cd.z * 3.17);
	if (snow) {
		// r20 (Paul: flakes, not round dots): a size per flake (many small, a
		// few large), the shape a soft six-armed star or an irregular clump
		// near, a soft speck far; the flake turns about the view axis and
		// flutters (seen edge-on now and then).
		float k = 0.45 + 1.3 * cd.w * cd.w;
		float wk = width * k;
		float far_w = max(-vc.z, 0.0) * min_angle;
		float w = max(wk, far_w);
		float b = a * wk / w;
		float s = b > 0.002 ? w : 0.0;
		v_detail = clamp((wk / max(far_w, 1e-6) - 1.5) / 2.5, 0.0, 1.0);
		float spin = (0.5 + 1.5 * cd.z) * (cd.w > 0.5 ? 1.0 : -1.0);
		float ang = tau * cd.y * 5.0 + t * spin;
		float edge = 0.3 + 0.7 * abs(cos(t * (1.2 + 1.8 * cd.w) + tau * cd.z));
		vec2 q = VERTEX.xy;
		q.x *= mix(1.0, edge, v_detail);
		float cs = cos(ang), sn = sin(ang);
		q = vec2(cs * q.x - sn * q.y, sn * q.x + cs * q.y);
		VERTEX = vc + vec3(q * s, 0.0);
		v_a = b;
	} else {
		float w = max(width, max(-vc.z, 0.0) * min_angle);
		float b = a * width / w;
		float s = b > 0.002 ? w : 0.0;
		vec3 vel = normalize(vec3(dr.x, -(top - s_end) / life, dr.y));  // r21: the life's own fall
		vec3 va = normalize((VIEW_MATRIX * vec4(vel, 0.0)).xyz);
		vec3 side = cross(va, normalize(vc));
		side = length(side) > 1e-4 ? normalize(side) : vec3(1.0, 0.0, 0.0);
		VERTEX = vc + va * (VERTEX.y * (s > 0.0 ? streak : 0.0)) + side * (VERTEX.x * s);
		v_detail = 0.0;
		v_a = b;
	}
}

void fragment() {
	ALBEDO = colour;
	if (snow) {
		float r2 = dot(quad, quad);
		float speck = exp(-r2 * 1.2) * (1.0 - smoothstep(0.6, 1.0, r2));
		float shape = speck;
		if (v_detail > 0.0) {
			vec2 q = quad;
			float r = sqrt(r2);
			float d1 = abs(q.y);
			float d2 = abs(0.866 * q.x - 0.5 * q.y);
			float d3 = abs(0.866 * q.x + 0.5 * q.y);
			float dm = min(d1, min(d2, d3));
			float th = mix(0.07, 0.16, v_seed);
			float arms = exp(-dm * dm / (th * th)) * (1.0 - smoothstep(0.45 + 0.4 * v_seed, 1.0, r));
			float star = max(arms, exp(-r2 * 18.0));
			vec2 o1 = q - vec2(0.22, 0.05), o2 = q - vec2(-0.18, 0.2), o3 = q - vec2(-0.05, -0.26);
			float clump = max(exp(-dot(o1, o1) * 16.0), max(exp(-dot(o2, o2) * 22.0), exp(-dot(o3, o3) * 26.0)));
			clump = max(clump, exp(-r2 * 12.0)) * (1.0 - smoothstep(0.6, 1.0, r2));
			shape = mix(speck, v_seed < 0.5 ? star : clump, v_detail);
		}
		ALPHA = alpha * v_a * shape;
	} else {
		float across = 1.0 - quad.x * quad.x;
		float along = 1.0 - smoothstep(0.5, 1.0, abs(quad.y));
		ALPHA = alpha * v_a * across * along;
	}
}
)";

}  // namespace

const char* precip_shader_code() noexcept { return PRECIP_SHADER; }

// --- 8.5 --------------------------------------------------------------------------------------------

int lightning_gap_s(std::uint64_t seed, std::uint64_t k) noexcept {
    return LIGHTNING_GAP_MIN_S + static_cast<int>(mix64(seed ^ LIGHTNING_KEY ^ k) % static_cast<std::uint64_t>(LIGHTNING_GAP_SPAN));
}

double lightning_time(std::uint64_t seed, std::uint64_t k) noexcept {
    double t = LIGHTNING_FIRST_S;
    for (std::uint64_t i = 1; i <= k; ++i) {
        t += static_cast<double>(lightning_gap_s(seed, i));
    }
    return t;
}

double lightning_envelope(std::uint64_t seed, double t, bool frozen) noexcept {
    if (frozen || t < LIGHTNING_FIRST_S) {
        return 0.0;
    }
    double tk = LIGHTNING_FIRST_S;
    for (std::uint64_t k = 1;; ++k) {
        const double next = tk + static_cast<double>(lightning_gap_s(seed, k));
        if (next > t) {
            break;
        }
        tk = next;
    }
    const double a = t - tk;
    if (a < FLASH_RISE_S) {
        return smooth(0.0, FLASH_RISE_S, a);
    }
    if (a < FLASH_RISE_S + FLASH_HOLD_S) {
        return 1.0;
    }
    if (a < FLASH_RISE_S + FLASH_HOLD_S + FLASH_FALL_S) {
        return 1.0 - smooth(FLASH_RISE_S + FLASH_HOLD_S, FLASH_RISE_S + FLASH_HOLD_S + FLASH_FALL_S, a);
    }
    return 0.0;
}

// --- 10.4 --------------------------------------------------------------------------------------------

std::string tenths_c(std::int64_t tenths) {
    const bool neg = tenths < 0;
    const std::int64_t a = neg ? -tenths : tenths;
    return std::string(neg ? "-" : "") + std::to_string(a / 10) + "." + std::to_string(a % 10) + " C";
}

std::string weather_status_text(const WeatherStatus& s) {
    if (s.as_v3d13) {
        return "weather as V3D-13";
    }
    std::string out = std::string("weather ") + weather_word(s.kind);
    if (s.from_auto) {
        const std::string area = s.area.empty() ? std::string() : s.area + ", ";
        out += s.layers ? " (auto: " + area + std::to_string(s.rain_mm) + " mm, " + tenths_c(s.temp_tenths) + ")" : " (auto: no climate layers)";
    }
    const Precip p = weather_row(s.kind).precip;
    if ((p == Precip::rain || p == Precip::heavy) && s.sigma_pm > 0) {
        char buf[32];
        std::snprintf(buf, sizeof buf, ", snow %d.%02d here", s.sigma_pm / 1000, (s.sigma_pm % 1000) / 10);
        out += buf;
    }
    if (p != Precip::none && s.precip_off) {
        out += ", precip off";
    }
    if (s.kind == Weather::storm && s.lightning_off) {
        out += ", lightning off";
    }
    return out;
}

// --- 10.3 --------------------------------------------------------------------------------------------

bool trigger_step(bool& armed, double value, bool focused) noexcept {
    if (armed && value > TRIGGER_ON) {
        armed = false;
        return focused;
    }
    if (!armed && value < TRIGGER_OFF) {
        armed = true;
    }
    return false;
}

}  // namespace unmapped::terrain
