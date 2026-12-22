#include "terrain/frame_trace.hpp"

#include "terrain/terrain_data.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <sstream>

#ifdef _MSC_VER
#include <share.h>  // _SH_DENYWR for _fsopen
#endif

#include "terrain/species.hpp"

namespace unmapped::terrain {

namespace {

void put_u16(unsigned char* p, std::uint16_t v) {
    p[0] = static_cast<unsigned char>(v & 0xffu);
    p[1] = static_cast<unsigned char>((v >> 8) & 0xffu);
}
void put_u32(unsigned char* p, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) {
        p[i] = static_cast<unsigned char>((v >> (8 * i)) & 0xffu);
    }
}
void put_u64(unsigned char* p, std::uint64_t v) {
    for (int i = 0; i < 8; ++i) {
        p[i] = static_cast<unsigned char>((v >> (8 * i)) & 0xffu);
    }
}
void put_f32(unsigned char* p, float f) {
    std::uint32_t v = 0;
    std::memcpy(&v, &f, 4);
    put_u32(p, v);
}
std::uint16_t get_u16(const unsigned char* p) { return static_cast<std::uint16_t>(p[0] | (p[1] << 8)); }
std::uint32_t get_u32(const unsigned char* p) {
    std::uint32_t v = 0;
    for (int i = 3; i >= 0; --i) {
        v = (v << 8) | p[i];
    }
    return v;
}
std::uint64_t get_u64(const unsigned char* p) {
    std::uint64_t v = 0;
    for (int i = 7; i >= 0; --i) {
        v = (v << 8) | p[i];
    }
    return v;
}
float get_f32(const unsigned char* p) {
    const std::uint32_t v = get_u32(p);
    float f = 0.0f;
    std::memcpy(&f, &v, 4);
    return f;
}

std::string one_line(std::string s) {
    for (char& c : s) {
        if (c == '\n' || c == '\r') {
            c = ' ';
        }
    }
    return s;
}

std::string fmt(const char* f, double v) {
    char buf[64];
    std::snprintf(buf, sizeof buf, f, v);
    return buf;
}
std::string ms(std::uint64_t us) { return fmt("%.1f", static_cast<double>(us) / 1000.0); }

template <typename T>
T percentile(std::vector<T> v, int p) {
    if (v.empty()) {
        return T{};
    }
    std::sort(v.begin(), v.end());
    const std::size_t rank = (v.size() * static_cast<std::size_t>(p) + 99) / 100;
    return v[std::max<std::size_t>(rank, 1) - 1];
}

}  // namespace

// --- The file ----------------------------------------------------------------------------

void encode_trace_record(const TraceRecord& r, unsigned char* p) {
    put_u32(p + 0, r.frame);
    put_u64(p + 4, r.t_us);
    put_f32(p + 12, r.x);
    put_f32(p + 16, r.y);
    put_f32(p + 20, r.z);
    put_f32(p + 24, r.heading_deg);
    put_f32(p + 28, r.pitch_deg);
    put_f32(p + 32, r.roll_deg);
    put_f32(p + 36, r.above);
    put_u16(p + 40, static_cast<std::uint16_t>(r.cell_x));
    put_u16(p + 42, static_cast<std::uint16_t>(r.cell_y));
    put_u32(p + 44, r.interval_us);
    put_u32(p + 48, r.main_us);
    put_u32(p + 52, r.render_cpu_us);
    put_u32(p + 56, r.gpu_us);
    put_f32(p + 60, r.origin_x);
    put_f32(p + 64, r.origin_y);
    put_f32(p + 68, r.origin_z);
    put_f32(p + 72, r.origin_yaw_deg);
    p[76] = r.flags;
    p[77] = static_cast<unsigned char>(r.mode);
    put_u16(p + 78, static_cast<std::uint16_t>(r.tour));
    put_u32(p + 80, r.calls);
    put_u32(p + 84, r.primitives);
    put_u32(p + 88, r.objects);
    put_u16(p + 92, r.state);
    put_u16(p + 94, r.fireflies);
    put_u16(p + 96, r.sparkles);
    put_u16(p + 98, r.precip);
    put_u16(p + 100, r.pipelines);
    put_u16(p + 102, r.nodes);
    put_u16(p + 104, r.main_cells);
    put_u16(p + 106, r.cells_attached);
    put_u16(p + 108, r.span1);
    put_u16(p + 110, r.span2);
    put_u16(p + 112, r.span1_us);
    put_u16(p + 114, r.span2_us);
}

TraceRecord decode_trace_record(const unsigned char* p, int version) {
    TraceRecord r;
    r.frame = get_u32(p + 0);
    r.t_us = get_u64(p + 4);
    r.x = get_f32(p + 12);
    r.y = get_f32(p + 16);
    r.z = get_f32(p + 20);
    r.heading_deg = get_f32(p + 24);
    r.pitch_deg = get_f32(p + 28);
    r.roll_deg = get_f32(p + 32);
    r.above = get_f32(p + 36);
    r.cell_x = static_cast<std::int16_t>(get_u16(p + 40));
    r.cell_y = static_cast<std::int16_t>(get_u16(p + 42));
    r.interval_us = get_u32(p + 44);
    r.main_us = get_u32(p + 48);
    r.render_cpu_us = get_u32(p + 52);
    r.gpu_us = get_u32(p + 56);
    r.origin_x = get_f32(p + 60);
    r.origin_y = get_f32(p + 64);
    r.origin_z = get_f32(p + 68);
    r.origin_yaw_deg = get_f32(p + 72);
    r.flags = p[76];
    r.mode = p[77] <= 2 ? static_cast<TraceMode>(p[77]) : TraceMode::flat;
    r.tour = static_cast<std::int16_t>(get_u16(p + 78));
    if (version >= 2) {
        r.calls = get_u32(p + 80);
        r.primitives = get_u32(p + 84);
        r.objects = get_u32(p + 88);
        r.state = get_u16(p + 92);
        r.fireflies = get_u16(p + 94);
        r.sparkles = get_u16(p + 96);
        r.precip = get_u16(p + 98);
    }
    if (version >= 3) {
        r.pipelines = get_u16(p + 100);
        r.nodes = get_u16(p + 102);
        r.main_cells = get_u16(p + 104);
        r.cells_attached = get_u16(p + 106);
        r.span1 = get_u16(p + 108);
        r.span2 = get_u16(p + 110);
        r.span1_us = get_u16(p + 112);
        r.span2_us = get_u16(p + 114);
    }
    return r;
}

std::string trace_header_text(const TraceHeader& h) {
    std::string s = std::string(TRACE_MAGIC) + " " + std::to_string(h.version) + "\n";
    s += "world " + one_line(h.world) + "\n";
    s += "map " + std::to_string(h.map) + "\n";
    s += "relief " + fmt("%.3f", h.relief) + "\n";
    s += "quality " + one_line(h.quality) + "\n";
    s += "view " + one_line(h.view) + "\n";
    s += "refresh " + std::to_string(h.refresh) + "\n";
    s += "options " + one_line(h.options) + "\n";
    s += "record " + std::to_string(TRACE_RECORD_BYTES) + "\n";
    s += "end\n";
    return s;
}

TraceFile parse_trace(std::string_view bytes) {
    TraceFile out;
    std::size_t pos = 0;
    auto next_line = [&](std::string& line) {
        const std::size_t e = bytes.find('\n', pos);
        if (e == std::string_view::npos || e - pos > 65536) {
            return false;
        }
        line.assign(bytes.substr(pos, e - pos));
        pos = e + 1;
        return true;
    };
    std::string line;
    if (!next_line(line) || line.rfind(std::string(TRACE_MAGIC) + " ", 0) != 0) {
        out.error = "not a frame trace (no UNMAPPED-TRACE header)";
        return out;
    }
    out.header.version = std::atoi(line.c_str() + std::strlen(TRACE_MAGIC) + 1);
    if (out.header.version < 1 || out.header.version > TRACE_VERSION) {
        out.error = "trace format version " + std::to_string(out.header.version) + " (this reader knows " + std::to_string(TRACE_VERSION) + ")";
        return out;
    }
    std::size_t record = 0;
    for (;;) {
        if (!next_line(line)) {
            out.error = "the header has no end line";
            return out;
        }
        if (line == "end") {
            break;
        }
        const std::size_t sp = line.find(' ');
        const std::string key = line.substr(0, sp);
        const std::string value = sp == std::string::npos ? std::string() : line.substr(sp + 1);
        if (key == "world") {
            out.header.world = value;
        } else if (key == "map") {
            out.header.map = std::atoi(value.c_str());
        } else if (key == "relief") {
            out.header.relief = std::atof(value.c_str());
        } else if (key == "quality") {
            out.header.quality = value;
        } else if (key == "view") {
            out.header.view = value;
        } else if (key == "refresh") {
            out.header.refresh = std::atoi(value.c_str());
        } else if (key == "options") {
            out.header.options = value;
        } else if (key == "record") {
            record = static_cast<std::size_t>(std::atoi(value.c_str()));
        }
    }
    const std::size_t want = trace_record_bytes(out.header.version);
    if (record != want) {
        out.error = "record size " + std::to_string(record) + " (expected " + std::to_string(want) + ")";
        return out;
    }
    const std::size_t body = bytes.size() - pos;
    const std::size_t n = body / want;
    out.trailing_bytes = body % want;
    out.records.reserve(n);
    const auto* data = reinterpret_cast<const unsigned char*>(bytes.data() + pos);
    for (std::size_t i = 0; i < n; ++i) {
        out.records.push_back(decode_trace_record(data + i * want, out.header.version));
    }
    return out;
}

TraceFile read_trace_file(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        TraceFile out;
        out.error = "cannot read " + path;
        return out;
    }
    const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return parse_trace(bytes);
}

// --- The writer --------------------------------------------------------------------------

TraceWriter::TraceWriter() = default;

namespace {

// MSVC deprecates std::fopen (C4996, an error under /W4 /WX); its fopen_s
// opens the file unshared, which would stop a reader (the trace's own
// emergency read) while the writer holds it. _fsopen with _SH_DENYWR lets
// readers in and is not deprecated.
std::FILE* open_for_writing(const std::string& path) noexcept {
#ifdef _MSC_VER
    return _fsopen(path.c_str(), "wb", _SH_DENYWR);
#else
    return std::fopen(path.c_str(), "wb");
#endif
}

}  // namespace

TraceWriter::~TraceWriter() {
    if (worker_.joinable() || file_ != nullptr) {
        finish();
    }
}

bool TraceWriter::open(const std::string& path, const TraceHeader& header, std::string& error) {
    if (file_ != nullptr) {
        error = "the trace is already open";
        return false;
    }
    file_ = open_for_writing(path);
    if (file_ == nullptr) {
        error = "cannot write " + path;
        return false;
    }
    path_ = path;
    const std::string h = trace_header_text(header);
    if (std::fwrite(h.data(), 1, h.size(), file_) != h.size()) {
        write_error_.store(true);
    }
    std::fflush(file_);
    chunks_.clear();
    for (std::size_t i = 0; i < CHUNKS; ++i) {
        chunks_.push_back(std::make_unique<Chunk>());
    }
    free_.clear();
    full_.clear();
    free_.reserve(CHUNKS);
    full_.reserve(CHUNKS);
    for (std::size_t i = 1; i < CHUNKS; ++i) {
        free_.push_back(static_cast<int>(i));
    }
    cur_.store(0);
    cur_n_.store(0);
    stop_ = false;
    worker_buf_.assign(CHUNK * TRACE_RECORD_BYTES, 0);
    emergency_buf_.assign(CHUNK * TRACE_RECORD_BYTES, 0);
    worker_ = std::thread([this]() { run(); });
    return true;
}

void TraceWriter::add(const TraceRecord& r) noexcept {
    if (file_ == nullptr) {
        return;
    }
    added_.fetch_add(1, std::memory_order_relaxed);
    int c = cur_.load(std::memory_order_relaxed);
    if (c < 0) {
        // Every chunk was waiting for the worker: take one when it is back.
        const std::lock_guard<std::mutex> lock(qm_);
        if (free_.empty()) {
            dropped_.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        c = free_.back();
        free_.pop_back();
        cur_n_.store(0, std::memory_order_relaxed);
        cur_.store(c, std::memory_order_release);
    }
    const std::size_t n = cur_n_.load(std::memory_order_relaxed);
    chunks_[static_cast<std::size_t>(c)]->recs[n] = r;
    cur_n_.store(n + 1, std::memory_order_release);
    if (n + 1 == CHUNK) {
        {
            const std::lock_guard<std::mutex> lock(qm_);
            chunk_n_[static_cast<std::size_t>(c)] = CHUNK;
            full_.push_back(c);
            if (free_.empty()) {
                cur_.store(-1, std::memory_order_release);
            } else {
                const int next = free_.back();
                free_.pop_back();
                cur_n_.store(0, std::memory_order_relaxed);
                cur_.store(next, std::memory_order_release);
            }
        }
        cv_.notify_one();
    }
}

bool TraceWriter::write_chunk(int index, std::size_t n, std::vector<unsigned char>& buf) {
    const Chunk& c = *chunks_[static_cast<std::size_t>(index)];
    for (std::size_t i = 0; i < n; ++i) {
        encode_trace_record(c.recs[i], buf.data() + i * TRACE_RECORD_BYTES);
    }
    const std::size_t bytes = n * TRACE_RECORD_BYTES;
    const bool ok = std::fwrite(buf.data(), 1, bytes, file_) == bytes;
    if (!ok) {
        write_error_.store(true);
    } else {
        written_.fetch_add(n);
    }
    return ok;
}

void TraceWriter::run() {
    for (;;) {
        {
            std::unique_lock<std::mutex> lock(qm_);
            cv_.wait(lock, [this]() { return stop_ || !full_.empty(); });
            if (full_.empty() && stop_) {
                return;
            }
        }
        const std::lock_guard<std::timed_mutex> file_lock(fm_);
        if (emergency_done_.load()) {
            return;
        }
        int index = -1;
        std::size_t n = 0;
        {
            const std::lock_guard<std::mutex> lock(qm_);
            if (full_.empty()) {
                continue;
            }
            index = full_.front();
            full_.erase(full_.begin());
            n = chunk_n_[static_cast<std::size_t>(index)];
        }
        write_chunk(index, n, worker_buf_);
        std::fflush(file_);
        {
            const std::lock_guard<std::mutex> lock(qm_);
            free_.push_back(index);
        }
    }
}

TraceWriter::Result TraceWriter::finish() {
    Result r;
    if (file_ == nullptr) {
        return r;
    }
    {
        const std::lock_guard<std::mutex> lock(qm_);
        const int c = cur_.load();
        const std::size_t n = cur_n_.load();
        if (c >= 0 && n > 0) {
            chunk_n_[static_cast<std::size_t>(c)] = n;
            full_.push_back(c);
        }
        cur_.store(-1);
        cur_n_.store(0);
        stop_ = true;
    }
    cv_.notify_one();
    if (worker_.joinable()) {
        worker_.join();
    }
    std::fclose(file_);
    file_ = nullptr;
    r.written = written_.load();
    r.dropped = dropped_.load();
    r.write_error = write_error_.load();
    return r;
}

void TraceWriter::emergency_flush(int wait_ms) noexcept {
    if (file_ == nullptr || emergency_done_.load()) {
        return;
    }
    std::unique_lock<std::timed_mutex> file_lock(fm_, std::defer_lock);
    if (!file_lock.try_lock_for(std::chrono::milliseconds(wait_ms))) {
        return;
    }
    // The queue's mutex may be held by a main thread stuck in add() (it is
    // never held across a wait): try it for the same time.
    const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(wait_ms);
    std::unique_lock<std::mutex> lock(qm_, std::defer_lock);
    while (!lock.try_lock()) {
        if (std::chrono::steady_clock::now() > until) {
            return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    for (const int index : full_) {
        write_chunk(index, chunk_n_[static_cast<std::size_t>(index)], emergency_buf_);
    }
    full_.clear();
    const int c = cur_.load(std::memory_order_acquire);
    const std::size_t n = cur_n_.load(std::memory_order_acquire);
    if (c >= 0 && n > 0) {
        write_chunk(c, n, emergency_buf_);
    }
    std::fflush(file_);
    emergency_done_.store(true);
}

// --- The analysis ------------------------------------------------------------------------

double angle_diff_deg(double a, double b) noexcept {
    double d = std::fmod(a - b, 360.0);
    if (d > 180.0) {
        d -= 360.0;
    } else if (d <= -180.0) {
        d += 360.0;
    }
    return d;
}

HeadMotion head_motion(std::span<const TraceRecord> recs, std::size_t i, double window_s) {
    HeadMotion m;
    if (recs.size() < 2 || i >= recs.size()) {
        return m;
    }
    const double t = recs[i].t_s();
    std::size_t a = i;
    while (a > 0 && t - recs[a - 1].t_s() <= window_s) {
        --a;
    }
    std::size_t b = i;
    while (b + 1 < recs.size() && recs[b + 1].t_s() - t <= window_s) {
        ++b;
    }
    if (a == b) {
        a = i > 0 ? i - 1 : i;
        b = i + 1 < recs.size() ? i + 1 : i;
    }
    const double dt = recs[b].t_s() - recs[a].t_s();
    if (!(dt > 0.0)) {
        return m;
    }
    double turn = 0.0;
    for (std::size_t k = a; k < b; ++k) {
        turn += angle_diff_deg(static_cast<double>(recs[k + 1].heading_deg), static_cast<double>(recs[k].heading_deg));
    }
    const double dx = static_cast<double>(recs[b].x - recs[a].x);
    const double dy = static_cast<double>(recs[b].y - recs[a].y);
    const double dz = static_cast<double>(recs[b].z - recs[a].z);
    m.turn_deg_s = std::abs(turn) / dt;
    m.speed_m_s = std::sqrt(dx * dx + dy * dy + dz * dz) / dt;
    return m;
}

std::vector<TraceIncident> trace_incidents(std::span<const TraceRecord> recs, TraceMetric metric, std::size_t n, double gap_s) {
    const std::uint64_t threshold = metric == TraceMetric::interval ? TRACE_LATE_US : TRACE_OWN_OVER_US;
    auto value = [metric](const TraceRecord& r) -> std::uint64_t { return metric == TraceMetric::interval ? r.interval_us : r.own_us(); };
    std::vector<std::size_t> order;
    for (std::size_t i = 0; i < recs.size(); ++i) {
        if (recs[i].counted()) {
            order.push_back(i);
        }
    }
    // Worst first; ties by time.
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return value(recs[a]) > value(recs[b]); });
    std::vector<TraceIncident> out;
    for (const std::size_t i : order) {
        const std::uint64_t v = value(recs[i]);
        const bool over = v > threshold;
        const double start = recs[i].t_s() - static_cast<double>(recs[i].interval_us) * 1.0e-6;
        const double end = recs[i].t_s();
        TraceIncident* near = nullptr;
        for (TraceIncident& inc : out) {
            if (start <= inc.t_end_s + gap_s && end >= inc.t_start_s - gap_s) {
                near = &inc;
                break;
            }
        }
        if (near != nullptr) {
            if (over) {
                near->count += 1;
                near->t_start_s = std::min(near->t_start_s, start);
                near->t_end_s = std::max(near->t_end_s, end);
            }
            continue;
        }
        if (out.size() >= n) {
            if (!over) {
                break;
            }
            continue;
        }
        TraceIncident inc;
        inc.worst = i;
        inc.worst_us = v;
        inc.t_start_s = start;
        inc.t_end_s = end;
        inc.count = over ? 1 : 0;
        out.push_back(inc);
    }
    return out;
}

std::size_t band_of(const std::array<double, 5>& edges, double v) noexcept {
    std::size_t b = 0;
    for (std::size_t k = 1; k < edges.size(); ++k) {
        if (v >= edges[k]) {
            b = k;
        }
    }
    return b;
}

TraceHistogram trace_histogram(std::span<const TraceRecord> recs) {
    TraceHistogram h;
    for (std::size_t i = 0; i < recs.size(); ++i) {
        const TraceRecord& r = recs[i];
        if (!r.counted()) {
            continue;
        }
        const HeadMotion m = head_motion(recs, i);
        const std::size_t tb = band_of(TURN_BANDS, m.turn_deg_s);
        const std::size_t sb = band_of(SPEED_BANDS, m.speed_m_s);
        const bool late = r.interval_us > TRACE_LATE_US;
        const bool own = r.own_us() > TRACE_OWN_OVER_US;
        ++h.turn_frames[tb];
        ++h.speed_frames[sb];
        h.turn_late[tb] += late ? 1u : 0u;
        h.speed_late[sb] += late ? 1u : 0u;
        h.turn_own[tb] += own ? 1u : 0u;
        h.speed_own[sb] += own ? 1u : 0u;
    }
    return h;
}

std::string trace_return_pose(const TraceRecord& r) {
    long heading = std::lround(static_cast<double>(r.heading_deg));
    heading = ((heading % 360) + 360) % 360;
    char buf[160];
    std::snprintf(buf, sizeof buf, "--at %d %d --heading %ld --above %.1f (flat: --pitch %ld)", r.cell_x, r.cell_y, heading,
                  std::max(static_cast<double>(r.above), 0.0), std::lround(static_cast<double>(r.pitch_deg)));
    return buf;
}

namespace {

const char* mode_word(TraceMode m) { return m == TraceMode::foot ? "on foot" : m == TraceMode::fly ? "flying" : "flat"; }

// The names of frame_cost.hpp's Span ids (kept here so that the trace has
// no dependence on it): "mist window" is one token, "mist-window".
const char* span_word(std::uint16_t id) {
    static constexpr std::array<const char*, 10> NAMES = {"near", "cover", "rocks", "collision", "precip", "mist-window", "moods", "water", "trace", "other"};
    return id < NAMES.size() ? NAMES[id] : "?";
}

std::string incident_line(std::span<const TraceRecord> recs, const TraceIncident& inc, TraceMetric metric, int rank, int version) {
    const TraceRecord& r = recs[inc.worst];
    const HeadMotion m = head_motion(recs, inc.worst);
    char buf[512];
    std::snprintf(buf, sizeof buf, "%s %d at %.2f s: %s %s ms (interval %s, own %s, gpu %s, main %s, render cpu %s)%s; %d frame%s over %s in %.2f s; cell %d %d, %s, turn %.0f deg/s, speed %.1f m/s%s; return %s",
                  metric == TraceMetric::interval ? "worst interval" : "worst own", rank, r.t_s(), metric == TraceMetric::interval ? "interval" : "own",
                  ms(inc.worst_us).c_str(), ms(r.interval_us).c_str(), ms(r.own_us()).c_str(), ms(r.gpu_us).c_str(), ms(r.main_us).c_str(),
                  ms(r.render_cpu_us).c_str(), (r.flags & TRACE_EXCUSED) != 0 ? ", excused" : "", inc.count, inc.count == 1 ? "" : "s",
                  metric == TraceMetric::interval ? "16.7" : "11.1", inc.t_end_s - inc.t_start_s, r.cell_x, r.cell_y, mode_word(r.mode),
                  m.turn_deg_s, m.speed_m_s, r.tour >= 0 ? (", tour place " + std::to_string(r.tour + 1)).c_str() : "", trace_return_pose(r).c_str());
    std::string out = buf;
    if (r.calls > 0 || r.primitives > 0 || r.objects > 0 || r.state > 0) {
        // V3D-14 r17 (10.5): what the frame drew, and the state in force.
        out += "; calls " + std::to_string(r.calls) + ", primitives " + fmt("%.2f", static_cast<double>(r.primitives) / 1.0e6) + " M, objects " +
               std::to_string(r.objects) + ", motes " + std::to_string(r.fireflies) + "/" + std::to_string(r.sparkles) + ", precip " +
               std::to_string(r.precip) + ", state " + std::to_string(r.state);
    }
    if (version >= 3) {
        // V3D-16 5.4: what the frame compiled, made and built, and its two largest spans.
        out += "; pipelines " + std::to_string(r.pipelines) + ", nodes " + std::to_string(r.nodes) + ", main cells " + std::to_string(r.main_cells) +
               ", spans " + span_word(r.span1) + " " + std::to_string(r.span1_us) + ", " + span_word(r.span2) + " " + std::to_string(r.span2_us);
    }
    return out;
}

std::string band_label(const std::array<double, 5>& edges, std::size_t k) {
    char buf[32];
    if (k + 1 < edges.size()) {
        std::snprintf(buf, sizeof buf, "%g-%g", edges[k], edges[k + 1]);
    } else {
        std::snprintf(buf, sizeof buf, "%g+", edges[k]);
    }
    return buf;
}

std::string band_line(const char* what, const std::array<double, 5>& edges, const std::array<std::uint64_t, 5>& frames,
                      const std::array<std::uint64_t, 5>& late, const std::array<std::uint64_t, 5>& own) {
    std::string s = std::string(TRACE_PREFIX) + what + ":";
    for (std::size_t k = 0; k < edges.size(); ++k) {
        const double pct = frames[k] > 0 ? 100.0 * static_cast<double>(late[k]) / static_cast<double>(frames[k]) : 0.0;
        s += (k > 0 ? "," : "") + std::string(" ") + band_label(edges, k) + " late " + std::to_string(late[k]) + "/" + std::to_string(frames[k]) +
             " (" + fmt("%.1f", pct) + "%), own over 11.1 " + std::to_string(own[k]);
    }
    return s + "\n";
}

}  // namespace

std::string trace_relief_label(double k) {
    return relief_option_label(Relief{static_cast<float>(k)});
}

std::string trace_summary_text(const TraceFile& file) {
    const std::span<const TraceRecord> recs(file.records);
    std::uint64_t counted = 0;
    std::uint64_t late = 0;
    std::uint64_t own = 0;
    for (const TraceRecord& r : recs) {
        if (r.counted()) {
            ++counted;
            late += r.interval_us > TRACE_LATE_US ? 1u : 0u;
            own += r.own_us() > TRACE_OWN_OVER_US ? 1u : 0u;
        }
    }
    const double seconds = recs.empty() ? 0.0 : recs.back().t_s();
    std::string s = std::string(TRACE_PREFIX) + "records " + std::to_string(recs.size()) + ", counted " + std::to_string(counted) + ", " +
                    fmt("%.1f", seconds) + " s; interval over 16.7 " + std::to_string(late) + ", own over 11.1 " + std::to_string(own) + "; map " +
                    std::to_string(file.header.map) + ", relief " + trace_relief_label(file.header.relief) + ", quality " + file.header.quality + ", view " +
                    file.header.view + (file.trailing_bytes > 0 ? "; a cut record at the end" : "") + "\n";
    int rank = 0;
    for (const TraceIncident& inc : trace_incidents(recs, TraceMetric::interval)) {
        s += std::string(TRACE_PREFIX) + incident_line(recs, inc, TraceMetric::interval, ++rank, file.header.version) + "\n";
    }
    rank = 0;
    for (const TraceIncident& inc : trace_incidents(recs, TraceMetric::own)) {
        s += std::string(TRACE_PREFIX) + incident_line(recs, inc, TraceMetric::own, ++rank, file.header.version) + "\n";
    }
    const TraceHistogram h = trace_histogram(recs);
    s += band_line("by turn rate (deg/s)", TURN_BANDS, h.turn_frames, h.turn_late, h.turn_own);
    s += band_line("by speed (m/s)", SPEED_BANDS, h.speed_frames, h.speed_late, h.speed_own);
    // r19: state 0 in full, then the states a worst line names, each as its
    // changes since the one listed before it.
    if (!file.states.empty()) {
        std::vector<std::size_t> named;
        for (const TraceMetric metric : {TraceMetric::interval, TraceMetric::own}) {
            for (const TraceIncident& inc : trace_incidents(recs, metric)) {
                const std::size_t k = recs[inc.worst].state;
                if (k > 0 && k < file.states.size()) {
                    named.push_back(k);
                }
            }
        }
        std::sort(named.begin(), named.end());
        named.erase(std::unique(named.begin(), named.end()), named.end());
        s += std::string(TRACE_PREFIX) + "state 0: " + trace_state_text(file.states[0]) + "\n";
        std::size_t prev = 0;
        for (const std::size_t k : named) {
            s += std::string(TRACE_PREFIX) + "state " + std::to_string(k) + " (since state " + std::to_string(prev) + "): " +
                 trace_state_changes(file.states[prev], file.states[k]) + "\n";
            prev = k;
        }
    }
    return s;
}

std::string trace_stops_text(const TraceFile& file) {
    const std::span<const TraceRecord> recs(file.records);
    int places = 0;
    for (const TraceRecord& r : recs) {
        places = std::max(places, static_cast<int>(r.tour) + 1);
    }
    std::string s;
    for (int p = 0; p < places; ++p) {
        std::size_t first = recs.size();
        std::size_t dwell = recs.size();
        std::uint64_t frames = 0;
        for (std::size_t i = 0; i < recs.size(); ++i) {
            if (recs[i].tour != p) {
                continue;
            }
            ++frames;
            first = std::min(first, i);
            if ((recs[i].flags & TRACE_DWELL) != 0 && dwell == recs.size()) {
                dwell = i;
            }
        }
        if (frames == 0) {
            continue;
        }
        const double t_first = recs[first].t_s();
        const double t_arrive = dwell < recs.size() ? recs[dwell].t_s() : t_first;
        std::vector<std::uint64_t> gpu, own, interval;
        std::uint64_t gpu_sum = 0, prims_sum = 0;
        std::uint64_t over_16_7 = 0, over_22_2 = 0, jump_interval_max = 0, pipes = 0, nodes = 0, cells = 0;
        for (std::size_t i = first; i < recs.size(); ++i) {
            const TraceRecord& r = recs[i];
            if (r.tour != p) {
                continue;
            }
            const double t = r.t_s();
            if (t > t_arrive + STOP_STILL_FROM_S && t <= t_arrive + STOP_STILL_TO_S) {
                gpu.push_back(r.gpu_us);
                own.push_back(r.own_us());
                gpu_sum += r.gpu_us;
                prims_sum += r.primitives;
            }
            if (t <= t_first + STOP_JUMP_S) {
                interval.push_back(r.interval_us);
                jump_interval_max = std::max<std::uint64_t>(jump_interval_max, r.interval_us);
                over_16_7 += r.interval_us > TRACE_LATE_US ? 1u : 0u;
                over_22_2 += r.interval_us > 22200 ? 1u : 0u;
                pipes += r.pipelines;
                nodes += r.nodes;
                cells += r.main_cells;
            }
        }
        const std::size_t n = gpu.size();
        s += std::string(TRACE_PREFIX) + "stop " + std::to_string(p + 1) + ": frames " + std::to_string(frames) + "; still " +
             fmt("%.1f", t_arrive + STOP_STILL_FROM_S - t_first) + " to " + fmt("%.1f", t_arrive + STOP_STILL_TO_S - t_first) +
             " s after the jump: gpu mean " + fmt("%.2f", n > 0 ? static_cast<double>(gpu_sum) / static_cast<double>(n) / 1000.0 : 0.0) +
             ", p95 " + ms(percentile(gpu, 95)) + " ms, own p95 " + ms(percentile(own, 95)) + " ms, primitives mean " +
             fmt("%.2f", n > 0 ? static_cast<double>(prims_sum) / static_cast<double>(n) / 1.0e6 : 0.0) + " M (" + std::to_string(n) +
             " frames); jump window 3 s: interval p95 " + ms(percentile(interval, 95)) + ", max " + ms(jump_interval_max) + " ms, over 16.7 " +
             std::to_string(over_16_7) + ", over 22.2 " + std::to_string(over_22_2) + "; pipelines " + std::to_string(pipes) + ", nodes " +
             std::to_string(nodes) + ", main cells " + std::to_string(cells) + "; cell " + std::to_string(recs[first].cell_x) + " " +
             std::to_string(recs[first].cell_y) + "\n";
        if (n < STOP_SHORT_FRAMES) {
            s += std::string(TRACE_PREFIX) + "stop " + std::to_string(p + 1) + ": short: " + std::to_string(n) + " still frames (under " +
                 std::to_string(STOP_SHORT_FRAMES) + "); its figures are no measure\n";
        }
    }
    return s;
}

// --- The replay's plain parts ------------------------------------------------------------

TraceRecord trace_pose_at(std::span<const TraceRecord> recs, double t_s, std::size_t& hint) {
    if (recs.empty()) {
        return {};
    }
    if (hint >= recs.size() || recs[hint].t_s() > t_s) {
        hint = 0;
    }
    while (hint + 1 < recs.size() && recs[hint + 1].t_s() <= t_s) {
        ++hint;
    }
    const TraceRecord& a = recs[hint];
    if (hint + 1 >= recs.size() || t_s <= a.t_s()) {
        return a;
    }
    const TraceRecord& b = recs[hint + 1];
    const double span = b.t_s() - a.t_s();
    const double f = span > 0.0 ? std::clamp((t_s - a.t_s()) / span, 0.0, 1.0) : 0.0;
    auto lerp = [f](float u, float v) { return static_cast<float>(static_cast<double>(u) + f * (static_cast<double>(v) - static_cast<double>(u))); };
    TraceRecord r = a;
    r.x = lerp(a.x, b.x);
    r.y = lerp(a.y, b.y);
    r.z = lerp(a.z, b.z);
    r.pitch_deg = lerp(a.pitch_deg, b.pitch_deg);
    r.roll_deg = lerp(a.roll_deg, b.roll_deg);
    r.above = lerp(a.above, b.above);
    double h = static_cast<double>(a.heading_deg) + f * angle_diff_deg(static_cast<double>(b.heading_deg), static_cast<double>(a.heading_deg));
    h = std::fmod(h, 360.0);
    if (h < 0.0) {
        h += 360.0;
    }
    r.heading_deg = static_cast<float>(h);
    return r;
}

namespace {

bool read_int(std::string_view s, std::size_t& i, int& out) {
    const std::size_t start = i;
    int v = 0;
    while (i < s.size() && s[i] >= '0' && s[i] <= '9' && i - start < 9) {
        v = v * 10 + (s[i] - '0');
        ++i;
    }
    out = v;
    return i > start;
}

// "...l<d>" anywhere after position `from`: the LOD, or -1.
int lod_in(std::string_view s, std::size_t from) {
    const std::size_t at = s.find('l', from);
    if (at == std::string_view::npos) {
        return -1;
    }
    std::size_t i = at + 1;
    int lod = -1;
    return read_int(s, i, lod) ? lod : -1;
}

}  // namespace

CensusKind census_kind(CensusRoot root, std::string_view name) noexcept {
    switch (root) {
        case CensusRoot::boulders:
            return CensusKind::rocks;
        case CensusRoot::water:
            return name.rfind("Stones_", 0) == 0 || name.rfind("Springs_", 0) == 0 ? CensusKind::water_stones : CensusKind::water_tiles;
        case CensusRoot::cover: {
            // c<q>k<kind>l<lod>
            std::size_t i = 1;
            int q = 0;
            int kind = -1;
            if (name.empty() || name[0] != 'c' || !read_int(name, i, q) || i >= name.size() || name[i] != 'k') {
                return CensusKind::other;
            }
            ++i;
            if (!read_int(name, i, kind)) {
                return CensusKind::other;
            }
            const int lod = lod_in(name, i);
            if (kind == 10) {
                return lod == 0 ? CensusKind::reeds_l0 : CensusKind::reeds_l1;
            }
            if (kind == 7 || kind == 11) {
                return CensusKind::tall_grass;
            }
            return lod == 0 ? CensusKind::cover_l0 : CensusKind::cover_l1;
        }
        case CensusRoot::near: {
            // n<q>s<slot>v<variant>l<lod>t<k>, n<q>s<set>l<lod>, n<q>i<class>,
            // n<q>h<class>, n<q>k<kind>l<lod>.
            std::size_t i = 1;
            int q = 0;
            if (name.empty() || name[0] != 'n' || !read_int(name, i, q) || i >= name.size()) {
                return CensusKind::other;
            }
            const char tag = name[i++];
            if (tag == 'i') {
                return CensusKind::impostor;
            }
            if (tag == 'h') {
                return CensusKind::shadow;
            }
            if (tag != 's') {
                return CensusKind::other;
            }
            int slot = -1;
            if (!read_int(name, i, slot)) {
                return CensusKind::other;
            }
            const int lod = lod_in(name, i);
            int kind = 0;
            if (slot >= 0 && slot < SPECIES_SLOTS) {
                kind = SPECIES[static_cast<std::size_t>(slot)].kind;
            } else {
                return CensusKind::other;  // a placeholder set
            }
            if (kind == ROCK_KIND) {
                return CensusKind::rocks;
            }
            if (kind == DEAD_KIND || kind == STUMP_KIND || kind == 4) {
                return CensusKind::dead;
            }
            if (kind == 2) {
                return lod == 0 ? CensusKind::shrub_l0 : CensusKind::shrub_l1;
            }
            return lod == 0 ? CensusKind::tree_l0 : CensusKind::tree_l1;
        }
    }
    return CensusKind::other;
}

std::uint64_t ReplayCensus::total() const noexcept {
    std::uint64_t t = 0;
    for (int k = 0; k < CENSUS_KINDS; ++k) {
        if (k != static_cast<int>(CensusKind::shadow)) {
            t += instances[static_cast<std::size_t>(k)];
        }
    }
    return t;
}

std::vector<TraceIncident> replay_incidents(std::span<const TraceRecord> recs, double t0, double t1) {
    std::vector<TraceIncident> all = trace_incidents(recs, TraceMetric::interval);
    for (const TraceIncident& inc : trace_incidents(recs, TraceMetric::own)) {
        all.push_back(inc);
    }
    std::vector<TraceIncident> in;
    for (const TraceIncident& inc : all) {
        if (inc.t_end_s >= t0 && inc.t_start_s <= t1) {
            in.push_back(inc);
        }
    }
    std::sort(in.begin(), in.end(), [](const TraceIncident& a, const TraceIncident& b) { return a.t_start_s < b.t_start_s; });
    std::vector<TraceIncident> out;
    for (const TraceIncident& inc : in) {
        if (!out.empty() && inc.t_start_s <= out.back().t_end_s + TRACE_MERGE_GAP_S) {
            TraceIncident& o = out.back();
            o.t_end_s = std::max(o.t_end_s, inc.t_end_s);
            if (recs[inc.worst].interval_us > recs[o.worst].interval_us) {
                o.worst = inc.worst;
            }
            o.count = std::max(o.count, inc.count);
            continue;
        }
        out.push_back(inc);
    }
    return out;
}

namespace {

std::string census_text(const ReplayCensus& c, const ReplayCensus* median) {
    std::string s;
    for (int k = 0; k < CENSUS_KINDS; ++k) {
        const auto K = static_cast<std::size_t>(k);
        if (c.instances[K] == 0 && (median == nullptr || median->instances[K] == 0)) {
            continue;
        }
        s += (s.empty() ? "" : ", ") + std::string(CENSUS_NAMES[K]) + " " + std::to_string(c.instances[K]) + " (" + std::to_string(c.nodes[K]) +
             " nodes" + (median != nullptr ? ", median " + std::to_string(median->instances[K]) : "") + ")";
    }
    s += (s.empty() ? "" : "; ") + std::string("total ") + std::to_string(c.total()) + (median != nullptr ? " (median " + std::to_string(median->total()) + ")" : "");
    return s;
}

ReplayCensus census_median(const std::vector<ReplayCensus>& cs) {
    ReplayCensus m;
    for (int k = 0; k < CENSUS_KINDS; ++k) {
        const auto K = static_cast<std::size_t>(k);
        std::vector<std::uint64_t> v;
        std::vector<std::uint32_t> nodes;
        for (const ReplayCensus& c : cs) {
            v.push_back(c.instances[K]);
            nodes.push_back(c.nodes[K]);
        }
        m.instances[K] = percentile(v, 50);
        m.nodes[K] = percentile(nodes, 50);
    }
    return m;
}

}  // namespace

std::string replay_report_text(const TraceFile& file, const ReplayRun& run) {
    const std::span<const TraceRecord> recs(file.records);
    std::vector<std::uint32_t> interval, gpu, main, calls, prims;
    std::uint64_t added = 0, freed = 0, pipelines = 0, late = 0;
    for (const ReplaySample& s : run.samples) {
        interval.push_back(s.interval_us);
        gpu.push_back(s.gpu_us);
        main.push_back(s.main_us);
        calls.push_back(s.calls);
        prims.push_back(s.primitives);
        added += s.nodes_added;
        freed += s.nodes_freed;
        pipelines += s.pipelines;
        late += s.interval_us > TRACE_LATE_US ? 1u : 0u;
    }
    const auto mx = [](const std::vector<std::uint32_t>& v) { return v.empty() ? 0u : *std::max_element(v.begin(), v.end()); };
    std::string s = std::string(REPLAY_PREFIX) + run.trace + ": window " + fmt("%.2f", run.t0) + " to " + fmt("%.2f", run.t1) + " s, speed " +
                    (run.speed > 0.0 ? fmt("%g", run.speed) : std::string("frames")) + "; records " + std::to_string(run.records_in_window) + ", frames " +
                    std::to_string(run.samples.size());
    if (run.speed == 0.0) {
        s += "; poses visited " + std::to_string(run.records_visited) + " of " + std::to_string(run.records_in_window);
    }
    s += "; max pose error " + fmt("%.3f", run.max_position_error_m) + " m, heading " + fmt("%.2f", run.max_heading_error_deg) + " deg, pitch " +
         fmt("%.2f", run.max_pitch_error_deg) + " deg";
    s += "; interval median " + ms(percentile(interval, 50)) + ", p95 " + ms(percentile(interval, 95)) + ", max " + ms(mx(interval)) + " ms, over 16.7 " +
         std::to_string(late);
    s += "; gpu median " + ms(percentile(gpu, 50)) + ", p95 " + ms(percentile(gpu, 95)) + ", max " + ms(mx(gpu)) + " ms";
    s += "; main median " + ms(percentile(main, 50)) + ", p95 " + ms(percentile(main, 95)) + ", max " + ms(mx(main)) + " ms";
    s += "; draw calls median " + std::to_string(percentile(calls, 50)) + ", max " + std::to_string(mx(calls));
    s += "; primitives median " + std::to_string(percentile(prims, 50)) + ", max " + std::to_string(mx(prims));
    s += "; nodes made " + std::to_string(added) + ", freed " + std::to_string(freed) + "; pipelines compiled " + std::to_string(pipelines) + "\n";
    const ReplayCensus median = census_median(run.censuses);
    if (!run.censuses.empty()) {
        s += std::string(REPLAY_PREFIX) + "census median of " + std::to_string(run.censuses.size()) + " samples: " + census_text(median, nullptr) + "\n";
    }
    for (const TraceIncident& inc : replay_incidents(recs, run.t0, run.t1)) {
        const TraceRecord& r = recs[inc.worst];
        const HeadMotion m = head_motion(recs, inc.worst);
        const double t = r.t_s();
        std::uint32_t r_int = 0, r_gpu = 0, r_main = 0, r_calls = 0, r_prims = 0;
        std::uint64_t p_added = 0, p_freed = 0, p_near = 0, p_cover = 0, p_pipes = 0;
        int census = -1;
        double census_dt = 1.0e9;
        for (const ReplaySample& x : run.samples) {
            if (x.trace_t >= inc.t_start_s - 0.25 && x.trace_t <= inc.t_end_s + 0.25) {
                r_int = std::max(r_int, x.interval_us);
                r_gpu = std::max(r_gpu, x.gpu_us);
                r_main = std::max(r_main, x.main_us);
                r_calls = std::max(r_calls, x.calls);
                r_prims = std::max(r_prims, x.primitives);
            }
            if (x.trace_t >= t - 1.0 && x.trace_t <= t) {
                p_added += x.nodes_added;
                p_freed += x.nodes_freed;
                p_near += x.near_us;
                p_cover += x.cover_us;
                p_pipes += x.pipelines;
            }
            if (x.census >= 0 && std::abs(x.trace_t - t) < census_dt) {
                census_dt = std::abs(x.trace_t - t);
                census = x.census;
            }
        }
        char buf[640];
        std::snprintf(buf, sizeof buf,
                      "incident at %.2f s (trace: interval %s ms, own %s ms, gpu %s ms, %d frames over in %.2f s; cell %d %d, turn %.0f deg/s, speed %.1f m/s): "
                      "replay around it interval max %s, gpu max %s, main max %s ms, draw calls max %u, primitives max %u; in the second before: nodes made %llu, freed %llu, near attach %s ms, cover attach %s ms, pipelines %llu",
                      t, ms(r.interval_us).c_str(), ms(r.own_us()).c_str(), ms(r.gpu_us).c_str(), inc.count, inc.t_end_s - inc.t_start_s, r.cell_x, r.cell_y,
                      m.turn_deg_s, m.speed_m_s, ms(r_int).c_str(), ms(r_gpu).c_str(), ms(r_main).c_str(), r_calls, r_prims,
                      static_cast<unsigned long long>(p_added), static_cast<unsigned long long>(p_freed), ms(p_near).c_str(), ms(p_cover).c_str(),
                      static_cast<unsigned long long>(p_pipes));
        s += std::string(REPLAY_PREFIX) + buf;
        if (census >= 0) {
            s += fmt("; census %.2f s away: ", census_dt) + census_text(run.censuses[static_cast<std::size_t>(census)], &median);
        }
        s += "\n";
    }
    return s;
}

std::string replay_log_text(const TraceFile& file, const ReplayRun& run) {
    const std::span<const TraceRecord> recs(file.records);
    std::string s = "# frame trace_t heading pitch turn_deg_s speed_m_s interval_ms main_ms render_ms gpu_ms calls primitives objects added freed near_ms cover_ms pipelines census_total";
    for (const char* n : CENSUS_NAMES) {
        std::string k = n;
        std::replace(k.begin(), k.end(), ' ', '_');
        s += " " + k;
    }
    s += "\n";
    std::size_t hint = 0;
    std::size_t idx_hint = 0;
    for (std::size_t i = 0; i < run.samples.size(); ++i) {
        const ReplaySample& x = run.samples[i];
        const TraceRecord p = trace_pose_at(recs, x.trace_t, hint);
        while (idx_hint + 1 < recs.size() && recs[idx_hint + 1].t_s() <= x.trace_t) {
            ++idx_hint;
        }
        const HeadMotion m = head_motion(recs, idx_hint);
        char buf[400];
        std::snprintf(buf, sizeof buf, "%zu %.4f %.1f %.1f %.0f %.2f %s %s %s %s %u %u %u %u %u %s %s %u", i, x.trace_t, static_cast<double>(p.heading_deg),
                      static_cast<double>(p.pitch_deg), m.turn_deg_s, m.speed_m_s, fmt("%.2f", x.interval_us / 1000.0).c_str(),
                      fmt("%.2f", x.main_us / 1000.0).c_str(), fmt("%.2f", x.render_cpu_us / 1000.0).c_str(), fmt("%.2f", x.gpu_us / 1000.0).c_str(),
                      x.calls, x.primitives, x.objects, x.nodes_added, x.nodes_freed, fmt("%.2f", x.near_us / 1000.0).c_str(),
                      fmt("%.2f", x.cover_us / 1000.0).c_str(), x.pipelines);
        s += buf;
        if (x.census >= 0) {
            const ReplayCensus& c = run.censuses[static_cast<std::size_t>(x.census)];
            s += " " + std::to_string(c.total());
            for (const std::uint64_t v : c.instances) {
                s += " " + std::to_string(v);
            }
        } else {
            s += " -";
            for (int k = 0; k < CENSUS_KINDS; ++k) {
                s += " -";
            }
        }
        s += "\n";
    }
    return s;
}

// --- V3D-14 r17 (10.5): state and sample lines ------------------------------------------------

namespace {

std::string per_mille_2(int pm) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%d.%02d", pm / 1000, (pm % 1000) / 10);
    return buf;
}

}  // namespace

std::vector<std::pair<std::string, std::string>> trace_state_items(const TraceState& s) {
    std::vector<std::pair<std::string, std::string>> v;
    v.emplace_back("quality", "quality " + s.quality);
    v.emplace_back("lod scale", "lod scale " + per_mille_2(s.lod_scale_pm));
    v.emplace_back("impostor scale", "impostor scale " + per_mille_2(s.impostor_scale_pm));
    v.emplace_back("cover radius", "cover radius " + std::to_string(s.cover_radius_m) + " m");
    v.emplace_back("near radius", "near radius " + std::to_string(s.near_radius_m) + " m");
    v.emplace_back("far end", "far end " + std::to_string(s.far_end_m) + " m");
    v.emplace_back("shadows", "shadows " + std::to_string(s.shadow_distance_m) + " m");
    v.emplace_back("splits", std::to_string(s.shadow_splits) + " splits");
    v.emplace_back("first", "first " + std::to_string(s.shadow_split1_pm) + " per mille");
    v.emplace_back("atlas", "atlas " + std::to_string(s.shadow_atlas));
    v.emplace_back("plant shadows", s.veg_shadows ? "plant shadows" : "no plant shadows");
    v.emplace_back("ssao", s.ssao ? "ssao" : "no ssao");
    v.emplace_back("render scale", "render scale " + per_mille_2(s.render_scale_pm) + " set");
    v.emplace_back("viewport scale", "viewport scale " + fmt("%.2f", s.viewport_scale) + " " + s.scaling_mode);
    v.emplace_back("msaa", "msaa " + (s.msaa > 0 ? std::to_string(s.msaa) + "x" : std::string("off")));
    v.emplace_back("screen aa", "screen aa " + s.screen_aa);
    v.emplace_back("taa", std::string("taa ") + (s.taa ? "on" : "off"));
    v.emplace_back("eye", "eye " + std::to_string(s.eye_w) + " x " + std::to_string(s.eye_h) + " (" + s.view + ")");
    v.emplace_back("time", "time " + s.time);
    v.emplace_back("weather", "weather " + s.weather);
    v.emplace_back("wind", "wind " + per_mille_2(s.wind_pm));
    v.emplace_back("motes", "motes " + std::to_string(s.fireflies) + "/" + std::to_string(s.sparkles));
    v.emplace_back("precip", "precip " + std::to_string(s.precip));
    return v;
}

std::string trace_state_text(const TraceState& s) {
    // "quality vr (the quality's items), eye ..., time ..., ..."
    const auto items = trace_state_items(s);
    std::string out = items[0].second + " (";
    for (std::size_t i = 1; i < items.size(); ++i) {
        if (items[i].first == "eye") {
            out += ")";
        }
        out += (i == 1 ? "" : ", ") + items[i].second;
    }
    return out;
}

std::string trace_state_changes(const TraceState& before, const TraceState& now) {
    const auto a = trace_state_items(before);
    const auto b = trace_state_items(now);
    std::string out;
    for (std::size_t i = 0; i < b.size() && i < a.size(); ++i) {
        if (a[i].second != b[i].second) {
            out += (out.empty() ? "" : ", ") + b[i].second;
        }
    }
    return out.empty() ? "no change" : out;
}

void TraceSampleSum::add(const TraceRecord& r) noexcept {
    ++frames;
    gpu_us += r.gpu_us;
    gpu_max_us = std::max<std::uint64_t>(gpu_max_us, r.gpu_us);
    calls += r.calls;
    primitives += r.primitives;
    objects += r.objects;
}

std::string trace_sample_text(const TraceSampleSum& s) {
    const double n = s.frames > 0 ? static_cast<double>(s.frames) : 1.0;
    return "gpu mean " + fmt("%.2f", static_cast<double>(s.gpu_us) / n / 1000.0) + " ms, max " + fmt("%.2f", static_cast<double>(s.gpu_max_us) / 1000.0) +
           " ms; calls " + std::to_string(static_cast<std::uint64_t>(std::llround(static_cast<double>(s.calls) / n))) + ", primitives " +
           fmt("%.2f", static_cast<double>(s.primitives) / n / 1.0e6) + " M, objects " +
           std::to_string(static_cast<std::uint64_t>(std::llround(static_cast<double>(s.objects) / n))) + " (means of " + std::to_string(s.frames) +
           " frames)";
}

}  // namespace unmapped::terrain
