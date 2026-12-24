#pragma once

// The frame trace (V3D-12, after headset feedback 8: "a path record of my
// flying and walking around"): the plain-C++ core, no Godot types.
//
//   - the file: a text header, then one fixed 80-byte little-endian record
//     per drawn frame (pose, mode, tour step, the frame's timings as the
//     UNMAPPED-VR v1 line measures them);
//   - TraceWriter: records buffered in preallocated chunks on the main
//     thread, written by a worker thread (no file write and no allocation in
//     the frame path), finished at exit, flushed by the watchdog;
//   - the analysis: incidents (the worst frames by interval and by own time,
//     merged when close in time), the head's turn rate and speed, the late
//     frames by turn-rate and speed band, and the summary lines;
//   - the replay's plain parts: the pose at a time, the census kinds of the
//     scene's nodes, and the replay report.

#include <array>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace unmapped::terrain {

// V3D-14 r17 (10.5): version 2 adds the frame's draw calls, primitives and
// objects, the state line in force, the motes and the precipitation drops
// after v1's 80 bytes; version 1 files still read (those fields 0).
// V3D-16 5.4: version 3 adds, 16-bit each after v2's 100 bytes, the frame's
// pipelines compiled, nodes made, collision cells built on the main thread,
// near and cover cells attached, and the two largest main-thread spans'
// ids and microseconds (116 bytes; the spec's 112 cannot hold eight 16-bit
// fields). Versions 1 and 2 still read (the new fields 0).
inline constexpr int TRACE_VERSION = 3;
inline constexpr std::size_t TRACE_RECORD_BYTES = 116;
inline constexpr std::size_t TRACE_RECORD_BYTES_V2 = 100;
inline constexpr std::size_t TRACE_RECORD_BYTES_V1 = 80;
[[nodiscard]] constexpr std::size_t trace_record_bytes(int version) noexcept {
    return version <= 1 ? TRACE_RECORD_BYTES_V1 : version == 2 ? TRACE_RECORD_BYTES_V2 : TRACE_RECORD_BYTES;
}
inline constexpr const char* TRACE_MAGIC = "UNMAPPED-TRACE";
inline constexpr const char* TRACE_PREFIX = "UNMAPPED-VR-TRACE: ";
inline constexpr const char* REPLAY_PREFIX = "UNMAPPED-REPLAY: ";

enum class TraceMode : std::uint8_t { foot = 0, fly = 1, flat = 2 };
inline constexpr std::uint8_t TRACE_SETTLED = 1u;   // counted by the summary line: settled ...
inline constexpr std::uint8_t TRACE_FOCUSED = 2u;   // ... and focussed
inline constexpr std::uint8_t TRACE_EXCUSED = 4u;   // excused_frame
inline constexpr std::uint8_t TRACE_DRAWN = 8u;     // timings from frame_post_draw (else headless: process times only)
// V3D-16 5.5 (--tour-run): past the settle at the place (the dwell), and in its still phase.
inline constexpr std::uint8_t TRACE_DWELL = 16u;
inline constexpr std::uint8_t TRACE_STILL = 32u;

// One frame. The head is the drawn view (the XR head, or the flat camera):
// world metres, heading 0 north (-Z) 90 east (+X), pitch up positive, roll;
// `above` the head over the drawn ground; the play-space origin and its yaw
// (VR; the camera itself when flat).
struct TraceRecord {
    std::uint32_t frame = 0;
    std::uint64_t t_us = 0;  // since the first record
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float heading_deg = 0.0f, pitch_deg = 0.0f, roll_deg = 0.0f;
    float above = 0.0f;
    std::int16_t cell_x = 0, cell_y = 0;
    std::uint32_t interval_us = 0, main_us = 0, render_cpu_us = 0, gpu_us = 0;
    float origin_x = 0.0f, origin_y = 0.0f, origin_z = 0.0f, origin_yaw_deg = 0.0f;
    std::uint8_t flags = 0;
    TraceMode mode = TraceMode::flat;
    std::int16_t tour = -1;  // the tour place shown last, -1 none
    // v2 (V3D-14 r17): Godot's RENDERING_INFO_TOTAL_*_IN_FRAME of the frame.
    std::uint32_t calls = 0, primitives = 0, objects = 0;
    std::uint16_t state = 0;  // the state line in force (10.5 r17)
    std::uint16_t fireflies = 0, sparkles = 0, precip = 0;
    // v3 (V3D-16 5.4): pipelines compiled, nodes made, collision cells built
    // on the main thread and cells attached in the frame; the two largest
    // main-thread spans (Span ids of frame_cost.hpp) and their microseconds.
    std::uint16_t pipelines = 0, nodes = 0, main_cells = 0, cells_attached = 0;
    std::uint16_t span1 = 0, span2 = 0, span1_us = 0, span2_us = 0;

    [[nodiscard]] bool counted() const noexcept { return (flags & (TRACE_SETTLED | TRACE_FOCUSED)) == (TRACE_SETTLED | TRACE_FOCUSED); }
    [[nodiscard]] std::uint64_t own_us() const noexcept { return main_us + render_cpu_us > gpu_us ? main_us + render_cpu_us : gpu_us; }
    [[nodiscard]] double t_s() const noexcept { return static_cast<double>(t_us) * 1.0e-6; }
};

void encode_trace_record(const TraceRecord& r, unsigned char* out);  // TRACE_RECORD_BYTES
[[nodiscard]] TraceRecord decode_trace_record(const unsigned char* in, int version = TRACE_VERSION);

struct TraceHeader {
    int version = TRACE_VERSION;
    std::string world;
    int map = 0;
    // Relief k: the drawn scale of the relief reading (terrain_data.hpp), 0.4
    // at --relief 1 since P1-07, so traces recorded at --relief 0.4 before it
    // replay on the same heights at the new default.
    double relief = 1.0;
    std::string quality;
    std::string view;  // "vr", "vr proxy" or "flat" (", stereo proxy")
    int refresh = 0;
    std::string options;  // the viewer's arguments, space separated
};
// The header's relief k as the user's --relief value ("1" at k 0.4, the
// true surface; "0.4" for a trace recorded at k 0.16), as every line
// printed for people shows it (V3D-13 r17).
[[nodiscard]] std::string trace_relief_label(double k);
// "UNMAPPED-TRACE 1\n", one "<key> <value>" line per field, "record 80\n",
// "end\n"; newlines in values become spaces.
[[nodiscard]] std::string trace_header_text(const TraceHeader& h);

struct TraceState {
    std::string quality;          // "vr"
    int lod_scale_pm = 1000, impostor_scale_pm = 1000;
    int cover_radius_m = 0, near_radius_m = 0, far_end_m = 0;
    int shadow_distance_m = 0, shadow_splits = 0, shadow_split1_pm = 0, shadow_atlas = 0;
    bool veg_shadows = true, ssao = true;
    int render_scale_pm = 1000;   // the quality's
    double viewport_scale = 1.0;  // as the viewport holds it
    std::string scaling_mode;     // "bilinear", "fsr" ...
    int msaa = 0;                 // samples, 0 off
    std::string screen_aa;        // "off", "fxaa", "smaa"
    bool taa = false;
    int eye_w = 0, eye_h = 0;     // the XR interface's render target (the window when flat)
    std::string view;             // "vr", "vr proxy", "flat"
    std::string time;             // "13:32"
    std::string weather;          // "clear"
    int wind_pm = 0;
    int fireflies = 0, sparkles = 0, precip = 0;
};
// "quality vr (lod scale 0.50, ...), eye 2368 x 2536 (vr proxy), time 13:32, weather clear, wind 0.25, motes 0/0, precip 0"
[[nodiscard]] std::string trace_state_text(const TraceState& s);
// r19 (10.5): the state as items, in the order of trace_state_text: key and
// text ("time" -> "time 18:00"); and the items of `now` that differ from
// `before`, joined by ", " ("time 18:00, precip 5688"), or "no change".
[[nodiscard]] std::vector<std::pair<std::string, std::string>> trace_state_items(const TraceState& s);
[[nodiscard]] std::string trace_state_changes(const TraceState& before, const TraceState& now);


struct TraceFile {
    TraceHeader header;
    std::vector<TraceRecord> records;
    std::size_t trailing_bytes = 0;  // a part record at the end (a cut write)
    std::string error;               // empty when read
    // V3D-14 r17: the states of the run (not in the file: the writer's
    // process fills them before the summary). r19: the summary lists state 0
    // in full and then only the states a worst line refers to, each as its
    // changes since the state listed before it.
    std::vector<TraceState> states;
};

// --- V3D-14 r17 (10.5): state and sample lines ------------------------------------------------


struct TraceSampleSum {
    std::uint32_t frames = 0;
    std::uint64_t gpu_us = 0, gpu_max_us = 0;
    std::uint64_t calls = 0, primitives = 0, objects = 0;
    void add(const TraceRecord& r) noexcept;
};
// "gpu mean 7.71 ms, max 9.10 ms; calls 2210, primitives 3.42 M, objects 1890 (means of 90 frames)"
[[nodiscard]] std::string trace_sample_text(const TraceSampleSum& s);
inline constexpr std::uint32_t TRACE_SAMPLE_FRAMES = 90;
[[nodiscard]] TraceFile parse_trace(std::string_view bytes);
[[nodiscard]] TraceFile read_trace_file(const std::string& path);

// The writer. open() and finish() on the main thread outside the frame
// path; add() in the frame path: a copy into a preallocated chunk, and
// once per CHUNK records a hand-over under a mutex. When the worker falls
// CHUNKS behind, records are dropped (and counted).
class TraceWriter {
public:
    static constexpr std::size_t CHUNK = 4096;  // records (about 45 s at 90 Hz)
    static constexpr std::size_t CHUNKS = 8;

    TraceWriter();
    ~TraceWriter();
    TraceWriter(const TraceWriter&) = delete;
    TraceWriter& operator=(const TraceWriter&) = delete;

    bool open(const std::string& path, const TraceHeader& header, std::string& error);
    void add(const TraceRecord& r) noexcept;
    struct Result {
        std::uint64_t written = 0;
        std::uint64_t dropped = 0;
        bool write_error = false;
    };
    Result finish();
    // Any thread (the watchdog, while the main thread is stuck): writes the
    // handed-over chunks and the current one's records so far, and flushes.
    // Gives up after wait_ms when the file is held. The process ends after.
    void emergency_flush(int wait_ms) noexcept;
    [[nodiscard]] bool is_open() const noexcept { return file_ != nullptr; }
    [[nodiscard]] std::uint64_t added() const noexcept { return added_.load(); }
    [[nodiscard]] const std::string& path() const noexcept { return path_; }

private:
    struct Chunk {
        std::array<TraceRecord, CHUNK> recs;
    };
    void run();
    bool write_chunk(int index, std::size_t n, std::vector<unsigned char>& buf);

    std::string path_;
    std::FILE* file_ = nullptr;
    std::vector<std::unique_ptr<Chunk>> chunks_;
    std::array<std::size_t, CHUNKS> chunk_n_{};
    std::atomic<int> cur_{-1};
    std::atomic<std::size_t> cur_n_{0};
    std::vector<int> free_;  // under qm_, capacity CHUNKS
    std::vector<int> full_;  // under qm_, capacity CHUNKS, oldest first
    std::mutex qm_;
    std::condition_variable cv_;
    bool stop_ = false;
    std::timed_mutex fm_;  // the file
    std::vector<unsigned char> worker_buf_;
    std::vector<unsigned char> emergency_buf_;
    std::thread worker_;
    std::atomic<std::uint64_t> added_{0};
    std::atomic<std::uint64_t> written_{0};
    std::atomic<std::uint64_t> dropped_{0};
    std::atomic<bool> write_error_{false};
    std::atomic<bool> emergency_done_{false};
};

// --- The analysis ------------------------------------------------------------------------

struct HeadMotion {
    double turn_deg_s = 0.0;  // |net heading change| over the window / its time
    double speed_m_s = 0.0;   // straight distance over the window / its time
};
// Over the records within +-window_s of record i (at least its neighbours).
[[nodiscard]] HeadMotion head_motion(std::span<const TraceRecord> recs, std::size_t i, double window_s = 0.1);

enum class TraceMetric { interval, own };
inline constexpr std::uint64_t TRACE_LATE_US = 16700;      // interval over 16.7 ms
inline constexpr std::uint64_t TRACE_OWN_OVER_US = 11100;  // own over 11.1 ms
inline constexpr double TRACE_MERGE_GAP_S = 0.5;

// An incident: frames over the metric's threshold (or, to fill the list,
// single worst frames) within TRACE_MERGE_GAP_S of each other.
struct TraceIncident {
    std::size_t worst = 0;  // record index
    std::uint64_t worst_us = 0;
    double t_start_s = 0.0;
    double t_end_s = 0.0;  // the last frame's end
    int count = 0;         // frames over the threshold in it
};
// Up to n incidents, worst first, of the counted records.
[[nodiscard]] std::vector<TraceIncident> trace_incidents(std::span<const TraceRecord> recs, TraceMetric metric, std::size_t n = 10,
                                                         double gap_s = TRACE_MERGE_GAP_S);

inline constexpr std::array<double, 5> TURN_BANDS = {0.0, 15.0, 45.0, 90.0, 180.0};  // deg/s, lower edges
inline constexpr std::array<double, 5> SPEED_BANDS = {0.0, 0.5, 2.0, 6.0, 20.0};    // m/s, lower edges
struct TraceHistogram {
    std::array<std::uint64_t, 5> turn_frames{}, turn_late{}, turn_own{};
    std::array<std::uint64_t, 5> speed_frames{}, speed_late{}, speed_own{};
};
[[nodiscard]] std::size_t band_of(const std::array<double, 5>& edges, double v) noexcept;
[[nodiscard]] TraceHistogram trace_histogram(std::span<const TraceRecord> recs);

// The return pose of a record in the screenshot button's form:
// "--at <cx> <cy> --heading <h> --above <a> (flat: --pitch <p>)".
[[nodiscard]] std::string trace_return_pose(const TraceRecord& r);
// The summary's lines, each starting with TRACE_PREFIX and ending with a newline.
[[nodiscard]] std::string trace_summary_text(const TraceFile& file);

// V3D-16 5.4: one line per tour place (records with that tour index):
// frames; the still dwell (from the arrival, less its first second, to 30 s
// after it; a tour run's arrival is its first dwell frame, a headset's the
// place's first record) with its gpu mean and p95, own p95 and primitives
// mean; the jump window (the 3 s from the place's first record) with the
// interval p95 and max, the frames over 16.7 and 22.2 ms and the pipelines,
// nodes and main-thread collision cells in it. "UNMAPPED-VR-TRACE: stop <i>: ..."
inline constexpr double STOP_STILL_FROM_S = 1.0;
inline constexpr double STOP_STILL_TO_S = 30.0;
inline constexpr double STOP_JUMP_S = 3.0;
// r7: a stop with fewer still frames than this gets a second line
// "stop <i>: short: <n> still frames (under 300); its figures are no measure".
inline constexpr std::size_t STOP_SHORT_FRAMES = 300;
[[nodiscard]] std::string trace_stops_text(const TraceFile& file);

// --- The replay's plain parts ------------------------------------------------------------

// The pose at time t (seconds): position linear, heading the short way,
// between the records around it (clamped to the ends). `hint` is the
// search's start and is advanced (records ascend in time).
[[nodiscard]] TraceRecord trace_pose_at(std::span<const TraceRecord> recs, double t_s, std::size_t& hint);
// The angle a - b folded into (-180, 180].
[[nodiscard]] double angle_diff_deg(double a, double b) noexcept;

// The scene census: what a frame's camera would draw of the preview's own
// nodes (the far tier inside Terrain3D is not counted).
enum class CensusKind : int {
    tree_l0, tree_l1, shrub_l0, shrub_l1, dead, impostor, shadow, rocks, reeds_l0, reeds_l1, tall_grass, cover_l0, cover_l1,
    water_stones, water_tiles, other
};
inline constexpr int CENSUS_KINDS = 16;
inline constexpr std::array<const char*, CENSUS_KINDS> CENSUS_NAMES = {
    "trees l0", "trees l1", "shrubs l0", "shrubs l1", "dead", "impostors", "shadow cards", "rocks", "reeds l0", "reeds l1",
    "tall grass", "cover l0", "cover l1", "water stones", "water tiles", "other"};
enum class CensusRoot { near, boulders, cover, water };
// The kind of a node by its parent root and name (the names of
// terrain_preview_near.cpp, _cover.cpp and _water.cpp).
[[nodiscard]] CensusKind census_kind(CensusRoot root, std::string_view name) noexcept;

struct ReplayCensus {
    std::array<std::uint64_t, CENSUS_KINDS> instances{};
    std::array<std::uint32_t, CENSUS_KINDS> nodes{};
    [[nodiscard]] std::uint64_t total() const noexcept;
};

// One replayed frame: the pose drawn (its trace time) and what the frame
// cost and did.
struct ReplaySample {
    double trace_t = 0.0;
    std::uint32_t interval_us = 0, main_us = 0, render_cpu_us = 0, gpu_us = 0;
    std::uint32_t calls = 0, primitives = 0, objects = 0;
    std::uint32_t nodes_added = 0, nodes_freed = 0, near_us = 0, cover_us = 0, pipelines = 0;
    int census = -1;  // index into the censuses, or -1
};

struct ReplayRun {
    std::string trace;
    double t0 = 0.0, t1 = 0.0;  // the window replayed
    double speed = 1.0;         // 0: one record per frame
    std::uint64_t records_in_window = 0;
    std::uint64_t records_visited = 0;  // speed 0: records drawn at their own pose
    double max_position_error_m = 0.0;
    double max_heading_error_deg = 0.0;
    double max_pitch_error_deg = 0.0;
    std::vector<ReplaySample> samples;
    std::vector<ReplayCensus> censuses;
};
// The incidents the replay reports on: both lists of trace_incidents
// (interval and own) within [t0, t1], merged when closer than the gap,
// in time order.
[[nodiscard]] std::vector<TraceIncident> replay_incidents(std::span<const TraceRecord> recs, double t0, double t1);
// The report's lines (each starting with REPLAY_PREFIX, ending with a newline).
[[nodiscard]] std::string replay_report_text(const TraceFile& file, const ReplayRun& run);
// One line per replayed frame for --replay-log (a header line first).
[[nodiscard]] std::string replay_log_text(const TraceFile& file, const ReplayRun& run);

}  // namespace unmapped::terrain
