// World database writer (spec P0-02 sections 4.2, 5, 6).

#include "worldgen/db/writer.hpp"

#include <algorithm>
#include <filesystem>
#include <system_error>
#include <tuple>
#include <utility>

#include "db/file_header.hpp"
#include "db/runtime_settings.hpp"
#include "db/sqlite_util.hpp"
#include "db/writer_state.hpp"
#include "worldgen/core/decimal.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/db/utf8_path.hpp"
#include "worldgen/version.hpp"

namespace worldgen::db {

namespace detail {

WriterState& live_state(WriterState* state, const char* operation) {
    if (state == nullptr) {
        throw FatalError(std::string("WorldWriter::") + operation + ": writer was moved from");
    }
    if (state->finalized) {
        throw FatalError(std::string("WorldWriter::") + operation + ": writer is already finalized");
    }
    return *state;
}

void insert_layer(WriterState& state, std::int64_t id, std::string_view name, std::int64_t width,
                  std::int64_t height, std::string_view format, std::span<const std::uint8_t> data) {
    Statement stmt;
    int rc = stmt.prepare(state.db.get(),
                          "INSERT INTO layer (id, name, width, height, format, data) VALUES (?1, ?2, ?3, ?4, ?5, ?6)");
    if (rc == SQLITE_OK) rc = stmt.bind_int64(1, id);
    if (rc == SQLITE_OK) rc = stmt.bind_text(2, name);
    if (rc == SQLITE_OK) rc = stmt.bind_int64(3, width);
    if (rc == SQLITE_OK) rc = stmt.bind_int64(4, height);
    if (rc == SQLITE_OK) rc = stmt.bind_text(5, format);
    if (rc == SQLITE_OK) rc = stmt.bind_blob(6, data);
    if (rc == SQLITE_OK) rc = stmt.step() == SQLITE_DONE ? SQLITE_OK : SQLITE_ERROR;
    if (rc != SQLITE_OK) {
        std::string m = "world database: inserting layer '";
        m.append(name);
        m += "' (id ";
        m += format_i64(id);
        m += ") failed: ";
        m += error_message(state.db.get());
        throw FatalError(m);
    }
}

}  // namespace detail

namespace {

using detail::Connection;
using detail::Statement;
using detail::WriterState;

[[noreturn]] void fatal_text(const std::string& message) {
    throw FatalError(message);
}

// --- steps 1-2: working database (P0-02 4.2, 5.4, 6) -------------------------

std::string query_single_text(sqlite3* db, std::string_view sql) {
    Statement stmt;
    if (stmt.prepare(db, sql) != SQLITE_OK || stmt.step() != SQLITE_ROW) {
        fatal_text("world database: '" + std::string(sql) + "' failed: " + detail::error_message(db));
    }
    return stmt.column_text(0);
}

std::int64_t query_single_int(sqlite3* db, std::string_view sql) {
    Statement stmt;
    if (stmt.prepare(db, sql) != SQLITE_OK || stmt.step() != SQLITE_ROW ||
        stmt.column_type(0) != SQLITE_INTEGER) {
        fatal_text("world database: '" + std::string(sql) + "' failed: " + detail::error_message(db));
    }
    return stmt.column_int64(0);
}

void expect_setting(bool ok, const char* what) {
    if (!ok) {
        fatal_text(std::string("world database: working database setting not applied: ") + what);
    }
}

Connection open_working_database() {
    sqlite3* raw = nullptr;
    const int rc = sqlite3_open_v2(detail::WORKING_DB_NAME, &raw, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr);
    Connection db(raw);
    if (rc != SQLITE_OK) {
        fatal_text("world database: cannot open the in-memory working database: " + detail::error_message(raw));
    }
    // Pragmas of 4.2, in order.
    for (const std::string_view pragma : detail::WORKING_DB_PRAGMAS) {
        detail::exec_or_fatal(db.get(), pragma, pragma);
    }
    const std::string user_version = std::string(detail::USER_VERSION_PRAGMA_PREFIX) + format_i64(SCHEMA_VERSION);
    detail::exec_or_fatal(db.get(), user_version, user_version);

    // Read the settings back: a pragma that SQLite silently ignores would
    // otherwise go unnoticed.
    expect_setting(query_single_int(db.get(), "PRAGMA page_size") == static_cast<std::int64_t>(PAGE_SIZE),
                   "page_size");
    expect_setting(query_single_text(db.get(), "PRAGMA encoding") == "UTF-8", "encoding");
    expect_setting(query_single_int(db.get(), "PRAGMA auto_vacuum") == 0, "auto_vacuum");
    expect_setting(query_single_text(db.get(), "PRAGMA journal_mode") == "memory", "journal_mode");
    expect_setting(query_single_int(db.get(), "PRAGMA temp_store") == 2, "temp_store");
    expect_setting(query_single_int(db.get(), "PRAGMA foreign_keys") == 0, "foreign_keys");
    expect_setting(query_single_int(db.get(), "PRAGMA application_id") == static_cast<std::int64_t>(APPLICATION_ID),
                   "application_id");
    expect_setting(query_single_int(db.get(), "PRAGMA user_version") == SCHEMA_VERSION, "user_version");

    // Step 2: the DDL of 5.4 in one transaction.
    detail::exec_or_fatal(db.get(), "BEGIN", "BEGIN (schema)");
    for (const std::string_view ddl : DDL_STATEMENTS) {
        detail::exec_or_fatal(db.get(), ddl, ddl);
    }
    detail::exec_or_fatal(db.get(), "COMMIT", "COMMIT (schema)");
    return db;
}

// --- meta (P0-02 5.5) ---------------------------------------------------------

std::string join_stages(const std::vector<std::string>& stages) {
    std::string out;
    for (std::size_t i = 0; i < stages.size(); ++i) {
        if (i > 0) {
            out += ',';
        }
        out += stages[i];
    }
    return out;
}

// The complete meta table as it will be written, keyed and therefore
// ordered by byte order (std::string compares as unsigned char).
std::map<std::string, std::string> build_meta(const WriterState& s) {
    std::map<std::string, std::string> meta = s.params;
    for (const auto& [key, value] : s.stage_meta) {
        meta[key] = value;
    }
    meta[std::string(META_CONTENT_HASH)] = *s.content_hash;
    meta[std::string(META_FORMAT)] = std::string(WORLD_FORMAT);
    meta[std::string(META_GENERATOR_VERSION)] = std::string(GENERATOR_VERSION);
    // P3-04 9.4: the last year of history + 1, = param.history_span, for
    // every world (finalize requires param.history_span).
    if (const auto span = s.params.find(std::string(META_PARAM_HISTORY_SPAN)); span != s.params.end()) {
        meta[std::string(META_HISTORY_END_YEAR)] = span->second;
    }
    meta[std::string(META_SCHEMA_VERSION)] = format_i64(SCHEMA_VERSION);
    meta[std::string(META_SEED)] = format_u64(*s.seed);
    meta[std::string(META_SEED_PHRASE)] = s.seed_phrase;
    meta[std::string(META_STAGES)] = join_stages(s.stages);
    return meta;
}

// Step 4.
void write_meta(WriterState& s, const std::map<std::string, std::string>& meta) {
    std::vector<const std::pair<const std::string, std::string>*> rows;
    rows.reserve(meta.size());
    for (const auto& row : meta) {
        rows.push_back(&row);
    }
    if (s.meta_order == testing::MetaOrder::descending) {
        std::reverse(rows.begin(), rows.end());
    }
    sqlite3* db = s.db.get();
    detail::exec_or_fatal(db, "BEGIN", "BEGIN (meta)");
    for (const auto* row : rows) {
        Statement stmt;
        int rc = stmt.prepare(db, "INSERT INTO meta (key, value) VALUES (?1, ?2)");
        if (rc == SQLITE_OK) rc = stmt.bind_text(1, row->first);
        if (rc == SQLITE_OK) rc = stmt.bind_text(2, row->second);
        if (rc == SQLITE_OK) rc = stmt.step() == SQLITE_DONE ? SQLITE_OK : SQLITE_ERROR;
        if (rc != SQLITE_OK) {
            fatal_text("world database: inserting meta key '" + row->first + "' failed: " + detail::error_message(db));
        }
    }
    detail::exec_or_fatal(db, "COMMIT", "COMMIT (meta)");
}

// Step 5.
void integrity_check(sqlite3* db) {
    Statement stmt;
    if (stmt.prepare(db, "PRAGMA integrity_check") != SQLITE_OK) {
        fatal_text("world database: integrity_check failed: " + detail::error_message(db));
    }
    std::vector<std::string> rows;
    int rc = SQLITE_ROW;
    while ((rc = stmt.step()) == SQLITE_ROW) {
        rows.push_back(stmt.column_text(0));
    }
    if (rc != SQLITE_DONE) {
        fatal_text("world database: integrity_check failed: " + detail::error_message(db));
    }
    if (rows.size() != 1 || rows[0] != "ok") {
        std::string m = "world database: integrity_check reported:";
        for (const std::string& r : rows) {
            m += ' ';
            m += r;
        }
        fatal_text(m);
    }
}

// Step 8: verify the header fields of 6.1 and the meta rows of <out>.partial.
void verify_partial(const std::filesystem::path& partial, const std::string& partial_utf8,
                    const std::map<std::string, std::string>& meta) {
    const detail::HeaderRead h = detail::read_header(partial);
    if (!h.readable || !h.complete) {
        fatal_text("world database: cannot read back the header of '" + partial_utf8 + "'");
    }
    if (const std::optional<std::string> problem = detail::check_world_header(h.header, h.file_size)) {
        fatal_text("world database: '" + partial_utf8 + "' failed verification: " + *problem);
    }
    sqlite3* raw = nullptr;
    const int rc = sqlite3_open_v2(partial_utf8.c_str(), &raw, SQLITE_OPEN_READONLY, nullptr);
    Connection db(raw);
    if (rc != SQLITE_OK) {
        fatal_text("world database: cannot reopen '" + partial_utf8 + "': " + detail::error_message(raw));
    }
    if (query_single_int(db.get(), "PRAGMA application_id") != static_cast<std::int64_t>(APPLICATION_ID) ||
        query_single_int(db.get(), "PRAGMA user_version") != SCHEMA_VERSION) {
        fatal_text("world database: '" + partial_utf8 + "' lost application_id or user_version");
    }
    {
        Statement stmt;
        if (stmt.prepare(db.get(), "SELECT key, value FROM meta ORDER BY key") != SQLITE_OK) {
            fatal_text("world database: cannot read meta of '" + partial_utf8 + "': " + detail::error_message(db.get()));
        }
        auto expected = meta.begin();
        int step = SQLITE_ROW;
        while ((step = stmt.step()) == SQLITE_ROW) {
            if (expected == meta.end() || stmt.column_type(0) != SQLITE_TEXT || stmt.column_type(1) != SQLITE_TEXT ||
                stmt.column_text(0) != expected->first || stmt.column_text(1) != expected->second) {
                fatal_text("world database: meta of '" + partial_utf8 + "' differs from what was written");
            }
            ++expected;
        }
        if (step != SQLITE_DONE || expected != meta.end()) {
            fatal_text("world database: meta of '" + partial_utf8 + "' differs from what was written");
        }
    }
    if (db.close() != SQLITE_OK) {
        fatal_text("world database: closing '" + partial_utf8 + "' failed");
    }
}

// Test hook (worldgen/db/testing.hpp): fail on purpose at a given point.
std::optional<Error> forced_failure(const WriterState& s, testing::FailurePoint point) {
    if (s.failure_point != point || point == testing::FailurePoint::none) {
        return std::nullopt;
    }
    const std::string m = "test hook: forced failure in finalize";
    if (s.failure_mode == testing::FailureMode::throw_fatal) {
        throw FatalError(m);
    }
    return Error{ErrorCode::output_write_failed, m};
}

// Deletes <out>.partial and <out>.partial-journal and closes the working
// database unless dismissed: the cleanup of P0-02 6 "On any failure", for
// returned errors and for exceptions alike. SQLite journals the VACUUM INTO
// target, so <out>.partial-journal exists while the vacuum runs and could
// survive a failure.
class FinalizeCleanup {
public:
    FinalizeCleanup(WriterState& state, std::filesystem::path partial, std::filesystem::path journal) noexcept
        : state_(state), partial_(std::move(partial)), journal_(std::move(journal)) {}
    FinalizeCleanup(const FinalizeCleanup&) = delete;
    FinalizeCleanup& operator=(const FinalizeCleanup&) = delete;
    ~FinalizeCleanup() {
        if (dismissed_) {
            return;
        }
        state_.db.close();
        std::error_code ec;
        std::filesystem::remove(partial_, ec);  // nothing more can be done if these fail
        std::filesystem::remove(journal_, ec);
    }
    void dismiss() noexcept { dismissed_ = true; }

private:
    WriterState& state_;
    std::filesystem::path partial_;
    std::filesystem::path journal_;
    bool dismissed_ = false;
};

// Removes path if it exists; an error value if it exists and cannot be removed.
std::optional<Error> remove_stale(const std::filesystem::path& path, const std::string& shown) {
    std::error_code ec;
    std::filesystem::remove(path, ec);
    if (ec) {
        return Error{ErrorCode::output_write_failed, "cannot remove old '" + shown + "': " + ec.message()};
    }
    return std::nullopt;
}

// rename(from, to), or a simulated failure while the test hook asks for one.
void rename_file(WriterState& s, const std::filesystem::path& from, const std::filesystem::path& to,
                 std::error_code& ec) {
    if (s.fs_faults.failing_renames > 0) {
        --s.fs_faults.failing_renames;
        ec = std::make_error_code(std::errc::permission_denied);
        return;
    }
    std::filesystem::rename(from, to, ec);
}

// Step 9: moves <out>.partial to <out>. Returns std::nullopt only when a
// rename call has succeeded, i.e. the new file is at <out>; every other path
// returns an error (and the caller's cleanup removes <out>.partial).
std::optional<Error> rename_into_place(WriterState& s, const std::filesystem::path& partial,
                                       const std::string& partial_utf8, const std::filesystem::path& out,
                                       const std::string& shown, Overwrite overwrite) {
    if (overwrite == Overwrite::refuse) {
        // Checked again here (also at the start of finalize); the window
        // between this check and the rename is accepted (P0-02 14.7).
        std::error_code status_ec;
        // symlink_status: anything at the path, a dangling link included,
        // counts as existing (a link is not followed).
        const std::filesystem::file_status status = std::filesystem::symlink_status(out, status_ec);
        // status() reports "not found" as an error code on some
        // implementations; only a missing file counts as "does not exist".
        if (s.fs_faults.output_status_error ||
            (status_ec && status.type() != std::filesystem::file_type::not_found)) {
            if (s.fs_faults.output_status_error) {
                status_ec = std::make_error_code(std::errc::permission_denied);  // simulated
            }
            return Error{ErrorCode::output_write_failed,
                         "cannot check whether output '" + shown + "' exists: " + status_ec.message()};
        }
        if (std::filesystem::exists(status)) {
            return Error{ErrorCode::output_exists,
                         "output '" + shown + "' already exists; allow overwriting to replace it"};
        }
    }
    // While the test hook simulates faults, the fallback is used on every
    // platform (captured before the first rename consumes a fault).
    const bool simulating = s.fs_faults.failing_renames > 0 || s.fs_faults.remove_output_error;
    std::error_code rename_ec;
    rename_file(s, partial, out, rename_ec);
    if (!rename_ec) {
        return std::nullopt;
    }
    // Replace fallback. std::filesystem::rename replaces an existing regular
    // file on POSIX (rename(2), atomic) and is expected to on MSVC (MoveFileExW
    // with MOVEFILE_REPLACE_EXISTING). Should it fail on Windows with an
    // existing target anyway, remove the target and rename once more. Not
    // atomic: if the second rename fails, the old <out> is gone. Used on
    // every platform while the test hook simulates rename failures.
#ifdef _WIN32
    const bool fallback_enabled = true;
    static_cast<void>(simulating);
#else
    const bool fallback_enabled = simulating;
#endif
    const std::string first = "cannot rename '" + partial_utf8 + "' to '" + shown + "': " + rename_ec.message();
    if (overwrite != Overwrite::replace || !fallback_enabled) {
        return Error{ErrorCode::output_rename_failed, first};
    }
    std::error_code type_ec;
    if (!std::filesystem::is_regular_file(out, type_ec) || type_ec) {
        return Error{ErrorCode::output_rename_failed, first};  // nothing to remove, or cannot tell
    }
    std::error_code remove_ec;
    const bool removed = !s.fs_faults.remove_output_error && std::filesystem::remove(out, remove_ec) && !remove_ec;
    if (!removed) {
        return Error{ErrorCode::output_rename_failed, first + "; removing the existing file also failed"};
    }
    std::error_code retry_ec;
    rename_file(s, partial, out, retry_ec);
    if (retry_ec) {
        return Error{ErrorCode::output_rename_failed,
                     first + "; the existing file was removed but the retry failed: " + retry_ec.message()};
    }
    return std::nullopt;
}

Error output_error(ErrorCode code, std::string message) {
    return Error{code, std::move(message)};
}

void require_param_name(std::string_view name, const char* operation) {
    const std::string key = std::string(META_PARAM_PREFIX) + std::string(name);
    if (!is_valid_meta_key(key)) {
        throw FatalError(std::string("WorldWriter::") + operation + ": '" + key + "' is not a valid meta key");
    }
}

// The eight history keys take only their canonical text (P3-03 4.1, 4.2).
void require_canonical_history_value(const std::string& key, std::string_view value, const char* operation) {
    if (is_history_meta_key(key) && !is_canonical_history_meta_value(key, value)) {
        throw FatalError(std::string("WorldWriter::") + operation + ": '" + std::string(value) +
                         "' is not the canonical form of a value of meta key '" + key + "'");
    }
}

}  // namespace

// --- StageWriter --------------------------------------------------------------

StageWriter::StageWriter(detail::WriterState& state, std::string stage_name)
    : state_(&state), name_(std::move(stage_name)) {}

StageWriter::StageWriter(StageWriter&& other) noexcept : state_(other.state_), name_(std::move(other.name_)) {
    other.state_ = nullptr;
}

StageWriter::~StageWriter() {
    if (state_ == nullptr) {
        return;
    }
    // Not committed: roll back and leave no trace (P0-02 14.6). The rows go
    // with the transaction (so their layer names are free again), the stage
    // name was never recorded (that happens in commit), and the layer id
    // counter returns to its value at begin_stage, so ids stay gap-free.
    if (state_->db.is_open()) {
        std::string ignored;
        detail::exec(state_->db.get(), "ROLLBACK", ignored);
    }
    state_->next_layer_id = state_->stage_start_layer_id;
    state_->next_pass_id = state_->stage_start_pass_id;
    state_->last_biome_id = state_->stage_start_biome_id;
    state_->climate_written = state_->stage_start_climate;
    state_->last_region_id = state_->stage_start_region_id;
    state_->last_border_key = state_->stage_start_border_key;
    state_->last_region_biome_key = state_->stage_start_region_biome_key;
    state_->last_race_id = state_->stage_start_race_id;
    state_->last_race_biome_key = state_->stage_start_race_biome_key;
    state_->last_culture_id = state_->stage_start_culture_id;
    state_->last_god_id = state_->stage_start_god_id;
    state_->last_age_id = state_->stage_start_age_id;
    state_->history_keys = state_->stage_start_history_keys;
    state_->stage_open = false;
}

void StageWriter::write_layer(std::int64_t id, std::string_view layer_name, const LayerGrid& grid, Codec codec) {
    if (state_ == nullptr) {
        fatal("StageWriter::write_layer: stage is not open");
    }
    if (id != state_->next_layer_id) {
        fatal_text("StageWriter::write_layer: layer '" + std::string(layer_name) + "' has id " + format_i64(id) +
                   ", expected " + format_i64(state_->next_layer_id) + " (ids are 1, 2, 3, ... in writing order)");
    }
    if (!is_valid_layer_name(layer_name)) {
        fatal_text("StageWriter::write_layer: '" + std::string(layer_name) + "' is not a valid layer name");
    }
    const std::vector<std::uint8_t> blob = encode_layer_blob(grid, codec);
    detail::insert_layer(*state_, id, layer_name, static_cast<std::int64_t>(grid.width),
                         static_cast<std::int64_t>(grid.height), element_type_name(grid.type()), blob);
    state_->next_layer_id = id + 1;
}

void StageWriter::write_pass(const PassRow& row) {
    if (state_ == nullptr) {
        fatal("StageWriter::write_pass: stage is not open");
    }
    if (row.id != state_->next_pass_id) {
        fatal_text("StageWriter::write_pass: pass row has id " + format_i64(row.id) + ", expected " +
                   format_i64(state_->next_pass_id) + " (ids are 1, 2, 3, ... in writing order)");
    }
    if ((row.kind != 0 && row.kind != 1) || (row.capped != 0 && row.capped != 1)) {
        fatal("StageWriter::write_pass: kind and capped must be 0 or 1");
    }
    detail::Statement stmt;
    sqlite3* db = state_->db.get();
    int rc = stmt.prepare(db,
                          "INSERT INTO pass (id, range_id, kind, capped, col_x, col_y, saddle_dm, col_dm, path) "
                          "VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9)");
    const std::int64_t ints[8] = {row.id,    row.range_id, row.kind,      row.capped,
                                  row.col_x, row.col_y,    row.saddle_dm, row.col_dm};
    for (int k = 0; k < 8 && rc == SQLITE_OK; ++k) {
        rc = stmt.bind_int64(k + 1, ints[k]);
    }
    if (rc == SQLITE_OK) rc = stmt.bind_blob(9, row.path);
    if (rc == SQLITE_OK) rc = stmt.step() == SQLITE_DONE ? SQLITE_OK : SQLITE_ERROR;
    if (rc != SQLITE_OK) {
        fatal_text("world database: inserting pass row " + format_i64(row.id) + " failed: " +
                   detail::error_message(db));
    }
    state_->next_pass_id = row.id + 1;
}

void StageWriter::write_biome(const BiomeRow& row) {
    if (state_ == nullptr) {
        fatal("StageWriter::write_biome: stage is not open");
    }
    if (row.id < 1 || row.id <= state_->last_biome_id) {
        fatal_text("StageWriter::write_biome: biome row has id " + format_i64(row.id) +
                   ", expected an id above " + format_i64(state_->last_biome_id) + " (ascending ids)");
    }
    if (row.water != 0 && row.water != 1) {
        fatal("StageWriter::write_biome: water must be 0 or 1");
    }
    detail::Statement stmt;
    sqlite3* db = state_->db.get();
    int rc = stmt.prepare(db, "INSERT INTO biome (id, key, name, colour, water) VALUES (?1, ?2, ?3, ?4, ?5)");
    if (rc == SQLITE_OK) rc = stmt.bind_int64(1, row.id);
    if (rc == SQLITE_OK) rc = stmt.bind_text(2, row.key);
    if (rc == SQLITE_OK) rc = stmt.bind_text(3, row.name);
    if (rc == SQLITE_OK) rc = stmt.bind_int64(4, row.colour);
    if (rc == SQLITE_OK) rc = stmt.bind_int64(5, row.water);
    if (rc == SQLITE_OK) rc = stmt.step() == SQLITE_DONE ? SQLITE_OK : SQLITE_ERROR;
    if (rc != SQLITE_OK) {
        fatal_text("world database: inserting biome row " + format_i64(row.id) + " failed: " +
                   detail::error_message(db));
    }
    state_->last_biome_id = row.id;
}

void StageWriter::write_climate(const ClimateRow& row) {
    if (state_ == nullptr) {
        fatal("StageWriter::write_climate: stage is not open");
    }
    if (row.id != 1 || state_->climate_written) {
        fatal("StageWriter::write_climate: table climate has exactly one row, id 1");
    }
    if (row.wind_toward < 0 || row.wind_toward > 7) {
        fatal("StageWriter::write_climate: wind_toward must be a D8 code 0..7");
    }
    if (row.temp_offset_dc < -50 || row.temp_offset_dc > 50) {
        fatal("StageWriter::write_climate: temp_offset_dc must be in -50..50");
    }
    detail::Statement stmt;
    sqlite3* db = state_->db.get();
    int rc = stmt.prepare(db, "INSERT INTO climate (id, wind_toward, temp_offset_dc) VALUES (?1, ?2, ?3)");
    if (rc == SQLITE_OK) rc = stmt.bind_int64(1, row.id);
    if (rc == SQLITE_OK) rc = stmt.bind_int64(2, row.wind_toward);
    if (rc == SQLITE_OK) rc = stmt.bind_int64(3, row.temp_offset_dc);
    if (rc == SQLITE_OK) rc = stmt.step() == SQLITE_DONE ? SQLITE_OK : SQLITE_ERROR;
    if (rc != SQLITE_OK) {
        fatal_text("world database: inserting the climate row failed: " + detail::error_message(db));
    }
    state_->climate_written = true;
}

namespace {

// Binds integers ?1 .. ?n of `stmt` from `values`, starting at parameter
// `first`; the first SQLite error code, or SQLITE_OK.
int bind_integers(detail::Statement& stmt, int first, std::span<const std::int64_t> values) {
    int rc = SQLITE_OK;
    for (std::size_t k = 0; k < values.size() && rc == SQLITE_OK; ++k) {
        rc = stmt.bind_int64(first + static_cast<int>(k), values[k]);
    }
    return rc;
}

// Prepares `sql`, binds `values` from ?first on (and whatever `bind_rest`
// binds), steps once; FatalError naming `what` if any step fails.
template <class BindRest>
void insert_row(sqlite3* db, std::string_view sql, int first, std::span<const std::int64_t> values,
                const BindRest& bind_rest, const std::string& what) {
    detail::Statement stmt;
    int rc = stmt.prepare(db, sql);
    if (rc == SQLITE_OK) rc = bind_rest(stmt);
    if (rc == SQLITE_OK) rc = bind_integers(stmt, first, values);
    if (rc == SQLITE_OK) rc = stmt.step() == SQLITE_DONE ? SQLITE_OK : SQLITE_ERROR;
    if (rc != SQLITE_OK) {
        fatal_text("world database: inserting " + what + " failed: " + detail::error_message(db));
    }
}

std::string key_text(std::pair<std::int64_t, std::int64_t> k) {
    return "(" + format_i64(k.first) + ", " + format_i64(k.second) + ")";
}

}  // namespace

void StageWriter::write_region(const RegionRow& row) {
    if (state_ == nullptr) {
        fatal("StageWriter::write_region: stage is not open");
    }
    if (row.id < 1 || row.id <= state_->last_region_id) {
        fatal_text("StageWriter::write_region: region row has id " + format_i64(row.id) +
                   ", expected an id above " + format_i64(state_->last_region_id) + " (ascending ids)");
    }
    // Every column but `name` (?2), in declared order from ?3.
    const std::int64_t ints[26] = {
        row.biome,          row.x_min,          row.y_min,          row.x_max,         row.y_max,
        row.seed_x,         row.seed_y,         row.landmass,       row.cells,         row.lake_cells,
        row.river_cells,    row.river_class_max, row.coast_cells,   row.walk_cells,    row.walk_area,
        row.elev_mean_dm,   row.elev_max_dm,    row.fertility_mean, row.forage_mean,   row.timber_mean,
        row.ore_mean,       row.fresh_water_mean, row.habitability_mean, row.habitability_p90,
        row.ore_rich_cells, row.ore_reach_cells,
    };
    insert_row(state_->db.get(),
               "INSERT INTO region (id, name, biome, x_min, y_min, x_max, y_max, seed_x, seed_y, landmass, cells, "
               "lake_cells, river_cells, river_class_max, coast_cells, walk_cells, walk_area, elev_mean_dm, "
               "elev_max_dm, fertility_mean, forage_mean, timber_mean, ore_mean, fresh_water_mean, "
               "habitability_mean, habitability_p90, ore_rich_cells, ore_reach_cells) VALUES (?1, ?2, ?3, ?4, ?5, "
               "?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15, ?16, ?17, ?18, ?19, ?20, ?21, ?22, ?23, ?24, ?25, ?26, "
               "?27, ?28)",
               3, ints,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.id);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(2, row.name);
                   return rc;
               },
               "region row " + format_i64(row.id));
    state_->last_region_id = row.id;
}

void StageWriter::write_region_border(const RegionBorderRow& row) {
    if (state_ == nullptr) {
        fatal("StageWriter::write_region_border: stage is not open");
    }
    const std::pair<std::int64_t, std::int64_t> key{row.a, row.b};
    if (row.a < 1 || row.a >= row.b || key <= state_->last_border_key) {
        fatal_text("StageWriter::write_region_border: row " + key_text(key) + " is not above " +
                   key_text(state_->last_border_key) + " with 1 <= a < b (ascending keys)");
    }
    const std::int64_t ints[11] = {row.a,           row.b,          row.length_m,    row.low_dm,
                                   row.low_x,       row.low_y,      row.walk_pairs,  row.river_pairs,
                                   row.river_class_max, row.pass_id, row.passes};
    insert_row(state_->db.get(),
               "INSERT INTO region_border (a, b, length_m, low_dm, low_x, low_y, walk_pairs, river_pairs, "
               "river_class_max, pass_id, passes) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11)",
               1, ints, [](detail::Statement&) { return SQLITE_OK; }, "region_border row " + key_text(key));
    state_->last_border_key = key;
}

void StageWriter::write_region_biome(const RegionBiomeRow& row) {
    if (state_ == nullptr) {
        fatal("StageWriter::write_region_biome: stage is not open");
    }
    const std::pair<std::int64_t, std::int64_t> key{row.region, row.biome};
    if (row.region < 1 || key <= state_->last_region_biome_key) {
        fatal_text("StageWriter::write_region_biome: row " + key_text(key) + " is not above " +
                   key_text(state_->last_region_biome_key) + " with region >= 1 (ascending keys)");
    }
    const std::int64_t ints[3] = {row.region, row.biome, row.cells};
    insert_row(state_->db.get(), "INSERT INTO region_biome (region, biome, cells) VALUES (?1, ?2, ?3)", 1, ints,
               [](detail::Statement&) { return SQLITE_OK; }, "region_biome row " + key_text(key));
    state_->last_region_biome_key = key;
}

namespace {

// FatalError unless id is at least 1 and above `last` (ascending ids).
void require_next_id(const char* operation, const char* table, std::int64_t id, std::int64_t last) {
    if (id < 1 || id <= last) {
        fatal_text(std::string("StageWriter::") + operation + ": " + table + " row has id " + format_i64(id) +
                   ", expected an id above " + format_i64(last) + " (ascending ids)");
    }
}

void require_camp(const char* operation, std::int64_t camp) {
    if (camp < 0 || camp > 2) {
        fatal_text(std::string("StageWriter::") + operation + ": camp must be 0, 1 or 2");
    }
}

}  // namespace

void StageWriter::write_race(const RaceRow& row) {
    if (state_ == nullptr) {
        fatal("StageWriter::write_race: stage is not open");
    }
    require_next_id("write_race", "race", row.id, state_->last_race_id);
    require_camp("write_race", row.camp);
    if (row.present != 0 && row.present != 1) {
        fatal("StageWriter::write_race: present must be 0 or 1");
    }
    if (row.awakening_year.has_value() != (row.present == 1)) {
        fatal("StageWriter::write_race: awakening_year must be set exactly when present is 1");
    }
    // Columns camp ... present from ?6, then awakening_year (?11) and
    // creator_god (?12).
    const std::int64_t ints[5] = {row.camp, row.lifespan_years, row.generation_years, row.culture, row.present};
    insert_row(state_->db.get(),
               "INSERT INTO race (id, key, name, plural, adjective, camp, lifespan_years, generation_years, culture, "
               "present, awakening_year, creator_god) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12)",
               6, ints,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.id);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(2, row.key);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(3, row.name);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(4, row.plural);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(5, row.adjective);
                   if (rc == SQLITE_OK) {
                       rc = row.awakening_year ? stmt.bind_int64(11, *row.awakening_year) : stmt.bind_null(11);
                   }
                   if (rc == SQLITE_OK) rc = stmt.bind_int64(12, row.creator_god);
                   return rc;
               },
               "race row " + format_i64(row.id));
    state_->last_race_id = row.id;
}

void StageWriter::write_race_biome(const RaceBiomeRow& row) {
    if (state_ == nullptr) {
        fatal("StageWriter::write_race_biome: stage is not open");
    }
    const std::pair<std::int64_t, std::int64_t> key{row.race, row.biome};
    if (row.race < 1 || key <= state_->last_race_biome_key) {
        fatal_text("StageWriter::write_race_biome: row " + key_text(key) + " is not above " +
                   key_text(state_->last_race_biome_key) + " with race >= 1 (ascending keys)");
    }
    const std::int64_t ints[3] = {row.race, row.biome, row.weight};
    insert_row(state_->db.get(), "INSERT INTO race_biome (race, biome, weight) VALUES (?1, ?2, ?3)", 1, ints,
               [](detail::Statement&) { return SQLITE_OK; }, "race_biome row " + key_text(key));
    state_->last_race_biome_key = key;
}

void StageWriter::write_culture(const CultureRow& row) {
    if (state_ == nullptr) {
        fatal("StageWriter::write_culture: stage is not open");
    }
    require_next_id("write_culture", "culture", row.id, state_->last_culture_id);
    const std::int64_t ints[1] = {row.race};
    insert_row(state_->db.get(), "INSERT INTO culture (id, key, name, race) VALUES (?1, ?2, ?3, ?4)", 4, ints,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.id);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(2, row.key);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(3, row.name);
                   return rc;
               },
               "culture row " + format_i64(row.id));
    state_->last_culture_id = row.id;
}

void StageWriter::write_god(const GodRow& row) {
    if (state_ == nullptr) {
        fatal("StageWriter::write_god: stage is not open");
    }
    require_next_id("write_god", "god", row.id, state_->last_god_id);
    require_camp("write_god", row.camp);
    if (row.domain < 1 || row.domain > 9) {
        fatal("StageWriter::write_god: domain is not 1 to 9");
    }
    const std::int64_t ints[2] = {row.camp, row.domain};
    insert_row(state_->db.get(),
               "INSERT INTO god (id, name, camp, domain, title, race) VALUES (?1, ?2, ?3, ?4, ?5, ?6)", 3, ints,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.id);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(2, row.name);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(5, row.title);
                   if (rc == SQLITE_OK) rc = stmt.bind_int64(6, row.race);
                   return rc;
               },
               "god row " + format_i64(row.id));
    state_->last_god_id = row.id;
}

void StageWriter::write_age(const AgeRow& row) {
    if (state_ == nullptr) {
        fatal("StageWriter::write_age: stage is not open");
    }
    require_next_id("write_age", "age", row.id, state_->last_age_id);
    if (row.end_year < row.start_year) {
        fatal("StageWriter::write_age: end_year must not be below start_year");
    }
    const std::int64_t ints[4] = {row.id, row.race, row.start_year, row.end_year};
    insert_row(state_->db.get(),
               "INSERT INTO age (id, race, start_year, end_year, name) VALUES (?1, ?2, ?3, ?4, ?5)", 1, ints,
               [&row](detail::Statement& stmt) { return stmt.bind_text(5, row.name); },
               "age row " + format_i64(row.id));
    state_->last_age_id = row.id;
}

// --- The history tables (P3-04 9.3) ------------------------------------------

namespace {

void require_open(const detail::WriterState* state, const char* operation) {
    if (state == nullptr) {
        fatal_text(std::string("StageWriter::") + operation + ": stage is not open");
    }
}

// FatalError unless the pair key is above `last` with a first component >= 1.
void require_next_pair(const char* operation, std::pair<std::int64_t, std::int64_t> key,
                       std::pair<std::int64_t, std::int64_t> last) {
    if (key.first < 1 || key <= last) {
        fatal_text(std::string("StageWriter::") + operation + ": row " + key_text(key) + " is not above " +
                   key_text(last) + " with a first key column >= 1 (ascending keys)");
    }
}

int bind_optional(detail::Statement& stmt, int index, const std::optional<std::int64_t>& value) {
    return value ? stmt.bind_int64(index, *value) : stmt.bind_null(index);
}

constexpr auto NO_TEXT = [](detail::Statement&) { return SQLITE_OK; };

}  // namespace

void StageWriter::write_event_kind(const EventKindRow& row) {
    require_open(state_, "write_event_kind");
    require_next_id("write_event_kind", "event_kind", row.id, state_->history_keys.event_kind);
    const std::int64_t ints[4] = {row.caused, row.region_use, row.settlement_use, row.salience};
    insert_row(state_->db.get(),
               "INSERT INTO event_kind (id, key, caused, region_use, settlement_use, salience, template) VALUES (?1, "
               "?2, ?3, ?4, ?5, ?6, ?7)",
               3, ints,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.id);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(2, row.key);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(7, row.template_text);
                   return rc;
               },
               "event_kind row " + format_i64(row.id));
    state_->history_keys.event_kind = row.id;
}

void StageWriter::write_event_kind_role(const EventKindRoleRow& row) {
    require_open(state_, "write_event_kind_role");
    const std::pair<std::int64_t, std::int64_t> key{row.kind, row.seq};
    require_next_pair("write_event_kind_role", key, state_->history_keys.event_kind_role);
    const std::int64_t ints[3] = {row.entity_type, row.min_count, row.max_count};
    insert_row(state_->db.get(),
               "INSERT INTO event_kind_role (kind, seq, role, entity_type, min_count, max_count) VALUES (?1, ?2, ?3, "
               "?4, ?5, ?6)",
               4, ints,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.kind);
                   if (rc == SQLITE_OK) rc = stmt.bind_int64(2, row.seq);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(3, row.role);
                   return rc;
               },
               "event_kind_role row " + key_text(key));
    state_->history_keys.event_kind_role = key;
}

void StageWriter::write_event_kind_value(const EventKindValueRow& row) {
    require_open(state_, "write_event_kind_value");
    const std::pair<std::int64_t, std::int64_t> key{row.kind, row.seq};
    require_next_pair("write_event_kind_value", key, state_->history_keys.event_kind_value);
    const std::int64_t ints[2] = {row.kind, row.seq};
    insert_row(state_->db.get(), "INSERT INTO event_kind_value (kind, seq, key) VALUES (?1, ?2, ?3)", 1, ints,
               [&row](detail::Statement& stmt) { return stmt.bind_text(3, row.key); },
               "event_kind_value row " + key_text(key));
    state_->history_keys.event_kind_value = key;
}

void StageWriter::write_phase(const PhaseRow& row) {
    require_open(state_, "write_phase");
    require_next_id("write_phase", "phase", row.id, state_->history_keys.phase);
    const std::int64_t ints[6] = {row.id, row.age, row.kind, row.start_year, row.end_year, row.trigger_event};
    insert_row(state_->db.get(),
               "INSERT INTO phase (id, age, kind, start_year, end_year, trigger_event) VALUES (?1, ?2, ?3, ?4, ?5, "
               "?6)",
               1, ints, NO_TEXT, "phase row " + format_i64(row.id));
    state_->history_keys.phase = row.id;
}

void StageWriter::write_event(const EventRow& row) {
    require_open(state_, "write_event");
    require_next_id("write_event", "event", row.id, state_->history_keys.event);
    const std::int64_t ints[8] = {row.id,     row.year,   row.end_year,   row.kind,
                                  row.phase,  row.region, row.settlement, row.salience};
    insert_row(state_->db.get(),
               "INSERT INTO event (id, year, end_year, kind, phase, region, settlement, salience) VALUES (?1, ?2, ?3, "
               "?4, ?5, ?6, ?7, ?8)",
               1, ints, NO_TEXT, "event row " + format_i64(row.id));
    state_->history_keys.event = row.id;
}

void StageWriter::write_event_participant(const EventParticipantRow& row) {
    require_open(state_, "write_event_participant");
    const std::pair<std::int64_t, std::int64_t> key{row.event, row.seq};
    require_next_pair("write_event_participant", key, state_->history_keys.event_participant);
    const std::int64_t ints[5] = {row.event, row.seq, row.role, row.entity_type, row.entity_id};
    insert_row(state_->db.get(),
               "INSERT INTO event_participant (event, seq, role, entity_type, entity_id) VALUES (?1, ?2, ?3, ?4, ?5)",
               1, ints, NO_TEXT, "event_participant row " + key_text(key));
    state_->history_keys.event_participant = key;
}

void StageWriter::write_event_cause(const EventCauseRow& row) {
    require_open(state_, "write_event_cause");
    const std::pair<std::int64_t, std::int64_t> key{row.event, row.cause};
    require_next_pair("write_event_cause", key, state_->history_keys.event_cause);
    const std::int64_t ints[2] = {row.event, row.cause};
    insert_row(state_->db.get(), "INSERT INTO event_cause (event, cause) VALUES (?1, ?2)", 1, ints, NO_TEXT,
               "event_cause row " + key_text(key));
    state_->history_keys.event_cause = key;
}

void StageWriter::write_event_value(const EventValueRow& row) {
    require_open(state_, "write_event_value");
    const std::pair<std::int64_t, std::int64_t> key{row.event, row.seq};
    require_next_pair("write_event_value", key, state_->history_keys.event_value);
    const std::int64_t ints[3] = {row.event, row.seq, row.value};
    insert_row(state_->db.get(), "INSERT INTO event_value (event, seq, value) VALUES (?1, ?2, ?3)", 1, ints, NO_TEXT,
               "event_value row " + key_text(key));
    state_->history_keys.event_value = key;
}

void StageWriter::write_civilization(const CivilizationRow& row) {
    require_open(state_, "write_civilization");
    require_next_id("write_civilization", "civilization", row.id, state_->history_keys.civilization);
    const std::int64_t ints[6] = {row.race,         row.culture,        row.home_region,
                                  row.capital,      row.founded_year,   row.founding_event};
    insert_row(state_->db.get(),
               "INSERT INTO civilization (id, name, race, culture, home_region, capital, founded_year, "
               "founding_event, ended_year, ending_event) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10)",
               3, ints,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.id);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(2, row.name);
                   if (rc == SQLITE_OK) rc = bind_optional(stmt, 9, row.ended_year);
                   if (rc == SQLITE_OK) rc = stmt.bind_int64(10, row.ending_event);
                   return rc;
               },
               "civilization row " + format_i64(row.id));
    state_->history_keys.civilization = row.id;
}

void StageWriter::write_settlement(const SettlementRow& row) {
    require_open(state_, "write_settlement");
    require_next_id("write_settlement", "settlement", row.id, state_->history_keys.settlement);
    const std::int64_t ints[10] = {row.x,           row.y,         row.region, row.founder_civ, row.founded_year,
                                   row.founding_event, row.owner_civ, row.kind,   row.status,      row.population};
    insert_row(state_->db.get(),
               "INSERT INTO settlement (id, name, x, y, region, founder_civ, founded_year, founding_event, "
               "owner_civ, kind, status, population, ruined_year, ruin_event, ending) VALUES (?1, ?2, ?3, ?4, ?5, ?6, "
               "?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15)",
               3, ints,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.id);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(2, row.name);
                   if (rc == SQLITE_OK) rc = bind_optional(stmt, 13, row.ruined_year);
                   if (rc == SQLITE_OK) rc = stmt.bind_int64(14, row.ruin_event);
                   if (rc == SQLITE_OK) rc = stmt.bind_int64(15, row.ending);
                   return rc;
               },
               "settlement row " + format_i64(row.id));
    state_->history_keys.settlement = row.id;
}

void StageWriter::write_settlement_census(const SettlementCensusRow& row) {
    require_open(state_, "write_settlement_census");
    const std::pair<std::int64_t, std::int64_t> key{row.settlement, row.year};
    require_next_pair("write_settlement_census", key, state_->history_keys.settlement_census);
    const std::int64_t ints[6] = {row.settlement, row.year, row.owner_civ, row.kind, row.status, row.population};
    insert_row(state_->db.get(),
               "INSERT INTO settlement_census (settlement, year, owner_civ, kind, status, population) VALUES (?1, ?2, "
               "?3, ?4, ?5, ?6)",
               1, ints, NO_TEXT, "settlement_census row " + key_text(key));
    state_->history_keys.settlement_census = key;
}

void StageWriter::write_region_control(const RegionControlRow& row) {
    require_open(state_, "write_region_control");
    const std::pair<std::int64_t, std::int64_t> key{row.region, row.from_year};
    require_next_pair("write_region_control", key, state_->history_keys.region_control);
    const std::int64_t ints[2] = {row.civ, row.event};
    insert_row(state_->db.get(),
               "INSERT INTO region_control (region, from_year, to_year, civ, event) VALUES (?1, ?2, ?3, ?4, ?5)", 4,
               ints,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.region);
                   if (rc == SQLITE_OK) rc = stmt.bind_int64(2, row.from_year);
                   if (rc == SQLITE_OK) rc = bind_optional(stmt, 3, row.to_year);
                   return rc;
               },
               "region_control row " + key_text(key));
    state_->history_keys.region_control = key;
}

void StageWriter::write_relation(const RelationRow& row) {
    require_open(state_, "write_relation");
    auto key = std::make_tuple(row.a_type, row.a_id, row.b_type, row.b_id, row.kind, row.since);
    if (row.a_type < 1 || key <= state_->history_keys.relation) {
        fatal_text("StageWriter::write_relation: row (" + format_i64(row.a_type) + ", " + format_i64(row.a_id) +
                   ", " + format_i64(row.b_type) + ", " + format_i64(row.b_id) + ", '" + row.kind + "', " +
                   format_i64(row.since) + ") is not above the previous row with a_type >= 1 (ascending keys)");
    }
    const std::int64_t ints[4] = {row.a_type, row.a_id, row.b_type, row.b_id};
    insert_row(state_->db.get(),
               "INSERT INTO relation (a_type, a_id, b_type, b_id, kind, since, until, since_event, until_event) "
               "VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9)",
               1, ints,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_text(5, row.kind);
                   if (rc == SQLITE_OK) rc = stmt.bind_int64(6, row.since);
                   if (rc == SQLITE_OK) rc = bind_optional(stmt, 7, row.until);
                   if (rc == SQLITE_OK) rc = stmt.bind_int64(8, row.since_event);
                   if (rc == SQLITE_OK) rc = stmt.bind_int64(9, row.until_event);
                   return rc;
               },
               "relation row");
    state_->history_keys.relation = std::move(key);
}

void StageWriter::write_beast(const BeastRow& row) {
    require_open(state_, "write_beast");
    require_next_id("write_beast", "beast", row.id, state_->history_keys.beast);
    const std::int64_t ints[2] = {row.menace, row.food};
    insert_row(state_->db.get(),
               "INSERT INTO beast (id, key, name, plural, menace, food, bold_phrases) VALUES (?1, ?2, ?3, ?4, ?5, ?6, "
               "?7)",
               5, ints,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.id);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(2, row.key);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(3, row.name);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(4, row.plural);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(7, row.bold_phrases);
                   return rc;
               },
               "beast row " + format_i64(row.id));
    state_->history_keys.beast = row.id;
}

void StageWriter::write_monster_kind(const MonsterKindRow& row) {
    require_open(state_, "write_monster_kind");
    require_next_id("write_monster_kind", "monster_kind", row.id, state_->history_keys.monster_kind);
    const std::int64_t ints[3] = {row.grouped, row.wake, row.might};
    insert_row(state_->db.get(),
               "INSERT INTO monster_kind (id, key, name, noun, grouped, wake, might, raid_phrases) VALUES (?1, ?2, "
               "?3, ?4, ?5, ?6, ?7, ?8)",
               5, ints,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.id);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(2, row.key);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(3, row.name);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(4, row.noun);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(8, row.raid_phrases);
                   return rc;
               },
               "monster_kind row " + format_i64(row.id));
    state_->history_keys.monster_kind = row.id;
}

void StageWriter::write_beast_population(const BeastPopulationRow& row) {
    require_open(state_, "write_beast_population");
    const std::tuple<std::int64_t, std::int64_t, std::int64_t> key{row.region, row.beast, row.year};
    const std::string key_str = "(" + format_i64(row.region) + ", " + format_i64(row.beast) + ", " +
                                format_i64(row.year) + ")";
    if (row.region < 1 || key <= state_->history_keys.beast_population) {
        fatal_text("StageWriter::write_beast_population: row " + key_str +
                   " is not above the previous row with a first key column >= 1 (ascending keys)");
    }
    const std::int64_t ints[4] = {row.region, row.beast, row.year, row.count};
    insert_row(state_->db.get(), "INSERT INTO beast_population (region, beast, year, count) VALUES (?1, ?2, ?3, ?4)", 1,
               ints, NO_TEXT, "beast_population row " + key_str);
    state_->history_keys.beast_population = key;
}

void StageWriter::write_monster(const MonsterRow& row) {
    require_open(state_, "write_monster");
    require_next_id("write_monster", "monster", row.id, state_->history_keys.monster);
    const std::int64_t ints[4] = {row.kind, row.lair_site, row.born, row.born_event};
    const std::int64_t tail[4] = {row.death_event, row.slain_by, row.status, row.hoard};
    insert_row(state_->db.get(),
               "INSERT INTO monster (id, name, kind, lair_site, born, born_event, died, death_event, slain_by, "
               "status, hoard) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11)",
               3, ints,
               [&row, &tail](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.id);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(2, row.name);
                   if (rc == SQLITE_OK) rc = bind_optional(stmt, 7, row.died);
                   for (int i = 0; rc == SQLITE_OK && i < 4; ++i) {
                       rc = stmt.bind_int64(8 + i, tail[static_cast<std::size_t>(i)]);
                   }
                   return rc;
               },
               "monster row " + format_i64(row.id));
    state_->history_keys.monster = row.id;
}

void StageWriter::write_site(const SiteRow& row) {
    require_open(state_, "write_site");
    require_next_id("write_site", "site", row.id, state_->history_keys.site);
    const std::int64_t ints[9] = {row.kind,        row.region,    row.x,           row.y,          row.settlement,
                                  row.founder_civ, row.monster,   row.origin_year, row.origin_event};
    insert_row(state_->db.get(),
               "INSERT INTO site (id, name, kind, region, x, y, settlement, founder_civ, monster, origin_year, "
               "origin_event, ended_year, ending_event, ending) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, "
               "?12, ?13, ?14)",
               3, ints,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.id);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(2, row.name);
                   if (rc == SQLITE_OK) rc = bind_optional(stmt, 12, row.ended_year);
                   if (rc == SQLITE_OK) rc = stmt.bind_int64(13, row.ending_event);
                   if (rc == SQLITE_OK) rc = stmt.bind_int64(14, row.ending);
                   return rc;
               },
               "site row " + format_i64(row.id));
    state_->history_keys.site = row.id;
}

void StageWriter::write_race_relation(const RaceRelationRow& row) {
    require_open(state_, "write_race_relation");
    const std::tuple<std::int64_t, std::int64_t, std::int64_t> key{row.race_a, row.race_b, row.year};
    const std::string key_str = "(" + format_i64(row.race_a) + ", " + format_i64(row.race_b) + ", " +
                                format_i64(row.year) + ")";
    if (row.race_a < 1 || key <= state_->history_keys.race_relation) {
        fatal_text("StageWriter::write_race_relation: row " + key_str +
                   " is not above the previous row with a first key column >= 1 (ascending keys)");
    }
    const std::int64_t ints[5] = {row.race_a, row.race_b, row.year, row.disposition, row.band};
    insert_row(state_->db.get(),
               "INSERT INTO race_relation (race_a, race_b, year, disposition, band) VALUES (?1, ?2, ?3, ?4, ?5)", 1, ints,
               NO_TEXT, "race_relation row " + key_str);
    state_->history_keys.race_relation = key;
}

void StageWriter::write_settlement_race(const SettlementRaceRow& row) {
    require_open(state_, "write_settlement_race");
    const std::tuple<std::int64_t, std::int64_t, std::int64_t> key{row.settlement, row.race, row.year};
    const std::string key_str = "(" + format_i64(row.settlement) + ", " + format_i64(row.race) + ", " +
                                format_i64(row.year) + ")";
    if (row.settlement < 1 || key <= state_->history_keys.settlement_race) {
        fatal_text("StageWriter::write_settlement_race: row " + key_str +
                   " is not above the previous row with a first key column >= 1 (ascending keys)");
    }
    const std::int64_t ints[5] = {row.settlement, row.race, row.year, row.share, row.standing};
    insert_row(state_->db.get(),
               "INSERT INTO settlement_race (settlement, race, year, share, standing) VALUES (?1, ?2, ?3, ?4, ?5)", 1,
               ints, NO_TEXT, "settlement_race row " + key_str);
    state_->history_keys.settlement_race = key;
}

void StageWriter::write_figure(const FigureRow& row) {
    require_open(state_, "write_figure");
    require_next_id("write_figure", "figure", row.id, state_->history_keys.figure);
    const std::int64_t mid[7] = {row.role, row.race, row.culture, row.civ, row.born, row.office_from, row.start_event};
    const std::int64_t tail[8] = {row.death_event, row.death_region, row.death_settlement, row.status,
                                  row.reign_no,    row.regnal,       row.temper,           row.skill};
    insert_row(state_->db.get(),
               "INSERT INTO figure (id, name, epithet, role, race, culture, civ, born, office_from, start_event, died, "
               "death_event, death_region, death_settlement, status, reign_no, regnal, temper, skill) VALUES (?1, "
               "?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15, ?16, ?17, ?18, ?19)",
               4, mid,
               [&row, &tail](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.id);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(2, row.name);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(3, row.epithet);
                   if (rc == SQLITE_OK) rc = bind_optional(stmt, 11, row.died);
                   for (int i = 0; rc == SQLITE_OK && i < 8; ++i) {
                       rc = stmt.bind_int64(12 + i, tail[static_cast<std::size_t>(i)]);
                   }
                   return rc;
               },
               "figure row " + format_i64(row.id));
    state_->history_keys.figure = row.id;
}

void StageWriter::write_book(const BookRow& row) {
    require_open(state_, "write_book");
    require_next_id("write_book", "book", row.id, state_->history_keys.book);
    const std::int64_t ints[4] = {row.author, row.site, row.year, row.event};
    insert_row(state_->db.get(),
               "INSERT INTO book (id, title, author, site, year, event) VALUES (?1, ?2, ?3, ?4, ?5, ?6)", 3, ints,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.id);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(2, row.title);
                   return rc;
               },
               "book row " + format_i64(row.id));
    state_->history_keys.book = row.id;
}

void StageWriter::write_faction(const FactionRow& row) {
    require_open(state_, "write_faction");
    require_next_id("write_faction", "faction", row.id, state_->history_keys.faction);
    const std::int64_t mid[7] = {row.kind, row.civ, row.god, row.founder, row.seat, row.founded_year,
                                 row.founding_event};
    const std::int64_t tail[4] = {row.ending_event, row.ending, row.status, row.subkind};
    insert_row(state_->db.get(),
               "INSERT INTO faction (id, name, kind, civ, god, founder, seat, founded_year, founding_event, ended_year, "
               "ending_event, ending, status, subkind) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, "
               "?14)",
               3, mid,
               [&row, &tail](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.id);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(2, row.name);
                   if (rc == SQLITE_OK) rc = bind_optional(stmt, 10, row.ended_year);
                   for (int i = 0; rc == SQLITE_OK && i < 4; ++i) {
                       rc = stmt.bind_int64(11 + i, tail[static_cast<std::size_t>(i)]);
                   }
                   return rc;
               },
               "faction row " + format_i64(row.id));
    state_->history_keys.faction = row.id;
}

// Schema 15 (P5-11 9).
void StageWriter::write_artifact_kind(const ArtifactKindRow& row) {
    require_open(state_, "write_artifact_kind");
    require_next_id("write_artifact_kind", "artifact_kind", row.id, state_->history_keys.artifact_kind);
    const std::int64_t ints[4] = {row.artifact_class, row.battle_permille, row.hunt_permille, row.claim_permille};
    insert_row(state_->db.get(),
               "INSERT INTO artifact_kind (id, key, title, noun, class, battle_permille, hunt_permille, "
               "claim_permille) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8)",
               5, ints,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.id);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(2, row.key);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(3, row.title);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(4, row.noun);
                   return rc;
               },
               "artifact_kind row " + format_i64(row.id));
    state_->history_keys.artifact_kind = row.id;
}

void StageWriter::write_artifact(const ArtifactRow& row) {
    require_open(state_, "write_artifact");
    require_next_id("write_artifact", "artifact", row.id, state_->history_keys.artifact);
    const std::int64_t ints[12] = {row.kind,      row.civ,       row.maker_kind, row.maker,
                                   row.god,       row.maker_civ, row.maker_site, row.made_year,
                                   row.made_event, row.occasion_event, row.deep, row.status};
    insert_row(state_->db.get(),
               "INSERT INTO artifact (id, name, kind, civ, maker_kind, maker, god, maker_civ, maker_site, made_year, "
               "made_event, occasion_event, deep, status) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, "
               "?13, ?14)",
               3, ints,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.id);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(2, row.name);
                   return rc;
               },
               "artifact row " + format_i64(row.id));
    state_->history_keys.artifact = row.id;
}

void StageWriter::write_artifact_holding(const ArtifactHoldingRow& row) {
    require_open(state_, "write_artifact_holding");
    const std::pair<std::int64_t, std::int64_t> key{row.artifact, row.seq};
    require_next_pair("write_artifact_holding", key, state_->history_keys.artifact_holding);
    const std::int64_t ints[10] = {row.state, row.holder_type, row.holder, row.region,     row.settlement,
                                   row.site,  row.x,           row.y,      row.event,      row.until_event};
    insert_row(state_->db.get(),
               "INSERT INTO artifact_holding (artifact, seq, from_year, to_year, state, holder_type, holder, region, "
               "settlement, site, x, y, event, until_event) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, "
               "?13, ?14)",
               5, ints,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.artifact);
                   if (rc == SQLITE_OK) rc = stmt.bind_int64(2, row.seq);
                   if (rc == SQLITE_OK) rc = stmt.bind_int64(3, row.from_year);
                   if (rc == SQLITE_OK) rc = bind_optional(stmt, 4, row.to_year);
                   return rc;
               },
               "artifact_holding row " + key_text(key));
    state_->history_keys.artifact_holding = key;
}

// Schema 18 (FA-03 12.1).
void StageWriter::write_guild_kind(const GuildKindRow& row) {
    require_open(state_, "write_guild_kind");
    require_next_id("write_guild_kind", "guild_kind", row.id, state_->history_keys.guild_kind);
    const std::int64_t ints[3] = {row.side, row.hidden, row.min_kind};
    insert_row(state_->db.get(),
               "INSERT INTO guild_kind (id, key, title, noun, side, hidden, min_kind, work) VALUES (?1, ?2, ?3, ?4, "
               "?5, ?6, ?7, ?8)",
               5, ints,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.id);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(2, row.key);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(3, row.title);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(4, row.noun);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(8, row.work);
                   return rc;
               },
               "guild_kind row " + format_i64(row.id));
    state_->history_keys.guild_kind = row.id;
}

// Schema 22 (P6-03 13.1).
void StageWriter::write_road(const RoadTableRow& row) {
    require_open(state_, "write_road");
    require_next_id("write_road", "road", row.id, state_->history_keys.road);
    const std::int64_t ints[10] = {row.kind,    row.width,         row.from_settlement, row.to_settlement,
                                   row.from_site, row.to_site,     row.builder,         row.partner,
                                   row.built_year, row.built_event};
    const std::int64_t tail[3] = {row.ending_event, row.trace, row.cells};
    insert_row(state_->db.get(),
               "INSERT INTO road (id, kind, width, from_settlement, to_settlement, from_site, to_site, builder, "
               "partner, built_year, built_event, ended_year, ending_event, trace, cells, points) VALUES (?1, ?2, "
               "?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15, ?16)",
               2, ints,
               [&row, &tail](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.id);
                   if (rc == SQLITE_OK) rc = bind_optional(stmt, 12, row.ended_year);
                   for (int i = 0; rc == SQLITE_OK && i < 3; ++i) {
                       rc = stmt.bind_int64(13 + i, tail[static_cast<std::size_t>(i)]);
                   }
                   if (rc == SQLITE_OK) rc = stmt.bind_blob(16, row.points);
                   return rc;
               },
               "road row " + format_i64(row.id));
    state_->history_keys.road = row.id;
}

// Schema 23 (P6-04 12.1).
void StageWriter::write_derived_site(const DerivedSiteRow& row) {
    require_open(state_, "write_derived_site");
    require_next_id("write_derived_site", "derived_site", row.id, state_->history_keys.derived_site);
    const std::int64_t ints[9] = {row.id,         row.kind,        row.region,      row.x,           row.y,
                                  row.settlement, row.founder_civ, row.origin_year, row.origin_event};
    insert_row(state_->db.get(),
               "INSERT INTO derived_site (id, kind, region, x, y, settlement, founder_civ, origin_year, origin_event) "
               "VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9)",
               1, ints, NO_TEXT, "derived_site row " + format_i64(row.id));
    state_->history_keys.derived_site = row.id;
}

void StageWriter::write_site_layout(const SiteLayoutRow& row) {
    require_open(state_, "write_site_layout");
    require_next_id("write_site_layout", "site_layout", row.site, state_->history_keys.site_layout);
    const std::int64_t ints[2] = {row.site, row.layout_seed};
    insert_row(state_->db.get(), "INSERT INTO site_layout (site, layout_seed) VALUES (?1, ?2)", 1, ints, NO_TEXT,
               "site_layout row " + format_i64(row.site));
    state_->history_keys.site_layout = row.site;
}

void StageWriter::write_dungeon(const DungeonTableRow& row) {
    require_open(state_, "write_dungeon");
    require_next_id("write_dungeon", "dungeon", row.site, state_->history_keys.dungeon);
    const std::int64_t ints[7] = {row.site,      row.origin, row.inhabitant_type, row.inhabitant,
                                  row.goal_type, row.goal,   row.levels};
    insert_row(state_->db.get(),
               "INSERT INTO dungeon (site, origin, inhabitant_type, inhabitant, goal_type, goal, levels) VALUES (?1, "
               "?2, ?3, ?4, ?5, ?6, ?7)",
               1, ints, NO_TEXT, "dungeon row " + format_i64(row.site));
    state_->history_keys.dungeon = row.site;
}

void StageWriter::write_event_site(const EventSiteTableRow& row) {
    require_open(state_, "write_event_site");
    const std::pair<std::int64_t, std::int64_t> key{row.event, row.site};
    require_next_pair("write_event_site", key, state_->history_keys.event_site);
    const std::int64_t ints[3] = {row.event, row.site, row.link};
    insert_row(state_->db.get(), "INSERT INTO event_site (event, site, link) VALUES (?1, ?2, ?3)", 1, ints, NO_TEXT,
               "event_site row " + key_text(key));
    state_->history_keys.event_site = key;
}

// Schema 24 (P6-05 9.1).
void StageWriter::write_land_mark(const LandMarkTableRow& row) {
    require_open(state_, "write_land_mark");
    require_next_id("write_land_mark", "land_mark", row.id, state_->history_keys.land_mark);
    const std::int64_t ints[9] = {row.id,     row.kind, row.region, row.x,       row.y,
                                  row.radius, row.year, row.event,  row.strength};
    insert_row(state_->db.get(),
               "INSERT INTO land_mark (id, kind, region, x, y, radius, year, event, strength) VALUES (?1, ?2, ?3, "
               "?4, ?5, ?6, ?7, ?8, ?9)",
               1, ints, NO_TEXT, "land_mark row " + format_i64(row.id));
    state_->history_keys.land_mark = row.id;
}

// Schema 25 (P6-04a 12.1).
void StageWriter::write_dungeon_prize(const DungeonPrizeRow& row) {
    require_open(state_, "write_dungeon_prize");
    require_next_id("write_dungeon_prize", "dungeon_prize", row.id, state_->history_keys.dungeon_prize);
    const std::int64_t ints[10] = {row.id,      row.site, row.kind, row.subkind, row.ref,
                                   row.quality, row.worth, row.civ, row.figure,  row.source_event};
    insert_row(state_->db.get(),
               "INSERT INTO dungeon_prize (id, site, kind, subkind, ref, quality, worth, civ, figure, source_event) "
               "VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10)",
               1, ints, NO_TEXT, "dungeon_prize row " + format_i64(row.id));
    state_->history_keys.dungeon_prize = row.id;
}

// Schema 26 (P6-06 8.1).
void StageWriter::write_spellbook(const SpellbookTableRow& row) {
    require_open(state_, "write_spellbook");
    require_next_id("write_spellbook", "spellbook", row.id, state_->history_keys.spellbook);
    const std::int64_t ints[8] = {row.id,         row.book,      row.place, row.state, row.site,
                                  row.settlement, row.from_site, row.event};
    insert_row(state_->db.get(),
               "INSERT INTO spellbook (id, book, place, state, site, settlement, from_site, event) VALUES (?1, ?2, "
               "?3, ?4, ?5, ?6, ?7, ?8)",
               1, ints, NO_TEXT, "spellbook row " + format_i64(row.id));
    state_->history_keys.spellbook = row.id;
}

// Schema 28 (P6-07 9.1).
void StageWriter::write_quest_template(const QuestTemplateRow& row) {
    require_open(state_, "write_quest_template");
    require_next_id("write_quest_template", "quest_template", row.id, state_->history_keys.quest_template);
    const std::int64_t ints[3] = {row.cls, row.target_type, row.cap};
    insert_row(state_->db.get(),
               "INSERT INTO quest_template (id, key, title, form, class, target_type, cap) VALUES (?1, ?2, ?3, ?4, "
               "?5, ?6, ?7)",
               5, ints,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.id);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(2, row.key);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(3, row.title);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(4, row.form);
                   return rc;
               },
               "quest_template row " + format_i64(row.id));
    state_->history_keys.quest_template = row.id;
}

void StageWriter::write_quest_template_param(const QuestTemplateParamRow& row) {
    require_open(state_, "write_quest_template_param");
    const std::pair<std::int64_t, std::int64_t> key{row.templ, row.seq};
    require_next_pair("write_quest_template_param", key, state_->history_keys.quest_template_param);
    const std::int64_t ints[1] = {row.type};
    insert_row(state_->db.get(),
               "INSERT INTO quest_template_param (template, seq, key, type) VALUES (?1, ?2, ?3, ?4)", 4, ints,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.templ);
                   if (rc == SQLITE_OK) rc = stmt.bind_int64(2, row.seq);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(3, row.key);
                   return rc;
               },
               "quest_template_param row " + key_text(key));
    state_->history_keys.quest_template_param = key;
}

void StageWriter::write_chronicle(const ChronicleRow& row) {
    require_open(state_, "write_chronicle");
    require_next_id("write_chronicle", "chronicle", row.id, state_->history_keys.chronicle);
    const std::int64_t ints[12] = {row.id,    row.kind,  row.subject_type, row.subject,    row.from_year, row.to_year,
                                   row.events, row.state, row.site,        row.settlement, row.from_site, row.event};
    insert_row(state_->db.get(),
               "INSERT INTO chronicle (id, kind, subject_type, subject, from_year, to_year, events, state, site, "
               "settlement, from_site, event) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12)",
               1, ints, NO_TEXT, "chronicle row " + format_i64(row.id));
    state_->history_keys.chronicle = row.id;
}

void StageWriter::write_quest_hook(const QuestHookRow& row) {
    require_open(state_, "write_quest_hook");
    require_next_id("write_quest_hook", "quest_hook", row.id, state_->history_keys.quest_hook);
    const std::int64_t ints[15] = {row.id,   row.templ, row.giver_type, row.giver_id, row.target_type,
                                   row.target_id, row.site, row.settlement, row.region, row.x,
                                   row.y,    row.year,  row.event,      row.fallback, row.floor};
    insert_row(state_->db.get(),
               "INSERT INTO quest_hook (id, template, giver_type, giver_id, target_type, target_id, site, settlement, "
               "region, x, y, year, event, fallback, floor) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, "
               "?12, ?13, ?14, ?15)",
               1, ints, NO_TEXT, "quest_hook row " + format_i64(row.id));
    state_->history_keys.quest_hook = row.id;
}

void StageWriter::write_quest_hook_param(const QuestHookParamRow& row) {
    require_open(state_, "write_quest_hook_param");
    const std::pair<std::int64_t, std::int64_t> key{row.hook, row.seq};
    require_next_pair("write_quest_hook_param", key, state_->history_keys.quest_hook_param);
    const std::int64_t ints[3] = {row.hook, row.seq, row.value};
    insert_row(state_->db.get(), "INSERT INTO quest_hook_param (hook, seq, value) VALUES (?1, ?2, ?3)", 1, ints,
               NO_TEXT, "quest_hook_param row " + key_text(key));
    state_->history_keys.quest_hook_param = key;
}

// Schema 29 (P6-07a 9.1).
void StageWriter::write_rock_district(const RockDistrictTableRow& row) {
    require_open(state_, "write_rock_district");
    require_next_id("write_rock_district", "rock_district", row.id, state_->history_keys.rock_district);
    const std::int64_t ints[10] = {row.id,         row.site_x,    row.site_y,    row.cells,   row.land_cells,
                                   row.rock_cells, row.character, row.rock_type, row.density, row.joint};
    insert_row(state_->db.get(),
               "INSERT INTO rock_district (id, site_x, site_y, cells, land_cells, rock_cells, character, rock_type, "
               "density, joint) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10)",
               1, ints, NO_TEXT, "rock_district row " + format_i64(row.id));
    state_->history_keys.rock_district = row.id;
}

// Schema 30 (P6-08 16).
void StageWriter::write_plan_kit(const PlanKitRow& row) {
    require_open(state_, "write_plan_kit");
    require_next_id("write_plan_kit", "plan_kit", row.race, state_->history_keys.plan_kit);
    const std::int64_t ints[16] = {row.jitter, row.max_grade, row.above,     row.weave,  row.ring,
                                   row.grid,   row.street,    row.wall_kind, row.walled, row.wall_inset,
                                   row.core,   row.home_use,  row.clear,     row.thin,   row.square,
                                   row.lanes};
    insert_row(state_->db.get(),
               "INSERT INTO plan_kit (race, key, size, rays, jitter, max_grade, above, weave, ring, grid, street, "
               "wall_kind, walled, wall_inset, core, home_use, clear, thin, square, lanes, lot_w, lot_d, civic, "
               "tunnel, terrace_mm, gate_only_mm, gate_only_m, court_m2k, court_max, galleries, arc, arc_2, tunnel_loops, trunk_gap_m, trunk_m, tower_every, tower_m, grid_main, veil_m, veil_welcome_m, lot_vary, great, great_m, gov_m, guild_halls, shops) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15, ?16, ?17, ?18, "
               "?19, ?20, ?21, ?22, ?23, ?24, ?25, ?26, ?27, ?28, ?29, ?30, ?31, ?32, ?33, ?34, ?35, ?36, ?37, ?38, ?39, ?40, ?41, ?42, ?43, ?44, ?45, ?46)",
               5, ints,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.race);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(2, row.key);
                   if (rc == SQLITE_OK) rc = stmt.bind_int64(3, row.size);
                   if (rc == SQLITE_OK) rc = stmt.bind_blob(4, row.rays);
                   if (rc == SQLITE_OK) rc = stmt.bind_int64(21, row.lot_w);  // schema 31 (P6-08b 15.1)
                   if (rc == SQLITE_OK) rc = stmt.bind_int64(22, row.lot_d);
                   if (rc == SQLITE_OK) rc = stmt.bind_blob(23, row.civic);
                   if (rc == SQLITE_OK) rc = stmt.bind_int64(24, row.tunnel);
                   const std::int64_t more[22] = {row.terrace_mm, row.gate_only_mm, row.gate_only_m, row.court_m2k, row.court_max, row.galleries, row.arc, row.arc_2, row.tunnel_loops, row.trunk_gap_m, row.trunk_m, row.tower_every, row.tower_m, row.grid_main, row.veil_m, row.veil_welcome_m, row.lot_vary, row.great, row.great_m, row.gov_m, row.guild_halls, row.shops};  // schema 32 (r4: 22)
                   for (int i = 0; i < 22 && rc == SQLITE_OK; ++i) {
                       rc = stmt.bind_int64(25 + i, more[i]);
                   }
                   return rc;
               },
               "plan_kit row " + format_i64(row.race));
    state_->history_keys.plan_kit = row.race;
}

void StageWriter::write_site_plan(const SitePlanRow& row) {
    require_open(state_, "write_site_plan");
    require_next_id("write_site_plan", "site_plan", row.id, state_->history_keys.site_plan);
    const std::int64_t ints[24] = {row.id,         row.owner_type, row.owner_id, row.kit,         row.owner_kit,
                                   row.year,       row.anchor_x,   row.anchor_y, row.unit,        row.cx,
                                   row.cy,         row.radius,     row.axis,     row.walled,      row.decay,
                                   row.ruin,       row.stone,      row.clear_inner, row.clear_outer, row.layout_seed,
                                   row.veil,       row.veil_welcome, row.form, row.sliver};
    insert_row(state_->db.get(),
               "INSERT INTO site_plan (id, owner_type, owner_id, kit, owner_kit, year, anchor_x, anchor_y, unit, cx, "
               "cy, radius, axis, walled, decay, ruin, stone, clear_inner, clear_outer, layout_seed, veil, veil_welcome, form, sliver) "
               "VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15, ?16, ?17, ?18, ?19, ?20, "
               "?21, ?22, ?23, ?24)",
               1, ints, NO_TEXT, "site_plan row " + format_i64(row.id));
    state_->history_keys.site_plan = row.id;
}

void StageWriter::write_plan_part(const PlanPartRow& row) {
    require_open(state_, "write_plan_part");
    const std::pair<std::int64_t, std::int64_t> key{row.plan, row.seq};
    require_next_pair("write_plan_part", key, state_->history_keys.plan_part);
    const std::int64_t ints[7] = {row.plan, row.seq, row.kind, row.use, row.race, row.width, row.ref};
    insert_row(state_->db.get(),
               "INSERT INTO plan_part (plan, seq, kind, use, race, width, ref, points) VALUES (?1, ?2, ?3, ?4, ?5, "
               "?6, ?7, ?8)",
               1, ints, [&row](detail::Statement& stmt) { return stmt.bind_blob(8, row.points); },
               "plan_part row " + key_text(key));
    state_->history_keys.plan_part = key;
}

// Schema 33 (P6-08a 13.1).
void StageWriter::write_land_mood(const LandMoodTableRow& row) {
    require_open(state_, "write_land_mood");
    require_next_id("write_land_mood", "land_mood", row.id, state_->history_keys.land_mood);
    const std::int64_t ints[11] = {row.id,     row.mood,   row.source, row.parent, row.region,   row.x,
                                   row.y,      row.radius, row.core,   row.ground, row.from_year};
    const std::int64_t tail[3] = {row.event, row.cause, row.strength};
    insert_row(state_->db.get(),
               "INSERT INTO land_mood (id, mood, source, parent, region, x, y, radius, core, ground, from_year, "
               "to_year, event, cause, strength) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, "
               "?14, ?15)",
               1, ints,
               [&row, &tail](detail::Statement& stmt) {
                   int rc = bind_optional(stmt, 12, row.to_year);
                   for (int i = 0; rc == SQLITE_OK && i < 3; ++i) {
                       rc = stmt.bind_int64(13 + i, tail[static_cast<std::size_t>(i)]);
                   }
                   return rc;
               },
               "land_mood row " + format_i64(row.id));
    state_->history_keys.land_mood = row.id;
}

void StageWriter::write_creature_kind(const CreatureKindTableRow& row) {
    require_open(state_, "write_creature_kind");
    require_next_id("write_creature_kind", "creature_kind", row.id, state_->history_keys.creature_kind);
    const std::int64_t ints[7] = {row.nature,    row.temper,    row.might, row.group_min,
                                  row.group_max, row.world_max, row.quest};
    insert_row(state_->db.get(),
               "INSERT INTO creature_kind (id, key, name, plural, noun, nature, temper, might, group_min, group_max, "
               "world_max, quest) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12)",
               6, ints,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.id);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(2, row.key);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(3, row.name);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(4, row.plural);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(5, row.noun);
                   return rc;
               },
               "creature_kind row " + format_i64(row.id));
    state_->history_keys.creature_kind = row.id;
}

void StageWriter::write_creature_rule(const CreatureRuleTableRow& row) {
    require_open(state_, "write_creature_rule");
    const std::pair<std::int64_t, std::int64_t> key{row.kind, row.seq};
    require_next_pair("write_creature_rule", key, state_->history_keys.creature_rule);
    const std::int64_t ints[18] = {row.kind,       row.seq,        row.anchor,     row.weight,     row.biomes,
                                   row.height_min, row.height_max, row.rock,       row.timber_min, row.water,
                                   row.mood,       row.focus,      row.camp,       row.profane,    row.prize,
                                   row.strength_min, row.min_cells, row.sources};
    insert_row(state_->db.get(),
               "INSERT INTO creature_rule (kind, seq, anchor, weight, biomes, height_min, height_max, rock, "
               "timber_min, water, mood, focus, camp, profane, prize, strength_min, min_cells, sources) VALUES (?1, "
               "?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15, ?16, ?17, ?18)",
               1, ints, NO_TEXT, "creature_rule row " + key_text(key));
    state_->history_keys.creature_rule = key;
}

void StageWriter::write_creature_place(const CreaturePlaceTableRow& row) {
    require_open(state_, "write_creature_place");
    require_next_id("write_creature_place", "creature_place", row.id, state_->history_keys.creature_place);
    const std::int64_t ints[14] = {row.id,     row.kind, row.role, row.anchor, row.rule,  row.site,  row.ref,
                                   row.region, row.x,    row.y,    row.count,  row.event, row.mood, row.floor};
    insert_row(state_->db.get(),
               "INSERT INTO creature_place (id, kind, role, anchor, rule, site, ref, region, x, y, count, event, mood, "
               "floor) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14)",
               1, ints, NO_TEXT, "creature_place row " + format_i64(row.id));
    state_->history_keys.creature_place = row.id;
}

// Schema 34 (P6-08d 11.1).
void StageWriter::write_sky_day(const SkyDayRow& row) {
    require_open(state_, "write_sky_day");
    require_next_id("write_sky_day", "sky_day", row.day, state_->history_keys.sky_day);
    const std::int64_t ints[12] = {row.day,      row.tide,    row.tide_day,    row.season,
                                   row.sun,      row.sun_dec, row.noon_alt,    row.day_minutes,
                                   row.warmth,   row.midnight_ra, row.moon_age, row.moon_lit};
    insert_row(state_->db.get(),
               "INSERT INTO sky_day (day, tide, tide_day, season, sun, sun_dec, noon_alt, day_minutes, warmth, "
               "midnight_ra, moon_age, moon_lit) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12)",
               1, ints, NO_TEXT, "sky_day row " + format_i64(row.day));
    state_->history_keys.sky_day = row.day;
}

void StageWriter::write_sky_tide(const SkyTideRow& row) {
    require_open(state_, "write_sky_tide");
    require_next_id("write_sky_tide", "sky_tide", row.tide, state_->history_keys.sky_tide);
    const std::int64_t ints[5] = {row.tide, row.god, row.first_day, row.camp, row.kind};
    insert_row(state_->db.get(),
               "INSERT INTO sky_tide (tide, god, first_day, camp, kind) VALUES (?1, ?2, ?3, ?4, ?5)", 1, ints,
               NO_TEXT, "sky_tide row " + format_i64(row.tide));
    state_->history_keys.sky_tide = row.tide;
}

void StageWriter::write_sky_constellation(const SkyConstellationRow& row) {
    require_open(state_, "write_sky_constellation");
    require_next_id("write_sky_constellation", "sky_constellation", row.god, state_->history_keys.sky_constellation);
    const std::int64_t ints[8] = {row.god, row.tide, row.ra, row.dec, row.rotation, row.scale, row.stars, row.lines};
    insert_row(state_->db.get(),
               "INSERT INTO sky_constellation (god, tide, ra, dec, rotation, scale, stars, lines, asterism, name) "
               "VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10)",
               1, ints,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_text(9, row.asterism);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(10, row.name);
                   return rc;
               },
               "sky_constellation row " + format_i64(row.god));
    state_->history_keys.sky_constellation = row.god;
}

void StageWriter::write_sky_star(const SkyStarRow& row) {
    require_open(state_, "write_sky_star");
    require_next_id("write_sky_star", "sky_star", row.id, state_->history_keys.sky_star);
    const std::int64_t ints[10] = {row.id, row.god, row.role, row.seq, row.gx,
                                   row.gy, row.ra,  row.dec,  row.mag, row.colour};
    insert_row(state_->db.get(),
               "INSERT INTO sky_star (id, god, role, seq, gx, gy, ra, dec, mag, colour) VALUES (?1, ?2, ?3, ?4, ?5, "
               "?6, ?7, ?8, ?9, ?10)",
               1, ints, NO_TEXT, "sky_star row " + format_i64(row.id));
    state_->history_keys.sky_star = row.id;
}

void StageWriter::write_sky_line(const SkyLineRow& row) {
    require_open(state_, "write_sky_line");
    const std::pair<std::int64_t, std::int64_t> key{row.a, row.b};
    require_next_pair("write_sky_line", key, state_->history_keys.sky_line);
    const std::int64_t ints[3] = {row.a, row.b, row.god};
    insert_row(state_->db.get(), "INSERT INTO sky_line (a, b, god) VALUES (?1, ?2, ?3)", 1, ints, NO_TEXT,
               "sky_line row " + key_text(key));
    state_->history_keys.sky_line = key;
}

// Schema 35 (P6-09 17.1).
void StageWriter::write_structure_kit(const StructureKitRow& row) {
    require_open(state_, "write_structure_kit");
    require_next_id("write_structure_kit", "structure_kit", row.type, state_->history_keys.structure_kit);
    insert_row(state_->db.get(),
               "INSERT INTO structure_kit (type, key, family, top, up_min, up_max, core, cellar, yard, count_min"
               ", count_max, span_min, span_max, sub_min, sub_max, gap_min, gap_max, room_min, room_max, main_mi"
               "n, main_max, vault, branch, extent, loops_max, loop_permille, shape, descent, inhabitant_last, h"
               "idden, sealed_door, burrows) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14"
               ", ?15, ?16, ?17, ?18, ?19, ?20, ?21, ?22, ?23, ?24, ?25, ?26, ?27, ?28, ?29, ?30, ?31, ?32)",
               3, row.fields,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.type);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(2, row.key);
                   return rc;
               },
               "structure_kit row " + format_i64(row.type));
    state_->history_keys.structure_kit = row.type;
}

void StageWriter::write_structure_style(const StructureStyleRow& row) {
    require_open(state_, "write_structure_style");
    if (row.race < 0 || row.race <= state_->history_keys.structure_style) {
        fatal_text("StageWriter::write_structure_style: row " + format_i64(row.race) + " is not above " +
                   format_i64(state_->history_keys.structure_style) + " (ascending races from 0)");
    }
    const std::int64_t ints[6] = {row.scale, row.built, row.descent, row.storeys_add, row.storey_dm, row.hall_m};
    insert_row(state_->db.get(),
               "INSERT INTO structure_style (race, key, scale, built, descent, storeys_add, storey_dm, hall_m) VALUES "
               "(?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8)",
               3, ints,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.race);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(2, row.key);
                   return rc;
               },
               "structure_style row " + format_i64(row.race));
    state_->history_keys.structure_style = row.race;
}

void StageWriter::write_structure_digger(const StructureDiggerRow& row) {
    require_open(state_, "write_structure_digger");
    const std::pair<std::int64_t, std::int64_t> key{row.cls, row.ref};
    require_next_pair("write_structure_digger", key, state_->history_keys.structure_digger);
    const std::int64_t ints[2] = {row.cls, row.ref};
    insert_row(state_->db.get(), "INSERT INTO structure_digger (class, ref) VALUES (?1, ?2)", 1, ints, NO_TEXT,
               "structure_digger row " + key_text(key));
    state_->history_keys.structure_digger = key;
}

void StageWriter::write_structure(const StructureTableRow& row) {
    require_open(state_, "write_structure");
    require_next_id("write_structure", "structure", row.id, state_->history_keys.structure);
    const std::int64_t ints[32] = {row.id, row.type, row.family, row.owner_type, row.owner_id, row.parent, row.parent_room, row.plan, row.part, row.race, row.anchor_x, row.anchor_y, row.unit, row.eu, row.ev, row.facing, row.entry, row.hidden, row.road, row.state, row.decay, row.storeys_lost, row.shape, row.descent, row.storey_dm, row.scale, row.stone, row.veil, row.veil_welcome, row.great, row.catacomb, row.layout_seed};
    insert_row(state_->db.get(),
               "INSERT INTO structure (id, type, family, owner_type, owner_id, parent, parent_room, plan, part, "
               "race, anchor_x, anchor_y, unit, eu, ev, facing, entry, hidden, road, state, decay, storeys_lost,"
               " shape, descent, storey_dm, scale, stone, veil, veil_welcome, great, catacomb, layout_seed) VALU"
               "ES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15, ?16, ?17, ?18, ?19, ?20, ?"
               "21, ?22, ?23, ?24, ?25, ?26, ?27, ?28, ?29, ?30, ?31, ?32)",
               1, ints, NO_TEXT, "structure row " + format_i64(row.id));
    state_->history_keys.structure = row.id;
}

void StageWriter::write_structure_site(const StructureSiteTableRow& row) {
    require_open(state_, "write_structure_site");
    require_next_id("write_structure_site", "structure_site", row.site, state_->history_keys.structure_site);
    const std::int64_t ints[5] = {row.site, row.structure, row.role, row.plan, row.part};
    insert_row(state_->db.get(),
               "INSERT INTO structure_site (site, structure, role, plan, part) VALUES (?1, ?2, ?3, ?4, ?5)", 1, ints,
               NO_TEXT, "structure_site row " + format_i64(row.site));
    state_->history_keys.structure_site = row.site;
}

void StageWriter::write_structure_level(const StructureLevelTableRow& row) {
    require_open(state_, "write_structure_level");
    const std::pair<std::int64_t, std::int64_t> key{row.structure, row.level};
    require_next_pair("write_structure_level", key, state_->history_keys.structure_level);
    const std::int64_t ints[6] = {row.structure, row.level, row.kind, row.ordinal, row.floor_dm, row.event};
    insert_row(state_->db.get(),
               "INSERT INTO structure_level (structure, level, kind, ordinal, floor_dm, event) VALUES (?1, ?2, ?3, "
               "?4, ?5, ?6)",
               1, ints, NO_TEXT, "structure_level row " + key_text(key));
    state_->history_keys.structure_level = key;
}

void StageWriter::write_structure_room(const StructureRoomTableRow& row) {
    require_open(state_, "write_structure_room");
    const std::pair<std::int64_t, std::int64_t> key{row.structure, row.seq};
    require_next_pair("write_structure_room", key, state_->history_keys.structure_room);
    const std::int64_t ints[12] = {row.structure, row.seq, row.level, row.role, row.state, row.u0,
                                   row.v0,        row.u1,  row.v1,    row.site, row.part,  row.lots};
    insert_row(state_->db.get(),
               "INSERT INTO structure_room (structure, seq, level, role, state, u0, v0, u1, v1, site, part, lots, "
               "outline) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13)",
               1, ints, [&row](detail::Statement& stmt) { return stmt.bind_blob(13, row.outline); },
               "structure_room row " + key_text(key));
    state_->history_keys.structure_room = key;
}

void StageWriter::write_structure_link(const StructureLinkTableRow& row) {
    require_open(state_, "write_structure_link");
    const std::pair<std::int64_t, std::int64_t> key{row.structure, row.seq};
    require_next_pair("write_structure_link", key, state_->history_keys.structure_link);
    const std::int64_t ints[12] = {row.structure, row.seq, row.kind,         row.state,   row.level, row.to_level,
                                   row.a,         row.b,   row.to_structure, row.to_room, row.width, row.part};
    insert_row(state_->db.get(),
               "INSERT INTO structure_link (structure, seq, kind, state, level, to_level, a, b, to_structure, "
               "to_room, width, part, points) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13)",
               1, ints, [&row](detail::Statement& stmt) { return stmt.bind_blob(13, row.points); },
               "structure_link row " + key_text(key));
    state_->history_keys.structure_link = key;
}

void StageWriter::write_structure_item(const StructureItemTableRow& row) {
    require_open(state_, "write_structure_item");
    const std::pair<std::int64_t, std::int64_t> key{row.structure, row.seq};
    require_next_pair("write_structure_item", key, state_->history_keys.structure_item);
    const std::int64_t ints[5] = {row.structure, row.seq, row.room, row.kind, row.ref};
    insert_row(state_->db.get(),
               "INSERT INTO structure_item (structure, seq, room, kind, ref) VALUES (?1, ?2, ?3, ?4, ?5)", 1, ints,
               NO_TEXT, "structure_item row " + key_text(key));
    state_->history_keys.structure_item = key;
}

// Schema 37 (P6-09b 14.2).
void StageWriter::write_matter_kind(const MatterKindRow& row) {
    require_open(state_, "write_matter_kind");
    require_next_id("write_matter_kind", "matter_kind", row.id, state_->history_keys.matter_kind);
    const std::int64_t ints[3] = {row.base, row.enabled, row.floor_only};
    insert_row(state_->db.get(),
               "INSERT INTO matter_kind (id, key, label, base, enabled, floor_only, forms) VALUES (?1, ?2, ?3, ?4, "
               "?5, ?6, ?7)",
               4, ints,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.id);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(2, row.key);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(3, row.label);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(7, row.forms);
                   return rc;
               },
               "matter_kind row " + format_i64(row.id));
    state_->history_keys.matter_kind = row.id;
}

void StageWriter::write_matter(const MatterRow& row) {
    require_open(state_, "write_matter");
    require_next_id("write_matter", "matter", row.id, state_->history_keys.matter);
    const std::int64_t ints[7] = {row.id, row.kind, row.state, row.floor, row.score, row.subject_type, row.subject};
    insert_row(state_->db.get(),
               "INSERT INTO matter (id, kind, state, floor, score, subject_type, subject, title, year, event, "
               "origin_event, chronicle) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12)",
               1, ints,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_text(8, row.title);
                   if (rc == SQLITE_OK) rc = stmt.bind_int64(9, row.year);
                   if (rc == SQLITE_OK) rc = stmt.bind_int64(10, row.event);
                   if (rc == SQLITE_OK) rc = stmt.bind_int64(11, row.origin_event);
                   if (rc == SQLITE_OK) rc = stmt.bind_int64(12, row.chronicle);
                   return rc;
               },
               "matter row " + format_i64(row.id));
    state_->history_keys.matter = row.id;
}

void StageWriter::write_matter_place(const MatterPlaceRow& row) {
    require_open(state_, "write_matter_place");
    const std::pair<std::int64_t, std::int64_t> key{row.matter, row.seq};
    require_next_pair("write_matter_place", key, state_->history_keys.matter_place);
    const std::int64_t ints[12] = {row.matter, row.seq, row.role,   row.form,      row.site,     row.settlement,
                                   row.region, row.x,   row.y,      row.structure, row.ref_type, row.ref_id};
    insert_row(state_->db.get(),
               "INSERT INTO matter_place (matter, seq, role, form, site, settlement, region, x, y, structure, "
               "ref_type, ref_id) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12)",
               1, ints, NO_TEXT, "matter_place row " + key_text(key));
    state_->history_keys.matter_place = key;
}

void StageWriter::write_matter_actor(const MatterActorRow& row) {
    require_open(state_, "write_matter_actor");
    const std::pair<std::int64_t, std::int64_t> key{row.matter, row.seq};
    require_next_pair("write_matter_actor", key, state_->history_keys.matter_actor);
    const std::int64_t ints[14] = {row.matter, row.seq,         row.role,   row.type, row.ref,
                                   row.event,  row.side,        row.stance, row.toward_type, row.toward,
                                   row.want,   row.want_type,   row.want_ref, row.ending};
    insert_row(state_->db.get(),
               "INSERT INTO matter_actor (matter, seq, role, type, ref, event, side, stance, toward_type, toward, "
               "want, want_type, want_ref, ending) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, "
               "?14)",
               1, ints, NO_TEXT, "matter_actor row " + key_text(key));
    state_->history_keys.matter_actor = key;
}

void StageWriter::write_matter_event(const MatterEventRow& row) {
    require_open(state_, "write_matter_event");
    const std::pair<std::int64_t, std::int64_t> key{row.matter, row.event};
    require_next_pair("write_matter_event", key, state_->history_keys.matter_event);
    const std::int64_t ints[3] = {row.matter, row.event, row.role};
    insert_row(state_->db.get(), "INSERT INTO matter_event (matter, event, role) VALUES (?1, ?2, ?3)", 1, ints,
               NO_TEXT, "matter_event row " + key_text(key));
    state_->history_keys.matter_event = key;
}

void StageWriter::write_matter_key(const MatterKeyRow& row) {
    require_open(state_, "write_matter_key");
    const std::pair<std::int64_t, std::int64_t> key{row.matter, row.seq};
    require_next_pair("write_matter_key", key, state_->history_keys.matter_key);
    const std::int64_t ints[10] = {row.matter, row.seq,        row.type,   row.ref,         row.cls,
                                   row.place,  row.holder_civ, row.reason, row.reason_type, row.reason_ref};
    insert_row(state_->db.get(),
               "INSERT INTO matter_key (matter, seq, type, ref, class, place, holder_civ, reason, reason_type, "
               "reason_ref) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10)",
               1, ints, NO_TEXT, "matter_key row " + key_text(key));
    state_->history_keys.matter_key = key;
}

void StageWriter::write_matter_dungeon(const MatterDungeonRow& row) {
    require_open(state_, "write_matter_dungeon");
    require_next_id("write_matter_dungeon", "matter_dungeon", row.structure, state_->history_keys.matter_dungeon);
    const std::int64_t ints[3] = {row.structure, row.matter, row.tie};
    insert_row(state_->db.get(), "INSERT INTO matter_dungeon (structure, matter, tie) VALUES (?1, ?2, ?3)", 1, ints,
               NO_TEXT, "matter_dungeon row " + format_i64(row.structure));
    state_->history_keys.matter_dungeon = row.structure;
}

void StageWriter::write_matter_hook(const MatterHookRow& row) {
    require_open(state_, "write_matter_hook");
    const std::pair<std::int64_t, std::int64_t> key{row.matter, row.hook};
    require_next_pair("write_matter_hook", key, state_->history_keys.matter_hook);
    const std::int64_t ints[3] = {row.matter, row.hook, row.tie};
    insert_row(state_->db.get(), "INSERT INTO matter_hook (matter, hook, tie) VALUES (?1, ?2, ?3)", 1, ints, NO_TEXT,
               "matter_hook row " + key_text(key));
    state_->history_keys.matter_hook = key;
}

void StageWriter::write_matter_side(const MatterSideRow& row) {
    require_open(state_, "write_matter_side");
    const std::pair<std::int64_t, std::int64_t> key{row.matter, row.seq};
    require_next_pair("write_matter_side", key, state_->history_keys.matter_side);
    const std::int64_t ints[16] = {row.matter,       row.seq,         row.rule,         row.lead,
                                   row.want,         row.want_type,   row.want_ref,     row.ending,
                                   row.voice,        row.open_type,   row.open_ref,     row.service,
                                   row.service_type, row.service_ref, row.service_hook, row.place};
    insert_row(state_->db.get(),
               "INSERT INTO matter_side (matter, seq, rule, lead, want, want_type, want_ref, ending, voice, "
               "open_type, open_ref, service, service_type, service_ref, service_hook, place) VALUES (?1, ?2, ?3, "
               "?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15, ?16)",
               1, ints, NO_TEXT, "matter_side row " + key_text(key));
    state_->history_keys.matter_side = key;
}

void StageWriter::write_matter_ending(const MatterEndingRow& row) {
    require_open(state_, "write_matter_ending");
    const std::pair<std::int64_t, std::int64_t> key{row.matter, row.seq};
    require_next_pair("write_matter_ending", key, state_->history_keys.matter_ending);
    const std::int64_t ints[11] = {row.matter, row.seq,        row.outcome, row.object_type, row.object, row.gainer_type,
                                   row.gainer, row.loser_type, row.loser,   row.seal,        row.side};
    insert_row(state_->db.get(),
               "INSERT INTO matter_ending (matter, seq, outcome, object_type, object, gainer_type, gainer, "
               "loser_type, loser, seal, side) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11)",
               1, ints, NO_TEXT, "matter_ending row " + key_text(key));
    state_->history_keys.matter_ending = key;
}

void StageWriter::write_matter_link(const MatterLinkRow& row) {
    require_open(state_, "write_matter_link");
    const std::tuple<std::int64_t, std::int64_t, std::int64_t, std::int64_t, std::int64_t> key{row.a, row.b, row.tie,
                                                                                              row.type, row.ref};
    const std::string key_str = "(" + format_i64(row.a) + ", " + format_i64(row.b) + ", " + format_i64(row.tie) + ", " +
                                format_i64(row.type) + ", " + format_i64(row.ref) + ")";
    if (row.a < 1 || key <= state_->history_keys.matter_link) {
        fatal_text("StageWriter::write_matter_link: row " + key_str + " is out of key order");
    }
    const std::int64_t ints[5] = {row.a, row.b, row.tie, row.type, row.ref};
    insert_row(state_->db.get(), "INSERT INTO matter_link (a, b, tie, type, ref) VALUES (?1, ?2, ?3, ?4, ?5)", 1, ints,
               NO_TEXT, "matter_link row " + key_str);
    state_->history_keys.matter_link = key;
}

void StageWriter::write_matter_rumour(const MatterRumourRow& row) {
    require_open(state_, "write_matter_rumour");
    const std::pair<std::int64_t, std::int64_t> key{row.matter, row.seq};
    require_next_pair("write_matter_rumour", key, state_->history_keys.matter_rumour);
    const std::int64_t ints[8] = {row.matter,     row.seq,        row.side,      row.source,
                                  row.settlement, row.point_type, row.point_ref, row.place};
    insert_row(state_->db.get(),
               "INSERT INTO matter_rumour (matter, seq, side, source, settlement, point_type, point_ref, place) "
               "VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8)",
               1, ints, NO_TEXT, "matter_rumour row " + key_text(key));
    state_->history_keys.matter_rumour = key;
}

void StageWriter::write_region_name(const RegionNameRow& row) {
    require_open(state_, "write_region_name");
    const std::pair<std::int64_t, std::int64_t> key{row.region, row.from_year};
    require_next_pair("write_region_name", key, state_->history_keys.region_name);
    const std::int64_t ints[2] = {row.culture, row.event};
    insert_row(state_->db.get(),
               "INSERT INTO region_name (region, from_year, name, culture, event) VALUES (?1, ?2, ?3, ?4, ?5)", 4,
               ints,
               [&row](detail::Statement& stmt) {
                   int rc = stmt.bind_int64(1, row.region);
                   if (rc == SQLITE_OK) rc = stmt.bind_int64(2, row.from_year);
                   if (rc == SQLITE_OK) rc = stmt.bind_text(3, row.name);
                   return rc;
               },
               "region_name row " + key_text(key));
    state_->history_keys.region_name = key;
}

void StageWriter::commit() {
    if (state_ == nullptr) {
        fatal("StageWriter::commit: stage is not open");
    }
    detail::exec_or_fatal(state_->db.get(), "COMMIT", "COMMIT (stage " + name_ + ")");
    state_->stages.push_back(name_);
    state_->stage_open = false;
    state_ = nullptr;
}

// --- WorldWriter --------------------------------------------------------------

WorldWriter::WorldWriter() : state_(std::make_unique<detail::WriterState>()) {
    state_->db = open_working_database();
}

WorldWriter::~WorldWriter() = default;
WorldWriter::WorldWriter(WorldWriter&& other) noexcept = default;
WorldWriter& WorldWriter::operator=(WorldWriter&& other) noexcept = default;

void WorldWriter::set_seed(std::uint64_t value) {
    WriterState& s = detail::live_state(state_.get(), "set_seed");
    s.seed = value;
    s.seed_phrase.clear();
}

void WorldWriter::set_seed_phrase(std::string_view phrase) {
    WriterState& s = detail::live_state(state_.get(), "set_seed_phrase");
    if (phrase.empty() || phrase.size() > PHRASE_MAX_BYTES || scrub_phrase(phrase) != phrase) {
        fatal("WorldWriter::set_seed_phrase: phrase must be already scrubbed (a-z, 0-9 and single interior "
              "spaces), 1 to 256 bytes");
    }
    s.seed = phrase_seed(phrase);
    s.seed_phrase = std::string(phrase);
}

void WorldWriter::set_content_hash(const Sha256Digest& digest) {
    WriterState& s = detail::live_state(state_.get(), "set_content_hash");
    s.content_hash = to_hex(digest);
}

void WorldWriter::set_param_integer(std::string_view name, std::int64_t value) {
    WriterState& s = detail::live_state(state_.get(), "set_param_integer");
    require_param_name(name, "set_param_integer");
    if (std::string(META_PARAM_PREFIX) + std::string(name) == META_PARAM_MAP_SIZE &&
        std::find(ALLOWED_MAP_SIZES.begin(), ALLOWED_MAP_SIZES.end(), value) == ALLOWED_MAP_SIZES.end()) {
        fatal_text("WorldWriter::set_param_integer: map_size " + format_i64(value) + " is not 512, 1024 or 2048");
    }
    const std::string key = std::string(META_PARAM_PREFIX) + std::string(name);
    std::string text = format_i64(value);
    require_canonical_history_value(key, text, "set_param_integer");
    s.params[key] = std::move(text);
}

void WorldWriter::set_param_decimal(std::string_view name, std::string_view decimal_text) {
    WriterState& s = detail::live_state(state_.get(), "set_param_decimal");
    require_param_name(name, "set_param_decimal");
    if (std::string(META_PARAM_PREFIX) + std::string(name) == META_PARAM_MAP_SIZE) {
        fatal("WorldWriter::set_param_decimal: map_size is an integer parameter");
    }
    std::optional<std::string> canonical = canonical_decimal(decimal_text);
    if (!canonical) {
        fatal_text("WorldWriter::set_param_decimal: '" + std::string(decimal_text) + "' is not a valid decimal");
    }
    const std::string key = std::string(META_PARAM_PREFIX) + std::string(name);
    require_canonical_history_value(key, *canonical, "set_param_decimal");
    s.params[key] = std::move(*canonical);
}

void WorldWriter::set_param_text(std::string_view name, std::string_view value) {
    WriterState& s = detail::live_state(state_.get(), "set_param_text");
    require_param_name(name, "set_param_text");
    const std::string key = std::string(META_PARAM_PREFIX) + std::string(name);
    if (key == META_PARAM_MAP_SIZE) {
        fatal("WorldWriter::set_param_text: map_size is an integer parameter");
    }
    require_canonical_history_value(key, value, "set_param_text");
    s.params[key] = std::string(value);
}

void WorldWriter::set_stage_meta_integer(std::string_view key, std::int64_t value) {
    WriterState& s = detail::live_state(state_.get(), "set_stage_meta_integer");
    const std::string k(key);
    const bool owned = key == META_CONTENT_HASH || key == META_FORMAT || key == META_GENERATOR_VERSION ||
                       key == META_HISTORY_END_YEAR || key == META_SCHEMA_VERSION || key == META_SEED ||
                       key == META_SEED_PHRASE || key == META_STAGES;
    if (!is_valid_meta_key(key) || key.find('.') == std::string_view::npos ||
        key.substr(0, META_PARAM_PREFIX.size()) == META_PARAM_PREFIX || owned) {
        fatal_text("WorldWriter::set_stage_meta_integer: '" + k + "' is not a stage meta key");
    }
    s.stage_meta[k] = format_i64(value);
}

void WorldWriter::set_stage_meta_text(std::string_view key, std::string_view value) {
    WriterState& s = detail::live_state(state_.get(), "set_stage_meta_text");
    const std::string k(key);
    const bool owned = key == META_CONTENT_HASH || key == META_FORMAT || key == META_GENERATOR_VERSION ||
                       key == META_HISTORY_END_YEAR || key == META_SCHEMA_VERSION || key == META_SEED ||
                       key == META_SEED_PHRASE || key == META_STAGES;
    if (!is_valid_meta_key(key) || key.find('.') == std::string_view::npos ||
        key.substr(0, META_PARAM_PREFIX.size()) == META_PARAM_PREFIX || owned) {
        fatal_text("WorldWriter::set_stage_meta_text: '" + k + "' is not a stage meta key");
    }
    bool plain = value.size() <= 4096;
    for (const char c : value) {
        plain = plain && c >= 0x20 && c < 0x7F;
    }
    if (!plain) {
        fatal_text("WorldWriter::set_stage_meta_text: the value of '" + k + "' is not plain text");
    }
    s.stage_meta[k] = std::string(value);
}

std::optional<std::string> WorldWriter::stage_meta(std::string_view key) const {
    const WriterState& s = detail::live_state(state_.get(), "stage_meta");
    const auto it = s.stage_meta.find(std::string(key));
    return it == s.stage_meta.end() ? std::nullopt : std::optional<std::string>(it->second);
}

std::uint64_t WorldWriter::seed() const noexcept {
    return state_ != nullptr && state_->seed ? *state_->seed : 0U;
}

StageWriter WorldWriter::begin_stage(std::string_view stage_name) {
    WriterState& s = detail::live_state(state_.get(), "begin_stage");
    if (s.stage_open) {
        fatal("WorldWriter::begin_stage: another stage is still open");
    }
    if (!is_valid_stage_name(stage_name)) {
        fatal_text("WorldWriter::begin_stage: '" + std::string(stage_name) + "' is not a valid stage name");
    }
    if (std::find(s.stages.begin(), s.stages.end(), stage_name) != s.stages.end()) {
        fatal_text("WorldWriter::begin_stage: stage '" + std::string(stage_name) + "' already ran");
    }
    detail::exec_or_fatal(s.db.get(), "BEGIN", "BEGIN (stage " + std::string(stage_name) + ")");
    s.stage_open = true;
    s.stage_start_layer_id = s.next_layer_id;
    s.stage_start_pass_id = s.next_pass_id;
    s.stage_start_biome_id = s.last_biome_id;
    s.stage_start_climate = s.climate_written;
    s.stage_start_region_id = s.last_region_id;
    s.stage_start_border_key = s.last_border_key;
    s.stage_start_region_biome_key = s.last_region_biome_key;
    s.stage_start_race_id = s.last_race_id;
    s.stage_start_race_biome_key = s.last_race_biome_key;
    s.stage_start_culture_id = s.last_culture_id;
    s.stage_start_god_id = s.last_god_id;
    s.stage_start_age_id = s.last_age_id;
    s.stage_start_history_keys = s.history_keys;
    return StageWriter(s, std::string(stage_name));
}

std::int64_t WorldWriter::next_layer_id() const noexcept {
    return state_ != nullptr ? state_->next_layer_id : 0;
}

const std::vector<std::string>& WorldWriter::stages() const noexcept {
    static const std::vector<std::string> none;
    return state_ != nullptr ? state_->stages : none;
}

Status WorldWriter::check_output(std::string_view out_utf8, Overwrite overwrite) {
    if (!is_valid_utf8_path(out_utf8)) {
        return output_error(ErrorCode::output_write_failed,
                            "output path is empty, not valid UTF-8, or contains a NUL byte");
    }
    const std::string shown(out_utf8);
    const std::filesystem::path out = path_from_utf8(out_utf8);
    std::error_code ec;
    // symlink_status: anything at the path, a dangling symbolic link
    // included, counts as existing; a link is never followed.
    const std::filesystem::file_status status = std::filesystem::symlink_status(out, ec);
    if (std::filesystem::exists(status)) {
        if (std::filesystem::is_directory(status)) {
            return output_error(ErrorCode::output_exists, "output '" + shown + "' is a directory");
        }
        if (overwrite == Overwrite::refuse) {
            return output_error(ErrorCode::output_exists,
                                "output '" + shown + "' already exists; allow overwriting to replace it");
        }
    }
    const std::filesystem::path parent = out.parent_path();
    if (!parent.empty() && !std::filesystem::is_directory(parent, ec)) {
        return output_error(ErrorCode::output_parent_missing,
                            "directory '" + path_to_utf8(parent) + "' for output '" + shown + "' does not exist");
    }
    return Ok{};
}

Status WorldWriter::finalize(std::string_view out_utf8, Overwrite overwrite) {
    WriterState& s = detail::live_state(state_.get(), "finalize");
    if (s.stage_open) {
        fatal("WorldWriter::finalize: a stage is still open");
    }
    if (!s.seed) {
        fatal("WorldWriter::finalize: no seed set");
    }
    if (!s.content_hash) {
        fatal("WorldWriter::finalize: no content hash set");
    }
    // Every required param.* key (P3-03 4.1): the first missing one in
    // ascending key order is named.
    for (const std::string_view key : REQUIRED_META_KEYS) {
        if (key.substr(0, META_PARAM_PREFIX.size()) == META_PARAM_PREFIX &&
            s.params.find(std::string(key)) == s.params.end()) {
            fatal_text("WorldWriter::finalize: meta key '" + std::string(key) + "' was not set");
        }
    }
    s.finalized = true;

    if (!is_valid_utf8_path(out_utf8)) {
        // Nothing can have been written under a path that cannot be named.
        s.db.close();
        return output_error(ErrorCode::output_write_failed,
                            "output path is empty, not valid UTF-8, or contains a NUL byte");
    }
    const std::string partial_utf8 = std::string(out_utf8) + std::string(PARTIAL_SUFFIX);
    const std::string journal_utf8 = partial_utf8 + "-journal";
    const std::filesystem::path partial = path_from_utf8(partial_utf8);
    const std::filesystem::path journal = path_from_utf8(journal_utf8);
    const std::filesystem::path out = path_from_utf8(out_utf8);
    FinalizeCleanup cleanup(s, partial, journal);  // from here on, every exit cleans up unless dismissed

    if (Status pre = check_output(out_utf8, overwrite); !pre.ok()) {
        // Nothing was written; the cleanup closes the working database and
        // removes a stale <out>.partial (P0-02 6, "On any failure").
        return pre;
    }

    // Step 4.
    const std::map<std::string, std::string> meta = build_meta(s);
    write_meta(s, meta);
    if (auto e = forced_failure(s, testing::FailurePoint::after_meta)) return *e;

    // Step 5.
    integrity_check(s.db.get());
    if (auto e = forced_failure(s, testing::FailurePoint::after_integrity_check)) return *e;

    // Step 6: remove a stale <out>.partial and its journal, then vacuum.
    if (auto e = remove_stale(partial, partial_utf8)) return *e;
    if (auto e = remove_stale(journal, journal_utf8)) return *e;
    {
        Statement vacuum;
        int rc = vacuum.prepare(s.db.get(), "VACUUM INTO ?1");
        if (rc == SQLITE_OK) rc = vacuum.bind_text(1, partial_utf8);
        if (rc == SQLITE_OK) rc = vacuum.step() == SQLITE_DONE ? SQLITE_OK : SQLITE_ERROR;
        if (rc != SQLITE_OK) {
            return output_error(ErrorCode::output_write_failed,
                                "cannot write '" + partial_utf8 + "': " + detail::error_message(s.db.get()));
        }
    }
    if (auto e = forced_failure(s, testing::FailurePoint::after_vacuum)) return *e;

    // Step 7.
    if (s.db.close() != SQLITE_OK) {
        fatal("world database: closing the working database failed");
    }
    if (auto e = forced_failure(s, testing::FailurePoint::after_close)) return *e;

    // Step 8.
    verify_partial(partial, partial_utf8, meta);
    if (auto e = forced_failure(s, testing::FailurePoint::after_verify)) return *e;

    // Step 9.
    if (auto e = rename_into_place(s, partial, partial_utf8, out, std::string(out_utf8), overwrite)) return *e;
    cleanup.dismiss();
    return Ok{};
}

}  // namespace worldgen::db
