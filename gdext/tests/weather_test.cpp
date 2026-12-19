// Spec V3D-14 part 4 (8, r17): U460 to U467 (weather.hpp, the trace's v2
// record and state lines). No Godot.

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "terrain/atmosphere.hpp"
#include "terrain/frame_trace.hpp"
#include "terrain/moods.hpp"
#include "terrain/motes.hpp"
#include "terrain/vegetation.hpp"
#include "terrain/vr_move.hpp"
#include "terrain/weather.hpp"
#include "terrain/wind.hpp"

using namespace unmapped::terrain;

TEST_CASE("U460 weather table, names, parse, refusal and steps (8.1, 8.2 r17)") {
    CHECK(WEATHER_COUNT == 7);
    const char* names[] = {"clear", "light-clouds", "overcast", "rain", "storm", "snow", "snowstorm"};
    for (int i = 0; i < WEATHER_COUNT; ++i) {
        CHECK(parse_weather(names[i]) == i);
        CHECK(std::string(weather_name(static_cast<Weather>(i))) == names[i]);
    }
    CHECK(parse_weather("auto") == -1);
    CHECK_FALSE(parse_weather("x").has_value());
    CHECK_FALSE(parse_weather("light").has_value());
    CHECK(std::string("--weather x") + WEATHER_REFUSAL == "--weather x: auto, clear, light-clouds, overcast, rain, storm, snow, snowstorm");
    CHECK(std::string(weather_word(Weather::light_clouds)) == "light clouds");
    // The spectrum: forward through all six and back.
    Weather w = Weather::clear;
    for (int i = 1; i <= WEATHER_COUNT; ++i) {
        w = weather_step(w, 1);
        CHECK(static_cast<int>(w) == i % WEATHER_COUNT);
    }
    CHECK(weather_step(Weather::clear, -1) == Weather::snowstorm);  // r19
    CHECK(weather_step(Weather::light_clouds, -1) == Weather::clear);
    // Rows: clear and light clouds bright and without precipitation or grey;
    // the cover rises along the spectrum to overcast.
    const WeatherRow& c = weather_row(Weather::clear);
    const WeatherRow& l = weather_row(Weather::light_clouds);
    const WeatherRow& o = weather_row(Weather::overcast);
    CHECK(c.cloud_cover == 0.15);
    CHECK(l.cloud_cover >= 0.45);
    CHECK(l.cloud_cover <= 0.55);
    CHECK(o.cloud_cover == 0.95);
    CHECK(c.precip == Precip::none);
    CHECK(l.precip == Precip::none);
    CHECK(c.grey == 0.0);
    CHECK(l.grey == 0.0);
    CHECK(l.sun >= 0.9);
    CHECK(c.fog_end == 16000);
    CHECK(c.wind_base_pm == WIND_BASE_PM);
    CHECK(weather_row(Weather::rain).precip == Precip::rain);
    CHECK(weather_row(Weather::storm).precip == Precip::heavy);
    CHECK(weather_row(Weather::snow).precip == Precip::snow);
    CHECK(weather_row(Weather::snowstorm).precip == Precip::blizzard);  // r19
    CHECK(weather_row(Weather::snowstorm).wind_base_pm == 1000);
    CHECK(weather_row(Weather::storm).wind_base_pm == 1000);
    CHECK(weather_row(Weather::rain).fog_end == 5000);
    // The base of 6.5 under a weather; the sky's grey hides discs and stars.
    MoodBase b;
    b.fog = {0.6, 0.7, 0.8};
    b.zenith = {0.3, 0.4, 0.6};
    b.sun_energy = 0.83;
    b.ambient_energy = 0.8;
    b.saturation = 0.62;
    MoodBase bc = b;
    weather_apply_base(bc, c, true);
    CHECK(bc.fog == b.fog);
    CHECK(bc.sun_energy == doctest::Approx(0.83));
    CHECK(bc.cloud_cover == 0.15);
    MoodBase bo = b;
    weather_apply_base(bo, o, false);
    CHECK(bo.cloud_cover == 0.0);
    CHECK(bo.fog_end == 9000.0);
    CHECK(bo.sun_energy == doctest::Approx(0.83 * 0.30));
    CHECK(bo.ambient_energy == doctest::Approx(0.8 * 1.15));
    CHECK(std::abs(bo.fog[0] - bo.fog[2]) < 1e-12);  // grey
    SkyUniforms u;
    u.horizon = {0.6, 0.7, 0.8};
    u.top = {0.3, 0.4, 0.6};
    u.sun_disc = 3.0;
    u.stars = 1.0;
    u.moon = 0.9;
    u.glow = 0.5;
    SkyUniforms uc = u;
    weather_apply_sky(uc, l, true);
    CHECK(uc.sun_disc == 3.0);
    CHECK(uc.cloud_cover == l.cloud_cover);
    CHECK(uc.cloud_threshold == cloud_threshold(l.cloud_cover));
    SkyUniforms ur = u;
    weather_apply_sky(ur, weather_row(Weather::rain), true);
    CHECK(ur.sun_disc == 0.0);
    CHECK(ur.stars == 0.0);
    CHECK(ur.moon == 0.0);
    CHECK(ur.glow == 0.0);
    CHECK(ur.atm_on);  // the gradient branch, so the grey applies at the default afternoon too
    CHECK_FALSE(uc.atm_on);
}

TEST_CASE("U461 auto: shares, bands, cumulative choice, snow (8.1 r17)") {
    for (const auto& band : WEATHER_SHARES) {
        int sum = 0;
        for (const int v : band) {
            sum += v;
        }
        CHECK(sum == 1000);
    }
    CHECK(rainfall_band(499) == 0);
    CHECK(rainfall_band(500) == 1);
    CHECK(rainfall_band(899) == 1);
    CHECK(rainfall_band(900) == 2);
    CHECK(rainfall_band(1499) == 2);
    CHECK(rainfall_band(1500) == 3);
    // r19 shares (450, 300, 180, 70, 0) in the driest band.
    CHECK(weather_from_climate(0, 300, 100) == Weather::clear);
    CHECK(weather_from_climate(449, 300, 100) == Weather::clear);
    CHECK(weather_from_climate(450, 300, 100) == Weather::light_clouds);
    CHECK(weather_from_climate(749, 300, 100) == Weather::light_clouds);
    CHECK(weather_from_climate(750, 300, 100) == Weather::overcast);
    CHECK(weather_from_climate(930, 300, 100) == Weather::rain);
    CHECK(weather_from_climate(999, 300, 100) == Weather::rain);  // no storm in the driest band
    CHECK(weather_from_climate(959, 800, 100) == Weather::rain);
    CHECK(weather_from_climate(960, 800, 100) == Weather::storm);  // 40 per mille at 500 to 899 mm
    CHECK(weather_from_climate(999, 1600, 100) == Weather::storm);
    CHECK(weather_from_climate(999, 1600, 0) == Weather::snowstorm);  // r19
    CHECK(weather_from_climate(930, 300, -5) == Weather::snow);
    // r19: storm under 10 % below the wettest band, the fair kinds the most common there.
    for (std::size_t b = 0; b < 3; ++b) {
        CHECK(WEATHER_SHARES[b][4] < 100);
        CHECK(WEATHER_SHARES[b][0] + WEATHER_SHARES[b][1] > std::max({WEATHER_SHARES[b][2], WEATHER_SHARES[b][3]}));
    }
    CHECK(weather_from_climate(0, 1600, -50) == Weather::clear);
    // u from the key.
    const std::uint64_t seed = 42;
    const int u = weather_u(seed, 572, 246);
    const auto h = static_cast<std::uint32_t>(mix64(seed ^ WEATHER_KEY ^ ((static_cast<std::uint64_t>(572) << 16) | 246u)));
    CHECK(u == static_cast<int>((static_cast<std::uint64_t>(h) * 1000u) >> 32));
    CHECK(u >= 0);
    CHECK(u < 1000);
    // The kernel mean and auto on hand grids; no layers gives clear.
    const int n = 64;
    std::vector<std::uint16_t> rain(static_cast<std::size_t>(n * n), 1200);
    std::vector<std::int16_t> temp(static_cast<std::size_t>(n * n), 64);
    CHECK(layer_kernel_mean(std::span<const std::uint16_t>(rain), n, 10, 10, WEATHER_KERNEL_M) == 1200);
    CHECK(layer_kernel_mean(std::span<const std::int16_t>(temp), n, 0, 0, WEATHER_KERNEL_M) == 64);
    temp[static_cast<std::size_t>(10 * n + 10)] = -936;  // one cold cell: the mean falls, truncating
    const auto m = layer_kernel_mean(std::span<const std::int16_t>(temp), n, 10, 10, WEATHER_KERNEL_M);
    REQUIRE(m.has_value());
    CHECK(*m < 64);
    // r19: no region layer: the 64-cell block, its means.
    const WeatherAuto a = weather_auto(seed, n, 30, 30, rain, temp, {}, WeatherRegionSums{});
    CHECK(a.layers);
    CHECK_FALSE(a.area.region);
    CHECK(a.rain_mm == 1200);
    CHECK(a.u == weather_u(seed, 0, 0));
    CHECK(a.kind == weather_from_climate(a.u, 1200, a.temp_tenths));
    const WeatherAuto none = weather_auto(seed, n, 30, 30, {}, temp, {}, WeatherRegionSums{});
    CHECK_FALSE(none.layers);
    CHECK(none.kind == Weather::clear);
}

TEST_CASE("U462 precipitation drops are world-anchored (8.4 r17)") {
    const int n = 256;
    // Two head positions 30 m apart share cells; every drop of a shared cell
    // is the same world point at the same clock (the two eyes' or two heads').
    const AnchorCell a = anchor_head_cell(1000, 2000, n);
    const AnchorCell b = anchor_head_cell(31000, 2000, n);
    CHECK_FALSE(a == b);
    std::set<std::pair<std::int64_t, std::int64_t>> pa, pb;
    std::vector<Drop> da, db;
    for (const AnchorCell& c : precip_cells(a, n)) {
        cell_drops(c, n, RAIN_KEY, 50, da);
    }
    for (const AnchorCell& c : precip_cells(b, n)) {
        cell_drops(c, n, RAIN_KEY, 50, db);
    }
    for (const Drop& d : da) {
        pa.insert({d.x_mm, d.z_mm});
    }
    int shared = 0;
    for (const Drop& d : db) {
        if (pa.count({d.x_mm, d.z_mm}) != 0) {
            ++shared;
        }
    }
    CHECK(shared == 50 * 15);  // 3 of 5 columns shared
    // The place on the column: a function of the drop, the clock and the drift only.
    const Drop& d = da[7];
    const auto drift = precip_drift({1.0, 0.0}, 600, false);
    CHECK(drift[0] == doctest::Approx(1.8));
    for (const double t : {0.0, 0.3, 1.7, 10.0, 3599.0}) {
        const DropPlace p1 = drop_place(d, 100.0, t, RAIN_SPEED_MPS, drift, false);
        const DropPlace p2 = drop_place(d, 100.0, t, RAIN_SPEED_MPS, drift, false);
        CHECK(p1.x == p2.x);
        CHECK(p1.y >= 100.0);
        CHECK(p1.y <= 100.0 + PRECIP_COLUMN_M);
        CHECK(p1.x <= static_cast<double>(d.x_mm) / 1000.0 + 1e-9);  // r21: from upwind, ending at its place
        CHECK(p1.x >= static_cast<double>(d.x_mm) / 1000.0 - 1.8 * PRECIP_COLUMN_M / RAIN_SPEED_MPS - 1e-9);
        CHECK(p1.z == doctest::Approx(static_cast<double>(d.z_mm) / 1000.0));
    }
    // Falling: a short step later the drop is lower (or has wrapped to the top).
    const DropPlace q0 = drop_place(d, 0.0, 1.0, RAIN_SPEED_MPS, {0.0, 0.0}, false);
    const DropPlace q1 = drop_place(d, 0.0, 1.01, RAIN_SPEED_MPS, {0.0, 0.0}, false);
    CHECK((q1.y < q0.y || q1.y > PRECIP_COLUMN_M - 0.1));
    if (q1.y < q0.y) {
        CHECK(q0.y - q1.y == doctest::Approx(0.07).epsilon(1e-6));
    }
    // Snow wobbles within 0.3 m.
    const DropPlace s0 = drop_place(d, 0.0, 5.0, SNOW_SPEED_MPS, {0.0, 0.0}, true);
    CHECK(std::abs(s0.x - static_cast<double>(d.x_mm) / 1000.0) <= SNOW_WOBBLE_M + SNOW_FLUTTER_M + 1e-9);  // r20: and the flutter
    // Thresholds: a lighter amount draws a subset of a heavier one's drops.
    int at300 = 0, at700 = 0, sub = 0;
    for (const Drop& x : da) {
        const bool l = x.threshold < 0.3f;
        const bool h = x.threshold < 0.7f;
        at300 += l ? 1 : 0;
        at700 += h ? 1 : 0;
        sub += (l && !h) ? 1 : 0;
    }
    CHECK(sub == 0);
    CHECK(at300 < at700);
    CHECK(std::abs(at300 - static_cast<int>(da.size()) * 3 / 10) < static_cast<int>(da.size()) / 10);
    // Storm's list extends rain's: the first 240 ids are the same drops.
    std::vector<Drop> r240, r480;
    cell_drops(a, n, RAIN_KEY, 240, r240);
    cell_drops(a, n, RAIN_KEY, 480, r480);
    CHECK(std::equal(r240.begin(), r240.end(), r480.begin(), [](const Drop& x, const Drop& y) { return x.x_mm == y.x_mm && x.z_mm == y.z_mm && x.phase == y.phase; }));
}

TEST_CASE("U463 amounts, canopy, height, counts (8.3, 8.4 r17)") {
    CHECK(precip_per_cell(Precip::rain, false) == 240);
    CHECK(precip_per_cell(Precip::heavy, false) == 480);
    CHECK(precip_per_cell(Precip::snow, false) == 400);
    CHECK(precip_per_cell(Precip::rain, true) == 120);
    CHECK(precip_per_cell(Precip::heavy, true) == 240);
    CHECK(precip_per_cell(Precip::snow, true) == 200);
    CHECK(precip_per_cell(Precip::none, false) == 0);
    CHECK(precip_per_cell(Precip::blizzard, false) == 2000);  // r19
    CHECK(precip_per_cell(Precip::blizzard, true) == 1000);
    CHECK(snow_per_cell(true, true) == 1000);
    CHECK(snow_per_cell(false, true) == 200);
    CHECK(snow_speed(true) == BLIZZARD_SPEED_MPS);
    CHECK(snow_speed(false) == SNOW_SPEED_MPS);
    CHECK(precip_canopy_pm(0) == 1000);
    CHECK(precip_canopy_pm(1000) == 250);
    CHECK(precip_canopy_pm(500) == 625);
    // 8.3: sigma at -1.0, 0 and +1.0 C, and with height.
    CHECK(snow_share_pm(-10, 0) == 1000);
    CHECK(snow_share_pm(0, 0) == 500);
    CHECK(snow_share_pm(10, 0) == 0);
    CHECK(snow_share_pm(20, 0) == 0);
    CHECK(snow_share_pm(10, 1000000) == 1000);  // 6.5 C colder 1 km up
    CHECK(snow_share_pm(10, 153847) == 500);    // 10 tenths at 153.8 m
    CHECK(snow_share_pm(0, -5000) == 500);      // below the ground: no change
    const WeatherRow& rain = weather_row(Weather::rain);
    PrecipAmounts a = precip_amounts(rain, 0, 0, 1700, true);
    CHECK(a.rain_pm == 1000);
    CHECK(a.snow_pm == 0);
    CHECK(a.rain_kind == Precip::rain);
    a = precip_amounts(rain, 400, 1000, 1700, true);
    CHECK(a.rain_pm == 600 * 250 / 1000);
    CHECK(a.snow_pm == 400 * 250 / 1000);
    CHECK(a.sigma_pm == 400);
    a = precip_amounts(rain, 0, 0, 40001, true);
    CHECK(a.rain_pm == 0);  // above the cut-off
    a = precip_amounts(rain, 0, 0, 1700, false);
    CHECK(a.rain_pm == 0);  // --precip off
    a = precip_amounts(weather_row(Weather::snow), 0, 0, 1700, true);
    CHECK(a.snow_pm == 1000);
    CHECK(a.rain_pm == 0);
    CHECK(a.sigma_pm == 1000);
    CHECK_FALSE(a.snow_heavy);
    a = precip_amounts(weather_row(Weather::snowstorm), 0, 0, 1700, true);  // r19
    CHECK(a.snow_pm == 1000);
    CHECK(a.rain_pm == 0);
    CHECK(a.snow_heavy);
    a = precip_amounts(weather_row(Weather::storm), 300, 0, 1700, true);  // a storm at height: its snow is a blizzard
    CHECK(a.snow_pm == 300);
    CHECK(a.rain_pm == 700);
    CHECK(a.snow_heavy);
    a = precip_amounts(weather_row(Weather::overcast), 0, 0, 1700, true);
    CHECK(a.rain_pm == 0);
    CHECK(a.snow_pm == 0);
    // The temperature at the head: exact at a cell centre, between them bilinear.
    const int n = 4;
    std::vector<std::int16_t> t(16, 0);
    t[static_cast<std::size_t>(1 * n + 1)] = 100;
    const std::int64_t c1 = 16000 * 1 - 8000 * n;  // cell 1's centre
    CHECK(temperature_at(t, n, c1, c1) == 100);
    CHECK(temperature_at(t, n, c1 + 8000, c1) == 50);
    CHECK_FALSE(temperature_at({}, n, 0, 0).has_value());
    // The shader text: the clock and the head centre only.
    const std::string code = precip_shader_code();
    CHECK(code.find("unmapped_wind_time") != std::string::npos);
    CHECK(code.find("unmapped_camera") != std::string::npos);
    CHECK(code.find("TIME;") == std::string::npos);
    CHECK(code.find(" TIME") == std::string::npos);
}

TEST_CASE("U464 VR left trigger hysteresis; U315 lightning (8.5, 10.3 r17)") {
    const auto steps = [](std::vector<double> values, bool focused) {
        bool armed = true;
        int n = 0;
        for (const double v : values) {
            n += trigger_step(armed, v, focused) ? 1 : 0;
        }
        return n;
    };
    CHECK(steps({0.85, 0.5, 0.85}, true) == 1);
    CHECK(steps({0.85, 0.2, 0.85}, true) == 2);
    CHECK(steps({0.85, 0.2, 0.85}, false) == 0);
    CHECK(steps({0.0, 0.9, 0.9, 0.9}, true) == 1);
    // Through vr_step: the event, and the left X and right A, B keep theirs.
    VrState s;
    VrInput in;
    in.focused = true;
    const VrGround g = [](double, double) { return 0.0; };
    const VrConfig cfg;
    const VrStart start;
    in.trigger_left = 0.9;
    CHECK(vr_step(s, in, 0.01, g, cfg, start).weather_step);
    CHECK_FALSE(vr_step(s, in, 0.01, g, cfg, start).weather_step);
    in.trigger_left = 0.1;
    in.x_left = true;
    const VrEvents e = vr_step(s, in, 0.01, g, cfg, start);
    CHECK_FALSE(e.weather_step);
    CHECK(e.time_step);
    in.trigger_left = 0.95;
    CHECK(vr_step(s, in, 0.01, g, cfg, start).weather_step);
    // U315: gaps in [45, 120] s, reproducible; the envelope's peak and length; frozen none.
    for (std::uint64_t k = 1; k <= 1000; ++k) {
        const int gap = lightning_gap_s(42, k);
        CHECK(gap >= 45);
        CHECK(gap <= 120);
    }
    CHECK(lightning_time(42, 0) == LIGHTNING_FIRST_S);
    CHECK(lightning_time(42, 3) == lightning_time(42, 3));
    const double t1 = lightning_time(42, 1);
    double peak = 0.0;
    double lit = 0.0;
    for (int i = 0; i < 2000; ++i) {
        const double e2 = lightning_envelope(42, t1 - 0.5 + i * 0.001, false);
        peak = std::max(peak, e2);
        lit += e2 > 0.0 ? 0.001 : 0.0;
    }
    CHECK(peak == 1.0);
    CHECK(peak * FLASH_AMBIENT_ADD <= 0.35);
    CHECK(lit == doctest::Approx(FLASH_RISE_S + FLASH_HOLD_S + FLASH_FALL_S).epsilon(0.01));
    CHECK(lightning_envelope(42, t1 + 0.2, true) == 0.0);
    CHECK(lightning_envelope(42, 10.0, false) == 0.0);
    CHECK(lightning_envelope(42, t1 + 5.0, false) == 0.0);
}

TEST_CASE("U465 status items of 10.4 r17") {
    WeatherStatus s;
    s.kind = Weather::rain;
    s.from_auto = true;
    s.layers = true;
    s.rain_mm = 1130;
    s.temp_tenths = 64;
    CHECK(weather_status_text(s) == "weather rain (auto: 1130 mm, 6.4 C)");
    s.sigma_pm = 400;
    CHECK(weather_status_text(s) == "weather rain (auto: 1130 mm, 6.4 C), snow 0.40 here");
    s.area = "region 6";  // r19
    CHECK(weather_status_text(s) == "weather rain (auto: region 6, 1130 mm, 6.4 C), snow 0.40 here");
    s.area.clear();
    s.layers = false;
    s.kind = Weather::clear;
    CHECK(weather_status_text(s) == "weather clear (auto: no climate layers)");
    s.from_auto = false;
    s.kind = Weather::light_clouds;
    CHECK(weather_status_text(s) == "weather light clouds");
    s.kind = Weather::storm;
    s.sigma_pm = 0;
    s.precip_off = true;
    s.lightning_off = true;
    CHECK(weather_status_text(s) == "weather storm, precip off, lightning off");
    s.as_v3d13 = true;
    CHECK(weather_status_text(s) == "weather as V3D-13");
    CHECK(tenths_c(-5) == "-0.5 C");
    CHECK(tenths_c(0) == "0.0 C");
    AtmosphereStatus a;
    a.minutes = 13 * 60 + 32;
    a.weather = "weather overcast";
    a.wind_mist = "wind 0.40 toward NE to 30 m, mist none";
    CHECK(atmosphere_status_line(a) == "atmosphere: time 13:32 (afternoon, sun 210/39), weather overcast, wind 0.40 toward NE to 30 m, mist none; fog depth to 16000 m");
}

TEST_CASE("U466 trace v2 record, v1 still read, incident lines carry the counters (10.5 r17)") {
    TraceRecord r;
    r.frame = 7;
    r.t_us = 123456;
    r.gpu_us = 12500;
    r.interval_us = 11100;
    r.calls = 2210;
    r.primitives = 3420000;
    r.objects = 1890;
    r.state = 3;
    r.fireflies = 24;
    r.sparkles = 14;
    r.precip = 3000;
    r.flags = TRACE_SETTLED | TRACE_FOCUSED | TRACE_DRAWN;
    unsigned char buf[TRACE_RECORD_BYTES];
    encode_trace_record(r, buf);
    const TraceRecord d = decode_trace_record(buf);
    CHECK(d.calls == 2210);
    CHECK(d.primitives == 3420000);
    CHECK(d.objects == 1890);
    CHECK(d.state == 3);
    CHECK(d.fireflies == 24);
    CHECK(d.sparkles == 14);
    CHECK(d.precip == 3000);
    // A version 1 file: 80-byte records, the new fields 0.
    TraceHeader h;
    h.version = 1;
    std::string text = trace_header_text(h);
    const std::string rec80 = "record 80\n";
    const std::size_t at = text.find("record ");
    REQUIRE(at != std::string::npos);
    text.replace(at, text.find('\n', at) - at + 1, rec80);
    std::string bytes = text;
    bytes.append(reinterpret_cast<const char*>(buf), TRACE_RECORD_BYTES_V1);
    const TraceFile f1 = parse_trace(bytes);
    CHECK(f1.error.empty());
    REQUIRE(f1.records.size() == 1);
    CHECK(f1.records[0].calls == 0);
    CHECK(f1.records[0].gpu_us == 12500);
    // Version 2: the summary's worst-own line names the counters and state.
    TraceHeader h2;
    std::string b2 = trace_header_text(h2);
    for (std::uint32_t i = 0; i < 5; ++i) {
        TraceRecord x = r;
        x.frame = i;
        x.t_us = i * 11000u;
        x.gpu_us = i == 3 ? 13500u : 7700u;
        unsigned char rb[TRACE_RECORD_BYTES];
        encode_trace_record(x, rb);
        b2.append(reinterpret_cast<const char*>(rb), TRACE_RECORD_BYTES);
    }
    TraceFile f2 = parse_trace(b2);
    CHECK(f2.error.empty());
    REQUIRE(f2.records.size() == 5);
    // r19: state 0 in full, then only the states a worst line names, as changes.
    TraceState st;
    st.quality = "vr";
    st.time = "13:32";
    st.weather = "clear";
    f2.states = {st, st, st, st};
    f2.states[1].time = "18:00";
    f2.states[3].time = "18:00";
    f2.states[3].weather = "rain";
    const std::string sum = trace_summary_text(f2);
    CHECK(sum.find("worst own 1 at") != std::string::npos);
    CHECK(sum.find("calls 2210, primitives 3.42 M, objects 1890, motes 24/14, precip 3000, state 3") != std::string::npos);
    CHECK(sum.find("UNMAPPED-VR-TRACE: state 0: " + trace_state_text(st) + "\n") != std::string::npos);
    CHECK(sum.find("UNMAPPED-VR-TRACE: state 3 (since state 0): time 18:00, weather rain\n") != std::string::npos);
    CHECK(sum.find("state 1") == std::string::npos);
    CHECK(sum.find("state 2") == std::string::npos);
}

TEST_CASE("U467 state and sample line texts (10.5 r17)") {
    TraceState s;
    s.quality = "vr";
    s.lod_scale_pm = 500;
    s.impostor_scale_pm = 600;
    s.cover_radius_m = 88;
    s.near_radius_m = 1500;
    s.far_end_m = 6000;
    s.shadow_distance_m = 1500;
    s.shadow_splits = 2;
    s.shadow_split1_pm = 50;
    s.shadow_atlas = 8192;
    s.render_scale_pm = 1000;
    s.viewport_scale = 1.0;
    s.scaling_mode = "bilinear";
    s.msaa = 2;
    s.screen_aa = "fxaa";
    s.eye_w = 2368;
    s.eye_h = 2536;
    s.view = "vr proxy";
    s.time = "13:32";
    s.weather = "clear";
    s.wind_pm = 250;
    const std::string t = trace_state_text(s);
    CHECK(t == "quality vr (lod scale 0.50, impostor scale 0.60, cover radius 88 m, near radius 1500 m, far end 6000 m, shadows 1500 m, 2 splits, "
               "first 50 per mille, atlas 8192, plant shadows, ssao, render scale 1.00 set, viewport scale 1.00 bilinear, msaa 2x, screen aa fxaa, "
               "taa off), eye 2368 x 2536 (vr proxy), time 13:32, weather clear, wind 0.25, motes 0/0, precip 0");
    TraceSampleSum sum;
    for (int i = 0; i < 90; ++i) {
        TraceRecord r;
        r.gpu_us = i == 0 ? 9100u : 7700u;
        r.calls = 2210;
        r.primitives = 3420000;
        r.objects = 1890;
        sum.add(r);
    }
    CHECK(trace_sample_text(sum) == "gpu mean 7.72 ms, max 9.10 ms; calls 2210, primitives 3.42 M, objects 1890 (means of 90 frames)");
}

TEST_CASE("U468 r19: state changes, cloud drift, weather areas, snowstorm, tour text time") {
    // 10.5: the changes since the state before.
    TraceState a;
    a.quality = "vr";
    a.time = "13:32";
    a.weather = "storm";
    a.wind_pm = 1000;
    TraceState b = a;
    CHECK(trace_state_changes(a, b) == "no change");
    b.time = "18:00";
    b.precip = 5688;
    CHECK(trace_state_changes(a, b) == "time 18:00, precip 5688");
    b.shadow_atlas = 4096;
    CHECK(trace_state_changes(a, b) == "atlas 4096, time 18:00, precip 5688");
    CHECK(trace_state_items(a).size() == 23);
    // 5.11: speeds, still with the wind off; the offset summed over the clock.
    CHECK(cloud_speed_mps(250, true) == doctest::Approx(21.0));  // r20: 12 + 36 s
    CHECK(cloud_speed_mps(1000, true) == doctest::Approx(48.0));
    CHECK(cloud_speed_mps(1000, false) == 0.0);
    CloudDrift d;
    cloud_drift_step(d, 10.0, {0.0, -1.0}, 14.0);
    CHECK(d.off[1] == doctest::Approx(-0.14));  // the first step: v t
    cloud_drift_step(d, 20.0, {0.0, -1.0}, 32.0);
    CHECK(d.off[1] == doctest::Approx(-0.14 - 0.32));  // a change of speed: no jump
    cloud_drift_step(d, 20.0, {0.0, -1.0}, 32.0);
    CHECK(d.off[1] == doctest::Approx(-0.46));  // the clock stands: still
    cloud_drift_step(d, 5.0, {0.0, -1.0}, 32.0);
    CHECK(d.off[1] == doctest::Approx(-0.16));  // set back: v t
    CloudDrift frozen;
    cloud_drift_step(frozen, 0.0, {0.0, -1.0}, 32.0);
    CHECK(frozen.off[0] == 0.0);
    CHECK(frozen.off[1] == 0.0);
    // 8.1: a region's cells share one u and the region's means; the sea (id 0) takes blocks.
    const int n = 128;
    std::vector<std::uint16_t> region(static_cast<std::size_t>(n * n), 0);
    std::vector<std::uint16_t> rain(static_cast<std::size_t>(n * n), 700);
    std::vector<std::int16_t> temp(static_cast<std::size_t>(n * n), 80);
    for (int y = 10; y < 50; ++y) {
        for (int x = 10; x < 90; ++x) {
            const auto i = static_cast<std::size_t>(y * n + x);
            region[i] = 3;
            rain[i] = static_cast<std::uint16_t>(x < 50 ? 1000 : 2000);
        }
    }
    const WeatherRegionSums sums = weather_region_sums(region, rain, temp);
    REQUIRE(sums.cells.size() == 4);
    CHECK(sums.cells[3] == 40 * 80);
    const std::uint64_t seed = 42;
    const WeatherAuto r1 = weather_auto(seed, n, 12, 12, rain, temp, region, sums);
    const WeatherAuto r2 = weather_auto(seed, n, 88, 48, rain, temp, region, sums);
    CHECK(r1.area.region);
    CHECK(r1.area.id == 3);
    CHECK(r1.u == r2.u);
    CHECK(r1.kind == r2.kind);
    CHECK(r1.rain_mm == 1500);
    CHECK(r1.u == weather_area_u(seed, WeatherArea{true, 3, 0, 0}));
    CHECK(weather_area_text(r1.area) == "region 3");
    const WeatherAuto s1 = weather_auto(seed, n, 100, 100, rain, temp, region, sums);
    CHECK_FALSE(s1.area.region);
    CHECK(s1.area.bx == 1);
    CHECK(s1.area.by == 1);
    CHECK(weather_area_text(s1.area) == "block 1 1");
    CHECK(s1.rain_mm == 700);
    // Over many regions the kinds vary and storm stays rare at ordinary rainfall.
    std::array<int, WEATHER_COUNT> count{};
    for (int id = 1; id <= 400; ++id) {
        const int u = weather_area_u(seed, WeatherArea{true, id, 0, 0});
        ++count[static_cast<std::size_t>(weather_from_climate(u, 700, 80))];
    }
    CHECK(count[0] + count[1] > 200);
    CHECK(count[4] < 40);
    // Tour text: 8 s up to 12 words, 0.4 s a word beyond, at most 30 s.
    CHECK(text_word_count("1/8 1 Meadow, auto weather") == 5);
    CHECK(tour_text_seconds("1/2 first stop") == 8.0);
    CHECK(tour_text_seconds("a b c d e f g h i j k l") == 8.0);
    CHECK(tour_text_seconds("a b c d e f g h i j k l m n m") == doctest::Approx(9.2));
    std::string many;
    for (int i = 0; i < 100; ++i) {
        many += "word ";
    }
    CHECK(tour_text_seconds(many) == 30.0);
}

// V3D-14 r21 (8.4; Paul's headset run of 2026-12-19: snow "coming down and
// then shooting back up" over a ridge at 521 516, drops not reaching the
// ground at 519 501): a drop never rises or jumps within a life, is hidden
// from meeting the surface to its life's end, and a drop shown at its life's
// end is on the surface; on a ridge, read from the height map as the shader
// reads it, across the maps of neighbouring anchor cells, and through a
// change of the wind.
TEST_CASE("U472 r21: drops fall to the surface without rising, on a ridge and across anchor cells") {
    const int n = 256;
    const AnchorCell cell = anchor_head_cell(1000, 2000, n);
    std::vector<Drop> drops;
    cell_drops(cell, n, SNOW_KEY, 160, drops);
    double cx = 0.0;
    for (const Drop& d : drops) {
        cx += static_cast<double>(d.x_mm) / 1000.0;
    }
    cx /= static_cast<double>(drops.size());
    // A ridge along z through the cell: flanks of slope 2.5, 30 m high, and
    // a 4 m rock block on its crest (the drawn triangles of a box).
    const auto ridge = [cx](double x, double) { return 100.0 + 30.0 * std::max(0.0, 1.0 - std::abs(x - cx) / 12.0); };
    std::vector<PrecipTri> box;
    {
        const double x0 = cx - 2.0, x1 = cx + 2.0, y0 = 120.0, y1 = 134.0;
        const double zc = static_cast<double>(drops[0].z_mm) / 1000.0, z0 = zc - 3.0, z1 = zc + 3.0;
        const std::array<double, 3> A{x0, y1, z0}, B{x1, y1, z0}, C{x1, y1, z1}, D{x0, y1, z1}, E{x0, y0, z0}, F{x1, y0, z0}, G{x1, y0, z1}, H{x0, y0, z1};
        box = {{A, B, C}, {A, C, D}, {E, F, B}, {E, B, A}, {F, G, C}, {F, C, B}, {G, H, D}, {G, D, C}, {H, E, A}, {H, A, D}};
    }
    // The maps of this cell and of its east neighbour (the shader's sampling).
    const auto map_of = [&](AnchorCell c) {
        const double x0 = static_cast<double>(anchor_corner_mm(c.x - PRECIP_REACH_CELLS, n)) / 1000.0 - 32.0;
        const double z0 = static_cast<double>(anchor_corner_mm(c.y - PRECIP_REACH_CELLS, n)) / 1000.0 - 32.0;
        return build_precip_map(x0, z0, 1.0, 145, ridge, box);
    };
    const PrecipMap ma = map_of(cell), mb = map_of(AnchorCell{cell.x + 1, cell.y});
    const auto sa = [&](double x, double z) { return precip_map_surface(ma, x, z); };
    const auto sb = [&](double x, double z) { return precip_map_surface(mb, x, z); };
    // The rock's top is read where it covers whole texels, not at its rim.
    CHECK(sa(cx, static_cast<double>(drops[0].z_mm) / 1000.0) == doctest::Approx(134.0));
    CHECK(sa(cx + 2.4, static_cast<double>(drops[0].z_mm) / 1000.0) < 130.0);
    int rose = 0, jumped = 0, reshown = 0, under = 0, lives = 0, landed = 0, met = 0, map_differs = 0, shown_n = 0;
    double worst_end = 0.0;
    for (const bool snow : {true, false}) {
        for (const double dir : {1.0, -1.0}) {
            const double speed = snow ? BLIZZARD_SPEED_MPS : RAIN_SPEED_MPS;
            const auto target = precip_drift({dir, 0.0}, 1000, snow, true);
            PrecipDrift pd;
            precip_drift_update(pd, target, 0.0, PRECIP_COLUMN_M / speed, true);
            for (std::size_t i = 0; i < drops.size(); i += 4) {
                const Drop& d = drops[i];
                DropPlace prev;
                bool have = false;
                bool hidden_seen = false;
                PrecipDrift pdl = pd;
                for (double t = 0.0; t < 30.0; t += 0.01) {
                    if (std::abs(t - 11.0) < 0.005) {
                        // The wind turns: lives begun from now take the new drift.
                        precip_drift_update(pdl, {-target[0] * 0.5, 0.7}, t, PRECIP_COLUMN_M / speed, false);
                    }
                    const DropPlace p = drop_place(d, sa, t, speed, pdl, snow);
                    if (std::abs(p.y - drop_place(d, sb, t, speed, pdl, snow).y) > 1e-4) {
                        ++map_differs;
                    }
                    if (have && p.fall > prev.fall) {  // the same life
                        rose += p.y > prev.y + 1e-9 ? 1 : 0;
                        jumped += std::hypot(p.x - prev.x, p.z - prev.z) > 0.01 * (std::hypot(target[0], target[1]) + 3.0) + 1e-6 ? 1 : 0;
                        reshown += (hidden_seen && p.shown) ? 1 : 0;
                    } else {
                        if (have) {
                            ++lives;
                            if (prev.shown) {
                                ++landed;
                                // At the life's very end it is on the surface there.
                                const double life = PRECIP_COLUMN_M / speed;
                                const DropPlace e = drop_place(d, sa, t - 0.01 + (1.0 - prev.fall) * life - 1e-7, speed, pdl, snow);
                                worst_end = std::max(worst_end, std::abs(e.y - sa(e.x, e.z)));
                            } else {
                                ++met;
                            }
                        }
                        hidden_seen = false;
                        if (have) {
                            CHECK(p.shown);  // born shown, above every sampled surface
                        }
                        CHECK(p.top >= p.end + PRECIP_COLUMN_M);
                    }
                    if (p.shown && p.y < sa(p.x, p.z) - 0.5) {
                        ++under;  // between samples under the surface (the depth test hides it), more than 0.5 m
                    }
                    shown_n += p.shown ? 1 : 0;
                    hidden_seen = hidden_seen || !p.shown;
                    prev = p;
                    have = true;
                }
            }
        }
    }
    INFO("lives " << lives << ", landed " << landed << ", met the surface on the way " << met << ", worst end " << worst_end << ", shown samples " << shown_n
                    << ", of them more than 0.5 m under the surface " << under);
    CHECK(rose == 0);
    CHECK(jumped == 0);
    CHECK(reshown == 0);
    CHECK(under * 20 < shown_n);  // a drop that runs into the ridge between two samples is hidden by the depth test there
    CHECK(map_differs == 0);
    CHECK(lives > 100);
    CHECK(landed > lives / 2);
    CHECK(worst_end < 0.01);  // shown to its end: it ends on the surface
    // Flat ground: the column of before (ground + column (1 - f)), from upwind.
    const DropPlace q = drop_place(drops[0], 50.0, 3.0, SNOW_SPEED_MPS, {0.0, 0.0}, false);
    CHECK(q.y == doctest::Approx(50.0 + PRECIP_COLUMN_M * (1.0 - q.fall)));
    CHECK(q.shown);
}
